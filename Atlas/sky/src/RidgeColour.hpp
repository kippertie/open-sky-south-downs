#pragma once
#include "Mesh.hpp"

// Shared with watercraft. Keep these two functions independent of the
// landscape builder, which instantiates canal boats on local routes.
namespace ridge {
inline float grain(uint32_t key){
    key^=key>>16;key*=0x7feb352du;key^=key>>15;key*=0x846ca68bu;key^=key>>16;
    return float(key>>8)*(1.f/16777216.f);
}
inline Vec3 scaled(Vec3 a,float k){return {a.x*k,a.y*k,a.z*k};}
}
