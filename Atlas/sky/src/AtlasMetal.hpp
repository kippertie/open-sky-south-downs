#pragma once
#include "AtlasSurface.hpp"

namespace xc::vista {
struct Cache{
    using Clock=std::chrono::steady_clock;
    Catalog files;
    id<MTLTexture> wide=nil,nearby=nil,foreshore=nil,crags=nil;
    bool detailed=false;
    std::future<Panel> next;
    struct Paving {
        float east,north,u,v,halfLength,halfWidth,concrete,ends;
    };
    static_assert(sizeof(Paving)==32);
    static constexpr int capacity=48;
    std::vector<Paving> paving;
    simd_int4 resident[26+2*capacity]{};
    bool loadPaving(){
        std::ifstream input(files.dir+"Strips.bin",std::ios::binary);
        if(!input)return true;
        char magic[8];uint32_t size,count;
        if(!input.read(magic,8)||std::memcmp(magic,"OSSTRP01",8)||
           !input.read((char*)&count,4)||!input.read((char*)&size,4)||size!=sizeof(Paving)||count>2500)return false;
        paving.resize(count);
        if(!input.read((char*)paving.data(),count*size)||input.peek()!=std::char_traits<char>::eof())return false;
        for(auto q:paving){
            float norm=q.u*q.u+q.v*q.v;
            if(!(std::abs(q.east)<550000.f&&std::abs(q.north)<970000.f&&norm>.999f&&norm<1.001f&&
               q.halfLength>.30f&&q.halfLength<=3000.f&&q.halfWidth>=1.95f&&q.halfWidth<=44.f&&
               q.concrete>=0&&q.concrete<=1&&q.ends>=0&&q.ends<=3))return false;
        }
        return true;
    }
    void activePaving(float x,float y){
        int n=0;
        for(auto const& g:paving){
            float u=x-g.east,v=y-g.north,r=2250.f+g.halfLength;
            if(u*u+v*v>r*r)continue;
            std::memcpy(resident+26+2*n,&g,sizeof g);
            if(++n==capacity)break;
        }
        resident[25]=simd_int4{n,0,0,0};
    }
    Clock::time_point arrival[25]{};
    static id<MTLTexture> array(id<MTLDevice> device,int side,int n){
        auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                         width:side height:side mipmapped:side>8];
        d.textureType=MTLTextureType2DArray;d.arrayLength=n;
        d.mipmapLevelCount=side>1024?7:1;
        d.storageMode=MTLStorageModePrivate;
        d.usage=MTLTextureUsageShaderRead|MTLTextureUsagePixelFormatView;
        return [device newTextureWithDescriptor:d];
    }
    bool loadRock(id<MTLDevice> device,id<MTLCommandQueue> queue){
        Image tile;
        std::ifstream source(files.dir+"Crags.bin",std::ios::binary);
#ifdef OPEN_SKY_ATLAS_PREVIEW
        if(!source){
            tile.w=tile.h=2;tile.pixels.resize(4,0x80808080u);
            crags=texture(device,queue,tile);
            return crags!=nil;
        }
#endif
        char sig[8];unsigned side,checksum;
        if(!source.read(sig,8)||std::memcmp(sig,"OSCRAG01",8)||
           !source.read((char*)&side,4)||side!=2048||!source.read((char*)&checksum,4))return false;
        tile.w=tile.h=side;tile.pixels.resize(side*side);
        unsigned bytes=side*side*4;
        if(!source.read((char*)tile.pixels.data(),bytes)||source.peek()!=std::char_traits<char>::eof()||
           crc32(0,(const Bytef*)tile.pixels.data(),bytes)!=checksum)return false;
        crags=texture(device,queue,tile);
        return crags!=nil;
    }
    bool prepare(id<MTLDevice> device,id<MTLCommandQueue> queue,const std::string& folder){
        for(auto &q:resident)q=simd_int4{-100,-100,0,0};
        resident[25]={};
        if(!files.open(folder)||(files.active&&!loadPaving())||!loadRock(device,queue))return false;
        if(files.active)wide=array(device,2048,16);
        if(!wide){
            files.active=false;wide=array(device,4,1);
        }
        // The shorter range is a refinement. The 3 m images carry all
        // transport, settlement and land-use cues on small devices too.
        if(files.active&&(device.recommendedMaxWorkingSetSize>7400000000ULL||!device.recommendedMaxWorkingSetSize))
            nearby=array(device,3072,9);
        detailed=nearby!=nil;
        if(!nearby)nearby=array(device,4,1);
        if(files.active)foreshore=array(device,1024,16);
        if(!foreshore)foreshore=array(device,4,1);
        return wide&&nearby&&foreshore;
    }
    bool found(Area p)const{
        if(p.i<0||p.j<0)return false;
        auto a=resident[p.index()];return a.x==p.i&&a.y==p.j;
    }
    bool upload(Panel part,id<MTLCommandBuffer> cmd){
        Area p=part.page;
        if(!part.pixels){
            std::fprintf(stderr,"Open Sky Atlas: cannot decode %s page %d\n",p.filename(files.dir).c_str(),p.record());
            files.flags[p.block()]&=~(1u<<p.record());
            return false;
        }
        id<MTLTexture> map=p.close?nearby:wide;
        id<MTLTexture> slice=[map newTextureViewWithPixelFormat:map.pixelFormat
            textureType:MTLTextureType2DArray levels:NSMakeRange(0,map.mipmapLevelCount) slices:NSMakeRange(p.slice,1)];
        if(!slice)return false;
        int side=p.size();auto blit=[cmd blitCommandEncoder];if(!blit)return false;
        [blit copyFromBuffer:part.pixels sourceOffset:0 sourceBytesPerRow:side*4 sourceBytesPerImage:side*side*4
                   sourceSize:MTLSizeMake(side,side,1) toTexture:slice destinationSlice:0 destinationLevel:0
                   destinationOrigin:MTLOriginMake(0,0,0)];
        [blit generateMipmapsForTexture:slice];
        bool shore=part.shore!=nil&&foreshore.width==1024;
        if(shore){
            [blit copyFromBuffer:part.shore sourceOffset:0 sourceBytesPerRow:4096 sourceBytesPerImage:4194304
                    sourceSize:MTLSizeMake(1024,1024,1) toTexture:foreshore destinationSlice:p.slice destinationLevel:0
                    destinationOrigin:MTLOriginMake(0,0,0)];
        }
        [blit endEncoding];
        resident[p.index()]=simd_int4{p.i,p.j,shore?16:0,0};
        arrival[p.index()]=Clock::now();
        return true;
    }
    void update(const Scene &s,id<MTLCommandBuffer> cmd){
        if(!files.active)return;
        float x=s.cam.eye.x-gb::west,y=s.cam.eye.y-gb::south;
        activePaving(s.cam.eye.x,s.cam.eye.y);
        bool busy=next.valid();
        if(busy&&next.wait_for(std::chrono::seconds(0))==std::future_status::ready){
            upload(next.get(),cmd);busy=false;
        }
        Area best{};float distance=1e18f;
        for(int k=0;k<1+int(detailed);k++){
            int width=k?3:4;
            float e=x/(k?3000.f:6000.f),n=y/(k?3000.f:6000.f);
            int a=int(std::floor(e-.5f*width+.5f)),b=int(std::floor(n-.5f*width+.5f));
            for(int j=b;j<b+width;++j)for(int i=a;i<a+width;++i){
                Area p=Area::at(i,j,k);
                if(!files.contains(p)||found(p))continue;
                float u=std::max(.0f,std::abs(i+.5f-e)-.5f);
                float v=std::max(.0f,std::abs(j+.5f-n)-.5f);
                float score=(u*u+v*v+.014f)*(k?.36f:1.f);
#ifdef XC_CAPTURE
                upload(fetch(cmd.device,files.dir,p),cmd);
#else
                if(score<distance){distance=score;best=p;}
#endif
            }
        }
        if(!busy&&distance<1e17f){
            auto device=cmd.device;
            auto dir=files.dir;
            next=std::async(std::launch::async,[device,dir,best](){return fetch(device,dir,best);});
        }
        auto now=Clock::now();
        // Bits indicate currently available neighbours. Feather only an
        // open edge, never stitch two good pages with a band of old colour.
        for(int k=0;k<25;++k){
            auto &t=resident[k];if(t.x<0)continue;
            auto have=[&](int a,int b){return found(Area::at(t.x+a,t.y+b,k>=16));};
            t.z=(t.z&16)+have(-1,0)+2*have(1,0)+4*have(0,-1)+8*have(0,1);
#ifdef XC_CAPTURE
            t.w=1000;
#else
            if(t.w<1000)t.w=std::clamp(int(std::chrono::duration<double>(now-arrival[k]).count()*1430),0,1000);
#endif
        }
    }
    void bind(id<MTLRenderCommandEncoder> en){
        [en setFragmentTexture:wide atIndex:39];
        [en setFragmentTexture:nearby atIndex:40];
        [en setFragmentTexture:foreshore atIndex:41];
        [en setFragmentTexture:crags atIndex:42];
        [en setFragmentBytes:resident length:sizeof(resident) atIndex:9];
    }
};
}
