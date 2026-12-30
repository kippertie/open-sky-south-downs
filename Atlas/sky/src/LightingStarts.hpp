#pragma once
#include "Session.hpp"

// These are normal, repeatable pilot releases. The weather clock advances
// from exactly the same phase on a restart, independently of the last flight.
namespace sunward {
inline void configure(Session& s,bool cloud){
    s.route=cloud?0:1;
    s.wind=Session::dayWind(cloud?soaring::Single:soaring::Blue);
    s.applyWeather();
    auto& w=s.setup.weather;
    w=s.air;
    w.ordinal=cloud?172:100;
    w.epoch=cloud?310.:21120.;
    w.from=.42;w.speed=cloud?5.:4.5;
    w.turbulence=cloud?.12:.20;
    auto f=startFlight(s.route,w);
    // Cross the growing cell westbound. The shadow passes the crown first,
    // then the broken western margin, with a view down into the valley.
    f.x=cloud?10955.:13130.;
    f.y=cloud?3055.:4030.;
    f.z=cloud?1920.:324.;
    f.hdg=(cloud?270.:273.)*ship::rad;
    f.tas=f.ias/std::sqrt(ship::sigma(f.z));
    f.setAxes();
    s.setup.release=f;
    s.setup.active=true;
    s.setup.lighting=cloud?1:2;
    s.setup.name=cloud?"Above the cloud":"West along the ridge";
}
// Ordinary release. No scripted flare, protected corridor or contact override.
inline void approach(Session& s,const Land& land){
    configure(s,false);
    auto& w=s.setup.weather;
    w.speed=3.;w.from=0.;w.turbulence=.04;w.epoch=2400.;
    auto& f=s.setup.release;
    f.x=15340.;f.y=4440.;f.z=land.contactHeight(f.x,f.y)+13.;
    f.hdg=0.;f.ias=28.;f.tas=f.ias/std::sqrt(ship::sigma(f.z));
    f.surfaces.gear=1.;f.pilot.gear=1.;f.setAxes();
    s.setup.lighting=3;s.setup.name="Grass approach";
}
// Short finals to two mapped off-airfield plots. These use the same tyre,
// pilot, terrain and obstacle checks as an unscripted cross-country flight.
inline bool practice(Session& s,const Land& land,int tag){
    if(tag<3||tag>5)return false;
    approach(s,land);
    if(tag==3)return true;
    const bool low=tag==4;
    auto& f=s.setup.release;
    f.x=low?17445.:17232.;
    f.y=low?4565.:7008.;
    f.z=land.contactHeight(f.x,f.y)+(low?10.:8.);
    f.hdg=(low?180.:135.)*ship::rad;
    f.tas=f.ias/std::sqrt(ship::sigma(f.z));f.setAxes();
    auto& w=s.setup.weather;
    w.speed=4.;w.from=f.hdg;
    s.setup.lighting=tag;
    s.setup.name=low?"Low crop approach":"Ploughed field approach";
    return true;
}
inline void frame(Scene& scene,Session& s){
    if(scene.rig.followShadow)scene.cockpit=true;
    scene.rig.followShadow=false;
    if(!s.setup.active||!s.setup.lighting)return;
    auto& v=scene.rig;
    v.mode=ViewMode::Pilot;
    v.cutaway=v.showPedals=v.instruments=v.navFocus=false;
    v.navMix=v.glance=v.skyMix=0;
    v.followShadow=s.setup.lighting==1;
    scene.cockpit=!v.followShadow;
    scene.diagnostics=0;
}
}
