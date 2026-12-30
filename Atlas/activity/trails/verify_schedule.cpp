#include "TrafficPlayback.hpp"

#include <cstdio>
#include <unordered_set>
#include <stdexcept>

namespace {
void expect(bool good,const char* why){
    if(!good)throw std::runtime_error(why);
}
struct Route {
    uint32_t first,number,key;
    int kind;
    bool one,aligned;
    double minX,minY,maxX,maxY;
    bool outer,individual=false;
};
}
int main(int argc,char** argv){
    using namespace county;
    using namespace county::flow;
    try{
        expect(argc>1,"usage: verify_schedule RESOURCES");
        const std::string root=argv[1];
        Header packed{};
        std::ifstream asset(root+"/Activity/Movements.bin",std::ios::binary);
        expect(bool(asset.read(reinterpret_cast<char*>(&packed),sizeof(packed))),"read movement header");
        Schedule schedule;
        expect(schedule.load(root,packed.lines,packed.points)&&schedule.ready(),"load world movement schedules");
        AtlasRoutes map;
        expect(map.load(root+"/Activity/Routes.bin")&&map.routes&&schedule.parts[2].lines&&
               map.header.lines==packed.lines[2],"load mapped national routes");

        const auto section=schedule.parts[2];
        std::unordered_set<uint64_t> used;
        uint64_t runners=0,walking=0,hiking=0,walkingGroup=0,easy=0;
        double lowestRunner=20.,highestRunner=0.;
        size_t count=0;
        for(uint32_t i=0;i<map.header.lines&&count<640;++i){
            const auto m=map.routes[i];
            if(m.kind<9||m.kind>14||m.kind==11)continue;
            const auto line=section.lines[i];
            if(line.metres<155.||line.peak<1.7f)continue;
            const auto* b=map.nodes+m.first;
            const auto p=b[m.number/2];
            const int e=std::floor((p.x+438000.)/12000.),n=std::floor((p.y+112200.)/12000.);
            const uint64_t cell=uint64_t(e)+(uint64_t(n)<<32);
            if(used.find(cell)!=used.end())continue;
            const auto* signals=section.signals+line.first;
            const bool suitable=std::any_of(signals,signals+line.number,[](const auto& x){
                  return !(x.flags&2)&&(x.flags&(1|4|8|64));
            });
            if(!suitable)continue;
            used.insert(cell);++count;
            const Route r{m.first,m.number,m.key,m.kind,bool(m.one),false,
                          m.minX,m.minY,m.maxX,m.maxY,true};
            for(int t=-7200+(i%149);t<=18000;t+=149){
                Diary diary(schedule,{p.x,p.y,0.f},double(t),174);
                auto collect=[&](const Route&,uint32_t,int j,int party,Axis pos,Axis dir,double,double fade,
                                 bool horse,bool cycle,const Actor& actor){
                    expect(std::isfinite(actor.speed+actor.progress+pos.x+pos.y+dir.x+dir.y+fade)&&
                           actor.speed>=0.&&actor.progress>=0.&&actor.progress<=line.metres,
                           "finite path position and progress");
                    if(actor.flags&trailfit::runnerFlag){
                        expect(actor.model==Walker&&j==0&&party==1&&!horse&&!cycle,
                               "solo runner stays in its path class");
                        ++runners;
                        if(actor.speed>=1.97)++easy;
                        lowestRunner=std::min(lowestRunner,actor.speed);
                        highestRunner=std::max(highestRunner,actor.speed);
                    }else if(actor.model==Walker){
                        ++walking;
                        if(party>=3)++walkingGroup;
                    }else if(actor.model==Hiker)++hiking;
                };
                diary.route(r,b,2,i,collect);
            }
        }
        expect(count>=100&&runners>=10&&walking>=100&&hiking>=100&&walkingGroup>0,
               "national sample covers hikers, families and runners");
        expect(easy>=runners*.80,"run gaits match the scheduled speed");
        std::printf("%zu blocks sampled, %llu walker draws, %llu hiker draws, %llu runner draws, %llu group draws\n",
                    count,walking,hiking,runners,walkingGroup);
        std::printf("Runner speed %.2f–%.2f m/s, %llu samples in run gait\n",lowestRunner,highestRunner,easy);
        return 0;
    }catch(const std::exception& e){
        std::fprintf(stderr,"Schedule verification: %s\n",e.what());return 1;
    }
}
