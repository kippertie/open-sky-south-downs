#pragma once
#include "FrameRecorder.hpp"
#include "FlightTestPlan.hpp"
namespace flighttest {
inline void conditions(Sample& r,const Session& s,const Scene& scene,double elapsed){
    const auto& f=s.f;
    r.elapsed=elapsed;r.sim=f.time;r.x=f.x;r.y=f.y;
    r.alt=f.z/.3048;r.ias=f.ias*3600./1852.;r.bank=f.bank/ship::rad;
    r.heading=std::fmod(360.+f.hdg/ship::rad,360.);
    r.day=s.air.day;r.wind=s.air.speed*3600./1852.;
    r.windFrom=std::fmod(360.+s.air.from/ship::rad,360.);
    r.turbulence=s.air.turbulence;
    r.flags=(s.review?1:0)|(scene.rig.navFocus?2:0)|(scene.rig.skyHeld?4:0)
        |(s.stats?32:0)|(scene.cockpit?64:0);
    r.mode=int(scene.rig.mode);r.detail=scene.quality.level;
    r.vertices=scene.motionCount();r.visible=scene.visible.size();
}
}
