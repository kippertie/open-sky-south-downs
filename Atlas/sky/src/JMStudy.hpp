#pragma once
#include "Trials.hpp"
// Inspect the actual recorded pilot session. A fresh seek for each frame
// keeps the close-up in step on pauses, slow motion and backwards cuts.
namespace jmstudy {
struct Shot { const char* name; double from,to,length; };
constexpr Shot angles[]={
    {"JM   /   Tow release   ·   Port console",19.08,21.42,5.6},
    {"JM   /   Forward coupling   ·   Below the panel",19.08,21.42,5.6},
    {"JM   /   Total energy probe   ·   Upper fuselage",8.,12.,4.8},
    {"JM   /   Selector gate   ·   Two detents",6.94,10.28,5.2},
    {"JM   /   Airbrake   ·   Continuous travel",10.56,13.86,5.2},
    {"JM   /   Handing over the stick",4.15,6.98,5.2},
    {"JM   /   Control column",.15,3.84,4.5}
};
constexpr int count=sizeof(angles)/sizeof(*angles);
inline void watch(Scene& s,int k,double sec,double aspect,double dt){
    static thread_local Session review;
    if(!review.review&&!trials::generate(review,s.land,8))return;
    const auto& a=angles[k];
    double t=std::clamp(sec/a.length,0.,1.);
    review.seekReplay(a.from+(a.to-a.from)*t);
    auto &rig=s.rig;
    rig=ViewRig{};rig.aspect=aspect;
    rig.headScale=0;
    s.history=nullptr;s.cockpit=true;s.diagnostics=0;
    auto mount=[&](Axis pos,Axis aim,double fov){
        rig.mode=ViewMode::Rigid;rig.mounted=true;
        rig.cameraPoint=pos;rig.cameraAim=aim;rig.fov=fov;
    };
    double az=0,el=0;
    switch(k){
        case 0:rig.inspectionOffset={.155,.314,-.057};az=-.863;el=-.335;rig.fov=36;break;
        case 1:{
            double u=std::clamp(t/.37,0.,1.);u=u*u*(3-2*u);
            mount({1.68-.329*u,-.61+.455*u,-.835+.438*u},{lak17::hookX,0,-.278},44-11*u);
            break;
        }
        case 2:mount({-2.13+.83*t,-1.53+.72*t,.56+.205*t},{lak17::teX+.045,0,.528},51.-13*t);break;
        case 3:rig.fore=.044;az=-.456;el=-.51;rig.fov=39;break;
        case 4:rig.fore=.032;az=-.444;el=-.646;rig.fov=49;break;
        case 5:az=.126;el=-.633;rig.fov=70;break;
        case 6:az=.015;el=-.46;rig.fov=38;break;
    }
    updateDials(s.dials,review.f,&s.land);
    s.prepare(review.f,review.air,az,dt,el,review.ctrl);
}
}
