// Diagnostic for the actual near-detail gardens, drives and door paths.
// Run a list of simulator camera positions, counting each 600m block once.
#include "ReachBuild.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <set>
#include <sstream>
int main(int argc,char **argv){
    if(argc<3)return 2;
    std::string root=argv[1];Land land;
    if(!land.load(root+"/Downs.bin")||!land.region)return 3;
    reach::Region region;
    if(!region.load(root))return 4;
    std::puts("place,e,n,tier,homes,drives,paths,cars,lawn,patios,divisions,plants,gates,courts,fronts,walls,triangles,ms,mappedDrives,mappedDoors,mappedGates,mappedTrees,joins,greenEnds,dividers,measuredEnds,backEnds,tracedBacks,coaches,stalls,parishWalls,markerStones,kiosks,postboxes,gableDoors,pads,aprons,alleys,sideGates,shops,pavedShops,highStreet,shortWalks,premises,landings,connections,flanks,backSpace,backEligible,backTests,backGardens,recovered,gardenPaths,beds,outhouses,kerbPaths,extraDivisions,sharedFronts,sharedMeasured");
    std::set<int> pages;
    for(int i=2;i<argc;i++){
        std::ifstream positions(argv[i]);assert(positions);
        std::string line;
        while(std::getline(positions,line)){
            std::istringstream in(line);float x,y;std::string name;
            if(!(in>>name>>x>>y))continue;
            int a=int(x-502000.f-reach::west)/600;
            int b=int(y-108000.f-reach::south)/600;
            for(int v=b-1;v<=b+1;++v)for(int u=a-1;u<=a+1;++u){
                if(!reach::valid(u,v))continue;
                int id=u+v*reach::columns;
                if(!pages.insert(id).second)continue;
                const auto& entry=region.table[id];
                if(!entry.packed||!entry.homes.data)continue;
                reach::Page p;assert(p.load(region,id));
                if(p.core)continue;
                Mesh m;
                xcgardens::Designer garden(p,land,entry,m);
                auto t=std::chrono::steady_clock::now();
                garden.run();
                double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
                auto& stats=garden.count;
                if(!stats.units&&!stats.premises)continue;
                assert(m.size()%3==0);
                for(auto& v:m){
                    assert(std::isfinite(v.p.x)&&std::isfinite(v.p.y)&&std::isfinite(v.p.z));
                    assert(v.p.x>p.x-11&&v.p.x<p.x+611&&v.p.y>p.y-11&&v.p.y<p.y+611);
                }
                std::printf("%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%zu,%.3f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",name.c_str(),p.x+502000,p.y+108000,
                    entry.tier,stats.units,stats.drives,stats.paths,stats.cars,stats.lawn,stats.patios,stats.divisions,stats.plants,
                    stats.gates,stats.courts,stats.frontages,stats.walls,m.size()/3,elapsed,
                    stats.mappedDrives,stats.mappedDoors,stats.mappedGates,stats.mappedTrees,stats.joins,
                    stats.greenEnds,stats.dividers,stats.measuredEnds,stats.backEnds,stats.tracedBacks,stats.coaches,stats.stalls,stats.parishWalls,stats.markerStones,stats.kiosks,stats.postboxes,stats.gableDoors,stats.pads,stats.aprons,stats.alleys,stats.sideGates,stats.shops,stats.pavedShops,stats.highStreet,stats.shortWalks,stats.premises,stats.landings,stats.connections,stats.flanks,stats.backSpace,stats.backEligible,stats.backTests,stats.backGardens,stats.recovered,stats.gardenPaths,stats.beds,stats.outhouses,stats.kerbPaths,stats.extraDivisions,stats.sharedFronts,stats.sharedMeasured);
                assert(stats.sharedMeasured<=stats.sharedFronts&&stats.sharedFronts<=stats.units);
                assert(stats.backTests<=stats.units&&stats.backGardens<=stats.backTests);
                assert(stats.connections<=stats.landings&&stats.landings<=stats.premises);
                assert(stats.highStreet<=stats.pavedShops&&stats.pavedShops<=stats.shops);
            }
        }
    }
}
