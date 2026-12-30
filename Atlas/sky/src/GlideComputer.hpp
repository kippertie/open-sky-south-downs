#pragma once
#include "Airframe.hpp"
#include "GrobGlidePolar.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace instrument {
struct Glide {
    bool valid=false;
    double eas=0,loss=0,seconds=0;
};

namespace polar {
// 0.15 total-energy sink in still air at 350 m MSL. Adjacent rows are
// 1 m/s apart in EAS divided by sqrt(mass/dry mass). See the test rig.
struct Sample { double dry,wet; };
inline constexpr Sample measured[]={
    {0.5413354, 0.6229138},
    {0.5180988, 0.5953865},
    {0.5146187, 0.5907953},
    {0.5284652, 0.6063128},
    {0.5527197, 0.6339203},
    {0.5814733, 0.6667194},
    {0.6145511, 0.7044740},
    {0.6518488, 0.7469851},
    {0.6929905, 0.7936377},
    {0.7378416, 0.8442646},
    {0.7864261, 0.8989748},
    {0.8388142, 0.9579378},
    {0.8951113, 1.0213689},
    {0.9554520, 1.0895196},
    {1.0200208, 1.1626958},
    {1.0890813, 1.2412555},
    {1.1629245, 1.3255460},
    {1.2418455, 1.4158816},
    {1.3261348, 1.5125403},
    {1.4160711, 1.6157627},
    {1.5118895, 1.7257529},
    {1.6137752, 1.8426906},
    {1.7218731, 1.9667345},
    {1.8362569, 2.0979809},
    {1.9571070, 2.2366305},
    {2.0846398, 2.3829568},
    {2.2190707, 2.5372182},
    {2.3606418, 2.6996864},
    {2.5097135, 2.8708073},
    {2.6666164, 3.0509400},
    {2.8314756, 3.2402205},
    {3.0044064, 3.4388032},
    {3.1855487, 3.6468343},
    {3.3750464, 3.8644586},
};
constexpr int last=int(sizeof(measured)/sizeof(measured[0]))-1;
constexpr double firstEas=22.,fullWater=120.,referenceAltitude=350.;

struct Rate { double sink,slope; };
inline Rate interpolate(double index,double wet){
    auto value=[&](int i){
        return ship::mix(measured[i].dry,measured[i].wet,wet);
    };
    // Cubic Hermite with centred slopes and one-sided endpoint slopes.
    // Both fitted curves are convex over this measured interval.
    int i=std::min(int(index),last-1);
    double x=index-i,y=value(i),next=value(i+1),dy=next-y;
    double a=i==0?(.5*(4*next-3*y-value(2))):.5*(next-value(i-1));
    double b=i+1==last?(.5*(3*next-4*y+value(i-1))):.5*(value(i+2)-y);
    double c=3*dy-2*a-b,d=a+b-2*dy;
    return {y+x*(a+x*(c+x*d)),a+x*(2*c+3*d*x)};
}
}

// Power-independent G 109 B approach to final glide. Predict the stopped,
// feathered configuration even when the engine is running at the start.
inline Glide touringGlide(double distance,double along,double cross,double altitude,double mc,
                          double wetness,const grob::Load& load){
    const double mass=load.mass();
    for(double input:{distance,along,cross,altitude,mc,wetness,mass})
        if(!std::isfinite(input))return {};
    if(distance<0.||mass<grob::dry)return {};
    if(distance==0.)return {true,0,0,0};
    const grobPolar::Condition polar(mass,altitude,wetness);
    const double slow=polar.slowLimit(),fast=polar.fastLimit(altitude);
    if(fast<slow)return {};
    mc=std::max(0.,mc);
    const double cross2=cross*cross;

    struct Candidate {
        double eas=0,sink=0,ground=0,cost=std::numeric_limits<double>::max();
    };
    auto trial=[&](double eas){
        const double tas=eas*polar.tasScale,sink=polar.sink(eas);
        const double forward2=tas*tas-sink*sink-cross2;
        if(forward2<=0.)return Candidate{};
        const double ground=std::sqrt(forward2)+along;
        if(ground<=0.)return Candidate{};
        return Candidate{eas,sink,ground,(sink+mc)/ground};
    };
    auto best=trial(fast);
    if(!(best.ground>0.))return {};

    // The strip polar has a shallow shoulder near minimum sink. Search the
    // full feasible speed range first, then minimise inside the best bracket.
    constexpr int grid=24;
    const double interval=(fast-slow)/grid;
    int index=grid;
    for(int i=0;i<grid;++i){
        const auto point=trial(slow+i*interval);
        if(point.cost<best.cost){best=point;index=i;}
    }
    constexpr double golden=.61803398874989485;
    double lo=slow+std::max(0,index-1)*interval,hi=std::min(fast,slow+(index+1)*interval);
    double a=hi-golden*(hi-lo),b=lo+golden*(hi-lo);
    auto left=trial(a),right=trial(b);
    for(int i=0;i<19;++i){
        if(left.cost<=right.cost){
            hi=b;b=a;right=left;a=hi-golden*(hi-lo);left=trial(a);
        }else{
            lo=a;a=b;left=right;b=lo+golden*(hi-lo);right=trial(b);
        }
    }
    if(left.cost<best.cost)best=left;
    if(right.cost<best.cost)best=right;
    const double seconds=distance/best.ground,loss=best.sink*seconds;
    if(!std::isfinite(seconds)||!std::isfinite(loss))return {};
    return {true,best.eas*polar.massScale,loss,seconds};
}

// Recreational simulation only. Straight track, fixed wind and density.
// Positive along-wind is a tailwind. Either sign of crosswind is accepted.
inline Glide glide(double distanceMetres,double alongWindMpsPositiveTail,double crossWindMps,
                   double waterKg,double altitudeMslMetres,double mcMetresPerSecond,
                   double wetness=0.){
    for(double input:{distanceMetres,alongWindMpsPositiveTail,crossWindMps,
                      waterKg,altitudeMslMetres,mcMetresPerSecond,wetness})
        if(!std::isfinite(input))return {};
    if(distanceMetres<0)return {};
    if(distanceMetres==0)return {true,0,0,0};
    const double water=std::clamp(waterKg,0.,polar::fullWater);
    const double massScale=std::sqrt(1.+water/ship::dryMass);
    // Compare corresponding points on both polars. Speed and sink
    // scale approximately with sqrt(mass) for the same lift coefficient.
    const double wet=(massScale-1.)/(std::sqrt(1.+polar::fullWater/ship::dryMass)-1.);
    const double densityScale=1./std::sqrt(ship::sigma(altitudeMslMetres));
    const double sinkScale=densityScale*std::sqrt(ship::sigma(polar::referenceAltitude));
    const double mc=std::max(0.,mcMetresPerSecond);
    const double tasSlope=massScale*densityScale;
    const double lateral2=crossWindMps*crossWindMps;
    // Hold the latest surface state for this estimate. As the wing dries
    // the display recomputes. Delta sink = additional drag power / weight.
    // v is EAS normalised by massScale, so dynamic pressure divided by
    // weight cancels the water-ballast mass factor.
    const double film=.5*1.225*ship::area*ship::wetProfileCd*std::clamp(wetness,0.,1.)*
                      tasSlope/(ship::dryMass*9.80665);

    // Minimise (sink + MacCready) / groundspeed. Its derivative changes
    // sign once at most for these convex polars. Infeasible speeds need
    // more airspeed to cancel drift or make positive progress.
    Glide best;
    double lo=0.,hi=polar::last;
    for(int step=0;step<=22;++step){
        const double index=step==0?hi:.5*(lo+hi);
        const double v=polar::firstEas+index,tas=v*tasSlope;
        const auto rate=polar::interpolate(index,wet);
        const double sink=rate.sink*sinkScale+film*v*v*v,slope=rate.slope*sinkScale+3.*film*v*v;
        const double forward2=tas*tas-sink*sink-lateral2;
        const double forward=std::sqrt(std::max(0.,forward2));
        const double ground=forward+alongWindMpsPositiveTail;
        if(forward2<0||ground<=0){
            if(step==0)return {};
            lo=index;
            continue;
        }
        // Multiply by forward speed to avoid dividing by zero at the
        // limiting crab angle. MC changes the choice of speed only.
        const bool faster=slope*ground*forward<(sink+mc)*(tas*tasSlope-sink*slope);
        if(faster&&step>0){lo=index;continue;}
        hi=index;
        double seconds=distanceMetres/ground;
        best={true,v*massScale,sink*seconds,seconds};
        if(faster)break; // optimum at the upper edge of the measured data
    }
    if(!std::isfinite(best.seconds)||!std::isfinite(best.loss))return {};
    return best;
}

inline Glide glide(double distanceMetres,double alongWindMpsPositiveTail,double crossWindMps,
                   double waterKg,double altitudeMslMetres,double mcMetresPerSecond,
                   double wetness,const grob::State* tourer){
    if(tourer)return touringGlide(distanceMetres,alongWindMpsPositiveTail,crossWindMps,
                                 altitudeMslMetres,mcMetresPerSecond,wetness,tourer->load);
    return glide(distanceMetres,alongWindMpsPositiveTail,crossWindMps,
                 waterKg,altitudeMslMetres,mcMetresPerSecond,wetness);
}
}
