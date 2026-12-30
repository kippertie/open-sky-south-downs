#pragma once
// Offscreen, no flight rendering, direct 240 Hz launch dynamics.
#include "TowControl.hpp"
#include "FlightDay.hpp"
#include "Session.hpp"
#include <cassert>
#include <cstdio>
using namespace towing;
static constexpr double dt=1./240.;
static Controls controls(){
    Controls c;c.gear=1.;c.flap=1;return c;
}
static Weather april(bool local){
    Session s;s.wind=Session::dayWind(soaring::Fair);s.weatherSeed=17;s.applyWeather();
    flightday::spring.apply(s.air);
    if(local){s.air.from=265.*ship::rad;s.air.speed=7.;s.air.turbulence=.45;}
    return s.air;
}
