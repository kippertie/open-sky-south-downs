#include "Convection.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <numeric>
#include <cstdlib>
#include <vector>
#include <sys/resource.h>
using Time=std::chrono::steady_clock;
static double elapsed(Time::time_point start){return std::chrono::duration<double>(Time::now()-start).count();}
static long memory(){rusage usage{};getrusage(RUSAGE_SELF,&usage);return long(usage.ru_maxrss/1048576);}
int main(int argc,char** argv){
    assert(argc>=2);
    Land land;auto a=Time::now();
    if(!land.load(std::string(argv[1])+"/Downs.bin"))return 2;
    printf("load %.4f s; %ld MiB max RSS\n",elapsed(a),memory());
#ifndef OLD_GRID
    size_t cells=0;double low=1e5,high=-1e5;
    for(auto r:xc::blocks){
        for(int j=0;j<12;++j)for(int i=0;i<12;++i){
            double x=r.e-502000+500+i*1000,y=r.n-108000+500+j*1000;
            assert(land.within(x,y));
            assert(land.airCover(x,y));
            double z=land.height(x,y);
            assert(std::isfinite(z)&&z>-400.&&z<1400.);
            low=std::min(z,low);high=std::max(z,high);++cells;
        }
    }
    printf("Sampled %zu km², height range %.2f..%.2f m\n",cells,low,high);
    assert(!land.within(xc::west-1,xc::south-1));
    if(argc>2 && std::string(argv[2])=="terrain")return 0;
#endif
    Weather w;w.day=soaring::Fair;w.from=4.4;w.speed=6.2;w.ordinal=argc>2?std::atoi(argv[2]):198;
    if(argc>3)w.fieldSources=std::atoi(argv[3]);
    auto& s=soaring::convection::localWorld();
    a=Time::now();
    s.reset(w,land);
    printf("init %.3f s, %zu sites, %zu stores, %ld MiB\n",elapsed(a),s.sites.size(),s.stores.size(),memory());
    fflush(stdout);
    a=Time::now();
    s.sync(w,land,0.,false);
    printf("noon %.3f s, %zu active, %zu clouds, %zu saves, %ld MiB\n",elapsed(a),s.active.size(),s.cloudPool.size(),s.saves.size(),memory());
    fflush(stdout);
    std::vector<double> times;
    std::vector<soaring::ThermalCore> list,wide;
    size_t found=0;
    for(int q=1;q<=15;++q){
        double t=q*20;
        a=Time::now();
        s.sync(w,land,t,false);
        auto m=Time::now();
        auto wind=w.sample(land,-54500,36250,970.,t);
        assert(std::isfinite(wind.z));
        double cost=elapsed(a);
        times.push_back(cost);
        soaring::thermalCores(land,w,t,950,-54500,36250,7300,list);
        soaring::thermalCores(land,w,t,950,-54500,36250,10700,wide);
        size_t n=0;
        for(auto c:wide)if(std::hypot(c.x+54500,c.y-36250)<=7300.)++n;
        assert(n==list.size());
        found+=list.size();
        if(q==1)printf("first step %.4f s, sample+local and full thermal query %.4f s\n",std::chrono::duration<double>(m-a).count(),elapsed(m));
    }
    std::sort(times.begin(),times.end());
    printf("20s advance w/index median %.4f s, max %.4f s, %zu cores, %ld MiB peak\n",times[7],times.back(),found,memory());
    a=Time::now();size_t clouds=0;
    for(int q=0;q<100;++q){
        soaring::Field field;soaring::lowerClouds(land,w,301.+q*.01,-54500,36250,15500,field);
        clouds+=field.size();
    }
    printf("lower clouds mean %.3f ms, n=%.1f\n",10*elapsed(a),.01*clouds);
    return 0;
}
