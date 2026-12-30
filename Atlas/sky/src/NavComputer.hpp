#pragma once
// N1. Portable instrument. No weather query, simulator tape or platform APIs.
// The caller supplies a contiguous history ending at the latest instrument fix.
#include "British.hpp"
#include "Turnpoints.hpp"
#include "Task.hpp"
#include "TurnWind.hpp"
#include "GlideComputer.hpp"

namespace instrument {
enum class Page { Auto, Cruise, Thermal };
struct Controls {
    int target=0;
    Task task;
    const Site& site()const{return task.active()?task.goal():sites[std::clamp(target,0,siteCount-1)];}
    void select(int direction,double time=0.){
        if(task.active())task.select(direction,time);
        else target=(target+direction+siteCount)%siteCount;
    }
    Page page=Page::Auto;
    double mc=british::mps(3.), zoom=1.;
    bool overview=false, enabled=true, airspace=false;
    void changeMC(int direction) {mc=british::mps(.5*std::clamp(std::round(2.*british::knots(mc))+direction,0.,20.));}
    void scale(double ticks) {zoom=std::clamp(zoom*std::exp2(ticks/4.),.5,512.);}
    void next(){page=Page((int(page)+1)%3);}
};
constexpr double ringX=11924.,ringY=4060.,reserve=500.*.3048;
struct Reading {
    Estimate air{};
    Glide leg{};
    double age=0, distance=0, direction=0, arrival=0;
    double xcSpeed=0,xcSeconds=0;
    double track=0, groundSpeed=0, mean=0, seconds=0, turn=0;
    bool thermal=false, trackValid=false, touring=false;
};
inline double bearing(double e,double n){
    return std::fmod(std::atan2(e,n)*57.29577951308232+360.,360.);
}
inline Reading read(std::vector<Fix> fixes,double height,double water,double targetElevation,const Controls& c,
                    double wetness=0.,const grob::State* tourer=nullptr) {
    Reading r;
    r.touring=tourer!=nullptr;
    if(fixes.empty())return r;
    const auto now=fixes.back();
    auto usable=[](const Fix& f){
        return std::isfinite(f.time+f.east+f.north+f.tas+f.te)&&f.tas>=8.&&f.tas<=85.;
    };
    if(!usable(now))return r;
    const double dx=c.site().x-now.east, dy=c.site().y-now.north;
    r.distance=std::hypot(dx,dy);r.direction=bearing(dx,dy);
    // Reject old samples across a time jump or lost fix, even when looking
    // backwards for a completed turn during cruise.
    size_t start=fixes.size()-1;
    while(start>0){
        auto& b=fixes[start];auto& a=fixes[start-1];
        if(!(b.time>a.time&&b.time-a.time<=1.2)||
            !usable(a))break;
        --start;
    }
    if(start)fixes.erase(fixes.begin(),fixes.begin()+start);
    // Progress over the ground, never accumulated distance around turns.
    // Use only contiguous fixes ending now, including when scrubbing replay.
    size_t first=fixes.size()-1;
    while(first&&now.time-fixes[first-1].time<=60.00001)--first;
    r.xcSeconds=now.time-fixes[first].time;
    if(r.xcSeconds>0)r.xcSpeed=std::hypot(now.east-fixes[first].east,now.north-fixes[first].north)/r.xcSeconds;
    double last=0,absolute=0;
    for(size_t k=fixes.size()-1;k>0;--k){
        auto b=fixes[k],a=fixes[k-1];
        double dt=b.time-a.time;
        double vel=std::hypot(b.east-a.east,b.north-a.north)/dt;
        double course=bearing(b.east-a.east,b.north-a.north);
        if(k==fixes.size()-1){r.track=course;r.groundSpeed=vel;r.trackValid=vel>2.;}
        else if(now.time-b.time<=10.){
            double d=std::remainder(last-course,360.);
            r.turn+=d;absolute+=std::abs(d);
        }
        last=course;
        double used=std::clamp(20.-(now.time-b.time),0.,dt);
        r.mean+=used*.5*(a.te+b.te);r.seconds+=used;
        if(now.time-a.time>=20.)break;
    }
    if(r.seconds>0.)r.mean/=r.seconds;
    // A dwell on entry and a delayed return on exit follow from the
    // trailing ten seconds of signed track change. A roll reversal cancels.
    r.thermal=c.page==Page::Thermal||(c.page==Page::Auto&&r.seconds>=4.&&
               std::abs(r.turn)>63.&&absolute<1.30*std::abs(r.turn));
    // Search a bounded, past-only history. Hold a previous estimate for
    // up to one minute. Never reuse a value from a later replay cursor.
    while(fixes.size()>=16&&now.time-fixes.back().time<=60.){
        auto w=wind(fixes);
        if(w.valid){
            // The trailing tangent after roll-out still fits a velocity
            // circle. Date the wind by the last active turn, not that tail.
            double lastHeading=0.,recentTurn=0.;
            for(size_t j=fixes.size()-1;j>0&&fixes.back().time-fixes[j].time<3.;--j){
                const auto a=fixes[j-1],b=fixes[j];
                const double course=bearing(b.east-a.east,b.north-a.north);
                if(j+1<fixes.size())recentTurn+=std::remainder(lastHeading-course,360.);
                lastHeading=course;
            }
            if(std::abs(recentTurn)>12.){r.air=w;r.age=now.time-fixes.back().time;break;}
        }
        double before=fixes.back().time-1.;
        do fixes.pop_back();while(!fixes.empty()&&fixes.back().time>before);
    }
    if(r.distance>25.&&std::isfinite(targetElevation)&&std::isfinite(height)){
        double along=(dx*r.air.east+dy*r.air.north)/r.distance;
        double cross=(dx*r.air.north-dy*r.air.east)/r.distance;
        r.leg=glide(r.distance,along,cross,water,height,c.mc,wetness,tourer);
        if(r.leg.valid)r.arrival=height-targetElevation-reserve-r.leg.loss;
    }
    return r;
}
} // namespace instrument
