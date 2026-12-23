#pragma once
#include "Scene.hpp"
#include "TowDynamics.hpp"
#include "AirModels.hpp"
#include "Marshalling.hpp"
#include "ClubDetail.hpp"
#include "WheelContact.hpp"
namespace launchview {
using namespace airside;
inline V sunlight(const Scene& s){return {s.cam.sun.x,s.cam.sun.y,s.cam.sun.z};}
#include "CrewRunner.hpp"
inline void handler(Scene& s,const Flight& f){
    auto& t=f.tow;if(t.destination==towing::None||f.time>t.runnerOff+45.)return;
    auto state=runPose(f,s.land);
    auto origin=state.frame.o;
    double distance=(origin-xyz(s.cam.eye)).length();
    if(distance>290.)return;
    double apparent=distance*std::clamp(double(s.cam.tanH)/.84,.24,1.07);
    auto first=s.moving.size();
    Shape a{s.moving,state.frame,sunlight(s)};a.enamel=true;
    auto kit=clubKit(0);
    Crew person{a,kit.style,apparent<43.};
    if(apparent>76.)distant(person,state.pose,kit);
    else if(s.portraitCrew&&apparent<26.&&s.clubs)
        s.clubs->people.portrait(person,state.pose,kit,t.side<0?1:0,state.contact);
    else uniform(person,state.pose,kit,false,t.side<0?1:0,state.contact);
    V c=xyz(s.shadow.centre);
    if((origin-c).length()<10.7)for(size_t k=first;k<s.moving.size();k++)
        s.shadow.shell.push_back(point(xyz(s.moving[k].p)-c));
}
inline void cable(Scene& s,const Flight& f){
    auto& t=f.tow;
    V rear=towing::aft(t),front=towing::hook(f);
    double load=t.tension;
    if(!t.engaged()){
        if(t.end==towing::Upset||t.end==towing::WaveOff)return;
        front=t.loose.p.back();
    }
    const double length=(rear-front).length();
    double sag=towing::droop(length,load);
    // Before all-out, the asphalt prevents vertical sag from consuming
    // the slack. Lay an asymmetric S on the strip and straighten it as
    // the tug moves forward. Use the actual separation of the two eyes,
    // so this survives a restart, a different wind or a replay seek.
    const bool takingUp=t.engaged()&&t.onWheel&&t.tugGround&&!t.rolling;
    const double slack=takingUp?std::clamp(towing::rope-length,0.,2.):0.;
    const double bow=std::sqrt(slack);
    V normal=towing::right(t.heading);
    double sideways=std::clamp((f.windEast*normal.x+f.windNorth*normal.y)*.071,-1.54,1.54);
    if(load>0.)sideways*=std::min(1.,69./load);
    if(t.engaged()&&t.onWheel&&t.tugGround){
        const double rolling=aero::smooth(.2,4.8,t.travel);
        sideways*=.24+.76*rolling;
        // The middle of the line rests on the ground. Limit the extra
        // length consumed by the two tails as it lifts under tension.
        sag=std::min(sag,.52+1.15*bow+4.*rolling);
    }
    Shape a{s.moving,Frame{front},sunlight(s)};
    bool ground=t.onWheel||t.tugGround||front.z-t.field<15.;
    V last{};
    for(int i=1;i<=40;i++){
        double u=i/40.,k=4.*u*(1.-u);
        double bend=sideways;
        if(bow>0.){
            // 40 segments. At the usual 50.7 m separation, allow for
            // the two rising tails between the dust and the fittings.
            double w=2.*M_PI*u;
            bend-=2.33*bow*(std::sin(w+.26)-.17*std::sin(2.*w));
        }
        V p=(rear-front)*u+normal*(k*bend)-V{0.,0.,k*sag};
        if(!t.engaged()){
            // An interpolating span through each simulated node retains
            // the exact tow eye and end fittings. Limit the two tangents
            // locally so an unloaded segment cannot fold back on itself.
            constexpr int end=towing::Loose::count;
            double phase=double(40-i)*end/40.;
            int j=std::clamp(int(phase),0,end-1);
            const auto& q=t.loose.p;
            double s=phase-j;
            V chord=q[j+1]-q[j];
            auto adjacent=[&](int k){
                if(k<0||k>=end)return chord;
                V side=q[k+1]-q[k];
                double a=chord.length(),b=side.length();
                if(chord.dot(side)<=0.||a+b<1.e-5)return V{};
                return (chord+side)*(std::min(a,b)/(a+b));
            };
            p=q[j]-front+chord*(s*s*(3.-2.*s))
              +(adjacent(j-1)*(1.-s)-adjacent(j+1)*s)*(s*(1.-s));
        }
        if(ground)p.z=std::max(p.z,s.land.contactHeight(front.x+p.x,front.y+p.y)+.017-front.z);
        double r=.009+.007*std::min(1.,(front+p-xyz(s.cam.eye)).length()/47.);
        Paint dye=(i==1||i==40)?steel:(i==2||i==39)?red:Paint{227,185,93};
        a.beam(last,p,r,r,dye,5);last=p;
    }
}
inline void draw(Scene& s,const Flight& f){
    s.printFirst=s.nearbyGlass.size();
    wheelcontact::draw(s,f);
    s.printEnd=s.nearbyGlass.size();
    auto& t=f.tow;if(!t.present(f.time))return;
    handler(s,f);
    auto d=(t.tug-xyz(s.cam.eye)).length();if(d>7800.)return;
    size_t first=s.moving.size();
    Shape a{s.moving,Frame{t.tug,t.heading,t.pitch,t.bank},sunlight(s)};
    a.enamel=s.parked;
    double apparent=d*std::clamp(double(s.cam.tanH)/.84,.24,1.05);
    int level=apparent<194.?2:apparent<700.?1:0;
    if(level==2){a.glazing=&s.nearbyGlass;a.viewer=xyz(s.cam.eye);}
    double rudder=t.warning>1.6&&t.engaged()?.38*std::sin(6.15*t.warning):-.07*t.bank;
    double flap=.30*(1.-aero::smooth(40.,115.,t.tug.z-t.field));
    if(t.home.r)flap=t.home.flap;
    robin(a,level,dr400::jaune,t.propeller,flap,.083-t.pitch,t.rpm>150.,rudder,true,t.rpm);
    if(level&&t.tug.z-s.land.height(t.tug.x,t.tug.y)<750.){
        auto& cast=s.shadow;cast.tugCentre=point(t.tug);
        cast.tugShell.reserve(s.moving.size()-first);
        for(size_t i=first;i<s.moving.size();i++)cast.tugShell.push_back(point(xyz(s.moving[i].p)-t.tug));
    }
    if(apparent<550.)cable(s,f);
}
}
