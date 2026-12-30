#pragma once
#include "NimbusFormat.hpp"
#include "CloudVolume.hpp"
#include <simd/simd.h>
#include <zlib.h>
#include <fstream>

namespace nimbus {
// The placement belongs entirely to the renderer. The same weather, lift,
// rain, sun and terrain-shadow field are used by both display choices.
struct Brush {
    simd_float4 offset;  // texture coordinates of local origin, extinction gain
    simd_float4 scale;   // local units to normalized texture, tile class
    simd_float4 axes;    // rotate desheared coordinates, local sun projection
    simd_float4 stride;  // xyz texels per local unit, life-cycle erosion
    simd_float4 phase;   // continuously advect the fine turbulent surface
    simd_float4 detail;  // horizontal & vertical repeats, tilt, vertical light
    simd_float4 heads[3]; // independent centres and local turnover in brick coordinates
};
static_assert(sizeof(Brush)==144);
using soaring::Cloud;
using soaring::Field;
using soaring::volume::smooth;
using soaring::volume::unit;

struct Placement {
    Family type;
    Cloud c;
    Placement(const Cloud& cell,const Field& bank):type(Cumulus),c(cell){
        if(c.kind>1.5f)type=Feather;
        else if(c.kind<-.5f)type=Scud;
        else if(c.kind>.5f)type=c.spread>.01f?Deck:Tufts;
        // The append routine supplies exact constants for the four
        // storm roles. Don't pick a different family as a tower grows.
        if(c.age!=.48f)return;
        if(c.kind==0){
            if(c.spread==.49f)type=Scud;
            if(c.spread==.54f||c.spread==.31f)type=Storm;
            return;
        }
        if(c.kind!=1.f||c.spread!=.54f)return;
        for(const auto& p:bank){
            if(p.kind!=0.f||p.age!=.48f||p.spread!=.54f)continue;
            unsigned key=c.id^p.id;
            if(key==0x57263u){
                type=Anvil;
                c.base=p.base+.58f*p.depth;
                c.depth=.46f*p.depth;
                c.rx=p.rx*1.61f;c.ry=p.ry*1.30f;
                c.x=p.x+1.02f*p.shearX;c.y=p.y+1.02f*p.shearY;
                c.shearX=p.shearX*.69f;c.shearY=p.shearY*.69f;
                c.water*=smooth((p.depth-2110.f)/920.f);
                return;
            }
            if(key==0x24357c9u){
                type=Scud;
                c.base=p.base+.016f*p.depth;
                c.depth*=1.55f;
                c.x=c.x*.56f+p.x*.44f;c.y=c.y*.56f+p.y*.44f;
                c.rx*=.83f;c.ry*=.94f;
                c.water*=.70f;
                return;
            }
        }
    }
    // Broadening the shoulders of the most slender plumes keeps round
    // lobes from stretching vertically as the cell grows. Apply this to
    // the rendering copy only. The cloud base, depth, lean and life cycle
    // remain fixed, as does the individual atlas volume across the flight.
    void temperTower(){
        if(type!=Cumulus&&type!=Storm)return;
        const float radius=std::sqrt(c.rx*c.ry);
        if(c.depth<=1.4f*radius||radius<=0.f)return;
        float tall=smooth((c.depth/radius-1.4f)/.98f);
        float width=1.f+tall*(type==Storm?.085f:.19f);
        c.rx*=width;c.ry*=width;
    }
    Brush brush(const Header& meta,const soaring::volume::Projected& q)const{
        auto h=hash(c.id+10376);
        int brick=start[type]+h%uint32_t(start[type+1]-start[type]);
        const int col=brick%meta.cols,line=brick/meta.cols%meta.lines,z=brick/(meta.cols*meta.lines);
        const float stack=float(meta.rows)/meta.depth();
        simd_float4 scale{1.f/(sideExtent*meta.cols),1.f/(sideExtent*meta.lines),stack/thick,float(type)};
        constexpr float strength[Count]={2.35f,1.15f,1.66f,.218f,1.37f,1.05f,.58f};
        float gain=strength[type];
        if(c.kind<-.5f)gain*=.48f;
        simd_float4 offset{(col+.5f)/meta.cols,(line+.5f)/meta.lines,z*stack-bottom*scale.z,gain};
        float angle=6.2831853f*unif(h+37131);
        if(type==Anvil||type==Feather)angle=atan2f(c.shearY/c.ry,c.shearX/c.rx);
        if(type==Cumulus)angle+=.032f*sinf(.008f*c.seconds+unif(h+62)*6.28f);
        float co=cosf(angle),si=sinf(angle);
        // A first-order fit to transport from the hemisphere. The tilt
        // of the column is included in the projection of the sun.
        float x=q.lightDir.x,y=q.lightDir.y;
        float factor=(1.52f-.54f*unit(q.sun.z))/std::max(.46f,std::hypot(x,y));
        simd_float4 axes{co,si,(co*x+si*y)*factor,(co*y-si*x)*factor};
        float thinning=0.f;
        if(type==Cumulus)thinning=.026f+.16f*q.flow.dissolve;
        simd_float4 stride{meta.side/sideExtent,meta.side/sideExtent,meta.rows/thick,thinning};
        float span=std::sqrt(c.rx*c.ry);
        float fine=std::clamp(span/332.f,1.17f,3.18f);
        float vertical=std::clamp(c.depth/322.f,1.07f,3.37f);
        // Integrate at an identity-specific rate. Multiplying absolute time
        // by a changing growth rate would make old towers race or reverse.
        float lift=(.00139f+.00162f*unif(h+944u))*(type==Cumulus?1.f:type==Storm?.68f:.31f);
        float t=c.seconds;
        simd_float4 phase{unif(h+751u)+.068f*std::sin(.0073f*t),
                          unif(h+84u)+.044f*std::cos(.0095f*t),
                          unif(h+661u)-std::remainder(t*lift,1.f),float(brick)};
        simd_float4 detail{fine,vertical,.21f*std::cos(.0086f*t+unif(h+5u)*6.28f),q.lightDir.z};
        Brush out{offset,scale,axes,stride,phase,detail,{}};
        // Model successive upwellings in different parts of a large cell.
        // Use seconds of simulated life. No dependence on frame rate,
        // viewpoint, history, or the changing dimensions of the cloud.
        if((type==Cumulus||type==Storm)&&c.depth>260.f){
            const float power=smooth((c.depth-260.f)/360.f)*smooth((span-245.f)/255.f);
            const float clock=t*(type==Storm?.61f:1.f);
            const float direction=6.2831853f*unif(h+202u);
            for(unsigned k=0;k<3;k++){
                unsigned seed=h+113*k;
                float a=direction+k*2.094395f;
                float phi=clock*(.012f+.0075f*unif(seed+309u))+6.2831853f*unif(seed+34u);
                // Separate crest and shoulder pulses. Rising vapour first
                // swells, then rolls outward and relinquishes the crown.
                float life=.5f+.5f*std::sin(phi+.55f*std::sin(.0081f*clock+a));
                float r=(k==0?.23f:.51f)+.087f*std::cos(phi);
                a+=.23f*std::sin(.005f*clock+float(k));
                float z=(k==0?.91f:.64f)+.091f*std::cos(phi);
                out.heads[k]={r*std::cos(a),r*std::sin(a),z,power*(.008f+.146f*life)};
            }
        }
        return out;
    }
};

struct Palette {
    Header header{};
    id<MTLComputePipelineState> pipeline=nil;
    id<MTLComputePipelineState> resolve=nil;
    id<MTLTexture> scratch=nil;
    // The volume pass and resolve share a command queue. A resize
    // exchanges textures while earlier frames retain their own binding.
    id<MTLTexture> ready(id<MTLDevice> gpu,id<MTLTexture> output){
        if(!resolve)return nil;
        if(!scratch || scratch.width!=output.width || scratch.height!=output.height){
            auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
                     width:output.width height:output.height mipmapped:NO];
            d.usage=MTLTextureUsageShaderRead|MTLTextureUsageShaderWrite;
            d.storageMode=MTLStorageModePrivate;
            scratch=[gpu newTextureWithDescriptor:d];
            scratch.label=@"Nimbus unfiltered volume";
        }
        return scratch;
    }
    id<MTLBuffer> bounds=nil;
    id<MTLTexture> paint=nil, billows=nil;
    bool create(id<MTLDevice> device,NSString* root,NSString *base){
        NSString* path=[root stringByAppendingPathComponent:@"Nimbus.bin"];
        std::ifstream file(path.fileSystemRepresentation,std::ios::binary);
        if(!file.read(reinterpret_cast<char*>(&header),sizeof(header))||!header.valid())return false;
        std::vector<Hull> boxes(header.count);
        if(!file.read((char*)boxes.data(),boxes.size()*sizeof(Hull)))return false;
        for(auto& h:boxes)for(int i=0;i<12;++i)
            if(!(h.lo[i]<h.hi[i]&&h.lo[i]>=-5.f&&h.hi[i]<=5.f))return false;
        id<MTLBuffer> shapes=[device newBufferWithBytes:boxes.data() length:boxes.size()*sizeof(Hull) options:MTLResourceStorageModeShared];
        if(!shapes)return false;
        NSError *error=nil;
        NSString *shader=[NSString stringWithContentsOfFile:[root stringByAppendingPathComponent:@"Nimbus.metal"]
                                                  encoding:NSUTF8StringEncoding error:&error];
        NSString *src=shader?[NSString stringWithFormat:@"%@\n%@",base,shader]:nil;
        id<MTLLibrary> lib=src?[device newLibraryWithSource:src options:nil error:&error]:nil;
        id<MTLFunction> fn=[lib newFunctionWithName:@"nimbusVolume"];
        auto state=fn?[device newComputePipelineStateWithFunction:fn error:&error]:nil;
        if(!state||state.maxTotalThreadsPerThreadgroup<128){NSLog(@"Nimbus shader unavailable. %@",error);return false;}
        auto desc=[MTLTextureDescriptor new];
        desc.textureType=MTLTextureType3D;
        desc.width=header.side*header.cols;desc.height=header.side*header.lines;desc.depth=header.depth();
        desc.storageMode=MTLStorageModeShared;desc.usage=MTLTextureUsageShaderRead;
        desc.pixelFormat=MTLPixelFormatRGBA8Unorm;
        id<MTLTexture> atlas=[device newTextureWithDescriptor:desc];
        if(!atlas)return false;
        atlas.label=@"Nimbus volume and light";
        const size_t full=header.size()*sizeof(Ink);
        std::vector<Bytef> packed(compressBound(full)),plane(full);
        for(uint32_t i=0;i<header.count;++i){
            uint32_t size=0;
            if(!file.read(reinterpret_cast<char*>(&size),4)||size==0||size>packed.size()
               ||!file.read(reinterpret_cast<char*>(packed.data()),size))return false;
            uLongf read=full;
            if(uncompress(plane.data(),&read,packed.data(),size)!=Z_OK||read!=full)return false;
            const int x=i%header.cols,y=i/header.cols%header.lines,z=i/(header.cols*header.lines);
            int n=header.side,h=header.rows;
            [atlas replaceRegion:MTLRegionMake3D(x*n,y*n,z*h,n,n,h)
                     mipmapLevel:0 slice:0 withBytes:plane.data()
                     bytesPerRow:n*sizeof(Ink) bytesPerImage:n*n*sizeof(Ink)];
        }
        auto tilePath=[root stringByAppendingPathComponent:@"Nimbus.eddy"];
        NSData* tile=[NSData dataWithContentsOfFile:tilePath options:NSDataReadingMappedIfSafe error:&error];
        if(!tile||tile.length!=detailSize*detailSize*detailSize*sizeof(Ink))return false;
        desc.width=detailSize;desc.height=detailSize;desc.depth=detailSize;
        id<MTLTexture> fine=[device newTextureWithDescriptor:desc];
        if(!fine)return false;
        fine.label=@"Nimbus fine eddies";
        [fine replaceRegion:MTLRegionMake3D(0,0,0,detailSize,detailSize,detailSize)
               mipmapLevel:0 slice:0 withBytes:tile.bytes
               bytesPerRow:detailSize*sizeof(Ink) bytesPerImage:detailSize*detailSize*sizeof(Ink)];
        id<MTLFunction> filter=[lib newFunctionWithName:@"nimbusDistance"];
        if(filter)resolve=[device newComputePipelineStateWithFunction:filter error:&error];
        if(resolve&&resolve.maxTotalThreadsPerThreadgroup<128)resolve=nil;
        pipeline=state;paint=atlas;billows=fine;bounds=shapes;
        return true;
    }
};
}
