#pragma once
#include "Ridge.hpp"

// The 5 m canopy samples describe a surface, not a stem census. Give
// occupied roots first claim on that surface, then fill the larger gaps
// from highest to lowest. Neither the pilot mesh nor its RNG is involved.
namespace pilotveg::returns {
class Spacing {
    struct Stem {float x,y,h; int next;};
    static constexpr int pitch=15;
    float west,south;
    int w,h;
    std::vector<int> heads;
    std::vector<Stem> stems;
    int cell(float x,float y)const{
        int u=std::clamp(int((x-west)/pitch),0,w-3);
        int v=std::clamp(int((y-south)/pitch),0,h-3);
        return w*(v+1)+u+1;
    }
public:
    Spacing(float x,float y,int width,int height,const Sites& existing):
        west(x),south(y),w(width/pitch+2),h(height/pitch+2),heads(w*h,-1){
        stems.reserve(existing.size());
        for(auto& s:existing)occupy(s.x,s.y,s.h);
    }
    void occupy(float x,float y,float height){
        auto& head=heads[cell(x,y)];
        stems.push_back({x,y,height,head});
        head=int(stems.size())-1;
    }
    // Distinct map ways can trace the very same hedge. Keep the first
    // stem and preserve close but genuinely separate thorn shoots.
    bool occupied(float x,float y)const{
        for(int k=heads[cell(x,y)];k>=0;k=stems[k].next)
            if(stems[k].x==x&&stems[k].y==y)return true;
        return false;
    }
    bool clear(const grove::Site& p)const{
        int at=cell(p.x,p.y);
        for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)
            for(int k=heads[at+j*w+i];k>=0;k=stems[k].next){
                const auto& other=stems[k];
                float dx=p.x-other.x,dy=p.y-other.y;
                float r=std::min(12.f,2.95f+.24f*std::max(other.h,p.h)+.16f*std::min(other.h,p.h));
                if(dx*dx+dy*dy<r*r)return false;
            }
        return true;
    }
    void plant(Sites& dst,const grove::Site& p,float ground){
        float sink=std::min(.55f,.113f*p.h),height=p.h+sink;
        bool scrub=height<4.2f+3.8f*ridge::grain(p.key+11);
        uint8_t type=scrub?12+p.key%3:p.key%10;
        float width=height*((scrub?1.1f:.69f)+.43f*ridge::grain(p.key+12));
        dst.push_back({p.x,p.y,ground-sink,height,width,p.key,UINT32_MAX,type});
        occupy(p.x,p.y,height);
    }
};
}
