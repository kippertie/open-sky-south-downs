#pragma once
#include "AirModels.hpp"
#include "AirContacts.hpp"

// A small row of forward red lights on the outside of the other canopy.
// The virtual camera cannot resolve individual LED dies beyond the flight
// line. Merge their beam footprints at distance, keeping the centre fixed
// to the glider, and feed the same atmosphere and depth test as the wing.
namespace neighbours::lights {
constexpr float emitter=1.06640625f;
inline double strength(double time,uint32_t serial,bool close){
    double period=close?.86:1.48;
    double phase=std::fmod(time+double(serial%199u)*.017,period);
    if(phase<0.)phase+=period;
    auto pulse=[](double dt,double length){
        double t=std::abs(dt)/length;
        return t>=1.?0.:1.-t*t*(3.-2.*t);
    };
    return pulse(phase-.10,close?.093:.067)+pulse(phase-.334,close?.093:.067);
}
inline bool draw(Mesh& mesh,const airside::Frame& body,Axis eye,double time,uint32_t id,
                 bool twoSeat,double closingSpeed,double tanH){
    using namespace airside;
    const auto centre=body.at(0.,1.723+(twoSeat?.78:0.),.273);
    V toward=eye-centre;
    double range=toward.length();
    if(range>2950.||range<1.5)return false;
    double forward=toward.dot(body.f);
    if(forward<=0.)return false;
    double x=toward.dot(body.r)/forward,y=toward.dot(body.u)/forward;
    double lobe=x*x*1.23+y*y*5.93;
    if(lobe>=1.)return false;
    double on=strength(time,id,range<1000.&&closingSpeed>28.);
    double power=on*(1.-lobe*lobe)*std::clamp((2950.-range)/1700.,0.,1.);
    if(power<.045)return false;
    // The longer horizontal dimension resolves as six discrete lights at
    // close range, reducing to one small luminous core at normal separation.
    auto patch=[&](double x,double rx,double ry){
        auto at=[&](double c,double s,float gain){
            V p=centre+body.r*(x+c*rx)+body.u*(s*ry);
            // Keep the high-radiance centre legible after the cockpit
            // glass, exposure and colour subsampling. A narrow core and
            // red falloff leave the centre at the canopy, even in a turn.
            Vec3 tint=tone({1.f,.050f,.010f},double(gain)*power);
            mesh.push_back({point(p),point(body.f),tint,emitter});
        };
        constexpr double ring[][2]={{1,0},{.707,.707},{0,1},{-.707,.707},{-1,0},{-.707,-.707},{0,-1},{.707,-.707},{1,0}};
        for(int i=0;i<8;i++){
            at(0.,0.,36.f);at(ring[i][0],ring[i][1],.055f);at(ring[i+1][0],ring[i+1][1],.055f);
        }
    };
    double disc=range*std::clamp(tanH,.15,1.2)*.00270*(.68+.32*on);
    if(disc<.022){
        for(int k=0;k<6;k++)patch(.022*(k-2.5),.0105,.009+disc*.20);
    }else patch(0.,std::hypot(.068,disc),std::hypot(.011,disc));
    return true;
}
}
