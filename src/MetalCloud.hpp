#pragma once
#import <Metal/Metal.h>
#include <simd/simd.h>
#include <cstdlib>
#include "DayFrame.hpp"

// Optional acceleration for the portable volume pass. The shader library
// stays separate from the four base pipelines so this feature may fall back
// to software clouds without losing Metal terrain, cockpit or instruments.
struct MetalCloud {
    static constexpr uint32_t tile=16;
    struct Cell {
        simd_float4 origin;
        simd_float4 invRange;
        simd_float4 slope;         // xy shear, daylight, low-sun tint
        simd_float4 optics;        // extinction, sun step, haze, fade
        simd_uint4 bounds;         // [left,right) x [top,bottom)
        cloudflow::Motion flow;
        cloudflow::Shower shower;
    };
    struct Lens {
        simd_float4 front, right, up, sun, atlas;
        simd_uint4 layout;         // side, high, tile side, tile columns
        simd_float4 pulse;         // discharge relative to the eye and its strength
    };
    static_assert(sizeof(Cell)==192 && sizeof(Lens)==112,"Cloud.metal data layout");

    // Small screen-space lists in stable front-to-back order. Both paths
    // use the very same camera frustum, projected envelope and atlas index.
    struct Frame {
        Lens lens{};
        std::vector<soaring::volume::Projected> visible;
        std::vector<Cell> cells;
        std::vector<uint32_t> lists, cursor;
        void prepare(const ViewCam& cam,float aspect,const soaring::Field& field,
                     const soaring::volume::Library& bank,int width,int rows){
            using namespace soaring::volume;
            const uint32_t nx=(width+tile-1)/tile,ny=(rows+tile-1)/tile;
            const float tanV=cam.tanH/aspect;
            auto v=[](Vec3 a,float w){return simd_make_float4(a.x,a.y,a.z,w);};
            lens={v(cam.front,0),v(cam.right,cam.tanH),v(cam.up,tanV),
                  simd_make_float4(cam.sun.x,cam.sun.y,cam.sun.z,cam.sun.moving?1.f:0.f),
                  simd_make_float4(1.f/side,1.f/side,1.f/(high*variants),1.f/high),
                  simd_make_uint4(side,high,tile,nx),{}};
            visible.clear();
            for(const auto& cloud:field){
                Projected p{};
                if(p.setup(cam,cloud,bank,width,rows,tanV))visible.push_back(p);
            }
            std::sort(visible.begin(),visible.end(),[](const auto& a,const auto& b){return a.range<b.range;});
            cells.clear();
            const uint32_t count=nx*ny;
            lists.assign(count+1,0u);
            auto visit=[&](const Projected& q,auto fn){
                for(uint32_t y=q.top/tile;y<(q.bottom+tile-1)/tile;y++)
                    for(uint32_t x=q.left/tile;x<(q.right+tile-1)/tile;x++)fn(x+y*nx);
            };
            for(const auto& q:visible){
                cells.push_back({v(q.origin,0),v(q.inv,q.range),
                    simd_make_float4(q.slopeX,q.slopeY,q.daylight,q.warm),
                    simd_make_float4(q.k,q.sunStep,q.haze,q.fade),
                    simd_make_uint4(q.left,q.right,q.top,q.bottom),q.flow,q.shower});
                visit(q,[&](uint32_t i){++lists[i+1];});
            }
            lists[0]=count+1;
            for(uint32_t i=1;i<=count;i++)lists[i]+=lists[i-1];
            cursor.assign(lists.begin(),lists.end()-1);
            lists.resize(lists[count]);
            for(uint32_t j=0;j<visible.size();j++){
                visit(visible[j],[&](uint32_t i){lists[cursor[i]++]=j;});
            }
            if(cells.empty())cells.emplace_back(); // valid binding, all tile lengths are zero
        }
    } frame;

    bool attempted=false;
    id<MTLComputePipelineState> pipeline=nil;
    id<MTLTexture> densities=nil;

    bool create(id<MTLDevice> device,NSString* root=NSBundle.mainBundle.resourcePath){
        using namespace soaring::volume;
        attempted=true;
        if(!device.hasUnifiedMemory || std::getenv("DOWNS_CPU_CLOUDS"))return false;
        NSError *error=nil;
        NSString *file=[root stringByAppendingPathComponent:@"Cloud.metal"];
        NSString *source=[NSString stringWithContentsOfFile:file encoding:NSUTF8StringEncoding error:&error];
        NSString *header=[root stringByAppendingPathComponent:@"CloudFlow.h"];
        NSString *shared=[NSString stringWithContentsOfFile:header encoding:NSUTF8StringEncoding error:&error];
        if(source&&shared)source=[NSString stringWithFormat:@"%@\n%@",shared,source];
        id<MTLLibrary> lib=(source&&shared)?[device newLibraryWithSource:source options:nil error:&error]:nil;
        id<MTLFunction> kernel=[lib newFunctionWithName:@"soaringVolume"];
        id<MTLComputePipelineState> pipe=kernel?[device newComputePipelineStateWithFunction:kernel error:&error]:nil;
        if(!pipe||pipe.maxTotalThreadsPerThreadgroup<128){
            NSLog(@"Using portable volume pass. %@",error);
            return false;
        }
        MTLTextureDescriptor *desc=[MTLTextureDescriptor new];
        desc.textureType=MTLTextureType3D;
        desc.width=side;desc.height=side;desc.depth=high*variants;
        desc.storageMode=MTLStorageModeShared;
        desc.usage=MTLTextureUsageShaderRead;
        desc.pixelFormat=MTLPixelFormatRG16Float;
        id<MTLTexture> atlas=[device newTextureWithDescriptor:desc];
        if(!atlas)return false;
        // Billow and eddy amplitudes are bounded. Half precision keeps the
        // atlas compact, while integration and cloud depth use float32.
        struct RG { __fp16 billow,eddy; };
        static_assert(sizeof(RG)==4,"RG16Float stride");
        std::vector<RG> slab(plane*high);
        const auto& bank=library();
        for(int i=0;i<variants;i++){
            const auto& src=bank.bricks[i];
            for(size_t j=0;j<slab.size();j++){
                slab[j]={__fp16(src.data[j].billow),__fp16(src.data[j].eddy)};
            }
            [atlas replaceRegion:MTLRegionMake3D(0,0,high*i,side,side,high)
                     mipmapLevel:0 slice:0 withBytes:slab.data()
                     bytesPerRow:side*sizeof(RG) bytesPerImage:plane*sizeof(RG)];
        }
        densities=atlas;
        pipeline=pipe;
        return true;
    }

    simd_float4 pulse{};
    bool detailed=false;
    bool encode(id<MTLDevice> device,id<MTLCommandBuffer> cmd,const ViewCam& cam,float aspect,
                const soaring::Field& cells,id<MTLTexture> rgba,id<MTLTexture> depth
#ifdef DOWNS_FLIGHT_TEST
                ,id<MTLCounterSampleBuffer> samples=nil
#endif
                ){
        if(!cmd||!device||!rgba||!depth||rgba==depth||aspect<=0||cam.tanH<=0||
           rgba.width!=depth.width||rgba.height!=depth.height||
           (rgba.pixelFormat!=MTLPixelFormatRGBA8Unorm&&rgba.pixelFormat!=MTLPixelFormatRGBA16Float)||
           depth.pixelFormat!=MTLPixelFormatRGBA8Unorm||
           !(rgba.usage&MTLTextureUsageShaderWrite)||!(depth.usage&MTLTextureUsageShaderWrite))return false;
        @try {
            if(!attempted&&!create(device))return false;
            if(!pipeline||pipeline.device!=device)return false;
            frame.prepare(cam,aspect,cells,soaring::volume::library(),int(rgba.width),int(rgba.height));
            // The portable reference still requests the compact 8-bit map.
            frame.lens.pulse=pulse;
            frame.lens.front.w=rgba.pixelFormat==MTLPixelFormatRGBA16Float?(detailed?2.f:1.f):0.f;
            // A regular retained-reference command buffer owns each copy
            // until completion. No reuse hazards when rendering ahead.
            id<MTLBuffer> data=[device newBufferWithBytes:frame.cells.data()
                length:sizeof(Cell)*frame.cells.size() options:MTLResourceStorageModeShared];
            id<MTLBuffer> index=[device newBufferWithBytes:frame.lists.data()
                length:sizeof(uint32_t)*frame.lists.size() options:MTLResourceStorageModeShared];
            if(!data||!index)return false;
            id<MTLComputeCommandEncoder> encoder=nil;
#ifdef DOWNS_FLIGHT_TEST
            if(samples){
                auto pass=[MTLComputePassDescriptor computePassDescriptor];
                auto times=pass.sampleBufferAttachments[0];
                times.sampleBuffer=samples;
                times.startOfEncoderSampleIndex=0;
                times.endOfEncoderSampleIndex=1;
                encoder=[cmd computeCommandEncoderWithDescriptor:pass];
            }else
#endif
            encoder=[cmd computeCommandEncoder];
            if(!encoder)return false;
            @try {
                [encoder setComputePipelineState:pipeline];
                [encoder setBytes:&frame.lens length:sizeof(Lens) atIndex:0];
                [encoder setBuffer:data offset:0 atIndex:1];
                [encoder setBuffer:index offset:0 atIndex:2];
                [encoder setTexture:densities atIndex:0];
                [encoder setTexture:rgba atIndex:1];
                [encoder setTexture:depth atIndex:2];
                [encoder dispatchThreadgroups:MTLSizeMake((rgba.width+15)/16,(rgba.height+7)/8,1)
                        threadsPerThreadgroup:MTLSizeMake(16,8,1)];
            } @finally {
                [encoder endEncoding];
            }
            return true;
        } @catch(NSException *failure) {
            attempted=true;pipeline=nil;densities=nil;
            NSLog(@"Using portable volume pass. %@",failure.reason);
            return false;
        }
    }
};
