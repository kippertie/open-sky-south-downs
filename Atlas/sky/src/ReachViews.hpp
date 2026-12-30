#pragma once
#include "Scene.hpp"
namespace estuary {
struct Shot{
    const char *label,*id;
    float x,y,level,distance,travel,yaw,swing,pitch,fov;
};
constexpr Shot views[]={
    {"Arun   /   Houghton Bridge","houghton",486,3820,3,193,46,317,29,-25,62},
    {"Adur   /   Steyning bypass","bypass",17395,2029,6,248,88,16,-22,-25,65},
    {"Adur   /   Old Shoreham Tollbridge","toll",18596,-2035,3,196,65,143,27,-19,66},
    {"Ouse   /   Cliffe Bridge, Lewes","lewes",39948,2259,5,206,45,145,18,-27,62},
    {"Cuckmere   /   Exceat Bridge","exceat",49420,-8678,3,124,47,336,18,-18,59},
    {"Cuckmere   /   The old meanders","haven",49506,-9475,1,1110,253,162,14,-23,69},
    {"Butser Hill   /   Western scarp","butser",-30580,12330,252,1109,295,156,20,-16,67},
    {"Ditchling   /   Village and ridge","ditchling",30500,7250,74,892,226,147,20,-23,64},
    {"Firle   /   The eastern leg","firle",46165,-1715,206,1035,260,104,-10,-16,71},
    {"Arun   /   Rail over the water","rail",320,5785,4,302,80,105,-27,-27,63},
    {"Adur   /   Bramber to Upper Beeding","bramber",17217,2608,5,194,60,182,26,-30,60},
    {"Ouse   /   Southease","southease",40789,-2656,3,223,77,15,-20,-22,64}
};
constexpr int count=sizeof(views)/sizeof(*views);
inline void observe(Scene& s,const Shot& a,float u,double aspect,int day=0,double hour=12){
    float theta=(a.yaw+a.swing*u)*.01745329252f,tilt=a.pitch*.01745329252f;
    float r=a.distance-u*a.travel;
    ViewCam v{};
    v.front={sinf(theta)*cosf(tilt),cosf(theta)*cosf(tilt),sinf(tilt)};
    v.right={cosf(theta),-sinf(theta),0};
    v.up={-sinf(theta)*sinf(tilt),-cosf(theta)*sinf(tilt),cosf(tilt)};
    v.eye={a.x-v.front.x*r,a.y-v.front.y*r,a.level-v.front.z*r};
    v.tanH=tanf(a.fov*.00872664626f);
    Weather w;w.speed=6.7;w.from=.57;w.ordinal=day;
    if(day){w.epoch=(hour-12)*3600.;w.from=250.*ship::rad;w.moisture=-.00042;}
    s.rig=ViewRig{};s.rig.aspect=aspect;
    s.cockpit=false;s.diagnostics=0;s.history=nullptr;
    s.observe(v,aspect,w,32.+u*5.);
}
}
