// Exercise the same wall/roof selector and actual near/outer meshes the
// simulator uses. Takes an optional set of 12 km .roof files
// on the command line, or run without arguments for synthetic cases only.
#include "Ridge.hpp"
#include "StaticMesh.hpp"
#include <cassert>
#include <cstdio>
#include <array>
#include <unordered_set>

namespace {
using namespace ridge;
size_t homes=0,rowCount=0,known=0,inRegion=0,small=0,wear[4]={},triangles[2]={},tested=0;
unsigned long long largest[2]={};
std::array<size_t,16> cover{},wall{};
size_t finishes=0,panels=0,actual=0,fitCount=0,dimensioned=0,retained=0;
size_t knownFloors=0,consistent=0,changed=0;
void test(const House& h,bool shape=false){
    auto a=Roof(h);
    House b=h;b.reverse();
    auto q=Roof(b);
    assert(q.key==a.key && q.finish==a.finish && q.cover==a.cover);
    assert(q.height==a.height && q.rise==a.rise && q.tile.y==a.tile.y);
    assert(a.storeys(h)>0&&a.storeys(h)<=7);
    if(h.fit&&!(h.fit&4)&&(h.use==0||h.use==7)&&(h.style&7)){
        ++knownFloors;
        consistent+=(h.style&7)==a.storeys(h);
        changed+=a.storeys(h)!=std::clamp(int(a.height/2.52f+.28f),1,3);
        if(a.height>4.2f&&a.height<7.75f&&(h.style&7)==2)assert(a.storeys(h)==2);
    }
    if(h.survey.flags){
        ++finishes;
        shape=true;
        if(h.survey.colour()){
            assert(a.cladding<0);
            assert(std::abs(a.wall.x-h.survey.wall[0])<9.f);
        }
        if(h.survey.tile())assert(std::abs(a.tile.z-h.survey.roof[2])<11.f);
        if(h.survey.solar()){
            ++panels;assert(!a.reed);
            auto m=PanelFootprint::fit(h,a.rise,a.hip),r=PanelFootprint::fit(b,q.rise,q.hip);
            assert(r.good()==m.good());dimensioned+=h.survey.outline();
            if(m.good()){
                ++fitCount;actual+=h.survey.outline();
                assert(std::abs(m.a+r.a)<.002f&&std::abs(m.b+r.b)<.002f);
                if(h.survey.outline()&&std::abs(m.l*10.f-h.survey.l)<.1f)++retained;
                for(float i:{-.5f,.5f})for(float j:{-.5f,.5f}){
                    float x=m.a+i*m.l*m.c-j*m.w*m.s;
                    float y=m.b+i*m.l*m.s+j*m.w*m.c;
                    assert(std::abs(y)<.5f*h.w-.17f);
                    assert(std::abs(x)<.5f*h.l-.17f-std::min(a.hip,h.w*.365f)*(1-2*std::abs(y)/h.w));
                    if(a.rise>0.f)assert(m.b*y>0.f);
                }
            }
        }
    }
    b.reverse();assert(h.fit==b.fit);
    assert(!std::memcmp(&h.survey,&b.survey,sizeof(Survey)));
    assert(a.finish>=0&&a.finish<16&&a.cover>=0&&a.cover<16);
    assert(a.rise>=0.f&&a.height>0.f&&std::isfinite(a.hip));
    if(h.fit){
        static const int facings[]={-1,Brick,Flint,Render,Boards,Zinc,Panes};
        static const int roofs[]={-1,Slate,Clay,Clay,Tar,Zinc,Panes};
        if(h.facing){assert(h.facing<=6&&a.finish==facings[h.facing]);}
        if(h.covering){assert(h.covering<=6&&a.cover==roofs[h.covering]);}
    }
    auto hint=Hamlet::near(h.p);
    if(h.use==0||h.use==7){
        ++homes;rowCount+=h.row();known+=!!(h.facing||h.covering);
        ++cover[a.cover];++wall[a.finish];
        assert(a.surround>=0&&a.surround<=3);
        ++wear[a.surround];inRegion+=hint.influence>0.f;
        shape|=a.surround!=0||h.covering==3||a.key%1407u==0;
    }else shape|=(a.key%10471u==0);
    shape|=h.frontGable()||h.garageLink();
    if(!shape)return;
    ++tested;
    for(int layer=0;layer<2;++layer){
        Mesh m;
        a.draw(h,m,layer!=0,[&](XY u){
            return 135.f+(.063f*(u.x-h.p.x)-.073f*(u.y-h.p.y));
        });
        assert(m.size()%3==0);
        if(layer==0)assert(!m.empty());
        if(layer==0&&h.frontGable()){
            float z=-1.e5f;
            for(const auto& v:m)z=std::max(z,v.p.z);
            float lo=999.f,hi=-999.f;
            for(const auto& v:m)if(v.p.z>z-.029f){
                XY d{v.p.x-h.p.x,v.p.y-h.p.y};
                assert(std::abs(h.u.dot(d))<.096f);
                float offset=h.u.left().dot(d);lo=std::min(lo,offset);hi=std::max(hi,offset);
            }
            assert(hi-lo>=h.w-.175f);
        }
        triangles[layer]+=m.size()/3;
        largest[layer]=std::max(largest[layer],(unsigned long long)m.size()/3);
        for(const auto& v:m){
            auto finite=[](Vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);};
            assert(finite(v.p)&&finite(v.n)&&finite(v.c));
            auto p=StaticVertex::encode(v);
            assert(p.kind<=8);
            if(v.kind==1.5f)assert(p.normal<16||p.normal>=2048||p.normal==130);
        }
    }
}
void read(const char *name){
    std::ifstream fd(name,std::ios::binary);
    char magic[8];int a,b;
    uint32_t bytes[400];
    fd.read(magic,8);fd.read((char*)&a,4);fd.read((char*)&b,4);fd.read((char*)bytes,sizeof bytes);
    assert(fd&&std::string(magic,8)=="OSHOME01");
    std::string tint=std::string(name);
    tint.resize(tint.size()-5);tint+=".tint";
    std::ifstream input(tint,std::ios::binary|std::ios::ate);
    std::vector<uint8_t> data;
    if(input){
        data.resize(size_t(input.tellg()));
        assert(input.seekg(0).read((char*)data.data(),data.size()));
        size_t count=0;for(uint32_t n:bytes)count+=n/20;
        assert(Survey::check(data.data(),data.size(),a,b,count));
    }
    auto offset=Survey::header;
    for(int j=0;j<400;++j){
        size_t cursor=0,count=data.empty()?0:Survey::group(data.data(),j);
        if(count)assert(Survey::valid(data.data()+offset,count,bytes[j]/20));
        assert(bytes[j]%20==0);
        for(unsigned i=0;i<bytes[j];i+=20){
            uint8_t r[20];uint16_t v[5];fd.read((char*)r,20);assert(fd);
            std::memcpy(v,r,10);
            float x=a-502000+600*(j%20)+v[0]*.01f,y=b-108000+600*(j/20)+v[1]*.01f;
            float angle=int16_t(v[2])*.0001f;
            House h{{x,y},{std::cos(angle),std::sin(angle)},v[3]*.01f,v[4]*.01f,r[10],((r[16]&7)<<3)|((r[16]>>3)&7)};
            h.fit=r[11];h.plate=r[12];h.crown=r[13];h.facing=r[14];h.covering=r[15];
            h.family=uint16_t(r[17])+(uint16_t(r[18])<<8);h.fabric=r[19];h.runs=r[16]>>6;
            if(cursor<count){
                Survey u=Survey::get(data.data()+offset);
                if(u.slot==i/20){h.survey=u;offset+=sizeof(Survey);++cursor;}
            }
            if(v[3]>21000||v[4]<100||v[4]>9900){++small;continue;}
            h.applyAccommodation();
            test(h);
        }
        assert(cursor==count);
    }
    assert(data.empty()||offset==data.size());
    assert(fd.peek()==std::char_traits<char>::eof());
}
}
int main(int argc,char** argv){
    using namespace ridge;
    auto p=Hamlet::near({467500-502000,142438-108000});
    assert((p.walls&Hamlet::Flint)&&(p.roofs&Hamlet::PlainClayTile)&&p.influence>.8f);
    assert(!Hamlet::near({188000,894000}).influence);
    if(argc>1){
        for(int j=1;j<argc;++j)read(argv[j]);
    }else{
        std::unordered_set<int> shades;
        for(int i=0;i<6000;++i){
            House h{{-34500.f+float(i%69)*6,34438.f+float(i/69)*8},{1,0},6,7.5,7,2};
            h.fit=1|2|8|64|128;h.plate=55;h.crown=22;h.family=17+i/12;
            if(i%5==0)h.style|=6<<3;
            if(i%4==0)h.facing=(i/4)%7;
            if(i%3==0)h.covering=(i/3)%7;
            test(h,true);
            auto r=Roof(h);if(!h.facing)shades.insert(int(r.wall.x)+int(r.wall.y)*256);
        }
        assert(shades.size()>75 && wear[1]>0 && rowCount==6000 && tested==6000);
    }
    std::printf("homes %zu  party %zu  tagged %zu  regional %zu  outside limits %zu\n",homes,rowCount,known,inRegion,small);
    std::printf("brick %zu  stone %zu  wash %zu  slate %zu  clay %zu  pantile %zu\n",wall[Brick],wall[Flint],wall[Render],cover[Slate],cover[Clay],cover[Pantile]);
    std::printf("red dressings %zu  timber %zu  stone %zu\n",wear[1],wear[2],wear[3]);
    std::printf("storeys specified %zu consistent %zu adjusted %zu\n",knownFloors,consistent,changed);
    std::printf("mapped %zu PV %zu placed %zu dimensioned %zu placed %zu unscaled %zu\n",
                finishes,panels,fitCount,dimensioned,actual,retained);
    std::printf("mesh pairs %zu triangles %zu %zu maximum %llu %llu\n",tested,triangles[0],triangles[1],largest[0],largest[1]);
}
