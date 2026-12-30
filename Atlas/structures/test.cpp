#include "XCStructuresMesh.hpp"
#include "XCStructuresStrike.hpp"
#include "StaticMesh.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>

namespace {
using namespace xc::structures;
struct Samples {
    Axis point{},bladePoint{},highest{0,0,-1e6};
    int count=0,blades=0;
    void update(Axis a,Axis b){
        if(a.z>highest.z)highest=a;
        if(b.z>highest.z)highest=b;
    }
    void line(Axis a,Axis b,double,Vec3){
        assert((b-a).length()>.0001);
        if(!count++)point=(a+b)*.5;
        update(a,b);
    }
    void column(Axis a,Axis b,double,double,Vec3){
        assert(b.z>a.z);
        if(!count++)point=(a+b)*.5;
        update(a,b);
    }
    void blade(Axis a,Axis b,Axis,double,double,Vec3){
        assert((b-a).length()>.0001);
        ++blades;bladePoint=(a+b)*.5;
        update(a,b);
    }
};
void geometry(){
    Axis a{-1,0,0},b{1,0,0},u{0,-1,0},v{0,1,0},z{0,0,1};
    assert(segment2(a,b,u,v)==0.);
    assert(segment2(a,b,a+z,b+z)==1.);
    assert(segment2(a,a,b,b)==4.);
    assert(segment2(a,b,z,z)==1.);
    assert(crossed(a,b,u+z,v+z,z*(-2),.001));
    assert(!crossed(a,b,u+z,v+z,z*(-.96),.039));
    assert(crossed(a,b,u+z,v+z,z*(-.96),.041));
    assert(crossed(z*.5,z*2.,u,v,z,.01));
    assert(!crossed(z*.5+u*2.,z*2.+u*2.,u,v,z,.01));
    Flight f;strike::Envelope env;
    auto point=[&](Axis p){env.count=1;env.lines[0]={p,p,.05,0};};
    auto obstacle=[&](Axis p){
        point(p);
        Touch check{f,env,{},0.};
        check.column({},z*10.,3.,1.,{});
        return check.struck;
    };
    assert(obstacle({2.04,0.,5.}));
    assert(!obstacle({2.06,0.,5.}));
    assert(!obstacle({0.,0.,10.06}));
    auto rotor=[&](Axis p){
        point(p);
        Touch check{f,env,{},0.};
        check.blade({},z*20.,b,2.,.2,{});
        return check.struck;
    };
    assert(rotor({1.14,0,10.}));
    assert(!rotor({1.16,0,10.}));
    assert(!rotor({0,.1,10.}));
}
void exercise(const Land& land,const Index& index,bool live){
    size_t posts=0,links=0,dropped=0,legacyCount=0,collisions=0,tall=0,projecting=0;
    size_t pages=0,total=0,maxMesh=0;
    int visited[9]={};
    double maxOwner=0;
    Mesh mesh;
    auto collide=[&](Axis origin){
        Flight f;
        f.x=origin.x;f.y=origin.y;f.z=origin.z;
        f.hdg=0.;f.setAxes();
        strike::Envelope aircraft;
        assert(hit(land,f,origin,aircraft));
        ++collisions;
        if(f.z-land.height(f.x,f.y)>85.)++tall;
        f.z+=420.;origin.z=f.z;aircraft.count=0;
        assert(!hit(land,f,origin,aircraft));
    };
    for(int y=xc::south;y<xc::north;y+=600)
        for(int x=xc::west;x<xc::east;x+=600){
            auto* p=index.page(x,y);if(!p)continue;
            ++pages;
            assert(!legacy(x,y));
            assert(p==index.page(x+599.999,y+599.999));
            assert(p->overhang<470&&p->radius<1200.);
            mesh.clear();
            Painter painter{mesh};
            if(live)draw(mesh,land,x,y);
            index.visit(*p,[&](const Site& s){
                ++posts;
                int n=++visited[s.kind-Tower];
                assert(!legacy(s.x,s.y)&&p==index.page(s.x,s.y));
                if(!live)post(land,s,base(land,s),painter);
                else if(n<=50||n%211==0||s.h>85.){
                    Samples sam;
                    post(land,s,base(land,s),sam);
                    assert(sam.count);collide(sam.point);
                    if(s.h>85.)collide(sam.highest);
                    if(s.kind==xc::structures::Wind){assert(sam.blades==6);collide(sam.bladePoint);}
                }
            },[&](const Site& a,const Site& b,bool high){
                ++links;
                double mx=.5*(double(a.x)+b.x),my=.5*(double(a.y)+b.y);
                assert(!legacy(mx,my)&&p==index.page(mx,my));
                maxOwner=std::max(maxOwner,std::hypot(mx-a.x,my-a.y));
                if(!live)cables(land,a,b,high,painter);
                else {
                    Samples sam;
                    cables(land,a,b,high,sam);
                    if(!sam.count){++dropped;return;}
                    bool other=p!=index.page(sam.point.x,sam.point.y);
                    if(other)++projecting;
                    if(links<=120||links%239==0||(other&&projecting<=900))
                        collide(sam.point);
                }
            });
            assert(mesh.size()%3==0);
            for(auto& v:mesh){
                assert(v.kind==1.f||v.kind==1.125f);
                auto check=StaticVertex::encode(v);
                assert(std::isfinite(v.p.x)&&std::isfinite(v.p.y)&&std::isfinite(v.p.z));
                assert(std::abs(v.p.x-x-300.)<=300.1+p->overhang);
                assert(std::abs(v.p.y-y-300.)<=300.1+p->overhang);
                assert(v.kind==1.f||(check.kind==8&&check.v>0&&check.v<65535));
                if(legacy(v.p.x,v.p.y))++legacyCount;
            }
            total+=mesh.size();maxMesh=std::max(maxMesh,mesh.size());
        }
    if(!live){
        assert(posts==index.sites.size()&&links==index.spans.size());
        for(int n:visited)assert(n>0);
    }else assert(projecting&&collisions);
    assert(!legacyCount);
    std::printf("%zu pages, %zu posts, %zu wires, %zu omitted on slopes, %.1fm max owner offset, %zu extending (live), %zu vertices, %zu max/page, %zu contacts (%zu over 85m)\n",
                pages,posts,links,dropped,maxOwner,projecting,total,maxMesh,collisions,tall);
}
}
int main(int argc,char** argv){
    assert(argc==2);
    geometry();
    Land land;
    std::string path(argv[1]);
    auto start=std::chrono::steady_clock::now();
    if(path.size()>4&&path.substr(path.size()-4)==".bin"){
        xc::structures::Index idx;
        assert(idx.load(path));
        land.nx=land.ny=2;land.z.assign(4,0.f);
        exercise(land,idx,false);
    }else{
        assert(land.load(path+"/Downs.bin"));
        exercise(land,land.region->country->towers,true);
    }
    std::printf("%.3fs\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
}
