#pragma once
// Survey-derived horizon and incidence, independent of mesh LOD. North is
// increasing Y in every map below. The flight DEM and collision mesh stay
// untouched. All updates are encoded ahead of drawing on the flight queue.
struct TerrainLight {
    id<MTLComputePipelineState> pipeline=nil;
    id<MTLTexture> region=nil,home=nil,crest=nil;
    struct Patch {
        id<MTLTexture> light=nil;
        simd_float4 place={},sun={};
        bool valid=false;
    } area[2];

    float highest=0.f;
    id<MTLTexture> upload(id<MTLDevice> device,const Land& land,
                                 int x0,int y0,float pitch,int w,int h){
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Unorm
                    width:w height:h mipmapped:NO];
        desc.usage=MTLTextureUsageShaderRead;
        desc.storageMode=MTLStorageModeShared;
        auto map=[device newTextureWithDescriptor:desc];
        if(!map)return nil;
        // Centimetres, with headroom below MSL for low-lying land.
        constexpr int rows=64;
        std::vector<uint16_t> data(rows*w);
        for(int first=0;first<h;first+=rows){
            int n=std::min(h-first,rows);
            for(int j=0;j<n;++j)for(int i=0;i<w;++i){
                double z=land.height(x0+pitch*i,y0+pitch*(j+first));
                highest=std::max(highest,float(z));
                data[j*w+i]=uint16_t(std::clamp(100.*z+10000.5,0.,65535.));
            }
            [map replaceRegion:MTLRegionMake2D(0,first,w,n) mipmapLevel:0
                withBytes:data.data() bytesPerRow:sizeof(uint16_t)*w];
        }
        return map;
    }
    bool prepare(id<MTLDevice> device,id<MTLLibrary> lib,const Land& land){
        auto fn=[lib newFunctionWithName:@"terrainSunSweep"];
        if(!fn)return false;
        NSError* err=nil;
        pipeline=[device newComputePipelineStateWithFunction:fn error:&err];
        if(!pipeline){NSLog(@"Terrain lighting %@",err);return false;}
        highest=0.f;
        region=upload(device,land,-42000,-16000,20,5401,3021);
        home=upload(device,land,0,0,10,2401,901);
        crest=upload(device,land,10200,3300,2.5f,961,601);
        if(!region||!home||!crest)return false;
        for(int n=0;n<2;++n){
            int side=n?1024:768;
            auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
                    width:side height:side mipmapped:NO];
            d.storageMode=MTLStorageModePrivate;
            d.usage=MTLTextureUsageShaderRead|MTLTextureUsageShaderWrite;
            area[n].light=[device newTextureWithDescriptor:d];
            if(!area[n].light)return false;
        }
        return true;
    }
    void bake(const Scene& scene,id<MTLCommandBuffer> cmd){
        auto eye=scene.cam.eye;
        auto s=scene.cam.sun;
        simd_float4 sun={s.x,s.y,s.z,0.f};
        id<MTLComputeCommandEncoder> enc=nil;
        for(int i=0;i<2;i++){
            auto& patch=area[i];
            float pitch=i?20.f:5.f,snap=pitch*40.f;
            simd_float4 place={snap*floorf(eye.x/snap+.5f),snap*floorf(eye.y/snap+.5f),pitch,highest+1.f};
            if(patch.valid&&place.x==patch.place.x&&place.y==patch.place.y&&
               simd_length_squared(sun-patch.sun)<.00000064f)continue;
            if(!enc){
                enc=[cmd computeCommandEncoder];
                if(!enc)return;
                enc.label=@"South Downs terrain horizon";
                [enc setComputePipelineState:pipeline];
                [enc setTexture:region atIndex:0];
                [enc setTexture:home atIndex:1];
                [enc setTexture:crest atIndex:2];
            }
            simd_float4 params[]={place,sun};
            [enc setBytes:params length:sizeof(params) atIndex:0];
            [enc setTexture:patch.light atIndex:3];
            NSUInteger side=patch.light.width;
            [enc dispatchThreads:MTLSizeMake(side,side,1) threadsPerThreadgroup:MTLSizeMake(16,8,1)];
            patch.place=place;patch.sun=sun;patch.valid=true;
        }
        if(enc)[enc endEncoding];
    }
    void bind(id<MTLRenderCommandEncoder> enc){
        [enc setFragmentTexture:area[0].light atIndex:14];
        [enc setFragmentTexture:area[1].light atIndex:16];
    }
};
