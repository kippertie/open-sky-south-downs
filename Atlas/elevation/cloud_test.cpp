#include "Convection.hpp"
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <vector>
#include <random>
using namespace soaring;
int main(int argc,char** argv){
    assert(argc>=2);
    Land land;assert(land.load(std::string(argv[1])+"/Downs.bin"));
    Weather w;w.day=Shear;w.speed=11.3;w.from=3.62;w.ordinal=196;w.shearMS=8.;
    w.pattern=fronts::Overgrowth;
    auto& world=convection::localWorld();
    world.sync(w,land,0.,false);
    std::mt19937 gen(785667);
    size_t seen=0,checked=0;
    for(int i=0;i<50;++i){
        auto block=xc::blocks[gen()%xc::blocks.size()];
        double radius=5000+gen()%44000;
        double x=block.e-502000+int(gen()%12000),y=block.n-108000+int(gen()%12000);
        for(int j=0;j<4;++j){
            double qx=x+j*200.,qy=y-j*150.,t=35.*i+2.5*j;
            Field actual,expected;
            lowerClouds(land,w,t,qx,qy,radius,actual);
            auto now=fronts::at(w,t);
            for(auto k:world.cloudPool){
                auto& p=world.active[k];
                Cloud c;
                if(!p.body(world.env,t,c))continue;
                fronts::adjust(c,now,t,p.h);
                double r=radius+std::max(c.rx,c.ry)+std::hypot(c.shearX,c.shearY);
                if(convection::sq(c.x-qx)+convection::sq(c.y-qy)<=r*r)expected.push_back(c);
            }
            fronts::append(expected,now,qx,qy,t,radius,&land);
            assert(expected.size()==actual.size());
            for(size_t k=0;k<expected.size();++k){
                assert(expected[k].id==actual[k].id);
                assert(std::abs(expected[k].water-actual[k].water)<1.e-7);
            }
            seen+=actual.size();
            checked+=world.cloudPool.size();
            double dt=world.cadence();
            auto first=std::lower_bound(world.active.begin(),world.active.end(),std::floor((t-61.)/dt),
                         [&](const auto& p,double step){return std::floor(p.start/dt)<step;});
            for(auto it=world.active.begin();it!=first;++it)assert(t-it->start>=61.);
        }
    }
    printf("Cloud visibility matched brute force in 200 views across %zu tracked and %zu visible cells.\n",checked,seen);
}
