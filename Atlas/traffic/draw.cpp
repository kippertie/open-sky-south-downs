// Optional partial-bake smoke test. Decode real XC centre pages and profiled
// bridges, then call the game's actual ground-traffic mesh generators. No GUI.
#include "Scene.hpp"
#include "Landscape.hpp"
#include "Ridge.hpp"
#include "ReachBuild.hpp"
#include "CountyTraffic.hpp"
#include <iostream>
#include <chrono>
#include <stdexcept>
static void check(bool ok,const char* s){if(!ok)throw std::runtime_error(s);}
static int test(const std::string& original,const std::string& journeys,int count,char** files){
    county::Network network;
    check(network.load(original)&&network.expansion.load(journeys)&&network.expansion.file,"traffic load");
    RoadTraffic local;
    // In-range heights come from reach::Page. A small neutral fallback is
    // sufficient for triangles which project outside the fixture window.
    Land land;land.nx=land.ny=2;land.z.assign(4,100.f);
    size_t calls=0,vertices=0,total[6]={},pages=0,decks=0;
    Mesh out;
    for(int f=0;f<count;++f){
        xc::Mapping file;check(file.load(files[f],6428,256u<<20),"page bundle");
        const auto* d=file.data();
        auto word=[&](size_t at){uint32_t v;check(at+4<=file.size(),"word");std::memcpy(&v,d+at,4);return v;};
        check(!std::memcmp(d,"OSXC0002",8)&&!std::memcmp(d+6416,"SDDECK01",8),"page header");
        int e=int(word(8))-502000,n=int(word(12))-108000;
        reach::Window window;
        auto data=std::make_shared<reach::Region>();
        data->table.resize(size_t(reach::rows)*reach::columns);
        size_t offset=6428;
        for(uint32_t left=word(6424);left;--left){
            reach::Span span;span.profiled=true;span.id=word(offset);
            span.type=d[offset+4];span.kind=d[offset+5];
            uint16_t k;std::memcpy(&k,d+offset+6,2);std::memcpy(&span.width,d+offset+8,4);
            check(k>1&&k<226&&offset+12+12*k<=file.size()&&span.kind<=2,"bad bridge");
            span.points.resize(k);offset+=12;
            for(auto& v:span.points){std::memcpy(&v,d+offset,12);offset+=12;}
            auto a=span.points.front(),b=span.points.back();
            int i=int(((a.x+b.x)*.5-reach::west)/600),j=int(((a.y+b.y)*.5-reach::south)/600);
            if(reach::valid(i,j))data->table[i+j*reach::columns].spans.push_back(std::move(span));
        }
        for(int k=0;k<400;++k){
            int i=(e-reach::west)/600+k%20,j=(n-reach::south)/600+k/20,id=j*reach::columns+i;
            int z=16+16*k;
            auto& entry=data->table[id];entry.extended=true;
            entry.packed=word(z);entry.raw=word(z+4);entry.wet=word(z+8);entry.turfBytes=word(z+12);
            check(offset+entry.packed+entry.turfBytes<=file.size(),"bad directory");
            entry.block=d+offset;offset+=entry.packed;
            if(entry.turfBytes){entry.turf=d+offset;offset+=entry.turfBytes;}
            if(!entry.packed||k%20<5||k%20>15||k/20<5||k/20>15)continue;
            auto page=std::make_shared<reach::Page>();
            check(page->load(*data,id),"page inflate");
            for(const auto& span:entry.spans){
                Mesh discard;
                reach::crossing::build(span,discard,land,*page,false,nullptr,&page->deck[span.kind]);
                ++decks;
                for(int s=-1;s<=1;++s)for(int t=-1;t<=1;++t){
                    if((s||t)&&reach::valid(i+s,j+t))data->table[id+t*reach::columns+s].neighbouringDecks|=1u<<(4-s-3*t);
                }
            }
            window.cache[window.slot(i,j)]=std::move(page);++pages;
        }
        check(offset==file.size(),"extra bytes in pages");
        window.data=std::move(data);
        for(int pass=0;pass<18;++pass){
            Vec3 eye{float(e+6300+650*((pass%3)-1)),float(n+6300+650*((pass/3)%3-1)),280.f};
            if(auto p=window.find(eye.x,eye.y))eye.z=p->height(eye.x,eye.y,land)+145.f;
            out.clear();
            auto tally=network.draw(out,land,window,local,eye,{0,0,-1},pass*201.342,{},nullptr,bool(pass%2));
            total[0]+=tally.road;total[1]+=tally.trains;total[2]+=tally.people;total[3]+=tally.horses;
            total[4]+=tally.bikes;total[5]+=tally.dogs;
            for(auto& v:out)check(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z+v.c.x+v.c.y+v.c.z),"non-finite vertex");
            vertices+=out.size();++calls;
        }
    }
    std::cout<<"Tiles "<<count<<" pages "<<pages<<" bridge spans "<<decks<<" draw calls "<<calls<<" vertices "<<vertices<<"\n";
    std::cout<<"Road, trains, walkers, horses, bikes, dogs";
    for(auto v:total)std::cout<<" "<<v;
    std::cout<<"\n";
    check(total[0]&&vertices,"no road traffic rendered");
    return 0;
}
int main(int argc,char** argv){
    try{
        if(argc<4)throw std::runtime_error("usage: draw OriginalResources XC/Journeys.bin XC/selected.pages ...");
        return test(argv[1],argv[2],argc-3,argv+3);
    }catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}
