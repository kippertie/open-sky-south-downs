#pragma once
#import <Metal/Metal.h>
#include "StationIndex.hpp"

struct StationDraw {
    id<MTLBuffer> indices;
    const station::Index& table;
    template<class Emit>
    void draw(id<MTLRenderCommandEncoder> en,size_t first,size_t end,Emit plain)const{
        table.draw(first,end,plain,[&](const station::Span& part){
            assert(indices && (part.order.offset+part.order.count)*sizeof(uint16_t)<=indices.length);
            [en drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:part.order.count
                indexType:MTLIndexTypeUInt16 indexBuffer:indices
                indexBufferOffset:part.order.offset*sizeof(uint16_t)
                instanceCount:1 baseVertex:NSInteger(part.first) baseInstance:0];
        });
    }
};
