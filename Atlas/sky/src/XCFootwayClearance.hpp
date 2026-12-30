#pragma once
// Shared by the close crop pass and static path geometry. Mapping
// from © OpenStreetMap contributors (ODbL). Furniture designs, dimensions
// without tags and small gate openings at inferred crossings are estimates.
#include "FieldSurface.hpp"
#include "ClubSites.hpp"
#include "Ridge.hpp"
#include <cstring>

namespace xcfootways {
using ridge::XY;
using ridge::grain;
using ridge::scaled;
using ridge::quad;

enum Kind : uint8_t {
    Gate=1,Stile,Kissing,Finger,Bench,Table,Board,Marker,Grid,Chicane,
    Wire,Timber,Metal,Stone,Brick,Screen,
    Foot=21,Bridle,Track,Steps=25
};
// Unaligned little-endian records. Point uses u,v for turn and width cm.
// Way endpoints are in centimetres from page SW. Mitres are tangents of
// the half-turn, measured relative to the left normal of the way. Code
// 120 owns the worn junction patch, 126 is an isolated end, and 127
// joins a fence to the measured location of an opening. On
// fingerposts start is the signed 1/256 turn to another path and end
// chooses the colour of its badge. A zero turn means no extra arm.
struct Record {
    uint16_t x,y,u,v;
    uint8_t kind,style,size,seed;
    int8_t start,end;
};
static_assert(sizeof(Record)==14);

inline bool readable(const reach::Page& t,const reach::Entry& e){
    return !t.core&&e.tier>=1&&e.tier<=3&&e.footways.data&&
           e.footways.size<=1024*sizeof(Record)&&e.footways.size%sizeof(Record)==0;
}
inline float width(const Record& r){
    return r.size>=6?std::clamp(r.size*.1f,.76f,4.f):
        (r.kind==Track?3.12f:r.kind==Bridle?2.18f:1.37f);
}
inline bool pathNear(const reach::Page& t,const reach::Entry& e,XY p,float clearance=0.f){
    if(!readable(t,e))return false;
    p=p-XY{float(t.x),float(t.y)};
    for(unsigned i=0;i<e.footways.size;i+=sizeof(Record)){
        Record r;std::memcpy(&r,e.footways.data+i,sizeof r);
        if(r.kind<Foot)continue;
        float margin=clearance+.5f*width(r);
        XY a{r.x*.01f,r.y*.01f},b{r.u*.01f,r.v*.01f};
        if(p.x<std::min(a.x,b.x)-margin||p.x>std::max(a.x,b.x)+margin||
           p.y<std::min(a.y,b.y)-margin||p.y>std::max(a.y,b.y)+margin)continue;
        XY d=b-a,v=p-a;
        v=v-d*std::clamp(v.dot(d)/std::max(.001f,d.dot(d)),0.f,1.f);
        if(v.dot(v)<=margin*margin)return true;
    }
    return false;
}
inline bool near(const reach::Page& t,const reach::Entry& e,XY p,float radius=1.f){
    if(!readable(t,e))return false;
    p=p-XY{float(t.x),float(t.y)};
    for(unsigned i=0;i<e.footways.size;i+=sizeof(Record)){
        Record r;std::memcpy(&r,e.footways.data+i,sizeof r);
        if(r.kind>=Foot)break; // trail strips always follow the solids
        XY a{r.x*.01f,r.y*.01f},v=p-a;
        if(r.kind<=Chicane){
            float d=radius+(r.kind==Gate||r.kind==Kissing||r.kind==Grid||r.kind==Chicane?std::max(1.6f,.011f*r.v):1.23f);
            if(v.dot(v)<=d*d)return true;
        }else{
            XY d=XY{r.u*.01f,r.v*.01f}-a;
            v=v-d*std::clamp(v.dot(d)/std::max(.001f,d.dot(d)),0.f,1.f);
            if(v.dot(v)<=(radius+.22f)*(radius+.22f))return true;
        }
    }
    return false;
}

struct Surface {
    const reach::Page& t;
    const Land& land;
    bool club;
    float z(XY p)const{
        if(p.x<t.x||p.x>t.x+600||p.y<t.y||p.y>t.y+600)return t.height(p.x,p.y,land);
        return float(fieldroll::floorAt(t,p.x,p.y,land));
    }
    bool free(XY p,bool access=false)const{
        auto i=t.cell(p.x,p.y);
        unsigned q=t.map[i],road=(q>>8)&255;
        if((q&255)<131||(q>>31)||road==44||(!t.built.empty()&&t.built[i].roof>10))return false;
        if(road>74&&(!access||road==104||road==138||road>155))return false;
        return !club||!airdrome::keepClear(p.x,p.y);
    }
};

// Small gaps at the ends of screened council lines can be clipping
// artefacts. Keep a faint visual transition only when a projection
// of this segment hits the interior of another mapped path. Do not
// extend along an ambiguous parallel line or through an obstacle.
inline float extend(const Surface& ground,const reach::Entry* entry,XY& p,XY direction,float length){
    if(!entry||length<4.f)return 0.f;
    auto& t=ground.t;
    const auto bytes=entry->footways;
    auto cross=[](XY a,XY b){return a.x*b.y-a.y*b.x;};
    float gap=std::min(16.f,.5f*length);
    bool meets=false;
    for(unsigned i=0;i<bytes.size;i+=sizeof(Record)){
        Record r;std::memcpy(&r,bytes.data+i,sizeof r);
        if(r.kind<Foot||r.kind>Track||(r.style&64)||
           r.x>60000||r.y>60000||r.u>60000||r.v>60000)continue;
        XY a{t.x+r.x*.01f,t.y+r.y*.01f},b{t.x+r.u*.01f,t.y+r.v*.01f};
        XY v=b-a;
        float turn=cross(direction,v);
        if(turn*turn<.132f*v.dot(v)+.001f)continue;
        float distance=cross(a-p,v)/turn,part=cross(a-p,direction)/turn;
        if(distance<.15f||distance>gap||part<0||part>1)continue;
        gap=distance;meets=true;
    }
    if(!meets)return 0.f;
    int count=int(std::ceil(gap/.67f));
    float h=ground.z(p);
    for(int j=0;j<=count;++j){
        XY at=p+direction*(gap*(float(j)/count));
        int i=t.cell(at.x,at.y);
        if(at.x<t.x+1||at.y<t.y+1||at.x>t.x+599||at.y>t.y+599||
           !ground.free(at)||!t.map[i]||((t.map[i]>>16)&255)>15||
           (!t.built.empty()&&(t.built[i].roof||t.built[i].surface!=128))||
           near(t,*entry,at,.53f))return 0.f;
        float z=ground.z(at);
        if(std::abs(z-h)>.44f*gap/count)return 0.f;
        h=z;
    }
    p=p+direction*gap;
    return gap;
}
// Width of the clear passage through the crop. The verge cards are
// placed outside this line, and the dynamic stalks bend away from it.
inline float tread(const Record& r){
    float span=width(r);
    unsigned mat=r.style&15;
    if(mat==1||mat==12||r.kind==Steps)return .508f*span;
    if(r.kind==Track&&span>=1.8f)return std::clamp(.425f*span,1.12f,1.62f);
    if(r.style&64)return std::clamp(.287f*span,.248f,.81f);
    return std::clamp((mat==3?.316f:.354f)*span,.266f,1.42f);
}
inline float tipRun(const Record& r,float length,float radius){
    return (r.style&192)==192?
        std::min(.43f*length,6.7f+4.3f*grain(r.seed+57)):
        std::min(.3f*length,1.46f*radius);
}
// Active area is the final 90 metres of FieldLife plus a gutter for
// leaf spread. The index holds only values copied from loaded pages.
// No pointers into the streaming window survive a frame boundary.
struct StalkClearance {
    static constexpr int bins=16,cell=12,span=bins*cell;
    struct Edge {
        XY a,u;
        float length,half,fade,start,end,west,south,variation;
    };
    struct Ref {int id,next;};
    struct Growth {float amount=1.f; XY lean{}; float shoulder=0.f;};
    static constexpr float fringe=1.43f;
    std::array<int,bins*bins> head;
    std::vector<Edge> edge;
    std::vector<Ref> links;
    XY origin{};
    void reset(float x,float y){
        origin={std::floor(x)-span*.5f,std::floor(y)-span*.5f};
        head.fill(-1);edge.clear();links.clear();
    }
    void page(const reach::Page& t,const Land& land,const reach::Entry& entry){
        if(!readable(t,entry)||!t.relief.draw||!t.facade.draw||
           t.x>origin.x+span||t.y>origin.y+span||t.x+600<origin.x||t.y+600<origin.y||
           t.map.size()!=reach::texels)return;
        Surface ground{t,land,airdrome::tile(t.x,t.y)};
        auto bytes=entry.footways;
        for(unsigned i=0;i<bytes.size;i+=sizeof(Record)){
            Record r;std::memcpy(&r,bytes.data+i,sizeof r);
            if(r.kind<Foot||r.kind>Steps||r.kind==24||r.x>60000||r.y>60000||r.u>60000||r.v>60000)continue;
            XY a{t.x+r.x*.01f,t.y+r.y*.01f},b{t.x+r.u*.01f,t.y+r.v*.01f};
            if(std::max(a.x,b.x)<origin.x-20.f||std::min(a.x,b.x)>origin.x+span+20.f||
               std::max(a.y,b.y)<origin.y-20.f||std::min(a.y,b.y)>origin.y+span+20.f)continue;
            float length=(b-a).length();
            if(length<.21f)continue;
            XY u=(b-a)*(1.f/length);
            bool start=r.start==126,end=r.end==126;
            if((r.style&192)==192){
                if(start&&extend(ground,&entry,a,u*(-1.f),length)>0)start=false;
                if(end&&extend(ground,&entry,b,u,length)>0)end=false;
            }
            length=(b-a).length();
            float half=tread(r),fade=.31f+.117f*half;
            float variation=(r.style&192)==192?.52f:(r.style&15)==1?.028f:r.kind==Track?.105f:.285f;
            float extent=half*(1.f+.5f*variation)+fringe+.057f;
            float x=std::min(a.x,b.x)-origin.x-extent,y=std::min(a.y,b.y)-origin.y-extent;
            float s=std::max(a.x,b.x)-origin.x+extent,h=std::max(a.y,b.y)-origin.y+extent;
            if(x>=span||y>=span||s<0||h<0)continue;
            float taper=1.f/tipRun(r,length,.76f*width(r));
            int id=int(edge.size());
            edge.push_back({a,u,length,half,fade,start?taper:0.f,end?taper:0.f,float(t.x),float(t.y),variation});
            for(int j=std::max(0,int(y/cell));j<=std::min(bins-1,int(h/cell));j++)
             for(int k=std::max(0,int(x/cell));k<=std::min(bins-1,int(s/cell));k++){
                // Cull unused cells on the inside of a long diagonal.
                XY middle=origin+XY{(k+.5f)*cell,(j+.5f)*cell};
                if(std::abs((middle-a).dot(u.left()))>extent+.708f*cell)continue;
                auto& idx=head[j*bins+k];
                links.push_back({id,idx});idx=int(links.size()-1);
             }
        }
    }
    void gather(const reach::Window& window,const Land& land,float x,float y){
        reset(x,y);
        if(!window.data||(x>span*.5f&&x<24000-span*.5f&&y>span*.5f&&y<9000-span*.5f))return;
        for(auto& p:window.cache){
            if(!p||p->id<0||size_t(p->id)>=window.data->table.size())continue;
            page(*p,land,window.data->table[p->id]);
        }
    }
    // Find the strongest local cut at each final root after the drill
    // row and wind offsets. Preserve all original South Downs plots.
    Growth growth(float x,float y)const{
        Growth result;
        if(edge.empty()||(x>=0&&x<24000&&y>=0&&y<9000))return result;
        XY p{x,y},o=p-origin;
        if(o.x<0||o.x>=span||o.y<0||o.y>=span)return result;
        int bin=int(o.x/cell)+bins*int(o.y/cell);
        float wear=1.f;
        for(int i=head[bin];i>=0;i=links[i].next){
            auto& a=edge[links[i].id];
            if(x<a.west||x>=a.west+600||y<a.south||y>=a.south+600)continue;
            XY v=p-a.a;
            float run=std::clamp(v.dot(a.u),0.f,a.length);
            v=v-a.u*run;
            float d2=v.dot(v);
            float limit=a.half*(1.f+.5f*a.variation)+fringe;
            if(d2>=limit*limit)continue;
            float fraction=1.f;
            if(a.start)fraction=std::min(fraction,run*a.start);
            if(a.end)fraction=std::min(fraction,(a.length-run)*a.end);
            // Sample in world coordinates so elbows and neighbouring
            // pages agree. The two banks need not be equally trampled.
            if(wear> .51f)wear=elements::turfPatch(x*.491f,y*.491f)-.5f;
            float half=a.half*(.16f+.84f*fraction)*(1.f+wear*a.variation);
            if(d2<=half*half)return {0.f,{}};
            float d=std::sqrt(d2),w=(d-half)/a.fade;
            result.shoulder=std::max(result.shoulder,elements::ease(1.f-(d-half)/fringe));
            if(w<result.amount){result.amount=w;result.lean=v*((1.f-w)/d);}
        }
        return result;
    }
};
} // namespace xcfootways
