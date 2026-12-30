#pragma once
#include "AtlasDomain.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

// Mapped OSM supports and freestanding landmarks. Distances, colours,
// fittings and untagged heights are approximations for the simulation.
namespace xc::structures {
enum Kind:uint8_t { Tower=60,Mast,Lattice,Chimney,Tank,Wind,Pole,Lookout,Light };
enum Flag:uint8_t { TaggedHeight=1,MappedNode=2,LowArm=4,Rated=8,SurveyEstimate=16 };
struct Site {
    float x,y,h,angle,rotor;
    uint8_t kind,flags;
    uint16_t seed;
};
struct Span {
    uint32_t a,b,high;
};
static_assert(sizeof(Site)==24&&sizeof(Span)==12);
struct Page {
    int site=-1,span=-1;
    float radius=0,overhang=0;
};
inline bool legacy(double x,double y){
    return x>=-42000&&x<66000&&y>=-16200&&y<44400&&(x< -13200||y<24000);
}
inline float lateral(const Site& s){
    switch(s.kind){
        case Wind:return s.rotor+9.f;
        case Tank:case Lookout:return std::clamp(s.h*.28f,2.f,10.f);
        case Tower:return std::clamp(s.h*.19f,3.2f,10.2f);
        case Lattice:return std::clamp(s.h*.09f,2.f,7.5f);
        case Chimney:return std::clamp(s.h*.06f,1.f,5.f);
        default:return 1.6f;
    }
}

class Index {
    // Vector structures now cover every installed Atlas block. Keep the
    // original L free of duplicates with the legacy power infrastructure.
    static constexpr int west=gb::west, south=gb::south, east=gb::east, north=gb::north;
    static constexpr int width=(east-west)/600,height=(north-south)/600;
    std::vector<Page> pages;
    std::vector<int> nextSite,nextSpan;
    static int id(double x,double y){
        if(!(x>=west&&x<east&&y>=south&&y<north))return -1;
        return int((x-west)/600.)+width*int((y-south)/600.);
    }
    static bool owned(const Site& p){return gb::detailed(p.x,p.y)&&id(p.x,p.y)>=0&&!legacy(p.x,p.y);}
    static void extend(Page& p,int cell,const Site& s,float r){
        float x=std::abs(s.x-(west+(cell%width)*600+300));
        float y=std::abs(s.y-(south+(cell/width)*600+300));
        // Keep the cable's far anchor visible across a page boundary.
        float over=std::max(0.f,std::max(x,y)+r-300.f);
        p.overhang=std::max(p.overhang,over*1.415f);
        p.radius=std::max(p.radius,std::hypot(std::hypot(x,y)+r,s.h+100.f));
    }
public:
    std::vector<Site> sites;
    std::vector<Span> spans;
    const Page* page(double x,double y)const{
        int i=id(x,y);
        if(i<0||pages.empty())return nullptr;
        const auto& p=pages[i];
        return p.site>=0||p.span>=0?&p:nullptr;
    }
    template<class Post,class Wire>
    void visit(const Page& page,Post post,Wire wire)const{
        for(int i=page.site;i>=0;i=nextSite[i])post(sites[i]);
        for(int i=page.span;i>=0;i=nextSpan[i]){
            const auto& s=spans[i];
            wire(sites[s.a],sites[s.b],bool(s.high));
        }
    }
    bool load(const std::string& path){
        return load(path,[](const Site&){return false;});
    }
    template<class Covered>
    bool load(const std::string& path,Covered covered){
        std::ifstream file(path,std::ios::binary|std::ios::ate);
        if(!file)return false;
        auto size=file.tellg();
        file.seekg(0);
        char magic[8];uint32_t n,m;
        if(!file.read(magic,8)||std::memcmp(magic,"OSXCPOW1",8)||
           !file.read((char*)&n,4)||!file.read((char*)&m,4)||!n||n>4500000||m>4500000||
           size!=std::streamoff(16+sizeof(Site)*n+sizeof(Span)*m))return false;
        sites.resize(n);spans.resize(m);
        if(!file.read((char*)sites.data(),n*sizeof(Site))||
           !file.read((char*)spans.data(),m*sizeof(Span)))return false;
        pages.assign(width*height,Page{});
        nextSite.resize(n);nextSpan.resize(m);
        for(uint32_t i=0;i<n;++i){
            const auto& s=sites[i];
            if(!(s.x>=-502000&&s.x<=198000&&s.y>=-108000&&s.y<=1192000&&
                 s.h>=3&&s.h<=340&&std::abs(s.angle)<=7&&s.kind>=Tower&&s.kind<=Light&&
                 (s.kind==Wind?(s.rotor>0&&s.rotor<.47f*s.h):s.rotor==0))||
                 legacy(s.x,s.y))return false;
            // A QA build may use a connected subset of the final pack.
            if(!owned(s))continue;
            if((s.kind==Tank||s.kind==Lookout||s.kind==Chimney||s.kind==Lattice||s.kind==Mast)&&covered(s))continue;
            int k=id(s.x,s.y);
            auto& p=pages[k];
            nextSite[i]=p.site;p.site=int(i);
            extend(p,k,s,lateral(s));
        }
        for(uint32_t i=0;i<m;++i){
            const auto& s=spans[i];
            if(s.a>=n||s.b>=n||s.a==s.b||s.high>1)return false;
            const auto& a=sites[s.a];const auto& b=sites[s.b];
            if((a.kind!=Tower&&a.kind!=Pole)||(b.kind!=Tower&&b.kind!=Pole)||
               (s.high&&(a.kind!=Tower||b.kind!=Tower)))return false;
            double length=std::hypot(double(b.x)-a.x,double(b.y)-a.y);
            if(length<11.9||length>(s.high?615.1:260.1))return false;
            if(!owned(a)||!owned(b))continue;
            double x=.5*(double(a.x)+b.x),y=.5*(double(a.y)+b.y);
            if(!gb::detailed(x,y)||legacy(x,y))continue;
            int k=id(x,y);
            auto& p=pages[k];
            nextSpan[i]=p.span;p.span=int(i);
            extend(p,k,a,12.f);extend(p,k,b,12.f);
        }
        return true;
    }
};
} // namespace xc::structures
