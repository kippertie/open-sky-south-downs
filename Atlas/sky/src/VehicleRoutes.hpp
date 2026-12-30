#pragma once
// Additional OSM traffic, © OpenStreetMap contributors, ODbL 1.0.
// XC/Journeys.bin is independent of the original SDMOVE01/02 file. Its
// immutable 2 km directory lets cameras seek arbitrarily in time and space.
#include "XCGrid.hpp"
#include <cerrno>
#include <vector>

namespace county {
template<bool outer> struct JourneyTable {
    static constexpr int pitch=2000;
    static constexpr int edgeWest=outer?gb::west:xc::west,edgeSouth=outer?gb::south:xc::south;
    static constexpr int edgeEast=outer?gb::east:xc::east,edgeNorth=outer?gb::north:xc::north;
    static constexpr int width=(edgeEast-edgeWest+pitch-1)/pitch;
    static constexpr int height=(edgeNorth-edgeSouth+pitch-1)/pitch;
    static constexpr int cells=width*height;
    static constexpr float pace[]={0,29.8,24.5,18.5,15.8,14.3,12.,9.,6.,1.31,1.18,5.2,1.25,0,1.77,0,32.};

    struct Header {
        char magic[8];
        int32_t west,south;
        uint32_t columns,rows,links,lines,points;
    };
    struct Record {
        uint32_t first,number,key;
        uint16_t kind,one;
        float speed,minX,minY,maxX,maxY;
    };
    struct Node {
        float x,y,arc,seconds;
        // The XC transport masks use these same OSM centre lines.
        static constexpr int visibility=255,lane=0;
    };
    static_assert(sizeof(Header)==36 && sizeof(Record)==36 && sizeof(Node)==16);
    static int col(double x){return std::clamp(int((x-edgeWest)/pitch),0,width-1);}
    static int row(double y){return std::clamp(int((y-edgeSouth)/pitch),0,height-1);}
    static int cell(double x,double y){return row(y)*width+col(x);}
    static bool validKind(unsigned kind){return kind<=16 && pace[kind]>0;}

    // Use the same cornering and acceleration limits for the legacy load
    // and offline XC bake. The runtime never rebuilds the XC speed profiles.
    template<class Point>
    static bool schedule(Point* p,int n,int kind,float speed,std::vector<float>& caps){
        caps.assign(n,speed);
        p[0].arc=p[0].seconds=0.f;
        for(int j=1;j<n;++j){
            auto& a=p[j-1];auto& b=p[j];
            float delta=std::hypot(b.x-a.x,b.y-a.y);
            if(!(delta>.1f&&delta<190.f))return false;
            b.arc=a.arc+delta;
            if(j>1&&kind<=8){
                auto& prev=p[j-2];
                float len=a.arc-prev.arc;
                float bend=std::hypot((a.x-prev.x)/len-(b.x-a.x)/delta,
                                      (a.y-prev.y)/len-(b.y-a.y)/delta);
                caps[j-1]=std::clamp(std::sqrt(1.28f*(len+delta)/std::max(.01f,bend)),3.65f,speed);
            }
        }
        for(int j=n-2;j>=0;--j){
            float lim=caps[j+1];
            caps[j]=std::min(caps[j],std::sqrt(lim*lim+3.5f*(p[j+1].arc-p[j].arc)));
        }
        for(int j=1;j<n;++j){
            float ds=p[j].arc-p[j-1].arc,lim=caps[j-1];
            caps[j]=std::min(caps[j],std::sqrt(lim*lim+3.5f*ds));
            p[j].seconds=p[j-1].seconds+2*ds/(caps[j]+lim);
            if(!(p[j].seconds>p[j-1].seconds))return false;
        }
        return true;
    }

    std::shared_ptr<const xc::Mapping> file;
    Header header{};
    const uint32_t* offsets=nullptr;
    const uint32_t* refs=nullptr;
    const Record* routes=nullptr;
    const Node* nodes=nullptr;

    bool load(const std::string& path){
        *this=JourneyTable{};
        // A standalone original scenery installation has no XC traffic survey.
        if(::access(path.c_str(),F_OK)<0)return errno==ENOENT;
        auto mapped=std::make_shared<xc::Mapping>();
        if(!mapped->load(path,sizeof(Header)+4*(cells+1),1ull<<30))return false;
        const auto* src=mapped->data();
        std::memcpy(&header,src,sizeof header);
        const auto& h=header;
        const size_t expected=sizeof(Header)+4ull*(cells+1)+4ull*h.links+
                              sizeof(Record)*uint64_t(h.lines)+sizeof(Node)*uint64_t(h.points);
        if(std::memcmp(h.magic,outer?"OSGBMV01":"OSXCMV01",8)||h.west!=edgeWest||h.south!=edgeSouth||
           h.columns!=width||h.rows!=height||!h.lines||h.links<h.lines||
           h.lines>2000000||h.links>12000000||h.points>32000000||
           expected!=mapped->size())return false;
        auto index=reinterpret_cast<const uint32_t*>(src+sizeof(Header));
        auto links=index+cells+1;
        auto lines=reinterpret_cast<const Record*>(links+h.links);
        if(index[0]||index[cells]!=h.links)return false;
        for(int i=0;i<cells;++i){
            if(index[i]>index[i+1]||index[i+1]>h.links)return false;
            for(uint32_t j=index[i];j<index[i+1];++j){
                if(links[j]>=h.lines||(j>index[i]&&links[j-1]>=links[j]))return false;
            }
        }
        // Directory validation touches no polyline pages. Reject malformed
        // records before any pointer arithmetic on the camera thread.
        uint32_t pos=0;
        for(uint32_t i=0;i<h.lines;++i){
            const auto& r=lines[i];
            if(!validKind(r.kind)||r.one>1||r.first!=pos||r.number<2||r.number>65535||
               r.number>h.points-pos||!(r.speed>.5f&&r.speed<45.f)||
               !(r.minX>=edgeWest&&r.minX<=r.maxX&&r.maxX<=edgeEast&&
                 r.minY>=edgeSouth&&r.minY<=r.maxY&&r.maxY<=edgeNorth))return false;
            pos+=r.number;
        }
        if(pos!=h.points)return false;
        file=std::move(mapped);offsets=index;refs=links;routes=lines;
        nodes=reinterpret_cast<const Node*>(lines+h.lines);
        return true;
    }

    template<class Visit>
    void nearby(double x,double y,Visit visit)const{
        if(!file)return;
        // Mainline trains, full consist and maximum vertex spacing.
        constexpr double pad=3100;
        std::vector<uint32_t> keys;
        for(int j=row(y-pad);j<=row(y+pad);++j){
            int lo=j*width+col(x-pad),hi=j*width+col(x+pad);
            keys.insert(keys.end(),refs+offsets[lo],refs+offsets[hi+1]);
        }
        std::sort(keys.begin(),keys.end());
        keys.erase(std::unique(keys.begin(),keys.end()),keys.end());
        for(auto k:keys)visit(routes[k],nodes+routes[k].first);
    }
};
using VehicleRoutes=JourneyTable<false>;
using AtlasRoutes=JourneyTable<true>;
} // namespace county
