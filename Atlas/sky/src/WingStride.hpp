#pragma once
// Included inside launchview. Only the launch runner samples these cycles.
#include "CMURun.hpp"
namespace wingstride {
struct FrameSample {
    double m[20];
    V upper(double s)const{return V{s*m[13],m[14],m[15]}.unit();}
    V lower(double s)const{return V{s*m[16],m[17],m[18]}.unit();}
};
inline FrameSample sample(double phase,double run){
    const double p=64.*(phase-std::floor(phase));
    int i=int(p);
    double t=p-i;
    FrameSample result;
    for(int j=0;j!=20;++j){
        auto channel=[&](int n){return mix(capture[0][n&63][j],capture[1][n&63][j],run);};
        double a=channel(i-1),b=channel(i),c=channel(i+1),d=channel(i+2);
        result.m[j]=b+.5*t*(c-a+t*(2.*a-5.*b+4.*c-d+t*(3.*(b-c)+d-a)));
    }
    return result;
}
// Absolute distance along the launch line drives the pose. Short steps
// lengthen during acceleration then shorten again on the run-out. This
// integral and its derivative give the same result on pause or rewind.
struct Path {
    double detach,coast;
    struct Progress {double turns,inverseLength;};
    Progress at(double d)const{
        double e=std::exp(-d/1.22),q=std::clamp((d-detach)/coast,0.,1.);
        double brake=.594*q*q*q*q*q;
        return {.429+d/3.23+.70*(1.-e)+coast*brake*q/6.+.594*std::max(0.,d-detach-coast),
                1./3.23+(.70/1.22)*e+brake};
    }
    // Find where this step bears weight, even when it straddles a
    // change in speed. A constant phase width in metres would slide.
    double anchor(double d,double step)const{
        for(int i=0;i<4;++i){
            auto pos=at(d);
            d+=(step-pos.turns)/pos.inverseLength;
        }
        return d;
    }
};
// Lower envelope of slot 0's boot, sampled every 0.1 radian from
// the skinned rig. Integrating the support radius gives ankle advance
// as the heel rises over the planted forefoot.
struct Boot {
    double height,advance;
    static Boot at(double angle){
        constexpr double support[]={.101,.097,.094,.0898,.1018,.1178,.1332,.1481,.1623,.1753,.1872,
            .1974,.2056,.2123,.2170,.2196,.2199,.2185,.2154,.2104,.2038,.1952,.1846,.1722,.1590,.1443};
        double f=std::clamp(10.*angle+3.,0.,24.999999);
        int i=int(f);double roll=0.;
        for(int j=3;j<i;++j)roll+=.05*(support[j]+support[j+1]);
        for(int j=3;j>i;--j)roll-=.05*(support[j]+support[j-1]);
        double height=mix(support[i],support[i+1],f-i);
        return {height,roll+(f-i)*.05*(support[i]+height)};
    }
};
struct Swing { V ankle; double pitch,rise,roll; };
inline Swing foot(const FrameSample& motion,const Path& path,double travel,double phase,
                  double stepLength,double run,double walk,double k){
    auto p=motion.m;
    // Align the capture's mid-stance with the planted foot. Ease to
    // recorded flight only after toe-off, then settle before landing.
    double last=std::floor(phase),u=phase-last;
    double lift=mix(.295,.149,run),land=mix(.773,.936,run);
    double free=ease(lift,lift+.108,u)*(1.-ease(land-.100,land,u));
    double capturedLength=mix(1.775,2.636,run);
    double scale=std::clamp(stepLength/capturedLength,.56,1.007);
    double pitch=p[10];
    // Flatten the shoe on the loaded part of the stride.
    pitch-=.035*std::tanh(pitch/.047);
    if(pitch<0.) pitch=.2*std::tanh(pitch/.2);
    pitch*=walk;
    auto sole=Boot::at(pitch);
    double support=0.;
    if(free<1.){
        double mid=path.anchor(travel,last+(u>.5?1.:0.)-(k>0?.5:0.));
        support=mid-travel+sole.advance;
    }
    double y=mix(support,p[8]*scale,free);
    // The measured toe and heel heights include the boot's rotation.
    // Retain a little air under the swinging shoe on either gait.
    double swing=ease(lift,lift+.109,u)*(1.-ease(land-.106,land,u));
    double expected=p[9]+.092-sole.height;
    double minAir=.015+.018*run;
    double clearance=.5*(expected+minAir+std::hypot(expected-minAir,.017));
    double z=sole.height+clearance*swing*walk;
    constexpr double width=.061;
    double x=mix(width,std::clamp(p[7],.047,.114),free*.70);
    return {{k*mix(.144,x,walk),mix(k*.085,y,walk),z},pitch,clearance*swing*walk,sole.advance*(1.-free)};
}
}
