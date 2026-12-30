#pragma once
#include "Convection.hpp"

// Backlit aerosol caps near the inversion and transient wisps around the
// first saturation level. These are optical tracers. Do not count them as
// water, precipitation, obstacles, cloud shadow or additional buoyancy.
namespace soaring {
inline void convectiveSigns(const Land& l,const Weather& w,double seconds,
                            double x,double y,Field& view){
    auto now=fronts::at(w,seconds);
    if(!w.day||w.day==Single||!w.ordinal||fronts::dense(now.pattern))return;
    using namespace convection;
    const double t=seconds+w.epoch;
    double sun=ease((sunlight(w.ordinal,t).z-.052)/.29);
    if(sun<=0.)return;
    auto& s=world(w,l,t,true);
    // The high-res field can contain many thousands of small bubbles.
    // Test height, age and dilution first. Only visit the camera range
    // for surviving, vigorous tops. Retain a soft transition at that range.
    if(!s.signsIndexed){
        s.signPool.clear();
        for(size_t i=0;i<s.active.size();i++){
            const auto& a=s.active[i];
            if(a.peak-a.h<345.)continue;
            if(a.lcl){
                if(a.lcl-a.h<225.||a.at(a.lcl).w<1.35)continue;
            }else if(a.peak<a.cap-100.||variate(a.id,444)<(a.local?.83:.19))continue;
            s.signPool.push_back(i);
        }
        s.signsIndexed=true;
    }
    for(size_t id:s.signPool){
        const auto& a=s.active[id];
        const double age=t-a.start;
        if(age<32.)continue;
        Cloud c{};
        double anchor,arrival,radius,optical,exposure;
        double seed=variate(a.id,444);
        if(a.lcl){
            // Small humid fragments develop in the actively fed sector.
            // They often vanish into a rising tower or die without one.
            const double dt=age-a.wetAt;
            if(dt< -7.||dt>a.feed+24.||a.lcl-a.h<225.)continue;
            double lift=a.at(a.lcl).w;
            if(lift<1.35)continue;
            double growing=ease((dt+7.)/23.)*ease((a.feed+24.-dt)/71.);
            double first=ease((115.-dt)/93.);
            double moisture=ease((a.liquid-.00004)/.00063);
            double feed=ease((lift-1.35)/2.8);
            optical=growing*(.068+.32*feed)*(.29+.71*moisture)*
                    (.31+.69*first)*(.56+.44*seed);
            if(optical<.004)continue;
            c.kind=-2.f;
            anchor=a.lcl;arrival=a.wetAt;
            c.depth=float(47.+(25.+38.*seed)*feed);
            c.base=float(anchor-c.depth*(.50+.26*seed));
            radius=a.nominal(anchor)*(.71+.53*seed+.47*first);
            exposure=dt;
            c.rise=float(lift);
        }else{
            // Only heads actually reaching the lid can deposit a dome.
            // More often the small local, dry sources are entirely invisible.
            if(a.peak<a.cap-100.||age>a.crestAt+a.feed||seed<(a.local?.83:.19))continue;
            anchor=a.peak-138.;
            const auto q=a.at(anchor);
            const double dt=age-q.time;
            if(dt<0.||dt>a.feed+93.)continue;
            double vigour=ease((q.w-(a.local?2.1:1.75))/.70);
            double material=ease((seed-(a.local?.83:.19))/(a.local?.13:.47));
            double life=ease(dt/57.)*ease((a.feed+93.-dt)/127.);
            double lid=ease((a.peak-a.cap+100.)/152.);
            optical=(.037+.036*variate(a.id,443))*vigour*material*life*lid;
            if(optical<.004)continue;
            c.kind=-1.f;arrival=q.time;exposure=dt;
            c.depth=float(112.+76.*variate(a.id,442));
            c.base=float(anchor-.27*c.depth);
            radius=a.nominal(anchor)*(1.59+.69*seed+.65*ease(dt/a.feed));
            c.rise=float(q.w);
        }
        double X,Y;
        a.centre(s.env,anchor,age,arrival,X,Y);
        double d2=sq(X-x)+sq(Y-y);
        if(d2>=sq(9100.))continue;
        double contrast=ease((9100.-std::sqrt(d2))/3650.)*sun*
                        fronts::landFraction(now,X,Y,seconds,anchor-a.h);
        c.water=float(optical*contrast);
        if(c.water<.004f)continue;
        c.id=a.id;c.x=float(X);c.y=float(Y);
        c.seconds=float(exposure);c.age=float(clip(exposure/a.feed));
        c.rx=float(radius*a.shape);c.ry=float(radius/a.shape);
        c.shearX=float((.045*s.env.ux+s.env.shiftX*.11)*c.depth*.52);
        c.shearY=float((.045*s.env.uy+s.env.shiftY*.11)*c.depth*.52);
        view.push_back(c);
    }
}
}
