#pragma once
#include "FlightTrace.hpp"
#include "NavComputer.hpp"
#include "AirContacts.hpp"
#include <limits>
namespace instrument {
// 4 Hz, aligned to the most recent pilot indication. 105 s covers the
// one-minute hold plus a complete 45-second analysis window.
inline std::vector<Fix> sample(const Session& s){
    constexpr int step=ReplayTape::hz/4;
    int last=std::min<int>(int(s.trailCount())-1,105*ReplayTape::hz);
    std::vector<Fix> track;
    track.reserve(421);
    for(int ago=std::max(0,last)/step*step;ago>=0;ago-=step){
        track.push_back(s.instrumentAgo(ago));
    }
    return track;
}
inline double elevation(const Land* land,const Site& point=sites[0]){
    if(!land||land->cell<=0||land->nx<2||land->ny<2||land->z.size()!=size_t(land->nx)*land->ny||
       !land->within(point.x,point.y))
        return std::numeric_limits<double>::quiet_NaN();
    return land->height(point.x,point.y);
}
// Optional dots on the thermal scale show the previous turn transported
// by a *measured* wind. Retain the continuous GPS track in ground space.
inline flighttrace::Path driftDots(const Reading& r,const flighttrace::Path& log,double mpp){
    flighttrace::Path dots;
    if(!r.thermal||!r.air.valid||r.air.seconds<10.||r.air.residual>=1.1||
       r.age>2.||r.air.speed()<.7||mpp>4.)return dots;
    double limit=std::min(45.,1.20*r.air.seconds);
    double previous=-10.;
    for(auto i=log.points.rbegin();i!=log.points.rend();++i){
        if(i->age>limit)break;
        if(i->age<2.5||i->vario<.12||i->age-previous<.74)continue;
        // Avoid painting on top of the trace when the drift is negligible.
        if(i->age*r.air.speed()<7.*mpp)continue;
        auto dot=*i;
        dot.east+=r.air.east*dot.age;
        dot.north+=r.air.north*dot.age;
        dots.points.push_back(dot);
        previous=dot.age;
    }
    return dots;
}
struct Display {
    Controls prefs;
    Contacts nearby;
    Reading r;
    double mpp=1,x=0,y=0,msl=0;
    xc::Score score;
    flighttrace::Path path;
    Display(const Session& s,const Land* land,const Controls& settings):prefs(settings){
        if(s.review)prefs.task.rewind(s.f.time);
        auto fixes=sample(s);
        const auto& f=s.f;
        r=read(fixes,f.z,f.ballast,elevation(land,prefs.site()),prefs,f.wetness,f.isGrob()?&f.tourer:nullptr);
        // Approximately square pixels when mapped onto the 90 x 149 mm LCD.
        // Keep terrain and trace in the same projection, including on rewind.
        mpp=std::min(900.,(r.thermal?1.65:std::clamp(r.distance/107.,5.,125.))*prefs.zoom);
        x=s.f.x;y=s.f.y;msl=british::feet(s.f.z);
        score=s.log.at(s.f.time);
        if(prefs.overview){
            mpp=5.;
            for(const auto& p:prefs.task.points)
                mpp=std::max(mpp,std::max(std::abs(p.x-x)/119.,std::abs(p.y-y)/100.));
            for(auto& p:s.log.track){
                if(p.time>s.f.time+1e-7)break;
                mpp=std::max(mpp,std::max(std::abs(p.x-x)/119.,std::abs(p.y-y)/100.));
            }
        }
        // Keep sub-pixel samples in the log, decimate only for this zoom.
        path.points.reserve(std::min<size_t>(s.log.track.size()+1,4096));
        for(auto& p:s.log.track){
            if(p.time>=s.f.time-1e-7)break;
            double dx=p.x-x,dy=p.y-y;
            if(!path.points.empty()){
                const auto& last=path.points.back();
                double u=dx-last.east,v=dy-last.north;
                if(u*u+v*v<(.85*mpp)*(.85*mpp))continue;
            }
            path.points.push_back({dx,dy,s.f.time-p.time,p.te,p.z});
        }
        path.points.push_back({0.,0.,0.,s.f.vario,s.f.z});
    }
};
}
