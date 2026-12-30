#pragma once
#include "AtlasDomain.hpp"
#include "XCStructures.hpp"
#include "XCArchitecture.hpp"
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

namespace xc {
// Read-only mapping persists after close(). Surface, wind and collision
// queries may be concurrent and are independent of the renderer's cache.
class Mapping {
    void* base=MAP_FAILED;
    size_t bytes=0;
public:
    Mapping()=default;
    Mapping(const Mapping&)=delete;
    Mapping& operator=(const Mapping&)=delete;
    ~Mapping(){if(base!=MAP_FAILED)::munmap(base,bytes);}
    const uint8_t* data() const{return static_cast<const uint8_t*>(base);}
    size_t size()const{return bytes;}
    bool load(const std::string& path,size_t expected,size_t maxBytes=0){
        if(base!=MAP_FAILED)return false;
        int fd=::open(path.c_str(),O_RDONLY|O_CLOEXEC);
        struct stat st{};
        if(fd>=0&&::fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0&&
           (maxBytes?(uint64_t(st.st_size)>=expected&&uint64_t(st.st_size)<=maxBytes):
                     (uint64_t(st.st_size)==expected))){
            bytes=size_t(st.st_size);
            base=::mmap(nullptr,bytes,PROT_READ,MAP_PRIVATE,fd,0);
        }
        if(fd>=0)::close(fd);
        if(base==MAP_FAILED)std::fprintf(stderr,"Open Sky XC: missing or invalid terrain resource %s\n",path.c_str());
        return base!=MAP_FAILED;
    }
};

#include "AtlasPlaces.hpp"
// One quantised exposure per eligible outer catchment. Coordinates
// are lattice indices, independent of weather and camera settings.
struct Donor {
    int16_t i,j,h,nx,ny,nz;
    uint16_t absorptance,latent,conduction,release,horizon[8];
};
static_assert(sizeof(Donor)==36);
class Grid {
    static constexpr int nodes=1201, cover=240;
    static constexpr size_t farHeader=28;
    Mapping backdrop, national, landuse, donors;
    uint32_t donorCount=0;
    std::array<Mapping,tiles.size()> elevation,surface;
    std::array<Mapping,gb::additional> outsideHeight,outsideCover;
    int farX=0,farY=0,farCols=0,farRows=0;
    static double heightAt(const int16_t* a,int cols,int rows,double u,double v){
        u=std::clamp(u,0.,double(cols-1));
        v=std::clamp(v,0.,double(rows-1));
        int i=std::min(int(u),cols-2),j=std::min(int(v),rows-2);
        u-=i;v-=j;
        const auto* p=a+j*cols+i;
        return .1*((1.-v)*(p[0]+u*(p[1]-p[0]))+v*(p[cols]+u*(p[cols+1]-p[cols])));
    }
public:
    uint32_t donorSize()const{return donorCount;}
    Donor donorAt(uint32_t i)const{
        Donor site{};
        if(i<donorCount)std::memcpy(&site,donors.data()+16+i*sizeof(site),sizeof(site));
        return site;
    }
    structures::Index towers;
    architecture::Index buildings;
    places::Atlas places;
    // XC geology is mandatory in the cross-country build. Reject a partial
    // pack before publishing the wider flight boundary to the simulation.
    bool load(const std::string& dir){
        if(!national.load(dir+"/../Britain/Ground.bin",560000000)||
           !landuse.load(dir+"/../Britain/Cover.bin",875000000))return false;
#ifndef OPEN_SKY_GENERATE_DONORS
        if(!donors.load(dir+"/../Britain/Donors.bin",16+sizeof(Donor),16ull+131072*sizeof(Donor)))return false;
        uint32_t count,stride;
        std::memcpy(&count,donors.data()+8,4);
        std::memcpy(&stride,donors.data()+12,4);
        if(std::memcmp(donors.data(),"OSGBMET1",8)||stride!=sizeof(Donor)||
           donors.size()!=16+uint64_t(count)*sizeof(Donor))return false;
        donorCount=count;
        int last=-1;
        for(uint32_t i=0;i<count;++i){
            auto d=donorAt(i);
            int key=(d.j+100)*512+(d.i+200);
            if(d.i< -185||d.i>88||d.j< -48||d.j>381||key<=last||d.h< -500||d.h>16000||
               d.nz<=0||d.absorptance<18000||!d.release)return false;
            last=key;
        }
#endif
        if(!backdrop.load(dir+"/Far.dtm",farHeader,farHeader+2ull*16000*16000))return false;
        std::array<int32_t,5> dims;
        std::memcpy(dims.data(),backdrop.data()+8,sizeof(dims));
        if(std::memcmp(backdrop.data(),"OSXCFAR1",8)||dims[2]!=50||
           dims[0]<0||dims[1]<0||dims[0]>700000||dims[1]>1300000||
           dims[3]<2||dims[4]<2||dims[3]>16000||dims[4]>16000||
           backdrop.size()!=farHeader+2ull*dims[3]*dims[4])return false;
        farX=dims[0]-502000;farY=dims[1]-108000;farCols=dims[3];farRows=dims[4];
        if(farX>west-18000||farY>south-18000||farX+50*(farCols-1)<east+18000||
           farY+50*(farRows-1)<north+18000)return false;
        for(size_t i=0;i<tiles.size();++i){
            const auto b=tiles[i];
            auto stem=dir+"/"+std::to_string(b.e)+"_"+std::to_string(b.n);
            if(!elevation[i].load(stem+".dtm",nodes*nodes*sizeof(int16_t))||
               !surface[i].load(stem+".air",cover*cover*4))return false;
        }
        for(int i=0;i<gb::additional;++i){
            if(!gb::available(i))continue;
            const auto b=gb::expansions[i];
            const auto stem=dir+"/../Atlas/"+std::to_string(b.e)+"_"+std::to_string(b.n);
            if(!outsideHeight[i].load(stem+".dtm",nodes*nodes*sizeof(int16_t))||
               !outsideCover[i].load(stem+".air",cover*cover*4))return false;
        }
#ifndef OPEN_SKY_GENERATE_DONORS
        if(!places.load(dir+"/../Monuments/Index.bin"))return false;
#endif
        if(!towers.load(dir+"/Structures.bin",[&](const structures::Site& p){
#ifndef OPEN_SKY_GENERATE_DONORS
            return places.find(p.x,p.y).covers(p.x,p.y,places::Vertical,1.25f);
#else
            return false;
#endif
        })){
            std::fprintf(stderr,"Open Sky Atlas: missing or invalid structures in %s\n",dir.c_str());
            return false;
        }
        if(!buildings.load(dir+"/Architecture.bin",[&](const architecture::Site& p){
#ifndef OPEN_SKY_GENERATE_DONORS
            return places.find(p.x,p.y).covers(p.x,p.y,places::Parish,.9f);
#else
            return false;
#endif
        })){
            std::fprintf(stderr,"Open Sky XC: invalid architecture in %s\n",dir.c_str());
            return false;
        }
        return true;
    }
    uint8_t nationalCover(double x,double y)const{
        const double e=x+502000,n=y+108000;
        if(!(e>=0&&e<700000&&n>=0&&n<1000000))return 0;
        const int i=int(e)/20,j=int(n)/20;
        return (landuse.data()[j*17500+i/2]>>(4*(i&1)))&7;
    }
    double farHeight(double x,double y)const{
        if(!(x>=-502000&&x<198000&&y>=-108000&&y<892000))return 0.;
        return heightAt(reinterpret_cast<const int16_t*>(national.data()),
                        14000,20000,(x+501975)*.02,(y+107975)*.02);
    }
    double height(int k,double x,double y)const{
        const auto b=tiles[k];
        return heightAt(reinterpret_cast<const int16_t*>(elevation[k].data()),nodes,nodes,
                        (x-(b.e-502000))*.1,(y-(b.n-108000))*.1);
    }
    double atlasHeight(int k,double x,double y)const{
        const auto b=gb::expansions[k];
        return heightAt(reinterpret_cast<const int16_t*>(outsideHeight[k].data()),nodes,nodes,
                        (x-(b.e-502000))*.1,(y-(b.n-108000))*.1);
    }
    const uint8_t* coverAt(double x,double y) const{
        int k=index(x,y);
        if(k<0){
            int a=gb::atlas(x,y);
            if(a>=0){
                auto b=gb::expansions[a];
                int i=std::clamp(int((x-(b.e-502000))/50.),0,cover-1);
                int j=std::clamp(int((y-(b.n-108000))/50.),0,cover-1);
                return outsideCover[a].data()+4*(i+j*cover);
            }
            static constexpr uint8_t fraction[][4]={{0,255,0,0},{9,0,85,161},{235,0,2,18},
                {5,0,219,31},{0,0,246,9},{0,0,210,45},{0,255,0,0},{0,111,132,12}};
            return fraction[nationalCover(x,y)];
        }
        const auto b=tiles[k];
        int i=std::clamp(int((x-(b.e-502000))/50.),0,cover-1);
        int j=std::clamp(int((y-(b.n-108000))/50.),0,cover-1);
        return surface[k].data()+4*(i+j*cover);
    }
};
} // namespace xc
