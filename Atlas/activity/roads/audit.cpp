// Sample the actual flight scheduler on demand, incl a negative-time seek.
// Outputs candidate trajectories. Final renderability needs the separate
// terrain and building filters in the in-simulator inspection pass.
#include "Scene.hpp"
#include "ReachBuild.hpp"
#include "CountyTraffic.hpp"
#include "AtlasFlights.hpp"
#include <cassert>
#include <chrono>
#include <map>
#include <numeric>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <tuple>
#include <unordered_map>
using namespace county;
using namespace flow;
using Time=std::chrono::steady_clock;
double wall(Time::time_point start){return std::chrono::duration<double,std::milli>(Time::now()-start).count();}
struct Area{std::string name;double east,north;};
struct Pose{double x,y,speed;int model,category;};
inline uint64_t fingerprint(uint32_t r,uint32_t id,int j){return uint64_t(id)<<32|(r+uint32_t(j*373));}
int main(int argc,char** argv){
    if(argc<3)return 1;
    std::string report=argv[2];
    auto now=Time::now();
    auto n=std::make_unique<Network>();
    if(!n->load(argv[1])){std::cerr<<"Bad timetable\n";return 2;}
    assert(n->movement.ready()&&n->national.file);
    std::cout<<"Load "<<wall(now)<<" ms\n";
    std::ofstream totals(report+"/timings.csv");
    std::ofstream calls(report+"/poses.csv");
    totals<<"site,e,n,seconds,ms";
    for(auto it:label)totals<<","<<it;
    totals<<"\n";
    calls<<"site,e,n,seconds,route,id,model,style,kind,one,lane,x,y,hx,hy,tx,ty,speed,progress,visibility,cars,origin\n";
    std::vector<Area> sites;
    if(argc>3){
        std::ifstream f(argv[3]);Area s;
        while(f>>s.name>>s.east>>s.north)sites.push_back(s);
    }else{
        for(auto& x:atlasflights::starts)sites.push_back({x.key,x.e,x.n});
        sites.insert(sites.end(),{{"Lasham",467500,142438},{"M3",468007,152080},{"M25",505600,161200},{"A31",472885,139117},
             {"A9",289000,811070},{"A470",295500,270049},{"M62",411008,419402},{"M1",454443,298914},
             {"A34",448510,185000},{"M6",349800,464100},{"A303",406095,140695},{"A40",428000,210400},
             {"M8",252090,666750},{"Glasgow",257790,666800},{"London",531299,181545},{"Birmingham",409017,287395},
             {"Basingstoke",464011,151805},{"Dover",630160,142000},{"Bristol",360162,173549},
             {"Salisbury",414100,130500},{"BenMore",243410,724430},{"Arun",502650,111909}});
    }
    std::map<std::string,std::array<unsigned,Models>> roll;
    unsigned long long pairCount=0,errors=0,badJump=0,reverse=0,changing=0,regressing=0,admission=0;
    std::array<size_t,Models> total{};
    double worstJump=0.;
    std::ofstream glitches(report+"/jumps.csv");
    glitches<<"site,kind,region,aligned,z,one,id,route,lane,motion,speed,x,y,progress,step,excess,complement\n";
    for(auto& a:sites){
        Vec3 eye={float(a.east-502000),float(a.north-108000),200.f};
        std::array<int,Models> positions{};
        std::vector<double> performance;
        int samples=argc>4?std::atoi(argv[4]):36;
        for(int iter=0;iter<samples;iter++){
            int clock=std::lround((iter%24-12)*3600.+(iter*643)%3503);
            if(iter>35&&!(iter%3))clock=std::lround(6400.*sin(iter*1.84432));
            if(iter<12)clock=(iter-5)*1019;
            std::unordered_map<uint64_t,Pose> seen;
            unsigned count=0;
            for(int probe=0;probe<3;probe++){
                std::array<int,Models> row{};
                int found=0;
                double t=clock+(!probe?0:probe==1?.0333333333:0.);
                auto begin=Time::now();
                n->actors(eye,t,172,[&](const auto& r,uint32_t id,int j,int members,Axis p,Axis heading,double limit,double fade,bool rider,bool cycle,const Actor& v){
                    assert(std::isfinite(p.x+p.y+heading.x+heading.y+v.progress+v.speed+fade)&&fade>0&&fade<=1.00001&&v.model>0&&v.model<Models);
                    assert(std::abs(heading.dot(heading)-1.)<1.e-6);
                    assert(!r.outer||gb::atlas(p.x,p.y)>=0);
                    assert(v.speed>0&&v.speed<=80.);
                    if(v.model==Semi)assert(std::abs(v.trailer.dot(v.trailer)-1.)<1.e-5);
                    ++found;
                    auto key=fingerprint(r.key,id,j);
                    if(!probe)seen[key]={p.x,p.y,v.speed,v.model,r.kind};
                    else{
                        auto z=seen.find(key);
                        if(z!=seen.end()){
                            auto q=z->second;
                            double step=std::hypot(p.x-q.x,p.y-q.y);
                            if(probe==1){
                                ++pairCount;
                                if(q.model!=v.model)changing++;
                                double excess=step*30-std::max(q.speed,v.speed);
                                if(excess>6.&&r.kind<=8){++badJump;worstJump=std::max(worstJump,excess);}
                                double travel=(p.x-q.x)*heading.x+(p.y-q.y)*heading.y;
                                if(travel<-.03)++regressing;
                                if((r.kind<=8&&excess>6.)||travel<-.03){
                                    glitches<<a.name<<","<<r.kind<<","<<int(r.regional)+int(r.outer)<<","<<r.aligned<<","<<clock
                                    <<","<<int(r.one)<<","<<id<<","<<r.key<<","<<int(v.lane)<<","<<label[v.model]<<","<<v.speed<<","
                                    <<p.x<<","<<p.y<<","<<v.progress<<","<<step<<","<<excess<<","<<travel<<"\n";
                                }
                            }else{if(step>1.e-8||q.model!=v.model)errors++;else ++reverse;}
                        }else if(probe==2)errors++;
                    }
                    if(probe||j||fade<.08)return;
                    ++positions[v.model];++row[v.model];++total[v.model];
                    if(fade<.94)return;
                    auto& nr=roll[a.name][v.model];
                    if(nr++>=(emergency(v.model)?50:20))return;
                    calls<<std::fixed<<std::setprecision(6)<<a.name<<","<<a.east<<","<<a.north<<","<<clock<<","<<r.key<<","<<id<<","<<label[v.model]<<","<<int(v.variant)
                          <<","<<r.kind<<","<<r.one<<","<<int(v.lane)<<","<<p.x<<","<<p.y<<","<<heading.x<<","<<heading.y<<","<<v.trailer.x<<","<<v.trailer.y
                          <<","<<v.speed<<","<<v.progress<<","<<fade<<","<<members<<","<<int(r.regional)+int(r.outer)<<"\n";
                });
                double elapsed=wall(begin);
                if(!probe){
                    count=found;totals<<a.name<<","<<a.east<<","<<a.north<<","<<clock<<","<<elapsed;
                    for(int x:row)totals<<","<<x;
                    totals<<"\n";
                }
                if(probe==2){if(count!=found)++errors;performance.push_back(elapsed);}
            }
        }
        std::sort(performance.begin(),performance.end());
        auto sum=[&](int i,int j){return double(std::accumulate(positions.begin()+i,positions.begin()+j,0))/samples;};
        std::cout<<a.name<<" road "<<sum(Hatch,Diesel)<<" trains "<<sum(Diesel,Walker)<<" walker parties "<<sum(Walker,Horse)<<" cycles "<<sum(Cycle,Models)
                 <<" cpu-ms "<<performance[samples/2]<<" p95 "<<performance[size_t(.95*samples)]<<"\n";
    }
    for(int j=0;j<Models;j++)std::cout<<label[j]<<" "<<total[j]<<"\n";
    std::cout<<"1/30 s pairs "<<pairCount<<" rerun "<<reverse<<" errors "<<errors<<" switched "<<changing<<" jumps "<<badJump<<" peak excess "<<worstJump<<" regressions "<<regressing<<"\n";
    return errors||changing||regressing||badJump?1:0;
}
