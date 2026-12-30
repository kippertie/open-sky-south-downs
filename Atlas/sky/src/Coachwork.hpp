#pragma once
#include "RoadFleet.hpp"

// A driveway or parking bay is a centre, not a vehicle's axle midpoint.
// Reuse the road fleet here. This keeps body height, tyres, paint, glazing
// and materials consistent across a car park entrance or an airfield.
namespace coachwork {
using namespace county::flow;
struct Bay {
    uint32_t id;
    Model family;
    int style;
    const groundfleet::cars::Profile& profile()const{
        return groundfleet::cars::get(family,style);
    }
};
inline Bay choose(Axis p,int model,int shade){
    // Seed only from the immutable bay. Adjacent cars can have similar
    // colours without forming columns of the very same make.
    uint32_t x=uint32_t(int32_t(std::floor(p.x*4.))),y=uint32_t(int32_t(std::floor(p.y*4.)));
    uint32_t id=toss(toss(x*0x121df35du)^y*0x7538ae83u^uint32_t(shade)*7831u);
    Model m=model==2?Van:model==1?Estate:(id>>12)%5==0?SUV:Hatch;
    namespace c=groundfleet::cars;
    for(int i=0;i<16;++i){
        int style=c::choose(m,toss(id+i*6053u)>>24);
        const auto& a=c::get(m,style);
        // The validated stall is 4.76 m. Keep the mirrors inside the
        // surveyed clearance. Occupied open cars stay on moving routes.
        if(a.length<=4.755&&a.width<=1.886&&!a.has(c::Open|c::Bike|c::Board|c::Spare|c::Rack))
            return {id,m,style};
    }
    return {id,m,m==Van?1:m==Hatch?4:0};
}
template<class Surface>
inline void park(Mesh& dst,Axis centre,Axis front,Bay bay,double fade,Surface surface,int level){
    namespace road=groundfleet::road;
    auto& a=bay.profile();
    double axle=.5*a.base,track=.437*a.width;
    front.z=0.;front=front.unit();
    Axis left{-front.y,front.x,0.};
    Axis p=centre+front*(.5*a.length-axle-a.front);
    auto z=[&](double x,double y){
        Axis q=p+front*x+left*y;return double(surface(q.x,q.y));
    };
    double fl=z(axle,track),fr=z(axle,-track),rl=z(-axle,track),rr=z(-axle,-track);
    p.z=(fl+fr+rl+rr)*.25+.007;
    front.z=std::clamp((fl+fr-rl-rr)/(4*axle),-.32,.32);
    left.z=std::clamp((fl+rl-fr-rr)/(4*track),-.21,.21);
    front=front.unit();
    Axis up=front.cross(left).unit();left=up.cross(front);
    auto colour=road::colours(bay.family,bay.id,0.,bay.style);
    colour.parked=true;
    groundfleet::Placement pose{p,front,left,up,fade};
    pose.add(dst,road::stock().body[bay.family][bay.style][level],colour);
}
} // namespace coachwork
