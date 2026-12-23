#pragma once
#include "NeighbourFlights.hpp"
#include "LaunchView.hpp"
#include "Conspicuity.hpp"

namespace neighbours {
namespace drawings {
using namespace airside;
// A foam and carbon slope model has wider chords, a rudder behind the
// horizontal tail, bright underside panels and no cockpit or landing gear.
inline void model(Shape a,Paint colour){
    a.beam({0,-4.29,0},{0,.41,0},.098,.375,ink,8,true);
    a.beam({0,.41,0},{0,2.15,-.09},.375,.05,colour,8,true);
    for(double k:{1.,-1.}){
        double ribs[]={0.,2.14,5.56,7.541,8.98};
        auto p=[&](double x,double f){
            double t=x/9.;
            return V{x*k,.783-.38*t*t-(1.757-t*t)*f,.142+std::max(0.,x-4.)*.077};
        };
        for(int j=0;j<4;j++){
            double x=ribs[j],y=ribs[j+1];
            auto c=j==3||j==1?colour:snow;
            a.face(p(x,0.),p(x,.34)+V{0,0,.15},p(y,.34)+V{0,0,.14},p(y,0.),c,{0,0,1});
            a.face(p(x,.34)+V{0,0,.15},p(x,1.),p(y,1.),p(y,.34)+V{0,0,.14},c,{0,0,1});
            a.face(p(x,0.),p(x,1.),p(y,1.),p(y,0.),j%2?ink:colour,{0,0,-1});
        }
        a.face({0,-3.58,.136},{2.*k,-4.09,.131},{2.*k,-4.62,.139},{0,-4.72,.14},colour,{0,0,1});
    }
    a.face({0,-3.02,0},{0,-3.96,1.54},{0,-4.666,1.42},{0,-4.684,0},colour,{1,0,0});
}
inline void operatorAt(Scene& s,const ModelSite& site,double time){
    V station=site.pilot;
    double distance=(station-xyz(s.cam.eye)).length();
    if(distance>710.)return;
    V delta=site.track(time)-station;
    double yaw=neighbours::angle(bearing(delta)-site.heading);
    Frame b{station,site.heading+.33*yaw};
    Shape a{s.moving,b,launchview::sunlight(s)};
    constexpr int styles[]={9,2,5,4,13,16};
    const auto kit=launchview::clubKit(styles[site.id%6]);
    using Crew=launchview::Crew;
    V hip{0,0,.905},chest{.008,.034,1.417};
    if(distance<155.){
        double apparent=distance*std::clamp(double(s.cam.tanH)/.84,.24,1.07);
        Crew body{a,kit.style,apparent<42.};
        auto pose=launchview::waiting(kit.style);
        pose.hip=hip;pose.chest=chest;
        pose.neck=chest+V{0.,.02,.085};pose.head=chest+V{0.,.057,.18};
        pose.turn=.67*yaw;pose.tilt=atan2(delta.z,flat(delta))*.72;
        for(int j=0;j<2;j++){
            double k=j?1.:-1.;
            auto& leg=pose.leg[j];
            leg.root=hip+V{.084*k,0,0};
            leg.end={.159*k,.109*k,.092};
            auto world=b.at(leg.end);
            leg.end.z+=s.land.contactHeight(world.x,world.y)-station.z;
            leg.joint=launchview::joint(leg.root,leg.end,.423,.412,{.17*k,1.,0.});
            auto& arm=pose.arm[j];
            arm.root=chest+V{k*.173,0,-.042};
            arm.end={.115*k,.239,1.052};
            arm.joint=launchview::joint(arm.root,arm.end,.31,.262,{k*.48,-.38,-1.});
            arm.along={-.14*k,.97,.056};arm.palm={-.96*k,0.,-.24};
        }
        if(s.portraitCrew&&apparent<22.&&s.clubs)
            s.clubs->people.portrait(body,pose,kit);
        else if(apparent<52.)launchview::uniform(body,pose,kit,false);
        else launchview::distant(body,pose,kit);
        for(double k:{-1.,1.}){
            a.beam({.07*k,.02,1.46},{.017*k,.249,.998},.009,.009,ink,4);
            a.beam({.062*k,.345,1.066},{.064*k,.342,1.097},.006,.004,steel,5);
        }
        a.box({-.108,.242,.989},{.108,.403,1.073},ink);
        a.box({-.052,.279,1.075},{.052,.309,1.083},glass);
        a.beam({0,.382,1.045},{0,.411,1.192},.008,.004,ink);
    }else{
        a.beam(hip,chest,.175,.187,kit.fleece,7,true);
        a.beam(chest,chest+V{.021,.04,.304},.104,.114,Crew::skin,6,true);
        for(double k:{1.,-1.})a.beam(hip+V{k*.092,0,0},{.154*k,.145*k,0},.106,.074,Crew::denim,5);
    }
    double sx=std::max(.13f,s.cam.sun.z);
    V shadow{-s.cam.sun.x/sx,-s.cam.sun.y/sx,0.};
    auto foot=[&](double k,double x){
        V p=station+shadow*k+b.r*x;
        p.z=s.land.contactHeight(p.x,p.y)+.028;V q=p-station;
        return V{b.r.dot(q),b.f.dot(q),q.z};
    };
    for(int j=0;j<6;j++)a.face(foot(.25*j,-.15),foot(.25*j,.15),foot(.25*j+.25,.14),foot(.25*j+.25,-.14),
            {60,65,41},{0,0,1});
}
inline void draw(Scene& s,const Flight& f){
    s.contacts.count=0;
    auto& tow=f.tow;
    if(tow.present(f.time)&&!tow.engaged()&&!tow.tugGround&&f.time-tow.detached>3.)
        s.contacts.report(s.land,f,tow.tug,bearing(tow.velocity),true,flat(tow.velocity),tow.power,true);
    if(!s.localAir)return;
    auto& traffic=*s.localAir;
    auto& view=traffic.update(s.land,s.atmosphere,f.time,s.trafficLevel,&f);
    V origin=xyz(s.cam.eye),front=xyz(s.cam.front);
    s.skyBegin=s.moving.size();
    for(auto& a:view){
        if(a.role!=Model)s.contacts.report(s.land,f,a.pose.p,a.track,a.role==LowWing||a.role==HighWing,a.groundspeed,a.power);
        V towards=a.pose.p-origin;
        double metres=towards.length();
        if((towards.dot(front)<-12.&&metres>1100.)||metres>(a.role==Model?1800.:7000.))continue;
        double detailDistance=metres*std::clamp(double(s.cam.tanH)/.84,.24,1.05)/a.size;
        int detail=detailDistance<302.?2:detailDistance<812.?1:0;
        Frame frame{a.pose.p,a.pose.h,a.pose.pitch,a.pose.bank,a.size};
        Shape shape{s.moving,frame,launchview::sunlight(s)};
        shape.enamel=s.parked&&a.role!=Model;
        if(detail==2&&a.role!=Model){
            shape.glazing=&s.nearbyGlass;shape.viewer=origin;
        }
        Paint accent=fleet[(a.id>>8)%6];
        double angle=a.training?a.prop:f.time*(a.role==LowWing?231.:251.);
        switch(a.role){
            case Model:model(shape,accent);break;
            case LowWing:robin(shape,detail,accent,angle,0.,0.,true);break;
            case HighWing:tourer(shape,detail,accent,angle);break;
            default:{
                bool tandem=(a.id%8)==2;
                sailplane(shape,detail,accent,false,tandem);
                if(!a.training&&metres<2960.){
                    V approach=f.forward*f.tas+V{f.windEast,f.windNorth,0}-heading(a.track)*a.groundspeed;
                    double closure=approach.dot(towards)/std::max(1.,metres);
                    lights::draw(s.moving,frame,origin,f.time,a.id,tandem,closure,s.cam.tanH);
                }
                break;
            }
        }
    }
    s.skyEnd=s.moving.size();
    for(auto& q:traffic.models)operatorAt(s,q,f.time);
}
}
}
