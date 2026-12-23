#pragma once
#include "AirframeDraw.hpp"
// One linear-light projection of the opaque cabin, also covering parts outside
// the current view. Alpha distinguishes the opaque cabin from empty space.
struct CabinReflection {
    id<MTLRenderPipelineState> pipeline=nil;
    id<MTLTexture> map=nil,z=nil;
    bool prepare(id<MTLDevice> d,id<MTLLibrary> lib){
        auto p=[MTLRenderPipelineDescriptor new];
        p.vertexFunction=[lib newFunctionWithName:@"cabinVertex"];
        p.fragmentFunction=[lib newFunctionWithName:@"cabinColour"];
        p.colorAttachments[0].pixelFormat=MTLPixelFormatRGBA16Float;
        p.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
        NSError* error=nil;
        pipeline=[d newRenderPipelineStateWithDescriptor:p error:&error];
        if(!pipeline){NSLog(@"Cabin reflection %@",error);return false;}
        auto t=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:p.colorAttachments[0].pixelFormat width:608 height:704 mipmapped:NO];
        t.storageMode=MTLStorageModePrivate;t.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
        map=[d newTextureWithDescriptor:t];
        t.pixelFormat=MTLPixelFormatDepth32Float;t.usage=MTLTextureUsageRenderTarget;
        if([d supportsFamily:MTLGPUFamilyApple4])t.storageMode=MTLStorageModeMemoryless;
        z=[d newTextureWithDescriptor:t];
        return map&&z;
    }
    bool bake(id<MTLCommandBuffer> cmd,id<MTLDepthStencilState> depth,const Camera& cam,
              const simd_float4 (&frame)[6],id<MTLBuffer> vertices,size_t first,size_t end,
              id<MTLTexture> detail,id<MTLTexture> dials,id<MTLTexture> shadow,TerrainLight& hills,
              const AirframeDraw& faces={}){
        if(!vertices||first>=end)return false;
        auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
        auto out=pass.colorAttachments[0];out.texture=map;
        out.loadAction=MTLLoadActionClear;out.clearColor=MTLClearColorMake(0,0,0,0);
        out.storeAction=MTLStoreActionStore;
        pass.depthAttachment.texture=z;
        pass.depthAttachment.loadAction=MTLLoadActionClear;pass.depthAttachment.clearDepth=0.;
        pass.depthAttachment.storeAction=MTLStoreActionDontCare;
        auto en=[cmd renderCommandEncoderWithDescriptor:pass];
        if(!en)return false;
        en.label=@"Lit cockpit reflected in acrylic";
        [en setRenderPipelineState:pipeline];[en setDepthStencilState:depth];
        [en setVertexBuffer:vertices offset:0 atIndex:0];
        [en setVertexBytes:frame length:sizeof(frame) atIndex:3];
        [en setFragmentBytes:&cam length:sizeof(cam) atIndex:1];
        [en setFragmentTexture:detail atIndex:2];
        [en setFragmentTexture:dials atIndex:3];
        [en setFragmentTexture:shadow atIndex:15];
        hills.bind(en);
        faces.draw(en,first,end);
        [en endEncoding];
        return true;
    }
};
