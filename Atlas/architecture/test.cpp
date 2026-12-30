#include <XCArchitectureMesh.hpp>
#include <XCArchitectureStrike.hpp>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <set>
#include <fstream>
#ifndef ARCH_LIVE
// Synthetic undulating ground lets the unit tests exercise all locations
// before the terrain pack has arrived. Pass the live Data folder for DTM.
double Land::height(double x,double y)const{return 120.+9.*std::sin(.002*x)+1.7*std::cos(.008*y);}
#endif
namespace {
using namespace xc::architecture;
struct Builder {
    struct Fixture {
        Land land;
        Mesh world;
    }s;
    size_t patches=0;
    void finish(size_t begin,float distance,bool caster){
        assert(caster&&distance>=5000.f&&s.world.size()>begin);
        ++patches;
    }
};
void shellTests(){
    Axis a={0,0,5},b={5,0,5};
    assert(!shell(a,b,.25,0,10,20,10));
    assert(shell(a,{25,0,5},.25,0,10,20,10));
    assert(shell({-20,0,5},{20,0,5},.25,0,10,20,10));
    assert(shell({14.76,0,5},b,.25,0,10,20,10));
    assert(!shell({14.74,0,5},b,.25,0,10,20,10));
    assert(!shell({16,0,5},{16,1,5},.25,0,10,20,10));
    assert(shell({-16,15.2,5},{16,15.2,5},.25,0,10,20,10));
    assert(!shell({-16,15.3,5},{16,15.3,5},.25,0,10,20,10));
    assert(!shell({0,0,11},{30,0,11},.25,0,10,20,10));
}
void malformed(const std::string& good,const std::string& name){
    std::ifstream file(good,std::ios::binary);
    std::vector<char> bytes{std::istreambuf_iterator<char>(file),{}};
    assert(bytes.size()>64);
    auto write=[&](const auto& data){
        std::ofstream(name,std::ios::binary).write(data.data(),data.size());
        Index index;assert(!index.load(name));assert(index.sites.empty());
    };
    for(size_t pos:{0,8,12,16,24,28,32,36,40,44,45,46,47}){
        auto temp=bytes;
        if(pos>=16&&pos<44)std::memset(temp.data()+pos,255,4);else temp[pos]=char(255);
        write(temp);
    }
    auto legacy=bytes;
    std::memset(legacy.data()+16,0,8);write(legacy);
    bytes.pop_back();write(bytes);bytes.clear();write(bytes);
    assert(std::remove(name.c_str())==0);
    // Older XC scenery bundles omit the entire supplemental layer.
    Index optional;assert(optional.load(name)&&optional.sites.empty());
}
int run(int argc,char** argv){
    assert(argc>=3);shellTests();
    Builder b;auto& land=b.s.land;
#ifdef ARCH_LIVE
    auto r=std::make_shared<RangeGrid>();
    assert(r->loadXC(argv[1]));land.region=r;
    std::string file=std::string(argv[1])+"/XC/Architecture.bin";
#else
    auto g=std::make_shared<xc::Grid>();auto r=std::make_shared<RangeGrid>();
    std::string file=argv[1];
    auto ready=std::chrono::steady_clock::now();
    assert(g->buildings.load(file));
    std::printf("architecture read and index %.3f ms\n",1e3*std::chrono::duration<double>(std::chrono::steady_clock::now()-ready).count());
    r->country=g;land.region=r;
#endif
    auto index=registry(land);assert(index&&!index->sites.empty());
    malformed(file,argv[2]);
    auto start=std::chrono::steady_clock::now();install(b);
    std::printf("%zu static patches, %zu triangles, %.2f MiB in %.3f ms\n",b.patches,b.s.world.size()/3,
                b.s.world.size()*sizeof(Vertex)/1048576.,1e3*std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
    size_t n=0,coarse=0,detail=0,maxDetail=0,staticCount=0,checks=0;
    std::set<std::pair<int,int>> pages;
    Mesh mesh;
    constexpr Axis up{0,0,1};
    for(auto& s:index->sites){
        assert(xc::index(s.x,s.y)>=0&&!xc::structures::legacy(s.x,s.y));++n;
        pages.emplace(std::floor(s.x/600.),std::floor(s.y/600.));
        int owned=0;
        index->visit(s.x,s.y,[&](const Site& q){if(&s==&q)++owned;});assert(owned==1);
        if(s.flags&Replace)assert(index->replacements(s.x,s.y).contains(s.x,s.y));
        double z=land.height(s.x,s.y),bottom=foundation(land,s,z);
        Axis centre{s.x,s.y,z};
        if(s.flags&Static)++staticCount;
        for(bool near:{false,true}){
            mesh.clear();Mason(mesh,land,s).draw(near);
            assert(!mesh.empty()&&mesh.size()%3==0);
            if(near){detail+=mesh.size();maxDetail=std::max(maxDetail,mesh.size());}
            else if(!(s.flags&Static))coarse+=mesh.size();
            double high=-1e6;
            for(size_t i=0;i<mesh.size();i+=3){
                auto p=airside::xyz(mesh[i].p),q=airside::xyz(mesh[i+1].p),t=airside::xyz(mesh[i+2].p);
                double area=(q-p).cross(t-p).length();
                if(!(area>1.e-8))std::fprintf(stderr,"degenerate %f %f kind %d detail %d triangle %zu area %g\n",s.x,s.y,s.kind,near,i/3,area);
                assert(area>1.e-8);
            }
            for(auto& v:mesh){
                assert(std::isfinite(v.n.x+v.n.y+v.n.z+v.c.x+v.c.y+v.c.z));
                assert(v.kind==1.f||v.kind==1.5f);
                high=std::max(high,double(v.p.z));
                assert(std::abs(v.p.x-s.x)<110.&&std::abs(v.p.y-s.y)<110.&&v.p.z>=z+bottom-1.);
            }
            if(!near){
                if(std::abs(high-z-s.high)>=.01)
                    std::fprintf(stderr,"summit discrepancy at %.2f %.2f kind %u %.4f vs %.4f\n",
                                 s.x,s.y,s.kind,high-z,s.high);
                assert(std::abs(high-z-s.high)<.01);
            }
        }
        auto point=[&](Axis p,Axis sweep=Axis{}){
            Flight f;strike::Envelope env;
            env.count=1;env.lines[0]={p,p,.05,0};
            xc::structures::Touch test{f,env,sweep,sweep.length()};
            contact(s,z,bottom,test);
            ++checks;return test.struck;
        };
        assert(!point(centre+up*(s.high+.38)));
        if(s.kind==Cooler){
            auto p=centre+up*shellHeight(s,4);
            assert(!point(p));assert(point(p+Axis{shellRadius(s,4),0,0}));
            assert(point(p+Axis{shellRadius(s,4)+2.,0,0},{-4.,0,0}));
        }else{
            assert(point(centre+up*(s.eave-.3)));
            if(s.kind==Spire){
                assert(point(centre+up*(s.high-.1)));
                assert(!point(centre+up*(s.high-.1)+Axis{s.width*.32,0,0}));
            }
            // Exercise the aircraft broad phase and immutable page lookup
            // independently of all camera residency and visibility state.
            Flight f;f.x=s.x;f.y=s.y;f.z=z+.67*s.eave;strike::Envelope env;
            f.right={1.,0.,0.};f.forward={0.,1.,0.};f.up=up;
            assert(hit(land,f,{f.x,f.y,f.z},env));
        }
    }
    assert(staticCount==b.patches);
    size_t pageBase=0,pageDetail=0;
    for(auto [i,j]:pages){
        mesh.clear();page(mesh,land,600.*i,600.*j,false);pageBase+=mesh.size();
        mesh.clear();page(mesh,land,600.*i,600.*j,true);pageDetail+=mesh.size();
    }
    assert(pageBase==coarse&&pageDetail==detail);
    std::printf("%zu records, %zu occupied pages, %zu coarse, %zu close, max %zu close triangles/site, %zu point contacts verified\n",
                n,pages.size(),coarse/3,detail/3,maxDetail/3,checks);
    return 0;
}
}
int main(int argc,char** argv){return run(argc,argv);}
