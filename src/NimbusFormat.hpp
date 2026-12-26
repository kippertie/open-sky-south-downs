#pragma once
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <array>
// Local, generated artwork. The run-time reader does not use any bake-time
// random numbers. Each brick in the archive has an independent zlib checksum.
namespace nimbus {
constexpr uint32_t magic=0x53424d4e,format=2;
enum Family : int {Cumulus,Storm,Deck,Anvil,Scud,Tufts,Feather,Count};
constexpr int start[Count+1]={0,64,72,80,84,88,92,96};
inline Family family(int i){int k=0;while(k+1<Count&&i>=start[k+1])++k;return Family(k);}
struct Header {
    uint32_t tag=magic,version=format,side=96,rows=64;
    uint32_t count=start[Count],cols=8,lines=4,seed=29817;
    uint32_t depth()const{return rows*((count+cols*lines-1)/(cols*lines));}
    size_t size()const{return size_t(side)*side*rows;}
    bool valid()const{return tag==magic&&version==format&&count==start[Count]&&cols==8&&lines==4&&
        side%2==0&&rows%2==0&&side>=48&&side<=192&&rows>=24&&rows<=160&&size()*count<=180000000u;}
};
static_assert(sizeof(Header)==32);
struct Ink {uint8_t extinction,sky,east,north;};
static_assert(sizeof(Ink)==4);
constexpr float sideExtent=2.36f, bottom=-.1f, thick=1.22f;
// A conservative convex enclosure of the nonempty trilinear footprints.
// Normals are shared with Nimbus.metal. Store each four together for SIMD.
struct Hull {
    float lo[12],hi[12];
};
static_assert(sizeof(Hull)==96);
inline uint32_t hash(uint32_t x) {
    x^=x>>16;x*=0x7feb352dU;x^=x>>15;x*=0x846ca68bU;x^=x>>16;
    return x;
}
inline float unif(uint32_t x){return float(hash(x)>>8)*(1.f/16777216.f);}
}

namespace nimbus {
constexpr int detailSize=128;
}
