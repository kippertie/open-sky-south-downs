#pragma once
#include <future>
#include <chrono>
#include <vector>
#include <array>
#include <zlib.h>
#include <ImageIO/ImageIO.h>

// The renderer holds the two image ranges independently of all terrain
// collisions. A 600 m scenery page may change LOD under either of these.
namespace xc::vista {
using Bytes=std::vector<unsigned char>;
struct Area {
    int i=0,j=0,slice=0;
    bool close=false;
    int size() const{return close?3072:2048;}
    int index()const{return close?16+slice:slice;}
    int step()const{return close?3000:6000;}
    int group()const{return close?4:2;}
    int block()const{return i/group()+gb::columns*(j/group());}
    int record()const{return (close?4:0)+(i%group())+group()*(j%group());}
    std::string filename(const std::string& dir)const{
        return dir+std::to_string(64000+i/group()*12000)+"_"+std::to_string(-4200+j/group()*12000)+".pan";
    }
    static Area at(int x,int y,bool high){
        int q=high?3:4;
        return {x,y,x%q+q*(y%q),high};
    }
};
struct Catalog {
    std::string dir;
    std::array<unsigned,gb::columns*gb::rows> flags{};
    bool active=false;
    bool open(const std::string& photos){
        active=false;flags.fill(0);
#ifdef OPEN_SKY_ATLAS_PREVIEW
        constexpr bool preview=true;
#else
        constexpr bool preview=false;
#endif
        if(photos.empty())return preview;
        dir=photos+"/../Surface/";
        std::ifstream f(dir+"Index.bin",std::ios::binary);
        if(!f)return preview;
        char signature[8];
        uint32_t n,total;
        if(!f.read(signature,8)||std::memcmp(signature,"OSVSTR01",8)||
           !f.read(reinterpret_cast<char*>(&n),4)||!f.read(reinterpret_cast<char*>(&total),4)||
           n>flags.size())return false;
        if(!preview&&n!=xc::blocks.size()+gb::expansions.size())return false;
        std::array<bool,gb::columns*gb::rows> seen{};
        unsigned sum=0;int fine=0;
        for(unsigned i=0;i<n;++i){
            int32_t e,b;unsigned mask;
            if(!f.read(reinterpret_cast<char*>(&e),4)||!f.read(reinterpret_cast<char*>(&b),4)||
               !f.read(reinterpret_cast<char*>(&mask),4))return false;
            if(e<64000||e>=712000||b < -4200||b>=1015800||
               (e-64000)%12000||(b+4200)%12000||mask>>20)return false;
            int at=(e-64000)/12000+gb::columns*((b+4200)/12000);
            if(seen[at])return false;
            seen[at]=true;
            if(!preview&&!gb::detailed(e-502000+1,b-108000+1))return false;
            flags[at]=mask;sum+=__builtin_popcount(mask);fine+=__builtin_popcount(mask>>4);
        }
        if((!preview&&(!sum||!fine))||total!=sum||f.peek()!=std::char_traits<char>::eof())return false;
        active=total!=0;
        std::fprintf(stderr,"Open Sky Atlas: %d close and %u mid-distance surface panels\n",fine,total-fine);
        return true;
    }
    bool contains(Area p) const{
        if(p.i<0||p.j<0||p.i>=p.group()*gb::columns||p.j>=p.group()*gb::rows)return false;
        return (flags[p.block()]>>p.record())&1;
    }
};
struct Panel{
    Area page;
    id<MTLBuffer> pixels=nil;
    id<MTLBuffer> shore=nil;
    void fetchShore(id<MTLDevice> device,std::string path){
        if(page.close)return;
        path.replace(path.size()-3,3,"tide");
        std::ifstream source(path,std::ios::binary);
        if(!source)return;
        struct Table { char magic[8];int32_t x,y;uint32_t bytes[4]; } header;
        if(!source.read((char*)&header,sizeof header)||std::memcmp(header.magic,"OSTIDE01",8)||
           header.x!=64000+page.i/2*12000||header.y!=-4200+page.j/2*12000)return;
        size_t offset=sizeof header;
        int i=page.record();
        for(int j=0;j<i;j++)offset+=header.bytes[j];
        if(!header.bytes[i]||header.bytes[i]>4500000)return;
        Bytes packed(header.bytes[i]);
        if(!source.seekg(offset)||!source.read((char*)packed.data(),packed.size()))return;
        constexpr size_t wanted=4*1024*1024;
        uLongf n=wanted;
        auto buf=[device newBufferWithLength:n options:MTLResourceStorageModeShared];
        if(buf&&uncompress((Bytef*)buf.contents,&n,packed.data(),packed.size())==Z_OK&&n==wanted)shore=buf;
        else std::fprintf(stderr,"Open Sky Atlas: invalid tidal section %s, %d\n",path.c_str(),i);
    }
};
inline bool decode(const Bytes& bytes,size_t length,int side,unsigned char *out){
    if(length>bytes.size()||!length)return false;
    auto data=CFDataCreateWithBytesNoCopy(nullptr,bytes.data(),length,kCFAllocatorNull);
    if(!data)return false;
    auto src=CGImageSourceCreateWithData(data,nullptr);CFRelease(data);
    if(!src)return false;
    auto im=CGImageSourceCreateImageAtIndex(src,0,nullptr);CFRelease(src);
    if(!im)return false;
    if(CGImageGetWidth(im)!=size_t(side)||CGImageGetHeight(im)!=size_t(side)){
        CGImageRelease(im);return false;
    }
    auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto dest=CGBitmapContextCreate(out,side,side,8,4*side,cs,kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(cs);
    if(!dest){CGImageRelease(im);return false;}
    CGContextDrawImage(dest,CGRectMake(0,0,side,side),im);
    CGContextRelease(dest);CGImageRelease(im);
    Bytes aux(side*side);
    uLongf len=aux.size();
    if(uncompress(aux.data(),&len,bytes.data()+length,bytes.size()-length)!=Z_OK||len!=aux.size())return false;
    for(size_t j=0;j<len;++j)out[4*j+3]=aux[j];
    return true;
}
inline Panel fetch(id<MTLDevice> device,std::string dir,Area page){
    @autoreleasepool {
        Panel fail{page};
        auto path=page.filename(dir);
        std::ifstream f(path,std::ios::binary);
        struct Header{char sig[8];int32_t e,b;uint32_t length[20];};
        static_assert(sizeof(Header)==96);
        Header h;
        if(!f.read(reinterpret_cast<char*>(&h),sizeof(h))||std::memcmp(h.sig,"OSVSTA01",8)||
           h.e!=64000+(page.i/page.group())*12000||h.b != -4200+(page.j/page.group())*12000)return fail;
        size_t skip=0;
        for(int k=0;k<page.record();++k)skip+=h.length[k];
        auto n=h.length[page.record()];
        if(!f.seekg(skip,std::ios::cur)||n<=8||n>28u*1024*1024)return fail;
        uint32_t length,check;
        Bytes raw(n-8);
        if(!f.read(reinterpret_cast<char*>(&length),4)||!f.read(reinterpret_cast<char*>(&check),4)||
           !f.read(reinterpret_cast<char*>(raw.data()),raw.size())||check!=crc32(0,raw.data(),uInt(raw.size())))return fail;
        int side=page.size();
        auto stage=[device newBufferWithLength:4*side*side options:MTLResourceStorageModeShared];
        if(!stage||!decode(raw,length,side,reinterpret_cast<unsigned char*>(stage.contents)))return fail;
        Panel result{page,stage};
        result.fetchShore(device,path);
        return result;
    }
}
}
