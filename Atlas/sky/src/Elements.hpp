#pragma once
#include "Airways.hpp"
#include "Soaring.hpp"
#include "StormSignal.hpp"

namespace elements {
inline Breeze wind(const Weather& input,double time,Vec3 eye={}){
    auto w=fronts::at(input,time-input.epoch);
    auto pulse=squall::signal(input,time-input.epoch,{eye.x,eye.y,eye.z});
    auto layer=fronts::layer(w);
    // Smooth phenological weights, not abrupt changes at month edges.
    float day=float(w.ordinal),spring=ease((day-31.f)/74.f)*(1.f-ease((day-144.f)/72.f));
    float stubble=ease((day-167.f)/55.f)*(1.f-ease((day-267.f)/56.f));
    float dormant=day>0.f?1.f-ease((day-19.f)/71.f)*(1.f-ease((day-271.f)/77.f)):0.f;
    bool wet=w.pattern==fronts::Drizzle||w.pattern==fronts::Showers||w.pattern==fronts::Thunder;
    return {float(-std::sin(w.from)),float(-std::cos(w.from)),
            float(std::clamp(w.speed/8.5,0.,1.55)),float(time*w.speed),
            float(std::clamp(w.turbulence,0.,1.)),0.f,0.f,0.f,
            float(layer.bottom),float(layer.top),float(layer.falloff),float(layer.extinction),
            float(pulse.light.x),float(pulse.light.y),float(pulse.light.z),float(pulse.flash),
            spring,stubble,dormant,wet?1.f:0.f};
}
}
