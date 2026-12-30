#pragma once
// CPU preparation for the offline inspection camera. No textures or model
// files leave the simulator. Distances, vertex colour and normals come
// directly from the flight builders.
#include "Mesh.hpp"
#include <fstream>
#include <sstream>
#include <limits>
#include <stdexcept>

namespace exhibit {
using V=Axis;
using RGB=Vec3;
inline RGB f(V a){return {float(a.x),float(a.y),float(a.z)};}
inline V vec(RGB a){return {a.x,a.y,a.z};}
inline float coord(RGB a,int k){return k==0?a.x:k==1?a.y:a.z;}
struct Box {
    RGB lo{1.e22f,1.e22f,1.e22f},hi{-1.e22f,-1.e22f,-1.e22f};
    void insert(RGB a){
        lo={std::min(lo.x,a.x),std::min(lo.y,a.y),std::min(lo.z,a.z)};
        hi={std::max(hi.x,a.x),std::max(hi.y,a.y),std::max(hi.z,a.z)};
    }
    void merge(const Box& b){insert(b.lo);insert(b.hi);}
    RGB centre()const{return f((vec(lo)+vec(hi))*.5);}
    V extent()const{return vec(hi)-vec(lo);}
    float area()const{auto a=extent();return float(a.x*a.y+a.y*a.z+a.z*a.x);}
};
struct Float4{RGB xyz;float w;};
struct Node{RGB lo;uint32_t skip;RGB hi;uint32_t leaf;};
struct HitShape{Float4 a,b,c;};
struct Colour{Float4 n[3],c[3];};
struct Camera{
    Float4 eye,right,up,forward,light,base;
    uint32_t width,height,count,samples;
};
static_assert(sizeof(Node)==32&&sizeof(HitShape)==48&&sizeof(Colour)==96&&sizeof(Camera)==112);
struct Specimen{
    std::string id,group;
    int type,mode,day,extra,stage;
    int tier=-1;
    uint32_t seed;
    double cycle,az,alt,fill,turn;
    bool parse(std::string s){
        std::istringstream r(s);
        if(!(r>>id>>group>>type>>seed>>cycle>>mode>>day>>extra>>turn>>stage>>az>>alt>>fill))return false;
        r>>std::ws;
        if(!r.eof()&&(!(r>>tier)||tier<0||tier>4))return false;
        if(!std::all_of(id.begin(),id.end(),[](unsigned char c){
            return std::isalnum(c)||c=='-'||c=='_';}))return false;
        return std::isfinite(cycle+az+alt+fill+turn)&&fill>=.1&&fill<=1.&&stage>=0&&stage<=5;
    }
};
bool subject(const Specimen& s,Mesh& mesh);
struct Face{Box box;RGB centre;HitShape shape;Colour shade;};

struct Study{
    std::vector<Face> work;
    std::vector<HitShape> triangles;
    std::vector<Colour> colours;
    std::vector<Node> tree;
    Camera camera{};
    V metres{};
    int sourcePoints=0;
    float floor=0.f;
    // The daylight actors use either unlit surface colour, or one of the
    // two pre-lit scene palettes. Undo the latter only, preserving authored
    // contact shadow and tint, before applying controlled light.
    static RGB pigment(const Specimen& s,const Vertex& v){
        auto c=v.c;
        if(v.kind==1.f){
            V n=vec(v.n);
            if(s.group=="boat"){
                double sun=std::max(0.,n.dot({.7874,-.4843,.3817}));
                double sky=.64+.135*n.z;
                c.x/=sky+.54*sun;c.y/=sky+.46*sun;c.z/=sky+.064+.32*sun;
            }else if(s.group=="trail"){
                double sun=std::max(0.,n.dot({.687,-.475,.551}));
                double sky=.78+.14*n.z;
                c.x/=sky+.45*sun;c.y/=sky+.41*sun;c.z/=sky+.041+.33*sun;
            }else if(s.group=="bird"||s.group=="pool"||s.group=="work"){
                V key=s.group!="work"?V{.53,-.42,.73}.unit():V{.70,-.46,.545};
                double sun=std::max(0.,n.dot(key));
                double sky=.662+.135*n.z;
                c.x/=sky+.524*sun;c.y/=sky+.477*sun;c.z/=sky+.054+.37*sun;
            }
        }
        auto tidy=[](float c){return std::clamp(c,.006f,1.25f);};
        return {tidy(c.x),tidy(c.y),tidy(c.z)};
    }
    static inline void enlarge(Node& n,const Box& box){
        V d{.000001,.000001,.000001};
        n.lo=f(vec(box.lo)-d);n.hi=f(vec(box.hi)+d);
    }
    int build(int start,int end,int depth=0){
        int idx=(int)tree.size();tree.emplace_back();
        Box box,centres;
        for(int j=start;j<end;++j){box.merge(work[j].box);centres.insert(work[j].centre);}
        enlarge(tree[idx],box);
        int m=end-start;
        int middle=start+m/2;
        if(m>4&&depth<42){
            // Subdivide on the cheapest surface-area split. Nodes are
            // contiguous in traversal order, allowing a stackless GPU walk.
            constexpr int steps=12;
            float best=std::numeric_limits<float>::max(),cut=0.f;
            int axis=-1;
            for(int k=0;k<3;++k){
                float left=coord(centres.lo,k),d=coord(centres.hi,k)-left;
                if(d<.0000001f)continue;
                Box bins[steps];
                int counts[steps]={};
                for(int j=start;j<end;++j){
                    int bin=std::clamp(int((coord(work[j].centre,k)-left)*(steps/d)),0,steps-1);
                    bins[bin].merge(work[j].box);counts[bin]++;
                }
                float a[steps]={};
                int count=0;Box combine;
                for(int j=0;j<steps;++j){
                    if(counts[j])combine.merge(bins[j]);
                    count+=counts[j];
                    if(count)a[j]=count*combine.area();
                }
                count=0;combine=Box{};
                for(int j=steps-1;j>=1;--j){
                    if(counts[j])combine.merge(bins[j]);
                    count+=counts[j];
                    if(count==0||count==m)continue;
                    float cost=count*combine.area()+a[j-1];
                    if(cost<best){best=cost;axis=k;cut=left+d*(float(j)/steps);}
                }
            }
            if(axis>=0){
                auto split=std::partition(work.begin()+start,work.begin()+end,[&](const Face& a){
                    return coord(a.centre,axis)<cut;});
                int j=int(split-work.begin());if(j>start&&j<end)middle=j;
            }
            build(start,middle,depth+1);build(middle,end,depth+1);
        }else{
            if(m>255||start>0xffffff)throw std::runtime_error("Too many triangles");
            tree[idx].leaf=uint32_t(m<<24)|uint32_t(start);
        }
        tree[idx].skip=uint32_t(tree.size());
        return idx;
    }
    bool setup(const Specimen& s,int w,int h,int samples){
        Mesh model;
        if(!subject(s,model)||model.empty()||model.size()%3)return false;
        sourcePoints=int(model.size());
        // Inspection tiers must share one metre scale and one eye. If a
        // distant roof is wrong, fitting a new camera to it hides the pop.
        Mesh close;
        if(s.tier>=0){
            Specimen main=s;
            main.tier=-1;
            if(main.group=="motor")main.mode=0;
            if(!subject(main,close)||close.empty())return false;
        }
        auto& frame=close.empty()?model:close;
        Box bounds;
        for(const Vertex& v:frame){
            if(!std::isfinite(v.p.x+v.p.y+v.p.z+v.c.x+v.c.y+v.c.z+v.n.x+v.n.y+v.n.z))return false;
            bounds.insert(v.p);
        }
        metres=bounds.extent();
        double span=std::max({metres.x,metres.y,metres.z});
        if(span<.012||span>512.)return false;
        V origin=vec(bounds.centre());
        floor=float((bounds.lo.z-origin.z)/span);
        if(s.stage==2||s.stage==5)floor=float(-origin.z/span);
        double angle=s.az*M_PI/180.,lift=s.alt*M_PI/180.;
        V eye{std::cos(angle)*std::cos(lift),std::sin(angle)*std::cos(lift),std::sin(lift)};
        V right{-std::sin(angle),std::cos(angle),0.},up=eye.cross(right);
        V key=(right*(-.529)+eye*.521+V{0.,0.,.771}).unit();
        double tanH=s.stage==2?.180:.152,tanV=tanH*double(h)/w;
        double xlo=1.e6,xhi=-1.e6,ylo=1.e6,yhi=-1.e6;
        for(const auto& v:frame){
            // Optional detail beside the two full views of an upright caber.
            // Only the camera framing changes. The pole remains in the scene.
            if(s.group=="work"&&s.type==43&&s.mode==1&&v.p.z>2.20)continue;
            V p=(vec(v.p)-origin)*(1./span);
            // Only the dry portion of a hull or paddling bird is framed.
            p.z=std::max(p.z,double(floor));
            double x=p.dot(right),y=p.dot(up),z=p.dot(eye);
            xlo=std::min(xlo,x-z*tanH*s.fill);xhi=std::max(xhi,x+z*tanH*s.fill);
            ylo=std::min(ylo,y-z*tanV*s.fill);yhi=std::max(yhi,y+z*tanV*s.fill);
        }
        for(auto& v:model){
            V p=(vec(v.p)-origin)*(1./span);
            if(!std::isfinite(p.x+p.y+p.z+v.c.x+v.c.y+v.c.z+v.n.x+v.n.y+v.n.z))return false;
            v.p=f(p);
        }
        double distance=std::max((xhi-xlo)/tanH,(yhi-ylo)/tanV)*.5/s.fill;
        double offset=(s.stage==1?0.:s.stage==2||s.stage==5?-.046:-.035);
        V centre=right*((xlo+xhi)*.5)+up*((ylo+yhi)*.5+offset*distance*tanV);
        work.reserve(model.size()/3);
        for(size_t j=0;j<model.size();j+=3){
            Face a{};
            V p=vec(model[j].p),u=vec(model[j+1].p)-p,v=vec(model[j+2].p)-p;
            if(u.cross(v).length()<1.e-13)continue;
            a.shape={{f(p),0},{f(u),0},{f(v),0}};
            V normal=u.cross(v).unit();
            for(int k=0;k<3;k++){
                const Vertex& r=model[j+k];
                auto n=vec(r.n);
                if(n.length()<.005||n.length()>1.25)n=normal;
                a.shade.n[k]={f(n.unit()),r.kind};
                a.shade.c[k]={pigment(s,r),0};
                a.box.insert(r.p);
            }
            a.centre=a.box.centre();work.push_back(a);
        }
        if(work.empty())return false;
        tree.reserve(work.size());build(0,int(work.size()));
        triangles.reserve(work.size());colours.reserve(work.size());
        for(auto& a:work){triangles.push_back(a.shape);colours.push_back(a.shade);}
        RGB paper=s.stage==3?RGB{.821f,.852f,.855f}:s.stage==4?RGB{.86f,.846f,.805f}:RGB{.872f,.872f,.835f};
        camera={{f(centre+eye*distance),floor},{f(right),float(tanH)},{f(up),float(tanV)},
            {f(eye*(-1.)),float(s.stage)},{f(key),float(span)},{paper,float(s.group=="bird"||s.group=="pool")},
            uint32_t(w),uint32_t(h),uint32_t(tree.size()),uint32_t(samples)};
        return true;
    }
};
} // namespace exhibit
