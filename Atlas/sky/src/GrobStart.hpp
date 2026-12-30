#pragma once
#include "GrobGround.hpp"

namespace grob {
// First estimate for the trim wheel. The extra elevator remains free to
// the player and the actual wake, thrust and masses still balance in flight.
inline double trimAt(const Load& payload,double indicated){
    const double cl=2.*payload.mass()*g/(1.225*area*indicated*indicated);
    return trimFor(.1477-.227*cl+.69*cl*payload.shift());
}
inline void config(Flight& f,Controls& c,Start mode,const Load& payload){
    auto& t=f.tourer;
    t={};t.equipped=true;t.origin=mode;t.load=payload;
    f.cgShift=t.load.shift();f.ballast=0.;
    f.surfaces={};f.pilot={};f.pilot.active=true;
    f.tow={};f.motor={};f.landing={};f.structure={};
    f.surfaces.gear=f.pilot.gear=1.;
    double assist=c.assist;
    c={};c.assist=assist;c.gear=1.;
    engineInit(t,c.piston,mode);
    t.gear.parked=c.piston.parking;
    t.commanded=c.piston.throttle;t.throttleHand=t.engine.throttle;
}
inline void airborne(Flight& f,Controls& c,Start mode,const Load& payload){
    // Preserve the map, time and course chosen in the existing flight setup.
    const auto original=f;
    f={};
    f.x=original.x;f.y=original.y;f.z=original.z;
    f.hdg=original.hdg;f.bank=original.bank;f.launchLayout=original.launchLayout;
    config(f,c,mode,payload);
    const bool powered=mode==Start::Cruise;
    f.tourer.gear.departed=true;
    f.tas=powered?45.:31.95*std::sqrt(payload.mass()/(gross*ship::sigma(f.z)));
    f.ias=f.tas*std::sqrt(ship::sigma(f.z));
    c.trim=trimAt(payload,f.ias);
    f.surfaces.elevator=neutral(c.trim);
    f.tourer.tab=c.trim*.355;
    f.needle=f.vario=powered?0.:-1.14*std::sqrt(payload.mass()/(gross*ship::sigma(f.z)));
    f.alpha=payload.mass()*g/(.5*1.225*area*f.ias*f.ias*5.54)-.086;
    f.pitch=f.alpha+(powered?0.:-1./28.);
    f.structure.vmax=f.structure.vne=speedLimit(f.z);
    f.setAxes();
}
inline Flight runway(const Land& land,const Weather& weather,Controls& c,Start mode,const Load& payload){
    Flight f;
    auto plan=airdrome::line::plan(weather);
    // Start beyond the assembled launch grid, on the centre of the hard
    // runway. No traffic, runway occupancy or air traffic clearance implied.
    const auto place=plan.at(0.,152.);
    f.hdg=plan.bearing();f.x=place.x;f.y=place.y;
    f.launchLayout=plan.slot;
    config(f,c,mode,payload);
    c.trim=trimAt(payload,110./3.6);
    f.surfaces.elevator=neutral(c.trim);
    f.tourer.tab=c.trim*.355;
    rest(f,land);
    auto& t=f.tourer;
    t.centreX=f.x;t.centreY=f.y;t.fieldLevel=f.z;t.bearing=f.hdg;
    t.launchHelp=true;
    return f;
}
}
