#include "Light.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <thread>
#include <zlib.h>

using namespace artist;
struct Record {
    Hull hull;
    std::vector<Bytef> data;
    float peak=0,volume=0,percent=0;
};
int main(int argc,char** argv){
    if(argc<2||argc>7){
        std::cerr<<"bake FILE [width height [jobs [azimuths [seed]]]]\n";return 2;
    }
    Header meta;
    if(argc>2)meta.side=atoi(argv[2]);if(argc>3)meta.rows=atoi(argv[3]);
    const int jobs=argc>4?atoi(argv[4]):4;
    const int azimuths=argc>5?atoi(argv[5]):12;
    if(argc>6)meta.seed=atoi(argv[6]);
    if(!meta.valid()||jobs<1||jobs>16||azimuths<4||azimuths>128)return 2;
    auto begin=std::chrono::steady_clock::now();
    auto elapsed=[&]() {return std::chrono::duration<float>(std::chrono::steady_clock::now()-begin).count();};
    Lattice field(meta.seed);
    std::vector<Record> result(meta.count);
    std::atomic<int> next=0,done=0;
    auto run=[&](){
        for(int id=next++;id<int(meta.count);id=next++){
            Sculpt shape(meta,id,field);
            Illuminate lit(shape,azimuths);
            auto& entry=result[id];
            entry.hull=lit.bounds();
            const auto& g=shape.density;
            double volume=0; int wet=0;
            for(int i=0;i<int(g.v.size());i++){
                float x=g.v[i];volume+=x;
                if(x>.025f){++wet;entry.peak=std::max(entry.peak,g.low.z+float(i/g.plane)*g.delta.z);}
            }
            entry.volume=volume*g.delta.x*g.delta.y*g.delta.z;
            entry.percent=100.f*wet/g.v.size();
            uLong bytes=lit.paint.size()*sizeof(Ink),bound=compressBound(bytes);
            entry.data.resize(bound);
            auto err=compress2(entry.data.data(),&bound,reinterpret_cast<Bytef*>(lit.paint.data()),bytes,4);
            if(err!=Z_OK)std::abort();
            entry.data.resize(bound);entry.data.shrink_to_fit();
            int finished=++done;
            if(finished%8==0)fprintf(stderr,"%d/%d   %.2fs\n",finished,meta.count,elapsed());
        }
    };
    std::vector<std::thread> threads;
    for(int i=1;i<jobs;i++)threads.emplace_back(run);
    run();for(auto& job:threads)job.join();
    std::string path(argv[1]),temp=path+".part";
    std::ofstream file(temp,std::ios::binary);
    auto put=[&](const void* p,int size){file.write(static_cast<const char*>(p),size);};
    put(&meta,sizeof(meta));
    for(auto& rec:result)put(&rec.hull,sizeof(Hull));
    printf("index,family,volume,occupied_percent,peak,bytes\n");
    for(int i=0;i<int(meta.count);i++){
        auto& rec=result[i];uint32_t bytes=rec.data.size();
        printf("%d,%d,%.5f,%.3f,%.4f,%u\n",i,int(family(i)),rec.volume,rec.percent,rec.peak,bytes);
        put(&bytes,4);put(rec.data.data(),bytes);
    }
    fprintf(stderr,"%.2f MiB, %.2fs\n",double(file.tellp())/1048576.,elapsed());
    file.close();
    if(!file||std::rename(temp.c_str(),path.c_str())!=0)return 1;
}
