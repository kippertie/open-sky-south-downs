#pragma once
// Render only surveyed or building-aligned strips. Stonework and borders
// are oriented by each property, with sub-metre coverage along their edges.
// The terrain samples the map at its own world position, so no extra mesh
// can float, occlude a car or fight with the underlying terrain.
struct GardenBake {
    using F=simd_float4;
    id<MTLRenderPipelineState> pipeline=nil;
    id<MTLTexture> colour=nil,profile=nil;
    F area={};
    bool empty=false;
    bool prepare(id<MTLDevice> device,id<MTLLibrary> lib){
        auto p=[MTLRenderPipelineDescriptor new];
        p.vertexFunction=[lib newFunctionWithName:@"propertyVertex"];
        p.fragmentFunction=[lib newFunctionWithName:@"propertyColour"];
        if(!p.vertexFunction||!p.fragmentFunction)return false;
        auto a=p.colorAttachments[0];
        a.pixelFormat=MTLPixelFormatRGBA8Unorm;
        a.blendingEnabled=YES;
        a.sourceRGBBlendFactor=a.sourceAlphaBlendFactor=MTLBlendFactorOne;
        a.destinationRGBBlendFactor=a.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
        // A second target records material weights and height in the
        // same pass. The topmost plot owns its local profile.
        p.colorAttachments[1].pixelFormat=MTLPixelFormatRGBA8Unorm;
        NSError *err=nil;
        pipeline=[device newRenderPipelineStateWithDescriptor:p error:&err];
        if(!pipeline){NSLog(@"Garden tile %@",err);return false;}
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:a.pixelFormat
                    width:2048 height:2048 mipmapped:YES];
        desc.mipmapLevelCount=5;
        desc.storageMode=MTLStorageModePrivate;
        desc.usage=MTLTextureUsageShaderRead|MTLTextureUsageRenderTarget;
        colour=[device newTextureWithDescriptor:desc];
        profile=[device newTextureWithDescriptor:desc];
        return colour!=nil&&profile!=nil;
    }
    void bake(const Scene& scene,id<MTLCommandBuffer> cmd,const chanctonbury::Tiles& tiles){
        const auto& eye=scene.cam.eye;
        float x=roundf(eye.x/80.f)*80.f,y=roundf(eye.y/80.f)*80.f;
        if((empty||area.z>0.f)&&x==area.x&&y==area.y)return;
        F next={x,y,1.f/640.f,640.f/2048.f};
        std::vector<Scene::Plot> nearby;
        for(const auto& t:scene.plots){
            float margin=320.f+.5f*(t.length+t.width);
            if(fabsf(t.x-x)<margin&&fabsf(t.y-y)<margin)nearby.push_back(t);
        }
        // The receiving shader checks area.z. Cache empty regions too,
        // so no stale garden is sampled and no blank atlas needs clearing.
        empty=nearby.empty();
        if(empty){area={x,y,0.f,0.f};return;}
        // Grass before drives and patios. Input order is stable across
        // recentering, even along shared boundaries of two small gardens.
        std::stable_sort(nearby.begin(),nearby.end(),[](const auto& a,const auto& b){return a.kind<b.kind;});
        static_assert(sizeof(Scene::Plot)==32);
        auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
        auto a=pass.colorAttachments[0];
        a.texture=colour;
        a.clearColor=MTLClearColorMake(0,0,0,0);
        a.loadAction=MTLLoadActionClear;a.storeAction=MTLStoreActionStore;
        auto b=pass.colorAttachments[1];
        b.texture=profile;
        b.clearColor=MTLClearColorMake(0,0,0,0);
        b.loadAction=MTLLoadActionClear;b.storeAction=MTLStoreActionStore;
        auto enc=[cmd renderCommandEncoderWithDescriptor:pass];
        enc.label=@"Garden plots, driveways and paved edges";
        bool ok=enc!=nil;
        if(!nearby.empty()){
            auto plots=[colour.device newBufferWithBytes:nearby.data() length:sizeof(Scene::Plot)*nearby.size()
                options:MTLResourceStorageModeShared];
            if(plots){
                [enc setRenderPipelineState:pipeline];
                [enc setVertexBytes:&next length:sizeof(next) atIndex:0];
                [enc setVertexBuffer:plots offset:0 atIndex:1];
                [enc setFragmentTexture:tiles.gardens atIndex:0];
                [enc setFragmentTexture:tiles.backGarden atIndex:1];
                [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:nearby.size()];
            }else ok=false;
        }
        [enc endEncoding];
        auto blit=[cmd blitCommandEncoder];
        [blit generateMipmapsForTexture:colour];[blit generateMipmapsForTexture:profile];[blit endEncoding];
        area=ok&&blit?next:F{};
    }
    void bind(id<MTLRenderCommandEncoder> enc){
        [enc setFragmentTexture:profile atIndex:17];
        [enc setFragmentTexture:colour atIndex:30];
        [enc setFragmentBytes:&area length:sizeof(area) atIndex:3];
    }
};
