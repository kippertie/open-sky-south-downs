#include <ReachBuild.hpp>
#include <array>
#include <cassert>
#include <cstdio>
#include <chrono>
using namespace xcgardens;
struct Stats {
    double area=0,roof=0,driving=0,wet=0,farming=0,air=0;
};
int main(int argc,char** argv){
    assert(argc==4&&atoi(argv[3])>0);
    reach::Region region;assert(region.load(argv[1]));
    Land land;assert(land.load(std::string(argv[1])+"/Downs.bin"));
    std::array<Stats,11> stats{};
    FILE* in=fopen(argv[2],"r");assert(in);char buf[256];assert(fgets(buf,sizeof(buf),in));
    reach::Page t;Mesh m;
    while(fgets(buf,sizeof(buf),in)){
        int id;assert(sscanf(buf,"%d,",&id)==1);
        if(id%atoi(argv[3]))continue;
        auto& entry=region.table.at(id);assert(entry.tier>0);if(entry.raw==reach::planOffset)continue;
        assert(t.load(region,id));
        std::vector<ridge::House> houses;
        reach::forHouses(t,land,[&](auto& h){houses.push_back(h);});
        m.clear();
        {pilotveg::Capture roots(t.facade.woody,m);xcgardens::draw(t,land,entry,true,m);}
        bool field=airdrome::tile(t.x,t.y);
        for(size_t i=0;i<m.size();i+=3){
            if(m[i].kind!=1.75f)continue;
            auto& c=stats[int(m[i].n.z)];
            auto a=m[i].p,b=m[i+1].p,d=m[i+2].p;
            double area=.5*((b.x-a.x)*(d.y-a.y)-(b.y-a.y)*(d.x-a.x));
            assert(area>0);c.area+=area;
            XY centre{float((double(a.x)+b.x+d.x)/3.),float((double(a.y)+b.y+d.y)/3.)};
            for(auto& h:houses){
                XY delta=centre-h.p;
                if(std::abs(delta.x)>h.l||std::abs(delta.y)>h.l)continue;
                if(std::abs(h.u.dot(delta))<h.l*.5f-.08f&&std::abs(h.u.left().dot(delta))<h.w*.5f-.08f){
                    c.roof+=area;break;
                }
            }
            int q=t.at(centre.x,centre.y);
            if((q&255)<128)c.wet+=area;
            if(((q>>8)&255)>=138)c.driving+=area;
            if(t.pasture[t.cell(centre.x,centre.y)]&255)c.farming+=area;
            if(field&&airdrome::keepClear(centre.x,centre.y))c.air+=area;
        }
    }
    for(int i=8;i<=10;i++){
        auto a=stats[i];double k=100./a.area;
        std::printf("type %d area %.0f m2, roof %.4f%%, road %.4f%%, water %.4f%%, fields %.4f%%, airfield %.4f%%\n",i,a.area,a.roof*k,a.driving*k,a.wet*k,a.farming*k,a.air*k);
    }
}
