#include <ReachBuild.hpp>
#include <XCGardens.hpp>
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
using Clock=std::chrono::steady_clock;
int main(int argc,char**argv){
    assert(argc==5&&atoi(argv[4])>0);
    reach::Region region;assert(region.load(argv[1]));
    Land land;assert(land.load(std::string(argv[1])+"/Downs.bin"));
    FILE* f=fopen(argv[2],"r");assert(f);char buf[256];assert(fgets(buf,sizeof(buf),f));
    FILE* out=fopen(argv[3],"w");assert(out);
    std::fprintf(out,"id,e,n,tier,peak,local,houses,turned,units,drives,paths,cars,lawns,patios,divisions,plants,gates,courts,frontages,walls,triangles,us\n");
    reach::Page page;
    Mesh m,replay;
    pilotveg::Sites stems;
    int examined=0;
    while(fgets(buf,sizeof(buf),f)){
        int id,e,n,t,peak,local;
        assert(sscanf(buf,"%d,%d,%d,%d,%d,%d",&id,&e,&n,&t,&peak,&local)==6);
        if(id%atoi(argv[4]))continue;
        auto& entry=region.table.at(id);assert(entry.raw>=reach::planOffset);
        int h=(entry.raw-reach::planOffset)/11;
        assert(entry.tier==t&&t>=1&&t<=3);
        ++examined;
        if(!h){
            std::fprintf(out,"%d,%d,%d,%d,%d,%d,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0\n",id,e,n,t,peak,local);continue;
        }
        assert(page.load(region,id));assert(page.x==e-502000&&page.y==n-108000);
        int flipped=0;
        m.clear();auto start=Clock::now();
        reach::forHouses(page,land,[&](ridge::House house){
            auto before=house.u;
            xcgardens::orient(house,page,entry);
            assert(std::abs(std::abs(before.dot(house.u))-1)<.0001f);
            flipped+=before.dot(house.u)<0;
        });
        xcgardens::Designer design(page,land,entry,m);
        {pilotveg::Capture roots(stems,m);design.run();}
        auto& c=design.count;
        auto elapsed=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        assert(c.plants==int(stems.size())&&c.plants<=design.plantLimit&&c.cars<=design.carLimit);
        assert(m.size()/3<=design.limit/3+160);
        for(const auto& s:stems){
            assert(s.first<m.size()&&pilotveg::replaced(m[s.first].kind)&&s.type<=14);
            if(airdrome::tile(page.x,page.y))assert(!airdrome::keepClear(s.x,s.y)&&!airdrome::onStand(s.x,s.y));
        }
        assert(m.size()%3==0);
        for(size_t k=0;k<m.size();k+=3){
            for(size_t j=k;j<k+3;++j){
                auto& v=m[j];
                assert(std::isfinite(v.p.x+v.p.y+v.p.z+v.c.x+v.c.y+v.c.z+v.n.x+v.n.y+v.n.z));
                assert(v.p.x>page.x-1&&v.p.x<page.x+601&&v.p.y>page.y-1&&v.p.y<page.y+601);
                if(v.kind==1.75f){
                    float dz=v.p.z-xcgardens::groundAt(page,land,{v.p.x,v.p.y});
                    assert(v.n.z>=8.f&&v.n.z<=10.f);
                    if(!(dz>.003f&&dz<.06f))std::fprintf(stderr,"bias at %d %.4f %.4f %.4f\n",id,v.p.x,v.p.y,dz);
                    assert(dz>.003f&&dz<.06f);
                }
            }
            if(m[k].kind==1.75f){
                auto a=m[k].p,b=m[k+1].p,c=m[k+2].p;
                assert((b.x-a.x)*(c.y-a.y)>(b.y-a.y)*(c.x-a.x));
                ridge::XY mid{(a.x+b.x+c.x)/3,(a.y+b.y+c.y)/3};
                if(airdrome::tile(page.x,page.y))assert(!airdrome::keepClear(mid.x,mid.y));
            }
        }
        if(examined<120||id%100==0){
            replay.clear();xcgardens::draw(page,land,entry,false,replay);assert(replay.empty());
            entry.tier=0;xcgardens::draw(page,land,entry,true,replay);assert(replay.empty());
            entry.tier=t;
            {pilotveg::Capture roots(stems,replay);xcgardens::draw(page,land,entry,true,replay);}
            assert(replay.size()==m.size()&&(m.empty()||!memcmp(replay.data(),m.data(),m.size()*sizeof(Vertex))));
        }
        std::fprintf(out,"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%zu,%.2f\n",id,e,n,t,peak,local,h,flipped,c.units,c.drives,c.paths,c.cars,c.lawn,c.patios,c.divisions,c.plants,c.gates,c.courts,c.frontages,c.walls,m.size()/3,elapsed);
    }
    fclose(f);fclose(out);
    std::fprintf(stderr,"Verified %d pages\n",examined);
}
