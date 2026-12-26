#pragma once
#include "Scene.hpp"
#include "Soaring.hpp"
#include "../Data/CloudFlow.h"
#include <memory>
#ifdef __APPLE__
#include <dispatch/dispatch.h>
#endif

// Software volume pass used by both the native and portable renderers.
// The solver supplies the evolving, sheared parcel envelope. Small-scale
// cloud detail is a deterministic, advected three-dimensional field.
// No reliance on previous views, even when inside the cloud or scrubbing.
namespace soaring {
namespace volume {
inline float unit(float x) { return std::clamp(x,0.f,1.f); }
inline float smooth(float x) { x=unit(x); return x*x*(3.f-2.f*x); }
inline float sq(float x) { return x*x; }
inline float mix(float a,float b,float t) { return a+t*(b-a); }
inline float dot3(Vec3 a,Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec3 scale(Vec3 a,float s) { return {a.x*s,a.y*s,a.z*s}; }
inline Vec3 add(Vec3 a,Vec3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline unsigned scatter(unsigned a){
    a^=a>>16; a*=0x7feb352du; a^=a>>15; a*=0x846ca68bu; return a^(a>>16);
}
struct Generator {
    unsigned state;
    float next() { state=scatter(state+1739); return (state>>8)*(1.f/16777216.f); }
};

// A periodic three-dimensional weather texture. All clouds share the same
// pair of scalar fields. Their individual cells have independent origins,
// orientations, inclinations, ascent histories and toroidal turnover.
using Voxel=cloudflow::Noise;
inline Voxel lerp(Voxel a,Voxel b,float f){
    return {mix(a.billow,b.billow,f),mix(a.eddy,b.eddy,f)};
}
constexpr int side=97,high=97,plane=side*side,variants=1;
constexpr float radius=1.22f,low=-.16f,height=1.32f;
struct Brick {
    Voxel data[plane*high];
    Voxel sample(float x,float y,float z) const {
        // Duplicate outer texels permit a normal clamp sampler on Metal.
        x=std::clamp(x,0.f,95.99998f);y=std::clamp(y,0.f,95.99998f);z=std::clamp(z,0.f,95.99998f);
        const int i=int(x),j=int(y),k=int(z);
        const float fx=x-i,fy=y-j,fz=z-k;
        auto p=data+i+side*j+plane*k;
#ifdef __clang__
        typedef float Four __attribute__((ext_vector_type(4)));
        auto sample4=[](const Voxel* p) {
            Four a;
            __builtin_memcpy(&a,p,sizeof a);
            return a;
        };
        auto pair=[=](const Voxel* s) {
            auto a=sample4(s),b=sample4(s+side);
            return a+(b-a)*fy;
        };
        auto a=pair(p),b=pair(p+plane);
        auto v=a+(b-a)*fz;
        auto m=v.xy+(v.zw-v.xy)*fx;
        return {m.x,m.y};
#else
        auto slab=[=](const Voxel* t) {
            return lerp(lerp(t[0],t[1],fx),lerp(t[side],t[side+1],fx),fy);
        };
        return lerp(slab(p),slab(p+plane),fz);
#endif
    }
    Voxel sample(cloudflow::Coord q) const {return sample(q.x,q.y,q.z);}
    // Periodic union of overlapping balls, perturbed at several scales.
    // Different radii on successive octaves prevent a regular bubble grid.
    void balls(int n,float amount){
        const int period=side-1;
        float pitch=float(period)/n;
        std::vector<float> s(period*period*period,-1.f);
        Generator g{scatter(unsigned(n)*97+717)};
        for(int k=0;k<n;k++)for(int j=0;j<n;j++)for(int i=0;i<n;i++){
            float a=(i+g.next())*pitch,b=(j+g.next())*pitch,c=(k+g.next())*pitch;
            float r=(.40f+.40f*g.next())*pitch,d=1.56f*r;
            for(int z=int(c-d)-1;z<=int(c+d);z++){
                int dz=(z+period)%period;
                float zz=1.f-sq((z-c)/r);
                for(int y=int(b-d)-1;y<=int(b+d);y++){
                    float yy=zz-sq((y-b)/r);
                    if(yy<-1.f) continue;
                    auto row=s.data()+((y+period)%period+dz*period)*period;
                    for(int x=int(a-d)-1;x<=int(a+d);x++){
                        float& e=row[(x+period)%period];
                        e=std::max(e,yy-sq((x-a)/r));
                    }
                }
            }
        }
        double sum=0;
        for(float v:s)sum+=v;
        float mean=float(sum/s.size());
        for(int k=0;k<high;k++)for(int j=0;j<side;j++)for(int i=0;i<side;i++){
            auto q=((k%period)*period+j%period)*period+i%period;
            data[i+side*j+plane*k].billow+=amount*(s[q]-mean);
        }
    }
    void build() {
        // Independent octave periods close the seam at texel 96.
        Generator rng{scatter(7193)};
        std::fill_n(data,plane*high,Voxel{0,0});
        auto octave=[&](int n,float amount){
            std::vector<float> values(n*n*n);
            for(auto& e:values)e=rng.next()*2.f-1.f;
            float rate=float(n)/(side-1);
            for(int k=0;k<high;k++)for(int j=0;j<side;j++){
                int iz=int(k*rate),iy=int(j*rate);
                float fz=smooth(k*rate-iz),fy=smooth(j*rate-iy);
                for(int i=0;i<side;i++){
                    int ix=int(i*rate);float fx=smooth(i*rate-ix);
                    auto row=[&](int y,int z){
                        auto a=values.data()+((z%n)*n+y%n)*n;
                        return mix(a[ix%n],a[(ix+1)%n],fx);
                    };
                    data[i+side*j+plane*k].eddy+=amount*mix(
                        mix(row(iy,iz),row(iy+1,iz),fy),mix(row(iy,iz+1),row(iy+1,iz+1),fy),fz);
                }
            }
        };
        balls(5,.48f);balls(9,.40f);balls(16,.23f);balls(30,.13f);
        octave(5,.34f);octave(11,.45f);octave(25,.46f);octave(53,.38f);octave(96,.24f);
    }
};
struct Library {
    Brick bricks[variants];
    Library(){bricks[0].build();}
};
inline const Library& library(){
    static const auto bank=std::make_unique<const Library>();
    return *bank;
}
inline cloudflow::Motion motion(const Cloud& c,unsigned id){
    Generator g{scatter(id+395)};
    const float active=unit(1.4f-c.age*1.71f);
    float angle=g.next()*6.2831853f;
    float drift=.00055f*(2.f*g.next()-1.f)*c.seconds;
    if(c.kind>.5f){angle=std::atan2(c.shearY,c.shearX);drift=0;}
    const float theta=c.seconds*(.015f+.009f*g.next());
    const float axis=std::min(55.f+.41f*c.depth,28.f+.34f*std::sqrt(c.rx*c.ry));
    const float source=.27f*std::min(c.depth,std::sqrt(c.rx*c.ry));
    float dissolve=.92f*smooth((c.age-.59f)*2.7f)+.21f*smooth((.23f-c.age)*4.4f);
    return {c.rx,c.ry,c.depth,c.kind,
            std::cos(angle+drift),std::sin(angle+drift),(2.f*g.next()-1.f)*source,(2.f*g.next()-1.f)*source,
            std::cos(theta),std::sin(theta),c.kind>.5f?std::hypot(c.shearX,c.shearY):axis,
            c.kind>.5f?std::remainder(.003f*c.seconds,2400.f):.69f*c.depth+1.05f*c.seconds,
            std::max(0.f,std::min(c.rise,5.f)),unit(c.spread),dissolve,active,
            g.next()*96.f,g.next()*96.f,g.next()*96.f,unit(c.beam)};
}

struct Projected {
    const Brick* brick;
    Vec3 origin,inv,lightDir;
    Sun sun;
    float slopeX,slopeY,range,k,sunStep,haze,fade,daylight,warm;
    cloudflow::Motion flow;
    cloudflow::Shower shower;
    int left,right,top,bottom;
    Vec3 local(Vec3 v) const {
        return {(v.x-v.z*slopeX)*inv.x,(v.y-v.z*slopeY)*inv.y,v.z*inv.z};
    }
    bool setup(const ViewCam& cam,const Cloud& c,const Library& lib,int width,int rows,float tanV,bool clearHaze=false) {
        if(c.water<.004f || c.depth<2 || c.rx<2 || c.ry<2)return false;
        Vec3 base{c.x-cam.eye.x,c.y-cam.eye.y,c.base-cam.eye.z};
        Vec3 centre=add(base,scale({c.shearX,c.shearY,c.depth},.5f));
        range=std::sqrt(dot3(centre,centre));
        if(range>=(c.kind>.5f?26000.f:c.rain>.58f?17500.f:15500.f))return false;
        // Perspective bounds of the sheared volume. Crossing the eye plane
        // is normal in turns near and inside cloud.
        float x0=1,y0=1,x1=-1,y1=-1;
        bool behind=false,ahead=false;
        auto corners=[&](Vec3 d,float extent){
            for(float sx:{-extent,extent})for(float sy:{-extent,extent}){
                Vec3 p{d.x+sx*c.rx,d.y+sy*c.ry,d.z};
                float z=dot3(p,cam.front);
                if(z<.01f){behind=true;continue;}
                float x=dot3(p,cam.right)/(z*cam.tanH),y=-dot3(p,cam.up)/(z*tanV);
                x0=std::min(x0,x);x1=std::max(x1,x);
                y0=std::min(y0,y);y1=std::max(y1,y);
                ahead=true;
            }
        };
        for(float f:{low,low+height})
            corners(add(base,scale({c.shearX,c.shearY,c.depth},f)),radius);
        // The cloud itself may be overhead and outside the frustum while
        // its precipitation is directly in front of the pilot.
        Vec3 foot{};
        shower={};
        if(c.rain>0.f&&c.base>0.f){
            foot=add(base,scale({c.rainDx,c.rainDy,-1.f},c.base));
            corners(base,.8f);corners(foot,.8f);
            shower={-(base.x+base.z*c.rainDx)*1.25f/c.rx,
                    -(base.y+base.z*c.rainDy)*1.25f/c.ry,
                    -base.z,c.base,c.rainDx,c.rainDy,c.rain,c.seconds};
        }
        if(!ahead)return false;
        if(behind){
            Vec3 half{radius*c.rx+.66f*std::abs(c.shearX),radius*c.ry+.66f*std::abs(c.shearY),.66f*c.depth};
            if(shower.rate>0.f){
                half.x=std::max(half.x,std::abs(foot.x-centre.x)+.8f*c.rx);
                half.y=std::max(half.y,std::abs(foot.y-centre.y)+.8f*c.ry);
                half.z=std::max(half.z,std::abs(foot.z-centre.z));
            }
            for(auto plane:{add(scale(cam.front,cam.tanH),cam.right),add(scale(cam.front,cam.tanH),scale(cam.right,-1.f)),
                           add(scale(cam.front,tanV),cam.up),add(scale(cam.front,tanV),scale(cam.up,-1.f))}){
                if(dot3(centre,plane)+std::abs(plane.x)*half.x+std::abs(plane.y)*half.y+std::abs(plane.z)*half.z<0)return false;
            }
            x0=y0=-1; x1=y1=1;
        }
        if(x1<=-1||x0>=1||y1<=-1||y0>=1)return false;
        left=int(unit((x0+1)*.5f)*width);right=std::min(width,1+int(unit((x1+1)*.5f)*width));
        top=int(unit((y0+1)*.5f)*rows);bottom=std::min(rows,1+int(unit((y1+1)*.5f)*rows));
        unsigned id=scatter(c.id);
        brick=&lib.bricks[id%variants];
        flow=motion(c,id);
        inv={1.f/c.rx,1.f/c.ry,1.f/c.depth};
        slopeX=c.shearX/c.depth;slopeY=c.shearY/c.depth;
        origin=local(scale(base,-1));
        k=.012f*c.water;
        sun=cam.sun;
        // Geometric horizon dip. A high bank still catches warm direct
        // light for several minutes after the ground loses the sun.
        float elevation=sun.z+std::sqrt(std::max(0.f,c.base+.5f*c.depth)/3185500.f);
        daylight=smooth((elevation+.145f)*2.78f);
        warm=smooth((elevation+.15f)*7.f)*(1.f-smooth((elevation-.014f)*2.98f));
        lightDir=local({sun.x,sun.y,sun.z});
        float norm=std::sqrt(dot3(lightDir,lightDir));
        sunStep=k/norm;
        lightDir=scale(lightDir,1.f/norm);
        // Keep fade, depth and rain intact when the visualiser removes airlight.
        haze=clearHaze?1.f:std::exp(-range*(c.kind>.5f?.000035f:.000062f));
        fade=1.f-smooth(c.kind>.5f?(range-17000.f)/9000.f:(range-12100.f)/3400.f);
        // Retain some separation of the darker bases at the horizon,
        // particularly across neighbouring thunderheads and torn skirts.
        float storm=smooth((c.rain-.58f)*.97f);
        if(c.kind>.5f&&c.beam<.32f&&c.depth>210.f)storm=std::max(storm,.63f);
        haze+=.24f*(1.f-haze)*storm;
        if(storm>0.f&&c.kind<.5f)
            fade+=storm*(1.f-smooth((range-14250.f)/3250.f)-fade);
        return true;
    }
    static inline bool slab(float p,float v,float size,float& a,float& b) {
        float recip=1.f/(std::abs(v)<1.e-10f?1.e-10f:v);
        float t0=-p*recip,t1=(size-p)*recip;
        a=std::max(a,std::min(t0,t1)); b=std::min(b,std::max(t0,t1));
        return a<b;
    }
    // Smoothly bounded rational approximation to 1-exp(-tau).
    static inline float opacity(float t) {
        float u=t*(1+t*(.5f+t*(.16666667f+t*.04166667f)));
        return u/(1+u);
    }
    inline float density(Vec3 p) const {
        if(!cloudflow::inside(p.x,p.y,p.z))return 0;
        auto f=cloudflow::transport(flow,p.x,p.y,p.z);
        auto feed=brick->sample(f.feed);
        auto turn=(f.blend>.003f||flow.kind>.5f)?brick->sample(f.turn):feed;
        auto group=flow.kind==0.f?brick->sample(cloudflow::towers(flow,p.x,p.y,p.z)):feed;
        return cloudflow::mass(flow,f,feed,turn,group);
    }
    void traceRain(Vec3 ray,float visibility,float& tau,float& moment) const {
        auto span=cloudflow::rainChord(shower,flow,ray.x,ray.y,ray.z);
        if(span.water<=0.f)return;
        float t=cloudflow::showerOptics(span,brick->sample(span.broad).eddy,
                                       brick->sample(span.fine).eddy)*fade*visibility;
        tau+=t;
        moment+=t/(span.range+180.f);
    }
    void trace(Vec3 ray,Vec3& rgb,float& alpha,uint32_t& depth) const {
        auto v=local(ray);
        float a=0,b=32000;
        if(!slab(origin.z-low,v.z,height,a,b)||!slab(origin.x+radius,v.x,2*radius,a,b)||
           !slab(origin.y+radius,v.y,2*radius,a,b))return;
        float inc=std::max({std::abs(v.z),std::abs(v.x)*.58f,std::abs(v.y)*.58f});
        float stride=.065f+unit((range-2200.f)/6600.f)*.056f;
        float step=stride/inc;
        if(flow.kind<.5f)step=std::min(step,37.f+range*.005f);
        else step=std::min(step,flow.kind<1.5f?58.f:92.f);
        float phaseSun=unit(ray.x*sun.x+ray.y*sun.y+ray.z*sun.z);
        float forward=sq(sq(sq(phaseSun)));
        float fwd=.33f*forward+.52f*sq(sq(forward));
        float t=1,light=0,first=0;
        for(float d=a;d<b;d+=step){
            float ds=std::min(b-d,step);
            Vec3 p=add(origin,scale(v,d+.5f*ds));
            float mass=density(p);
            if(mass<=.0001f)continue;
            float opacityStep=opacity(k*ds*mass);
            // Integrate the moving material near the ray, then continue
            // through the broad envelope. No baked solar direction.
            float optical=0.f;
            if(flow.kind==0.f){
                optical=.080f*density(add(p,scale(lightDir,.040f)))
                       +.220f*density(add(p,scale(lightDir,.190f)));
                Vec3 sp=add(p,scale(lightDir,.30f));
                optical+=cloudflow::sunTail(sp.x,sp.y,sp.z,lightDir.x,lightDir.y,lightDir.z);
            }else if(flow.kind>.5f&&flow.kind<1.5f){
                optical=cloudflow::sunTail(p.x,p.y,p.z,lightDir.x,lightDir.y,lightDir.z);
            }
            float transmitted=1.f/(1.f+1.22f*optical*sunStep);
            float source=cloudflow::sourceLight(flow,p.z,transmitted,fwd)*cloudflow::showerShade(shower.rate,p.z);
            light+=t*opacityStep*source;
            t*=1.f-opacityStep;
            if(!first&&t<.97f)first=d+.5f*ds;
            if(t<.022f)break;
        }
        float coverage=(1-t)*fade;
        if(coverage<.0005f)return;
        float l=cloudflow::radiance(light/(1-t));
        // Cool skylight in the interior, warmer on directly lit faces.
        Vec3 colour{unit(.775f+(1.03f*l-.815f)*haze),unit(.827f+(l-.818f)*haze),
                    unit(.862f+(.78f*l-.643f)*haze)};
        if(sun.moving){
            float day=daylight;
            colour={unit(colour.x*(.045f+.955f*day+.33f*l*warm)),
                    unit(colour.y*(.065f+.935f*day+.035f*l*warm)),
                    unit(colour.z*(.14f+.86f*day-.26f*warm))};
        }
        float weight=coverage*(1.f-alpha);
        rgb=add(rgb,scale(colour,weight));alpha+=weight;
        if(!depth&&alpha>.002f)depth=std::max(1u,unsigned(first>0?first:(a+b)*.5f));
    }
};

struct Pass {
    ViewCam cam;
    int width,rows;
    float tanV;
    std::vector<Projected> cells;
    uint32_t* rgba;
    uint32_t* distance;
    static constexpr int band=8;
    struct Pixel {
        Vec3 ray,rgb;
        float alpha;
        uint32_t d;
        float rain,moment;
    };
    void run(int stripe) const {
        int top=stripe*band,bottom=std::min(top+band,rows);
        // A row at a time keeps all the accumulators local. Restrict the
        // inner loops to projected cell bounds and group reads by brick.
        std::vector<Pixel> row(width);
        for(int y=top;y<bottom;y++){
            Vec3 r=add(cam.front,scale(cam.up,tanV*(1-(y+.5f)*2/rows)));
            for(int x=0;x<width;x++){
                Vec3 ray=add(r,scale(cam.right,cam.tanH*((x+.5f)*2/width-1)));
                ray=scale(ray,1.f/std::sqrt(dot3(ray,ray)));
                row[x]={ray,{},0,0,0,0};
            }
            for(const auto& q:cells){
                if(y<q.top||y>=q.bottom)continue;
                for(int x=q.left;x<q.right;x++){
                    auto& p=row[x];
                    if(p.alpha>=.988f)continue;
                    float before=p.alpha;
                    q.trace(p.ray,p.rgb,p.alpha,p.d);
                    if(q.shower.rate>0.f){
                        float visible=1.f-(q.shower.z>0.f?p.alpha:before);
                        q.traceRain(p.ray,visible,p.rain,p.moment);
                    }
                }
            }
            for(int x=0;x<width;x++){
                const auto& p=row[x];
                auto byte=[](float f){return uint32_t(255*unit(f)+.5f);};
                rgba[y*width+x]=byte(p.rgb.x)|(byte(p.rgb.y)<<8)|(byte(p.rgb.z)<<16)|(byte(p.alpha)<<24);
                // RG retain the first cloud hit in metres. BA encode rain
                // opacity and square-root range, with precision near the eye.
                uint32_t rain=p.rain>0.f?(byte(Projected::opacity(p.rain))<<16)|
                    (byte(cloudflow::showerRange(p.rain,p.moment))<<24):0;
                distance[y*width+x]=p.d|rain;
            }
        }
    }
};
} // volume

inline void renderVolume(const ViewCam& cam,float aspect,const Field& cells,Image& rgba,Image& depth,bool clearHaze=false){
    depth.w=rgba.w;depth.h=rgba.h;
    const size_t count=size_t(rgba.w)*rgba.h;
    rgba.pixels.assign(count,0);depth.pixels.assign(count,0);
    if(!count||cells.empty()||cam.tanH<=0||aspect<=0)return;
    const auto& library=volume::library();
    volume::Pass pass{cam,rgba.w,rgba.h,cam.tanH/aspect,{},rgba.pixels.data(),depth.pixels.data()};
    for(const auto& c:cells){
        volume::Projected q;
        if(q.setup(cam,c,library,rgba.w,rgba.h,pass.tanV,clearHaze))pass.cells.push_back(q);
    }
    if(pass.cells.empty())return;
    std::sort(pass.cells.begin(),pass.cells.end(),[](auto& a,auto& b){return a.range<b.range;});
    const int stripes=(rgba.h+pass.band-1)/pass.band;
#ifdef __APPLE__
    dispatch_apply_f(stripes,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),&pass,[](void* d,size_t i) {
        static_cast<volume::Pass*>(d)->run(int(i));
    });
#else
    for(int i=0;i<stripes;i++)pass.run(i);
#endif
}
} // soaring
