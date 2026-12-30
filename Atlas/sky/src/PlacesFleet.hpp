#pragma once
#include "PlacesEquipment.hpp"
#include <cstring>
#include <fstream>

namespace activity::places {
struct FleetRole {
    uint32_t seed=0;
    uint8_t stock=equipment::Mixed,primary=equipment::CrawlerExcavator,secondary=255,hauler=255;
    uint8_t size=100,secondSize=100,haulSize=100,firstPoint=0,lastPoint=0,reserved=0;
    uint16_t padding=0;
};
static_assert(sizeof(FleetRole)==16);
class Fleet {
    std::vector<FleetRole> roles;
public:
    bool load(const std::string& root){
        std::ifstream in(root+"/Activity/PlacesFleet.bin",std::ios::binary|std::ios::ate);
        if(!in)return false;
        const auto bytes=in.tellg();
        in.seekg(0);
        char sig[8];uint32_t count;
        if(!in.read(sig,8)||std::memcmp(sig,"OSFLEET2",8)||
           !in.read(reinterpret_cast<char*>(&count),4)||!count||count>14000||
           bytes!=std::streamoff(12+uint64_t(count)*sizeof(FleetRole)))return false;
        std::vector<FleetRole> loaded(count);
        if(!in.read(reinterpret_cast<char*>(loaded.data()),count*sizeof(FleetRole)))return false;
        for(size_t i=0;i<loaded.size();++i){
            const auto& r=loaded[i];
            const bool haul=r.hauler==255||r.hauler==equipment::ArticulatedDumper||
                r.hauler==equipment::RigidHaulTruck||r.hauler==equipment::TrackedCarrier;
            if(r.stock>equipment::Pallets||r.primary>=equipment::machineCount||
               (r.secondary!=255&&r.secondary>=equipment::machineCount)||!haul||r.reserved||r.padding||
               r.lastPoint>169||r.firstPoint>r.lastPoint||
               (r.hauler!=255&&r.lastPoint==r.firstPoint)||
               r.size<56||r.secondSize<56||r.haulSize<56||r.size>117||r.secondSize>117||r.haulSize>117||
               (i&&r.seed<=loaded[i-1].seed))return false;
        }
        roles.swap(loaded);
        return true;
    }
    const FleetRole* find(uint32_t seed)const{
        const auto i=std::lower_bound(roles.begin(),roles.end(),seed,[](const FleetRole& a,uint32_t b){return a.seed<b;});
        return i!=roles.end()&&i->seed==seed?&*i:nullptr;
    }
};
inline FleetRole fallbackFleet(const Site& r){
    using namespace equipment;
    FleetRole a;
    a.seed=r.seed;
    const int k=int((r.seed^(r.seed>>11))%7u);
    if(r.kind==Quarry){
        constexpr Model main[]={CrawlerExcavator,TrackedDozer,CrawlerExcavator,WheelLoader,MiniExcavator,
                              WheeledExcavator,Backhoe};
        a.primary=(r.flags&8)?CrawlerExcavator:main[k];
        constexpr Model other[]={MobileCrusher,CrawlerDrill,MobileCrusher,MotorGrader,CrawlerDrill,
                                 WheelLoader,SingleDrum};
        a.secondary=other[k];
        a.stock=Limestone;
    }else if(r.kind==Mine){
        a.primary=WheelLoader;a.secondary=MobileCrusher;a.stock=Mixed;
    }else if(r.kind==Depot){
        a.primary=k%3==0?RoughTerrainForklift:CompactForklift;
        a.stock=Pallets;
    }else{
        constexpr Model main[]={WheelLoader,WheelLoader,SkidSteer,RoughTerrainForklift,
                               WheelLoader,Backhoe,Telehandler};
        a.primary=main[k];a.secondary=k%3==0?SingleDrum:WheelLoader;
        a.stock=a.primary==Telehandler||a.primary==RoughTerrainForklift?Pallets:Mixed;
    }
    if(!(r.flags&1))a.secondary=255;
    if(r.count>1)a.hauler=ArticulatedDumper;
    const uint8_t safe=r.width>9.0f&&r.count<=1?96:82;
    a.size=a.primary==Telehandler?std::min<uint8_t>(safe,78):safe;
    a.secondSize=r.count>1?77:89;
    a.haulSize=86;
    return a;
}

namespace equipment {
struct Contact {double axle,track;};
inline Contact baseOf(Model m){
    switch(m){
        case MiniExcavator:   return {1.18,1.06};
        case LoadingShovel:   return {4.62,3.50};
        case LongReach:       return {4.03,2.82};
        case CrawlerExcavator:return {3.584,2.38};
        case WheeledExcavator:return {2.76,2.02};
        case ScrapHandler:    return {2.82,2.36};
        case TrackedDozer:    return {3.026,2.418};
        case WheelLoader:     return {3.922,2.242};
        case ArticulatedDumper:return {5.848,2.255};
        case RigidHaulTruck:  return {4.215,3.365};
        case MotorGrader:     return {7.09,2.10};
        case SingleDrum:      return {2.926,1.654};
        case TandemRoller:    return {1.632,1.169};
        case CompactForklift:return {1.502,.878};
        case RoughTerrainForklift:return {2.119,1.587};
        case Telehandler:     return {3.38,1.98};
        case MobileCrane:     return {6.343,2.062};
        case CrawlerCrane:    return {5.575,4.478};
        case CrawlerDrill:    return {3.07,1.78};
        case MobileCrusher:   return {5.04,2.22};
        case RadialConveyor:  return {7.24,2.38};
        case YardTractor:     return {3.001,1.823};
        case SkidSteer:       return {1.389,1.38};
        case TrackedCarrier:  return {2.16,1.182};
        default:             return {2.389,1.872};
    }
}
inline bool drivesOnPad(Model m){
    return m==WheelLoader||m==SkidSteer||m==TandemRoller||m==SingleDrum||
           m==MotorGrader||m==YardTractor||m==CompactForklift||m==RoughTerrainForklift;
}
// Maximum reach over a cycle, in the same frame as the corresponding
// mesh. The fleet bake carries the same allowances when clipping routes.
inline constexpr std::array<double,machineCount> safeRadius{
    3.23,6.31,9.13,9.84,5.58,4.02,5.46,5.72,6.37,4.90,2.85,2.56,2.39,
    2.88,4.02,7.59,9.63,3.42,6.72,8.83,6.63,2.94,2.79,2.23,5.29
};

inline V place(Scene& s,Model model,V centre,double heading,double size,
               uint32_t seed,Stock stock,Motion m,int lod){
    const auto c=baseOf(model);
    auto frame=grounded(s,centre,heading,c.axle,c.track,size);
    if(model==RadialConveyor){
        // Its pivot is below the centre of the belt; the two supports
        // actually touch several metres apart instead of straddling zero.
        const double corrected=.25*size;
        frame.o.z+=floor(s,centre.x+corrected*std::sin(heading),centre.y+corrected*std::cos(heading))-
                   floor(s,centre.x,centre.y);
    }
    const V eye=vector(s.cam.eye);
    frame.o=frame.o-eye;
    const size_t first=s.moving.size();
    Shape a{s.moving,frame,light(s)};
    const auto tip=assemble(a,model,seed,m,stock,lod);
    for(size_t i=first;i<s.moving.size();++i)s.moving[i].kind=elements::localActorTag(s.moving[i].kind);
    return tip+eye;
}
} // namespace equipment
} // namespace activity::places
