#pragma once
#include "XCDomain.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

// Shared disk format and validation. A sports ground occupies its site
// throughout the week, independently of the activity schedule.
namespace activity::places {
enum Kind:uint8_t { Quarry=1, Mine, Stockyard, Depot, Football=10, Cricket, Rugby, Bowls, Tennis, Vapour=20, Process };
struct Site {
    float x,y,bearing,width,length;
    // A checked secondary pad or touchline. Their metre offsets avoid
    // narrowing the local frame at the largest Eastings and Northings.
    float offsetX,offsetY,auxA,auxB;
    uint32_t seed,first;
    uint16_t count;
    uint8_t kind,flags;
};
struct Point {float x,y,arc;};
static_assert(sizeof(Site)==48&&sizeof(Point)==12);
inline bool sport(uint8_t kind){return kind>=Football&&kind<=Tennis;}
inline bool emitter(uint8_t kind){return kind==Vapour||kind==Process;}
inline bool validSite(const Site& r){
    if(!gb::contains(r.x,r.y)||!std::isfinite(r.x+r.y+r.bearing+r.width+r.length+
                                      r.offsetX+r.offsetY+r.auxA+r.auxB)||
       std::abs(r.bearing)>3.15f||std::abs(r.offsetX)>221.f||std::abs(r.offsetY)>221.f||
       r.auxB< -3.15f||r.auxB>600.f||r.count>170||r.count==1)return false;
    if(emitter(r.kind))
        return !r.count&&r.width>=.5f&&r.width<=57.f&&r.length>=12.f&&r.length<=280.f&&
            r.flags<=15&&r.auxA>=0.f&&r.auxA<=1.7f&&r.auxB>=0.f&&r.auxB<34.f;
    if(sport(r.kind))
        return !r.count&&r.width>=5.f&&r.width<=180.f&&r.length>=15.f&&r.length<=190.f&&
            r.auxA>=0.f&&r.auxA<=18.f&&r.auxB<=3.15f&&r.flags<32;
    return r.kind>=Quarry&&r.kind<=Depot&&r.width>=4.f&&r.width<=20.f&&
        r.length>=.55f&&r.length<=1.7f&&std::abs(r.auxA)<=3.15f&&r.flags<16;
}

inline bool loadSites(const std::string& root,std::vector<Site>& out,std::vector<Point>& paths){
    std::ifstream f(root+"/Activity/Places.bin",std::ios::binary|std::ios::ate);
    if(!f)return false;
    const auto bytes=f.tellg();
    f.seekg(0);
    char sig[8];uint32_t count,pathCount;
    if(!f.read(sig,8)||std::memcmp(sig,"OSPLACE1",8)||
       !f.read(reinterpret_cast<char*>(&count),4)||!f.read(reinterpret_cast<char*>(&pathCount),4)||
       !count||count>100000||pathCount>1300000||
       bytes!=std::streamoff(16+uint64_t(count)*sizeof(Site)+uint64_t(pathCount)*sizeof(Point)))return false;
    std::vector<Site> loaded(count);
    std::vector<Point> routes(pathCount);
    if(!f.read(reinterpret_cast<char*>(loaded.data()),count*sizeof(Site)))return false;
    if(pathCount&&!f.read(reinterpret_cast<char*>(routes.data()),pathCount*sizeof(Point)))return false;
    for(const auto& r:loaded){
        if(!validSite(r)||uint64_t(r.first)+r.count>pathCount)return false;
        float prior=-1.f;
        for(uint16_t i=0;i<r.count;++i){
            const auto q=routes[r.first+i];
            if(!gb::contains(q.x,q.y)||!std::isfinite(q.arc)||q.arc<=prior||q.arc>425.f||
               (i==0&&q.arc!=0.f)||std::hypot(double(q.x-r.x),double(q.y-r.y))>1600.)return false;
            if(i){
                const auto p=routes[r.first+i-1];
                const double step=std::hypot(double(q.x-p.x),double(q.y-p.y));
                if(step>.05&&std::abs(step-(q.arc-prior))>2.2)return false;
            }
            prior=q.arc;
        }
    }
    out.swap(loaded);paths.swap(routes);
    return true;
}
} // namespace activity::places
