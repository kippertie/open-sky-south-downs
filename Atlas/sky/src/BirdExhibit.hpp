#pragma once
#include "BirdActivityModels.hpp"

namespace birdshow {

enum class Posture { Flight, Glide, Bank, Perched, Takeoff };

inline constexpr int variantCount=activity::birds::SpeciesCount;

struct Setting {
    Posture posture=Posture::Flight;
    unsigned ordinal=166;
    Axis light{.53,-.42,.73};
    int tier=-1;
};

// The origin is the wing-root centre, in metres. The bird faces +X,
// its left wing points +Y and +Z is up. The caller owns the output.
inline bool draw(Mesh& out,int variant,uint32_t seed,double cycle,Setting set={}){
    using namespace activity::birds;
    if(variant<0||variant>=variantCount||!std::isfinite(cycle))return false;
    Species role=Species(variant);
    const double phase=turn*(cycle-std::floor(cycle));
    const double tilt=std::sin(phase);
    const double head=.19*centred(seed+52u)+.22*std::sin(phase+.64*unit(seed+81u))+.053*std::sin(phase*2.);
    Gesture pose{phase,.72,.026*tilt,.034+.048*tilt,0.,head,0.};
    switch(set.posture){
    case Posture::Flight:break;
    case Posture::Glide:pose.effort=.048;pose.bank=.073*tilt;break;
    case Posture::Bank:pose.effort=.14;pose.bank=.59+.11*tilt;pose.pitch=.14;break;
    case Posture::Perched:
        pose.effort=.0;pose.bank=0.;pose.pitch=role==Puffin||role==Guillemot?.40:.14;
        pose.fold=1.;pose.legs=1.;break;
    case Posture::Takeoff:pose.effort=.92;pose.pitch=.31;pose.legs=.78;break;
    }
    double scale=anatomy[role].span;
    if(role>=originalSpecies)scale*=physique(role,appearance(role,seed,set.ordinal));
    auto light=set.light.unit();
    if(light.length()<.01)light={.53,-.42,.73};
    Frame basis{{},pi*.5,pose.pitch,pose.bank,scale};
    Shape shape{out,basis,light};
    posed(shape,role,set.tier>=0?set.tier:3,pose,seed,set.ordinal,light.z,unit(seed+89u));
    return true;
}

} // namespace birdshow
