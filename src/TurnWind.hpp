#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
namespace instrument {
// A complete consumer contract. No weather, simulator state or procedural seed.
struct Fix { double time,east,north,tas,te; };
struct Estimate {
    bool valid=false;
    double east=0,north=0,residual=0,turn=0,seconds=0,climb=0;
    double speed()const{return std::hypot(east,north);}
    double fromDegrees()const{return std::fmod(std::atan2(-east,-north)*180./3.141592653589793+360.,360.);}
};
// Fit the translation of the airspeed circle in the ground velocity plane.
// Expand |G-W|² = TAS². Centring eliminates the constant |W|² and also
// removes a common offset in squared airspeed, e.g. small steady descent.
// Returns unknown on short arcs, direction changes, gaps and poor fits.
// Use a fresh ordered history on each replay seek. Window at most 45 seconds.
inline Estimate wind(const std::vector<Fix>& fixes){
    constexpr double pi=3.141592653589793;
    Estimate out;
    if(fixes.size()<16)return out;
    double t=0,mx=0,my=0,mz=0,xx=0,xy=0,yy=0,xz=0,yz=0,zz=0;
    double heading=0,turn=0,variation=0;
    for(size_t i=fixes.size()-1;i>0;i--){
        auto a=fixes[i-1],b=fixes[i];
        double dt=b.time-a.time;
        if(dt<=0||dt>1.2||!std::isfinite(dt))return {};
        if(t+dt>45.)break;
        double x=(b.east-a.east)/dt,y=(b.north-a.north)/dt,v=(a.tas+b.tas)*.5;
        if(!std::isfinite(x+y+v+a.te+b.te)||v<8||v>85||std::hypot(x,y)<4)return {};
        double course=std::atan2(x,y);
        if(t){
            double d=std::remainder(heading-course,2*pi);
            if(std::abs(d)>.85)return {};
            turn+=d;variation+=std::abs(d);
        }
        heading=course;
        double z=.5*(x*x+y*y-v*v);
        mx+=dt*x;my+=dt*y;mz+=dt*z;
        xx+=dt*x*x;xy+=dt*x*y;yy+=dt*y*y;
        xz+=dt*x*z;yz+=dt*y*z;zz+=dt*z*z;
        out.climb+=dt*.5*(a.te+b.te);
        t+=dt;
        if(std::abs(turn)>=2*pi)break;
    }
    out.turn=turn*180./pi;out.seconds=t;
    if(std::abs(turn)<1.76*pi||variation>1.25*std::abs(turn)||t<8.)return out;
    out.climb/=t;
    xx-=mx*mx/t;xy-=mx*my/t;yy-=my*my/t;
    xz-=mx*mz/t;yz-=my*mz/t;zz-=mz*mz/t;
    double det=xx*yy-xy*xy;
    if(det<.08*(xx+yy)*(xx+yy)||xx+yy<64.*t)return out;
    out.east=(yy*xz-xy*yz)/det;out.north=(xx*yz-xy*xz)/det;
    out.residual=std::sqrt(std::max(0.,(zz-out.east*xz-out.north*yz)/(xx+yy)));
    out.valid=out.residual<1.65&&out.speed()<35;
    return out;
}
}
