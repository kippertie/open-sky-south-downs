#pragma once
#import "Panel.h"
#include "ReachViews.hpp"
#include "JMStudy.hpp"

// Both the Mac inspection and offline film use the normal renderers.
// The first view is a reconstruction from the displayed MSL, AGL and
// headings in the pilot's clip. It does not recreate the control history.
namespace views {
struct Shot {
    const char* label;
    double x,y,height,range,advance,yaw,arc,tilt,fov;
};
constexpr Shot shots[]={
    {"Ring pass at half speed",0,0,0,0,0,0,0,0,0},
    {"Washington bypass",9841,5103,0,142,64,12,12,-15,53},
    {"Hormare Crescent",6265,6790,3,127,37,304,18,-35,56},
    {"Storrington rooflines",6254,6784,4,58,18,117,29,-20,52},
    {"The Pike",10813,5144,2,168,69,114,12,-19,56},
    {"Steyning bypass",15366,4347,1,160,65,125,13,-19,55},
    {"Scarp woodland",11314,4460,10,211,63,226,22,-9,60},
    {"Steyning High Street",15609,3211,2,132,48,146,21,-28,58},
    {"Chanctonbury Ring Road",12591,4922,1,189,71,135,14,-15,53},
    {"JM panel",0,0,0,0,0,0,0,0,0},
    {"Rough scarp and fence",11772,3948,.35,28,10,114,13,-18,62},
    {"Chalk grassland",11961,4157,.35,70,25,180,18,-15,62},
    {"Fieldwork",13108,4100,1.25,88,30,283,25,-19,56},
    {"Standing crop",8320,4694,.55,19,8,28,15,-16,62},
    {"Mecaplex slider",0,0,0,0,0,0,0,0,0},
    {"Starboard canopy latch",0,0,0,0,0,0,0,0,0},
    {"Arrival at 12:00:30 UTC   ·   telephoto",0,0,0,0,0,0,0,0,0},
    {"Upper crossing at noon   ·   telephoto",0,0,0,0,0,0,0,0,0},
};
constexpr int legacy=int(sizeof(shots)/sizeof(*shots));
constexpr int settlements=legacy+estuary::count;
constexpr estuary::Shot details[]={
    {"Ditchling   /   Gardens by the pond","pond",30404,7401,69.8f,137,55,178,23,-20,56},
    {"Steyning   /   Terraces","terraces",15666,3212,25.7f,132,61,309,23,-21,58},
    {"Lewes   /   Back gardens and roof windows","lewroof",39551,2366,22.1f,99,43,295,21,-28,60},
    {"Lewes   /   Yards and chimneys","yards",39608,2352,19.1f,91,32,208,22,-21,56},
    {"Chanctonbury   /   Woodland edge","grove",11314,4460,102.5f,163,61,213,21,-9,59},
    {"Ditchling   /   Village from the north","church",30500,7250,71.05f,210,50,135,26,-26,59}
};
constexpr int study=settlements+int(sizeof(details)/sizeof(*details));
constexpr int fields=study+jmstudy::count;
constexpr estuary::Shot harvest[]={
    {"Outer meadows   /   Wind across the grass","meadow",44470,2000,2.96f,20,7,30.62f,6,-6,61},
    {"Western fields   /   A low pass over the ears","wheat",-23592,-4252,4.5f,22,12,13.75f,9,-6,57},
    {"The chalk slopes   /   Mown hay","hay",30992,2145,146.55f,54,29,-53.75f,16,-11,58},
    {"Hampshire   /   Across the vine rows","vines",-33470,7265,139,170,73,48,14,-19,55},
    {"East Sussex   /   The orchard","fruit",42057,13722,30.45f,143,69,58.75f,17,-20,59},
    {"Standing and cut fields   /   The northern limit","arable",4388,20994,21.1f,660,208,33,19,-17,63}
};
constexpr int count=fields+int(sizeof(harvest)/sizeof(*harvest));
inline const char *label(int i){return i>=fields?harvest[i-fields].label:i>=study?jmstudy::angles[i-study].name:i<legacy?shots[i].label:i<settlements?estuary::views[i-legacy].label:details[i-settlements].label;}
inline double duration(int i){return i>=fields?5.:i>=study?jmstudy::angles[i-study].length:i>=legacy?5.:i==0?134./30.:i>=16?7.:4.;}
inline void prepare(Scene& s,int shot,double seconds,double aspect,double dt){
    if(shot>=fields){estuary::observe(s,harvest[shot-fields],float(seconds*.2),aspect);return;}
    if(shot>=study){jmstudy::watch(s,shot-study,seconds,aspect,dt);return;}
    if(shot>=legacy){
        estuary::observe(s,shot>=settlements?details[shot-settlements]:estuary::views[shot-legacy],float(seconds/duration(shot)),aspect);
        return;
    }
    const auto& a=shots[shot];
    double u=seconds/duration(shot);
    s.rig=ViewRig{};s.rig.aspect=aspect;
    s.cockpit=shot==0||shot==9||shot==14||shot==15;s.diagnostics=0;s.history=nullptr;
    if(shot>=16){
        // Follow two real entries in this weather seed's visual schedule.
        // The camera changes lens angle, never the size of the aircraft.
        Weather w;w.speed=5;w.day=1;w.ordinal=172;
        ViewCam v{};v.eye={10450,4330,600};
        double time=(shot==16?30.:0.)+seconds;
        auto sky=elements::airTraffic(time,v.eye,w);
        if(sky.count>1){
            const auto& p=sky.flights[shot==16?1:sky.count-1];
            double a=std::atan2(p.x,p.y),e=std::atan2(p.h,std::hypot(p.x,p.y));
            v.front={float(sin(a)*cos(e)),float(cos(a)*cos(e)),float(sin(e))};
            v.right={float(cos(a)),float(-sin(a)),0};
            v.up={float(-sin(a)*sin(e)),float(-cos(a)*sin(e)),float(cos(e))};
            double z=std::clamp(1.9*u,0.,1.);
            v.tanH=float(std::tan((22.*std::exp(-3.05*z*z*(3.-2.*z)))*ship::rad));
            s.observe(v,aspect,w,time);
            return;
        }
    }
    Flight f;double el=0,look=0;
    if(s.cockpit){
        double t=.5*seconds;
        f.time=22.3+t;
        f.x=11151.+33.55*t-.10*t*t;
        f.y=4320.-5.5*t+.55*t*t;
        f.z=(617.+3.0*t+1.1*t*t)*.3048;
        f.hdg=(87.45-.28*t-.45*t*t)*ship::rad;
        f.pitch=(1.25+.38*t*t)*ship::rad;
        f.bank=(-.45+.5*t-2.04*t*t)*ship::rad;
        f.ias=(72.-t*.45)*1852./3600.;f.tas=f.ias/std::sqrt(ship::sigma(f.z));
        f.pilot.active=true;
        if(shot==14){
            // Sample the same hand and pane as live flight, even on a seek.
            Controls inputs;
            for(int i=0;i<int(120.*std::clamp(seconds,0.,4.));i++){
                inputs.vent=i>=12&&i<242;
                f.pilot.step(1./120.,inputs);
            }
            f.vent=f.pilot.window;
            s.rig.fov=71;look=-1.115-.357*f.vent;el=-.424;
        }else if(shot==15){
            s.rig.fov=46.-10.*u;look=.38+.10*u;el=-.379;
        }
        if(shot==9){s.rig.fov=57.-9.*u;el=(-11.-7.*u)*ship::rad;}
    }else{
        double r=a.range-a.advance*u,theta=a.tilt*ship::rad;
        f.time=shot==12?3.+seconds:11.+shot+seconds;
        f.hdg=(a.yaw+a.arc*u)*ship::rad;
        f.z=s.land.meshHeight(a.x,a.y)+a.height-r*std::sin(theta);
        double d=r*std::cos(theta);
        f.x=a.x-std::sin(f.hdg)*d;f.y=a.y-std::cos(f.hdg)*d;
        el=(8.+a.tilt)*ship::rad;s.rig.fov=a.fov;
    }
    f.setAxes();
    if(s.cockpit)updateDials(s.dials,f,&s.land);
    s.prepare(f,Weather{},look,dt,el,{});
    if(!s.cockpit)s.shadow.centre.z=-1000;
}
}
