#pragma once
#include "ClubSites.hpp"
#include "Core.hpp"
// A representative flying-day choice, in the direction of launch.
// Two rows of aircraft, a tow-through gap and a fire vehicle. Layout is
// shared by the visual scene, tow positioning and contact geometry.
// Source: Lasham airfield manual, Launchpoint Setup, December 2023.
namespace airdrome::line {
constexpr double station=328.;
struct Plan {
    int slot=0;
    bool west()const{return slot&1;}
    bool hard()const{return slot&2;}
    int number()const{return west()?27:9;}
    double bearing()const{return lasham.heading()-(west()?M_PI:0.);}
    double towLane()const{return hard()?19.65:15.95;}
    double winchLane()const{return hard()?-14.1:-36.85;}
    double caravan()const{return hard()?-2.68:-10.72;}
    Axis at(double right,double forward)const{
        double a=west()?lasham.length()-station-forward:station+forward;
        double b=west()?right:-right;
        return {lasham.east(a,b),lasham.north(a,b),0.};
    }
};
inline Plan plan(const Weather& w){
    int direction=std::cos(w.from-lasham.heading())>=0.?0:1;
    bool winter=w.ordinal>0&&(w.ordinal>=320||w.ordinal<=59);
    bool damp=w.pattern==fronts::Drizzle||w.pattern==fronts::Showers||w.pattern==fronts::Thunder;
    return {direction+((winter||damp)?2:0)};
}
} // namespace airdrome::line
