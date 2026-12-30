// Command line verification of the shipped runtime loader and animation.
#include "Scene.hpp"
#include "Landscape.hpp"
#include "Ridge.hpp"
#include "ReachBuild.hpp"
#include "CountyTraffic.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <set>
#include <numeric>
#include <stdexcept>
#include <tuple>
using Clock=std::chrono::steady_clock;
static void check(bool v,const char* msg){if(!v)throw std::runtime_error(msg);}
static double elapsed(Clock::time_point t){return std::chrono::duration<double,std::milli>(Clock::now()-t).count();}
using Emission=std::tuple<uint32_t,uint32_t,int,double,double,double,double,double>;
static std::vector<Emission> sample(const county::Network& network,Vec3 eye,double t,bool onlyLegacy){
    std::vector<Emission> v;
    network.visit(eye,t,[&](auto& r,uint32_t key,int j,int count,Axis p,Axis f,double limit,double fade,bool rider,bool bicycle){
        if(onlyLegacy&&r.regional)return;
        check(!r.regional||(!reach::original(p.x,p.y)&&xc::contains(p.x,p.y)),"XC vehicle outside footprint");
        check(std::isfinite(p.x+p.y+f.x+f.y+fade)&&f.dot(f)>.95&&fade>0.&&fade<=1.00001,"invalid pose");
        v.emplace_back(r.key,key,j,p.x,p.y,f.x,f.y,fade);
    });
    return v;
}
static void test(const std::string& base,const std::string& xcFile){
    auto t=Clock::now();
    county::Network network;
    check(network.load(base),"legacy load failed");
    std::cout<<"Legacy load ms "<<elapsed(t)<<" routes "<<network.lines.size()<<" points "<<network.shape.size()<<"\n";
    std::vector<Vec3> home{{-34220,35580,290},{15000,5200,300},{-42000,33000,280},
                           {0,15000,230},{-13200,24000,300},{64000,23200,260},{0,-15600,300}};
    std::vector<std::vector<Emission>> original;
    for(auto p:home)original.push_back(sample(network,p,219.6,true));
    t=Clock::now();
    auto& db=network.expansion;
    check(db.load(xcFile)&&db.file,"XC load failed");
    std::cout<<"XC load ms "<<elapsed(t)<<" routes "<<db.header.lines<<" points "<<db.header.points<<"\n";
    for(size_t i=0;i<home.size();++i)
        check(original[i]==sample(network,home[i],219.6,true),"legacy pose changed");
    std::set<int> active;size_t seamCrossings=0;double km[17]={};int largest=0;
    for(uint32_t i=0;i<db.header.lines;++i){
        const auto& r=db.routes[i];auto b=db.nodes+r.first;
        check(b->arc==0&&b->seconds==0,"bad departure");
        int prev=-2;
        for(unsigned j=0;j<r.number;++j){
            auto p=b[j];
            check(std::isfinite(p.x+p.y+p.arc+p.seconds)&&!reach::original(p.x,p.y),"non-finite or legacy point");
            int block=xc::index(p.x,p.y);
            check(block>=0,"route outside a scenery block");
            if(j&&block!=prev)++seamCrossings;
            if(block!=prev){active.insert(block);prev=block;}
            if(j){
                auto q=b[j-1];double d=std::hypot(q.x-p.x,q.y-p.y);
                check(d>.1&&d<190&&p.seconds>q.seconds&&p.arc>q.arc,"non-monotone route");
                check(std::abs(d-(p.arc-q.arc))<.02,"arc disagrees with shape");
            }
            auto cell=county::VehicleRoutes::cell(p.x,p.y);
            check(std::binary_search(db.refs+db.offsets[cell],db.refs+db.offsets[cell+1],i),"missing index member");
        }
        km[r.kind]+=(b[r.number-1].arc/1000.);
        largest=std::max(largest,int(b[r.number-1].arc));
    }
    std::cout<<"Tiles containing routes "<<active.size()<<"/"<<xc::tiles.size()<<" block crossings "<<seamCrossings
             <<" longest route m "<<largest<<" road km "<<std::accumulate(km+1,km+9,0.)
             <<" trail km "<<std::accumulate(km+9,km+16,0.)<<" rail km "<<km[16]<<"\n";
    std::array<size_t,5> totals{};size_t frames=0;std::vector<double> durations;
    for(auto tile:xc::tiles){
        for(int i=0;i<3;++i){
            Vec3 eye{float(tile.e-502000+3000*i+3000),float(tile.n-108000+3000*i+3000),220.f};
            const auto before=sample(network,eye,-223.125,false);
            for(double time:{17.,103.2,3550.7}){
                auto now=Clock::now();
                network.visit(eye,time,[&](auto& r,uint32_t id,int j,int count,Axis p,Axis f,double limit,double fade,bool rider,bool bicycle){
                    if(!r.regional)return;
                    check(std::isfinite(p.x+p.y+fade)&&!reach::original(p.x,p.y),"bad XC actor");
                    if(std::hypot(p.x-eye.x,p.y-eye.y)<limit)
                        ++totals[r.kind<=8?0:r.kind==16?1:rider?2:bicycle?3:4];
                });
                durations.push_back(elapsed(now));++frames;
            }
            check(sample(network,eye,-223.125,false)==before,"clock seek changed traffic");
        }
    }
    for(auto v:totals)check(v>0,"missing traffic mode");
    std::sort(durations.begin(),durations.end());
    std::cout<<"Across "<<frames<<" frame probes, road/rail/horse/bike/walker candidates";
    for(auto v:totals)std::cout<<" "<<v;
    std::cout<<"\nCPU visit ms p50/p95/p99/max "<<durations[frames/2]<<" "<<durations[frames*95/100]<<" "<<durations[frames*99/100]<<" "<<durations.back()<<"\n";
}
int main(int argc,char** argv){
    try{
        if(argc!=3)throw std::runtime_error("usage: verify OriginalResources XC/Journeys.bin");
        test(argv[1],argv[2]);return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
