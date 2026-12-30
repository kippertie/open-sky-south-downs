#include "Convection.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include <chrono>
#include <algorithm>

// Deterministic fingerprints of physical data, never padding or addresses.
static uint64_t h=1469598103934665603ull;
template<class T>void mix(const T& v){
    unsigned char b[sizeof(T)];std::memcpy(b,&v,sizeof(T));
    for(auto c:b)h=(h^c)*1099511628211ull;
}
static void snapshot(const soaring::convection::World& s){
    h=1469598103934665603ull;
    mix(s.tick);mix(s.env.cap);mix(s.env.q);
    for(const auto& a:s.active){
        mix(a.id);mix(a.x);mix(a.y);mix(a.crestAt);mix(a.peak);mix(a.feed);mix(a.liquid);
        for(int k=0;k<=a.n;++k)mix(a.column[k]);
    }
    for(const auto& f:s.stores){mix(f.heat);mix(f.water);mix(f.mixedHeat);mix(f.roll);mix(f.sequence);}
    for(const auto& p:s.sites){mix(p.h);mix(p.H);mix(p.delay);mix(p.sequence);mix(p.supply);}
    for(float v:s.rolls.field)mix(v);
    printf("At %.0f s with %zu stores, %zu active, %zu clouds, state %016llx\n",
           s.tick,s.stores.size(),s.active.size(),s.cloudPool.size(),(unsigned long long)h);
    fflush(stdout);
}
int main(int argc,char** argv){
    assert(argc>1);
    Land land;assert(land.load(std::string(argv[1])+"/Downs.bin"));
    Weather w;w.day=soaring::Fair;w.speed=6.2;w.from=4.4;w.ordinal=198;
    auto& s=soaring::convection::localWorld();
    s.sync(w,land,0.,false);
    snapshot(s);auto noon=h;
    s.sync(w,land,60.,false);
    snapshot(s);auto us=h;
    s.sync(w,land,0.,false);
    snapshot(s);assert(noon==h);
    s.sync(w,land,60.,false);
    snapshot(s);assert(us==h);
}
