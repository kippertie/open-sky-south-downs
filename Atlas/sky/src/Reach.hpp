#pragma once
#include "Mesh.hpp"
#include "Fieldwork.hpp"
#include "XCGrid.hpp"
#include "RoadGrade.hpp"
#include "Carriageways.hpp"
#include "PilotSites.hpp"
#include "PlacesRecords.hpp"
#include <array>
#include <memory>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <fstream>

// Page coordinates use the same metre origin as the flight model. North is
// positive, including in the atlas. A page includes an 8 m gutter on each side.
namespace reach {
constexpr int oldRows=67,armColumns=48,west=gb::west,south=gb::south,size=600,side=308,ring=11;
constexpr int columns=(gb::east-west)/size,rows=(gb::north-south)/size;
constexpr int slots=ring*ring,texels=side*side;
inline bool valid(int i,int j){
    return i>=0&&i<columns&&j>=0&&j<rows&&gb::detailed(west+i*600+300,south+j*600+300);
}
inline bool contains(double x,double y){
    return x>=west&&x<gb::east&&y>=south&&y<gb::north&&valid(int(x-west)/600,int(y-south)/600);
}
inline bool original(double x,double y){
    return x>=-42000&&x<66000&&y>=-16200&&y<44400&&(x< -13200||y<24000);
}
// Three short strips with shared source gutters. The extension adds 720
// texture rows, avoiding a 79 km blank region in graphics memory.
inline std::pair<float,float> atlas(float x,float y){
    float i=std::clamp(.1f*(x+42000.f),.5f,10799.5f);
    float j=std::clamp(.1f*(24000.f-y),.5f,3999.5f);
    if(y>=24000&&x< -13200){
        float v=std::clamp(.1f*(44400.f-y),.5f,2039.5f);
        int stripe=int(v)/680;
        i=20+stripe*2920+std::min(i,2879.5f);j=4020+v-stripe*680;
    }
    return {i,j};
}
struct Span{uint32_t id;unsigned char type,kind;float width;std::vector<Vec3> points;bool profiled=false;};
struct LocalBytes{const uint8_t* data=nullptr;uint32_t size=0;};
#include "AtlasRelief.hpp"
#include "AtlasPlots.hpp"
#include "AtlasAccess.hpp"
#include "AtlasPavements.hpp"
struct Entry{
    LocalBytes streets,footways,wild,native,homes,beds;
    uint8_t tier=0;
    uint16_t surveyed=0;
    const PlotInfo* plots=nullptr;
    const uint8_t *notes=nullptr;
    const uint8_t *block=nullptr,*turf=nullptr;
    size_t start=0;
    uint32_t packed=0,raw=0,wet=0,turfBytes=0;
    bool extended=false;
    std::vector<Span> spans;uint16_t neighbouringDecks=0;};
#include "PlayingFields.hpp"
struct Region{
    PlayingFields pitches;
    carriageway::Guide paint;
#ifndef OPEN_SKY_GENERATE_DONORS
    // Alias the immutable landmark index across background page decoding.
    std::shared_ptr<const xc::places::Atlas> landmarks;
#endif
    std::array<xc::Mapping,4> local;
    std::vector<std::unique_ptr<xc::Mapping>> ridges,homes,environs;
    bool loadEnvirons(const std::string&);
    xc::Mapping grounds;
    Access access;
    Pavements pavements;
    std::vector<PlotInfo> plotPages;
    bool loadPlots(const std::string&);
    bool loadHomes(const std::string&);
    bool loadRidges(const std::string&);
    bool loadDetail(const std::string& root);
    std::array<xc::Mapping,xc::tiles.size()+gb::additional> extensions;
    bool loadOriginal(const std::string&);
    std::vector<Entry> table;
    std::vector<uint32_t> offsets;
    std::vector<unsigned char> fields;
    std::vector<unsigned char> bytes;
    bool load(const std::string& root);
};
using Deck=std::array<std::vector<RoadGrade::Triangle>,3>;
struct Layer{
    pilotveg::Sites woody;
    Mesh mesh;
    std::vector<uint32_t> morph;
    uint64_t serial=0;
    // The tail contains only low planting, drip lines and domestic props.
    // Its 300 m fade is independent of the long-lens window range.
    uint32_t feet=0;
    float step=0;
    bool draw=false;
};
#include "AtlasClearance.hpp"
// Every input here is fixed before publication. Both the foreground and
// the asynchronous builder consume the same survey, including future fields.
// Mutable GPU state and output meshes live only in the derived page.
struct PageSurvey{
    PlayingFields::Block pitches;
    const carriageway::Guide* paint=nullptr;
    int id=-1,x=0,y=0;
    // Mapped centre lines are stored once at the segment midpoint.
    // Each adjoining survey needs a narrow strip of the same records.
    std::array<LocalBytes,9> adjoining{};
    bool core=false,river=false;
    unsigned links=0;
    std::shared_ptr<const Native> native;
    const uint8_t *dwelling=nullptr,*notes=nullptr;
    uint16_t surveyed=0;
    const PlotInfo* plots=nullptr;
    std::vector<uint8_t> groundUse;
    int plotKind(int i)const{return groundUse.empty()?0:groundUse[i];}
    // A bare-earth raster has no undercuts or overhangs. Where a model
    // carries the whole surface of a stack, restore water below the mesh
    // in collision queries, low-level relief and the near shore texture.
    struct Inlet { float x,y,c,s,l,w; };
    std::vector<Inlet> inlets;
    float inlet(float a,float b)const{
        float s=0.f;
        for(auto& r:inlets){
            float p=a-r.x,q=b-r.y;
            float edge=std::min(r.l-std::abs(p*r.c+q*r.s),r.w-std::abs(q*r.c-p*r.s));
            s=std::max(s,std::min(1.f,(edge+3.75f)/3.75f));
        }
        return s;
    }
    float pitch()const{return native?2.5f:river?5.f:10.f;}
    std::vector<unsigned char> source;
    std::vector<uint32_t> map;
    std::vector<fieldwork::Track> work;
    std::vector<Vec3> grazing,walk;
    // Low byte is 3 bits of use and 5 bits of bearing. High byte is
    // distance to the boundary in metres, clamped at 31.
    std::vector<uint16_t> pasture;
    // Optional two-metre field modulation, 128 neutral. It takes the
    // unused blue component on upload. Physical roof heights stay on
    // the CPU for road, house and field clearance.
    std::vector<uint8_t> cultivation;
    // Extra Metal plot channels, independent of the CPU survey, crop
    // shelter and water reflections. Omit the plane in open countryside.
    // Heights use eighths of a metre. 128 is neutral, 1 is a parking
    // surface and 129..255 represent increasing residential influence.
    struct Built {uint8_t roof,surface;};
    std::vector<Built> built;
    FrontIndex fronts;
    std::vector<DoorPath> paths;
    WalkRange paving;
    int cell(float a,float b)const{
        // The survey starts eight metres west and south of the page.
        // Translate into that apron before rounding. Truncating a negative
        // local offset first samples the next cell on one side of a join.
        int u=std::clamp(int((a-x)*.5f+4.f),0,side-1),v=std::clamp(int((b-y)*.5f+4.f),0,side-1);
        return v*side+u;
    }
    float z[61*61]{};
    // Signed millimetres at the same grid nodes as the near relief. The
    // immutable corrections are shared by background scenery builds.
    std::shared_ptr<const std::vector<int16_t>> formation;
    float surveyHeight(float u,float v)const;
    float bedHeight(float u,float v)const;
};
struct Page : PageSurvey {
    bool loadRidge(const Region&);
    void formWays(const Entry&);
    bool houses(const Entry&);
    float nodeHeight(float a,float b,const Land&)const;
    void copySurvey(const Page& sourcePage){
        static_cast<PageSurvey&>(*this)=sourcePage;
    }
    // Only the intermittent road, foot and rail bridge faces in this page.
    Deck deck;bool bridgeNeighbour=false;
    Layer relief,life,facade;
    bool load(const Region& region,int i);
    uint32_t at(float a,float b)const{
        return map[cell(a,b)];
    }
    float height(float a,float b,const Land& land)const;
};
struct Window{
    std::shared_ptr<Region> data;
    struct Base {int first,count;};
    std::vector<std::vector<Base>> foundations;
    // Metal keeps an indexed CPU copy only for the edge morph. When
    // empty the foundation spans address the full software mesh directly.
    std::vector<uint32_t> foundationIndices;
    std::array<std::shared_ptr<Page>,slots> cache{};
    // Up to seven pages along each incoming edge. The outer corners
    // are beyond draw range and can continue to trickle in after a turn.
    static constexpr int strip=7;
    std::array<std::shared_ptr<Page>,2*strip> incoming{};
    int nextIncoming(Vec3 eye,int& slot);
    static std::shared_ptr<Page> decode(const Region&,int);
    uint64_t seq=0;
    int lastX=-999,lastY=-999;
    unsigned faults=0;
    bool pending=false;
    // One nearby candidate, selected independently of actual visibility.
    int nextSlot=-1,nextPart=0;
    inline static int slot(int i,int j){return (j%ring)*ring+i%ring;}
    const Page* find(float x,float y)const{
        if(!data||!contains(x,y))return nullptr;
        int i=int(x-west)/size,j=int(y-south)/size;
        auto p=cache[slot(i,j)].get();
        return p&&p->id==j*columns+i?p:nullptr;
    }
    void update(const Land& land,Vec3 eye,Vec3 front,Vec3 right,Vec3 up,float th,float tv,const Mesh* ground=nullptr,float buildingScale=1.f);
};
}
