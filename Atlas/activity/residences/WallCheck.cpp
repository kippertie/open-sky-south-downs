// Compare the actual close pass with and without street access on a
// fixed set of installed blocks. Inspect the static GPU format as well.
#include "ReachBuild.hpp"
#include "StaticMesh.hpp"
#include <chrono>
#include <cstdio>
#include <sstream>
#include <cassert>
#include <set>
using namespace ridge;
using Clock=std::chrono::steady_clock;
struct Summary {
    long long plots=0,homes=0,terraces=0,blind=0,bed=0,plant=0,pots=0,bins=0,adorned=0,open=0;
    long long pipes=0,total=0,drip=0,above=0,under=0,steps=0,clipped=0,flat=0,edges=0,gaps=0,large=0;
    Mesh visible,blocked;
    double ms=0.;
    template<class Sample,class Ground,class Space>
    void add(House h,Sample sample,Ground ground,Space space){
        ++plots;
        bool home=h.use==0||h.use==7;
        homes+=home;terraces+=home&&h.row();blind+=home&&h.noStep;
        visible.clear();blocked.clear();
        auto t0=Clock::now();
        auto roof=Roof(h);
        roof.draw(h,visible,true,sample,ground,space);
        ms+=std::chrono::duration<double,std::milli>(Clock::now()-t0).count();
        roof.draw(h,blocked,true,sample,ground,[](XY,float){return false;});
        assert(visible.size()>=blocked.size()&&visible.size()%3==0);
        long long extra=(visible.size()-blocked.size())/3,foliage=0,beds=0;
        total+=visible.size()/3;
        for(size_t j=0;j<visible.size();j+=3){
            const auto& v=visible[j];
            auto k=StaticVertex::encode(v);
            bool strip=k.kind==7&&k.normal>=40&&k.normal<=42;
            if(!strip&&k.kind!=5)continue;
            for(int i=0;i<3;i++){
                auto& u=visible[j+i];
                assert(std::isfinite(u.p.x+u.p.y+u.p.z+u.n.x+u.n.y+u.n.z+u.c.x+u.c.y+u.c.z));
                auto w=StaticVertex::encode(u);
                assert(k.kind==w.kind&&((k.normal^w.normal)&0xffffffu)==0);
            }
            Vec3 p=v.p,q=visible[j+1].p,r=visible[j+2].p;
            Vec3 t{q.x-p.x,q.y-p.y,q.z-p.z},u{r.x-p.x,r.y-p.y,r.z-p.z};
            float x=t.y*u.z-t.z*u.y,y=t.z*u.x-t.x*u.z,z=t.x*u.y-t.y*u.x;
            if(x*x+y*y+z*z<1e-13)++flat;
            if(strip){
                ++beds;
                XY spot{p.x+(t.x+u.x)/3,p.y+(t.y+u.y)/3};
                float clearance=p.z+(t.z+u.z)/3-ground(spot);
                above+=clearance>.088f;under+=clearance<-.011f;
                clipped+=clearance>.212f||clearance<-.135f;
                // Independent of the subdivision decision. Test the long
                // diagonal, both edges and the opposite half of each face.
                for(auto uv:{XY{.5f,.5f},XY{.5f,0.f},XY{0.f,.5f},XY{.67f,.18f},XY{.16f,.59f}}){
                    XY q{p.x+t.x*uv.x+u.x*uv.y,p.y+t.y*uv.x+u.y*uv.y};
                    float f=p.z+t.z*uv.x+u.z*uv.y-ground(q);
                    ++edges;gaps+=f>.088f||f<-.011f;large+=f>.212f||f<-.135f;
                }
            }else ++foliage;
        }
        assert(extra>=foliage);
        int solids=int(extra-foliage);
        int matched=0;
        for(int a=0;a<=2;a++)for(int b=0;b<=1;b++)for(int c=0;c<=2;c++)
            if(a*28+b*26+c*8==solids){++matched;pots+=a;bins+=b;pipes+=c;}
        assert(matched==1);
        bed+=beds>0;plant+=foliage>0;drip+=beds;steps+=extra;
        adorned+=home&&extra>0;
        open+=home&&!h.noStep&&extra>0;
    }
    void print(const char* label,int x,int y){
        if(plots)printf("%s,%d,%d,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%.5f\n",
            label,x,y,plots,homes,terraces,blind,bed,plant,pots,bins,adorned,open,
            total,drip,steps,flat,above,under,clipped,edges,gaps,large,pipes,ms);
    }
};
int main(int argc,char** argv){
    assert(argc>=3);
    std::string root=argv[1];
    Land land;assert(land.load(root+"/Downs.bin")&&land.region);
    reach::Region region;assert(region.load(root));
    std::puts("place,x,y,plots,homes,row,blind,beds,plants,pots,bins,adorned,open,total,drip,props,flat,high,low,clipped,edges,gaps,large,pipes,ms");
    {
        Map m;assert(m.load(root));
        DownsWallRoom room(m);Summary s;
        auto g=[&](XY q){return landZ(land,q);};
        for(auto& h:m.houses)if(!airdrome::customBuilding(h.p.x,h.p.y))
            s.add(h,g,g,[&](XY p,float r){return !region.pitches.occupied(p.x,p.y,r+.19f)&&room.free(h,p,r);});
        s.print("Core",502000,108000);
    }
    std::set<int> sampled;
    for(int i=2;i<argc;i++){
        std::ifstream f(argv[i]);assert(f);
        std::string row;
        while(std::getline(f,row)){
            std::istringstream parse(row);
            float a,b;std::string tag;
            if(!(parse>>tag>>a>>b))continue;
            int x=int(a-502000.f-reach::west)/600,y=int(b-108000.f-reach::south)/600;
            for(int v=y-1;v<=y+1;v++)for(int u=x-1;u<=x+1;u++){
                if(!reach::valid(u,v))continue;
                int id=u+v*reach::columns;
                if(!sampled.insert(id).second)continue;
                auto& e=region.table[id];
                if(!e.packed||!e.homes.data)continue;
                reach::Page p;assert(p.load(region,id));
                if(p.core)continue;
                auto cell=xc::places::cell(land,p.x,p.y);
                bool strip=airdrome::tile(p.x,p.y);
                xcfootways::OpenTreads paths(p,e);
                Summary s;
                reach::forHouses(p,land,[&](House h){
                    if(e.tier||h.fit)xcgardens::orient(h,p,e);
                    s.add(h,[&](XY q){return p.height(q.x,q.y,land);},
                          [&](XY q){return xcgardens::groundAt(p,land,q);},
                          reach::WallRoom{p,paths,cell,strip,h.p});
                });
                s.print(tag.c_str(),p.x+502000,p.y+108000);
            }
        }
    }
}
