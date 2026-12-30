// Standalone QA, linking only Land.cpp and zlib. Arguments:
// Resources priority.csv Wild.bin [sample stride=1] [site dump directory]
#include "ReachBuild.hpp"
#include "XCWild.hpp"
#include "FieldSurface.hpp"
#include <cassert>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace {
std::vector<grove::Site> leaders(const reach::Page& t){
    // The same private stream as reach::landscape, independent of whether
    // either the core or the new page draw hooks are enabled in a test build.
    uint32_t seed=(uint32_t(t.id)+1)*3266489917u;
    auto noise=[&](){seed=seed*1664525u+1013904223u;return float(seed>>8)/16777216.f;};
    std::vector<grove::Site> all;
    auto c=t.source.data()+3*reach::texels;
    for(int j=0;j<120;j+=2)for(int i=0;i<120;i+=2){
        int at=(j+2)*124+i+2,best=0,di=0;
        for(int off:{0,1,124,125})if(c[at+off]>best&&c[at+off]<64){
            best=c[at+off];di=off;
        }
        if(best<3)continue;
        float x=t.x+(i+di%124)*5.f+.3f+noise()*4.4f;
        float y=t.y+(j+di/124)*5.f+.3f+noise()*4.4f;
        if(airdrome::tile(t.x,t.y)&&airdrome::keepClear(x,y))continue;
        auto px=t.at(x,y);if((px&255)<137||((px>>8)&255)>80||(px>>31))continue;
        float h=std::min(28.f,best*.5f)*(.91f+.16f*noise());
        all.push_back({x,y,h+.56f,seed});
    }
    return all;
}
void payload(xc::Mapping& file,const char* path,reach::Region& r){
    assert(file.load(path,16,1u<<30));
    auto p=file.data();
    assert(!memcmp(p,"OSXCLD01",8));
    auto word=[&](size_t i){uint32_t w;assert(i+4<=file.size());std::memcpy(&w,p+i,4);return w;};
    assert(word(8)==r.table.size());
    size_t total=word(12),offset=16+8*total;
    size_t prev=0;
    for(size_t i=0;i<total;i++){
        size_t page=word(16+8*i);uint32_t length=word(20+8*i);
        assert(page<r.table.size()&&offset+length<=file.size()&&(!i||page>prev));
        r.table[page].wild={p+offset,length};
        offset+=length;prev=page;
    }
    assert(offset==file.size());
}
using Clock=std::chrono::steady_clock;
} // namespace
int main(int argc,char** argv){
    assert(argc>=4);
    std::string root=argv[1];
    Land land;assert(land.load(root+"/Downs.bin")&&land.region);
    reach::Region region;assert(region.load(root));
    xc::Mapping data;
    payload(data,argv[3],region);
    int stride=argc>4?std::max(1,atoi(argv[4])):1;
    std::ifstream in(argv[2]);assert(in);
    std::string line;
    std::getline(in,line);
    assert(line.find("id,e,n,tier")==0);
    int seen=0,checked=0;
    auto& out=std::cout;
    out<<"id,e,n,tier,peak,local,leaders,previous,bays,hedge,wood,thorn,turf,margin,chips,inferred_bays,inferred_roots,scrub,bracken,sprays,beds,bends,clipped,recovered,sprigs,skirt,forks,triangles,us\n";
    while(std::getline(in,line)){
        int id,e,n,tier,peak,local;
        assert(std::sscanf(line.c_str(),"%d,%d,%d,%d,%d,%d",&id,&e,&n,&tier,&peak,&local)==6);
        if(seen++%stride)continue;
        auto& entry=region.table.at(id);
        assert(entry.wild.data&&entry.tier==tier);
        reach::Page t;assert(t.load(region,id));
        assert(t.x==e-502000&&t.y==n-108000&&!t.core);
        xcwild::Survey s;assert(s.load(entry));
        if(!checked){
            auto entry2=entry;entry2.wild.size=3;assert(!s.load(entry2));
            entry2.wild.size=10;assert(!s.load(entry2));
            entry2.wild.size=entry.wild.size-1;assert(!s.load(entry2));
            Mesh empty;
            xcwild::draw(t,land,entry,false,empty);assert(empty.empty());
            entry2.tier=0;xcwild::draw(t,land,entry2,true,empty);assert(empty.empty());
            t.core=true;xcwild::draw(t,land,entry,true,empty);assert(empty.empty());t.core=false;
            assert(s.load(entry));
        }
        std::vector<grove::Site> major=leaders(t);
        // Recreate the already occupied close pass for every sampled page.
        {
            auto untouched=entry;untouched.wild={};
            reach::landscape(t,land,untouched,true,false);
        }
        auto roots=t.facade.woody;
        Mesh mesh;
        pilotveg::Capture capture(t.facade.woody,mesh);
        t.facade.woody=roots;
        mesh.reserve(16000);
        auto start=Clock::now();
        auto c=xcwild::scatter(t,land,entry,true,mesh,major);
        auto elapsed=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        auto& sites=t.facade.woody;
        assert(sites.size()==roots.size()+c.woody());
        assert(mesh.size()%3==0&&mesh.size()/3<=size_t(xcwild::triangles(tier)));
        assert(c.hedge<=145+86*tier&&c.wood+c.thorn+c.scrub<=xcwild::woodLimit(tier)&&c.grass()<=xcwild::grassLimit(tier)&&c.stones<=8*tier);
        assert(c.links<=xcwild::linkLimit(tier)&&c.linked<=xcwild::stemLimit(tier)&&c.scrub<=xcwild::scrubLimit(tier)&&c.beds<=29*tier);
        assert(c.recovered<=c.linked&&c.clipped<=c.bends&&c.bends<=c.links);
        assert(c.skirt<=c.sprigs&&c.forks<=c.sprigs);
        int extras=6*(c.sprigs+c.forks);
        assert(extras<=xcwild::sprigBudget(tier));
        assert(mesh.size()/3>=size_t(extras)&&mesh.size()/3-extras<=size_t(xcwild::groundBudget(tier)));
        for(auto& v:mesh){
            assert(std::abs(v.p.x-(t.x+300.f))<306.f&&std::abs(v.p.y-(t.y+300.f))<306.f);
            assert(std::isfinite(v.p.z)&&v.p.z<1500&&v.p.z>-400);
            assert(std::isfinite(v.n.z+v.n.y+v.n.x+v.c.z+v.c.y+v.c.x));
            assert(v.kind==1.f||crown(v.kind));
        }
        int grass=0;
        for(size_t i=0;i<mesh.size();){
            auto& v=mesh[i];
            if(!crown(v.kind)||pilotveg::replaced(v.kind)||int(v.n.x*8)+8*int(v.n.y*8)!=60){i+=3;continue;}
            assert(i+18<=mesh.size());
            auto& r=mesh[i+5];
            float x=.5f*(v.p.x+r.p.x),y=.5f*(v.p.y+r.p.y);
            float z=.5f*(v.p.z+r.p.z);
            assert(std::abs(z+.056f-fieldroll::floorAt(t,x,y,land))<.017);
            i+=18;++grass;
        }
        assert(grass==c.grass());
        std::ofstream dump;
        if(argc>5)dump.open(std::string(argv[5])+"/"+std::to_string(id)+".csv");
        int low=0;
        for(size_t i=roots.size();i<sites.size();i++){
            auto& q=sites[i];
            assert(q.type>=12&&q.type<=14&&q.h>.55f&&q.h<3.5f);
            int u=int((q.x-t.x)/5)+2,v=int((q.y-t.y)/5)+2;
            assert(u>=2&&u<122&&v>=2&&v<122);
            assert(!(s.mask[u+124*v]&xcwild::Keep));
            auto px=t.at(q.x,q.y);
            assert(!(px&0xe000ff00u)&&(px&255)>=174);
            assert(!airdrome::keepClear(q.x,q.y));
            float clearance=std::max(.89f,std::clamp(q.width*.4f,.2f*q.h,.94f*q.h));
            assert(!xcfootways::pathNear(t,entry,{q.x,q.y},clearance));
            bool linked=i>=roots.size()+c.hedge&&i<roots.size()+c.hedge+c.linked;
            if(linked){
                auto h=t.source[3*reach::texels+u+124*v];
                if(h==0){
                    unsigned at=u+124*v;
                    assert(s.low(at)>=1 && s.low(at)<=7);
                    assert(q.h<=1.58f&&q.h>=.81f);
                    assert(!(s.mask[at]&(xcwild::Wood|xcwild::Managed)));
                    int supporters=0;
                    for(int a=-2;a<=2;a++)for(int b=-2;b<=2;b++){
                        auto other=t.source[3*reach::texels+at+a+b*124];
                        if(a*a+b*b<=5&&other>=3&&other<=21)++supporters;
                    }
                    assert(supporters>=2);
                    ++low;
                }else assert(h>=3&&h<=21);
            }
            auto f=xcwild::ground(t,land,{q.x,q.y});
            assert(f.z-q.z>.045f&&f.z-q.z<.165f);
            assert(std::abs(f.z-fieldroll::floorAt(t,q.x,q.y,land))<.0002);
            if(dump)dump<<std::setprecision(10)<<q.x+502000<<','<<q.y+108000<<','<<q.h<<','<<(linked?1:i<roots.size()+c.hedge?2:0)<<'\n';
        }
        assert(low==c.recovered);
        if(stride>1||checked%37==0){
            // Rebuild in a fresh capture. Explicitly require bit-identical
            // geometry, including the colour, atlas and wind channels.
            Mesh again;
            auto old=sites;
            pilotveg::Capture second(t.facade.woody,again);
            t.facade.woody=roots;
            xcwild::draw(t,land,entry,true,again,major);
            assert(sites.size()==old.size()&&mesh.size()==again.size());
            if(!mesh.empty())assert(!memcmp(mesh.data(),again.data(),mesh.size()*sizeof(Vertex)));
            // The physical obstacle path must contain the very same roots.
            t.facade.mesh.clear();
            reach::landscape(t,land,entry,true,false);
            assert(sites.size()==old.size());
            for(size_t i=roots.size();i<sites.size();i++){
                auto separate=[&](const auto& p){
                    float dx=p.x-old[i].x,dy=p.y-old[i].y;
                    return dx*dx+dy*dy>.79f*.79f;
                };
                assert(std::all_of(major.begin(),major.end(),separate));
                assert(std::all_of(sites.begin(),sites.begin()+i,separate));
                assert(sites[i].key==old[i].key&&sites[i].h==old[i].h);
                assert(sites[i].x==old[i].x&&sites[i].y==old[i].y&&sites[i].z==old[i].z);
            }
        }
        out<<id<<','<<e<<','<<n<<','<<tier<<','<<peak<<','<<local<<','<<major.size()<<','
           <<roots.size()<<','<<c.bays<<','<<c.hedge<<','<<c.wood<<','<<c.thorn<<','<<c.turf<<','<<c.margin
           <<','<<c.stones<<','<<c.links<<','<<c.linked<<','<<c.scrub<<','<<c.bracken<<','<<c.sprays<<','<<c.beds
           <<','<<c.bends<<','<<c.clipped<<','<<c.recovered<<','<<c.sprigs<<','<<c.skirt<<','<<c.forks
           <<','<<mesh.size()/3<<','<<elapsed<<'\n';
        if(++checked%2000==0)std::cerr<<checked<<" pages\n";
    }
    assert(checked);std::cerr<<checked<<" passed\n";
}
