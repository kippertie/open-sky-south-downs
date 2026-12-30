#pragma once
#include "AtlasPlacesMesh.hpp"
#include "XCStructuresStrike.hpp"
namespace xc::places {
inline bool hit(const Land& land,Flight& f,Axis prior,strike::Envelope& aircraft){
    // Masks include each boundary page plus a wing and motion margin.
    auto p=cell(land,f.x,f.y);
    if(!p.span||!p.span->count)return false;
    Axis origin{f.x,f.y,f.z},sweep=prior-origin;
    if(sweep.dot(sweep)>36.)sweep={};
    xc::structures::Touch test{f,aircraft,sweep,sweep.length()};
    for(unsigned j=0;j<p.span->count&&!test.struck;++j){
        auto& b=p.form[j];double e=13.+test.step;
        if(f.z>b.high+e||f.z<b.low-e||!b.covers(f.x,f.y,Solid,e))continue;
        if(!aircraft.count)aircraft.place(f,origin+sweep);
        strike::Solid box{b.x,b.y,b.c,b.s,b.l,b.w,b.low,b.high,0.f,Contact::Building};
        double r=b.l+b.w;
        test.check({b.x-r,b.y-r,b.low},{b.x+r,b.y+r,b.high},[&](const strike::Probe& z){
            return test.moving(z,{},[&](Axis u,Axis v,double R){return strike::Probe{u,v,R,z.side}.hit(box);});
        });
    }
    return test.struck;
}
}
