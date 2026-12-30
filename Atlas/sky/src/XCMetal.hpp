#pragma once
#include "AtlasMetal.hpp"
// Fills happen on a worker in Photos::update. Upload each pair on the same
// command queue as the shaders that will use it, without modifying a slice
// still in use by an earlier frame.
struct XCTextures {
    xc::vista::Cache surface;
    id<MTLTexture> images=nil,rim=nil;
    simd_int2 cells[16]{};
    bool prepare(id<MTLDevice> d,id<MTLCommandQueue> q,const Scene& s){
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                     width:1208 height:1208 mipmapped:YES];
        desc.textureType=MTLTextureType2DArray;desc.arrayLength=32;desc.mipmapLevelCount=7;
        desc.storageMode=MTLStorageModePrivate;
        desc.usage=MTLTextureUsageShaderRead|MTLTextureUsagePixelFormatView;
        images=[d newTextureWithDescriptor:desc];
        rim=texture(d,q,s.photos.horizon,6);
        for(auto& c:cells)c=simd_int2{-100,-100};
        return images&&rim&&surface.prepare(d,q,s.photos.folder);
    }
    void update(const Scene& scene,id<MTLCommandBuffer> cmd){
        surface.update(scene,cmd);
        for(int k=0;k<16;++k){
            auto p=scene.photos.slots[k].get();
            if(!p||(cells[k].x==p->i&&cells[k].y==p->j))continue;
            id<MTLTexture> view=[images newTextureViewWithPixelFormat:images.pixelFormat
                textureType:MTLTextureType2DArray levels:NSMakeRange(0,images.mipmapLevelCount)
                slices:NSMakeRange(2*k,2)];
            constexpr int stride=4864,bytes=stride*1208;
            auto stage=[cmd.device newBufferWithLength:2*bytes options:MTLResourceStorageModeShared];
            if(!stage||!view)return;
            auto enc=[cmd blitCommandEncoder];if(!enc)return;
            for(int u=0;u<2;++u){
                auto& a=u?p->early:p->late;
                for(int j=0;j<1208;++j)
                    std::memcpy((uint8_t*)stage.contents+u*bytes+j*stride,a.pixels.data()+j*1208,1208*4);
                [enc copyFromBuffer:stage sourceOffset:u*bytes sourceBytesPerRow:stride sourceBytesPerImage:bytes
                   sourceSize:MTLSizeMake(1208,1208,1) toTexture:view destinationSlice:u destinationLevel:0
                   destinationOrigin:MTLOriginMake(0,0,0)];
            }
            [enc generateMipmapsForTexture:view];[enc endEncoding];
            cells[k]=simd_int2{p->i,p->j};
        }
    }
    void bind(id<MTLRenderCommandEncoder> en){
        surface.bind(en);
        [en setFragmentTexture:images atIndex:37];
        [en setFragmentTexture:rim atIndex:38];
        [en setFragmentBytes:cells length:sizeof(cells) atIndex:8];
    }
};
