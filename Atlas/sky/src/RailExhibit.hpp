#pragma once
#include "RailModels.hpp"

// The gallery isolates individual vehicles so that the face, steps,
// bogies and driving gear can be inspected at each flight distance.
namespace railshow {
struct Vehicle {county::flow::Model model; int index; bool small=false;};
using namespace county::flow;
constexpr Vehicle book[]={
    {Diesel,0},{EMU,0},{Express,0},{Tram,0},
    {Diesel,2},{EMU,3},{Express,2},{Express,3},{Tram,2},
    {Freight,0},{Freight,1},{Freight,2},{Freight,3},{Freight,4},{Freight,5},{Freight,6},{Freight,7},
    {Heritage,0},{Heritage,1},
    {Heritage,0,true},{Heritage,1,true},{Heritage,2,true},{Heritage,3,true},
    {Heritage,4,true},{Heritage,5,true},{Tram,3}
};
inline bool draw(Mesh& out,int type,uint32_t id,double time,int level){
    using namespace groundfleet;
    if(type<0||size_t(type)>=std::size(book)||level<0||level>3||!std::isfinite(time))return false;
    auto [model,i,small]=book[type];
    Placement base{{},{1,0,0},{0,1,0},{0,0,1}};
    if(small){
        const bool rack=i>=2,diesel=i==3||i==5;
        auto coat=rack?narrow::coat(diesel,id):
                  trains::trainPaint(model,id,i,0);
        base.add(out,narrow::stock().forms[i][level],coat);
        if((i==0||i==2)&&level>=2)narrow::motion(out,base,id,time*2.*M_PI*(rack?narrow::pinion:narrow::normalWheel),rack,coat,1.,level==3);
    }else{
        int style=model==Freight&&i?(i-1)/3:0;
        auto coat=trains::trainPaint(model,id,i,style);
        base.add(out,trains::depot().forms[model-Diesel][i][level],coat);
        if(model==Heritage&&!i&&level>=2)trains::drivingGear(out,base,time*2.*M_PI*trains::southern::driver,coat,level==3);
    }
    return !out.empty();
}
} // namespace railshow
