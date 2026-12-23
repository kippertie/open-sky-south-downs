#pragma once
#include "Scene.hpp"
#include "ClubSites.hpp"
#include "Landscape.hpp"
#include "Woodland.hpp"
#include <fstream>

// Roads, rights of way and buildings from the local ODbL database. See
// Research/Ridge.md and Tools/Ridge.py. All work is done during scene load.
// The base colour and canopy exclusion rasters use the same metric strokes.
namespace ridge {
struct XY {
    float x,y;
    XY operator+(XY p) const { return {x+p.x,y+p.y}; }
    XY operator-(XY p) const { return {x-p.x,y-p.y}; }
    XY operator*(float k) const { return {k*x,k*y}; }
    XY left() const { return {-y,x}; }
    float dot(XY p) const { return x*p.x+y*p.y; }
    float length() const { return std::sqrt(dot(*this)); }
};
enum Kind { River,Stream,Hedge,Rail,Runway,Foot,Bridle,Track,Service,Lane,Road,Main,Dual,Fence };
struct Way { int kind,flags; float width; size_t first,end; };
struct House { XY p,u; float l,w; int use,style; };
struct Map {
    std::vector<Way> ways;
    std::vector<XY> points;
    std::vector<House> houses;
    bool load(const std::string &root) {
        std::ifstream f(root+"/Ridge.bin",std::ios::binary|std::ios::ate);
        if(!f || f.tellg()<16 || f.tellg()>16*1024*1024)return false;
        std::vector<unsigned char> bytes(size_t(f.tellg()));
        if(!f.seekg(0).read((char*)bytes.data(),bytes.size()))return false;
        if(std::string((const char*)bytes.data(),8)!="RDGE2601")return false;
        size_t pos=8;
        auto u8=[&](){return int(bytes[pos++]);};
        auto u16=[&](){int a=u8();return a+256*u8();};
        auto u32=[&](){unsigned a=u16();return a+65536u*u16();};
        auto point=[&](){return XY{u32()*.01f,u32()*.01f};};
        auto valid=[](XY p){return p.x<=24000 && p.y<=9000;};
        unsigned nw=u32(),nb=u32();
        if(nw>100000 || nb>100000)return false;
        ways.reserve(nw);houses.reserve(nb);points.reserve((bytes.size()-16)/8);
        for(unsigned i=0;i<nw;i++){
            if(pos+6>bytes.size())return false;
            int k=u8(),flags=u8(),width=u16(),n=u16();
            if(k>Fence || n<2 || pos+8*n>bytes.size() || width>10000)return false;
            ways.push_back({k,flags,.01f*width,points.size(),points.size()+n});
            for(int j=0;j<n;j++){
                XY p=point();if(!valid(p))return false;
                points.push_back(p);
            }
        }
        if(pos+18*nb!=bytes.size())return false;
        for(unsigned i=0;i<nb;i++){
            House h{point(),{int16_t(u16())/32767.f,int16_t(u16())/32767.f},u16()*.01f,u16()*.01f,u8(),u8()};
            if(!valid(h.p) || std::abs(h.u.dot(h.u)-1)>.001f || h.l>211 || h.w>100 || h.w<=0 || h.l<h.w)return false;
            houses.push_back(h); // Streets.txt addresses records by their original slot.
        }
        return true;
    }
    template<class F> void segments(F draw) const {
        for(const auto &w:ways)for(size_t j=w.first+1;j<w.end;j++)draw(w,points[j-1],points[j]);
    }
};

inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline float grain(uint32_t key){
    key^=key>>16;key*=0x7feb352du;key^=key>>15;key*=0x846ca68bu;key^=key>>16;
    return float(key>>8)*(1.f/16777216.f);
}
inline Vec3 scaled(Vec3 a,float k){return {a.x*k,a.y*k,a.z*k};}
inline void paint(uint32_t &dst,Vec3 c,float amount){
    // Work in byte units here. The input map uses sRGB throughout.
    auto blend=[&](int shift,float target){
        float v=(dst>>shift)&255;
        return uint32_t(v+amount*(target-v)+.5f)<<shift;
    };
    // Terrain alpha is free until landscape::Shadows::apply. Retain
    // transmission through all coats so the Tiles layer respects roads.
    uint32_t exposed=uint32_t((dst>>24)*std::clamp(1.f-amount,0.f,1.f)+.5f);
    dst=(exposed<<24)|blend(0,c.x)|blend(8,c.y)|blend(16,c.z);
}
struct Grid {
    int w,h;
    float cell;
    Grid(int width,int height):w(width),h(height),cell(24000.f/width){}
    // Iterate along the dominant axis, so even kilometre-long straight
    // sections cost O(length * width) instead of O(length squared).
    template<class F> void stroke(XY a,XY b,float r,F f) const {
        bool flip=std::abs(b.y-a.y)>std::abs(b.x-a.x);
        if(flip){std::swap(a.x,a.y);std::swap(b.x,b.y);}
        if(a.x>b.x)std::swap(a,b);
        XY d=b-a;float len2=d.dot(d);if(len2<.001f)return;
        int start=std::max(0,int((a.x-r)/cell)),stop=std::min(flip?h:w,1+int((b.x+r)/cell));
        float slope=d.y/d.x;
        for(int i=start;i<stop;i++){
            float x=(i+.5f)*cell,y=a.y+slope*std::clamp(x-a.x,0.f,d.x);
            int j0=std::max(0,int((y-1.415f*r)/cell)),j1=std::min(flip?w:h,1+int((y+1.415f*r)/cell));
            for(int j=j0;j<j1;j++){
                XY p{x,(j+.5f)*cell},v=p-a;
                v=v-d*sat(v.dot(d)/len2);
                if(v.dot(v)>r*r)continue;
                int col=flip?j:i,row=flip?i:j;
                f((h-1-row)*w+col,v.length());
            }
        }
    }
    template<class F> void box(const House &b,XY shift,float padding,F f) const {
        XY c=b.p+shift,u=b.u,v=u.left();
        float l=.5f*b.l+padding,t=.5f*b.w+padding;
        float dx=l*std::abs(u.x)+t*std::abs(v.x),dy=l*std::abs(u.y)+t*std::abs(v.y);
        int i0=std::max(0,int((c.x-dx)/cell)),i1=std::min(w,1+int((c.x+dx)/cell));
        int j0=std::max(0,int((c.y-dy)/cell)),j1=std::min(h,1+int((c.y+dy)/cell));
        for(int j=j0;j<j1;j++)for(int i=i0;i<i1;i++){
            XY p={(i+.5f)*cell-c.x,(j+.5f)*cell-c.y};
            float y=p.dot(v),d=std::min(l-std::abs(p.dot(u)),t-std::abs(y));
            if(d>=0)f((h-1-j)*w+i,d,y);
        }
    }
};

// Both flags exclude tall tree returns and all ordinary plants. Keep
// the road margin distinct so a mapped low hedge can be checked against
// the actual carriageway when the 5 m exclusion raster straddles it.
constexpr uint8_t roadMargin=2u;
inline uint8_t obstruction(const Way& w){return w.kind>=Track&&w.kind<=Dual?roadMargin:1u;}

inline bool exclude(const std::string& root,std::vector<uint8_t>& blocked){
    Grid g(4800,1800);Map map;
    if(blocked.size()!=size_t(g.w*g.h)||!map.load(root))return false;
    map.segments([&](const Way &w,XY a,XY b){
        if(w.kind==Foot || w.kind==Hedge || w.kind==Fence || w.kind==Stream)return;
        float clear=(w.kind==Runway?12.f:(w.kind>=Service || w.kind==River?2.5f:1.45f));
        g.stroke(a,b,w.width*.5f+clear,[&](int i,float){blocked[i]|=obstruction(w);});
    });
    for(const House& h:map.houses)g.box(h,{},2.7f,[&](int i,float,float){blocked[i]=1;});
    return true;
}

// Stamp continuous features before generating mipmaps. Track beds stay in
// the texture at every distance, including on steep terrain and LOD seams.
inline void surface(Image &m,const Grid &g,const Way &way,XY a,XY b){
    int k=way.kind;
    float r=way.width*.5f,edge=.61f*g.cell;
    bool downs=way.flags&1;
    float shoulder=k>=Lane && k<=Dual?(k>=Main?2.7f:1.35f):0;
    g.stroke(a,b,r+edge+shoulder,[&](int i,float d){
        float random=grain(i),noise=random-.5f;
        float opacity=std::min(sat((r+edge-d)/(2*edge)),way.width/g.cell);
        Vec3 c{};
        if(k==River||k==Stream){
            c=k==River?Vec3{65,87,85}:Vec3{50,64,50};
            if(k==River){
                // A muddy foreshore and silt at the low-tide margins.
                float bank=sat((d-r+2.25f+.8f*noise)/2.1f);
                c={c.x+34*bank,c.y+7*bank,c.z-9*bank};
            }
            opacity*=k==River?.94f:.68f;
        }else if(k==Hedge||k==Fence){
            c={43,55,33};opacity*=k==Hedge?.73f:.62f;
        }else if(k==Rail){
            c={114,105,90};opacity*=.85f;
        }else if(k==Runway){
            c={139,153,86};opacity*=.48f+((int(d*.27f)&1)?.06f:0.f);
        }else if(k<=Track){
            // High, exposed chalk and worn grassy paths are distinct from
            // farm drives and the darker tracks through the Wealden clay.
            c=downs?Vec3{206,189,153}:k==Foot?Vec3{165,152,106}:Vec3{170,152,117};
            opacity*=downs?.74f+.24f*noise:(k==Foot?.40f:k==Track?.59f:.54f)+.31f*noise;
        }else{
            if(shoulder>0){
                Vec3 cut=k==Lane&&way.width>4.6f?Vec3{125,121,106}:Vec3{112,119,70};
                paint(m.pixels[i],scaled(cut,.92f+.18f*random),sat((r+edge+shoulder-d)/(2*edge))*.72f);
            }
            c=k==Service?Vec3{139,132,114}:k==Lane?Vec3{115,112,106}:Vec3{103,103,101};
            opacity*=k==Service?.72f:1.f;
            if(k>=Road){
                float stripe=std::max(sat(1-d/g.cell)*.108f,sat(1-std::abs(r-.25f-d)/g.cell)*.061f);
                c=scaled(c,1+stripe);
            }
        }
        paint(m.pixels[i],scaled(c,1+noise*(k>=Lane?.075f:.13f)),opacity);
    });
}

// Group by the same 300 m cells as the land mesh. Groups are emitted
// consecutively, so adjacent visible ranges can still be batched together.
constexpr int cols=80,rows=30;
inline int cellOf(XY p){return std::clamp(int(p.y/300),0,rows-1)*cols+std::clamp(int(p.x/300),0,cols-1);}
inline void finish(Scene& s,int cell,int first,float reach,float radius,int span=300){
    int count=int(s.world.size())-first;
    if(!count)return;
    int across=24000/span;
    float x=cell%across*span+span*.5f,y=cell/across*span+span*.5f,z=s.land.height(x,y);
    // A segment belongs to its midpoint cell, but its ends can extend
    // beyond that cell. Include them to avoid popping at the screen edge.
    float extent2=radius*radius;
    for(int j=first;j<first+count;j++){
        auto p=s.world[j].p;
        float dx=p.x-x,dy=p.y-y,dz=p.z-z;
        extent2=std::max(extent2,dx*dx+dy*dy+dz*dz);
    }
    s.patches.push_back({{x,y,z},std::sqrt(extent2),reach,{first,count}});
}
inline void triangle(Mesh &mesh,Vec3 a,Vec3 b,Vec3 c,Vec3 colour,float aoA=1,float aoB=1,float aoC=1){
    // Points are CCW viewed from outside. Warm direct sun, cooler skylight
    // and a little occlusion near the foot of each wall.
    Vec3 u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
    Vec3 n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
    n=scaled(n,1/std::sqrt(.000001f+n.x*n.x+n.y*n.y+n.z*n.z));
    float sun=std::max(0.f,n.x*.7874f-n.y*.4843f+n.z*.3817f);
    float sky=.64f+.135f*n.z;
    Vec3 rgb{colour.x*(sky+.54f*sun)/255,colour.y*(sky+.46f*sun)/255,colour.z*(sky+.064f+.32f*sun)/255};
    mesh.push_back({a,n,scaled(rgb,aoA),1});
    mesh.push_back({b,n,scaled(rgb,aoB),1});
    mesh.push_back({c,n,scaled(rgb,aoC),1});
}
inline void quad(Mesh &m,Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 colour,float baseAO=1){
    triangle(m,a,b,c,colour,baseAO,baseAO,1);
    triangle(m,a,c,d,colour,baseAO,1,1);
}

// Use the same triangle and stitched perimeter as the near terrain mesh.
inline float landZ(const Land &land,XY p){
    return float(land.meshHeight(p.x,p.y));
}

// Row-major tile indices in Tools/Masonry.py. UVs are in repeat units.
enum Finish { Brick,Flint,Render,Shiplap,Clay,Slate,Pantile,Tar,Zinc,Boards,Panes,Shutter,Casement,Sash,Door,Arch };
inline void opening(Mesh& m,int material){
    constexpr float lo=.004f,hi=.996f;
    const XY uv[]={{lo,hi},{hi,hi},{hi,lo},{lo,hi},{hi,lo},{lo,lo}};
    for(int i=0;i<6;i++){
        auto& v=m[m.size()-6+i];
        v.n={uv[i].x,uv[i].y,float(material)};v.kind=1.5f;
    }
}
#include "RoofDetails.hpp"
struct Roof {
    float height,rise,hip;
    Vec3 wall,tile;
    int finish=Brick,cover=Clay;
    uint32_t key;
    explicit Roof(const House &h){
        // Sunlight is added by triangle(). Weathered tile and brick
        // can both be quite grey. Do not infer material from saturation.
        struct Stock { Vec3 colour; int finish; };
        static constexpr Stock tiles[]={
            {{ 69, 73, 78},Slate},{{ 90, 92, 96},Slate},{{109,110,109},Slate},
            {{ 78, 80, 83},Slate},{{ 67, 67, 68},Pantile},{{ 82, 80, 77},Clay},
            {{ 95, 90, 84},Pantile},{{ 77, 71, 70},Clay},{{110,100, 94},Clay},
            {{ 94, 79, 75},Clay},{{ 78, 65, 64},Clay},{{109, 91, 87},Pantile},
            {{ 91, 77, 70},Clay},{{115, 94, 90},Clay},{{119, 79, 64},Clay}
        };
        static constexpr Stock walls[]={
            {{140,135,126},Flint},{{168,166,156},Flint},{{201,196,187},Render},
            {{226,225,216},Render},{{208,207,204},Render},{{181,172,156},Render},
            {{166,143,121},Brick},{{129,110, 99},Brick},{{154,138,126},Brick},
            {{134, 97, 84},Brick},{{116, 87, 78},Brick},{{168,110, 84},Brick}
        };
        static constexpr Vec3 sheds[]={{153,149,130},{108,111,101},{96,94,85},{120,120,109},{148,142,125}};
        key=uint32_t(int32_t(h.p.x*13))+uint32_t(int32_t(h.p.y*11))*231001u;
        int type=h.use,floors=h.style&7,shape=h.style>>3;
        bool farm=type==1||type==8,small=type==5||type==6,glass=type==2;
        float variation=grain(key+1);
        // Adjacent houses often share a contractor and tile stock.
        // Retain individual replacement roofs among the original runs.
        uint32_t block=uint32_t(int32_t(h.p.x*.014f))*24527u+uint32_t(int32_t(h.p.y*.014f))*8317u;
        auto choice=[&](const auto& options,uint32_t salt,float shared){
            auto seed=grain(key+salt+30)<shared?block:key;
            return options[size_t(grain(seed+salt)*std::size(options))];
        };
        auto masonry=choice(walls,2,.59f),roofing=choice(tiles,3,.68f);
        wall=masonry.colour;finish=masonry.finish;
        tile=roofing.colour;cover=roofing.finish;
        if(farm){wall={113,108,87};tile=sheds[int(grain(key+4)*5)];}
        if(glass){wall={143,161,148};tile={179,184,174};}
        if(type==4){wall={160,155,144};tile={91,95,95};}
        if(type==6){wall={189,185,158};tile={178,175,156};}
        if(!floors)floors=(farm||small||glass||(h.l*h.w<63&&variation<.58f))?1:2;
        height=2.56f*floors+.12f+variation*.75f;
        if(farm)height=std::clamp(.20f*h.w,3.7f,7.5f)+variation*1.35f;
        if(type==4)height=7.65f;
        if(type==6)height=2.6f;
        bool flat=shape==1 || (!shape && (small||glass||(type==3&&h.w>13)));
        rise=flat?0:std::min(farm?2.7f:4.6f,h.w*(farm?.095f:.27f+.12f*variation));
        hip=(shape==3 || (!shape&&!farm&&type!=4&&grain(key+5)<.47f))?h.w*(.18f+grain(key+6)*.28f):0;
        if(type==4)finish=Flint;
        if(farm)finish=grain(key+15)<.6f?Boards:Zinc;
        if(small)finish=Shiplap;
        if(flat)cover=Tar;
        if(farm||type==6)cover=Zinc;
        if(glass)finish=cover=Panes;
        if(type==4)cover=Slate;
        if(finish==Boards)wall=scaled({94,98,81},.82f+grain(key+20)*.37f);
        tile=scaled(tile,.86f+.28f*grain(key+7));
        wall=scaled(wall,.91f+.17f*grain(key+9));
    }
    float overhang(const House& h) const {
        if(!rise||h.use==2)return 0.f;
        return std::min(h.w*.063f,(h.use==1||h.use==8?.32f:.205f)+.155f*grain(key+141));
    }
    void shadow(const House &h,Scene &s,const Grid &g,landscape::Shadows& shade) const {
        // Only the short contact is baked. Supply the roof height to the
        // same sun-dependent shade that falls on roads and the verge.
        float roofH=height+.38f*rise;
        // Soft, height-dependent penumbra stays at the wall in overcast
        // conditions. Fade again inside the footprint so the roof imprint
        // still supplies the right colour at distant mip levels.
        float apron=std::clamp(roofH*.49f,2.35f,4.5f);
        g.box(h,{},apron,[&](int i,float d,float){
            float gap=apron-d;
            float broad=elements::ease(d/apron);
            float contact=elements::ease((1.45f-gap)*.54f);
            float edge=1.f-elements::ease((-gap-.42f)*.49f);
            float k=(.225f*broad+.47f*contact)*edge;
            paint(s.ground.pixels[i],{17,20,22},k*(.91f+.16f*grain(i)));
            float blocker=roofH*sat((1.05f-gap)*.64f);
            shade.mark(i,blocker);
            if(blocker>0.f)s.surfaces[i]=std::max(s.surfaces[i],
                uint8_t(std::min(255.f,6.5f+blocker*8.f)));
        });
    }
    void imprint(const House &h,Scene &s,const Grid &g) const {
        // Roof values in the mip chain also give the villages coverage
        // beyond the distance at which the actual buildings are culled.
        float light=-.7874f*h.u.y-.4843f*h.u.x;
        g.box(h,{},.45f*g.cell,[&](int i,float d,float y){
            float k=rise>0?.93f+std::copysign(.145f,y)*light:.955f;
            paint(s.ground.pixels[i],scaled(tile,k),.94f*sat(d/g.cell));
        });
    }
    void build(const House &h,Scene &s,bool detail) const {
        draw(h,s.world,detail,[&](XY p){return landZ(s.land,p);});
    }
    template<class Sample> void draw(const House &h,Mesh &m,bool detail,Sample sample) const {
        auto xy=[&](float x,float y){return h.p+h.u*x+h.u.left()*y;};
        auto pt=[&](float x,float y,float z){XY p=xy(x,y);return Vec3{p.x,p.y,z};};
        float x=h.l*.5f,y=h.w*.5f,z=sample(h.p);
        float lowest=z,highest=z;
        for(float a:{-x,x})for(float b:{-y,y}){
            XY p=xy(a,b);float q=sample(p);
            highest=std::max(q,highest);lowest=std::min(q,lowest);
        }
        float eave=std::max(z+height,highest+.52f*height);
        // Inferred volumes stay inside the recorded oriented envelope. Use
        // the same cuts in the low-detail shell and the close facade pass.
        bool domestic=h.use==0||h.use==7;
        int units=domestic&&h.l>=14.f&&h.w<14.f&&rise>.9f?
                  std::clamp(int(h.l/(h.use==7?6.75f:8.25f)+.41f),2,12):1;
        bool crossWing=units==1&&domestic&&rise>1.25f&&x>4.45f&&y>3.15f&&grain(key+91)<.53f;
        float depth=crossWing?std::min(3.10f,y*(.41f+.34f*grain(key+92))):0.f;
        float front=depth-y,middle=.5f*depth,half=y-middle;
        float endHip=std::min(hip,.73f*half);
        float bay=std::min(3.05f,x*(.34f+.15f*grain(key+93)));
        float centre=(grain(key+94)<.5f?1.f:-1.f)*std::max(0.f,x-endHip-bay-.12f);
        if(grain(key+95)<.32f)centre*=.16f;
        bool porch=crossWing&&height>4.7f&&grain(key+96)<.41f;
        float sill=eave-(porch?2.24f:.19f),gableRise=std::min(.84f*rise,.69f*bay);
        // Wider barns and greenhouses often present parallel roof lines.
        int sheds=(h.use==1||h.use==2)&&y>6.4f&&(h.style>>3)==0?
                  std::clamp(int(h.w/(h.use==2?5.3f:8.1f)+.55f),2,5):1;
        // Project the finished faces into metres. A gable shares its
        // courses with the wall below it. Each hip runs up the pitch,
        // not across the horizontal footprint.
        // Share ground samples where courses, returns and adjoining
        // triangles meet. The upper bound also covers long terrace rows.
        Vec3 grade[32];
        int used=0;
        auto baseAt=[&](Vec3 p){
            for(int j=0;j<used;++j)if(grade[j].x==p.x&&grade[j].y==p.y)return grade[j].z;
            float level=sample(XY{p.x,p.y});
            if(used<32)grade[used++]={p.x,p.y,level};
            return level;
        };
        auto material=[&](size_t start,int walls,int roof){
            float shift=grain(key+56),phase=grain(key+57);
            for(size_t j=start;j<m.size();j+=3){
                Vec3 normal=m[j].n;
                XY n{normal.x,normal.y};
                float across=n.length();
                bool pitch=normal.z>.035f;
                XY along=across>.001f?n.left()*(1.f/across):h.u;
                int tile=pitch?roof:walls;
                float size=tile==Brick?4.725f:tile==Slate?5.4f:tile==Clay?5.05f:
                           tile==Pantile?5.7f:tile==Zinc?6.48f:tile==Panes?6.f:4.65f;
                for(size_t k=j;k<j+3;k++){
                    Vertex &v=m[k];
                    XY offset={v.p.x-h.p.x,v.p.y-h.p.y};
                    float alongFace=offset.dot(along);
                    float fall=across>.001f?(eave-v.p.z)/across:offset.dot(h.u.left());
                    // Align the dark lap at the eaves. A warm strip at
                    // the gutter separates the lower roof from the wall.
                    float above=pitch?0.f:v.p.z-baseAt(v.p);
                    auto tag=skylight::masonryTag(tile,normal.x,normal.y,above,!pitch);
                    v.n={shift+alongFace/size,(pitch?.01f:phase)+fall/size,float(tag)};
                    v.kind=1.5f;
                }
            }
        };
        float over=overhang(h);
        // Split the wall itself to shade the last few courses under the
        // overhang. The textured region keeps its UVs across the split.
        auto recessed=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 colour,float ao){
            if(over<.01f){quad(m,a,b,c,d,colour,ao);return;}
            auto l=d,r=c;
            float drop=over*(1.05f+rise/half)+.175f;
            l.z-=drop;r.z-=drop;
            quad(m,a,b,r,l,colour,ao);
            triangle(m,l,r,c,colour,1,1,.40f);
            triangle(m,l,c,d,colour,1,.40f,.40f);
        };
        auto prism=[&](float i,float j,float l,float w,float bottom,float top,Vec3 face,Vec3 cap,bool closed){
            Vec3 a=pt(i-l,j-w,bottom),b=pt(i+l,j-w,bottom),c=pt(i+l,j+w,bottom),d=pt(i-l,j+w,bottom);
            Vec3 e=pt(i-l,j-w,top),f=pt(i+l,j-w,top),g=pt(i+l,j+w,top),k=pt(i-l,j+w,top);
            if(top==eave && sheds==1){
                recessed(a,b,f,e,face,.57f);
                recessed(c,d,k,g,face,.57f);
            }else{
                quad(m,a,b,f,e,face,.57f);
                quad(m,c,d,k,g,face,.57f);
            }
            quad(m,b,c,g,f,face,.57f);quad(m,d,a,e,k,face,.57f);
            if(closed)quad(m,e,f,g,k,cap);
        };
        // The wall plate stays on the recorded envelope. Extend the roof
        // plane down its own slope, preserving the original ridge and hips.
        float edgeHeight=eave-over*rise/half;
        float barge=over*(endHip>0?std::min(1.f,endHip/half):.79f);
        if(!detail){
            size_t first=m.size();
            if(units==1)prism(0,middle,x,half,lowest-3.4f,eave,wall,tile,!rise&&sheds==1);
            else{
                // Continuous wall plate, individual painted fronts and backs.
                // Share the roof line and leave out hidden party walls.
                for(int i=0;i<units;++i){
                    float a=-x+2.f*x*i/units,b=-x+2.f*x*(i+1)/units;
                    Vec3 paint=scaled(wall,.90f+.20f*grain(key+712+i));
                    if(grain(key+762+i)<.22f)paint=grain(key+852+i)<.5f?Vec3{198,195,175}:Vec3{137,102,87};
                    recessed(pt(a,front,lowest-3.4f),pt(b,front,lowest-3.4f),pt(b,front,eave),pt(a,front,eave),paint,.55f);
                    recessed(pt(b,y,lowest-3.4f),pt(a,y,lowest-3.4f),pt(a,y,eave),pt(b,y,eave),scaled(paint,.94f),.55f);
                }
                for(float side:{-1.f,1.f}){
                    float i=x*side,a=middle-half*side,b=middle+half*side;
                    quad(m,pt(i,a,lowest-3.4f),pt(i,b,lowest-3.4f),pt(i,b,eave),pt(i,a,eave),wall,.55f);
                }
            }
            if(rise>0||sheds>1){
                float lane=half/sheds;
                for(int n=0;n<sheds;n++){
                    float axis=front+lane*(2*n+1);
                    float summit=eave+(sheds>1?std::min(1.85f,lane*(h.use==2?.41f:.28f)):rise);
                    float setback=sheds>1?0.f:endHip;
                    Vec3 a=pt(-x,axis-lane,eave),b=pt(x,axis-lane,eave);
                    Vec3 c=pt(x,axis+lane,eave),d=pt(-x,axis+lane,eave);
                    Vec3 l=pt(setback-x,axis,summit),r=pt(x-setback,axis,summit);
                    Vec3 colour=scaled(tile,sheds>1?.88f+.21f*grain(key+n+101):1.f);
                    float verge=sheds==1?barge:0.f;
                    float w=x+verge;
                    float extend=sheds==1?over:0.f;
                    float drop=extend*(summit-eave)/lane;
                    Vec3 e=pt(-w,axis-lane-extend,eave-drop),f=pt(w,axis-lane-extend,eave-drop);
                    Vec3 g=pt(w,axis+lane+extend,eave-drop),k=pt(-w,axis+lane+extend,eave-drop);
                    Vec3 left=setback?l:pt(-w,axis,summit),right=setback?r:pt(w,axis,summit);
                    quad(m,e,f,right,left,colour);quad(m,g,k,left,right,colour);
                    if(setback){triangle(m,f,g,r,colour);triangle(m,k,e,l,colour);}
                    else{triangle(m,b,c,r,wall);triangle(m,d,a,l,wall);}
                }
            }
            if(crossWing){
                float lhs=centre-bay,rhs=centre+bay;
                float joint=sill+gableRise>eave?middle:front;
                Vec3 a=pt(lhs,-y,sill),b=pt(rhs,-y,sill),c=pt(rhs,front,sill),d=pt(lhs,front,sill);
                Vec3 a0=pt(lhs,-y,lowest-2),b0=pt(rhs,-y,lowest-2),c0=pt(rhs,front,lowest-2),d0=pt(lhs,front,lowest-2);
                Vec3 crest=pt(centre,-y,sill+gableRise),end=pt(centre,joint,sill+gableRise);
                auto face=scaled(wall,porch?.89f:1.04f);
                quad(m,a0,b0,b,a,face,.62f);
                quad(m,b0,c0,c,b,face,.62f);quad(m,d0,a0,a,d,face,.62f);
                triangle(m,a,b,crest,face);
                // Run the return into the main roof. Both slopes intersect in
                // a real valley instead of a painted seam or coplanar faces.
                float rim=.69f*over,low=sill-rim*gableRise/bay;
                Vec3 apex=pt(centre,-y-rim,sill+gableRise);
                quad(m,pt(rhs+rim,-y-rim,low),pt(rhs+rim,joint,low),end,apex,tile);
                quad(m,pt(lhs-rim,joint,low),pt(lhs-rim,-y-rim,low),apex,end,tile);
            }
            if(h.use==4){
                // Square flint west tower with a small pyramidal cap.
                float a=std::min(3.6f,y*.72f),i=a-x,hz=eave+7.2f;
                prism(i,0,a,a,lowest-3.f,hz,wall,tile,false);
                Vec3 top=pt(i,0,hz+3.2f);
                Vec3 base[]={pt(i-a,-a,hz),pt(i+a,-a,hz),pt(i+a,a,hz),pt(i-a,a,hz)};
                for(int j=0;j<4;j++)triangle(m,base[j],base[(j+1)%4],top,tile);
            }
            material(first,finish,cover);
            return;
        }
        // Thin light fascia, darker gutter and a shaded soffit. Keep the
        // shell silhouette in the far mesh and retire these with the glass.
        if(over>.01f && sheds==1){
            bool pale=grain(key+51)<.56f;
            Vec3 trim=pale?Vec3{212,207,190}:Vec3{75,64,53};
            for(float side:{-1.f,1.f}){
                float a=side*(x+barge),b=-a,out=middle+side*(half+over);
                auto band=[&](float y,float z,float h,Vec3 c){
                    quad(m,pt(a,y,z-h),pt(b,y,z-h),pt(b,y,z),pt(a,y,z),c);
                };
                band(out,edgeHeight,.156f,trim);
                band(out+.047f*side,edgeHeight-.022f,.083f,pale?Vec3{147,145,138}:Vec3{47,44,42});
                quad(m,pt(b,out,edgeHeight-.156f),pt(a,out,edgeHeight-.156f),
                     pt(a,middle+side*half,edgeHeight-.156f),pt(b,middle+side*half,edgeHeight-.156f),{107,99,83});
                if(!endHip){
                    float q=side*(x+barge);
                    for(float t:{-1.f,1.f}){
                        float y1=middle+t*(half+over),y2=middle;
                        float z1=edgeHeight,z2=eave+rise;
                        if(side*t>0){std::swap(y1,y2);std::swap(z1,z2);}
                        quad(m,pt(q,y1,z1-.14f),pt(q,y2,z2-.14f),pt(q,y2,z2),pt(q,y1,z1),trim);
                    }
                }
                if(h.use==0||h.use==7){
                    float i=side*(x-.29f),q=middle+side*(half+.119f);
                    float base=sample(xy(i,q))-.11f;
                    quad(m,pt(i+side*.051f,q,base),pt(i-side*.051f,q,base),
                           pt(i-side*.051f,q,edgeHeight-.11f),pt(i+side*.051f,q,edgeHeight-.11f),
                           pale?Vec3{165,162,146}:Vec3{51,48,42},.64f);
                }
                float w=x-endHip+(endHip?0.f:barge),hgt=eave+rise;
                float y0=middle+side*.102f,z0=hgt+.014f-.102f*rise/half;
                quad(m,pt(w*side,y0,z0),pt(-w*side,y0,z0),pt(-w*side,middle,hgt+.083f),
                    pt(w*side,middle,hgt+.083f),scaled(tile,1.18f));
            }
            if(crossWing){
                float y0=-y-.69f*over,low=sill-.69f*over*gableRise/bay;
                for(float d:{1.f,-1.f}){
                    float i=centre+d*(bay+.69f*over);
                    auto a=pt(i,y0,low),b=pt(centre,y0,sill+gableRise);
                    if(d>0)std::swap(a,b);
                    auto c=b,e=a;c.z-=.127f;e.z-=.127f;
                    quad(m,e,c,b,a,trim);
                }
            }
        }
        bool stack=rise>.9f&&h.use!=4&&h.use!=3&&grain(key+11)<.63f;
        if(sheds==1)Attic{h,m,x,half,middle,endHip,eave,rise,tile,wall,key,crossWing,stack}.draw(h.use==1||h.use==8);
        if(units>1){
            for(int j=1;j<units;++j){
                float i=-x+2.f*x*j/units,top=eave+rise+.91f;
                if(std::abs(i)>x-endHip-.45f)continue;
                size_t start=m.size();
                prism(i,middle,.51f,.29f,top-1.58f,top,{129,89,74},{83,76,67},true);
                material(start,Brick,Tar);
                prism(i,middle,.57f,.35f,top,top+.115f,{166,145,128},{115,106,97},true);
                for(float t:{-.32f,0.f,.32f})
                    prism(i+t,middle,.112f,.11f,top+.115f,top+.47f,{159,100,74},{57,46,41},true);
            }
        }
        // Finer geometry gets its own shorter draw distance. Skylights and
        // dark open bays break up the broad corrugated roofs of farm sheds.
        if(h.use==1 || h.use==8){
            float v=y*.69f,z1=eave+rise*.31f+.08f,z2=eave+rise*.69f+.08f;
            Vec3 light=scaled(tile,1.21f);
            if(sheds==1)for(float i=2.8f-x;i<x-1;i+=6.35f){
                for(float d:{-1.f,1.f}){
                    float a=i+d*.50f,b=i-d*.50f;
                    quad(m,pt(a,d*v,z1),pt(b,d*v,z1),pt(b,d*(y-v),z2),pt(a,d*(y-v),z2),light);
                }
            }
            float l=std::min(4.5f,x*.66f);
            quad(m,pt(-l,-y-.08f,z-1),pt(l,-y-.08f,z-1),pt(l,-y-.08f,eave-.4f),pt(-l,-y-.08f,eave-.4f),{50,51,44});
            opening(m,Shutter);
            return;
        }
        if(h.use==2 || h.use==5 || h.use==6 || h.w<4.1f)return;
        if(crossWing){
            float out=-y-.062f;
            auto bayOpening=[&](float u,float halfWidth,float base,float top,int kind,Vec3 colour){
                quad(m,pt(u-halfWidth,out,base),pt(u+halfWidth,out,base),
                     pt(u+halfWidth,out,top),pt(u-halfWidth,out,top),colour);
                opening(m,kind);
            };
            float n=bay*.44f;
            bayOpening(centre-n,.44f,z-.15f,std::min(sill-.14f,z+2.12f),Door,{98,104,93});
            bayOpening(centre+n,std::min(.62f,bay*.34f),z+.76f,std::min(sill-.12f,z+2.04f),Sash,{121,128,131});
            if(!porch&&height>4.7f)
                bayOpening(centre,std::min(.91f,bay*.65f),sill-1.74f,sill-.31f,Casement,{131,135,128});
        }
        if(rise>.9f&&h.use!=4&&h.use!=3&&grain(key+29)<.38f){
            // Add tile hanging, limewash or weatherboarding above the ground floor.
            int face=finish==Render?Clay:grain(key+30)<.6f?Shiplap:Render;
            Vec3 paint=face==Render?Vec3{207,204,193}:face==Clay?Vec3{113,91,81}:
                grain(key+31)<.68f?Vec3{185,183,175}:Vec3{75,72,66};
            if(height>5.f)for(float side:{-1.f,1.f}){
                float l=side*x,r=-l,out=middle+side*(half+.027f),base=eave-2.45f;
                size_t first=m.size();
                recessed(pt(l,out,base),pt(r,out,base),pt(r,out,eave),pt(l,out,eave),paint,.87f);
                material(first,face,cover);
            }
        }
        if(stack){
            float i=(x-endHip-.8f)*(grain(key+12)<.5f?-1:1);
            size_t start=m.size();
            float top=eave+rise+.87f;
            prism(i,middle+.35f,.42f,.31f,eave,top,{122,95,83},{89,82,74},true);
            material(start,Brick,Tar);
            prism(i,middle+.35f,.48f,.364f,top-.09f,top+.065f,{163,141,121},{127,116,100},true);
            for(float q:{-.199f,.199f})
                prism(i+q,middle+.35f,.11f,.11f,top+.065f,top+.42f,{152,100,76},{56,45,40},true);
        }
        if(!over)for(float side:{-1.f,1.f}){
            float l=side*x,r=-l,out=middle+side*(half+.089f);
            quad(m,pt(l,out,eave-.16f),pt(r,out,eave-.16f),pt(r,out,eave),pt(l,out,eave),{74,70,61});
            quad(m,pt(l,out,eave),pt(r,out,eave),pt(r,middle+side*half,eave),pt(l,middle+side*half,eave),{98,89,76});
        }
        int levels=h.use==4?1:std::clamp(int(height/2.52f),1,3);
        float pitch=std::min(3.1f,height/levels);
        for(int side=0;side<4;side++){
            bool gable=side>=2;
            if(gable && grain(key+16+side)<.20f)continue;
            float extent=gable?half:x,normal=(side%2?1.f:-1.f);
            int bays=std::clamp(int(extent*(gable?.425f:.565f)+.25f),1,6);
            if(domestic&&!gable)bays=units>1?units*(h.l/units>7.9f?3:2):
                                        std::clamp(bays+(grain(key+801)<.41f?1:0),2,6);
            if(!gable&&h.use==3)bays=std::clamp(int(x*.59f),2,16);
            auto point=[&](float u,float v){
                if(gable)return pt((x+.065f)*normal,middle+u*normal,v);
                return pt(-u*normal,middle+(half+.065f)*normal,v);
            };
            for(int i=0;i<bays;i++){
                float axis=-extent+(i+.5f)*extent*2/bays;
                if(crossWing&&side==0&&std::abs(axis-centre)<bay+.72f)continue;
                for(int n=0;n<levels;n++){
                    int run=std::max(1,bays/units),house=i/run;
                    float pick=grain(key+949+house);
                    bool door=!crossWing && h.use!=4 && side==0 && i%run==(units>1?(house%2?0:run-1):run/2) && n==levels-1;
                    float top=eave-.53f-n*pitch,bottom=door?z-.17f:top-1.28f;
                    if(h.use==4){top=eave-1.28f;bottom=eave-5.95f;}
                    if(door)top=z+2.1f;
                    bool shop=h.use==3&&!gable&&n==levels-1&&!door&&extent/bays>1.26f;
                    float half=door?.49f:std::min(extent/bays*.84f,shop?1.44f:gable?.47f:.52f+.36f*pick);
                    if(shop)bottom=std::min(top-.84f,z+.36f);
                    float a=axis-half,b=axis+half;
                    Vec3 doors[]={{76,97,84},{120,57,52},{65,84,105},{68,69,67},{183,171,141},{113,127,118}};
                    Vec3 glass=door?doors[int(pick*5.99f)]:scaled(Vec3{120,132,137},.73f+.42f*grain(key+44*i+7*side+n));
                    quad(m,point(a,bottom),point(b,bottom),point(b,top),point(a,top),glass);
                    opening(m,door?Door:h.use==4?Arch:pick<.52f||shop?Casement:Sash);
                    if(shop&&side==0&&grain(key+417)<.52f){
                        float out=front-.14f;
                        Vec3 band=grain(key+418)<.48f?Vec3{61,90,85}:Vec3{113,65,57};
                        quad(m,pt(a-.07f,out,top-.03f),pt(b+.07f,out,top-.03f),pt(b+.07f,out,top+.31f),pt(a-.07f,out,top+.31f),band);
                        if(grain(key+419+i)<.41f){
                            float far=out-.84f;
                            quad(m,pt(a,far,top-.26f),pt(b,far,top-.26f),pt(b,out,top+.02f),pt(a,out,top+.02f),scaled(band,1.22f));
                            quad(m,pt(a,far,top-.4f),pt(b,far,top-.4f),pt(b,far,top-.26f),pt(a,far,top-.26f),band);
                        }
                    }
                    if(door&&domestic&&pick<.69f&&top+.39f<eave){
                        // A slate canopy over a recessed door, with a
                        // painted reveal, timber supports and a dark lintel.
                        float i=axis;
                        auto edge=[&](float a,float dy,float v){return pt(a,front-dy,v);};
                        auto A=edge(i-.89f,.91f,top+.17f),B=edge(i+.89f,.91f,top+.17f);
                        quad(m,A,B,edge(i+.89f,.02f,top+.39f),edge(i-.89f,.02f,top+.39f),scaled(tile,.86f));
                        quad(m,edge(i-.89f,.91f,top+.065f),edge(i+.89f,.91f,top+.065f),B,A,{187,179,162});
                        for(float j:{i-.69f,i+.69f}){
                            if(pick<.34f)prism(j,front-.74f,.056f,.064f,z-.33f,top+.156f,{188,177,161},wall,false);
                            else prism(j,front-.19f,.081f,.17f,top-.29f,top+.249f,{111,98,82},wall,false);
                        }
                    }
                    if(!door&&!gable){
                        auto p=point(a-.05f,bottom),q=point(b+.05f,bottom);
                        auto r=q,t=p;
                        Vec3 delta{normal*h.u.y*.122f,-normal*h.u.x*.122f,0};
                        r.x-=delta.x;r.y-=delta.y;t.x-=delta.x;t.y-=delta.y;
                        r.z-=.027f;t.z-=.027f;
                        quad(m,t,r,q,p,{183,172,151});
                    }
                }
            }
        }
    }
};

// Close-up wear on the chalk. Intersect the strip with the two actual
// triangles of each local terrain cell. A bilinear height sample would
// float over convexities and disappear into concavities between vertices.
struct Clip {
    XY p[12]; int n=0;
    Clip cut(XY normal,float edge) const {
        Clip out;
        if(!n)return out;
        XY a=p[n-1];float da=a.dot(normal)-edge;
        for(int i=0;i<n;i++){
            XY b=p[i];float db=b.dot(normal)-edge;
            if((da<0)!=(db<0) && out.n<12)out.p[out.n++]=a+(b-a)*(da/(da-db));
            if(db>=0 && out.n<12)out.p[out.n++]=b;
            a=b;da=db;
        }
        return out;
    }
};
inline XY side(const Map& map,const Way& way,size_t j){
    auto normal=[&](size_t i){
        XY d=map.points[i+1]-map.points[i];
        return d.left()*(1/std::max(.01f,d.length()));
    };
    if(j==way.first)return normal(j);
    if(j+1==way.end)return normal(j-1);
    XY a=normal(j-1),b=normal(j);
    return (a+b)*(1/std::max(.85f,1+a.dot(b)));
}
// Borrow the actual land colours at the corners of the fine grid, so
// track highlights share the terrain material, shadows and close detail.
struct GroundLight {
    static constexpr int nx=571,ny=181;
    std::vector<Vec3> light;
    // Every terrain LOD contains the 60 m lattice, including outside
    // the high-resolution core. Reuse its daylight for all street edges.
    std::vector<float> daylight=std::vector<float>(401*151,1.f);
    float at(XY p) const {
        float x=std::clamp(p.x/60.f,0.f,400.f),y=std::clamp(p.y/60.f,0.f,150.f);
        int i=std::min(399,int(x)),j=std::min(149,int(y));
        auto a=&daylight[i+401*j];
        float u=x-i,v=y-j;
        return (1-v)*(a[0]+u*(a[1]-a[0]))+v*(a[401]+u*(a[402]-a[401]));
    }
    GroundLight(const Scene &s):light(nx*ny,Vec3{1,1,1}){
        for(const auto &patch:s.patches){
            if(s.world[patch.range.first].kind!=0)continue;
            if(patch.centre.x<0||patch.centre.y<0||patch.centre.x>24000||patch.centre.y>9000)continue;
            for(int j=patch.range.first;j<patch.range.first+patch.range.count;j++){
                const auto &v=s.world[j];
                int i=int(v.p.x)/60,k=int(v.p.y)/60;
                if(v.p.x==i*60&&v.p.y==k*60&&i>=0&&k>=0&&i<=400&&k<=150)
                    daylight[i+k*401]=v.c.y;
            }
            // Retain a compact 10 m light grid even on finer patches.
            if(patch.centre.x<9150||patch.centre.x>15150||patch.centre.y<2850||patch.centre.y>4950)continue;
            for(int j=patch.range.first;j<patch.range.first+patch.range.count;j++){
                const auto &v=s.world[j];
                int x=int(v.p.x)/10-930,y=int(v.p.y)/10-300;
                if(v.p.x!=(x+930)*10 || v.p.y!=(y+300)*10)continue;
                if(x>=0&&x<nx&&y>=0&&y<ny)light[x+nx*y]=v.c;
            }
        }
    }
    Vec3 at(int x,int y,XY p) const {
        auto a=light.data()+(x/10-930)+(y/10-300)*nx;
        auto blend=[](Vec3 a,Vec3 b,float t){
            return Vec3{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
        };
        return blend(blend(a[0],a[1],p.x*.1f),blend(a[nx],a[nx+1],p.x*.1f),p.y*.1f);
    }
};
// Clip a four-corner strip to the exact terrain triangles, with an
// optional subregion for features which depend on the crest light grid.
template<typename Callback>
inline void traceStrip(Scene &s,const XY (&pts)[4],int xMin,int yMin,int xMax,int yMax,Callback emit){
    XY lo=pts[0],hi=pts[0];
    for(auto q:pts){
        lo.x=std::min(lo.x,q.x);lo.y=std::min(lo.y,q.y);
        hi.x=std::max(hi.x,q.x);hi.y=std::max(hi.y,q.y);
    }
    // Split at tile boundaries before clipping. The Ring uses a 2.5 m
    // grid, then 5 and 10 m towards the edge of the local scenery.
    int x1=std::min(xMax,int(hi.x/300)*300),y1=std::min(yMax,int(hi.y/300)*300);
    for(int ty=std::max(yMin,int(lo.y/300)*300);ty<=y1;ty+=300)
        for(int tx=std::max(xMin,int(lo.x/300)*300);tx<=x1;tx+=300){
        float d=float(s.land.meshStep(tx,ty));
        int cells=int(300/d);
        int imin=std::max(0,int((lo.x-tx)/d)),imax=std::min(cells-1,int((hi.x-tx)/d));
        int jmin=std::max(0,int((lo.y-ty)/d)),jmax=std::min(cells-1,int((hi.y-ty)/d));
        for(int j=jmin;j<=jmax;j++)for(int i=imin;i<=imax;i++){
            float x=tx+i*d,y=ty+j*d;
            Clip c;
            XY base{x,y};
            for(auto q:pts)c.p[c.n++]=q-base;
            c=c.cut({1,0},0).cut({0,1},0).cut({-1,0},-d).cut({0,-1},-d);
            if(c.n<3)continue;
            auto elevation=[&](float i,float j){
                // The outer seam in Scene also meets the 300 m skirt.
                // Sample that edge identically on both sides of the map.
                return float(RoadGrade::vertex(s.land,i,j));
            };
            float z0=elevation(x,y),z1=elevation(x+d,y),z2=elevation(x,y+d),z3=elevation(x+d,y+d);
            auto half=[&](Clip h,float z,float sx,float sy){
                if(h.n<3)return;
                auto vertex=[&](XY p){
                    emit(XY{p.x+x,p.y+y},z+p.x*sx+p.y*sy,x,y);
                };
                for(int v=2;v<h.n;v++){
                    if((h.p[v-1]-h.p[0]).left().dot(h.p[v]-h.p[0])<.001f)continue;
                    vertex(h.p[0]);vertex(h.p[v-1]);vertex(h.p[v]);
                }
            };
            half(c.cut({-1,-1},-d),z0,(z1-z0)/d,(z2-z0)/d);
            half(c.cut({1,1},d),z1+z2-z3,(z3-z2)/d,(z3-z1)/d);
        }
    }
}
inline void drape(Scene &s,const GroundLight &sun,XY a,XY b,XY start,XY end,float offset,float w,float wearA,float wearB,bool shadow=false){
    float oa=offset+.16f*(wearA-.5f),ob=offset+.16f*(wearB-.5f);
    float wa=w*(.54f+.91f*wearA),wb=w*(.54f+.91f*wearB);
    XY pts[4]={a+start*(oa-wa),b+end*(ob-wb),b+end*(ob+wb),a+start*(oa+wa)};
    traceStrip(s,pts,9300,3000,14700,4500,[&](XY p,float z,float x,float y){
        int ix=int(x/10)*10,iy=int(y/10)*10;
        Vec3 c=sun.at(ix,iy,{p.x-ix,p.y-iy});
        float k=.89f+.23f*grain(uint32_t(y*7200+x))+.085f*(wearA+wearB);
        if(shadow)c={.65f*c.x,.70f*c.y,.79f*c.z};
        else c={k*c.x,k*1.02f*c.y,k*1.115f*c.z};
        s.world.push_back({{p.x,p.y,z+(shadow?.047f:.032f)},{0,0,1},c,0});
    });
}
// The profile reader and terrain-matched roadside meshes share these helpers.
#include "Streets.hpp"
inline void chalk(Scene& s,const Map& map,const GroundLight &sun){
    struct Section {const Way *way;size_t index;};
    std::vector<std::vector<Section>> cells(cols*rows);
    for(const auto &way:map.ways){
        if(way.kind<Foot || way.kind>Track)continue;
        for(size_t j=way.first;j+1<way.end;j++){
            XY a=map.points[j],b=map.points[j+1],c=(a+b)*.5f;
            if(c.x<9250||c.x>15050||c.y<2950||c.y>4850)continue;
            cells[cellOf(c)].push_back({&way,j});
        }
    }
    for(int i=0;i<cols*rows;i++){
        int first=int(s.world.size());
        for(const auto &part:cells[i]){
            size_t j=part.index;const Way &way=*part.way;
            XY a=map.points[j],b=map.points[j+1];
            XY start=side(map,way,j),end=side(map,way,j+1);
            int steps=1+int((b-a).length()/7.5f);
            float wear=grain(j);
            for(int n=1;n<=steps;n++){
                float u=float(n-1)/steps,v=float(n)/steps;
                XY p=a+(b-a)*u,q=a+(b-a)*v;
                XY pSide=start+(end-start)*u,qSide=start+(end-start)*v;
                float next=n==steps?grain(j+1):grain(j*9137+n);
                if(way.kind==Track){
                    float r=std::clamp(way.width*.225f,.58f,.87f);
                    for(float t:{-r,r})drape(s,sun,p,q,pSide,qSide,t,.24f,wear,next);
                }else{
                    float w=(way.flags&1)?.59f:way.kind==Foot?.19f:.39f;
                    drape(s,sun,p,q,pSide,qSide,0,w,wear,next);
                }
                wear=next;
            }
        }
        finish(s,i,first,475,245);
    }
}

} // namespace ridge
#include "Pasture.hpp"
namespace ridge {
#include "TrailDetails.hpp"
// Follow all local field fences, and those beside other mapped tracks.
// Wires are subpixel at these viewing distances.
inline void fencing(Scene &s,const Map &map,const GroundLight &sun,const std::vector<Opening>& openings){
    Grid coarse(2400,900);
    std::vector<uint8_t> beside(coarse.w*coarse.h,0);
    map.segments([&](const Way &way,XY a,XY b){
        if(way.kind<Foot || way.kind>Track || a.x<8500 || a.x>15800 || a.y<2400 || a.y>5300)return;
        coarse.stroke(a,b,19,[&](int i,float){beside[i]=1;});
    });
    std::vector<std::vector<XY>> posts(cols*rows);
    map.segments([&](const Way &way,XY a,XY b){
        if(way.kind!=Fence)return;
        int n=std::max(1,int((b-a).length()/4.15f+.5f));
        for(int i=0;i<n;i++){
            XY p=a+(b-a)*(float(i)/n);
            if(p.x<9310||p.x>14990||p.y<3010||p.y>4790)continue;
            if((locality(p)||beside[(899-int(p.y/10))*2400+int(p.x/10)])&&!nearGate(p,openings,.62f))
                posts[cellOf(p)].push_back(p);
        }
    });
    for(int i=0;i<cols*rows;i++){
        int first=int(s.world.size());
        for(auto p:posts[i]){
            auto id=uint32_t(p.x*128+p.y*1025);
            float z=landZ(s.land,p),h=1.03f+.3f*grain(id),r=.073f+.026f*grain(id+3);
            Vec3 wood=scaled(Vec3{128,111,91},.79f+.32f*grain(id+1));
            s.fencePosts.push_back({p.x,p.y,z+h});
            Vec3 cap[]={{p.x+r,p.y,z+h},{p.x-.5f*r,p.y+r*.866f,z+h},{p.x-.5f*r,p.y-r*.866f,z+h}};
            for(int j=0;j<3;j++){
                Vec3 a=cap[j],b=cap[(j+1)%3];
                quad(s.world,{a.x,a.y,z-.25f},{b.x,b.y,z-.25f},b,a,wood,.63f);
            }
            triangle(s.world,cap[0],cap[1],cap[2],{161,146,123});
            XY shade=XY{-2.06f,1.27f}*h,side={-.524f,-.852f};
            float dz=landZ(s.land,p+shade)-z;
            XY end=p+shade*std::clamp(h/std::max(.1f,h+dz),.52f,1.7f);
            drape(s,sun,p,end,side,side,0,.085f,.50f,.50f,true);
        }
        finish(s,i,first,182,225);
    }
}

// Resolve the approach side against the nearest public street. Colour
// breaks at property edges, hardstanding, paths and contact darkening
// are baked once. No per-frame polygons for individual garden plots.
inline void approaches(Scene& s,Map& map,const Grid& g){
    struct Edge{XY a,d;float radius;};
    std::vector<std::vector<Edge>> nearby(cols*rows);
    map.segments([&](const Way& road,XY a,XY b){
        if(road.kind<Lane||road.kind>Main)return;
        int x0=int((std::min(a.x,b.x)-48)/300),y0=int((std::min(a.y,b.y)-48)/300);
        int x1=int((std::max(a.x,b.x)+48)/300),y1=int((std::max(a.y,b.y)+48)/300);
        for(int y=y0;y<=std::min(rows-1,y1);y++)for(int x=x0;x<=std::min(cols-1,x1);x++)
            nearby[y*cols+x].push_back({a,b-a,.5f*road.width});
    });
    for(auto& h:map.houses){
        if(airdrome::customBuilding(h.p.x,h.p.y))continue;
        if(h.use==2||h.use==5||h.use==6||h.use==8)continue;
        bool yard=h.use==1||h.use==3;
        float nearest=yard?48:32;
        XY street{};float radius=0;
        for(auto e:nearby[cellOf(h.p)]){
            XY foot=e.a+e.d*sat(e.d.dot(h.p-e.a)/std::max(.001f,e.d.dot(e.d)));
            float range=(foot-h.p).length();
            if(range<nearest){nearest=range;street=foot;radius=e.radius;}
        }
        if(!radius)continue;
        if((street-h.p).dot(h.u.left())>0)h.u=h.u*(-1.f);
        uint32_t key=Roof(h).key;
        float pad=yard?4.1f:6.3f+4.5f*grain(key+67);
        auto& dst=s.ground.pixels;
        Vec3 lawn=scaled({114,124,73},.82f+.34f*grain(key+22));
        Vec3 gravel=scaled({165,147,121},.76f+.31f*grain(key+69));
        g.box(h,{},pad,[&](int i,float d,float){
            Vec3 tint=yard?gravel:lawn;
            if(d>.55f)s.surfaces[i]=yard?4:2;
            if(!yard && d<1.45f&&grain(key+86)<.69f){
                tint={63,77,42};
                if(d>.38f)s.surfaces[i]=5;
            }
            paint(dst[i],scaled(tint,.94f+.12f*grain(i)),sat(d*.55f)*(yard?.77f:.78f));
        });
        Grid plots(4800,1800);
        plots.box(h,{},pad,[&](int i,float,float){s.cultivation.pixels[i]&=0xff00ffffu;});
        if(!yard&&h.l<28.f&&h.w<19.f){
            // A short rear plot, aligned to the back wall. Dedicated
            // survey strips and drive cuts are composited over this fill.
            float depth=pad*(.89f+.20f*grain(key+144));
            XY normal=h.u.left(),rear=h.p+normal*((h.w+depth)*.5f);
            float width=std::min(h.l+1.7f,14.f);
            s.plots.push_back({rear.x,rear.y,normal.x,normal.y,depth,width,-1.f,grain(key+30)});
        }
        // Where the floor plan is shallow, allow a paved strip along a
        // portion of the rear wall. The ground shader clips other uses.
        if(!yard&&h.l<28.f&&h.w<19.f&&grain(key+32)<.81f){
            float depth=2.5f+2.6f*grain(key+63);
            XY terrace=h.p+h.u.left()*(.5f*(h.w+depth))+h.u*((grain(key+81)-.5f)*.37f*h.l);
            s.plots.push_back({terrace.x,terrace.y,h.u.x,h.u.y,h.l*(.43f+.49f*grain(key+47)),depth,2.f,grain(key+68)});
        }
        XY door=h.p-h.u.left()*(h.w*.49f),path=street-door;
        if(path.length()<2.5f||path.dot(h.u.left())>1.f)continue;
        float run=path.length()-radius;
        if(run>1.f&&run<20.f){
            XY axis=path*(1.f/path.length()),mid=door+axis*(run*.5f);
            float width=yard?5.6f:1.6f+grain(key+46)*2.1f;
            s.plots.push_back({mid.x,mid.y,axis.x,axis.y,run,width,1.f,grain(key+70)});
        }
        g.stroke(door,street,yard?3.4f:1.8f,[&](int i,float d){
            if(d<(yard?3.1f:1.6f))s.surfaces[i]=4;
            paint(dst[i],gravel,(yard?.73f:.57f)*sat((yard?3.4f:1.8f)-d));
        });
    }
}
inline bool add(Scene& s,const std::string &root,const Image& canopy,landscape::Shadows& shade,const std::vector<uint8_t>& blocked){
    Map map;
    if(!map.load(root) || s.ground.w<1 || s.ground.h<1 || s.ground.w*3!=s.ground.h*8
        || s.ground.pixels.size()!=size_t(s.ground.w)*s.ground.h)return false;
    // The fitted rectangle of Rock Mill includes the octagonal tower.
    // Retain its east domestic wing and make room for the separate smock.
    for(auto& h:map.houses)if((h.p-XY{10820.1f,5688.57f}).length()<.15f){
        h.p=h.p-h.u*2.74f;
        h.l-=5.48f;
        std::swap(h.l,h.w);h.u=h.u.left();h.style=1;
    }
    // Assign three pairs of walkers to mapped public rights of way near
    // the ridge. Evaluate distance along each path in Life::update.
    std::array<std::vector<Vec3>,3> trails;
    constexpr XY marks[]={{10556,4088},{11543,4028},{11745,4058}};
    for(int i=0;i<3;i++){
        float nearest=140.f;
        for(auto& w:map.ways){
            if(w.kind<Foot||w.kind>Track)continue;
            float length=0,proximity=nearest;
            for(size_t k=w.first;k<w.end;k++){
                if(k>w.first)length+=(map.points[k]-map.points[k-1]).length();
                proximity=std::min(proximity,(map.points[k]-marks[i]).length());
            }
            if(length<135.f||proximity>=nearest)continue;
            nearest=proximity;
            auto &trail=trails[i];trail.clear();length=0;
            for(size_t k=w.first;k<w.end;k++){
                if(k>w.first)length+=(map.points[k]-map.points[k-1]).length();
                trail.push_back({map.points[k].x,map.points[k].y,length});
            }
        }
    }
    s.life.setPaths(trails);
    s.traffic.plan(map,root);
    Grid g(s.ground.w,s.ground.h);
    if(!streets::landuse(s,root))return false;
    approaches(s,map,g);
    map.segments([&](const Way& way,XY a,XY b){
        surface(s.ground,g,way,a,b);
        if(way.kind!=Hedge&&way.kind!=Fence)
            g.stroke(a,b,std::max(1.45f,.5f*way.width+1.05f),[&](int i,float){s.surfaces[i]=1;});
    });
    std::vector<std::vector<const House*>> cells(cols*rows);
    for(const auto &h:map.houses){
        if(airdrome::customBuilding(h.p.x,h.p.y))continue;
        Roof(h).imprint(h,s,g);
        g.box(h,{},1.1f,[&](int i,float,float){s.surfaces[i]=1;});
        cells[cellOf(h.p)].push_back(&h);
    }
    // Subdivide busy villages into 100 m patches for the last few hundred
    // metres. A pilot passing the scarp does not pay for distant windows.
    constexpr int fine=3*cols;
    std::vector<std::vector<const House*>> facades(fine*rows*3);
    for(int i=0;i<cols*rows;i++){
        int first=int(s.world.size());
        bool country=cells[i].size()<18;
        for(const House* h:cells[i]){
            Roof roof(*h);
            roof.shadow(*h,s,g,shade);
            roof.build(*h,s,false);
            if((h->p.y>1900&&h->p.y<6250)||(h->p.x>4900&&h->p.x<7700&&h->p.y>=6250&&h->p.y<7450)){
                facades[int(h->p.y/100)*fine+int(h->p.x/100)].push_back(h);
            }
        }
        finish(s,i,first,country?3350.f:2420.f,275);
    }
    for(size_t i=0;i<facades.size();i++){
        if(facades[i].empty())continue;
        int first=int(s.world.size());
        for(const auto *h:facades[i])Roof(*h).build(*h,s,true);
        finish(s,int(i),first,392,105,100);
    }
    GroundLight sun(s);
    chalk(s,map,sun);
    if(!streets::build(s,map,root,canopy,shade,blocked,sun))return false;
    auto crossings=openings(map);
    std::vector<Opening> reserved;
    trailFurniture(s,crossings,readTrails(root),reserved,sun);
    fencing(s,map,sun,reserved);
    gates(s,crossings,sun);
    fieldHedges(s,map,reserved,sun);
    flock(s,map,sun);
    return true;
}
} // namespace ridge
#include "Motoring.hpp"
