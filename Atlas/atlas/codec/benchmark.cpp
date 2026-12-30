// Benchmark standard byte streams on fixed held-out samples.
#include <compression.h>
#include <zlib.h>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <algorithm>
#include <cstring>
#include <vector>
#include <array>
#include <cassert>
using byte=uint8_t;
using Plane=std::vector<byte>;
constexpr size_t N=601*601,M=600*600;
using Clock=std::chrono::steady_clock;
struct Sum{size_t old=0,packed=0;double enc=0,dec=0;};
struct Sample{
    uint16_t h[N];
    byte veg[M];
};
int main(int argc, char** argv){
    std::ifstream f(argv[1],std::ios::binary);assert(f);
    const int limit=argc>2?std::atoi(argv[2]):130;
    std::array<std::array<Sum,6>,6> stats{};
    compression_algorithm modes[]={COMPRESSION_LZFSE,COMPRESSION_ZLIB,COMPRESSION_LZ4,COMPRESSION_LZ4_RAW};
    std::vector<uint8_t> buffer(sizeof(Sample)*2);
    std::vector<uint8_t> decoded(buffer.size());
    Plane z,aux;auto raw=new Sample();int done=0;
    for(int k=0;k<limit;k++){
        uint32_t n=0;
        if(!f.read((char*)&n,4))break;z.resize(n);assert(f.read((char*)z.data(),n));done++;
        uLongf size=sizeof(Sample);assert(uncompress((byte*)raw,&size,z.data(),z.size())==Z_OK&&size==sizeof(Sample));
        Plane plain(N);Plane tail;
        for(size_t i=0;i<N;i++){
            uint16_t d=uint16_t(raw->h[i]-(i>=601?raw->h[i-601]:0));
            unsigned u=uint16_t(uint16_t(d<<1)^uint16_t(-int(d>>15)));
            if(u>=255){tail.push_back(u);tail.push_back(u>>8);u=255;}
            plain[i]=u;
        }
        for(int part=0;part<6;part++){
            Plane p;
            if(part==1||part==2||part==3||part==5){
                auto& v=plain;
                if(part==3||part==5){
                    for(size_t i=0;i<N;i+=2){
                        unsigned a=v[i],b=i+1<N?v[i+1]:0;
                        p.push_back(uint8_t((std::min(a,15u)<<4)|std::min(b,15u)));
                    }
                    for(auto b:v)if(b>=15)p.push_back(b);
                }else p=v;
                p.insert(p.end(),tail.begin(),tail.end());
            }
            if(part==0||part==2||part==5)p.insert(p.end(),raw->veg,raw->veg+M);
            if(part==4){
                for(int y=0;y<600;y+=4)for(int x=0;x<600;x+=4)
                    for(int j=0;j<4;j++)for(int i=0;i<4;i++)p.push_back(raw->veg[(y+j)*600+x+i]);
            }
            for(int i=0;i<6;i++){
                auto& s=stats[part][i];
                s.old+=n;size_t c=0;
                auto start=Clock::now();
                if(i<4){
                    c=compression_encode_buffer(buffer.data(),buffer.size(),p.data(),p.size(),nullptr,modes[i]);
                }else{
                    uLongf packed=buffer.size();
                    assert(compress2(buffer.data(),&packed,p.data(),p.size(),i==4?3:5)==Z_OK);c=packed;
                }
                assert(c);
                s.packed+=c;
                auto t=Clock::now();
                if(i<4){
                    auto got=compression_decode_buffer(decoded.data(),decoded.size(),buffer.data(),c,nullptr,modes[i]);
                    assert(got==p.size());
                }else{
                    uLongf got=decoded.size();
                    assert(uncompress(decoded.data(),&got,buffer.data(),c)==Z_OK&&got==p.size());
                }
                auto stop=Clock::now();assert(memcmp(decoded.data(),p.data(),p.size())==0);
                s.enc+=std::chrono::duration<double,std::micro>(t-start).count();
                s.dec+=std::chrono::duration<double,std::micro>(stop-t).count();
            }
        }
    }
    for(int i=0;i<6;i++){
        printf("part %d",i);
        for(auto s:stats[i])printf(" %.2f/%.0f/%.0f",65.*s.packed/s.old,s.enc/done,s.dec/done);
        puts("");
    }
    delete raw;
}
