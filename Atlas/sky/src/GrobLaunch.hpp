#pragma once
#include "GrobAero.hpp"

namespace grob {
// Optional runway lesson. Use only ordinary aileron, rudder and elevator
// inputs. The same tyres, airflow, wind, mass, propeller and landing code
// run whether the player or the helper provides a control movement.
inline void departure(Flight& f,Controls& c,double dt){
    auto& t=f.tourer;
    const auto& gear=t.gear;
    const double v=f.ias;
    const double scale=std::sqrt(t.load.mass()/gross);
    const double ias=v/scale;
    const double rate=f.rollRate;
    const double agl=f.z-t.fieldLevel;
    const double manual=std::max({std::abs(c.stick),std::abs(c.pull),std::abs(c.rudder)});
    const double neutral=1.-aero::smooth(.01,.08,manual);
    const bool pilotOverride=c.assist<=0||manual>.24||gear.toe[0]>.15||gear.toe[1]>.15;
    if(pilotOverride||
       (gear.departed&&agl>48.)||std::abs(f.bank)>.30||
       (gear.departed&&c.piston.throttle<.65)||(std::abs(f.beta)>.5&&gear.departed))
        t.launchHelp=false;
    // Leave a low-amplitude compensation for the installed engine's
    // reaction torque to coordinated feet, including in an ordinary cruise.
    double trim=std::clamp(-t.engine.torque/(25.*std::max(75.,v*v)),-.025,.025);
    trim*=pilotOverride?0.:c.assist*neutral*aero::smooth(6.,26.,v);
    const double east=std::cos(t.bearing),north=-std::sin(t.bearing);
    const double lateral=(f.x-t.centreX)*east+(f.y-t.centreY)*north;
    const double crosswind=f.windEast*east+f.windNorth*north;
    const double crab=std::clamp(-crosswind/std::max(12.,f.tas),-.26,.26);
    const double angle=std::remainder(f.hdg-t.bearing,2.*M_PI);
    const double off=std::abs(angle);
    if(off>.45||std::abs(lateral)>25.)t.launchHelp=false;
    if(t.launchHelp&&c.piston.throttle>.35&&!gear.parked){
        const double airborne=aero::smooth(0.,1.6,gear.airTime);
        const double intent=1.-aero::smooth(.04,.24,manual);
        const double fade=1.-aero::smooth(24.,48.,agl);
        const double k=fade*intent*c.assist;
        // Crosswind needs earlier correction for drift and more usable pedal
        // travel. Retain some pedal travel for the pilot at the limit.
        const double crossAuthority=aero::smooth(2.8,6.,std::abs(crosswind));
        const double lateralSpeed=f.extra[0]*east+f.extra[1]*north;
        const double error=angle+std::clamp(lateral*(.037+.014*crossAuthority)+.047*crossAuthority*lateralSpeed,-.24,.24);
        const double pedalLimit=.52+.17*crossAuthority;
        const double pedal=std::clamp(-(3.+.75*crossAuthority)*error-(.78+.22*crossAuthority)*f.yawRate,-pedalLimit,pedalLimit);
        // Hold the wings closer to level just after lift-off in a crosswind.
        // Blend in the bank for track correction as wing clearance increases.
        const double wingClear=aero::smooth(.95,4.5,t.wingClearance);
        const double nearSurface=crossAuthority*(1.-wingClear);
        const double bank=std::clamp((crab-angle-.01*lateral)*.70,-.085,.085)*airborne*wingClear;
        const double rollLimit=.23+.08*nearSurface;
        const double roll=std::clamp((1.34+.68*nearSurface)*(bank-f.bank)-(.40+.16*nearSurface)*rate,-rollLimit,rollLimit);
        const double wet=std::clamp(f.wetness,0.,1.);
        const double raise=aero::smooth(7.4,11.,ias);
        const double lift=aero::smooth(18.5+wet,23.7+wet,ias);
        double pull=(1.-lift)*(-.94*raise+.20*(1.-raise))+.20*lift;
        // Capture the obstacle-clearance climb after the mains unload, then
        // accelerate toward the normal climb speed. Wet wings need a margin.
        const double leaving=aero::smooth(10.,31.,agl);
        const double targetSpeed=grob::lerp(25.9+2.5*wet,30.55,leaving);
        const double attitude=grob::lerp(.225-.038*wet,.160,leaving);
        const double goal=std::clamp(attitude+.026*(ias-targetSpeed),.088,.260);
        const double errorPitch=goal-f.pitch;
        const double climb=std::max(aero::smooth(21.6+wet,24.4+wet,ias),aero::smooth(0.,.72,gear.mainAir));
        if(climb>.5)t.assistPull=std::clamp(t.assistPull+.20*dt*errorPitch,-.085,.085);
        pull=grob::lerp(pull,std::clamp(3.*errorPitch-.63*f.pitchRate+.14*(1.-leaving)+t.assistPull,-.40,.53),climb);
        t.rudderAssist=aero::relax(t.rudderAssist,k*pedal*(1.-airborne),19.,dt);
        t.stickAssist=aero::relax(t.stickAssist,k*roll,16.,dt);
        t.pullAssist=aero::relax(t.pullAssist,k*pull,16.,dt);
    }else{
        const double decay=pilotOverride?0.:std::exp(-10.*dt);
        t.rudderAssist*=decay;t.stickAssist*=decay;t.pullAssist*=decay;
    }
    double level=0.;
    if(!pilotOverride&&gear.departed&&!gear.ground&&c.piston.throttle>.45){
        // Blend in a small neutral-stick damping input through the handoff.
        const double nearlyLevel=1.-aero::smooth(.11,.29,std::abs(f.bank));
        const double handoff=t.launchHelp?aero::smooth(24.,48.,agl):1.;
        level=c.assist*neutral*nearlyLevel*handoff*std::clamp(-.43*f.bank-.22*rate,-.075,.075);
    }
    c.stick=std::clamp(c.stick+trim+t.stickAssist+level,-1.,1.);
    c.pull=std::clamp(c.pull+t.pullAssist,-1.,1.);
    c.rudder=std::clamp(c.rudder+t.rudderAssist,-1.,1.);
}
}
