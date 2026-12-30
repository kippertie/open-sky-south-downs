#pragma once
#include "SceneryIndex.hpp"
#include <array>
#include <vector>

// Keep the 600 m transfer unit. Inside a dense page send only those
// groups that could reach the screen. Bounds include every triangle
// corner, not just its owner, plus room for wind and line expansion.
namespace sceneryPages {
struct Group {
    Vec3 lo{},hi{};
    uint32_t first=0,count=0;
    uint8_t band=0;
    void include(Vec3 p){
        lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
};
using Groups=std::vector<Group>;
inline Groups group(const StaticVertex* vertices,uint32_t* order,size_t count,int level,float x,float y){
    // Triangle order within each block is stable. Only the index order
    // changes. The CPU scene, source offsets and contact map stay intact.
    if(level<1||level>2||!order||count<12288)return {};
    constexpr int n=4,buckets=n*n*2;
    std::array<Group,buckets> all{};
    std::vector<uint8_t> bucket(count/3);
    const int grid=level==1?2:n;
    const float inv=grid/600.f;
    for(size_t j=0;j<count;j+=3){
        auto& v=vertices[order[j]];
        int band=v.kind>>4;
        int a=std::clamp(int((v.position.x-x)*inv),0,grid-1);
        int b=std::clamp(int((v.position.y-y)*inv),0,grid-1);
        int index=a+grid*b+(band==9?n*n:0);
        auto& g=all[index];
        if(!g.count){g.lo=g.hi=v.position;g.band=uint8_t(band);}
        g.include(v.position);
        g.include(vertices[order[j+1]].position);
        g.include(vertices[order[j+2]].position);
        g.count+=3;
        bucket[j/3]=uint8_t(index);
    }
    uint32_t offset=0;
    uint32_t cursor[buckets]{};
    Groups result;
    result.reserve(buckets);
    for(int j=0;j<buckets;++j)if(all[j].count){
        all[j].first=cursor[j]=offset;
        result.push_back(all[j]);
        offset+=all[j].count;
    }
    if(result.size()>1){
        std::vector<uint32_t> undo(order,order+count);
        for(size_t j=0;j<count;j+=3){
            auto& slot=cursor[bucket[j/3]];
            order[slot++]=undo[j];order[slot++]=undo[j+1];order[slot++]=undo[j+2];
        }
    }
    return result;
}
struct Sight {
    Vec3 eye;
    Vec3 planes[4];
    float limit2[10]{};
    Sight(Vec3 origin,Vec3 front,Vec3 right,Vec3 up,float th,float tv,float range,float lens):eye(origin){
        for(int j=0;j<4;j++){
            Vec3 side=j<2?right:up;
            float sign=(j&1)?-1.f:1.f,f=j<2?th:tv;
            planes[j]={f*front.x+sign*side.x,f*front.y+sign*side.y,f*front.z+sign*side.z};
        }
        float life=2740.f*range,close=715.f*std::max(.66f,range)*lens;
        limit2[1]=life*life;limit2[2]=close*close;limit2[9]=300.f*300.f;
    }
    bool visible(const Group& g)const{
        auto gap=[](float p,float a,float b){return std::max(0.f,std::max(a-p,p-b)-4.f);};
        float x=gap(eye.x,g.lo.x,g.hi.x),y=gap(eye.y,g.lo.y,g.hi.y),z=gap(eye.z,g.lo.z,g.hi.z);
        if(g.band<=9&&limit2[g.band]>0.f&&x*x+y*y+z*z>limit2[g.band])return false;
        for(auto d:planes){
            float a=(d.x>=0?g.hi.x+4.f:g.lo.x-4.f)-eye.x;
            float b=(d.y>=0?g.hi.y+4.f:g.lo.y-4.f)-eye.y;
            float c=(d.z>=0?g.hi.z+4.f:g.lo.z-4.f)-eye.z;
            if(d.x*a+d.y*b+d.z*c<0.f)return false;
        }
        return true;
    }
    template<class Draw> void each(const Groups& groups,size_t full,Draw draw)const{
        if(groups.empty()){if(full)draw(0,full);return;}
        size_t first=0,count=0;
        for(const auto& g:groups){
            if(visible(g)){
                if(!count)first=g.first;
                count+=g.count;
            }else if(count){
                draw(first,count);count=0;
            }
        }
        if(count)draw(first,count);
    }
};
} // namespace sceneryPages
