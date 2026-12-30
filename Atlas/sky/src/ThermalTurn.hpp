#pragma once
#include "Session.hpp"
// A reproducible test flight for judging the thermal trace and camera.
// Run through Session at 120 Hz. No pose edits, position targets, weather
// queries or scripted aircraft rates. The bank and core drift are outcomes.
namespace thermalturn {
inline void start(Session& s){
    s.route=0;s.wind=Session::dayWind(soaring::Single);s.assist=0;
    s.weatherSeed=17;s.spring=false;s.cgShift=s.ballast=0.;
    s.reset();s.setPaused(false);
}
inline double pointer(double u){
    return std::copysign((std::sqrt(.69*.69+1.24*std::abs(u))-.69)/.62,u);
}
inline double ramp(double t,double when,double duration){
    double q=std::clamp((t-when)/duration,0.,1.);
    return q*q*(3.-2.*q);
}
inline void steer(Session& s){
    const auto& f=s.f;
    const double t=f.time;
    // Slow gently and feed in left stick over three seconds. Heading
    // feedback fades out on entry. Keep the same bank demand in every
    // sector so the first turn crosses the weaker edge of the lift.
    double turn=ramp(t,31.,3.);
    double bank=-36.5*ship::rad*turn;
    // Approximate elevator setting from the release trim curve and the
    // extra lift required in a bank. Correct speed and damp the phugoid
    // with the air-relative vertical velocity already seen by Flight.
    double lift=1./std::max(.5,std::cos(f.bank));
    double v=28.-2.5*ramp(t,26.,8.);
    double x=.70991*(lift*28.*28./(v*v)-1.);
    double pull=(15.85*x+3.35*x*x)/17.5+.048*(f.ias-v)-.075*(f.climb-f.airLift+.73);
    double stick=.55*(1.275-f.hdg)*(1.-turn)+1.35*(bank-f.bank)-.45*f.rollRate;
    // Use the inverse of Session's pointer response and rate-limit the hand.
    auto move=[](double& hand,double a){
        double to=pointer(std::clamp(a,-.72,.72));
        hand+=std::clamp(to-hand,-.011,.011);
    };
    move(s.x,stick);move(s.y,pull);
}
inline void advance(Session& s,const Land& land){
    steer(s);
    s.advance(ReplayTape::step,land);
}
}
