#include "TowSupport.hpp"
#include "LaunchView.hpp"
#include <cassert>
#include <cstdio>
using namespace launchview;
int main(){
    double delta=0.,correction=0.,join=0.,slope=0.;
    auto diff=[](double a,double b){return std::abs(a-b);};
    for(double run:{0.,.25,.5,.75,1.}){
        for(int phase=-2;phase<24;++phase){
            auto a=wingstride::sample(phase-1.e-7,run);
            auto b=wingstride::sample(phase,run);
            auto c=wingstride::sample(phase+1.e-7,run);
            for(int i=0;i<20;++i){
                join=std::max(join,diff(c.m[i],a.m[i]));
                slope=std::max(slope,diff(c.m[i]-b.m[i],b.m[i]-a.m[i])/1.e-7);
            }
        }
    }
    for(double stop:{1.3,2.58,6.,8.43,13.14}){
        for(double speed:{.75,2.52,4.66,6.21}){
            wingstride::Path path{stop,speed*.91};
            double length=stop+speed*.91;
            for(int i=0;i<=4096;++i){
                double d=length*i/4096.;
                auto p=path.at(d);
                auto left=path.at(d-.00001),right=path.at(d+.00001);
                delta=std::max(delta,diff((right.turns-left.turns)/.00002,p.inverseLength));
                for(double k:{0.,.5}){
                    double u=p.turns+k,n=std::round(u);
                    if(std::abs(u-n)>.30)continue;
                    double target=path.anchor(d,n-k);
                    auto q=path.at(target);
                    correction=std::max(correction,diff(q.turns,n-k)/q.inverseLength);
                }
            }
        }
    }
    printf("Largest jump over 2e-7 of a stride %.9f. Derivative mismatch %.9f.\n",join,slope);
    printf("Largest phase derivative error %.8f cycles/m. Contact inverse error %.7f mm.\n",delta,1000.*correction);
    fflush(stdout);
    assert(join<.00001&&slope<.0005&&delta<.0001&&correction<.001);
}

