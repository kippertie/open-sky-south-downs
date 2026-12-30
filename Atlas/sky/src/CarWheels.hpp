#pragma once
#include "CarStyles.hpp"

namespace groundfleet::cars {
// Design families, independent of the body colour. Keep hub, face and
// rim registration through both levels that resolve individual spokes.
enum class Wheel { Pressed, Dome, Cover, Five, Sports, Fork, Multispoke, Rotor, Utility, Six, Van };
struct Rims {
    Wheel type;
    int holes,bolts;
    double ratio;
    P face;
    bool stamped()const{return type==Wheel::Pressed||type==Wheel::Van||type==Wheel::Utility;}
    bool twin()const{return type==Wheel::Fork||type==Wheel::Sports;}
};
inline Rims rims(const Profile& a){
    using W=Wheel;
    if(a.has(Old)){
        if(a.has(Offroad))return {W::Utility,5,5,.552,{125,133,122}};
        if(a.has(Commercial))return {W::Dome,10,5,.564,{174,174,157}};
        if(a.has(Wagon))return {W::Cover,13,5,.605,{149,154,157}};
        return {W::Dome,9,4,.602,{158,166,164}};
    }
    if(a.has(Commercial)){
        if(a.has(Trades|Panel|RaisedRoof)&&!a.has(Electric))
            return {W::Van,12,5,.613,{130,138,144}};
        if(a.has(Crew|Awning))return {W::Five,5,5,.645,{150,157,164}};
        return {W::Cover,9,5,.644,{166,171,177}};
    }
    if(a.has(Electric))return {W::Rotor,5,5,.734,{146,154,160}};
    if(a.has(Bubble))return {W::Cover,8,4,.651,{175,176,166}};
    if(a.has(Round))return {W::Five,5,4,.701,{148,154,158}};
    if(a.has(Tub))return a.has(Fast)?Rims{W::Sports,6,6,.655,{99,110,117}}:
        a.has(Cap)?Rims{W::Six,6,6,.615,{128,137,141}}:Rims{W::Pressed,8,6,.593,{132,141,147}};
    if(a.has(Offroad)){
        if(a.has(Fast|Flare))return {W::Sports,5,5,.703,{111,116,121}};
        if(a.fascia==2||a.fascia==4)return {W::Six,6,5,.687,{142,149,154}};
        return {W::Fork,5,5,.689,{150,155,157}};
    }
    if(a.has(Fast)){
        if(a.has(Boot))return {W::Multispoke,10,5,.735,{135,140,145}};
        return {W::Sports,5,5,.751,{122,131,138}};
    }
    if(a.has(Small))return a.fascia==1?Rims{W::Cover,8,4,.636,{159,167,172}}:
                                    Rims{W::Five,5,4,.672,{155,161,166}};
    if(a.fascia==0)return {W::Pressed,12,5,.653,{113,123,129}};
    if(a.fascia==1)return {W::Five,5,5,.688,{156,164,169}};
    if(a.fascia==3)return {W::Multispoke,9,5,.718,{132,143,151}};
    return {W::Fork,5,5,.693,{160,166,171}};
}

// Only the wheel centre moves. Leave the tyre contact patch, brake
// calliper and concentric metal rings stationary. Store offsets, never
// pointers into the geometry. Moving and parked vehicles share a stock.
struct WheelFaces {
    struct Range {uint32_t back=0,first=0,last=0;};
    Range span[4]{};
    void rotate(Mesh& dst,size_t begin,const Mesh& model,const Placement& pose,
                const Profile& car,double distance,double speed)const{
        if(!span[0].last)return;
        const double radius=car.rim,rate=distance/radius;
        const double c=std::cos(rate),s=std::sin(rate);
        // Fold the contrast of very fast spokes towards the spinning
        // average. A stationary wheel retains the full stamped pattern.
        const auto d=rims(car);
        const double cycles=std::abs(speed)*d.holes/(2.*M_PI*radius);
        float t=std::clamp(float((cycles-7.)/28.),0.f,1.f);
        const float cover=.953f*t*t*(3.f-2.f*t);
        float grey=(d.stamped()?.71f:d.type==Wheel::Rotor?.76f:.575f)*(d.face.y/255.f);
        const V origin=pose.viewer?pose.p-V{pose.viewer->x,pose.viewer->y,pose.viewer->z}:pose.p;
        auto global=[](V v){return P{float(v.x),float(v.y),float(v.z)};};
        const V a=pose.f*c-pose.u*s,b=pose.f*s+pose.u*c;
        for(int j=0;j<4;++j){
            const auto group=span[j];
            double axle=(j&1?.5:-.5)*car.base;
            V centre=origin+(pose.f-a)*axle+(pose.u-b)*radius;
            // The stationary brake assembly is visible through openings
            // only part of the exposure as spokes cross the same area.
            if(cover>0.f)for(uint32_t k=group.back;k<group.first;++k){
                auto& q=dst[begin+k];
                q.c.x+=cover*(grey*.963f-q.c.x);
                q.c.y+=cover*(grey-q.c.y);
                q.c.z+=cover*(grey*1.035f-q.c.z);
            }
            for(uint32_t k=group.first;k<group.last;++k){
                auto& src=model[k];
                auto& q=dst[begin+k];
                q.p=global(centre+a*src.p.x+pose.l*src.p.y+b*src.p.z);
                V normal=a*src.n.x+pose.l*src.n.y+b*src.n.z;
                if(cover>0.f){
                    double weight=std::copysign(cover,src.n.y);
                    normal=(normal*(1.-cover)+pose.l*weight).unit();
                }
                q.n=global(normal);
                q.c.x+=cover*(grey*.963f-q.c.x);
                q.c.y+=cover*(grey-q.c.y);
                q.c.z+=cover*(grey*1.035f-q.c.z);
            }
        }
    }
};
} // namespace groundfleet::cars

