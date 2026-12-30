#pragma once
#include "PlacesPeople.hpp"

namespace activity::places {
inline Kit spectatorKit(uint32_t seed,bool wet){
    const Colour outer=leisureCoats[seed%std::size(leisureCoats)];
    const Colour accent=leisureCoats[(seed>>7)%std::size(leisureCoats)];
    constexpr Colour trousers[]={{78,80,78},{67,76,92},{67,68,61},{98,86,68},{108,104,91},{85,85,74}};
    const auto cut=wet?Raincoat:(unit(seed+115u)>.43?CasualLayer:ClubKit);
    Kit k{outer,combine(outer,accent,.38),trousers[(seed>>9)%std::size(trousers)],{66,66,61},
          true,unit(seed+38u)>.75,false,false,cut};
    if(unit(seed+742u)>.85||wet)k.extras|=SoftHat;
    if(unit(seed+389u)>.79)k.extras|=Eyewear;
    if(unit(seed+655u)>.72)k.extras|=Collar;
    if(unit(seed+514u)>.88)k.extras|=ScoutPack;
    k.stature=float(.94+.11*unit(seed+462u));
    k.build=float(.90+.28*unit(seed+817u));
    return k;
}
inline Kit cricketKit(Uniform cut,uint32_t seed){
    Kit k{{228,224,209},{215,214,194},{219,216,201},{190,186,163},true,true,false,false,cut};
    if(cut==CricketHelmet||cut==CricketKeeper){
        k.pads=true;
        k.keeper=cut==CricketKeeper;
        k.trim=k.keeper?Colour{80,108,86}:Colour{49,66,79};
    }else{
        k.cap=(seed%5u)<3u;
        if((seed%6u)==0)k.extras|=Collar;
        if((seed%11u)==0)k.extras|=Eyewear;
    }
    return k;
}
inline Kit refereeKit(uint32_t seed,bool cricket){
    Kit use=cricket?Kit{{205,204,191},{230,225,207},{75,80,76},{74,71,65},true,true}
                   :Kit{{52,55,54},{212,206,140},{48,49,51},{54,59,57}};
    use.cut=MatchOfficial;
    if(cricket)use.extras|=SoftHat;
    if(seed%3u==1)use.extras|=Eyewear;
    return use;
}
inline Kit bowlsKit(uint32_t seed,bool away){
    Kit use=away?Kit{{71,110,123},{207,213,194},{209,206,192},{202,204,185},true,true}
                :Kit{{224,222,207},{159,167,145},{207,204,189},{203,201,185},true,true};
    use.cut=BowlsKnit;
    use.stature=float(.912+.132*unit(seed+165u));
    use.build=float(.90+.19*unit(seed+516u));
    if(seed%3u==1)use.extras|=Eyewear;
    return use;
}
inline Kit tennisKit(uint32_t seed,bool away){
    Kit use=away?Kit{{74,113,143},{202,220,212},{212,211,191},{215,214,205},false,true}
                :Kit{{218,213,194},{177,187,164},{93,119,137},{211,217,205},false,true};
    use.cut=TennisKit;
    use.cap=(seed%5u)!=0u;
    return use;
}
inline Kit highlandKit(Uniform type,uint32_t seed){
    constexpr Colour patterns[]={{54,90,88},{144,55,56},{68,78,106},{127,83,59},{66,88,67},{91,71,94}};
    constexpr Colour piping[]={{211,195,149},{208,194,153},{184,200,192},{175,153,127},{205,168,132},{189,194,195}};
    const int i=int((seed^(seed>>8))%std::size(patterns));
    Kit k{type==PipingUniform?Colour{52,63,75}:type==HeavyKilt?Colour{147,116,79}:patterns[i],
          piping[i],patterns[i],type==HeavyKilt?Colour{75,84,82}:Colour{213,215,202},false,false,false,false,type};
    k.build=type==HeavyKilt?1.16f:type==HighlandDance?.87f:1.03f;
    k.stature=type==HighlandDance?.946f:1.041f;
    return k;
}
inline Kit fellKit(uint32_t seed){
    auto k=homeKits[seed%std::size(homeKits)];
    k.cut=RaceVest;
    k.build=.91f;
    if(unit(seed+149u)>.68)k.extras|=ScoutPack;
    return k;
}
inline Kit volunteerKit(uint32_t seed){
    auto k=spectatorKit(seed,false);
    k.cut=VillageApron;
    k.trim=seed&1u?Colour{139,76,70}:Colour{90,127,101};
    k.extras|=Collar;
    return k;
}
inline Kit morrisKit(uint32_t seed){
    Kit k{{228,222,202},seed&1u?Colour{75,116,129}:Colour{154,63,59},
          {217,214,194},{218,211,190},false,false,false,false,MorrisWhite};
    if(seed%3u==1)k.extras|=SoftHat;
    return k;
}
inline Kit backholdKit(uint32_t seed){
    auto k=homeKits[seed%std::size(homeKits)];
    k.cut=LakelandBackhold;
    k.top=combine(k.top,{219,215,193},.48);
    k.stature=1.018f;
    k.extras|=FixedSize;
    k.build=1.14f;
    return k;
}
inline Kit tugKit(uint32_t seed,bool away){
    auto k=away?awayKits[1]:homeKits[0];
    k.cut=RugbyHoops;
    k.build=1.09f;
    k.extras|=FixedSize;
    if(seed%3u==1)k.cap=true;
    return k;
}

inline void foldingSeat(Shape& a,Colour fabric,int lod){
    const Colour pipe{102,111,108};
    const V runner{.232,0,0};
    const V rear{0,-.233,.459},front{0,.187,.438},baseR{0,-.231,.023},baseF{0,.215,.023};
    const auto head=rear+V{0,-.139,.444};
    for(double side:{-1.,1.}){
        const auto v=runner*side;
        a.beam(baseR+v,front+v,.017,.016,pipe,lod>1?7:5,true);
        a.beam(baseF+v,rear+v,.017,.017,pipe,lod>1?7:5,true);
        a.beam(rear+v,head+v,.015,.014,pipe,lod>1?7:5,true);
        if(lod)a.beam(rear+v+V{0,0,.208},front+v+V{0,-.069,.184},.022,.020,tone(pipe,.72),6,true);
    }
    a.face(rear-runner,rear+runner,front+runner,front-runner,fabric,vertical);
    a.face(rear-runner+vertical*.050,rear+runner+vertical*.050,head+runner,head-runner,
           tone(fabric,.94),{0,1,0});
    if(lod>1){
        const auto edge=runner*.91;
        a.beam(head-edge,head+edge,.013,.013,tone(fabric,.74),6,true);
        a.beam(front-edge,front+edge,.012,.012,tone(fabric,.71),6,true);
    }
}
} // namespace activity::places
