#pragma once
#include "GrobStart.hpp"

namespace grob {
// An aircraft choice survives weather and task changes. Only the selected
// starting load is stored here. Fuel, pitch stops and prop position in a
// running sortie always come from the aircraft (including replay).
struct Choice {
    bool selected=false;
    Start air=Start::Sail;
    Load payload{};
    bool onStrip(const Flight& f)const{
        return f.isGrob()&&(f.tourer.origin==Start::Runway||f.tourer.origin==Start::Parked);
    }
    void release(Flight& f,Controls& c,const Land* land,const Weather& w)const{
        if(onStrip(f)){
            Start mode=f.tourer.origin;
            if(land){f=runway(*land,w,c,mode,payload);return;}
            // Headless restart of a stored launch. Preserve its carefully
            // settled three-point pose when no terrain is attached.
            auto initial=f.tourer;
            const double assist=c.assist;
            c={};c.assist=assist;c.gear=1.;
            c.trim=trimAt(initial.load,110./3.6);
            engineInit(f.tourer,c.piston,mode);
            f.cgShift=initial.load.shift();f.ballast=0;
            return;
        }
        if(selected&&f.tow.destination==towing::None){
            const double phase=f.time;
            auto old=f;
            airborne(f,c,air,payload);
            // Preserve time-specific weather releases, not the glide
            // velocity, pilot trim or LAK structural/engine state.
            f.time=phase;
            f.tourer.primeAir=phase!=0.;
            f.vent=old.vent;
            f.pilot.window=float(old.vent);
            c.vent=f.vent>.5;
            if(old.surfaces.brake>.001){
                f.surfaces.brake=c.brake=old.surfaces.brake;
                f.pilot.brake=float(c.brake);
            }
        }
    }
};
enum class Command { Motor, Starter, Magneto, PitchToggle, Fine, Coarse, Feather,
                     Heat, Parking, Idle, Less, More, Full };
inline const char* action(Flight& f,Controls& c,Command command){
    if(!f.isGrob())return "";
    auto& d=c.piston;
    const auto& e=f.tourer.engine;
    auto start=[&]()->const char*{
        if(e.firing&&d.ignition)return "Engine already running";
        if(f.tourer.load.litres<=0.)return "No usable fuel";
        if(e.cranking||e.startTime>0.||d.crank!=e.cranked)return "Starter engaged";
        if(e.charge<=.075&&e.rpm<600.)return "Battery too low for starter";
        d.throttle=std::min(.095,std::max(.041,d.throttle));
        d.ignition=true;d.pitch=Pitch::Fine;++d.crank;
        return "Starting   ·   Fine pitch";
    };
    switch(command){
        case Command::Motor:
            if(!e.firing&&!e.cranking&&e.startTime<=0.&&d.crank==e.cranked)return start();
            // A second press can arrive before the next physics tick
            // (for example on pause). Cancel that starter pulse as well.
            d.crank=e.cranked;
            d.throttle=0.;d.ignition=false;d.pitch=Pitch::Feather;
            return "Ignition off   ·   Feathering";
        case Command::Starter:return start();
        case Command::Magneto:
            d.ignition=!d.ignition;
            if(!d.ignition)d.crank=e.cranked;
            return d.ignition?"Ignition on":"Ignition off";
        case Command::Heat:d.heat=!d.heat;return d.heat?"Carburettor heat on":"Carburettor heat off";
        case Command::Parking:
            if(!d.parking&&(!f.tourer.gear.ground||f.landing.speed>1.2))return "Stop before setting the parking brake";
            d.parking=!d.parking;return d.parking?"Parking brake set":"Parking brake released";
        case Command::PitchToggle:
            return action(f,c,e.selected==Pitch::Fine?Command::Coarse:Command::Fine);
        case Command::Feather:
            if(d.ignition||e.firing||e.startTime>0.)return "Switch off the ignition before feathering";
            d.pitch=Pitch::Feather;return "Feather selected";
        case Command::Fine:case Command::Coarse:{
            // Rejected selections are never queued for an unexpected
            // pitch change several minutes after the key press.
            auto desired=command==Command::Fine?Pitch::Fine:Pitch::Cruise;
            auto trial=e;
            engine_detail::selectPitch(trial,desired,f.ias);
            if(trial.selected!=desired){
                if(desired==Pitch::Fine)return "Fine   ·   Below 1,830 rpm and 67 kt";
                if(e.selected==Pitch::Feather||!e.firing)return "Start the engine in fine pitch first";
                if(f.ias<14.)return "Cruise   ·   Below 2,200 rpm on the ground";
                return "Cruise   ·   1,850–2,630 rpm below 77 kt";
            }
            d.pitch=desired;
            return desired==Pitch::Fine?"Fine pitch":"Cruise pitch";
        }
        case Command::Idle:d.throttle=0.;return "Throttle idle";
        case Command::Less:d.throttle=std::max(0.,d.throttle-.05);break;
        case Command::More:d.throttle=std::min(1.,d.throttle+.05);break;
        case Command::Full:d.throttle=1.;return d.parking?"Full throttle   ·   Parking brake set":"Full throttle";
    }
    return "";
}
template<class Keys> inline void read(Controls& c,const Keys& held,double dt){
    auto& d=c.piston;
    int direction=int(held[30]||held[0])-int(held[33]||held[6]);
    d.throttle=clamp01(d.throttle+direction*.55*dt);
    // The momentary brake shares the fixed-wheel G key. A small amount
    // of pedal differentiates the two foot brakes. Both are continuous.
    double bias=std::clamp(c.rudder,-1.,1.);
    double gain=-std::expm1(-dt*(held[5]?6.6:18.));
    d.portBrake+=((held[5]?.45-.30*bias:0.)-d.portBrake)*gain;
    d.starboardBrake+=((held[5]?.45+.30*bias:0.)-d.starboardBrake)*gain;
}
inline const char* pitchLabel(Pitch pitch){
    return pitch==Pitch::Fine?"Fine":pitch==Pitch::Cruise?"Cruise":"Feather";
}
}
