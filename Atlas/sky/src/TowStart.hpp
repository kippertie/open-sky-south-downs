#pragma once
#include "LaunchPlan.hpp"
#include "Landing.hpp"
namespace towing {
inline Axis hook(const Flight& f){
    // Connection beneath the two rubber lips at station 1.226 in the JM drawing.
    return fieldroll::point(f,lak17::hookX+lak17::dx,0.,lak17::dz-.277);
}
inline double headingFor(const Weather& w){
    return airdrome::line::plan(w).bearing();
}
inline int runwayFor(const Weather& w){return headingFor(w)>0.?9:27;}
inline double towSpeed(double ballast){
    // Indicated m/s. LAK 18 m minimums are 120 and 125 km/h dry / wet.
    // Keep room for a gust during the first turn and while levelling off.
    return 35.1+.55*aero::sat(ballast/25.)+.85*aero::sat(ballast/150.);
}
inline Flight start(const Land& land,const Weather& w,Destination destination,bool assisted=true){
    Flight f;State& t=f.tow;
    t.destination=destination;t.assist=assisted;
    auto plan=airdrome::line::plan(w);
    f.launchLayout=plan.slot;
    t.runway=plan.number();t.heading=t.bearing=f.hdg=plan.bearing();
    auto place=plan.at(plan.towLane(),0.);
    f.x=place.x;f.y=place.y;
    t.field=land.contactHeight(f.x,f.y);f.z=t.field+.64;
    t.launch={f.x,f.y,t.field};t.onWheel=t.tugGround=true;
    t.side=std::sin(w.from-f.hdg)>.05?1:-1; // windward wing
    f.ias=f.tas=f.vario=f.needle=0.;f.flexLeft=f.flexRight=-.054;
    f.surfaces.gear=f.pilot.gear=1.;f.surfaces.flap=f.pilot.flap=0.;
    f.pilot.task=PilotMotion::Tow;f.pilot.phase=PilotMotion::ReadyTow;
    f.pilot.active=true;f.pilot.reach=1.;
    f.pitch=.132+std::atan(fieldroll::grade(land,f.x,f.y).along(forward(f.hdg)));
    for(int j=0;j<5;j++){
        f.setAxes();f.z-=fieldroll::gap(land,fieldroll::tyre(f));
        f.pitch+=std::clamp(fieldroll::tailGap(f,land)/4.,-.022,.022);
    }
    double a=0,b=.23;
    for(int i=0;i<13;i++){
        f.bank=t.side*(a+b)*.5;f.setAxes();
        f.z-=fieldroll::gap(land,fieldroll::tyre(f));
        if(fieldroll::wing(f,land).clearance>.012)a=std::abs(f.bank);else b=std::abs(f.bank);
    }
    t.wingRest=f.bank;
    t.tug=hook(f)+forward(t.heading)*(rope+tugArm-1.12);
    t.tug.z=land.contactHeight(t.tug.x,t.tug.y)+axleHeight;
    t.range=(aft(t)-hook(f)).length();t.rpm=1050.;
    t.aim=destination==Downs?Axis{-31060.,21300.,t.field+940.}:Axis{-34220.,35580.,t.field+610.};
    t.lastEnd=hook(f);
    return f;
}
}
