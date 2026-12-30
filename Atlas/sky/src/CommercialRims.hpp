#pragma once
#include "FreightSize.hpp"
#include <stdexcept>

namespace groundfleet::road {
// Vents and lug nuts are the only visible non-circular wheel features.
// They exist on the close mesh only. Each axle uses its actual radius.
// A trailer's wheels turn in its own articulated coordinate system.
struct CommercialRims {
    struct Face {uint32_t first,last;double axle,radius;bool steer;};
    std::array<Face,8> faces{};
    int count=0;
    void remember(size_t first,size_t last,const Axle& a,bool steering){
        if(count==int(faces.size()))throw std::length_error("commercial axle count");
        faces[count++]={uint32_t(first),uint32_t(last),a.x,a.r,steering};
    }
    void turn(Mesh& out,size_t start,const Mesh& stock,const Placement& frame,double travel,double speed)const{
        if(!count||frame.opacity<=0.||(travel==0.&&speed==0.))return;
        const V base=frame.viewer?frame.p-V{frame.viewer->x,frame.viewer->y,frame.viewer->z}:frame.p;
        auto pack=[](V a){return P{float(a.x),float(a.y),float(a.z)};};
        for(int i=0;i<count;i+=2){
            const auto& pair=faces[i];
            const double r=pair.radius,angle=travel/r;
            const double c=std::cos(angle),s=std::sin(angle);
            const V x=frame.f*c-frame.u*s,z=frame.f*s+frame.u*c;
            const V centre=base+(frame.f-x)*pair.axle+(frame.u-z)*r;
            // Eight holes per revolution. At speed replace the strongest
            // contrast by the tone of the steel immediately behind it.
            const double hz=std::abs(speed)*8./(2.*M_PI*r);
            const double t=std::clamp((hz-6.)/27.,0.,1.);
            const float mix=float(.947*t*t*(3.-2.*t));
            P plate=tint(pair.steer?tin:rail,1./255.);
            for(int j=i;j<i+2;j++)for(uint32_t k=faces[j].first;k<faces[j].last;k++){
                const auto& v=stock[k];
                auto& d=out[start+k];
                d.p=pack(centre+x*v.p.x+frame.l*v.p.y+z*v.p.z);
                auto n=x*v.n.x+frame.l*v.n.y+z*v.n.z;
                d.n=pack((n*(1.-mix)+frame.l*std::copysign(mix,v.n.y)).unit());
                d.c.x+=mix*(plate.x-d.c.x);
                d.c.y+=mix*(plate.y-d.c.y);
                d.c.z+=mix*(plate.z-d.c.z);
            }
        }
    }
};
} // namespace groundfleet::road
