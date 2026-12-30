#pragma once
#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>
#import <QuartzCore/QuartzCore.h>
#include "Cut.hpp"
#include <memory>
#include <cstring>

namespace treelab {
using Texture=id<MTLTexture>;
using Pipeline=id<MTLRenderPipelineState>;
using Buffer=id<MTLBuffer>;
using Command=id<MTLCommandBuffer>;
constexpr MTLPixelFormat color=MTLPixelFormatBGRA8Unorm;
constexpr int samples=4;
inline float noise(float x,float y,int w,int h){
    int i=floorf(x),j=floorf(y);
    float a=smooth(x-i),b=smooth(y-j);
    auto v=[&](int u,int t){return float(hash((u&(w-1))+uint32_t(t&(h-1))*10241)>>8)/16777216.f;};
    return (1-a)*((1-b)*v(i,j)+b*v(i,j+1))+a*((1-b)*v(i+1,j)+b*v(i+1,j+1));
}
// Bucket immutable blade indices by position. Within each cell preserve
// the original rank, so drawing any prefix draws exactly the same set.
struct BladeGroup {
    struct Diamond {uint v[6];};
    struct Bin {V centre;uint begin,end;};
    static constexpr uint threshold=2048;
    static constexpr int width=3,volume=width*width*width;
    static_assert(sizeof(Diamond)==6*sizeof(uint));
    Buffer triangles;
    std::vector<Bin> bins;
    // Called once by the catalogue worker, before this specimen is published.
    void prepare(id<MTLDevice> dev,const std::vector<Facet>& blades){
        uint n=uint(blades.size());
        if(n<threshold)return;
        triangles=[dev newBufferWithLength:sizeof(Diamond)*n options:MTLResourceStorageModeShared];
        if(!triangles)return;
        V low=xyz(blades[0].centre),hi=low;
        for(auto& blade:blades){
            V p=xyz(blade.centre);
            low=simd_min(low,p);hi=simd_max(hi,p);
        }
        V step=float(width)/simd_max(V{.01f,.01f,.01f},hi-low);
        uint pos[volume]={};
        V sum[volume]={};
        std::vector<uint8_t> bin(n);
        for(uint i=0;i<n;i++){
            V c=xyz(blades[i].centre);
            V p=(c-low)*step;
            int k=min(width-1,int(p.x))+width*(min(width-1,int(p.y))+width*min(width-1,int(p.z)));
            pos[k]++;sum[k]+=c;bin[i]=uint8_t(k);
        }
        uint next=0;
        for(int b=0;b<volume;b++)if(pos[b]){
            uint len=pos[b];
            bins.push_back({sum[b]/float(len),next,next+len});
            pos[b]=next;next+=len;
        }
        auto out=static_cast<Diamond*>(triangles.contents);
        for(uint i=0;i<n;i++){
            uint j=4*i;
            out[pos[bin[i]]++]={{j,j+1,j+2,j+2,j+1,j+3}};
        }
    }
    struct Range {float distance;uint start,count;};
    using Order=std::array<Range,volume>;
    // Distances affect submission order only. No occlusion guess, thinning or fade.
    int select(V eye,uint requested,Order& order)const{
        int n=0;
        auto data=static_cast<const Diamond*>(triangles.contents);
        for(const auto& b:bins){
            auto start=data+b.begin;
            auto end=std::lower_bound(start,data+b.end,4*requested,[](const Diamond& a,uint id){return a.v[0]<id;});
            if(start!=end)order[n++]={simd_length_squared(eye-b.centre),b.begin,uint(end-start)};
        }
        std::sort(order.begin(),order.begin()+n,[](const Range& a,const Range& b){
            return a.distance<b.distance||(a.distance==b.distance&&a.start<b.start);
        });
        return n;
    }
    int draw(id<MTLRenderCommandEncoder> e,const Cut& cut,const Spray& s,uint i)const{
        auto& t=cut.placements[s.id.x];
        V eye=turn(xyz(cut.f.eye)-xyz(t.root),t.turn.x,-t.turn.y)/t.root.w;
        Order order;
        int n=select(eye,s.id.w,order);
        for(int j=0;j<n;j++){
            auto r=order[j];
            [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:6*r.count indexType:MTLIndexTypeUInt32
                indexBuffer:triangles indexBufferOffset:sizeof(Diamond)*r.start instanceCount:1 baseVertex:0 baseInstance:i];
        }
        return n;
    }
};
// Slot zero is the normal editable tree. Allocate additional templates
// only on first use, sharing pipelines, map and frame targets throughout.
struct Specimen {
    BladeGroup leaves;
    Template model;
    Cut cut;
    Buffer blades,stems,primary,base,organs,regions,coverageMap;
    Texture atlas,relief;
    double bakeGPU=0,loadMS=0;
};
struct Renderer : Specimen {
    id<MTLDevice> dev;
    id<MTLCommandQueue> queue;
    id<MTLLibrary> lib;
    id<MTLDepthStencilState> depth,readOnly;
    bool clearAir=false;
    Pipeline clearNear,clearFar,blueSpeck;
    Pipeline scaffold,pickScaffold,trunk,pickTrunk,grow,edges,canopy,distantCanopy,speck,pick;
    Texture grain;
    // Shared by stems, picking and small leaf sprays. Initialise on the
    // render thread after catalogue validation, before any worker request.
    Buffer diamonds;
    bool prepareDiamonds(uint count,size_t coverageBudget){
        // Reject implausible catalogue counts before allocating or shifting.
        size_t bytes=size_t(count)*sizeof(BladeGroup::Diamond);
        if(!count||coverageBudget>=(480ULL<<20)||bytes>dev.maxBufferLength||bytes>(480ULL<<20)-coverageBudget)return false;
        diamonds=[dev newBufferWithLength:sizeof(BladeGroup::Diamond)*count options:MTLResourceStorageModeShared];
        if(!diamonds)return false;
        auto out=static_cast<BladeGroup::Diamond*>(diamonds.contents);
        for(uint i=0;i<count;i++){
            uint j=4*i;
            out[i]={{j,j+1,j+2,j+2,j+1,j+3}};
        }
        return true;
    }
    Buffer indices[grids][3];
    Texture texture(int w,int h,MTLPixelFormat fmt=color,int samples=1,int layers=1,bool mip=false,
                    MTLStorageMode storage=MTLStorageModePrivate){
        MTLTextureDescriptor* d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:mip];
        if(layers>1)d.textureType=MTLTextureType2DArray;
        if(samples>1)d.textureType=MTLTextureType2DMultisample;
        d.sampleCount=samples;d.arrayLength=layers;d.storageMode=storage;
        d.usage=MTLTextureUsageRenderTarget|(samples>1?0:MTLTextureUsageShaderRead);
        auto output=[dev newTextureWithDescriptor:d];
        if(!output)NSLog(@"Failed to allocate %@",d);
        return output;
    }
    template<class T> Buffer upload(const std::vector<T>& data){
        if(data.empty())return nil;
        return [dev newBufferWithBytes:data.data() length:sizeof(T)*data.size() options:MTLResourceStorageModeShared];
    }
    // Small runs of visible instances used to allocate a new Metal object
    // per species and per draw. Each of the three completed flight slots
    // owns an independent upload page. Cached catalogue data never goes here.
    struct Slice {
        Buffer buffer=nil;
        NSUInteger offset=0;
        void bind(id<MTLRenderCommandEncoder> e,NSUInteger index)const{
            [e setVertexBuffer:buffer offset:offset atIndex:index];
        }
    };
    static constexpr NSUInteger pageSize=2u<<20;
    Buffer pages[3]={};
    int writable=-1;
    NSUInteger cursor=0;
    uint8_t* mapped=nullptr;
    void beginPlants(int slot){
        mapped=nullptr;writable=slot;cursor=0;
        if(slot<0||slot>=3)return;
        if(!pages[slot])pages[slot]=[dev newBufferWithLength:pageSize options:MTLResourceStorageModeShared];
        mapped=static_cast<uint8_t*>(pages[slot].contents);
    }
    template<class T> Slice stream(const std::vector<T>& data){
        if(data.empty())return {};
        auto n=sizeof(T)*data.size();
        // No slot, allocation failure or an exceptionally full view uses
        // command-buffer-retained storage, never another frame's page.
        if(!mapped||n>pageSize-cursor)return {upload(data),0};
        NSUInteger offset=cursor;
        std::memcpy(mapped+offset,data.data(),n);
        cursor=(offset+n+15u)&~NSUInteger(15);
        return {pages[writable],offset};
    }
    enum class Pass { solid,coverage,over,shadow,pick,crownBake,cover };
    Pipeline pipeline(NSString* vs,NSString* fs,Pass type=Pass::solid){
        bool shadowPass=type==Pass::shadow,picking=type==Pass::pick;
        MTLRenderPipelineDescriptor* d=[MTLRenderPipelineDescriptor new];
        d.vertexFunction=[lib newFunctionWithName:vs];d.fragmentFunction=[lib newFunctionWithName:fs];
        d.rasterSampleCount=shadowPass||picking||type==Pass::cover?1:samples;
        d.alphaToCoverageEnabled=type==Pass::coverage;
        d.depthAttachmentPixelFormat=shadowPass||type==Pass::cover?MTLPixelFormatInvalid:MTLPixelFormatDepth32Float;
        auto a=d.colorAttachments[0];
        // Pilot framebuffers keep the background opaque. Coverage and
        // premultiplied blending still use the shader's source alpha.
        a.writeMask=MTLColorWriteMaskRed|MTLColorWriteMaskGreen|MTLColorWriteMaskBlue;
        // Foliage shares the linear flight target. Catalogue atlases keep
        // their original byte layout and are decoded when shaded in flight.
        bool atlas=type==Pass::crownBake||type==Pass::cover;
        a.pixelFormat=shadowPass?MTLPixelFormatR8Unorm:picking?MTLPixelFormatRGBA32Float:atlas?color:MTLPixelFormatRGBA16Float;
        if(type==Pass::crownBake)d.colorAttachments[1].pixelFormat=MTLPixelFormatR8Unorm;
        if(type==Pass::over||type==Pass::cover){
            a.blendingEnabled=YES;
            a.sourceRGBBlendFactor=a.sourceAlphaBlendFactor=MTLBlendFactorOne;
            a.destinationRGBBlendFactor=a.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
        }
        if(shadowPass){
            a.blendingEnabled=YES;a.sourceRGBBlendFactor=MTLBlendFactorDestinationColor;
            a.destinationRGBBlendFactor=MTLBlendFactorZero;
        }
        NSError* error=nil;
        Pipeline p=[dev newRenderPipelineStateWithDescriptor:d error:&error];
        if(!p)NSLog(@"Pipeline %@ %@",vs,error);
        return p;
    }
    Renderer(id<MTLDevice> gpu,NSString* shader):dev(gpu){
        NSError* error=nil;
        queue=[dev newCommandQueue];
        NSString* text=shader;
        if(text)lib=[dev newLibraryWithSource:text options:nil error:&error];
        if(!lib){NSLog(@"TreeLab shader %@",error);return;}
        grow=pipeline(@"grow",@"detail");
        trunk=pipeline(@"trunk",@"projected");
        scaffold=pipeline(@"scaffold",@"projected");
        edges=pipeline(@"grow",@"edge",Pass::over);
        canopy=pipeline(@"crown",@"canopy",Pass::coverage);
        distantCanopy=pipeline(@"crown",@"distantCanopy",Pass::coverage);
        if(!distantCanopy)distantCanopy=canopy;
        clearNear=pipeline(@"crown",@"clearNear",Pass::coverage);
        clearFar=pipeline(@"crown",@"clearFar",Pass::coverage);
        if(!clearNear)clearNear=canopy;
        if(!clearFar)clearFar=distantCanopy;
        speck=pipeline(@"crown",@"speck",Pass::over);
        blueSpeck=pipeline(@"crown",@"blueSpeck",Pass::over);
        if(!blueSpeck)blueSpeck=speck;
        MTLDepthStencilDescriptor* d=[MTLDepthStencilDescriptor new];
        d.depthCompareFunction=MTLCompareFunctionGreater;d.depthWriteEnabled=YES;
        depth=[dev newDepthStencilStateWithDescriptor:d];d.depthWriteEnabled=NO;
        readOnly=[dev newDepthStencilStateWithDescriptor:d];
        for(int i=0;i<grids;i++)for(int j=0;j<3;j++)indices[i][j]=upload(gridIndex(i,j));
        if(queue&&depth&&readOnly)generateField();
    }
    void generateField(){
        constexpr int n=512;
        grain=texture(n,n,MTLPixelFormatRGBA8Unorm,1,1,true,MTLStorageModeShared);
        if(!grain)return;
        std::vector<uint8_t> bytes;
        Random rand{372};
        for(int j=0;j<n;j++)for(int i=0;i<n;i++){
            float x=float(i)/n,y=float(j)/n;
            float mix=0;
            for(int a=4;a<=128;a*=2)mix+=noise(x*a,y*a,a,a)*powf(4.f/a,.55f)*.35f;
            float raw=rand();
            float s=x+.043f*noise(x*8,y*4,8,4)+.009f*noise(x*64,y*16,64,16);
            float bark=noise(s*64,y*8,64,8)*.6f+noise(s*128,y*32,128,32)*.3f+.1f*raw;
            for(float a:{raw,smooth((bark-.12f)*1.32f),noise(s*256,y*32,256,32),mix})
                bytes.push_back(uint8_t(255*sat(a)));
        }
        [grain replaceRegion:MTLRegionMake2D(0,0,n,n) mipmapLevel:0 withBytes:bytes.data() bytesPerRow:n*4];
        auto cmd=[queue commandBuffer];auto blit=[cmd blitCommandEncoder];
        [blit generateMipmapsForTexture:grain];[blit endEncoding];[cmd commit];
    }
    void uniforms(id<MTLRenderCommandEncoder> e,const Frame& f){
        [e setVertexBytes:&f length:sizeof f atIndex:0];[e setFragmentBytes:&f length:sizeof f atIndex:0];
        [e setFragmentTexture:grain atIndex:0];
    }
    void compact(Specimen& spec,bool slot){
        // Keep only the connected trunk vertices for extra specimens.
        // Re-evaluate unrefined leaf/twig grids from the organ parameters
        // when visible, avoiding a permanent reference mesh per variety.
        if(slot){
            auto& t=spec.model;
            std::vector<BaseVertex> trunkVerts;
            for(uint id:t.primary){
                uint n=columns[int(t.organs[id].shape.x)]+1,start=t.begin[id];
                auto at=t.verts.begin()+start;
                t.begin[id]=uint(trunkVerts.size());
                trunkVerts.insert(trunkVerts.end(),at,at+2*n);
            }
            for(auto& index:t.primaryIndices){
                uint id=uint(t.verts[index].st.w);
                auto& v=t.verts[index];
                int n=columns[int(t.organs[id].shape.x)];
                index=t.begin[id]+uint(roundf(v.p.w*n))+(v.n.w>.5f?n+1:0);
            }
            std::fill(t.begin.begin(),t.begin.end(),~0u);
            spec.primary=upload(t.primaryIndices);spec.base=upload(trunkVerts);
        }
        auto release=[](auto& data){data.clear();data.shrink_to_fit();};
        release(spec.model.verts);release(spec.model.indices);release(spec.model.owners);
        release(spec.model.blades);release(spec.model.stems);
    }
    void drawGeometry(id<MTLRenderCommandEncoder> e,bool picking,Specimen& spec,const Slice& instances){
        auto& cut=spec.cut;
        if(cut.placements.empty())return;
        if(!cut.stats.geometry&&cut.trunks.empty()&&cut.sprays.empty())return;
        instances.bind(e,4);
        [e setDepthStencilState:depth];
        [e setVertexBuffer:spec.base offset:0 atIndex:1];[e setVertexBuffer:spec.organs offset:0 atIndex:2];
        for(int band=2;band>=0;band--)for(int k=0;k<grids;k++){
            auto& b=cut.batch[k][band];if(b.empty())continue;
            stream(b).bind(e,3);
            [e setRenderPipelineState:picking?pick:grow];
            Buffer grid=indices[k][band];
            auto draw=[&](size_t count){
                [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:grid.length/2 indexType:MTLIndexTypeUInt16
                    indexBuffer:grid indexBufferOffset:0 instanceCount:count];
                cut.stats.draws++;
            };
            draw(b.size());
            auto& lines=cut.overlay[band];
            if(!lines.empty()&&int(spec.model.organs[cut.aim.member].shape.x)==k&&!picking){
                stream(lines).bind(e,3);
                [e setDepthStencilState:readOnly];[e setRenderPipelineState:edges];
                [e setTriangleFillMode:MTLTriangleFillModeLines];[e setDepthBias:2 slopeScale:.7f clamp:0];
                draw(lines.size());
                [e setDepthBias:0 slopeScale:0 clamp:0];[e setTriangleFillMode:MTLTriangleFillModeFill];
                [e setDepthStencilState:depth];
            }
        }
        if(!cut.trunks.empty()){
            [e setRenderPipelineState:picking?pickTrunk:trunk];
            stream(cut.trunks).bind(e,3);
            [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:spec.model.primaryIndices.size()
                indexType:MTLIndexTypeUInt32 indexBuffer:spec.primary indexBufferOffset:0 instanceCount:cut.trunks.size()];
            cut.stats.draws++;
        }
        if(!cut.sprays.empty()){
            [e setRenderPipelineState:picking?pickScaffold:scaffold];
            stream(cut.sprays).bind(e,2);
            if(cut.resolved.empty())[e setVertexBuffer:diamonds offset:0 atIndex:3];
            else stream(cut.resolved).bind(e,3);
            for(uint i=0;i<cut.sprays.size();i++){
                auto& spray=cut.sprays[i];
                [e setVertexBuffer:spray.id.z?spec.stems:spec.blades offset:0 atIndex:1];
                if(!picking&&!cut.f.light.z&&cut.f.anim.y==4.f&&!spray.id.z&&
                        spec.leaves.triangles&&spray.id.w>=BladeGroup::threshold){
                    cut.stats.draws+=spec.leaves.draw(e,cut,spray,i);
                    continue;
                }
                [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:6*spray.id.w indexType:MTLIndexTypeUInt32
                    indexBuffer:diamonds indexBufferOffset:0 instanceCount:1 baseVertex:0 baseInstance:i];
                cut.stats.draws++;
            }
        }
    }
};
}
