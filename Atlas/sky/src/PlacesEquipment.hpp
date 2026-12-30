#pragma once
#include "PlacesPlant.hpp"

namespace activity::places::equipment {
inline V assemble(Shape& a,Model model,uint32_t seed,Motion m,Stock stock,int lod){
    const Finish f=finish(model,seed,stock);
    switch(model){
        case MiniExcavator: case CrawlerExcavator: case LongReach: case LoadingShovel:
        case WheeledExcavator: case ScrapHandler: return excavator(a,model,seed,m,stock,f,lod);
        case TrackedDozer: return bullDozer(a,seed,m,f,lod);
        case WheelLoader: return wheelLoader(a,seed,m,stock,f,lod);
        case ArticulatedDumper: case RigidHaulTruck: return dumpTruck(a,model,seed,m,stock,f,lod);
        case MotorGrader: return motorGrader(a,seed,m,f,lod);
        case SingleDrum: case TandemRoller: return compactor(a,model,seed,m,f,lod);
        case CompactForklift: case RoughTerrainForklift: return counterbalance(a,model,seed,m,stock,f,lod);
        case Telehandler: return telescoper(a,seed,m,stock,f,lod);
        case MobileCrane: case CrawlerCrane: return liftingCrane(a,model,seed,m,f,lod);
        case CrawlerDrill: return drill(a,seed,m,f,lod);
        case MobileCrusher: return mobileCrusher(a,seed,m,f,lod);
        case RadialConveyor: return radialBelt(a,seed,m,f,lod);
        case YardTractor: return yardTractor(a,seed,m,f,lod);
        case SkidSteer: return skidSteer(a,seed,m,f,lod);
        case TrackedCarrier: return trackCarrier(a,seed,m,stock,f,lod);
        case Backhoe: return backhoe(a,seed,m,f,lod);
        default: return a.basis.o;
    }
}
inline Stock naturalStock(Model m,uint32_t seed){
    if(m==CompactForklift||m==RoughTerrainForklift||m==Telehandler||m==YardTractor)return Pallets;
    if(m==ScrapHandler)return Scrap;
    constexpr Stock earth[]={Limestone,Granite,Slate,Sand,Mixed};
    return earth[(seed^(seed>>11))%std::size(earth)];
}
inline Motion exhibitMotion(Model kind,double u){
    const double f=cycle(u,1.);
    Motion m;
    m.phase=f;
    m.load=.87;
    m.steering=.22*std::sin(2.*pi*f);
    switch(kind){
        case ArticulatedDumper: case RigidHaulTruck:
            m.tipping=keypose(f,{0.,.0,.23,.67,.97,.98,.56,.11});
            m.travel=2.18*(1.-std::cos(2.*pi*f));
            break;
        case WheelLoader: case MotorGrader: case TandemRoller: case SingleDrum:
        case YardTractor: case SkidSteer:
            m.travel=1.91*(1.-std::cos(2.*pi*f));
            break;
        default:break;
    }
    return m;
}
inline double secondsPerCycle(Model kind){
    switch(kind){
        case MiniExcavator: case SkidSteer: case TrackedCarrier:return 16.2;
        case CrawlerExcavator: case WheelLoader: case WheeledExcavator: case Backhoe:return 23.5;
        case LoadingShovel: case LongReach: case ScrapHandler:return 31.;
        case MobileCrane: case CrawlerCrane:return 57.;
        case RadialConveyor:return 81.;
        case MobileCrusher:return 18.;
        case CrawlerDrill:return 34.;
        default:return 19.6;
    }
}
} // namespace activity::places::equipment
