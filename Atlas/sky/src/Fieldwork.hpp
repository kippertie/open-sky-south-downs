#pragma once
#include "Mesh.hpp"

// Small field operations inferred from homogeneous cut cereal cover. Geometry
// and wheel contact are visual fixtures in ENU. No changes to the flight DTM.
namespace fieldwork {
struct Track {
    Axis centre,along;
    double radius,run,phase,speed;
    unsigned seed;
    Axis point(double s,double d)const{return centre+along*s+Axis{-along.y,along.x,0}*d;}
    double circuit()const{return run*2.+radius*6.283185307179586;}
    struct Pose {Axis origin,forward;double steer;};
    Pose at(double distance)const{
        double cycle=circuit(),s=std::fmod(distance,cycle);
        if(s<0.)s+=cycle;
        // Opposite runs joined by tangent headland turns. Round the
        // steering progression slightly before and after each tangent.
        double sign=s>=cycle*.5?-1.:1.;
        s-=sign<0?cycle*.5:0.;
        double angle=std::max(0.,(s-run)/radius);
        double c=std::cos(angle)*sign,sn=std::sin(angle)*sign;
        double x=(std::min(run,s)-run*.5)*sign+sn*radius;
        double steer=std::clamp(.5+std::max(s-run,-s)*.37,0.,1.);
        return {point(x,-c*radius),along*c+Axis{-along.y,along.x,0}*sn,
                std::atan(2.69/radius)*steer};
    }
};

inline unsigned hash(unsigned seed){
    seed^=seed>>16;seed*=0x7feb352du;seed^=seed>>15;seed*=0x846ca68bu;return seed^(seed>>16);
}
inline double fraction(unsigned seed){return hash(seed)/4294967296.;}
inline int index(Axis p){
    return (1799-std::clamp(int(p.y*.2),0,1799))*4800+std::clamp(int(p.x*.2),0,4799);
}

// Reject a complete candidate if any of the five-metre cells within its
// swept rectangle contains a path, road, building mask, trees, open water,
// weak coverage or a different field. Include clearance for the implement.
inline bool clear(const Track& track,const Land& land,const std::vector<uint32_t>& crop,
                  const std::vector<uint32_t>& canopy,const std::vector<uint32_t>& cover){
    auto key=crop[index(track.centre)]&65535u;
    double width=track.radius+9.25,length=.5*track.run+width;
    auto u=track.along,v=Axis{-u.y,u.x,0};
    double x=std::abs(u.x)*length+std::abs(u.y)*width;
    double y=std::abs(u.y)*length+std::abs(u.x)*width;
    if(track.centre.x<x||track.centre.x>24000-x||track.centre.y<y||track.centre.y>9000-y)return false;
    for(int iy=int((track.centre.y-y)*.2);iy<=int((track.centre.y+y)*.2);++iy)
    for(int ix=int((track.centre.x-x)*.2);ix<=int((track.centre.x+x)*.2);++ix){
        Axis here{ix*5+2.5,iy*5+2.5,0};
        auto delta=here-track.centre;
        if(std::abs(delta.dot(u))>length||std::abs(delta.dot(v))>width)continue;
        int n=index(here);
        auto field=crop[n];
        if((field&65535u)!=key||((field>>16)&255)<93||(canopy[n]&255)>3||
           (cover[n]&0xffffffu)||(field>>24)>3)return false;
        if(land.cover(here.x,here.y,0)>.6)return false;
    }
    // Bound grades along *and across* the driven line. A gentle field can
    // still contain a small bank or a depression.
    for(double d=0;d<track.circuit();d+=4.){
        Axis p=track.at(d).origin;
        double dx=land.meshHeight(p.x+2,p.y)-land.meshHeight(p.x-2,p.y);
        double dy=land.meshHeight(p.x,p.y+2)-land.meshHeight(p.x,p.y-2);
        if(dx*dx+dy*dy>.49)return false;
    }
    return true;
}

inline std::vector<Track> sites(const Land& land,const std::vector<uint32_t>& crop,
    const std::vector<uint32_t>& canopy,const std::vector<uint32_t>& cover){
    std::vector<Track> out;
    if(crop.size()!=4800*1800||canopy.size()!=crop.size()||cover.size()!=crop.size())return out;
    for(unsigned j=0;j<5000&&out.size()<19;j++){
        unsigned key=j*21313u+6065u;
        // Include some of the fields visible from the high scarp as well
        // as scattered plots in the wider valley. All use identical checks.
        Axis c=j<480?Axis{9600+fraction(key)*4300.,3400+fraction(key+1)*2600.,0.}:
                     Axis{220+fraction(key)*23560.,170+fraction(key+1)*8660.,0.};
        auto tag=crop[index(c)];
        if(((tag>>8)&255)!=128||!(tag&255)||((tag>>16)&255)<130)continue;
        bool occupied=false;
        for(auto& other:out)if((other.centre-c).length()<1910.){occupied=true;break;}
        if(occupied)continue;
        double bearing=(int(tag&255)-1)*.01241736;
        Track a{c,{std::cos(bearing),-std::sin(bearing),0},6.8+1.25*fraction(key+3),
                128.+85.*fraction(key+4),fraction(key+5),1.98+.94*fraction(key+6),key};
        if(!clear(a,land,crop,canopy,cover)){
            a.run=93.+23.*fraction(key+7);
            if(!clear(a,land,crop,canopy,cover))continue;
        }
        out.push_back(a);
    }
    return out;
}
} // namespace fieldwork
