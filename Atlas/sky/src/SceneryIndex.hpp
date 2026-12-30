#pragma once
#include "StaticMesh.hpp"
#include <cstring>

namespace sceneryPages {
// The source spans address non-indexed triangles. Keep those offsets and
// the primitive order, but let Metal reuse vertices across adjacent triangles.
// A collision in this bounded cache merely leaves a duplicate in the buffer.
inline size_t compact(StaticVertex* mesh,size_t count,uint32_t* indices){
    uint32_t recent[4096]={};
    size_t used=0;
    for(size_t i=0;i<count;++i){
        const StaticVertex v=mesh[i];
        uint32_t x,y,z;
        std::memcpy(&x,&v.position.x,4);
        std::memcpy(&y,&v.position.y,4);
        std::memcpy(&z,&v.position.z,4);
        auto& slot=recent[(x*73856093u ^ y*19349663u ^ z*83492791u ^ v.normal*2654435761u)>>20];
        if(!slot||std::memcmp(mesh+slot-1,&v,sizeof(v))!=0){
            mesh[used++]=v;
            slot=uint32_t(used);
        }
        indices[i]=slot-1;
    }
    return used;
}
// Retain every visibility tag before comparing packed vertices.
template<class Patches>
inline void encodePage(StaticVertex* mesh,const Vertex* vertices,const Patches& patches,size_t first,size_t count){
    for(size_t i=0;i<count;++i)mesh[i]=StaticVertex::encode(vertices[first+i]);
    for(const auto& patch:patches)if(patch.crestTargets){
        size_t start=patch.range.first;
        size_t l=std::max(first,start),r=std::min(first+count,start+patch.range.count);
        for(size_t i=l;i<r;i++){
            uint32_t code=patch.crestTargets->code(i-start);
            if(!code)continue;
            auto& vertex=mesh[i-first];
            vertex.normal|=code&0xffff0000u;
            vertex.r=uint8_t(code);vertex.b=uint8_t(code>>8);
        }
    }
    for(const auto& patch:patches)for(auto piece:{patch.range,patch.coarse,patch.distant}){
        if(!piece.band||!piece.count)continue;
        size_t l=std::max(first,size_t(piece.first)),r=std::min(first+count,size_t(piece.first+piece.count));
        for(size_t i=l;i<r;i++)mesh[i-first].kind|=piece.band<<4;
    }
}
}
