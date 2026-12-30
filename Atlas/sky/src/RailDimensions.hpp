#pragma once
#include "TrafficFlow.hpp"

// Vehicle length includes the working gap between bodies. The survey,
// steering and drawing code must agree on both length and bogie position.
namespace county::flow {
inline double stockScale(uint16_t flags){
    if(!(flags&32))return 1.;
    int gauge=(flags>>9)&7;
    return gauge==1?.482:gauge==2?.558:gauge==3?.672:gauge==5?1.042:gauge==6?1.095:1.;
}
namespace consist {
constexpr int modules=5;
constexpr double tramCab=6.61,tramDoor=7.72,tramMotor=3.71;
constexpr double tramPitch(int j){return j==2?tramMotor:j==1||j==3?tramDoor:tramCab;}
static_assert(2.*(tramCab+tramDoor)+tramMotor>32.369&&2.*(tramCab+tramDoor)+tramMotor<32.371);
constexpr double regional=23.23,electric=20.02,intercity=25.94;
constexpr double mainline=17.63,heritageCoach=18.10;
constexpr double goodsEngine=21.34;
inline int cargo(uint32_t id){
    unsigned n=toss(id+23)%11;
    return n<6?0:n<9?1:2;
}
constexpr double wagon(int type){return type==1?13.84:type==2?17.75:15.80;}
constexpr double suspension(Model m,int part,int category=0){
    switch(m){
    case Tram:return (part&1)?3.66:part==2?1.546:2.854;
    case Diesel:return 7.96;
    case EMU:return 7.03;
    case Express:return 8.77;
    case Freight:return !part?6.63:category==1?4.236:category==2?5.971:4.989;
    case Heritage:return part?6.338:5.838;
    default:return 7.;
    }
}
}
inline int cars(Model type,uint32_t id,uint16_t flags=0){
    if(type==Heritage&&(flags&32))return flags&128?2:3+int(id%4);
    switch(type){
        case Freight:return 8+int(id%9);
        case Express:return (id&1)?9:5;
        case Diesel:return 2+int(id%3);
        case EMU:return (id%7)<2?8:4;
        case Tram:return consist::modules;
        case Heritage:return 3+int(id%4);
        default:return 1;
    }
}
inline double gap(Model type,int j,uint16_t flags=0,uint32_t id=0){
    if(!j)return 0.;
    if(type==Heritage&&(flags&32))return (flags&128)?10.943:stockScale(flags)*(9.25+(j-1)*11.61);
    using namespace consist;
    switch(type){
        case Freight:return .5*goodsEngine+(j-.5)*wagon(cargo(id));
        case Diesel:return j*regional;
        case Express:return j*intercity;
        case Tram:{
            double offset=.5*(tramCab+tramPitch(j));
            for(int i=1;i<j;++i)offset+=tramPitch(i);
            return offset;
        }
        case Heritage:return mainline*.5+(j-.5)*heritageCoach;
        default:return j*electric;
    }
}
inline double railAxle(const Actor& actor,uint32_t id,int j){
    if(actor.model==Heritage&&(actor.flags&32)){
        bool engine=actor.push?j==1:j==0;
        return stockScale(actor.flags)*(engine?1.445:(actor.flags&128?5.38:3.84));
    }
    return consist::suspension(actor.model,j,actor.model==Freight?consist::cargo(id):0);
}
} // namespace county::flow
