// Convert complete blocks, validate each page through the exact simulator
// path and then compare the closed file against the original. No source
// data is rewritten. Build on macOS with -lz -lcompression.
#include "AtlasReliefCodec.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <random>
#include <memory>
using namespace reliefcodec;
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
using Data=std::vector<uint8_t>;
struct Tile {
    uint16_t grid[points];
    uint8_t canopy[plants];
};
static_assert(sizeof(Tile)==original);
struct Block {
    char magic[8];
    int32_t x,y;
    uint32_t sizes[400];
};
static_assert(sizeof(Block)==1616);
void require(bool p,const char* note){if(!p)throw std::runtime_error(note);}
struct Options {
    std::unique_ptr<Tile> input=std::make_unique<Tile>();
    std::unique_ptr<Tile> result=std::make_unique<Tile>();
    Data source,compressed,tmp,scratch;
    size_t pages=0,encoded=0,old=0,stored=0;
    double encodeTime=0,beforeTime=0,afterTime=0;
    Options():scratch(compression_encode_scratch_buffer_size(COMPRESSION_LZFSE)){
        tmp.reserve(maxIntermediate);
    }
    void encode(){
        tmp.assign(nibbles,0);
        auto v=input->grid;
        for(size_t k=0;k<points;++k){
            uint16_t d=uint16_t(v[k]-(k>=side?v[k-side]:0));
            unsigned u=uint16_t((d<<1)^uint16_t(-int(d>>15)));
            if(u>=15){
                if(u>=255){tmp.push_back(255);tmp.push_back(uint8_t(u));tmp.push_back(uint8_t(u>>8));}
                else tmp.push_back(uint8_t(u));
                u=15;
            }
            tmp[k>>1]|=uint8_t(u<<((k&1)?0:4));
        }
        tmp.insert(tmp.end(),input->canopy,input->canopy+plants);
        compressed.resize(std::max<size_t>(source.size(),prefix+1));
        auto c=compressed.data();
        size_t n=compression_encode_buffer(c+prefix,compressed.size()-prefix,tmp.data(),tmp.size(),
                                         scratch.data(),COMPRESSION_LZFSE);
        if(!n||n+prefix>=source.size()){compressed=source;return;}
        std::memcpy(c,"OSR2",4);
        uint32_t count=uint32_t(tmp.size());std::memcpy(c+4,&count,4);
        uint32_t sum=uint32_t(crc32(0,c+prefix,uInt(n)));std::memcpy(c+8,&sum,4);
        compressed.resize(n+prefix);++encoded;
    }
    bool restore(const Data& v,Tile* z){
        return decode(z,sizeof(*z),v.data(),v.size());
    }
    void reencode(){
        auto a=Clock::now();
        require(restore(source,input.get()),"damaged source");
        auto b=Clock::now();
        encode();
        auto c=Clock::now();
        require(restore(compressed,result.get()),"codec failed");
        auto d=Clock::now();
        require(!memcmp(input.get(),result.get(),original),"round trip changed samples");
        auto usec=[](auto a,auto b){return std::chrono::duration<double,std::micro>(b-a).count();};
        beforeTime+=usec(a,b);encodeTime+=usec(b,c);afterTime+=usec(c,d);
        ++pages;old+=source.size();stored+=compressed.size();
    }
    void take(std::istream& src,Data& v,size_t n){
        require(n&&n<=original+2048,"page length");
        v.resize(n);require(bool(src.read((char*)v.data(),n)),"short record");
    }
    void summary(){
        require(pages>0,"no pages");
        std::cout<<pages<<' '<<encoded<<' '<<old<<' '<<stored<<' '
                 <<beforeTime/pages<<' '<<encodeTime/pages<<' '<<afterTime/pages<<"\n";
    }
    void test(fs::path sample){
        std::ifstream f(sample,std::ios::binary);
        require(bool(f),"sample unavailable");
        uint32_t n;
        while(f.read((char*)&n,4)){
            take(f,source,n);reencode();
            if(!packed(compressed.data(),compressed.size()))continue;
            auto checkBad=[&](const Data& bytes){
                require(!restore(bytes,result.get()),"corruption not detected");
            };
            auto bad=compressed;bad.back()^=128;checkBad(bad);
            bad=compressed;bad[7]=255;checkBad(bad);
            bad=compressed;bad[8]^=1;checkBad(bad);
            bad=compressed;bad.resize(std::min<size_t>(19,bad.size()-1));checkBad(bad);
            bad=compressed;bad[0]=0;checkBad(bad);
        }
        summary();
        // Boundaries, signed wrap, dense exceptional runs and the final nibble.
        std::mt19937 rng(9211371);
        for(int pattern=0;pattern<12;pattern++){
            for(size_t i=0;i<points;i++){
                static const uint16_t extreme[]={0,7,8,127,128,255,65535,32999,32768,65528,1,65529};
                input->grid[i]=pattern==0?0:pattern==1?65535:pattern==2?uint16_t(rng()):
                           pattern==3?uint16_t((i+1)%601):extreme[(pattern*(i+3)+i/601)%12];
            }
            for(auto& b:input->canopy)b=uint8_t(rng());
            source.resize(compressBound(original));uLongf bytes=source.size();
            require(compress2(source.data(),&bytes,(Bytef*)input.get(),original,4)==Z_OK,"reference encode");
            source.resize(bytes);reencode();
            require(expand(result->grid,result->canopy,tmp.data(),tmp.size()),"extreme");
            require(!memcmp(input.get(),result.get(),original),"extreme round trip");
            tmp[nibbles-1]|=1;
            require(!expand(result->grid,result->canopy,tmp.data(),tmp.size()),"bad padding accepted");
            tmp[nibbles-1]&=240u;
            require(!expand(result->grid,result->canopy,tmp.data(),tmp.size()-1),"short tail accepted");
            tmp.push_back(17);
            require(!expand(result->grid,result->canopy,tmp.data(),tmp.size()),"extra tail accepted");
        }
        std::cerr<<"Mismatch, truncated streams, corrupt bytes and extremes checked\n";
    }
    Block header(std::istream& in,const char* magic){
        Block b;
        require(bool(in.read((char*)&b,sizeof b)),"incomplete header");
        require(!memcmp(b.magic,magic,8),"unknown magic");
        return b;
    }
    void verify(const fs::path& src,const fs::path& dst){
        std::ifstream f(src,std::ios::binary),g(dst,std::ios::binary);
        auto a=header(f,"OSNATV01"),b=header(g,"OSNATV02");
        require(a.x==b.x&&a.y==b.y,"origin mismatch");
        for(int i=0;i<400;i++){
            require((a.sizes[i]==0)==(b.sizes[i]==0),"coverage changed");
            if(!a.sizes[i])continue;
            take(f,source,a.sizes[i]);take(g,compressed,b.sizes[i]);
            require(restore(source,input.get())&&restore(compressed,result.get()),"read-back");
            require(!memcmp(input.get(),result.get(),original),"stored samples changed");
        }
        require(f.peek()==EOF&&g.peek()==EOF,"trailing bytes");
    }
    void convert(const fs::path& src,const fs::path& dst){
        require(src!=dst&&!fs::exists(dst)&&!fs::is_symlink(dst),"unsafe output");
        std::ifstream f(src,std::ios::binary);
        std::ofstream g(dst,std::ios::binary);
        require(bool(g),"cannot create destination");
        auto a=header(f,"OSNATV01");auto b=a;
        std::memcpy(b.magic,"OSNATV02",8);
        g.write((const char*)&b,sizeof b);
        for(int i=0;i<400;i++){
            if(!a.sizes[i])continue;
            take(f,source,a.sizes[i]);reencode();
            b.sizes[i]=uint32_t(compressed.size());
            g.write((const char*)compressed.data(),compressed.size());
        }
        require(f.peek()==EOF,"trailing bytes");
        g.seekp(0);g.write((const char*)&b,sizeof b);
        g.close();require(bool(g),"output IO error");
        f.close();
        verify(src,dst);
        summary();
    }
};
int main(int argc,char** argv){
    try{
        Options q;
        if(argc==3&&std::string(argv[1])=="sample")q.test(argv[2]);
        else if(argc==4&&std::string(argv[1])=="pack")q.convert(argv[2],argv[3]);
        else if(argc==4&&std::string(argv[1])=="verify")q.verify(argv[2],argv[3]);
        else return 2;
    }catch(const std::exception& ex){
        std::cerr<<"Native relief error: "<<ex.what()<<"\n";
        return 1;
    }
}
