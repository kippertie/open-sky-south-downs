#pragma once
#include "Core.hpp"
#include <limits>
// A small, value-only receiver image for the navigation LCD. No weather
// access, live callsigns, pilot data or synchronisation on the LCD worker.
namespace instrument {
struct Contacts {
    struct Entry {
        double east,north,vertical,track,range;
        bool powered;
        double speed,power=.64;
        bool dedicatedSound=false;
    };
    struct Alert {
        int level=0,clock=0;
        double seconds=std::numeric_limits<double>::infinity();
        double bearing=0.,range=0.,vertical=0.;
    };
    std::array<Entry,10> points{};
    unsigned count=0;
    // A visual training cue, not an implementation of the FLARM protocol.
    // Project only visible receiver tracks. Avoid warning on a close but
    // parallel glider, on ground operations or a receding tow plane.
    static Alert crossing(const Entry& p,double trackDegrees,double ownSpeed){
        constexpr double rad=3.141592653589793/180.;
        if(ownSpeed<8.||p.speed<6.||p.range>2080.||std::abs(p.vertical)>100.||
           !std::isfinite(p.east+p.north+p.range+p.vertical+p.track+p.speed+trackDegrees+ownSpeed))return {};
        const double h=trackDegrees*rad;
        double u=p.speed*std::sin(p.track)-ownSpeed*std::sin(h);
        double v=p.speed*std::cos(p.track)-ownSpeed*std::cos(h);
        double vv=u*u+v*v,approach=-(p.east*u+p.north*v);
        if(vv<36.||approach<=0.)return {};
        double t=approach/vv;
        if(t>18.)return {};
        double pass=std::hypot(p.east+t*u,p.north+t*v);
        if(pass>155.||std::hypot(pass,1.65*p.vertical)>163.)return {};
        double relative=std::remainder(std::atan2(p.east,p.north)/rad-trackDegrees,360.);
        int clock=(int(std::lround(relative/30.))+12)%12;
        int urgency=t<=8.?3:t<=13.?2:1;
        if(pass>112.||std::abs(p.vertical)>65.)urgency=1;
        return {urgency,clock?clock:12,t,relative,p.range,p.vertical};
    }
    Alert warning(double trackDegrees,double ownSpeed)const{
        Alert a{};
        for(unsigned i=0;i<count;i++){
            auto next=crossing(points[i],trackDegrees,ownSpeed);
            if(next.level>a.level||(next.level==a.level&&next.seconds<a.seconds))a=next;
        }
        return a;
    }
    void report(const Land& land,const Flight& own,Axis p,double hdg,bool powered,double speed=0.,double power=.64,bool dedicated=false){
        Axis source{own.x,own.y,own.z},d=p-source;
        double distance=std::hypot(d.x,d.y);
        if(distance>6000.||std::abs(d.z)>1040.||!std::isfinite(distance+d.z+hdg))return;
        if(count==points.size()&&distance>=points.back().range)return;
        int n=std::clamp(int(distance/120.),1,50);
        for(int k=1;k<n;k++){
            Axis x=source+d*(double(k)/n);
            if(x.z<land.height(x.x,x.y)+3.)return;
        }
        unsigned i=std::min(unsigned(points.size()-1),count);
        while(i&&points[i-1].range>distance){
            points[i]=points[i-1];--i;
        }
        points[i]={d.x,d.y,d.z,hdg,distance,powered,speed,power,dedicated};
        if(count<points.size())count++;
    }
};
}
