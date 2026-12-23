#pragma once
#include "AirModels.hpp"
#include <fstream>
#include <unordered_map>
#include "StationIndex.hpp"

// Six clothed adults share a 3 by 2 colour atlas with 1024 px tiles. Positions
// and smooth normals are welded. Texture seams are per corner so a collar
// or sleeve can move without opening the seam in the underlying mesh.
namespace launchview {
namespace rig {
struct Node {
    int16_t x,y,z;
    int8_t nx,ny,nz;
    uint8_t shade,a,b,weight,third,extra,dye;
};
static_assert(sizeof(Node)==16);
struct Map {
    std::array<V,9> bind{};
    std::vector<Node> nodes;
    std::vector<uint16_t> corners;
    std::vector<std::array<uint16_t,2>> uv;
    std::vector<uint8_t> materials;
    void index(station::Index::Body& body,std::vector<uint16_t>& bank)const{
        // Keep seams, material boundaries and separately rigged points.
        // This identity holds for every pose, including the radio grip.
        body={};
        if(corners.empty())return;
        std::unordered_map<uint64_t,uint16_t> shared;
        shared.reserve(nodes.size()*2);
        std::vector<uint16_t> order;
        order.reserve(corners.size());
        for(size_t i=0;i<corners.size();i++){
            const uint64_t key=uint64_t(corners[i])|(uint64_t(uv[i][0])<<16)
                |(uint64_t(uv[i][1])<<32)|(uint64_t(materials[i/3])<<48);
            auto [it,fresh]=shared.try_emplace(key,uint16_t(body.corner.size()));
            if(fresh){
                if(body.corner.size()>=65536){body={};return;}
                body.corner.push_back(uint32_t(i));
            }
            order.push_back(it->second);
        }
        body.order=station::Index::append(bank,order);
    }
    bool load(std::istream& stream){
        uint32_t counts[2];
        if(!stream.read((char*)counts,sizeof counts))return false;
        if(counts[0]<100||counts[0]>65535||!counts[1]||counts[1]>80000)return false;
        for(auto& x:bind){
            Vec3 q;
            if(!stream.read((char*)&q,sizeof q))return false;
            x=xyz(q);if(!(x.dot(x)<5.))return false;
        }
        nodes.resize(counts[0]);corners.resize(3*counts[1]);
        uv.resize(corners.size());materials.resize(counts[1]);
        auto take=[&](auto& data){
            return bool(stream.read((char*)data.data(),sizeof(data[0])*data.size()));
        };
        if(!take(nodes)||!take(corners)||!take(uv)||!take(materials))return false;
        for(const auto& v:nodes)
            if(v.a>=13||v.b>=13||v.third>=13||int(v.weight)+v.extra>255||v.dye>6||!(v.nx||v.ny||v.nz))return false;
        for(auto j:corners)if(j>=nodes.size())return false;
        for(auto j:materials)if(j>2)return false;
        return true;
    }
};
// The rest skeleton differs slightly for each source. Take the shortest
// rotation to the posed bone and stretch only along its length, leaving
// shoulders, trouser cuffs and shoes at their authored widths.
struct Bone {
    V base,x,y,z;
    V apply(V p)const{return x*p.x+y*p.y+z*p.z;}
    void rigid(V source,Frame target){
        x=target.r;y=target.f;z=target.u;
        base=target.o-apply(source);
    }
    void fit(V a,V b,V c,V d){
        V p=(b-a).unit(),q=(d-c).unit(),k=p.cross(q);
        double f=1./std::max(1.e-7,1.+p.dot(q));
        double scale=(d-c).length()/std::max(.10,(b-a).length());
        auto swing=[&](V v){
            return v+k.cross(v)+k.cross(k.cross(v))*f+q*((scale-1.)*p.dot(v));
        };
        x=swing({1,0,0});y=swing({0,1,0});z=swing({0,0,1});
        base=c-apply(a);
    }
    void world(const Frame& frame){
        base=frame.at(base);x=frame.rotate(x);y=frame.rotate(y);z=frame.rotate(z);
    }
};
using Bones=std::array<Bone,13>;
inline Bones fit(const Map& m,const Pose& p,const Frame& actor){
    Bones bones;
    bones[0].fit(m.bind[0],m.bind[1],p.hip,p.chest);
    bones[12].rigid(m.bind[0],Frame{p.hip});
    bones[1].rigid(m.bind[2],Frame{p.neck,p.turn,p.tilt});
    for(int i=0;i<2;i++){
        double sign=i?1.:-1.;
        auto at=[&](int j){
            V v=m.bind[j];v.x*=sign;return v;
        };
        const auto& arm=p.arm[i];const auto& leg=p.leg[i];
        bones[2+2*i].fit(at(3),at(4),arm.root,arm.joint);
        bones[3+2*i].fit(at(4),at(5),arm.joint,arm.end);
        bones[6+3*i].fit(at(6),at(7),leg.root,leg.joint);
        bones[7+3*i].fit(at(7),at(8),leg.joint,leg.end);
        bones[8+3*i].rigid(at(8),Frame{leg.end,0.,-leg.toe});
    }
    for(auto& bone:bones)bone.world(actor);
    return bones;
}
inline Paint gain(Paint c,Paint source){
    return {c.x/source.x,c.y/source.y,c.z/source.z};
}
inline std::array<Paint,7> dye(int index,Clothes kit,Paint skin){
    constexpr Paint jacket[]={{17,25,44},{109,54,45},{77,104,112},
                              {114,112,96},{83,46,55},{77,93,103}};
    constexpr Paint trousers[]={{69,69,70},{180,172,162},{26,51,74},
                                {163,133,102},{12,15,23},{51,50,41}};
    constexpr Paint adult[]={{211,153,136},{221,179,167},{231,174,150},
                             {161,114,88},{242,189,162},{229,168,142}};
    constexpr Paint grey[]={{60,47,39},{157,155,149},{79,48,32},{38,35,34},{46,41,38}};
    auto neutral=Paint{1,1,1};
    return {neutral,gain(kit.fleece,jacket[index]),gain(kit.jeans,trousers[index]),
            gain(skin,adult[index]),gain(grey[kit.style%5],{157,155,149}),
            kit.style==16?Paint{.59f,.69f,.66f}:neutral,neutral};
}
inline float pigment(Paint colour,uint8_t shade){
    // Exactly 24 bits of tint in one float. Decode in the vertex stage,
    // before interpolation. The other two channels hold the atlas UV.
    auto q=[&](float c){return uint32_t(std::min(255.f,c*shade*(64.f/255.f)+.5f));};
    unsigned tint=q(colour.x)|(q(colour.y)<<8)|(q(colour.z)<<16);
    return float(tint)*(1.f/16777216.f);
}
inline void draw(const Map& m,int index,Crew& c,const Pose& p,Clothes kit,int rows,station::Index* packed=nullptr){
    const auto frame=fit(m,p,c.a.basis);
    const auto paint=dye(index,kit,c.complexion());
    struct Point { Vec3 p,n; float dye; };
    // Each smooth vertex needs the weighted bone solve once. The eye
    // and both actor shadow projections use the same corner references.
    static thread_local std::vector<Point> points;
    points.resize(m.nodes.size());
    for(size_t i=0;i<m.nodes.size();++i){
        const auto& v=m.nodes[i];
        V pos{v.x*.0001,v.y*.0001,v.z*.0001};
        V norm{double(v.nx),double(v.ny),double(v.nz)};
        const auto& a=frame[v.extra==255?v.third:v.weight==255?v.b:v.a];
        V q=a.base+a.apply(pos),n=a.apply(norm);
        if(v.weight>0&&v.weight<255){
            const auto& b=frame[v.b];double t=double(v.weight)/std::max(1,255-v.extra);
            q=mix(q,b.base+b.apply(pos),t);
            n=mix(n,b.apply(norm),t);
        }
        if(v.extra>0&&v.extra<255){
            const auto& b=frame[v.third];double t=v.extra/255.;
            q=mix(q,b.base+b.apply(pos),t);
            n=mix(n,b.apply(norm),t);
        }
        points[i]={point(q),point(n.unit()),pigment(paint[v.dye],v.shade)};
    }
    auto& buffer=c.a.m;
    auto first=buffer.size();
    const auto* body=packed?&packed->crew[index]:nullptr;
    bool shared=body&&packed->add(first,body->corner.size(),body->order);
    auto count=shared?body->corner.size():m.corners.size();
    buffer.resize(first+station::Index::padded(count));
    auto out=buffer.data()+first;
    constexpr float kind[]={1.0703125f,1.07421875f,1.078125f};
    const float start=(index%3)/3.f;
    const float top=float(index/3)/rows,scale=1.f/(65535.f*rows);
    for(size_t j=0;j<count;++j){
        const auto i=shared?size_t(body->corner[j]):j;
        const auto& v=points[m.corners[i]];
        auto uv=m.uv[i];
        out[j]={v.p,v.n,{start+uv[0]*(1.f/(3.f*65535.f)),top+uv[1]*scale,v.dye},
                kind[m.materials[i/3]]};
    }
}
} // namespace rig
struct Wardrobe {
    std::array<rig::Map,6> models;
    int rows=0;
    bool ready=false;
    bool load(const std::string& root){
        ready=false;
        std::ifstream stream(root+"/CrewModels.bin",std::ios::binary);
        char magic[8];
        if(!stream.read(magic,8)||std::string(magic,8)!="SDCREW16")return false;
        std::ifstream palette(root+"/CrewAtlas.png",std::ios::binary);
        unsigned char png[24];
        constexpr unsigned char head[]={
            137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,12,0,0,0
        }; // PNG signature, IHDR, 3072 wide
        if(!palette.read((char*)png,sizeof png)||!std::equal(std::begin(head),std::end(head),png)||
           (png[22]!=4&&png[22]!=8)||png[23]!=0)return false;
        rows=png[22]/4;
        for(int j=0;j<3*rows;j++)if(!models[j].load(stream))return false;
        ready=stream.peek()==std::char_traits<char>::eof();
        return ready;
    }
    int modelIndex(Clothes kit)const{
        const int style=kit.style;
        if(style==0||style==16)return 0;
        if(rows>1){
            if(style==7)return 4;
            if(style==4||style==6||style==8||style==15)return 5;
            if(style==3||style==9||style==10||style==14)return 3;
        }
        return kit.fitted()?2:1;
    }
    void portrait(Crew c,const Pose& p,Clothes kit,int held=-1,double contact=0.,station::Index* packed=nullptr)const{
        if(!ready){uniform(c,p,kit,true,held,contact);return;}
        int index=modelIndex(kit);
        rig::draw(models[index],index,c,p,kit,rows,packed);
        for(int j=0;j<2;j++){
            const auto& arm=p.arm[j];
            V wrist=arm.end;
            V dir=(wrist-arm.joint).unit();
            auto dark=tone(kit.fleece,.74);
            c.form(wrist-dir*.017,wrist+dir*.003,
                  {{0.,.042,.042,dark},{.35,.045,.045,kit.fleece},
                   {.73,.045,.045,dark},{.90,.041,.041,dark},
                   {.968,.034,.034,tone(dark,.6)},
                   {1.,.010,.010,tone(dark,.4)}},{1,0,0},18);
            hands(c,p,j,true,j==held?contact:0.);
        }
    }
};
}
