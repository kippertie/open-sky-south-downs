#pragma once
#include "Mesh.hpp"
#include "RoadGrade.hpp"
#include "PilotSites.hpp"
#include <array>
#include <memory>
#include <vector>
#include <cstdint>

// Page coordinates use the same metre origin as the flight model. North is
// positive, including in the atlas. A page includes an 8 m gutter on each side.
namespace reach {
constexpr int columns=180,oldRows=67,armColumns=48,rows=101,west=-42000,south=-16200,size=600,side=308,ring=11;
constexpr int slots=ring*ring,texels=side*side;
inline bool valid(int i,int j){
    return i>=0&&i<columns&&j>=0&&j<rows&&(j<oldRows||i<armColumns);
}
inline bool contains(double x,double y){
    return x>=west&&x<66000&&y>=south&&y<44400&&(x< -13200||y<24000);
}
// Three short strips with shared source gutters. The extension adds 720
// texture rows, avoiding a 79 km blank region in graphics memory.
inline std::pair<float,float> atlas(float x,float y){
    float i=std::clamp(.1f*(x-west),.5f,10799.5f);
    float j=std::clamp(.1f*(24000.f-y),.5f,3999.5f);
    if(y>=24000&&x< -13200){
        float v=std::clamp(.1f*(44400.f-y),.5f,2039.5f);
        int stripe=int(v)/680;
        i=20+stripe*2920+std::min(i,2879.5f);j=4020+v-stripe*680;
    }
    return {i,j};
}
struct Span{uint32_t id;unsigned char type,kind;float width;std::vector<Vec3> points;bool profiled=false;};
struct Entry{size_t start;uint32_t packed,raw,wet;std::vector<Span> spans;uint16_t neighbouringDecks=0;};
struct Region{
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
    bool draw=false;
};
struct Page{
    int id=-1,x=0,y=0;
    bool core=false,river=false;
    std::vector<unsigned char> source;
    std::vector<uint32_t> map;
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
    int cell(float a,float b)const{
        int u=std::clamp(int((a-x)*.5f)+4,0,side-1),v=std::clamp(int((b-y)*.5f)+4,0,side-1);
        return v*side+u;
    }
    float z[61*61]{};
    // Only the intermittent road, foot and rail bridge faces in this page.
    Deck deck;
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
