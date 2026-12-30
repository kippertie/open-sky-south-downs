#pragma once
#include "Scene.hpp"
#include "Airframe.hpp"
#include "Soaring.hpp"
// Survey releases are simulated starting poses, not published flying routes.
struct RidgeRelease{ const char* name; double x,y,z,heading; int target; };
constexpr RidgeRelease surveys[]={
    {"Butser Hill", -30500,12700,495,109,2},
    {"Harting", -23850,10140,436,102,3},
    {"Duncton", -7910,7620,457,104,5},
    {"Devil's Dyke", 23910,3610,406,79,9},
    {"Ditchling", 30740,5390,423,99,9},
    {"Firle Beacon", 46100,-1820,441,111,11},
    {"Eastbourne", 55970,-6010,525,294,10}
};
constexpr int surveyFirst=7, surveyCount=sizeof(surveys)/sizeof(*surveys);
inline bool isSurvey(int i){return i>=surveyFirst&&i<surveyFirst+surveyCount;}
inline Flight startFlight(int route, const Weather& w) {
    Flight f; f.x=10450; f.y=4330; f.z=285; f.hdg=1.275;
    if(isSurvey(route)){
        const auto& a=surveys[route-surveyFirst];
        f.x=a.x;f.y=a.y;f.z=a.z;f.hdg=a.heading*ship::rad;
    }
    if(route==0){
        if(w.day==soaring::Fair||w.day==soaring::Blue)f.z=600;
        if(w.day==soaring::Single)f.z=650;
    }
    if(route==1){ f.x=11968; f.y=4220; f.z=325; f.hdg=-1.28; }
    if(route==2){ f.x=12150; f.y=4250; f.z=340; f.hdg=1.75; }
    if(route==3){ f.x=11770; f.y=4650; f.z=520; f.hdg=1.7; }
    if(route==6){ f.x=11812; f.y=4053; f.z=260; f.hdg=-1.306; }
    if(route==4||route==5){ f.x=7700; f.y=4700; f.z=1524; f.hdg=1.57; }
    else if(w.speed<1.) f.hdg+=(route==1||route==6)?-.28:.28;
    f.ias=route==5?100.*1852./3600.:(route==6?30.:28.);
    f.tas=f.ias/std::sqrt(ship::sigma(f.z));
    f.setAxes();
    return f;
}
