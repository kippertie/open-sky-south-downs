#pragma once
#include "ThermalTurn.hpp"
#include <cmath>

namespace flighttest {
enum Profile { Ridge, Still, Thermal, Replay, High, Regional, Endurance, Cameras };
struct Case {
    const char *name;
    Profile profile;
    int seconds;
};
constexpr int warmup=6;
constexpr Case cases[]={
    {"Ridge east",Ridge,42},
    {"Still air",Still,31},
    {"Thermal climb",Thermal,85},
    {"Thermal replay",Replay,30},
    {"High cloud turns",High,47},
    {"Ditchling",Regional,46},
    {"Extended circling",Endurance,150},
    {"View changes",Cameras,42},
    {"Ridge repeat",Ridge,42}
};
constexpr int count=sizeof(cases)/sizeof(*cases);
constexpr int totalSeconds(){int n=0;for(auto &c:cases)n+=c.seconds;return n;}

struct Plan {
    int index=-1;
    double startTime=0;
    const Case& test()const{return cases[index];}
    double elapsed(const Session& s)const{return s.f.time-startTime;}
    bool finished(const Session& s)const{return elapsed(s)>=test().seconds-1.e-6;}
    bool begin(Session& s,int number){
        index=number;
        Profile p=test().profile;
        if(p==Replay){
            // Replay the last full turn of the preceding climb at normal speed.
            if(!s.beginReplay(34.))return false;
            s.replaySpeed=1;
        }else{
            s=Session{};
            if(p==Thermal)thermalturn::start(s);
            else{
                s.route=p==Regional?surveyFirst+4:p==Still?4:0;
                s.wind=p==Cameras?0:p==Still?3:Session::dayWind(p==High?soaring::Shear:soaring::Fair);
                s.reset();
                if(p!=Still){
                    Flight &f=s.f;
                    if(p==Ridge){f.z=350;s.air.from=0;s.air.speed=7.72;s.air.turbulence=.55;}
                    if(p==Regional){s.air.turbulence=.85;}
                    if(p==High){f.z=3200;s.air.turbulence=.7;}
                    if(p==Endurance)f.z=1500;
                    f.tas=f.ias/std::sqrt(ship::sigma(f.z));
                    f.setAxes();
                }
            }
        }
        s.stats=false;s.muted=true;s.fps=s.seconds=s.frames=0;s.setPaused(false);
        startTime=s.f.time;
        return true;
    }
    void steer(Session& s)const{
        const auto p=test().profile;
        if(p==Thermal){thermalturn::steer(s);return;}
        const auto &f=s.f;
        double bank=0;
        if(p==High||p==Endurance)
            bank=(p==High?33.:-35.)*ship::rad*thermalturn::ramp(f.time,3.,4.);
        const double targetSpeed=p==Regional?32.:28.;
        double a=.70991*(28*28/(targetSpeed*targetSpeed*std::max(.5,std::cos(f.bank)))-1);
        double pitch=(15.85*a+3.35*a*a)/17.5+.048*(f.ias-targetSpeed)-.075*(f.climb-f.airLift+.73);
        double roll=1.35*(bank-f.bank)-.45*f.rollRate;
        if(p==Ridge||p==Regional||p==Still||p==Cameras){
            double course=(p==Ridge||p==Cameras)?1.275:p==Still?1.57:surveys[4].heading*ship::rad;
            roll+=.55*std::remainder(course-f.hdg,2*M_PI);
        }
        auto move=[](double& hand,double target){
            double to=thermalturn::pointer(std::clamp(target,-.72,.72));
            hand+=std::clamp(to-hand,-.011,.011);
        };
        move(s.x,roll);move(s.y,pitch);
    }
    void step(Session& s,const Land& land,ViewRig& rig,double dt){
        // End each leg on exactly the same simulation tick at every refresh rate.
        const double remaining=std::max(0.,test().seconds-elapsed(s));
        s.advanceWith(std::min(dt,remaining),land,[this](Session& flight){steer(flight);});
        double t=elapsed(s);
        s.keys[44]=test().profile==High&&t>=16&&t<28;
        rig.navFocus=test().profile==Endurance&&t>=109&&t<130;
        // Default moving sky. The last series reproduces rapid Tab
        // changes near a tile boundary after a spell in the cockpit.
        if(test().profile==Cameras){
            constexpr ViewMode modes[]={ViewMode::Pilot,ViewMode::Chase,ViewMode::Rigid,
                ViewMode::Orbit,ViewMode::Ground,ViewMode::Wingtip};
            int index=t<9?0:t<29?1+int((t-9)/4.):t<34?0:t<38?1+int((t-34)/.8):0;
            auto target=modes[std::min(5,index)];
            if(rig.mode!=target){
                rig.mode=target;rig.navMix=0;rig.instruments=false;rig.glance=0;rig.reset();
            }
        }
        if(test().profile==Regional){
            s.look=1.3*std::sin(.24*t)*thermalturn::ramp(t,5.,3.);
            s.elevation=-.28*thermalturn::ramp(t,5.,3.);
        }
    }
};
}
