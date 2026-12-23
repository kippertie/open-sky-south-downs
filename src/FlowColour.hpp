#pragma once
#include "Mesh.hpp"
inline Vec3 flowColour(double t) {
    constexpr Vec3 ramp[]={{.11f,.26f,.78f},{.05f,.71f,.93f},{.29f,.88f,.68f},{1.f,.78f,.22f},{.98f,.22f,.14f}};
    double u=4*std::clamp(t,0.,1.);
    int k=std::min(int(u),3);float x=float(u-k);
    auto a=ramp[k],b=ramp[k+1];
    return {a.x+(b.x-a.x)*x,a.y+(b.y-a.y)*x,a.z+(b.z-a.z)*x};
}
