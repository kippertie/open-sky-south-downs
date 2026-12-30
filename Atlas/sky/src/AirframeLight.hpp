#pragma once
#include "AirframeDraw.hpp"
// The rendered wing flex, control deflections, pilot and cockpit already
// share one eye-relative buffer. Reuse the opaque geometry from the sun.
struct AirframeLight {
    id<MTLRenderPipelineState> pipeline=nil;
    id<MTLTexture> map=nil,regular=nil,pilot=nil;
    static constexpr int edge=1024,nearEdge=2048;
    static id<MTLTexture> atlas(id<MTLDevice> d,int close){
        auto t=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                 width:edge+close height:close mipmapped:NO];
        t.storageMode=MTLStorageModePrivate;t.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
        return [d newTextureWithDescriptor:t];
    }
    bool prepare(id<MTLDevice> d,id<MTLLibrary> lib){
        auto p=[MTLRenderPipelineDescriptor new];
        p.vertexFunction=[lib newFunctionWithName:@"airframeSun"];
        p.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
        NSError* error=nil;
        pipeline=[d newRenderPipelineStateWithDescriptor:p error:&error];
        if(!pipeline){NSLog(@"Airframe light %@",error);return false;}
        // A small GPU can keep the original close view if allocation fails.
        regular=atlas(d,edge);pilot=atlas(d,nearEdge);
        map=regular;return map!=nil;
    }
    void bake(id<MTLCommandBuffer> cmd,id<MTLDepthStencilState> depth,Camera& cam,
              id<MTLBuffer> dynamic,size_t first,size_t end,bool cockpit=true,
              const AirframeDraw& faces={}){
        bool fine=cockpit && pilot!=nil;
        map=fine?pilot:regular;
        if(!dynamic||first>=end||cam.sun.z<.005f||cam.centre.z< -500.f)return;
        auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
        pass.depthAttachment.texture=map;
        pass.depthAttachment.loadAction=MTLLoadActionClear;pass.depthAttachment.clearDepth=0.;
        pass.depthAttachment.storeAction=MTLStoreActionStore;
        auto enc=[cmd renderCommandEncoderWithDescriptor:pass];
        if(!enc)return;
        enc.label=@"Airframe sun depth";
        [enc setRenderPipelineState:pipeline];[enc setDepthStencilState:depth];
        [enc setVertexBuffer:dynamic offset:0 atIndex:0];
        // The wide view retains wing and tail coverage. Reuse the geometry
        // at cockpit scale for close cameras, including out-of-view casters.
        float blend=std::clamp((26.f-simd_length(cam.airOrigin.xyz))*.1f,0.f,1.f);
        bool close=blend>0.f;
        for(int i=0;i<1+int(close);++i){
            cam.airOrigin.w=i?(fine?2.f:1.f):0.f;
            NSUInteger side=i&&fine?nearEdge:edge;
            [enc setViewport:MTLViewport{double(i*edge),0,double(side),double(side),0,1}];
            [enc setScissorRect:MTLScissorRect{NSUInteger(i*edge),0,side,side}];
            [enc setVertexBytes:&cam length:sizeof(cam) atIndex:1];
            faces.draw(enc,first,end);
        }
        [enc endEncoding];
        cam.airOrigin.w=blend*blend*(3.f-2.f*blend);
        cam.render.w=1.f;
    }
};
