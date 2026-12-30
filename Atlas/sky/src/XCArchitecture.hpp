#pragma once
#include "XCStructures.hpp"
#include <cerrno>
#include <fstream>
#include <utility>

// Compact, immutable architecture records. The same index serves scenery,
// off-camera shadows and the flight thread without paging any geometry.
namespace xc::architecture {
enum Kind:uint8_t { Belfry=1,Spire,Lantern,Nave,Screen,Keep,Round,Cooler,Hall,Chapter,Cloister,Cupola };
enum Flag:uint8_t { Static=1,Replace=2,Stone=4,Major=8,Survey=16,Aisled=32,Rose=64 };
struct Site {
    float x,y,angle,length,width,eave,high;
    uint8_t kind,flags,palette,reserved;
    uint32_t seed;
};
static_assert(sizeof(Site)==36);
struct Mask {
    int page;
    float x,y,c,s,l,w;
    bool contains(double X,double Y)const{
        double dx=X-x,dy=Y-y;
        return std::abs(dx*c+dy*s)<=l&&std::abs(dy*c-dx*s)<=w;
    }
};
struct Masks {
    const Mask* first=nullptr;
    const Mask* last=nullptr;
    bool contains(double x,double y)const{
        for(auto m=first;m!=last;++m)if(m->contains(x,y))return true;
        return false;
    }
};
class Index {
    static int id(double x,double y){
        if(!(x>=west&&x<east&&y>=south&&y<north))return -1;
        return int((x-west)/600.)+((east-west)/600)*int((y-south)/600.);
    }
    static int key(const Site& s){return id(s.x,s.y);}
    std::vector<Mask> masks;
    void addMask(const Site& s){
        // Only suppress a stock roof when its own centre is inside one
        // of the measured replacement masses. A belfry alone leaves the
        // ordinary church underneath it, with its original contacts.
        // At the two large courtyard complexes a stock rectangle can
        // have its centre inside a narrow light well or covered walk.
        // Allow for that gap so it does not bridge the measured court.
        float edge=(s.flags&Major)?(s.kind==Hall?((s.flags&Stone)?5.4f:3.9f):1.65f):.72f;
        Mask m{0,s.x,s.y,std::cos(s.angle),std::sin(s.angle),
               .5f*s.length+edge,.5f*s.width+edge};
        int l=int(std::floor((s.x-110.-west)/600.)),r=int(std::floor((s.x+110.-west)/600.));
        int b=int(std::floor((s.y-110.-south)/600.)),t=int(std::floor((s.y+110.-south)/600.));
        for(int j=b;j<=t;++j)for(int i=l;i<=r;++i)
            if((m.page=id(west+600*i,south+600*j))>=0)masks.push_back(m);
    }
public:
    std::vector<Site> sites;
    Masks replacements(double x,double y)const{
        if(masks.empty()||xc::structures::legacy(x,y))return {};
        int k=id(x,y);
        auto p=std::lower_bound(masks.begin(),masks.end(),k,[](const Mask& m,int h){return m.page<h;});
        if(p==masks.end()||p->page!=k)return {};
        auto q=p+1;
        while(q!=masks.end()&&q->page==k)++q;
        return {&*p,&*p+(q-p)};
    }
    template<class Use> void visit(double x,double y,Use use)const{
        int k=id(x,y);
        if(k<0)return;
        auto p=std::lower_bound(sites.begin(),sites.end(),k,[](const Site& s,int h){return key(s)<h;});
        for(;p!=sites.end()&&key(*p)==k;++p)use(*p);
    }
    bool load(const std::string& path){
        return load(path,[](const Site&){return false;});
    }
    template<class Replaced> bool load(const std::string& path,Replaced replaced){
        sites.clear();masks.clear();
        std::ifstream file(path,std::ios::binary|std::ios::ate);
        if(!file)return errno==ENOENT; // Optional in older or partial XC builds.
        auto size=file.tellg();
        file.seekg(0);
        char magic[8];uint32_t version,n;
        if(!file.read(magic,8)||std::memcmp(magic,"OSXCARCH",8)||
           !file.read((char*)&version,4)||version!=1||!file.read((char*)&n,4)||
           !n||n>50000||size!=std::streamoff(16+n*sizeof(Site)))return false;
        std::vector<Site> records(n);
        if(!file.read((char*)records.data(),n*sizeof(Site)))return false;
        for(const auto& s:records){
            // A development build can contain a connected subset of
            // the full survey. Validate each record before subsetting.
            if(!(s.x>=-502000&&s.x<=198000&&s.y>=-108000&&s.y<=1192000&&
                 std::abs(s.angle)<=6.29f&&s.length>=2.5f&&s.length<=164.f&&
                 s.width>=2.5f&&s.width<=100.f&&s.eave>=2.5f&&s.eave<=s.high&&s.high<=145.f&&
                 s.kind>=Belfry&&s.kind<=Cupola&&s.palette<=4&&s.flags<128&&!s.reserved)||
               (s.palette==4&&(s.kind!=Belfry&&s.kind!=Nave))||
               xc::structures::legacy(s.x,s.y)||
               (s.kind!=Cooler&&s.high-s.eave<.25f)||
               (s.kind==Cooler&&(s.width<50.f||s.high<60.f||!(s.flags&Static))))return false;
        }
        for(const auto& s:records)if(xc::index(s.x,s.y)>=0){
            if((s.kind==Spire||s.kind==Belfry)&&replaced(s))continue;
            sites.push_back(s);
            if(s.flags&Replace)addMask(s);
        }
        std::stable_sort(sites.begin(),sites.end(),[](const Site& a,const Site& b){return key(a)<key(b);});
        std::stable_sort(masks.begin(),masks.end(),[](const Mask& a,const Mask& b){return a.page<b.page;});
        return true;
    }
};

// Shared meridian of the flared cooling shell. The short, open diagonal
// legs sit between the lower concrete pond and the start of the shell.
constexpr int sections=8;
inline double shellHeight(const Site& s,int i){
    constexpr double h[]={.077,.155,.267,.397,.532,.652,.766,.89,1.};
    return h[i]*s.high;
}
inline double shellRadius(const Site& s,int i){
    double r=.5*s.width;
    constexpr double profile[]={.982,.898,.802,.71,.645,.608,.602,.617,.654};
    constexpr double willington[]={.982,.884,.784,.702,.627,.599,.604,.637,.708};
    return r*(s.width<70.?willington:profile)[i];
}
} // namespace xc::architecture
