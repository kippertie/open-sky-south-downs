#pragma once
#import <Metal/Metal.h>
#include "HandRanges.hpp"

// The same opaque ranges drive both solar projections, the reflection
// texture and the eye. A range always includes both hands or neither.
struct AirframeDraw {
    id<MTLBuffer> indices=nil;
    size_t base=0;
    cockpit::HandRanges hands{};
    id<MTLBuffer> body=nil;
    void draw(id<MTLRenderCommandEncoder> en,size_t first,size_t end)const{
        auto triangles=[&](size_t limit){
            if(first<limit)[en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:first vertexCount:limit-first];
        };
        const auto& part=hands.exterior;
        size_t start=base+part.first;
        if(part.count && start<end && start+part.count>first){
            assert(body&&first<=start&&end>=start+part.count);
            triangles(start);
            [en drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:body.length/sizeof(uint32_t)
                    indexType:MTLIndexTypeUInt32 indexBuffer:body indexBufferOffset:0
                    instanceCount:1 baseVertex:NSInteger(start) baseInstance:0];
            first=start+part.count;
        }
        for(unsigned i=0;i<hands.used;i++){
            const auto& h=hands.spans[i];
            size_t start=base+h.first;
            if(start>=end)break;
            if(start+h.count<=first)continue;
            triangles(start);
            NSUInteger bytes=indices.length/2;
            [en drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:bytes/sizeof(uint16_t)
                   indexType:MTLIndexTypeUInt16 indexBuffer:indices indexBufferOffset:h.mirrored?bytes:0
                   instanceCount:1 baseVertex:NSInteger(start) baseInstance:0];
            first=start+h.count;
        }
        triangles(end);
    }
};
