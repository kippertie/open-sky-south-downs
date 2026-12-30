#pragma once
#include "Airways.hpp"
#include <array>
#include <cmath>

// Match the seasonal ground textures and the close material in Elements.h.
// Work in scene metres to preserve small offsets at a long distance from
// the origin. A tag is the low byte of a parcel, plus bit 8 on early pages.
namespace fieldlife {
struct Wheels {
    float u,v,pitch,offset;
    static const Wheels& layout(unsigned tag){
        static const auto plans=[]{
            std::array<Wheels,512> a{};
            for(unsigned i=0;i<a.size();++i){
                float angle=(i&31u)*.09817477f;
                bool early=i&256u;
                a[i]={-std::sin(angle),std::cos(angle),
                      early?24.f:18.f+6.f*float((((i&255u)*5)+2)%3),
                      early?.934f:.913f};
            }
            return a;
        }();
        return plans[tag&511u];
    }
    inline float band(float x,float y)const{
        float p=v*y+u*x+1.12f*std::sin(.006f*x+.004f*y);
        return p-pitch*std::floor(p/pitch+.5f);
    }
    template<class Growth>
    inline void press(float x,float y,float edge,Growth& site)const{
        if(edge<=5.f||site.amount<=0.f)return;
        float p=band(x,y);
        float d=std::abs(p)-offset;
        if(std::abs(d)>.435f)return;
        // Full width is 34 cm with brushed shoulders. A headland
        // attenuates a pass before it can run through a hedge or gate.
        float marks=elements::ease((edge-5.f)*.14f)*
                    elements::ease((.435f-std::abs(d))/.265f);
        if(marks<=0.f||1.f-marks>=site.amount)return;
        float side=(p<0.f?-1.f:1.f)*(d<0.f?-1.f:1.f)*marks;
        site.amount=1.f-marks;
        site.lean={side*u,side*v};
    }
};
struct Planting {
    unsigned tag=0;
    float edge=0;
};
}
