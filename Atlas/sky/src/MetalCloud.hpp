#pragma once
#import <Metal/Metal.h>
#include <simd/simd.h>
#include <cstdlib>
#include "DayFrame.hpp"
#include "Nimbus.hpp"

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
        struct Candidate:soaring::volume::Projected {
            Vec3 base, rise;
            float extentX,extentY;
            nimbus::Brush brush{};

            // Maximum signed distance to a tile plane. In world space the
            // support of each sheared ellipse is linear in height, so both
            // endpoints suffice, even when the eye is inside the envelope.
            // Pad the bounds of cloudflow::inside and rainChord outwards.
            bool outside(Vec3 n)const{
                using namespace soaring::volume;
                float at=dot3(n,base),dz=dot3(n,rise);
                float r=std::sqrt(sq(n.x*extentX)+sq(n.y*extentY));
                float guard=.5f*std::sqrt(dot3(n,n));
                if(at+std::max(-.09f*dz,1.115f*dz)+1.18f*r>=-guard)return false;
                if(shower.rate<=0.f)return true;
                float fall=shower.base*(n.x*shower.dx+n.y*shower.dy-n.z);
                return at+std::max(0.f,fall)+.82f*r< -guard;
            }
        };
        struct Span {uint32_t first, end, cellIndex;};
        std::vector<Candidate> visible;
        std::vector<Vec3> column,row;
        std::vector<Span> spans;
        std::vector<Cell> cells;
        std::vector<nimbus::Brush> brushes;
        std::vector<uint32_t> lists, cursor;
        void prepare(const ViewCam& cam,float aspect,const soaring::Field& field,
                     const soaring::volume::Library& bank,int width,int rows,const nimbus::Header* format=nullptr,bool clearHaze=false){
            using namespace soaring::volume;
            const uint32_t nx=(width+tile-1)/tile,ny=(rows+tile-1)/tile;
            const float tanV=cam.tanH/aspect;
            auto v=[](Vec3 a,float w){return simd_make_float4(a.x,a.y,a.z,w);};
            lens={v(cam.front,0),v(cam.right,cam.tanH),v(cam.up,tanV),
                  simd_make_float4(cam.sun.x,cam.sun.y,cam.sun.z,cam.sun.moving?1.f:0.f),
                  simd_make_float4(1.f/side,1.f/side,1.f/(high*variants),1.f/high),
                  simd_make_uint4(side,high,tile,nx),{}};
            visible.clear();
            for(const auto& source:field){
                nimbus::Placement shape(source,field);
                if(format)shape.temperTower();
                const auto& cloud=format?shape.c:source;
                Candidate p{};
                if(!p.setup(cam,cloud,bank,width,rows,tanV,clearHaze))continue;
                p.base={cloud.x-cam.eye.x,cloud.y-cam.eye.y,cloud.base-cam.eye.z};
                p.rise={cloud.shearX,cloud.shearY,cloud.depth};
                p.extentX=cloud.rx;p.extentY=cloud.ry;
                if(format&&p.shower.rate>0.f&&(cloud.rx!=source.rx||cloud.ry!=source.ry)){
                    // The wider silhouette conservatively encloses the
                    // original rain shaft. Keep rainChord in the physical
                    // coordinates used by the canopy, rainbow and probes.
                    p.flow.rx=source.rx;p.flow.ry=source.ry;
                    p.shower.x=-(p.base.x+p.base.z*source.rainDx)*1.25f/source.rx;
                    p.shower.y=-(p.base.y+p.base.z*source.rainDy)*1.25f/source.ry;
                }
                if(format)p.brush=shape.brush(*format,p);
                visible.push_back(p);
            }
            std::sort(visible.begin(),visible.end(),[](const auto& a,const auto& b){return a.range<b.range;});
            cells.clear();brushes.clear();
            const uint32_t count=nx*ny;
            lists.assign(count+1,0u);
            // Unnormalised inward planes at tile boundaries. Keep the
            // original pixel bounds and front-to-back ordering, including
            // equal-range cells. Never shrink the ray integration interval.
            column.resize(nx+1);row.resize(ny+1);spans.clear();
            for(uint32_t x=0;x<=nx;++x)
                column[x]=add(cam.right,scale(cam.front,(1.f-2.f*x*tile/width)*cam.tanH));
            for(uint32_t y=0;y<=ny;++y)
                row[y]=add(scale(cam.up,-1.f),scale(cam.front,(1.f-2.f*y*tile/rows)*tanV));
            for(const auto& q:visible){
                // Dry cells this faint cannot pass the kernel's coverage test.
                if(q.shower.rate<=0.f&&q.fade<.0005f)continue;
                uint32_t index=uint32_t(cells.size());
                auto start=spans.size();
                for(uint32_t y=q.top/tile;y<(q.bottom+tile-1)/tile;y++){
                    auto top=row[y],bottom=scale(row[y+1],-1.f);
                    if(q.outside(top)||q.outside(bottom))continue;
                    // Sums of inward planes also contain the tile. The
                    // diagonals trim a tilted bank on a steeply rolled view.
                    auto miss=[&](Vec3 side){
                        return q.outside(side)||q.outside(add(side,top))||q.outside(add(side,bottom));
                    };
                    uint32_t x0=q.left/tile,x1=(q.right+tile-1)/tile;
                    while(x0<x1&&miss(column[x0]))++x0;
                    while(x1>x0&&miss(scale(column[x1],-1.f)))--x1;
                    if(x0==x1)continue;
                    spans.push_back({x0+y*nx,x1+y*nx,index});
                    for(uint32_t x=x0;x<x1;x++)++lists[x+y*nx+1];
                }
                if(spans.size()==start)continue;
                if(format)brushes.push_back(q.brush);
                cells.push_back({v(q.origin,0),v(q.inv,q.range),
                    simd_make_float4(q.slopeX,q.slopeY,q.daylight,q.warm),
                    simd_make_float4(q.k,q.sunStep,q.haze,q.fade),
                    simd_make_uint4(q.left,q.right,q.top,q.bottom),q.flow,q.shower});
            }
            if(format){
                // An opaque front may end the ray only once every remaining
                // extended cell is behind it. The centre-sorted list and all
                // its tile subsequences share this conservative suffix bound.
                float lower=32000.f;
                for(auto it=cells.rbegin();it!=cells.rend();++it){
                    auto& q=*it;
                    float radius=1.f/std::min(q.invRange.x,q.invRange.y);
                    float spread=1.18f*radius+.62f*q.flow.depth*std::hypot(q.slope.x,q.slope.y);
                    float guard=std::hypot(spread,.62f*q.flow.depth);
                    if(q.shower.rate>0.f)guard+=q.shower.base*(1.f+std::hypot(q.shower.dx,q.shower.dy));
                    lower=std::min(lower,std::max(0.f,q.invRange.w-guard-.5f));
                    q.origin.w=lower;
                }
            }
            lists[0]=count+1;
            for(uint32_t i=1;i<=count;i++)lists[i]+=lists[i-1];
            cursor.assign(lists.begin(),lists.end()-1);
            lists.resize(lists[count]);
            for(auto span:spans)for(uint32_t i=span.first;i<span.end;++i)
                lists[cursor[i]++]=span.cellIndex;
            if(format&&brushes.empty())brushes.emplace_back();
            if(cells.empty())cells.emplace_back(); // valid binding, all tile lengths are zero
        }
    } frame;

    nimbus::Palette palette;
    bool attempted=false;
    id<MTLComputePipelineState> pipeline=nil,standard=nil;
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
        // Prepare both variants on initialisation so a detail change needs
        // no pipeline creation. The general kernel also supports Standard
        // if a device cannot build the optional specialised pipeline.
        standard=nil;
        @try {
            id<MTLFunction> fast=[lib newFunctionWithName:@"soaringStandard"];
            if(fast){
                auto state=[device newComputePipelineStateWithFunction:fast error:&error];
                if(state&&state.maxTotalThreadsPerThreadgroup>=128)standard=state;
            }
        } @catch(NSException *failure) {
            NSLog(@"Using general cloud kernel. %@",failure.reason);
        }
        @try {
            if(!palette.create(device,root,source))NSLog(@"No Nimbus palette. Using Open Sky 0.28.1 volumes.");
        } @catch(NSException *failure) {
            NSLog(@"Using Open Sky 0.28.1 volumes. %@",failure.reason);
        }
        return true;
    }

    simd_float4 pulse{};
    bool nimbus=true;
    bool detailed=false,clearHaze=false;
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
            bool useNimbus=nimbus&&palette.pipeline&&palette.paint&&rgba.pixelFormat==MTLPixelFormatRGBA16Float;
            frame.prepare(cam,aspect,cells,soaring::volume::library(),int(rgba.width),int(rgba.height),useNimbus?&palette.header:nullptr,clearHaze);
            // The portable reference still requests the compact 8-bit map.
            frame.lens.pulse=pulse;
            frame.lens.front.w=rgba.pixelFormat==MTLPixelFormatRGBA16Float?(detailed?2.f:1.f):0.f;
            // A regular retained-reference command buffer owns each copy
            // until completion. No reuse hazards when rendering ahead.
            id<MTLBuffer> data=[device newBufferWithBytes:frame.cells.data()
                length:sizeof(Cell)*frame.cells.size() options:MTLResourceStorageModeShared];
            id<MTLBuffer> index=[device newBufferWithBytes:frame.lists.data()
                length:sizeof(uint32_t)*frame.lists.size() options:MTLResourceStorageModeShared];
            id<MTLBuffer> brushes=nil;
            if(useNimbus)brushes=[device newBufferWithBytes:frame.brushes.data()
                length:sizeof(::nimbus::Brush)*frame.brushes.size() options:MTLResourceStorageModeShared];
            if(!data||!index||(useNimbus&&!brushes))return false;
            id<MTLTexture> raw=useNimbus?palette.ready(device,rgba):nil;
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
                bool useStandard=standard&&!detailed&&rgba.pixelFormat==MTLPixelFormatRGBA16Float;
                [encoder setComputePipelineState:(useNimbus?palette.pipeline:useStandard?standard:pipeline)];
                if(useNimbus){
                    [encoder setBuffer:brushes offset:0 atIndex:3];
                    [encoder setBuffer:palette.bounds offset:0 atIndex:4];
                    [encoder setTexture:palette.paint atIndex:3];
                    [encoder setTexture:palette.billows atIndex:4];
                }
                [encoder setBytes:&frame.lens length:sizeof(Lens) atIndex:0];
                [encoder setBuffer:data offset:0 atIndex:1];
                [encoder setBuffer:index offset:0 atIndex:2];
                [encoder setTexture:densities atIndex:0];
                [encoder setTexture:(raw?raw:rgba) atIndex:1];
                [encoder setTexture:depth atIndex:2];
                [encoder dispatchThreadgroups:MTLSizeMake((rgba.width+15)/16,(rgba.height+7)/8,1)
                        threadsPerThreadgroup:MTLSizeMake(16,8,1)];
                if(raw){
                    // Serial dispatches, with colour and range consumed
                    // before the render pass. Leave rainfall and depth intact.
                    [encoder memoryBarrierWithScope:MTLBarrierScopeTextures];
                    [encoder setComputePipelineState:palette.resolve];
                    [encoder setTexture:raw atIndex:0];
                    [encoder setTexture:rgba atIndex:1];
                    [encoder setTexture:depth atIndex:2];
                    [encoder dispatchThreadgroups:MTLSizeMake((rgba.width+15)/16,(rgba.height+7)/8,1)
                            threadsPerThreadgroup:MTLSizeMake(16,8,1)];
                }
            } @finally {
                [encoder endEncoding];
            }
            return true;
        } @catch(NSException *failure) {
            attempted=true;pipeline=nil;standard=nil;densities=nil;
            NSLog(@"Using portable volume pass. %@",failure.reason);
            return false;
        }
    }
};
