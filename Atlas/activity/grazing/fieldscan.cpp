// Reuse the contacted terrain pages. Only coarse, clearance-tested
// samples are written to the temporary work area. The build searches
// these for connected grazing parcels and hillside habitat later.
#include "Scene.hpp"
#include "ReachBuild.hpp"
#include <cstdio>
#include <cmath>
#include <chrono>
#include <filesystem>
#include <thread>
#include <vector>
#include <mutex>
#include <atomic>
#include <array>
#include <zlib.h>

namespace farm=std::filesystem;
namespace {
constexpr int edge=100;
using Grid=std::array<uint16_t,edge*edge>;
using Summary=std::array<uint64_t,8>;
bool space(const reach::Page& t,int n){
    unsigned v=t.map[n];
    return (v&255u)>149u&&!(v>>31)&&(v&0x00ff00u)==0&&((v>>16)&255u)<5u&&
           !t.plotKind(n)&&(t.built.empty()||(!t.built[n].roof&&t.built[n].surface==128));
}
void sample(const reach::Page& t,Grid& out,Summary& totals){
    bool club=airdrome::tile(t.x,t.y);
    for(int iy=0;iy<edge;iy++)for(int ix=0;ix<edge;ix++){
        int i=ix*6+3,j=iy*6+3;
        int n=(iy*3+5)*reach::side+ix*3+5;
        if(!space(t,n))continue;
        uint16_t tag=t.pasture[n];
        int type=(tag>>5)&7;
        if(type>=3)continue;
        // The central six metres are free of even fractional road masks.
        bool clean=true;
        for(int v:{-reach::side,0,reach::side})for(int u:{-1,0,1}){
            int at=n+u+v;
            if(!space(t,at)||((t.pasture[at]>>5)&7)!=type)clean=false;
        }
        if(!clean)continue;
        double x=t.x+i,y=t.y+j;
        if(club&&(airdrome::keepClear(x,y)||airdrome::onStand(x,y)))continue;
        if(airdrome::mown(x,y)||airdrome::paved(x,y))continue;
        auto p=&t.z[(j/10)*61+i/10];
        float grade=std::max({p[0],p[1],p[61],p[62]})-std::min({p[0],p[1],p[61],p[62]});
        if(grade>7.55f)continue;
        int slope=1+(grade>1.04f)+(grade>1.9f)+(grade>2.75f)+(grade>3.85f)+(grade>5.1f)+(grade>6.2f);
        int gap=std::min(31,int(tag>>8));
        out[iy*edge+ix]=uint16_t((tag&255)|(gap<<8)|(slope<<13));
        totals[type]++;
        totals[3+(slope>2)]++;
        if(gap>8)totals[5]++;
    }
}
}
int main(int argc,char **argv){
    if(argc<4||argc>6)return 2;
    const char* root=argv[1];farm::path folder=argv[2];
    int jobs=std::clamp(std::atoi(argv[3]),1,12);
    int step=argc>4?std::max(1,std::atoi(argv[4])):1;
    int phase=argc>5?std::atoi(argv[5]):0;
    auto map=std::make_unique<reach::Region>();
    if(!map->load(root))return 3;
    constexpr int xc=reach::columns/10,yc=reach::rows/10;
    std::vector<int> blocks;
    size_t pages=0;
    for(int j=0;j<yc;j++)for(int i=0;i<xc;i++){
        int key=i+j*xc;
        if(key%step!=phase)continue;
        bool valid=false;
        for(int v=0;v<10;v++)for(int u=0;u<10;u++){
            int index=(j*10+v)*reach::columns+i*10+u;
            if(map->table[index].packed){++pages;valid=true;}
        }
        if(valid)blocks.push_back(key);
    }
    printf("Grid blocks %zu, pages %zu, threads %d\n",blocks.size(),pages,jobs);
    std::fflush(stdout);
    std::atomic<size_t> next{0},done{0},skipped{0},bad{0},read{0};
    std::mutex lock;Summary all{};
    auto begin=std::chrono::steady_clock::now();
    auto scan=[&](){
        std::vector<uint16_t> buf(1000000);
        std::vector<uint8_t> compressed(compressBound(2*buf.size()));
        Summary subtotal{};
        while(true){
            size_t slot=next.fetch_add(1);
            if(slot>=blocks.size()||bad.load())break;
            int key=blocks[slot];
            int bx=key%xc,by=key/xc;
            auto tile=std::to_string(64000+6000*bx)+"_"+std::to_string(-4200+6000*by);
            auto path=folder/(tile+".mask");
            if(farm::exists(path)){++skipped;continue;}
            std::fill(buf.begin(),buf.end(),0);
            for(int j=0;j<10;j++)for(int i=0;i<10;i++){
                int index=(by*10+j)*reach::columns+bx*10+i;
                const auto& e=map->table[index];
                if(!e.packed)continue;
                auto page=std::make_unique<reach::Page>();
                if(!page->load(*map,index)){
                    std::fprintf(stderr,"Bad terrain page %d\n",index);++bad;return;
                }
                Grid points{};
                sample(*page,points,subtotal);
                for(int q=0;q<edge;q++)
                    std::copy_n(points.begin()+q*edge,edge,buf.begin()+(j*edge+q)*1000+i*edge);
                ++read;
            }
            uLongf bytes=compressed.size();
            if(compress2(compressed.data(),&bytes,(const Bytef*)buf.data(),2*buf.size(),1)!=Z_OK){++bad;return;}
            auto tmp=folder/(tile+".part");
            std::ofstream file(tmp,std::ios::binary);
            file.write((const char*)compressed.data(),bytes);file.close();
            if(!file){std::fprintf(stderr,"Could not write mask %s\n",tile.c_str());++bad;return;}
            farm::rename(tmp,path);
            size_t n=++done;
            if(n%100==0){
                std::lock_guard<std::mutex> hold(lock);
                std::printf("Blocks %zu + %zu of %zu, %zu pages read, %.1fs\n",n,skipped.load(),blocks.size(),
                    read.load(),std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count());
                std::fflush(stdout);
            }
        }
        std::lock_guard<std::mutex> hold(lock);
        for(size_t i=0;i<all.size();i++)all[i]+=subtotal[i];
    };
    std::vector<std::thread> pool;
    for(int j=1;j<jobs;++j)pool.emplace_back(scan);
    scan();for(auto& t:pool)t.join();
    printf("New areas in 36 square metre units, no parcel %llu, pasture %llu, rough %llu, level %llu, steep %llu, interior %llu\n",
           all[0],all[1],all[2],all[3],all[4],all[5]);
    printf("Scanned %zu new and %zu cached blocks of %zu. %zu pages. Failures %zu\n",done.load(),skipped.load(),blocks.size(),read.load(),bad.load());
    return bad||done+skipped!=blocks.size()?10:0;
}
