#pragma once
#include "WaterDispatch.hpp"

namespace watershow {

inline constexpr int variantCount=int(activity::water::variantCount);
inline constexpr const auto& variants=activity::water::fleet;

struct Setting {
    double scale=1.;
    double length=0.,beam=0.; // optional overrides in metres before uniform scale
    double crosswind=2.2,luff=.13,daylight=.72;
    double pitch=0.,heel=0.;  // radians about the local port and forward axes
    int livery=-1;           // -1 selects the production livery from the seed
    bool crew=true;
    double range=0.;
};

// X faces forward, Y faces port and Z points up. The waterline crosses Z=0.
// Pose wraps at 1. A gallery draws its own water around the production hull.
inline bool draw(Mesh& out,int variant,uint32_t seed,double pose,const Setting& setting={}){
    using namespace activity::water;
    if(variant<0||variant>=variantCount||!std::isfinite(pose)||
       !std::isfinite(setting.scale+setting.length+setting.beam+setting.crosswind+setting.luff+
                      setting.daylight+setting.pitch+setting.heel)||
       setting.scale<=0.||setting.scale>40.||setting.length<0.||setting.beam<0.||
       setting.livery< -1||setting.livery>=int(std::size(livery)))return false;
    const auto role=Variant(variant);
    const auto& info=spec(role);
    const double length=setting.length>0.?setting.length:info.length;
    const double beam=setting.beam>0.?setting.beam:info.beam;
    if(length<1.5||length>120.||beam<.25||beam>30.||beam>length)return false;
    const Axis forward{std::cos(setting.pitch),0,std::sin(setting.pitch)};
    const Axis side{0.,1.,0.};
    const Axis pitchedUp=forward.cross(side);
    const Axis port=side*std::cos(setting.heel)+pitchedUp*std::sin(setting.heel);
    const Vec3 pigment=livery[setting.livery<0?(seed>>14)%std::size(livery):unsigned(setting.livery)];
    Vessel model{out,{},forward*setting.scale,port*setting.scale,forward.cross(port)*setting.scale,
        length,beam,setting.range,cycle(pose,1.)*info.period,setting.crosswind,std::clamp(setting.luff,0.,1.),
        std::clamp(setting.daylight,-1.,1.),seed,true,pigment,1.,setting.crew};
    drawVessel(model,role);
    return true;
}

} // namespace watershow
