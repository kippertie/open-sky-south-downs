#pragma once
#include "Aero.hpp"
#include "GrobEngine.hpp"

namespace grob {
// The propeller turns anticlockwise as seen by the pilot. Body axes
// here are forward, right, down, hence the angular momentum is -X.
// A small downthrust and the offset shaft both contribute trim change.
inline void propulsion(aero::Loads& loads,const Flight& f,double angularAcceleration=0.){
    const auto& e=f.tourer.engine;
    const double inclination=.65*rad;
    const double offset=.125*std::clamp(f.alpha,-.28,.28)*std::min(1.,e.rpm/800.);
    const double momentum=engine_detail::shaftInertia*e.rpm*engine_detail::rpmToRadians;
    loads.apply({propellerX+f.cgShift,-offset,-propellerZ},
                {std::cos(inclination)*e.thrust,0.,std::sin(inclination)*e.thrust});
    loads.moment=loads.moment+Axis{e.torque+engine_detail::shaftInertia*angularAcceleration,
                                  momentum*f.yawRate,-momentum*f.pitchRate};
}

inline Axis inertia(const Load& l){
    // Composite wing and spar mass is distributed spanwise. The engine and
    // fuel tank both contribute to transverse inertia, on opposite arms.
    const double centre=l.arm(), shift=centre-datum;
    const double crew=l.crew*((centre-crewArm)*(centre-crewArm)+.072);
    const double tank=l.fuelMass()*(tankArm-centre)*(tankArm-centre);
    const double pitch=1620.+crew+tank+dry*shift*shift;
    return {4490.+l.crew*.1,pitch,4320.+pitch};
}
}
