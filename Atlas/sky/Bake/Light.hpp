#pragma once
#include "Form.hpp"

namespace artist {
// Negative R values encode how many whole cells we can safely stride.
// Distance is in voxels, in the L-infinity norm used by the integrator.
// The 13 preceding neighbours on each pass give exact chessboard distance.
inline std::vector<uint8_t> empty(const Grid& g) {
    const int n=g.n,p=g.plane;
    std::vector<uint8_t> dist(g.v.size(),32);
    for(int i=0;i<int(g.v.size());++i)if(g.v[i]>.0026f)dist[i]=0;
    auto sweep=[&](int s) {
        int k0=s==1?0:g.h-1,j0=s==1?0:n-1;
        for(int z=k0;z>=0&&z<g.h;z+=s)for(int y=j0;y>=0&&y<n;y+=s)
        for(int x=j0;x>=0&&x<n;x+=s){
            int t=g.index(x,y,z),d=dist[t];
            if(d<2)continue;
            auto probe=[&](int i){d=std::min(d,dist[i]+1);};
            if(x!=j0)probe(t-s);
            auto row=[&](int i){if(x>0)probe(i-1);probe(i);if(x<n-1)probe(i+1);};
            if(y!=j0)row(t-s*n);
            if(z!=k0){int b=t-s*p;row(b);if(y>0)row(b-n);if(y<n-1)row(b+n);}
            dist[t]=uint8_t(d);
        }
    };
    sweep(1);sweep(-1);return dist;
}

// Solve a short-characteristics transport equation from the top of the
// brick. Layers are swept once per light. The two horizontal moments allow
// continuous relighting with a moving sun, using a single RGBA fetch.
struct Illuminate {
    const Grid& g;
    const Family type;
    std::vector<Ink> paint;
    std::vector<F3> sum;
    std::vector<float> tau;
    float aspect,opacity;
    Illuminate(const Sculpt& art,int samples=12):g(art.density),type(art.type),
        paint(g.v.size()),sum(g.v.size()),tau(g.plane*2) {
        constexpr float heights[Count]={1.13f,1.88f,.30f,.54f,.61f,.21f,.11f};
        constexpr float depths[Count]={42.f,49.f,83.f,30.f,19.f,30.f,11.f};
        aspect=heights[type];opacity=depths[type];
        auto dist=empty(g);
        // Symmetric quadrature at low, middle, and upper elevations.
        for(int i=0;i<3;++i){
            constexpr float el[3]={.316f,.698f,1.128f};
            constexpr float weight[3]={.27f,.46f,.27f};
            for(int j=0;j<samples;++j)
                accumulate(el[i],(j+i*.353f)*6.2831853f/samples,weight[i]/samples);
        }
        auto channel=[](float f){return uint8_t(.5f+255.f*cut(f));};
        for(int i=0;i<int(g.v.size());++i){
            uint8_t m=dist[i]?uint8_t(std::max(0,64-3*std::max(0,dist[i]-2))):
                uint8_t(64+std::max(1,int(.5f+191.f*g.v[i])));
            F3 l=sum[i];
            if(dist[i]<=2)paint[i]={m,channel(l.x),channel(.5f+.75f*l.y),channel(.5f+.75f*l.z)};
            else paint[i]={m,0,0,0};
        }
        if(type==Cumulus||type==Storm)irradiance();
    }
    // At a bright edge a pilot resolves small billows and wisps. The
    // shaded face is lit by light shared among many neighbouring parcels.
    // Keep the original density. Integrate broader scattering moments at
    // half resolution here, then fold them into the full resolution field.
    // Filter energy and mass separately so empty sky cannot bleed into
    // the shadows when the support thins out.
    void irradiance() {
        const int n=g.n,h=g.h;
        std::vector<F4> a(g.v.size());
        for(size_t i=0;i<g.v.size();++i){
            float mass=g.v[i]*(.30f+.70f*sum[i].x);
            a[i]=simd_make_float4(sum[i],1.f)*mass;
        }
        auto soften=[&](int step,int extent,float sigma){
            int r=std::max(1,int(ceilf(2.9f*sigma)));
            std::vector<F4> b(a.size()/2,0);
            std::vector<float> weights(r);
            float scale=0;
            for(int j=0;j<r;++j)scale+=2.f*(weights[j]=expf(-.5f*sq((j+.5f)/sigma)));
            for(float& w:weights)w/=scale;
            int N=int(a.size());
            for(int o=0;o<N;o+=extent*step)for(int y=0;y<extent;y+=2) {
                int lo=std::max(-y,1-r),hi=std::min(extent-1-y,r);
                F4* result=b.data()+(o+y*step)/2;
                if(step==1){
                    F4 t=0;
                    for(int j=lo;j<=hi;++j)t+=weights[j<=0?-j:j-1]*a[o+y+j];
                    *result=t;
                }else for(int j=lo;j<=hi;++j){
                    const F4* row=a.data()+o+(y+j)*step;
                    float w=weights[j<=0?-j:j-1];
                    for(int k=0;k<step;++k)result[k]+=w*row[k];
                }
            }
            a.swap(b);
        };
        const float breadth=type==Storm?.070f:.091f;
        soften(1,n,breadth/g.delta.x);
        soften(n/2,n,breadth/g.delta.y);
        soften(n*n/4,h,.84f*breadth/g.delta.z);
        auto channel=[](float f){return uint8_t(.5f+255.f*cut(f));};
        // Pre-integrate the relative weight of short and long paths. The
        // thin boundary keeps its fine local response, the opaque interior
        // shares light over a much larger neighbourhood.
        const int width=n/2,depth=h/2;
        auto expand=[&](F3 x) {
            int i=floorf(x.x),j=floorf(x.y),k=floorf(x.z);
            auto read=[&](int x,int y,int z){
                x=std::clamp(x,0,width-1);y=std::clamp(y,0,width-1);z=std::clamp(z,0,depth-1);
                return a[x+width*(y+width*z)];
            };
            auto row=[&](int y,int z){return mix(read(i,y,z),read(i+1,y,z),x.x-i);};
            auto plane=[&](int z){return mix(row(j,z),row(j+1,z),x.y-j);};
            return mix(plane(k),plane(k+1),x.z-k);
        };
        for(int k=0;k<h;k++)for(int j=0;j<n;j++)for(int i=0;i<n;i++){
            int id=g.index(i,j,k);
            if(paint[id].sky==0&&paint[id].east==0&&paint[id].north==0)continue;
            F4 sample=expand(F3{float(i),float(j),float(k)}*.5f-.25f);
            if(sample.w<=.00001f)continue;
            F3 soft=sample.xyz/sample.w;
            F3 raw=sum[id];
            float altitude=smooth(.12f,.78f,g.low.z+k*g.delta.z);
            float exposure=smooth(.07f,.65f,raw.x);
            float thin=1.f-smooth(.002f,.067f,sample.w);
            float amount=.115f+.344f*altitude+.114f*exposure;
            amount=mix(amount,1.f,thin);
            F3 value=mix(soft*1.228f,raw*1.052f,amount);
            auto& s=paint[id];
            s.sky=channel(value.x);s.east=channel(.5f+.75f*value.y);s.north=channel(.5f+.75f*value.z);
        }
    }
    Hull bounds()const{
        Hull result;
        for(int i=0;i<12;++i){result.lo[i]=10.f;result.hi[i]=-10.f;}
        for(int k=0;k<g.h;++k)for(int j=0;j<g.n;++j)for(int i=0;i<g.n;++i){
            if(paint[g.index(i,j,k)].extinction<=64)continue;
            auto p=g.point(i,j,k);
            float x=p.x,y=p.y,z=p.z,u=1.42f*z;
            float dots[12]={x,y,z,x-y,
                z+x,z-x,z+y,z-y,
                u+x+y,u+x-y,u-x+y,u-x-y};
            for(int l=0;l<12;++l){
                result.lo[l]=std::min(result.lo[l],dots[l]);
                result.hi[l]=std::max(result.hi[l],dots[l]);
            }
        }
        float a=g.delta.x,b=g.delta.z,m=a+b,d=2.f*a+1.42f*b;
        float expand[12]={a,a,b,2.f*a,m,m,m,m,d,d,d,d};
        for(int i=0;i<12;++i){
            float guard=expand[i]+.00085f;
            result.lo[i]-=guard;result.hi[i]+=guard;
        }
        return result;
    }
    void accumulate(float elevation,float angle,float weight) {
        const float ca=cosf(angle),sa=sinf(angle);
        const float stride=g.delta.z*aspect/sinf(elevation);
        const float rx=stride*cosf(elevation)*ca/g.delta.x;
        const float ry=stride*cosf(elevation)*sa/g.delta.y;
        int dx=int(floorf(rx)),dy=int(floorf(ry));
        float fx=rx-dx,fy=ry-dy,optical=stride*opacity;
        const float blend=.5f*optical;
        const F3 harmonic=weight*F3{1.f,2.f*ca,2.f*sa};
        int n=g.n;
        auto previous=tau.data(),here=tau.data()+g.plane;
        std::fill(previous,previous+g.plane,0.f);
        for(int k=g.h-1;k>=0;--k) {
            for(int j=0;j<n;++j) {
                int y=j+dy;
                float *dest=here+n*j;
                int offset=g.index(0,j,k);
                const float *density=g.v.data()+offset;
                F3 *result=sum.data()+offset;
                for(int i=0;i<n;++i) {
                    int x=i+dx;
                    float a=0;
                    if(unsigned(y)<unsigned(n-1)&&unsigned(x)<unsigned(n-1)) {
                        const float* s=previous+x+n*y;
                        a=mix(mix(s[0],s[1],fx),mix(s[n],s[n+1],fx),fy);
                    }
                    float t=blend*density[i],d=a+t;
                    dest[i]=d+t;
                    // Wider secondary lobe approximates light diffusing
                    // under sunlit edges. Store a continuous value even
                    // outside the cloud so trilinear edges stay bright.
                    float scatter=.82f*expf(-.84f*d)+.18f/(1.f+.18f*d);
                    result[i]+=harmonic*scatter;
                }
            }
            std::swap(here,previous);
        }
    }
};
}
