#pragma once
#include "Session.hpp"

// Optional repeatable cockpit starts for the cloud comparison build. They
// use the ordinary flight session, native weather presets and controls.
// Opening a normal flight never consults this table.
namespace cloudflights {
struct Start {
    const char* label;
    fronts::Pattern pattern;
    double east,north,altitude,heading,gaze,seconds;
    double epoch=9000.;
};
inline constexpr Start starts[]={
    {"Rising air",           fronts::Strong,    12090,  7770,   935,   133,   7,0},
    {"Beside a billow",      fronts::Strong,    12474.8,8482.8,1937.2,145.4,-3.6,0},
    {"Looking to the south", fronts::Strong,    12228.1,9283.1,2048,  174.6,-1.3,0},
    {"Along cloud base",     fronts::Strong,    11902.4,7381.5,1483,  210,   8,0},
    {"Into the light",       fronts::Strong,    12090,  7770,  1060,  243,  17,36},
    {"Above the ridge",      fronts::Strong,    11820,  4800,   410,   70,  13,27},
    {"Above the sheet",      fronts::Stratus,   12080,  7100,  1280,  173,  -1,0},
    {"On the shower line",   fronts::Showers,   12090,  7770,   822,  127,  11,0},
    {"Thunder towers",       fronts::Thunder,   14600,  7400,  2350,  140,  12,0},
    {"Sea-breeze front",     fronts::SeaBreeze, 12090,  6416,   600,   72,   6,0,1800.},
    {"Evening turn",         fronts::Strong,    12090,  7770,   910,  244,   8,0,19400.}
};
inline constexpr int count=int(sizeof(starts)/sizeof(starts[0]));
inline void configure(Session& s,const Start& start) {
    Weather w;
    fronts::apply(w,start.pattern);
    w.ordinal=172;w.epoch=start.epoch;w.seed=17;
    Flight f=startFlight(0,w);
    f.x=start.east;f.y=start.north;f.z=start.altitude;
    f.hdg=start.heading*ship::rad;f.time=start.seconds;
    f.tas=f.ias/std::sqrt(ship::sigma(f.z));f.setAxes();
    s.route=0;s.wind=Session::dayWind(soaring::Fair);
    s.fieldSources=w.fieldSources;s.weatherSeed=w.seed;
    s.setup={true,w,f,start.label,0};
}
inline void aim(Scene& scene,Session& s,const Start& start) {
    s.elevation=start.gaze*ship::rad;
    s.setPaused(true);
    // Keep the pilot's own FOV, seat and display calibration.
    auto& rig=scene.rig;
    rig.mode=ViewMode::Pilot;
    rig.mounted=rig.followShadow=rig.cutaway=rig.showPedals=rig.instruments=rig.navFocus=false;
    rig.navMix=rig.glance=rig.skyMix=0.;
    scene.cockpit=true;scene.diagnostics=0;
    ++scene.lensTake;
}
}
