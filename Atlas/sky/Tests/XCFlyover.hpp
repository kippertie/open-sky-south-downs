#pragma once
#include "Session.hpp"
#include "XCVisits.hpp"
#include "ReachViews.hpp"

// The first eight fields are the normal views manifest. An optional date
// uses the live sun and seasonal state. P places an aircraft in the scene,
// steps the actual Session and renders the view from the pilot's seat.
struct XCProbe {
    std::string name;
    int width=0,day=0;
    double hour=12;
    float e=0,n=0,alt=0,yaw=0,tilt=0,fov=0;
    char mode='V';
    std::unique_ptr<Session> session;
    Weather w;
    bool read(const std::string& row){
        std::istringstream in(row);
        if(!(in>>name>>e>>n>>alt>>yaw>>tilt>>fov>>width))return false;
        if(in>>day>>hour)in>>mode;
        return width>=360&&width<=4096&&day>=0&&day<=365&&hour>=0&&hour<24;
    }
    void start(Scene& s,double z){
        w.speed=6.7;w.from=.57;
        if(day){
            w.day=soaring::Fair;w.ordinal=day;w.epoch=(hour-12.)*3600.;
            w.from=250.*ship::rad;w.moisture=-.00042;
        }
        s.rig=ViewRig{};s.rig.aspect=double(width)/(width*9/16);
        s.history=nullptr;s.diagnostics=0;s.cockpit=mode=='P';
        if(mode=='P'){
            session=std::make_unique<Session>();
            auto pose=startFlight(0,w);pose.x=e-502000.;pose.y=n-108000.;pose.z=z+alt;
            pose.hdg=std::atan2(sin(yaw*ship::rad),cos(yaw*ship::rad));
            pose.tas=pose.ias/std::sqrt(ship::sigma(pose.z));pose.setAxes();
            session->setup={true,w,pose,name,0};session->route=0;session->reset();
            session->setPaused(false);s.rig.mode=ViewMode::Pilot;
        }
    }
    void step(Scene& s,const estuary::Shot& a){
        if(session){
            session->advance(1./30.,s.land);
            s.prepare(session->f,session->air,0.,1./30.,tilt*ship::rad,session->ctrl);
            if(session->outside||session->ended||!std::isfinite(session->f.z))std::exit(11);
        }else if(!day)estuary::observe(s,a,0.,s.rig.aspect);
        else{
            float theta=yaw*ship::rad,pitch=tilt*ship::rad;
            ViewCam v{};v.front={sinf(theta)*cosf(pitch),cosf(theta)*cosf(pitch),sinf(pitch)};
            v.right={cosf(theta),-sinf(theta),0};v.up={-sinf(theta)*sinf(pitch),-cosf(theta)*sinf(pitch),cosf(pitch)};
            v.eye={a.x,a.y,a.level};v.tanH=tanf(fov*.00872664626f);
            s.observe(v,s.rig.aspect,w,32.,false,mode=='C');
        }
    }
};
