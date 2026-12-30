// Portable depth-buffered fallback. Geometry is binned in parallel, then
// each worker owns an independent tile. Textures are sampled once per
// visible pixel after occlusion, using perspective-correct barycentrics.
#include "Scene.hpp"
#include "ClubDetail.hpp"
#include "DayFrame.hpp"
#include "Chalk.hpp"
#include "FieldWind.hpp"
#include "Skyline.hpp"
#include <type_traits>
#ifdef __APPLE__
#include <dispatch/dispatch.h>
#endif
namespace {
constexpr int tile=48;
#ifdef __APPLE__
constexpr int lanes=8;
#else
constexpr int lanes=1;
#endif
constexpr float clipZ=.045f, pi=3.14159265f;
using P=Vec3;
inline P operator+(P a,P b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline P operator-(P a,P b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline P operator*(P a,float t){return {a.x*t,a.y*t,a.z*t};}
inline P operator*(P a,P b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
inline float dot(P a,P b){return a.x*b.x+a.y*b.y+a.z*b.z;}
constexpr P horizon{.775f,.827f,.862f};
constexpr int portrait=-2,filament=-1,foliage=6,brick=7,road=23;
inline bool glassKind(int kind){return kind==4||kind==5;}
inline const Image& level(const Image& base,const std::vector<Image>& chain,float scale){
    // Nearest mip in log space, no per-fragment log2.
    if(scale<1.44f||chain.empty())return base;
    int n=scale<2.88f?0:scale<5.76f?1:scale<11.52f?2:scale<23.04f?3:scale<46.08f?4:5;
    return chain[std::min(n,int(chain.size())-1)];
}
inline uint32_t texel(const Image& t,float u,float v){
    return t.pixels[std::clamp(int(t.h*v),0,t.h-1)*t.w+std::clamp(int(t.w*u),0,t.w-1)];
}
inline uint32_t blendBytes(uint32_t a,uint32_t b,unsigned t){
    constexpr uint32_t m=0xff00ffu;
    uint32_t rb=(a&m)*(256-t)+(b&m)*t,ga=((a>>8)&m)*(256-t)+((b>>8)&m)*t;
    return ((rb>>8)&m)|(ga&0xff00ff00u);
}
inline uint32_t cutout(const Image& t,float u,float v){
    // Atlas tiles have gutters except when only a few texels remain.
    float x=u*t.w-.5f,y=v*t.h-.5f;
    int i=std::clamp(int(x),0,t.w-2),j=std::clamp(int(y),0,t.h-2);
    unsigned q=unsigned(std::clamp((x-i)*256.f,0.f,255.f)),r=unsigned(std::clamp((y-j)*256.f,0.f,255.f));
    auto a=t.pixels.data()+j*t.w+i,b=a+t.w;
    return blendBytes(blendBytes(a[0],a[1],q),blendBytes(b[0],b[1],q),r);
}
inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline uint32_t pack(P p){
    return uint32_t(255*sat(p.x)+.5f)|(uint32_t(255*sat(p.y)+.5f)<<8)|
        (uint32_t(255*sat(p.z)+.5f)<<16)|0xff000000u;
}
inline P unpack(uint32_t a){
    return P{float(a&255),float((a>>8)&255),float((a>>16)&255)}*(1/255.f);
}
inline P sample(const Image& img,float u,float v){
    float x=sat(u)*(img.w-1),y=sat(v)*(img.h-1);
    int i=int(x),j=int(y),k=std::min(i+1,img.w-1);
    float a=x-i,b=y-j;
    const uint32_t *lo=img.pixels.data()+j*img.w,*hi=lo+(j<img.h-1?img.w:0);
    return (unpack(lo[i])*(1-a)+unpack(lo[k])*a)*(1-b)+
           (unpack(hi[i])*(1-a)+unpack(hi[k])*a)*b;
}
inline float mirror(float u){return 1-std::abs(2*(u*.5f-std::floor(u*.5f))-1);}
// Fast atan2 for equirectangular sky lookup.
inline float angle(float y,float x){
    float a=std::abs(x),b=std::abs(y),r=std::min(a,b)/std::max(1e-10f,std::max(a,b)),q=r*r;
    float t=r*(.999866f+q*(-.3302995f+q*(.180141f+q*(-.085133f+.0208351f*q))));
    t=b>a?pi*.5f-t:t;
    t=x<0?pi-t:t;
    return y<0?-t:t;
}
struct V { float x,y,z,u,v; P c; float visibility=1.f,wall=0.f; };
struct Tri { V a,b,c; int x0,y0,x1,y1; int material; };
struct Bin {
    std::vector<Tri> triangles;
    std::vector<std::vector<int>> lists;
};
struct Span {const Vertex* v; int start,count,band;const uint32_t* target;};
struct Scratch {
    Bin bins[lanes];
    std::vector<Span> spans;
};
template<bool rotated>
struct Draw {
    const Scene &s; Image &out; Scratch &work;
    const soaring::DayFrame& wx;
    int nx,ny,nt;
    float cx,cy,f;
    // Coordinates are in the doubled target. A tile crossed by JM uses
    // a second rotated 2x2 pattern *inside* each of its four subpixels.
    // Expand bin bounds once to include all four passes, including tips
    // narrower than a single sample. Each pass resolves its own occlusion.
    static constexpr float offset=rotated?.375f:0.f;
    static float subX(int row,int phase){
        if(!rotated)return 0.f;
        if(phase<0)return (row&1)?-.25f:.25f;
        constexpr float x[]={-.125f,.375f,-.375f,.125f};
        return x[phase];
    }
    static float subY(int col,int phase){
        if(!rotated)return 0.f;
        if(phase<0)return (col&1)?.25f:-.25f;
        constexpr float y[]={-.375f,-.125f,.125f,.375f};
        return y[phase];
    }
    V project(V a) const {
        a.z=1/a.z; a.x=cx+a.x*(f*a.z); a.y=cy-a.y*(f*a.z);
        return a;
    }
    void projected(Bin& bin,V a,V b,V c,int material) const {
        a=project(a); b=project(b); c=project(c);
        if(material<=1 && (b.x-a.x)*(c.y-a.y)>=(b.y-a.y)*(c.x-a.x))return;
        float left=std::min({a.x,b.x,c.x}),right=std::max({a.x,b.x,c.x});
        float top=std::min({a.y,b.y,c.y}),bottom=std::max({a.y,b.y,c.y});
        int x0=int(std::ceil(std::max(0.f,left-offset))),y0=int(std::ceil(std::max(0.f,top-offset)));
        int x1=int(std::floor(std::min(float(out.w-1),right+offset)));
        int y1=int(std::floor(std::min(float(out.h-1),bottom+offset)));
        if(x0>x1||y0>y1)return;
        int n=int(bin.triangles.size());
        bin.triangles.push_back({a,b,c,x0,y0,x1,y1,material});
        for(int j=y0/tile;j<=y1/tile;j++)
            for(int i=x0/tile;i<=x1/tile;i++)bin.lists[j*nx+i].push_back(n);
    }
    void emit(Bin& bin,V a,V b,V c,int material) const {
        // A close camera can clip one corner of a large ground triangle
        // millions of pixels away. Bound the projection *before* division
        // or 32-bit screen barycentrics lose several metres of depth.
        float sx=(cx+3.f)/f,sy=(cy+3.f)/f;
        auto outside=[&](const V& p){
            return std::abs(p.x)>2*sx*p.z||std::abs(p.y)>2*sy*p.z;
        };
        if(!outside(a)&&!outside(b)&&!outside(c)){
            projected(bin,a,b,c,material);return;
        }
        auto code=[&](const V& v){
            float dx=sx*v.z,dy=sy*v.z;
            return (v.x < -dx) | ((v.x > dx)<<1) | ((v.y < -dy)<<2) | ((v.y > dy)<<3);
        };
        if(code(a)&code(b)&code(c))return;
        V buffer[2][8]={{a,b,c}};
        int n=3;
        for(int k=0;k<4&&n>=3;k++){
            auto side=[&](const V& v){return (k<2?sx:sy)*v.z+((k&1)?1.f:-1.f)*(k<2?v.x:v.y);};
            auto* src=buffer[k&1];auto* dst=buffer[1-(k&1)];int count=0;
            for(int j=0;j<n;j++){
                V l=src[j],r=src[(j+1)%n];
                float dl=side(l),dr=side(r);
                if(dl>=0)dst[count++]=l;
                if((dl<0&&dr>0)||(dl>0&&dr<0)){
                    if(dl<0){std::swap(l,r);std::swap(dl,dr);}
                    float t=dl/(dl-dr);
                    dst[count++]={l.x+(r.x-l.x)*t,l.y+(r.y-l.y)*t,l.z+(r.z-l.z)*t,
                        l.u+(r.u-l.u)*t,l.v+(r.v-l.v)*t,l.c+(r.c-l.c)*t,
                        l.visibility+(r.visibility-l.visibility)*t,l.wall+(r.wall-l.wall)*t};
                }
            }
            n=count;
        }
        for(int j=2;j<n;j++)projected(bin,buffer[0][0],buffer[0][j-1],buffer[0][j],material);
    }
    void binning(int lane) const {
        auto &bin=work.bins[lane];
        bin.triangles.clear(); bin.triangles.reserve(nt/lanes/2+4);
        bin.lists.resize(nx*ny);
        for(auto& l:bin.lists)l.clear();
        const auto& cam=s.cam;
        const float architecture=s.buildingScale();
        const float facadeInv2=1.f/(architecture*architecture);
        for(auto span:work.spans){
            int i0=std::max(0,nt*lane/lanes-span.start);
            int i1=std::min(span.count,nt*(lane+1)/lanes-span.start);
            for(int i=i0;i<i1;i++){
                const Vertex *vert=span.v+3*i;
                const float kind=elements::actorMaterial(vert->kind);
                const bool relative=vert->kind>=2||elements::localActor(vert->kind);
                float cover=elements::actorCoverage(vert->kind);
                float presence[3]={cover,cover,cover};
                V p[3]; int material=kind==3.125f?2:crown(kind)?foliage:kind==1.125f?filament:
                    kind==1.5f?brick+(int(vert->n.z)&15):kind==1.75f?road+int(vert->n.z):int(kind);
                if(kind>=1.0703125f&&kind<=1.078125f)material=portrait;
                bool finish=kind>2.05f&&kind<2.5f;
                bool atlas=finish||material==filament||material==3||material>=foliage;
                if(finish)for(auto& v:presence)v=kind;
                if(kind==elements::stalkTag())for(int k=0;k<3;k++)presence[k]=vert[k].n.z;
                if(material==foliage){
                    // Match Metal at the original vertices, including both lobes of
                    // the crown. A triangle midpoint can expose a whole diagonal.
                    uint32_t q=uint32_t(vert->n.z);
                    P n=P{float(q&255),float((q>>8)&255),float(q>>16)}*(2.f/255.f)-P{1,1,1};
                    int layer=int(8*vert->n.x)&3;
                    for(int j=0;j<3;j++){
                        P r=vert[j].p-cam.eye;
                        presence[j]=elements::crownView(dot(r,n),dot(r,r),layer==2,layer==3);
                    }
                    if(presence[0]+presence[1]+presence[2]<=0.f)continue;
                }
                for(int k=0;k<3;k++){
                    auto &v=vert[k]; P r=relative?v.p:v.p-cam.eye;
                    if(vert->kind<2.f||vert->kind>=5.75f)r=r-cam.residual;
                    P tint=v.c;
                    if(elements::carGlass(kind)){
                        float h=std::min(.48f,v.c.z>=.5f?v.c.z-.5f:v.c.z);
                        float t=(kind==elements::frontGlass()?.099f:.063f)+.329f*h;
                        tint=P{t,t+.038f,t+.066f};
                    }
                    float wall=0.f;
                    if(material==portrait||kind==launchview::Crew::cloth||kind==launchview::Crew::flesh||
                       kind==1.0859375f){
                        // Match the Metal atlas and unpack dye before perspective
                        // interpolation. The software path shades at vertices.
                        bool skin=kind==1.07421875f||kind==launchview::Crew::flesh;
                        if(material==portrait){
                            unsigned dye=unsigned(v.c.z*16777216.f);
                            if(s.clubs&&s.clubs->softwareCrew)tint=unpack(dye)*(255.f/64.f);
                            else tint=skin?P{.73f,.53f,.43f}:kind==1.078125f?P{.09f,.12f,.14f}:P{.22f,.29f,.36f};
                        }
                        P n=v.n;
                        float sun=sat(dot(n,{cam.sun.x,cam.sun.y,cam.sun.z}))*sat(9.f*cam.sun.z);
                        float hemi=(.5f+.5f*n.z);
                        P fill{.445f+.263f*hemi,.447f+.289f*hemi,.455f+.35f*hemi};
                        tint=tint*(fill*(skin?.872f:.824f)+P{.505f,.449f,.337f}*sun);
                    }
                    if(kind==1.5f&&v.n.z>=4096.f){
                        unsigned tag=unsigned(v.n.z);
                        auto k=skylight::masonryLight(tag,cam.sun.x,cam.sun.y,cam.sun.z);
                        tint=tint*P{k.r,k.g,k.b};
                        wall=float((tag>>4)&255u);
                    }
                    if(span.band){
                        const bool facade=(span.band==2||span.band==8)&&(kind==1.5f||kind==1.f);
                        presence[k]*=elements::arrival(span.band,dot(r,r)*(facade?facadeInv2:1.f),s.quality.range);
                        if(material==foliage&&span.band==3&&(int(v.n.x*8)&3)==3)
                            presence[k]*=elements::arrival(7,dot(r,r),s.quality.range);
                    }
                    if(wx.active && material==0){
                        // Strip off the two imaginary shade layers in this
                        // mode, retaining the slope under the shared sun.
                        float a=1.07f+.65f*elements::ease(wx.sun.z*6.f)*(dot(v.n,P{wx.sun.x,wx.sun.y,wx.sun.z})-wx.sun.z);
                        tint=P{a*1.055f,a,a*.917f+.045f};
                    }
                    if(span.target){
                        uint32_t q=span.target[3*i+k];
                        float shift=q?elements::promotion(r.x*r.x+r.y*r.y):0.f;
                        if(shift>0){
                            r.z+=shift*elements::riseToFar(q);
                            float a=elements::farLight(q,wx.sun.x,wx.sun.y,wx.sun.z,wx.active);
                            tint=tint*(1.f-shift)+P{a*1.055f,a,a*.917f+.045f}*shift;
                        }
                    }
                    if(material==filament){
                        uint32_t q=uint32_t(v.n.z);
                        P t=P{float(q&255),float((q>>8)&255),float(q>>16)}*(2.f/255.f)-P{1,1,1};
                        P axis{t.y*r.z-t.z*r.y,t.z*r.x-t.x*r.z,t.x*r.y-t.y*r.x};
                        float pixel=std::max(.045f,dot(r,cam.front))/f;
                        float width=(v.n.y+.5f*pixel)/std::max(.00001f,std::sqrt(dot(axis,axis)));
                        r=r+axis*(v.n.x>0?width:-width);
                    }else if(material==foliage){
                        auto d=elements::bend(s.breeze,v.p.x,v.p.y,.125f*crownLever(kind),dot(r,r));
                        r.x+=d.x;r.y+=d.y;tint=tint*d.shade;
                    }
                    p[k]={dot(r,cam.right),dot(r,cam.up),dot(r,cam.front),
                        atlas?v.n.x:v.p.x*(1.f/24000),atlas?v.n.y:1-v.p.y*(1.f/9000),tint,presence[k],wall};
                    if(material==portrait){p[k].u=v.c.x;p[k].v=v.c.y;}
                }
                if(span.band&&presence[0]+presence[1]+presence[2]<.001f)continue;
                if(elements::waterMark(kind)){
                    for(int k=0;k<3;k++){
                        p[k].u=vert[k].n.z;
                        p[k].c=vert[k].c*std::max(.09f,sat(.26f+cam.sun.z*1.46f));
                    }
                }else if(glassKind(material)){
                    // Store the reflected colour and Fresnel term in the same
                    // varying slots as tint/UV. Keep only the nearest shell.
                    for(int k=0;k<3;k++){
                        P n=vert[k].n,r=vert[k].p;
                        r=r*(1.f/std::sqrt(std::max(1e-12f,dot(r,r))));
                        n=n*(1.f/std::sqrt(std::max(1e-12f,dot(n,n))));
                        P refl=r-n*(2*dot(n,r));
                        float a=sat(1.f-std::abs(dot(n,r))),fres=a*a*a*a*a;
                        float sun=sat(dot(refl,P{cam.sun.x,cam.sun.y,cam.sun.z}));
                        float flare=std::pow(sun,150.f)*(wx.active?wx.beam:1.f);
                        p[k].u=std::min(.87f,(material==5?.39f:(vert[k].c.x>=.74f?.24f:.048f))+.52f*fres+.35f*flare);
                        p[k].c=vert[k].c*.43f+sky(refl,1)*.57f+P{1,.91f,.77f}*(.5f*flare);
                    }
                }
                if(p[0].z>=clipZ&&p[1].z>=clipZ&&p[2].z>=clipZ) {
                    emit(bin,p[0],p[1],p[2],material);
                } else if(p[0].z>=clipZ||p[1].z>=clipZ||p[2].z>=clipZ){
                    V q[4]; int n=0;
                    for(int j=0;j<3;j++){
                        V a=p[j],b=p[(j+1)%3];
                        if(a.z>=clipZ)q[n++]=a;
                        if((a.z>=clipZ)!=(b.z>=clipZ)){
                            if(a.z>b.z)std::swap(a,b);
                            float t=(clipZ-a.z)/(b.z-a.z);
                            q[n++]={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,clipZ,
                                a.u+(b.u-a.u)*t,a.v+(b.v-a.v)*t,a.c+(b.c-a.c)*t,
                                a.visibility+(b.visibility-a.visibility)*t,a.wall+(b.wall-a.wall)*t};
                        }
                    }
                    for(int j=2;j<n;j++)emit(bin,q[0],q[j-1],q[j],material);
                }
            }
        }
    }
    P throughCloud(P background,float u,float v,float d=0) const {
        uint32_t rgba=cutout(wx.colour,u,v);
        if(!(rgba>>24))return background;
        if(d>0){
            auto front=texel(wx.range,u,v)&65535u;
            if(!front||d<=float(front))return background;
        }
        return background*(1-float(rgba>>24)/255.f)+unpack(rgba);
    }
    float sunAt(P p) const {
        float u=(p.x-wx.sx*p.z-wx.west)*wx.inv;
        float v=(p.y-wx.sy*p.z-wx.south)*wx.inv;
        if(std::abs(u-.5f)>.499f||std::abs(v-.5f)>.499f)return 1.f;
        float feather=sat((.5f-std::max(std::abs(u-.5f),std::abs(v-.5f)))*12.f);
        return 1.f-feather*(1.f-(cutout(wx.shade,u,v)&255u)*(1.f/255.f));
    }
    P sky(P ray,float len,float u=-1,float v=-1) const {
        if(wx.active){
            P r=ray*(1.f/len);
            auto sky=skylight::dome(r.x,r.y,r.z,s.cam.eye.z,wx.sun.x,wx.sun.y,wx.sun.z);
            P base{sat(sky.r),sat(sky.g),sat(sky.b)};
            elements::Trace jet{};
            if(wx.sun.z>0.f&&s.trafficSky.count&&r.z>.032f)
                jet=elements::track(s.trafficSky,r.x,r.y,r.z,1.f/f);
            const P ink=P{.99f,1,1.025f}*jet.light;
            P marked=jet.trail?base:base+(ink-base)*jet.opacity;
            // An arrival may be closer than the first bank of altocumulus.
            // Do not let that bank hide the fuselage in front of it.
            auto combined=[&](float a,float b){
                uint32_t fog=cutout(wx.colour,a,b);
                float alpha=float(fog>>24)/255.f;
                P background=base*(1.f-alpha)+unpack(fog);
                if(jet.opacity<=0.f)return background;
                if(jet.range<(texel(wx.range,a,b)&65535u))
                    return background+(ink-background)*jet.opacity;
                float trans=jet.trail?elements::wakeTransmission(alpha):1.f;
                return background+(ink-base)*(jet.opacity*(1.f-alpha)*trans);
            };
            if(u>=0)return combined(u,v);
            // Reflection rays do not follow screen coordinates. Use the
            // exact volume where it projects and sky radiance elsewhere.
            float z=dot(s.cam.front,r);
            if(z<=.01f)return marked;
            u=.5f+dot(s.cam.right,r)*f/(out.w*z);
            v=.5f-dot(s.cam.up,r)*f/(out.h*z);
            if(u<=0||u>=1||v<=0||v>=1)return marked;
            float t=sat((.5f-std::max(std::abs(u-.5f),std::abs(v-.5f)))*14.f);
            return marked+(combined(u,v)-marked)*t;
        }
        float alpha=sat(ray.z/len*6);
        if(alpha<=0)return horizon;
        elements::Trace streak{};
        if(s.trafficSky.count&&ray.z>.032f*len){
            float inv=1/len;
            streak=elements::track(s.trafficSky,ray.x*inv,ray.y*inv,ray.z*inv,1.f/f);
        }
        P rgb={.29f,.51f,.80f};
        if(!s.sky.pixels.empty()){
            ray.x-=ray.z*s.cloudX/1800.f;
            ray.y-=ray.z*s.cloudY/1800.f;
            float u=.5f+angle(ray.x,ray.y)*(.5f/pi);
            float v=.5f-angle(ray.z,std::sqrt(ray.x*ray.x+ray.y*ray.y))/pi;
            rgb=sample(s.sky,u,v);
        }
        if(streak.opacity>0){
            float clear=elements::skyOpening(rgb.x,rgb.y,rgb.z);
            rgb=rgb+(P{.99f,1,1.025f}*streak.light-rgb)*(clear*streak.opacity);
        }
        return horizon+(rgb-horizon)*(alpha*(2-alpha));
    }
    void raster(int id,int phase,uint8_t* covered=nullptr) const {
        struct Pixel { float depth,b,c; uint32_t leaf; const Tri* tri; };
        Pixel pixels[tile*tile];
        // Keep one translucent leaf or fine line in front of the depth buffer. Deeper
        // foliage still uses midpoint coverage. No draw-order dependency
        // and no temporal dither, even for a stationary view through a gap.
        struct Fringe { Pixel front; float opacity; };
        Fringe fringe[tile*tile];
        for(auto& q:fringe)q.front.depth=0;
        auto accept=[&](Pixel* px,Pixel candidate,float opacity){
            if(opacity<.025f)return false;
            if(opacity>=.985f)return true;
            auto &q=fringe[px-pixels];
            if(candidate.depth>q.front.depth){
                if(q.front.depth>px->depth&&q.opacity>=.5f)*px=q.front;
                q={candidate,opacity};
                return false;
            }
            return opacity>=.5f&&candidate.depth<q.front.depth;
        };
        struct Glass { float depth,alpha; P rgb; };
        Glass glass[tile*tile];
        bool hasGlass=false;
        for(auto& px:pixels)px.depth=0;
        int x0=(id%nx)*tile,y0=(id/nx)*tile;
        int x1=std::min(out.w,x0+tile),y1=std::min(out.h,y0+tile);
        for(auto& bin:work.bins)for(int index:bin.lists[id]){
            const Tri &t=bin.triangles[index];
            if(glassKind(t.material)&&!hasGlass){
                for(auto& g:glass)g.depth=0;
                hasGlass=true;
            }
            const auto &a=t.a,&b=t.b,&c=t.c;
            float bx=b.x-a.x,by=b.y-a.y,xc=c.x-a.x,yc=c.y-a.y;
            float det=bx*yc-by*xc;
            if(std::abs(det)<1e-6f)continue;
            float inv=1/det;
            const Image* plant=nullptr;
            const Image* lower=nullptr;
            unsigned mixLevel=0;
            if(t.material>=brick&&t.material<road){
                float uvArea=std::abs((b.u-a.u)*(c.v-a.v)-(b.v-a.v)*(c.u-a.u));
                auto sizeSq=[&](float x,float y){
                    float u=((b.u-a.u)*x+(c.u-a.u)*y)*inv;
                    float v=((b.v-a.v)*x+(c.v-a.v)*y)*inv;
                    return u*u+v*v;
                };
                float area=std::max(uvArea*std::abs(inv),.4f*std::max(sizeSq(yc,-by),sizeSq(-xc,bx)));
                float lod=std::clamp(.5f*std::log2(std::max(1.f,348160.f*area)),0.f,float(s.houseMips.size()));
                int lo=int(lod);
                plant=lo?&s.houseMips[lo-1]:&s.masonry;
                if(lo<int(s.houseMips.size())){
                    lower=&s.houseMips[lo];
                    mixLevel=unsigned((lod-lo)*256.f);
                }
            }else if(t.material==foliage){
                float uvArea=std::abs((b.u-a.u)*(c.v-a.v)-(b.v-a.v)*(c.u-a.u));
                float footprint=s.woodland.w*std::sqrt(uvArea*std::abs(inv));
                // Trilinear cutout sampling avoids switching the whole crown to
                // a different silhouette at the nearest mip boundary.
                float lod=std::clamp(std::log2(std::max(1.f,footprint*.965f)),0.f,float(s.treeMips.size()));
                int lo=int(lod);
                plant=lo?&s.treeMips[lo-1]:&s.woodland;
                if(lo<int(s.treeMips.size())){
                    lower=&s.treeMips[lo];mixLevel=unsigned((lod-lo)*256.f);
                }
            }
            int xl=std::max(x0,t.x0),xr=std::min(x1-1,t.x1);
            int yl=std::max(y0,t.y0),yr=std::min(y1-1,t.y1);
            for(int j=yl;j<=yr;j++){
                Pixel *px=pixels+(j-y0)*tile+(xl-x0);
                for(int i=xl;i<=xr;i++,px++){
                    float dx=i+subX(j,phase)-a.x,dy=j+subY(i,phase)-a.y;
                    float vb=(dx*yc-dy*xc)*inv;
                    float vc=(dy*bx-dx*by)*inv;
                    float va=1.f-(vb+vc);
                    if(std::min(va,std::min(vb,vc))<-.00001f)continue;
                    float wb=vb*b.z,wc=vc*c.z;
                    float iz=va*a.z+wb+wc;
                    if(iz<=px->depth)continue;
                    if(t.material>=road&&t.material!=road+43){
                        float rx=(i+subX(j,phase)-cx)/f,ry=(cy-j-subY(i,phase))/f,limit=630.f*iz;
                        if(1.f+rx*rx+ry*ry>=limit*limit)continue;
                    }
                    if(glassKind(t.material)){
                        Glass &g=glass[px-pixels];
                        if(iz>g.depth){
                            float v=wb/iz,w=wc/iz,u=1-v-w;
                            g={iz,a.u*u+b.u*v+c.u*w,a.c*u+b.c*v+c.c*w};
                        }
                    } else if(t.material!=foliage&&t.material!=filament&&
                              (a.visibility<1.f||b.visibility<1.f||c.visibility<1.f)){
                        // A single distant cereal stem should not replace
                        // a full soil sample in the one-sample fallback.
                        float fade=a.visibility+((b.visibility-a.visibility)*wb+(c.visibility-a.visibility)*wc)/iz;
                        uint32_t tex=0;
                        if(t.material>=brick&&t.material<road&&plant){
                            float u=a.u+((b.u-a.u)*wb+(c.u-a.u)*wc)/iz;
                            float v=a.v+((b.v-a.v)*wb+(c.v-a.v)*wc)/iz;
                            int id=t.material-brick;
                            float span=(2048.f/plant->w)*(1.f+mixLevel/256.f);
                            u=((id&3)+elements::tilePoint(u,span))*.25f;
                            v=((id>>2)+elements::tilePoint(v,span))*.25f;
                            tex=cutout(*plant,u,v);
                            if(lower&&mixLevel)tex=blendBytes(tex,cutout(*lower,u,v),mixLevel);
                        }
                        Pixel ghost{iz,wb,wc,tex,&t};
                        if(accept(px,ghost,fade))*px=ghost;
                    } else if(t.material==filament){
                        float u=a.u+((b.u-a.u)*wb+(c.u-a.u)*wc)/iz;
                        float opacity=elements::lineCoverage(u,a.v*f*iz)*
                              (a.visibility+((b.visibility-a.visibility)*wb+(c.visibility-a.visibility)*wc)/iz);
                        Pixel line{iz,wb,wc,0,&t};
                        if(accept(px,line,opacity))*px=line;
                    } else if(plant){
                        float u=a.u+((b.u-a.u)*wb+(c.u-a.u)*wc)/iz;
                        float v=a.v+((b.v-a.v)*wb+(c.v-a.v)*wc)/iz;
                        if(t.material>=brick&&t.material<road){
                            int id=t.material-brick;
                            float span=(2048.f/plant->w)*(1.f+mixLevel/256.f);
                            u=((id&3)+elements::tilePoint(u,span))*.25f;
                            v=((id>>2)+elements::tilePoint(v,span))*.25f;
                        }
                        uint32_t leaf=cutout(*plant,u,v);
                        if(lower&&mixLevel)leaf=blendBytes(leaf,cutout(*lower,u,v),mixLevel);
                        if(t.material==foliage){
                            float view=a.visibility+((b.visibility-a.visibility)*wb+(c.visibility-a.visibility)*wc)/iz;
                            if(view<=0)continue;
                            if(iz>1.f/245.f && s.treeMips.size()>=2){
                                float rx=(i-cx)/f,ry=(j-cy)/f;
                                float d=std::sqrt(1.f+rx*rx+ry*ry)/iz;
                                unsigned weight=unsigned(77.f*elements::ease((245.f-d)/190.f));
                                if(weight)leaf=blendBytes(leaf,cutout(s.treeMips[1],u,v),weight);
                            }
                            float opacity=elements::crownCoverage(view,u,v,(leaf>>24)*(1.f/255.f),((leaf>>8)&255u)*(1.f/255.f));
                            if(!accept(px,{iz,wb,wc,leaf,&t},opacity))continue;
                        }else if((leaf>>24)<92)continue;
                        *px={iz,wb,wc,leaf,&t};
                    } else *px={iz,wb,wc,0,&t};
                }
            }
        }
        const auto& cam=s.cam;
        const P sunVector{cam.sun.x,cam.sun.y,cam.sun.z};
        // Cull the small number of overlapping translucent parcels per tile.
        struct Patch {const plumes::Puff* p;float x,y,invX,invY;};
        Patch wisps[plumes::Field::capacity];
        int count=0;
        for(int n=0;n<s.hints.count;n++){
            const auto& q=s.hints.p[n];
            float k=f/q.z,xx=cx+k*q.x,yy=cy-k*q.y,rx=k*q.r,ry=rx*q.stretch;
            if(xx+rx>x0&&xx-rx<x1&&yy+ry>y0&&yy-ry<y1)
                wisps[count++]={&q,xx,yy,1.f/rx,1.f/ry};
        }
        float sunlit=wx.active?wx.beam:1.f;
        if(!wx.active&&!s.detail.pixels.empty()){
            float x=(cam.eye.x-s.cloudX)*.000119f,y=(cam.eye.y-s.cloudY)*.000119f;
            float cloud=unpack(cutout(s.detail,x-std::floor(x),y-std::floor(y))).x;
            sunlit=.55f+.45f*elements::ease((cloud-.28f)*2.5f);
        }
        for(int j=y0;j<y1;j++){
            P base[2]={cam.front+cam.up*((cy-j-subY(0,phase))/f),cam.front+cam.up*((cy-j-subY(1,phase))/f)};
            for(int i=x0;i<x1;i++){
                auto &px=pixels[(j-y0)*tile+(i-x0)];
                P ray=base[rotated?(i&1):0]+cam.right*((i+subX(j,phase)-cx)/f);
                float len=std::sqrt(dot(ray,ray));
                auto shade=[&](const Pixel& px){
                P colour;
                if(px.depth>0){
                    const auto& t=*px.tri;
                    float z=1/px.depth,b=px.b*z,c=px.c*z,a=1-(b+c);
                    P lit=t.a.c*a+t.b.c*b+t.c.c*c;
                    if(t.material==2&&t.a.visibility>2.05f&&!s.detail.pixels.empty()){
                        float u=t.a.u*a+t.b.u*b+t.c.u*c,v=t.a.v*a+t.b.v*b+t.c.v*c;
                        float x=u*.307f,y=v*.307f;
                        const auto& grain=level(s.detail,s.detailMips,z/f*4250.f);
                        float fine=unpack(cutout(grain,u-std::floor(u),v-std::floor(v))).x;
                        float broad=unpack(cutout(s.detail,x-std::floor(x),y-std::floor(y))).y;
                        auto skin=elements::cockpitFinish(t.a.visibility,u,v,fine,broad);
                        lit=lit*skin.gain+P{1,.955f,.872f}*skin.dust;
                    }else if(t.material==portrait&&s.clubs&&s.clubs->softwareCrew){
                        float u=t.a.u*a+t.b.u*b+t.c.u*c,v=t.a.v*a+t.b.v*b+t.c.v*c;
                        lit=lit*unpack(cutout(*s.clubs->softwareCrew,u,v));
                    }else if(t.material==3&&!s.dials.pixels.empty()){
                        lit=lit*sample(s.dials,t.a.u*a+t.b.u*b+t.c.u*c,t.a.v*a+t.b.v*b+t.c.v*c);
                    }else if(t.material==0&&!s.ground.pixels.empty()){
                        float u=t.a.u*a+t.b.u*b+t.c.u*c;
                        float v=t.a.v*a+t.b.v*b+t.c.v*c;
                        float foot=(z/f)/std::sqrt(std::max(.055f,std::abs(ray.z)/len));
                        const auto &soil=level(s.ground,s.soilMips,foot*(s.ground.w/24000.f)*.88f);
                        float X=u*24000.f,Y=(1-v)*9000.f;
                        float edge=std::max({-X,X-24000.f,-Y,Y-9000.f});
                        float fade=s.regional.pixels.empty()?0.f:sat((edge+280.f)/280.f);
                        P landColour{};
                        if(fade<1.f)landColour=sample(soil,mirror(u),mirror(v));
                        if(fade>0.f){
                            const auto& regional=level(s.regional,s.regionalMips,foot*.088f);
                            float blend=fade*fade*(3.f-2.f*fade);
                            auto [column,row]=reach::atlas(X,Y);
                            P wide=sample(regional,column/10800.f,row/4720.f);
                            float border=sat((skyline::margin(X,Y)+405.f)/382.f);
                            if(border>0.f){
                                float tx,ty;
                                const auto& tile=s.photos.at(X,Y,tx,ty);
                                P rim=sample(tile,tx,ty);
                                float cover=.855f*s.breeze.springCover;
                                if(cover>.001f){
                                    const auto& early=s.photos.at(X,Y,tx,ty,true);
                                    rim=rim*(1.f-cover)+sample(early,tx,ty)*cover;
                                }
                                border*=border*(3.f-2.f*border);
                                wide=wide*(1.-border)+rim*border;
                            }
                            landColour=landColour*(1.f-blend)+wide*blend;
                        }
                        lit=lit*landColour;
                        if(!s.chalkMap.pixels.empty() && X>chalk::west && X<chalk::west+chalk::width &&
                           Y>chalk::north-chalk::height && Y<chalk::north){
                            const auto& fineMap=level(s.chalkMap,s.chalkMips,foot*2.048f);
                            const float distanceFade=sat((3000-z*len)*.001f);
                            P mod=unpack(cutout(fineMap,(X-chalk::west)/chalk::width,(chalk::north-Y)/chalk::height))*(255.f/128.f);
                            lit=lit*(P{1,1,1}+(mod-P{1,1,1})*distanceFade);
                        }
                        float shade=s.shadow.mask(X,Y,cam.eye.z+ray.z*z)*(wx.active?wx.beam:1.f);
                        if(shade>0)lit=lit*P{1-.52f*shade,1-.45f*shade,1-.33f*shade};
                        if(z*len<910.f && !s.detail.pixels.empty()){
                            float x=X*.0108f+Y*.0042f,y=Y*.0108f-X*.0042f;
                            const auto& map=level(s.detail,s.detailMips,foot*5.9f);
                            P g=unpack(cutout(map,x-std::floor(x),y-std::floor(y)));
                            float contrast=.455f*(g.x-.5f)+.14f*(g.y-.5f);
                            if(edge<=0&&z*len<elements::fieldReach()&&!s.cultivation.pixels.empty()){
                                uint32_t plot=texel(s.cultivation,u,v);
                                float footprint=(z/f)/std::max(.08f,std::abs(ray.z)/len);
                                if(((plot>>16)&255)>6 && footprint<4.f){
                                    auto b=fieldlife::sheltered(s.breeze,s.cultivation,X,Y);
                                    contrast+=elements::fieldRelief(b,X,Y,z*len,footprint,
                                      plot&255,(plot>>8)&255,((plot>>16)&255)/255.f,g.y,ray.x/len,ray.y/len);
                                }
                            }
                            if(z*len<elements::fineReach()){
                                float tx=X*.071f-Y*.025f,ty=X*.025f+Y*.071f;
                                const auto& fine=level(s.detail,s.detailMips,foot*38);
                                P m=unpack(cutout(fine,tx-std::floor(tx),ty-std::floor(ty)));
                                contrast+=.405f*(m.x-.5f)*elements::ease((elements::fineReach()-z*len)/110.f);
                            }
                            lit=lit*(1+contrast*(wx.active?.72f:1.f)*sat((910-z*len)*.0025f));
                        }
                        if(s.district.data&&z*len<2690.f){
                            const auto* page=s.district.find(X,Y);
                            if(page){
                                auto probe=[&](const reach::Page* page,float q,float t){
                                    float U=.5f*(q-page->x)+3.5f,V=.5f*(t-page->y)+3.5f;
                                    int i=int(U),j=int(V);auto p=page->map.data()+j*reach::side+i;
                                    auto a=unsigned((U-i)*256),b=unsigned((V-j)*256);
                                    return blendBytes(blendBytes(p[0],p[1],a),blendBytes(p[reach::side],p[reach::side+1],a),b);
                                };
                                auto h=[&](float x,float y){
                                    auto q=s.district.find(x,y);return q?float((probe(q,x,y)>>16)&255)*.125f:0.f;
                                };
                                uint32_t q=probe(page,X,Y);
                                float bank=q&255,route=(q>>8)&255,code=float(q>>24)*(1.f/32.f);
                                float outside=elements::ease((edge+6.f)/11.f);
                                float occ=0,shadow=0;
                                if(outside>0.f||bank<190.f){
                                    shadow=.94f*outside*elements::ease(((q>>16)&255)*.055f);
                                    for(float d:{2.4f,6.3f,12.f,20.f,32.f}){
                                        float m=h(X+cam.sun.x*d,Y+cam.sun.y*d);
                                        shadow=std::max(shadow,skylight::castWeight(m,cam.sun.z*d));
                                    }
                                    if(bank<140.f){
                                        for(float d:{3.f,8.f,16.f,30.f})
                                            occ=std::max(occ,elements::ease((h(X+ray.x*d/len,Y+ray.y*d/len)+ray.z*d/len)*.37f));
                                    }
                                }
                                auto grain=[&](float x,float y,float pitch){
                                    const auto& tex=level(s.detail,s.detailMips,pitch*foot*512.f);
                                    return unpack(cutout(tex,x-std::floor(x),y-std::floor(y))).x;
                                };
                                float fine=grain(.064f*X,.064f*Y,.064f);
                                float broad=grain(.0098f*X,.0098f*Y,.0098f);
                                float glint=bank<144.f?grain(X*.108f-s.breeze.travel*.003f,Y*.108f,.108f):.5f;
                                int index=page->cell(X,Y);
                                unsigned tile=page->pasture[index];
                                float parcel=float(tile&255);
                                auto a=elements::reachLight(s.breeze,X,Y,z*len,foot,ray.x/len,ray.y/len,ray.z/len,
                                    cam.sun.x,cam.sun.y,cam.sun.z,lit.x,lit.y,lit.z,bank,route,code,shadow,occ,
                                    fine,broad,glint,outside,parcel);
                                if(tile&&outside>0.f){
                                    float U=.5f*(X-page->x)+3.5f,V=.5f*(Y-page->y)+3.5f;
                                    const auto* p=page->pasture.data()+int(V)*reach::side+int(U);
                                    auto edgeAt=[&](int j){return (p[j]>>8)*(1.f-(U-int(U)))+(p[j+1]>>8)*(U-int(U));};
                                    float edgeMetres=edgeAt(0)+(edgeAt(reach::side)-edgeAt(0))*(V-int(V));
                                    float relief=0.f;
                                    if(!page->cultivation.empty()){
                                        auto c=page->cultivation.data()+int(V)*reach::side+int(U);
                                        auto row=[&](int j){return c[j]+(c[j+1]-c[j])*(U-int(U));};
                                        relief=row(0)+(row(reach::side)-row(0))*(V-int(V));
                                    }
                                    auto wind=s.breeze;
                                    if(wind.load>0.f)wind.load*=elements::fieldExposure(
                                        h(X-6*wind.east,Y-6*wind.north),h(X-14*wind.east,Y-14*wind.north),h(X-29*wind.east,Y-29*wind.north));
                                    a=elements::pastureLight(wind,a,X,Y,z*len,foot,parcel,edgeMetres,
                                               bank,route,float((q>>16)&255),shadow,fine,broad,outside,relief);
                                }
                                lit={a.r,a.g,a.b};
                            }
                        }
                        auto pad=elements::airside(X,Y);
                        if(pad.u>=0.f&&s.clubGround.w==2304){
                            auto value=s.clubGround.pixels[std::min(4095,int(pad.v))*2304+std::min(2303,int(pad.u))];
                            lit=lit*(1.f-float(value>>24)/255.f)+unpack(value);
                            float paint=pad.main?elements::runwayWhite(X,Y,foot)*.95f:0.f;
                            lit=lit*(1.f-paint)+P{.84f,.834f,.771f}*paint;
                        }
                    }else if(t.material==foliage){
                        lit=lit*unpack(px.leaf)*(255.f/float(px.leaf>>24));
                    }
                    if(t.material>=road){
                        float u=t.a.u*a+t.b.u*b+t.c.u*c,v=t.a.v*a+t.b.v*b+t.c.v*c;
                        // For each perspective-correct coordinate q, differentiate
                        // (q/z) / (1/z) in screen x and y. Use the same projected
                        // width as the GPU even on the banked approach.
                        float bx=t.b.x-t.a.x,by=t.b.y-t.a.y,xc=t.c.x-t.a.x,yc=t.c.y-t.a.y;
                        float dz=z/std::abs(bx*yc-by*xc);
                        auto span=[&](float qa,float qb,float qc,float q){
                            float aa=(qa-q)*t.a.z,db=(qb-q)*t.b.z-aa,dc=(qc-q)*t.c.z-aa;
                            return dz*(std::abs(db*yc-dc*by)+std::abs(dc*bx-db*xc));
                        };
                        float across=span(t.a.u,t.b.u,t.c.u,u),along=span(t.a.v,t.b.v,t.c.v,v);
                        P p=cam.eye+ray*z;
                        P base=sample(s.ground,p.x/24000.f,1-p.y/9000.f);
                        if(!s.regional.pixels.empty()&&(p.x<0||p.x>=24000||p.y<0||p.y>=9000)){
                            float X=p.x,Y=p.y;
                            const auto& regional=s.regional;
                            auto [column,row]=reach::atlas(X,Y);
                            P wide=sample(regional,column/10800.f,row/4720.f);
                            float border=sat((skyline::margin(X,Y)+405.f)/382.f);
                            if(border>0.f){
                                float tx,ty;
                                const auto& tile=s.photos.at(X,Y,tx,ty);
                                P rim=sample(tile,tx,ty);
                                float cover=.855f*s.breeze.springCover;
                                if(cover>.001f){
                                    const auto& early=s.photos.at(X,Y,tx,ty,true);
                                    rim=rim*(1.f-cover)+sample(early,tx,ty)*cover;
                                }
                                border*=border*(3.f-2.f*border);
                                wide=wide*(1.-border)+rim*border;
                            }
                            base=wide;
                        }
                        float x=p.x*.054f,y=p.y*.054f;
                        const auto& grain=level(s.detail,s.detailMips,z/f*27.65f);
                        float fleck=unpack(cutout(grain,x-std::floor(x),y-std::floor(y))).x;
                        float ox=.0108f*p.x+.0042f*p.y,oy=.0108f*p.y-.0042f*p.x;
                        P band=unpack(cutout(s.detail,ox-std::floor(ox),oy-std::floor(oy)));
                        auto coat=elements::street(u,v,t.material-road,across,along,base.y,fleck,band.y,band.x,lit.x,lit.y,lit.z,s.breeze.springCover,s.breeze.stubble,s.breeze.dormant,s.breeze.wetGround);
                        if(t.material>=road+40&&t.material<=road+42){
                            float cool=.64f+.384f*elements::ease(v+.032f);
                            float fade=elements::ease((.94f-v+.48f*(fleck-.54f))/.292f);
                            float light=cool*(.67f+.66f*fleck);
                            coat={lit.x*light,lit.y*light,lit.z*light,fade};
                        }
                        if(t.material==road+5){
                            float l=elements::turfLight(lit.y,band.x,band.y);
                            base=base*P{1.055f*l,l,.917f*l+.045f};
                        }
                        P pavement{coat.r,coat.g,coat.b};
                        if(t.material==road+43)lit=lit*elements::apronStone(u,v,across,along,fleck,band.y);
                        else lit=base+(pavement-base)*(coat.opacity*elements::ease((630.f-z*len)/265.f));
                        float shade=s.shadow.mask(p.x,p.y,p.z)*(wx.active?wx.beam:1.f);
                        if(shade>0)lit=lit*P{1-.52f*shade,1-.45f*shade,1-.33f*shade};
                    }else if(t.material>=brick){
                        P tile=unpack(px.leaf)*(255.f/128.f);
                        float occlusion=skylight::wallShade(a*t.a.wall+b*t.b.wall+c*t.c.wall,tile.y);
                        lit=lit*tile*P{1.f-occlusion,1.f-.95f*occlusion,1.f-.86f*occlusion};
                    }
                    if(t.material<=1||t.material>=foliage){
                        float d=len*z;
                        if((t.material==0||t.material>=road)&&d<1910.f&&s.ground.w==12000){
                            P pos=cam.eye+ray*z;
                            auto sun=cam.sun;
                            float u=pos.x/24000.f,v=1.f-pos.y/9000.f;
                            if(u>0&&u<1&&v>0&&v<1&&sun.z>.0f){
                                float occ=0;
                                for(int j=0;j<7;++j){
                                    float range=1.35f+3.06f*j+.278f*j*j;
                                    auto a=cutout(s.ground,u+sun.x*range/24000.f,v-sun.y*range/9000.f);
                                    occ=std::max(occ,skylight::castWeight(float(a>>24)*.125f,range*sun.z));
                                    if(occ>=.996f)break;
                                }
                                float cast=occ*skylight::castFade(d,sun.z,wx.active?sunAt(pos):1.f);
                                lit=lit*P{1-.425f*cast,1-.370f*cast,1-.275f*cast};
                            }
                        }
                        auto grade=skylight::summer(lit.x,lit.y,lit.z,d,t.material==0||t.material>=foliage);
                        lit={grade.r,grade.g,grade.b};
                        if(wx.active){
                            P p=cam.eye+ray*z;
                            auto k=skylight::outdoor(sunAt(p),wx.sun.z);
                            lit=lit*P{k.r,k.g,k.b};
                            float glare=dot(ray,P{wx.sun.x,wx.sun.y,wx.sun.z})/len;
                            float mist=s.clearHaze?1.f:skylight::visibility(d,cam.eye.z,p.z,glare);
                            float direct=1.f;
                            if(d>260.f&&d<8400.f)
                                direct=sunAt(cam.eye+ray*(.54f*z));
                            auto air=skylight::airlight(glare,cam.eye.z,d,direct,wx.sun.z);
                            P veil{air.r,air.g,air.b};
                            colour=veil+(lit-veil)*mist;
                            if(cam.eye.z>500.f||p.z>500.f)
                                colour=throughCloud(colour,(i+.5f)/out.w,(j+.5f)/out.h,d);
                        }else{
                            if(!s.detail.pixels.empty()){
                                const float x=(cam.eye.x+ray.x*z-s.cloudX)*.000119f;
                                const float y=(cam.eye.y+ray.y*z-s.cloudY)*.000119f;
                                float cloud=unpack(cutout(s.detail,x-std::floor(x),y-std::floor(y))).x;
                                float t=sat((cloud-.28f)*2.5f); t*=t*(3-2*t);
                                lit=lit*P{.79f+.27f*t,.816f+.239f*t,.88f+.156f*t};
                            }
                            float mist=s.clearHaze?1.f:std::exp(-d*(.000178f+d*1.50e-8f));
                            colour=horizon+(lit-horizon)*mist;
                        }
                    }else{
                        // Recover the same eye-relative face normal as the
                        // Metal derivative, including clipped instrument UVs.
                        auto recover=[&](const V& v){
                            return (cam.front+cam.right*((v.x-cx)/f)+cam.up*((cy-v.y)/f))*(1/v.z);
                        };
                        P A=recover(t.a),B=recover(t.b)-A,C=recover(t.c)-A;
                        P n{B.y*C.z-B.z*C.y,B.z*C.x-B.x*C.z,B.x*C.y-B.y*C.x};
                        n=n*((dot(n,ray)>0.f?-1.f:1.f)/std::sqrt(std::max(1.e-24f,dot(n,n))));
                        float u=t.a.u*a+t.b.u*b+t.c.u*c,v=t.a.v*a+t.b.v*b+t.c.v*c;
                        float kind=t.material==3?3.f:std::max(2.f,t.a.visibility);
                        float marks=skylight::instrumentWeight(kind,u,v,(t.a.c*a+t.b.c*b+t.c.c*c).y);
                        auto k=skylight::cockpit(sunlit,cam.sun.z,n.z,dot(n,sunVector),marks);
                        colour=lit*P{k.r,k.g,k.b};
                    }
                }else{
                    colour=sky(ray,len,(i+.5f)/out.w,(j+.5f)/out.h);
                    auto glow=skylight::flare(dot(ray,cam.right)/len,dot(ray,cam.up)/len,1.f/len,
                         dot(sunVector,cam.right),dot(sunVector,cam.up),dot(sunVector,cam.front),
                         cam.tanH,cam.tanH*out.h/out.w,cam.sun.z,wx.active?wx.beam:1.f);
                    colour=colour+P{glow.r,glow.g,glow.b};
                }
                if(wx.active){
                    float u=(i+.5f)/out.w,v=(j+.5f)/out.h;
                    uint32_t info=texel(wx.range,u,v);
                    if(info&0xff0000u){
                        uint32_t rain=cutout(wx.range,u,v);
                        float q=(rain>>24)/255.f,depth=q*q*20000.f;
                        float end=px.depth>0.f?len/px.depth:32000.f;
                        if(info&65535u)end=std::min(end,float(info&65535u));
                        float amount=skylight::rainPath(((rain>>16)&255u)/255.f,depth,end);
                        if(amount>0.f){
                            P dir=ray*(1.f/len);
                            float light=sunAt(cam.eye+dir*depth);
                            auto c=skylight::rainLight(dot(dir,sunVector),cam.sun.z,light);
                            colour=colour+(P{std::sqrt(c.r),std::sqrt(c.g),std::sqrt(c.b)}-colour)*amount;
                        }
                    }
                }
                return colour;
                };
                P colour=shade(px);
                const auto &q=fringe[&px-pixels];
                if(q.front.depth>px.depth)colour=colour+(shade(q.front)-colour)*q.opacity;
                for(int n=0;n<count;n++){
                    const auto& patch=wisps[n];
                    const auto& p=*patch.p;
                    if(px.depth*p.z>=1.f)continue;
                    float a=p.opacity*elements::billow((i+.5f-patch.x)*patch.invX,(patch.y-j-.5f)*patch.invY,p.phase);
                    if(a<=0.f)continue;
                    if(q.front.depth*p.z>1.f)a*=1.f-q.opacity;
                    if(wx.active&&cam.eye.z>500.f){
                        float u=(i+.5f)/out.w,v=(j+.5f)/out.h;
                        auto front=texel(wx.range,u,v)&65535u;
                        if(front&&front<len*p.z)a*=1.f-float(cutout(wx.colour,u,v)>>24)/255.f;
                    }
                    colour=colour+(P{p.red,p.green,p.blue}-colour)*a;
                }
                if(hasGlass){
                    auto &g=glass[&px-pixels];
                    if(g.depth>px.depth) colour=colour+(g.rgb-colour)*g.alpha;
                }
                if constexpr (rotated) {
                    if(covered&&((px.depth>0&&px.tri->material==2)||
                       (hasGlass&&glass[&px-pixels].depth>px.depth)))covered[&px-pixels]=1;
                }
                auto result=skylight::film(colour.x,colour.y,colour.z);
                out.pixels[j*out.w+i]=pack({result.r,result.g,result.b});
            }
        }
    }
    void render(int id) const {
        if constexpr (rotated) {
            bool aircraft=false;
            for(auto& bin:work.bins){
                for(int i:bin.lists[id]){
                    int kind=bin.triangles[i].material;
                    if(kind==2||kind==5){aircraft=true;break;}
                }
                if(aircraft)break;
            }
            if(aircraft){
                // Accumulate in private 16-bit channels. The same thread
                // owns the backing pixels for every phase of this tile.
                struct Sum {uint16_t r,g,b;};
                Sum sums[tile*tile]={};
                // Keep every background-only sample unchanged when a wing
                // crosses a tile seam or passes behind a tree.
                uint8_t covered[tile*tile]={};
                uint32_t original[tile*tile];
                raster(id,-1,covered);
                int left=id%nx*tile,top=id/nx*tile;
                int right=std::min(out.w,left+tile),bottom=std::min(out.h,top+tile);
                for(int j=top;j<bottom;++j)for(int i=left;i<right;++i)
                    original[(j-top)*tile+i-left]=out.pixels[j*out.w+i];
                for(int phase=0;phase<4;++phase){
                    raster(id,phase,covered);
                    for(int j=top;j<bottom;++j)for(int i=left;i<right;++i){
                        auto &p=out.pixels[j*out.w+i];
                        const int at=(j-top)*tile+i-left;
                        if(phase==3&&!covered[at]){p=original[at];continue;}
                        auto &q=sums[at];
                        q.r+=p&255;q.g+=(p>>8)&255;q.b+=(p>>16)&255;
                        if(phase==3)p=0xff000000u|((q.r+2)>>2)|(((q.g+2)>>2)<<8)|(((q.b+2)>>2)<<16);
                    }
                }
                return;
            }
        }
        raster(id,-1);
    }
    void run(){
        work.spans.clear();
        auto add=[&](const Vertex* v,int count,int band=0,const uint32_t* target=nullptr){
            work.spans.push_back({v,nt,count/3,band,target}); nt+=count/3;
        };
        // The nose, panel and sidewalls mask many layers of forest. Let
        // their depths reject those samples before any atlas lookups.
        if(!s.moving.empty())add(s.moving.data(),int(s.moving.size()));
        if(!s.nearbyGlass.empty()){
            // The software renderer does not shade the Metal contact map.
            const auto first=std::min(s.roadFirst,s.nearbyGlass.size());
            const auto end=std::clamp(s.roadEnd,first,s.nearbyGlass.size());
            if(first)add(s.nearbyGlass.data(),int(first));
            if(end<s.nearbyGlass.size())add(s.nearbyGlass.data()+end,int(s.nearbyGlass.size()-end));
        }
        for(const auto& p:s.national.cells)if(p.layer.draw)
            add(p.layer.mesh.data(),int(p.layer.mesh.size()));
        for(auto& cell:s.district.cache)if(cell)
            for(auto layer:{&cell->relief,&cell->life,&cell->facade})
                if(layer->draw&&!layer->mesh.empty()){
                    auto main=layer->mesh.size()-layer->feet;
                    if(main)add(layer->mesh.data(),int(main),layer==&cell->facade?2:layer==&cell->life?1:0,
                                layer->morph.empty()?nullptr:layer->morph.data());
                    if(layer->feet)add(layer->mesh.data()+main,int(layer->feet),9);
                }
        for(auto p:s.visible)if(p.count>0)add(s.world.data()+p.first,p.count,p.band);
#ifdef __APPLE__
        auto q=dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0);
        dispatch_apply_f(lanes,q,this,[](void* d,size_t i){static_cast<Draw*>(d)->binning(int(i));});
        dispatch_apply_f(nx*ny,q,this,[](void* d,size_t i){static_cast<Draw*>(d)->render(int(i));});
#else
        binning(0);
        for(int i=0;i<nx*ny;i++)render(i);
#endif
    }
};
}
void renderCPU(const Scene& s,Image& out){
    if(out.w<=0||out.h<=0)return;
    out.pixels.resize(size_t(out.w)*out.h);
    static thread_local Scratch scratch;
    auto draw=[&](Image& image,auto rotate){
        Draw<decltype(rotate)::value>{s,image,scratch,soaring::frame(s,out.w,out.h,s.quality.settings().softwareClouds),(image.w+tile-1)/tile,(image.h+tile-1)/tile,0,
             (image.w-1)*.5f,(image.h-1)*.5f,image.w*.5f/s.cam.tanH}.run();
    };
    // Long-lens fly-bys hold a thin, moving silhouette against bright sky.
    // Resolve four samples across the view and sixteen in aircraft tiles.
    if(s.rig.mode==ViewMode::Ground&&out.w<=1920&&out.h<=1080){
        static thread_local Image detail;
        detail.w=2*out.w;detail.h=2*out.h;
        detail.pixels.resize(size_t(detail.w)*detail.h);
        draw(detail,std::true_type{});
        for(int y=0;y<out.h;++y){
            const uint32_t* a=detail.pixels.data()+2*y*detail.w;
            const uint32_t* b=a+detail.w;
            for(int x=0;x<out.w;++x,a+=2,b+=2){
                constexpr unsigned m=0x00ff00ffu;
                unsigned rb=(a[0]&m)+(a[1]&m)+(b[0]&m)+(b[1]&m)+0x00020002u;
                unsigned g=(a[0]&0xff00u)+(a[1]&0xff00u)+(b[0]&0xff00u)+(b[1]&0xff00u)+0x200u;
                out.pixels[y*out.w+x]=((rb>>2)&m)|((g>>2)&0xff00u)|0xff000000u;
            }
        }
    }else draw(out,std::false_type{});
}
