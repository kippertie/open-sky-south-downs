#pragma once
#include "RoadFleet.hpp"
namespace roadshow {
// Keep tractor and semi-trailer on the same 1.81 m setback as the
// articulated road placement. Show the drawbar angle in a turn.
inline bool heavy(Mesh& out,int kind,int style,uint32_t seed,double time,double angle,int level){
    using namespace groundfleet;
    using namespace county::flow;
    if(kind<=Legacy||kind>SUV||level<0||level>3||style<0||style>=road::Stocks::maxStyles
       ||cars::light(Model(kind))||!std::isfinite(time+angle))return false;
    Model m=Model(kind);
    const auto& shapes=road::stock();
    const auto& vehicle=shapes.body[kind][style][level];
    if(vehicle.empty())return false;
    auto finish=road::colours(m,seed,time,style);
    Placement bench{{},{1,0,0},{0,1,0},{0,0,1}};
    bench.add(out,vehicle,finish);
    if(m==Semi){
        if(size_t(style)>=std::size(shapes.trailer))return false;
        const double c=std::cos(angle),s=std::sin(angle);
        Placement tow{{-1.81,0,0},{c,s,0},{-s,c,0},{0,0,1}};
        tow.add(out,shapes.trailer[style][level],finish);
    }
    return true;
}
inline bool draw(Mesh& out,int type,uint32_t seed,double time,int level=3,double metres=0.,double speed=0.){
    using namespace groundfleet;
    if(type<0||type>=cars::count||level<0||level>3||!std::isfinite(time))return false;
    auto& def=cars::menu[type];
    int style=type-cars::first(def.family);
    Placement bench{{},{1,0,0},{0,1,0},{0,0,1}};
    size_t begin=out.size();
    const auto& vehicle=road::stock().body[def.family][style][level];
    bench.add(out,vehicle,road::colours(def.family,seed,time,style));
    if(level>=2&&(speed||metres))
        road::stock().wheels[def.family][style][level].rotate(out,begin,vehicle,bench,def,metres,speed);
    return !out.empty();
}
}
