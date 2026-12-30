#pragma once
#include "BirdActivityModels.hpp"

// Resident South Downs flocks keep their own flight simulation, historical
// timing, wind samples and individual wingspans. Use the same flight form
// and optical cutoffs as a bird from the wider seasonal population.
namespace activity::birds {
inline void resident(Mesh& dst,const Scene* scene,V centre,V along,V across,double scale,
                     double range,unsigned type,unsigned index,unsigned date,
                     double phase,double effort,double roll,double bank){
    constexpr Species species[]={Rook,Buzzard,Gull,Kite,Raven,Jackdaw};
    Species role=species[std::min(type,5u)];
    uint32_t seed=gene(index*43111+915213u);
    auto look=appearance(role,seed,date);
    Frame f{centre};
    f.f=along*scale;f.r=across*scale;f.u=across.cross(along).unit()*scale;
    V sun{.7874,-.4843,.3817};
    double optical=1.;
    if(scene){
        f.o=f.o-airside::xyz(scene->cam.eye);
        sun={scene->cam.sun.x,scene->cam.sun.y,scene->cam.sun.z};
        optical=std::clamp(double(scene->cam.tanH)/.8391,.14,1.21);
        range=f.o.length();
    }
    int detail=viewingTier(range*optical/scale,!scene||scene->detailedTraffic);
    Gesture g{phase,effort,bank,std::asin(std::clamp(along.z,-1.,1.)),0.,
              .156*centred(seed+67)+.173*roll+.168*bank,0.};
    FlightBird bird({dst,f,sun},role,look,g,detail);
    // Carrion crows have a shorter bill with dark feathering down to
    // its base. Rooks in the separate seasonal layer keep their pale skin.
    if(type==0){
        bird.a.young=true;
        bird.m.nape=bird.m.top;
        bird.m.beak={36,39,42};
        bird.b.reach=.073;
        bird.b.aft=.246;
        bird.b.skull=.046;
    }
    size_t begin=dst.size();
    bird.draw();
    float kind=scene?elements::closePlumeTag():1.0859375f;
    for(size_t i=begin;i<dst.size();i++)dst[i].kind=kind;
}
} // namespace activity::birds

