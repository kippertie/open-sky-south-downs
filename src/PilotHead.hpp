#pragma once
#include "Core.hpp"

// A restrained head, measured relative to the normal seated 1 g pose.
// All vectors here are body forward / right / down. Store the entire state
// in the replay at the flight integrator's rate, independently of rendering.
struct PilotHead {
    static constexpr Axis eye{.66, 0, -.44}; // seat rig reference, installed by ViewRig
    Axis offset{}, velocity{};               // m, m/s
    Axis angle{}, angularVelocity{};         // rotation vector (rad), rad/s
    Axis lastRate{}, meanLoad{};
    bool initialised=false;

    void step(const Flight &f, double h) {
        if (h<=0) return;
        const Axis rate{f.rollRate, f.pitchRate, f.yawRate};
        const Axis alpha=initialised ? (rate-lastRate)*(1./h) : Axis{};
        const Axis arm{eye.x+f.cgShift, eye.y, eye.z};
        // Specific force excludes gravity already. Add tangential and
        // centripetal acceleration at the seat, then remove the preload.
        const Axis load=f.specific + alpha.cross(arm) + rate.cross(rate.cross(arm))
                        + Axis{0,0,9.80665};
        if (!initialised) meanLoad=load;
        lastRate=rate;
        initialised=true;

        // Buffet is driven by actual unsteady loads. The wing's buffet and
        // separation signals increase the response to their fast component.
        meanLoad=meanLoad+(load-meanLoad)*(-std::expm1(-12.*h));
        const double rough=.45*std::clamp(f.buffet,0.,1.)+.8*std::clamp(f.shudder,0.,1.);
        // Pressure at the separated root and the wake supply amplitude
        // only. The sign, timing and frequency content are entirely from
        // the accelerometer at this eye point, including tail moments.
        const double wake=std::clamp(f.unsteady,0.,1.);
        const Axis impulse=(load-meanLoad)*wake;
        // Approximate seat transmission from the symmetric high-frequency
        // bending mode. Driven by solver displacement, including ring-down.
        const Axis a=load+(load-meanLoad)*rough+impulse*2.4+
                     Axis{12.*f.structure.twist,0.,-215.*f.structure.mode};

        // Provisional seat/neck compliance, independent of the airframe.
        // Soft travel limits keep the eye clear of the canopy at high g.
        auto limit=[](double v,double travel) {
            return v/std::sqrt(1.+(v/travel)*(v/travel));
        };
        // A short seat impulse as the wings load up. This component
        // washes out even in a sustained, banked climb. No core query.
        const double jolt=limit(load.z-meanLoad.z,4.2);
        const double kick=limit(alpha.x,1.25);
        const Axis translation{limit(-.0019*a.x,.038), limit(-.0024*a.y-.0015*kick,.048),
                               limit(-.00125*a.z-.00235*jolt,.040)};
        const Axis tilt{limit(-.00095*a.y-.0011*alpha.x-.0035*kick-.017*rate.x-.0010*impulse.y,.033),
                        limit(.0009*a.x+.00032*a.z+.00066*jolt-.0011*alpha.y-.013*rate.y+.00185*impulse.z,.030),
                        limit(-.0013*alpha.z-.017*rate.z,.035)};
        // Exact critically damped spring update for constant input over h.
        auto settle=[h](Axis &x,Axis &v,Axis target,double omega) {
            const Axis d=x-target, b=v+d*omega;
            const double decay=std::exp(-omega*h);
            x=target+(d+b*h)*decay;
            v=(v-b*(omega*h))*decay;
        };
        settle(offset,velocity,translation,23.+8.*wake);
        settle(angle,angularVelocity,tilt,27.+9.*wake);
    }
};
