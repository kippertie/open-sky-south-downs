#pragma once
#include "Mesh.hpp"
#include <cstdint>
#include <cmath>

namespace trailfit {
enum Role:uint8_t { Auto, Summer, Rambler, Expedition, RainShell, Summit, Poles, DogWalk, Runner, Junior, HillHike };
enum Headwear:uint8_t { Uncovered, WalkingCap, BucketHat, WoolHat, ShellHood, Headband };
enum Pack:uint8_t { None, DayPack, HillPack, ExpeditionPack, HydrationVest };
struct Outfit {
    Role role;
    Headwear hat;
    Pack pack;
    Vec3 jacket,trousers,trim,bag,buckle,boots;
    float build,stature;
    bool shorts,shortSleeve,gloves,poles,hood,mat,bottle,waxed;
};
inline uint32_t scramble(uint32_t k){
    k^=k>>16;k*=0x7feb352du;k^=k>>15;k*=0x846ca68bu;k^=k>>16;return k;
}
inline double uniform(uint32_t k){return double(scramble(k)>>8)/16777216.;}
inline Vec3 mix(Vec3 a,Vec3 b,double u){
    return {float(a.x+(b.x-a.x)*u),float(a.y+(b.y-a.y)*u),float(a.z+(b.z-a.z)*u)};
}
// CountyTraffic can specify a role for a party member without changing
// the Life::trail interface. Existing costumes continue to be plain seeds.
inline int withRole(int costume,Role role){return (costume&0x00ffffff)|(int(role)<<24);}
inline constexpr uint16_t runnerFlag=0x4000;
inline Role requested(int costume){
    auto k=unsigned(costume)>>24;
    return k<=HillHike?Role(k):Auto;
}
inline uint32_t seedOf(int costume){return unsigned(costume)&0x00ffffffu;}
inline bool warmMonth(int ordinal){return ordinal>=120&&ordinal<=255;}
inline bool winterMonth(int ordinal){return ordinal&& (ordinal<=79||ordinal>=304);}
inline Role chooseRole(uint32_t seed,double speed,int ordinal,double moisture){
    if(speed>=2.05)return Runner;
    const double k=uniform(seed+1775u);
    if(winterMonth(ordinal))return k<.46?Summit:k<.70?RainShell:k<.82?Poles:Expedition;
    if(moisture>.00108&&k<.63)return RainShell;
    if(k<.115)return Expedition;
    if(k<.247)return Poles;
    if(k<.403)return DogWalk;
    if(k<.53&&warmMonth(ordinal))return Summer;
    if(k>.875&&!warmMonth(ordinal))return Summit;
    return Rambler;
}
// Unscaled half breadths in metres. Keep breadth across the outside
// of the deltoids independent from the arc of the sleeve. The arm
// rotates from inside that envelope. A coat fills out the shoulder and
// waist, while a junior has smaller shoulders relative to the head.
// Stature is applied once by the actor's coordinate frame.
struct Figure {
    float pivot,cap,rib,waist,pelvis,depth,arm,leg,head;
};
inline Figure proportions(const Outfit& o,uint32_t seed){
    const bool young=o.role==Junior,runner=o.role==Runner;
    const float frame=float(uniform(seed+13117u)*2.-1.);
    const float hip=float(uniform(seed+31239u)*2.-1.);
    const float build=o.build-1.f;
    const float cloth=o.shortSleeve?0.f:o.role==Summit||o.waxed?1.f:.69f;
    const float cap=(runner?.052f:.055f)+.009f*cloth+.016f*build;
    const float span=(young?.202f:runner?.209f:.216f)+frame*(young?.006f:.011f)+
                     .049f*build+.015f*cloth;
    const float rib=(young?.149f:runner?.155f:.159f)+.008f*frame+.091f*build+.012f*cloth;
    const float waist=(young?.136f:runner?.139f:.146f)+.134f*build+.012f*cloth-.005f*hip;
    const float pelvis=(young?.158f:.174f)+.008f*hip+.090f*build;
    const float depth=(runner?.104f:.113f)+.099f*build+.008f*cloth;
    return {span-cap,cap,rib,waist,pelvis,depth,
            1.f+.58f*build+.024f*frame,1.f+.59f*build+.031f*hip,young?1.086f:1.f};
}
inline constexpr Vec3 walkingCoats[]={{.188f,.331f,.406f},{.451f,.224f,.183f},{.392f,.441f,.305f},
        {.471f,.422f,.313f},{.346f,.204f,.286f},{.353f,.435f,.417f},{.586f,.539f,.451f},
        {.118f,.366f,.337f},{.226f,.254f,.367f},{.503f,.354f,.202f},{.472f,.478f,.464f},
        {.514f,.279f,.358f},{.303f,.432f,.516f},{.171f,.242f,.294f}};
inline unsigned coatId(uint32_t seed){return scramble(seed+512u)%std::size(walkingCoats);}
// Reproduce earlier members from the party ID alone. Excluding a member
// from the field of view cannot change someone else's seed or stride.
inline int partyCostume(uint32_t id,int person){
    const auto base=[&](int i){return scramble(id+0x95e31u*i)%32767u;};
    if(person<=0||person>=8)return int(base(person));
    Vec3 previous[8];
    previous[0]=walkingCoats[coatId(base(0))];
    for(int i=1;i<=person;++i){
        const uint32_t key=base(i);
        uint32_t best=key;
        float separation=-1.f;
        for(unsigned t=0;t<12;t++){
            const auto seed=t?scramble(key+0x19315u*t)%32767u:key;
            auto c=walkingCoats[coatId(seed)];
            float gap=1.f;
            for(int j=0;j<i;j++){
                const Vec3 d{c.x-previous[j].x,c.y-previous[j].y,c.z-previous[j].z};
                gap=std::min(gap,d.x*d.x+d.y*d.y+d.z*d.z);
            }
            if(gap>separation){best=seed;separation=gap;}
            if(separation>.0141f)break;
        }
        if(i==person)return int(best);
        previous[i]=walkingCoats[coatId(best)];
    }
    return int(base(person));
}
inline Outfit wardrobe(uint32_t seed,Role role){
    constexpr auto& colours=walkingCoats;
    constexpr Vec3 trail[]={{.306f,.295f,.257f},{.257f,.302f,.335f},{.183f,.202f,.221f},
        {.365f,.371f,.319f},{.397f,.343f,.259f},{.238f,.256f,.255f},{.331f,.294f,.301f}};
    constexpr Vec3 pockets[]={{.183f,.253f,.278f},{.378f,.261f,.201f},{.278f,.315f,.241f},
        {.237f,.246f,.333f},{.395f,.291f,.386f},{.589f,.434f,.266f},{.342f,.339f,.308f}};
    const double r=uniform(seed+1177u), k=uniform(seed+874u), day=uniform(seed+620u);
    auto coat=colours[coatId(seed)];
    auto trousers=trail[scramble(seed+19u)%std::size(trail)];
    const auto bag=pockets[scramble(seed+99561u)%std::size(pockets)];
    Vec3 trim=mix(coat,colours[scramble(seed+7619u)%std::size(colours)],.40+.36*k);
    const Vec3 buckle=mix({.138f,.147f,.151f},{.488f,.469f,.411f},.10+.25*day);
    const Vec3 boots=mix({.124f,.131f,.133f},{.413f,.347f,.270f},.10+.65*uniform(seed+9177u));
    Outfit model{role,Uncovered,None,coat,trousers,trim,bag,buckle,boots,
                 float(.91+.19*uniform(seed+517u)),float(.955+.12*uniform(seed+7119u)),false,false,
                 false,false,false,false,false,false};
    switch(role){
        case Summer:
            model.hat=r<.55?WalkingCap:r<.81?BucketHat:Uncovered;
            model.pack=k<.64?DayPack:None;
            model.shorts=r<.85;model.shortSleeve=true;model.bottle=k>.30;
            break;
        case Expedition:
            model.hat=r>.61?BucketHat:WalkingCap;
            model.pack=ExpeditionPack;model.mat=k>.51;model.bottle=true;
            model.poles=day>.37;model.build*=1.03f;
            break;
        case RainShell:
            model.hat=r<.74?ShellHood:BucketHat;model.pack=k>.31?HillPack:None;
            model.hood=true;model.gloves=day>.71;model.poles=k>.79;
            model.bag=mix(model.bag,model.trim,.57);
            break;
        case Summit:
            model.hat=r<.86?WoolHat:ShellHood;model.pack=day<.83?HillPack:DayPack;
            model.gloves=k>.34;model.poles=day>.49;model.hood=true;model.build*=1.05f;
            model.trousers=mix(model.trousers,{.186f,.194f,.201f},.38);
            break;
        case Poles:
            model.hat=r<.47?WalkingCap:r<.76?WoolHat:BucketHat;model.pack=HillPack;
            model.poles=true;model.bottle=true;model.gloves=k<.26;
            break;
        case HillHike:
            model.hat=r<.55?WalkingCap:r<.78?BucketHat:WoolHat;model.pack=HillPack;
            model.bottle=k<.78;model.hood=day>.62;
            break;
        case DogWalk:
            model.hat=r<.30?WoolHat:r<.53?WalkingCap:Uncovered;
            model.pack=k>.72?DayPack:None;model.waxed=day>.36;
            if(model.waxed)model.jacket=mix(model.jacket,{.238f,.290f,.204f},.61);
            break;
        case Runner:{
            constexpr Vec3 bibs[]={{.605f,.313f,.191f},{.172f,.395f,.408f},{.457f,.493f,.214f},
                                   {.534f,.252f,.270f},{.326f,.337f,.462f},{.534f,.488f,.342f}};
            model.jacket=bibs[scramble(seed+991u)%std::size(bibs)];
            model.trim=mix(model.jacket,{.184f,.211f,.254f},.52);
            model.hat=r<.30?Headband:r<.43?WalkingCap:Uncovered;
            model.pack=day>.57?HydrationVest:None;model.shortSleeve=true;model.shorts=k>.145;
            model.build*=.96f;model.bottle=model.pack!=None;
            break;
        }
        case Junior:
            model.stature=float(.745+.105*day);model.build=.94f;
            model.hat=r<.48?WalkingCap:r<.70?WoolHat:Uncovered;
            model.pack=k>.43?DayPack:None;model.shortSleeve=day>.63;model.shorts=day>.51;
            model.jacket=mix(model.jacket,trim,.35);
            break;
        default:
            model.hat=r<.28?WalkingCap:r<.43?BucketHat:r<.62?WoolHat:Uncovered;
            model.pack=k<.52?DayPack:k<.78?HillPack:None;
            model.shortSleeve=day>.88;model.bottle=k>.12&&k<.48;
            break;
    }
    return model;
}
} // namespace trailfit
