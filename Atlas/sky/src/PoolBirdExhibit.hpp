#pragma once
#include "PoolBirdModels.hpp"

namespace swimshow {

struct Specimen {const char* label; activity::poolbirds::Kind kind; bool young; int female;};
inline constexpr Specimen variants[]={
    {"Mute swan",activity::poolbirds::Swan,false,-1},
    {"Mute swan cygnet",activity::poolbirds::Swan,true,-1},
    {"Mallard drake",activity::poolbirds::Mallard,false,0},
    {"Mallard hen",activity::poolbirds::Mallard,false,1},
    {"Greylag goose",activity::poolbirds::Greylag,false,-1},
};
inline constexpr int variantCount=int(std::size(variants));

struct Setting {
    unsigned ordinal=176;
    Axis sun{.537,-.423,.731};
    int tier=-1;
};

// Same folded geometry, waterline and stroke as the national swimmer layer.
// +X forward, +Y left, +Z up in metres, with water initially at Z=0.
inline bool draw(Mesh& out,int variant,uint32_t seed,double phase,Setting settings={}){
    using namespace activity::poolbirds;
    if(variant<0||variant>=variantCount||!std::isfinite(phase))return false;
    auto v=variants[variant];
    Axis light=settings.sun.unit();
    if(light.length()<.1)light={.537,-.423,.731};
    swimmer(out,v.kind,seed,settings.tier>=0?settings.tier:v.kind==Swan?3:2,{},activity::birds::pi*.5,
            loop(phase,1.)/beat[v.kind],std::clamp(settings.ordinal,1u,365u),
            {v.young,v.female,v.young?.64:1.},light,nullptr,true);
    return true;
}

} // namespace swimshow
