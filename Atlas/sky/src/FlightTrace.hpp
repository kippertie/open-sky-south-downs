#pragma once
#include "Session.hpp"

// Instrument data, independent of both the panel atlas and window overlay.
// No sampling of model updraughts, hidden cores or future replay frames.
namespace flighttrace {
struct Sample {
    double east,north,age,vario,altitude;
};
struct Path {
    std::vector<Sample> points;
    double zoom=0,mean=0,period=0;
    double eastWind=0,northWind=0;
};
// Warm for climb, cool for sink. Nominal breakpoints are TE m/s.
inline unsigned rgb(double vario) {
    constexpr unsigned palette[]={0x568dff,0x45cfff,0x91e3ec,0xd4dce0,0xffe682,0xffae32,0xff673a,0xff3948};
    constexpr double speed[]={-3.,-1.5,-.55,0.,.4,1.25,2.25,3.5};
    if(vario<=speed[0])return palette[0];
    for(int i=1;i<8;++i)if(vario<speed[i]){
        double f=(vario-speed[i-1])/(speed[i]-speed[i-1]);
        unsigned c=0;
        for(int bit:{0,8,16}){
            double a=(palette[i-1]>>bit)&255u,b=(palette[i]>>bit)&255u;
            c|=unsigned(a+(b-a)*f+.5)<<bit;
        }
        return c;
    }
    return palette[7];
}
inline double limit(double x){return std::clamp(x,0.,1.);}
inline Path make(const Session& s,bool drift=false) {
    Path result;
    constexpr size_t stride=ReplayTape::hz/3;  // 3 Hz on a fixed time grid
    size_t last=s.trailCount()?s.trailCount()-1:0;
    result.points.reserve(2+last/stride);
    const Flight* recent=&s.f;
    double dx=0,dy=0,turn=0,weight=0;
    size_t ago=0;
    for(;;){
        const Flight& a=s.trailAgo(ago);
        double age=std::max(0.,s.f.time-a.time);
        double dt=std::max(0.,recent->time-a.time);
        if(dt>0){
            // An estimate of air-relative history using only the wind
            // measured on the flown track. Surface coordinates never move.
            double u=.5*(recent->windEast+a.windEast),v=.5*(recent->windNorth+a.windNorth);
            if(a.time<=0){u=recent->windEast;v=recent->windNorth;}
            dx+=u*dt;dy+=v*dt;
            double k=std::clamp(20.-(age-dt),0.,dt);
            result.period+=k;
            result.mean+=k*.5*(a.vario+recent->vario);
            result.eastWind+=k*u;result.northWind+=k*v;
            // Average signed turn rate over nine seconds. Rolling through
            // north, changing direction and scrubbing all remain continuous.
            double d=std::clamp(9.-(age-dt),0.,dt);
            if(d>0){
                turn+=std::remainder(recent->hdg-a.hdg,2*M_PI)*(d/dt);
                weight+=d;
            }
        }
        result.points.push_back({a.x-s.f.x+(drift?dx:0),a.y-s.f.y+(drift?dy:0),age,a.vario,a.z});
        if(ago==last)break;
        recent=&a;
        const size_t t=size_t(std::max(0LL,std::llround(a.time*ReplayTape::hz)));
        size_t next=t%stride;
        ago=std::min(last,ago+(next?next:stride));
    }
    if(result.period>0){
        result.mean/=result.period;
        result.eastWind/=result.period;result.northWind/=result.period;
    }
    double z=limit((std::abs(turn)-.49)/1.06)*limit(weight/5.);
    result.zoom=z*z*(3.-2.*z);
    if(!drift&&!result.points.empty()){
        // Extend the tape-derived display backwards with recorded ground
        // samples. Keep the optional air-relative inset local to the tape.
        const double oldest=s.f.time-result.points.back().age;
        if(oldest>1e-6){
            auto end=std::lower_bound(s.log.track.begin(),s.log.track.end(),oldest-1e-6,
                [](const xc::Fix& p,double t){return p.time<t;});
            while(end!=s.log.track.begin()){
                const auto& p=*--end;
                result.points.push_back({p.x-s.f.x,p.y-s.f.y,s.f.time-p.time,p.te,p.z});
            }
        }
    }
    std::reverse(result.points.begin(),result.points.end());
    return result;
}
} // namespace flighttrace
