#pragma once
#include "VehicleKit.hpp"

namespace groundfleet {
// The sun projection shows the rider or the cab, while this short-range
// pass accounts for sky blocked by a tyre and underbody. Four samples
// from the *driving surface* keep the print on hills and bridge decks.
// Contact vertices go to the existing translucent buffer, in eye space.
template<class Deck>
struct RoadContact {
    Mesh* dst;
    const Land& land;
    const Deck& deck;
    const Placement& self;
    double range;
    explicit operator bool()const{
        return dst&&self.viewer&&range<94.&&self.opacity>.021;
    }
    void spot(double dx,double dy,double rx,double ry,double strength)const{
        auto eye=*self.viewer;
        auto corner=[&](float u,float v){
            V p=self.point({dx+rx*u,dy+ry*v,0.});
            p.z=deck.height(land,p.x,p.y);
            V local=p-V{eye.x,eye.y,eye.z};
            return Vertex{{float(local.x),float(local.y),float(local.z+.009)},
                {0,0,1},{u,v,float(strength*self.opacity)},5.8125f};
        };
        auto a=corner(-1,-1),b=corner(1,-1),c=corner(1,1),d=corner(-1,1);
        // Crossing a parapet or split level would draw an inclined screen.
        auto safe=[](const Vertex& a,const Vertex& b,double r){
            return std::abs(a.p.z-b.p.z)<.029+.884*r;
        };
        if(!safe(a,b,rx)||!safe(c,d,rx)||!safe(a,d,ry)||!safe(b,c,ry))return;
        dst->insert(dst->end(),{a,b,c,a,c,d});
    }
    void tread(double x,double width,double r,bool dual=false)const{
        for(double sign:{-1.,1.})
            spot(x,sign*width,1.02*r,(dual?1.06:.79)*r,.475);
    }
};
} // namespace groundfleet
