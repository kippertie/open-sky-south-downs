#pragma once
#include "BirdActivityModels.hpp"
#include "Elements.hpp"

namespace activity::poolbirds {

enum Kind : uint8_t { Swan, Mallard, Greylag, Count };
struct Dress {
    bool young=false;
    int female=-1;
    double growth=1.;
};
constexpr birds::Species modelFor[]={birds::Swan,birds::Mallard,birds::Greylag};
constexpr double beat[]={.98,1.74,1.33};
constexpr double sit[]={.025,.026,.031};

inline double loop(double source,double period){
    double phase=std::fmod(source,period);
    return phase<0.?phase+period:phase;
}

inline double oscillator(double seconds,double rate,double offset=0.){
    const double period=1./rate;
    return birds::turn*loop(loop(seconds,period)/period+offset,1.);
}

// Choose one stable member of the shared species' seed space. Age and sex
// must not change on a seasonal clock update, even when adult plumage does.
inline uint32_t appearanceSeed(Kind kind,uint32_t seed,Dress selected){
    auto role=modelFor[kind];
    for(unsigned i=0;i<128;++i){
        uint32_t key=seed+i*20483u;
        auto p=birds::appearance(role,key,selected.young?166:221);
        if(p.young==selected.young&&(selected.female<0||p.female==bool(selected.female)))return key;
    }
    return seed;
}

inline void swimmer(Mesh& mesh,Kind species,uint32_t seed,int detail,Axis water,double heading,double seconds,
                    unsigned ordinal,Dress chosen,Axis light,const Axis* camera=nullptr,bool exhibit=false){
    uint32_t key=appearanceSeed(species,seed,chosen);
    auto role=modelFor[species];
    const auto genes=birds::appearance(role,key,ordinal);
    double scale=birds::anatomy[role].span*chosen.growth*birds::physique(role,genes);
    const double strokeSeed=birds::unit(key+22u);
    const double driftSeed=birds::unit(key+49u);
    const double driftRate=species==Swan?.106:.167;
    const double phase=oscillator(seconds,beat[species],strokeSeed);
    const double drift=exhibit?phase+birds::turn*driftSeed:oscillator(seconds,driftRate,driftSeed);
    const double nod=exhibit?2.*phase:oscillator(seconds,beat[species]*.49,strokeSeed);
    const double glance=exhibit?drift:oscillator(seconds,driftRate*.93,driftSeed);
    double pitch=(species==Swan?.016:.027)*std::sin(nod)+.013*std::cos(drift);
    double roll=(species==Swan?.012:.022)*std::sin(phase+.6)+.008*std::sin(drift);
    double look=.18*std::sin(glance)+.08*birds::centred(key+62u);
    water.z+=scale*(sit[species]+.0043*std::sin(phase));
    const auto begin=mesh.size();
    const bool enamel=camera!=nullptr;
    if(camera)water=water-*camera;
    birds::Frame frame{water,heading,pitch,roll,scale};
    birds::Shape shape{mesh,frame,light};
    shape.enamel=enamel;
    birds::Gesture pose{phase,.065+.023*std::sin(drift),roll,pitch,1.,look,0.};
    birds::posed(shape,role,detail,pose,key,ordinal,light.z,birds::unit(key+29u));
    if(enamel)for(size_t i=begin;i<mesh.size();++i)mesh[i].kind=elements::closePlumeTag();
}

} // namespace activity::poolbirds
