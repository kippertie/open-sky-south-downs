#pragma once
#include "Mesh.hpp"
#include <algorithm>
#include <cassert>

// The CPU keeps the original 0.20 mesh. A spare fractional bit below the
// wind lever marks exactly the triangles replaced by TreeLab on Metal.
namespace pilotveg {
constexpr float labTag=1.f/16384.f;
inline bool replaced(float kind){
    return crown(kind)&&(unsigned((kind-1.25f)*16384.f)&1u);
}
struct Site {
    float x,y,z,h,width;
    uint32_t key,first;
    uint8_t type,open=255;
};
using Sites=std::vector<Site>;

class Capture {
    inline static thread_local Capture* active=nullptr;
    Capture* previous;
    Sites& sites;
    const Mesh* primary;
public:
    Capture(Sites& roots,const Mesh& target):previous(active),sites(roots),primary(&target){
        sites.clear();active=this;
    }
    Capture(const Capture&)=delete;
    ~Capture(){active=previous;}
    // Estimate the room around a crown once, before visibility tests.
    // Adjacent sites from the same scenery layer share a 24 m search
    // grid. Turning the head cannot change this density estimate.
    static void exposure(Sites& roots){
        if(roots.size()<2)return;
        constexpr float grid=24.f;
        float x0=roots[0].x,x1=x0,y0=roots[0].y,y1=y0;
        for(auto& s:roots){
            x0=std::min(s.x,x0);x1=std::max(s.x,x1);
            y0=std::min(s.y,y0);y1=std::max(s.y,y1);
        }
        int w=int((x1-x0)/grid)+3,h=int((y1-y0)/grid)+3;
        auto at=[&](const Site& s){return 1+int((s.x-x0)/grid)+w*(1+int((s.y-y0)/grid));};
        std::vector<int> first(w*h,-1),next(roots.size());
        for(int i=0;i<int(roots.size());i++){
            int& head=first[at(roots[i])];
            next[i]=head;head=i;
        }
        for(auto& s:roots){
            float radius=std::clamp(1.45f*s.h,3.f,grid);
            float weight=0;
            int cell=at(s);
            for(int row=-1;row<=1&&weight<2.6f;row++)
                for(int col=-1;col<=1&&weight<2.6f;col++)
                    for(int j=first[cell+row*w+col];j>=0&&weight<2.6f;j=next[j]){
                        auto& n=roots[j];
                        if(&n==&s||n.h<s.h*.43f)continue;
                        float dx=n.x-s.x,dy=n.y-s.y;
                        weight+=std::max(0.f,1.f-(dx*dx+dy*dy)/(radius*radius));
                    }
            s.open=uint8_t(255.f*std::clamp(1.f-weight/2.6f,0.f,1.f)+.5f);
        }
    }
    static float add(const Mesh& mesh,uint32_t seed,Vec3 p,float h,float width,int type){
        if(!active||type==15)return 0; // The pilot owns grass and rushes.
        // A regional leader can contribute extra triangles via a temporary
        // mesh. Filter those too, but register only its main stem.
        if(&mesh==active->primary)
            active->sites.push_back({p.x,p.y,p.z,h,width,seed,uint32_t(mesh.size()),uint8_t(type)});
        return labTag;
    }
};

// One group per original home patch. Both levels of the 0.20 mesh share
// the same roots. An observer always draws those roots from TreeLab.
struct Stand { Vec3 centre; float radius,limit; uint32_t begin,end; int band; };
struct Home {
    Sites sites;
    Sites edges; // Transient TreeLab-only hedges and thorn clumps.
    std::vector<Stand> stands;
    template<class Patches> void index(const Patches& patches){
        // Scene computes exposure once after all supplemental stands are present.
        stands.clear();
        auto lower=[&](unsigned offset){
            return uint32_t(std::lower_bound(sites.begin(),sites.end(),offset,
                [](const Site& s,uint32_t v){return s.first<v;})-sites.begin());
        };
        size_t count=0;
        for(const auto& p:patches){
            const auto& r=p.range;
            auto a=lower(r.first),b=lower(r.first+r.count);
            if(a==b)continue;
            float radius=0;
            for(auto j=a;j<b;j++){
                const auto& s=sites[j];
                float x=p.centre.x-s.x,y=p.centre.y-s.y,z=p.centre.z-s.z;
                radius=std::max(radius,std::sqrt(x*x+y*y+z*z)+std::max(s.width,s.h)*1.6f);
            }
            stands.push_back({p.centre,radius,p.farLimit,a,b,r.band});
            count+=b-a;
        }
        assert(count==sites.size());
    }
};

// Original index spans are used by culling, views and CPU restoration.
// Record only the boundaries where the filtered Metal span changes slope.
struct Filter {
    struct Run {uint32_t at,count;bool keep;};
    std::vector<Run> runs;
    template<class T> size_t strip(T* out,const Vertex* v,size_t n){
        runs.clear();
        size_t used=0;
        for(size_t i=0;i<n;i+=3){
            bool keep=!replaced(v[i].kind);
            if(!i||keep!=runs.back().keep)runs.push_back({uint32_t(i),uint32_t(used),keep});
            if(keep){for(int j=0;j<3;j++)out[used++]=out[i+j];}
        }
        return used;
    }
    size_t offset(size_t i)const{
        auto it=std::upper_bound(runs.begin(),runs.end(),i,
            [](size_t v,const Run& r){return v<r.at;});
        assert(it!=runs.begin());
        auto& r=*--it;
        return r.count+(r.keep?i-r.at:0);
    }
};
}
