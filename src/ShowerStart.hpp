#pragma once
#include "Session.hpp"

namespace sunward {
// Early summer, 16:20 UTC. Sun astern and a mature cell just under
// 1.4 km ahead. No forced precipitation or scripted performance change.
inline bool shower(Session& s,const Land& land){
    constexpr double east=38991.,north=18517.,height=425.;
    if(!land.within(east,north)||land.flowHeight(east,north)>height-100.)return false;
    s.route=0;
    s.wind=Session::dayWind(soaring::Fair);
    s.weatherSeed=17;
    s.applyWeather();
    auto& w=s.setup.weather;
    w=s.air;
    w.ordinal=172;w.epoch=15600.;
    w.from=.42;w.speed=5.;w.turbulence=.12;
    w.moisture=.0015;
    auto f=startFlight(s.route,w);
    f.x=east;f.y=north;f.z=height;
    f.hdg=88.*ship::rad;
    f.tas=f.ias/std::sqrt(ship::sigma(f.z));
    f.setAxes();
    s.setup.release=f;
    s.setup.active=true;s.setup.lighting=6;
    s.setup.name="Sunlit shower";
    return true;
}
}
