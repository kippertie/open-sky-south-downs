#pragma once
#include "Aero.hpp"
#include "JMMould.hpp"

// This is a simulation of the LAK-17B's sustainer, not an electrical design
// or flight procedure. The numerical pack, thermal masses, transient and
// propeller maps below are estimates. See FlightEvidence.md for test points.
namespace fes {
inline void advance(Flight& f,const ::Controls& input,const Land& land,const Weather& weather,double rho,double dt){
    State& s=f.motor;
    const auto& e=f.pilot.active?f.pilot.panel:input.electrical;
    const double air=weather.airTemperature(f.z,f.time);
    double vent=f.pilot.active?f.pilot.nozzle:double(input.nozzle);
    double v=std::clamp(f.tas*std::cos(f.alpha),.01,110.);
    bool inhibited=f.tow.engaged()||f.landing.rolling||f.crashed;
    bool pressed=e.press!=s.ack;
    int change=e.clicks-s.dial;
    if(f.pilot.active&&(!f.pilot.detent||!input.electrical.power||!input.electrical.guard||!input.electrical.display))
        change=0;
    s.ack=e.press;s.dial=e.clicks;
    s.shaftClicks+=change;
    s.knob+=std::clamp(.026*s.shaftClicks-s.knob,-dt*15.,dt*15.);
    s.guard=e.guard;
    s.cover=std::clamp(s.cover+(s.guard?1.:-1.)*dt*5.,0.,1.);
    if(f.pilot.active&&f.pilot.task==PilotMotion::Guard)s.cover=f.pilot.flick;
    s.display=e.display;
    s.power=e.power&&e.guard;
    s.boot=s.display?std::min(2.,s.boot+dt):0.;
    if(!s.power){s.relay=0.;if(s.message==Advice::Live)s.alert=0.;}
    else if(!s.lit()){
        s.relay=-1.;
        s.tell(Advice::Live);
    }else if(s.relay>=0.)s.relay=std::min(3.,s.relay+dt);
    s.ready=s.lit()&&s.relay>=2.1;
    s.alert=std::max(0.,s.alert-dt);
    s.timer+=dt;
    if(pressed){
        s.alert=0.;
        if(s.mode==Rotor::Align)s.set(Rotor::Stopped);
    }
    if(!s.ready||inhibited){
        if(s.rotating()){
            if(s.rpm<35.)s.set(Rotor::Stopped);
            else if(s.mode!=Rotor::Coast)s.set(Rotor::Coast);
        }
        s.command=0;
    }
    bool airspeed=f.ias*3.6>=80.&&f.ias*3.6<=160.;
    if(change&&s.lit()){
        s.alert=0.;
        if(inhibited)s.tell(Advice::Airborne);
        else if(!s.power)s.tell(Advice::Supply);
        else if(s.relay<0.)s.tell(Advice::Live);
        else if(!s.ready)s.tell(Advice::Starting);
        else if(change<0){
            int next=s.command+change;
            s.command=std::max(0,next);
            // One more detent below minimum. Coasting in the slipstream
            // is recoverable by re-arming and selecting the brake.
            if(next<0&&s.mode!=Rotor::Park&&!s.braking()){
                if(s.rpm<35.)s.set(Rotor::Align);
                else s.set(Rotor::Brake);
            }else if(s.command==0&&s.mode==Rotor::Powered)s.set(Rotor::Idle);
        }else if(s.trip()||s.remaining<=0.)s.tell(s.trip()?Advice::Critical:Advice::Empty);
        else if(!s.active()&&!airspeed)s.tell(Advice::Speed);
        else if(!s.active()&&f.z-land.height(f.x,f.y)<150.)s.tell(Advice::Height);
        else{
            s.command=std::min(220,s.command+change);
            if(!s.active()||s.mode==Rotor::Idle)s.set(Rotor::Powered);
        }
    }
    if(s.active()){
        if(!airspeed)s.tell(Advice::Speed,.35);
        else if(f.z-land.height(f.x,f.y)<150.)s.tell(Advice::Height,.35);
        else if(s.hot()||s.volts<95.)s.alert=0.;
        else if(f.rain>.04&&s.command>50)s.tell(Advice::Rain,.35);
        else if(vent<.86)s.tell(Advice::Vent,.35);
        if(s.trip()||s.remaining<=0.||s.low>=30.){
            s.command=0;s.set(Rotor::Brake);
        }
    }
    // Approximate open-circuit curve and series loss. Solve P=(E-RI)I
    // for the smaller current. The commanded kW is electrical power.
    double q=s.fraction();
    double ocv=98.+10.4*q+9.2*std::pow(q,6.)-11.5*std::exp(-q*20.);
    double resistance=.024+.016*(1.-q)+.0011*std::max(0.,15.-s.battery);
    double maxI=190.,maxW=maxI*(ocv-resistance*maxI);
    double target=s.active()?std::min(maxW,std::max(170.,s.command*100.)):0.;
    s.watts=std::clamp(target,s.watts-38000.*dt,s.watts+14100.*dt);
    if(!s.active()||s.remaining<=0.)s.watts=0.;
    s.amps=(2.*s.watts)/(ocv+std::sqrt(std::max(1.,ocv*ocv-4.*s.watts*resistance)));
    s.volts=ocv-s.amps*resistance;
    s.low=(s.volts<90.&&s.watts>0.)?s.low+dt:0.;
    s.remaining=std::max(0.,s.remaining-ocv*s.amps*dt/3600.);
    double flow=std::clamp(v/25.,.05,2.);
    s.motor+=dt*(s.watts*.091-(3.+flow*(5.+23.*vent))*(s.motor-air))/7400.;
    s.controller+=dt*(s.watts*.036-(3.+flow*(4.5+5.1*vent))*(s.controller-air))/4750.;
    s.battery+=dt*(resistance*s.amps*s.amps-6.5*(s.battery-(15.+.24*(air-15.))))/30800.;
    if(s.watts>0.)s.seconds+=dt;
    // Fixed pitch, 1 m diameter. With current removed the blades are
    // driven by airflow. Regeneration brakes them before the short park cycle.
    double inflow=std::min(3840.,v*72.);
    double targetRpm=0.;
    if(s.active()){
        double rpmLoad=std::pow(s.watts/4000.,.50);
        targetRpm=std::min(4500.,inflow+1330.*rpmLoad/(.78+.22*rpmLoad));
    }else if(s.mode==Rotor::Coast)targetRpm=inflow;
    if(s.mode==Rotor::Brake){
        s.rpm=std::max(0.,s.rpm-dt*(470.+.88*s.rpm));
        if(s.timer>=2.32&&s.rpm==0.)s.set(Rotor::Align);
    }else if(s.mode==Rotor::Align){
        s.rpm=0.;
        double delta=std::remainder(s.angle,M_PI);
        s.angle-=std::clamp(delta,-dt*1.20,dt*1.20);
        if(std::abs(delta)<.005&&s.timer>.69){
            s.angle=0.;s.set(Rotor::Park);s.tell(Advice::Parked,2.8);
        }
    }else if(s.rotating())s.rpm=aero::relax(s.rpm,targetRpm,s.rpm<targetRpm?3.1:2.15,dt);
    else s.rpm=0.;
    s.angle=std::fmod(s.angle+s.rpm*(M_PI/30.)*dt,2.*M_PI);
    double open=aero::smooth(90.,760.,s.rpm);
    s.opening=std::clamp(open,s.opening-2.7*dt,s.opening+4.8*dt);
    // Account for disk induced loss at increasing thrust. Thrust, torque
    // and windmill drag enter the 6-DOF integration, never the vario.
    double k=s.watts*.001;
    double idle=aero::smooth(.15,1.45,k);
    double slip=aero::smooth(0.,1.,s.rpm/std::max(100.,targetRpm));
    double efficiency=(.595+.11*aero::smooth(3.,14.,k))*(1.-.36*aero::smooth(27.,47.,v));
    s.shaft=s.watts*.89;
    double disk=s.watts*efficiency*slip*s.opening;
    double induced=0.;
    for(int i=0;i<4&&disk>0.;i++){
        double speed=v+induced;
        induced=(2.*induced+disk/(2.*rho*(M_PI*.25)*speed*speed))/3.;
    }
    double drag=(.108-.091*idle)*s.opening;
    if(s.mode==Rotor::Brake)drag+=.051*s.opening;
    if(s.mode==Rotor::Stopped)drag+=.0028*std::abs(std::sin(s.angle));
    s.force=disk/(v+induced)-.5*rho*v*v*drag;
    s.torque=s.shaft*slip/std::max(100.,s.rpm*M_PI/30.);
}
inline void load(const State& s,aero::Loads& loads){
    if(s.force==0.&&s.torque==0.)return;
    // Nose below CG, slight downthrust. Positive rotation as seen by pilot.
    loads.apply({2.19+lak17::dx,0.,-(lak17::inlet+lak17::dz)},{s.force,0.,s.force*.041});
    loads.moment.x-=s.torque;
}
}
