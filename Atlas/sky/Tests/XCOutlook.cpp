#include "Core.hpp"
#include "Outlook.hpp"
#include <chrono>
#include <cstdio>
#include <memory>
int main(int argc,char **argv){
    if(argc!=2)return 2;
    auto land=std::make_unique<Land>();if(!land->load(std::string(argv[1])+"/Downs.bin"))return 3;
    using namespace planning::outlook;
    Weather w;w.day=soaring::Fair;w.ordinal=149;w.epoch=0;w.thermal=.65;
    for(auto layer:{Climb,Sky,Slope}){
        auto start=std::chrono::steady_clock::now();Grid g;
        g.calculate(*land,w,0.,layer);
        int active=0,north=0,west=0,east=0,all=0;
        for(int j=0;j<Grid::height;j++)for(int i=0;i<Grid::width;i++){
            const double x=g.east(i),y=g.up(j);
            int k=j*Grid::width+i;
            if(!std::isfinite(g.value[k]))return 4;
            if(!land->within(x,y)){if(g.ink[k].a)return 5;continue;}
            all++;
            if(!g.ink[k].a)continue;
            active++;
            if(y>550000)north++;
            if(x< -260000)west++;
            if(x>45000)east++;
        }
        std::fprintf(stderr,"Layer %d  %.3fs  sources %d  samples %d  active %d  north %d  west %d  east %d\n",
            int(layer),std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count(),g.sources,all,active,north,west,east);
        if(all!=4131000||!active||!north||!west||!east)return 6;
    }
}
