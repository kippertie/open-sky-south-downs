#include "Soaring.hpp"
#include <cassert>
#include <cstdio>
using namespace fronts;
static void check(const Weather& w,double x,double t){
    auto uncached=marine::Head(w,x,t);
    auto also=marine::section(w,x,t);
    assert(uncached.y==also.y&&uncached.focus==also.focus&&uncached.nx==also.nx&&uncached.ny==also.ny&&uncached.top==also.top&&uncached.speed==also.speed);
}
int main(){
    Weather w;w.ordinal=172;apply(w,SeaBreeze);w.epoch=7200.;
    double x=12050.;
    check(w,x,0.);
    w.frontKm=11.;check(w,x,0.);
    w.speed=5.;check(w,x,0.);
    w.contrast=7.;check(w,x,0.);
    w.mixingDepth=.8;check(w,x,0.);
    w.from=2.;check(w,x,0.);
    w.seed=99;check(w,x,0.);
    w.lapse=5.6;check(w,x,0.);
    w.development=.25;check(w,x,0.);
    w.epoch=7100.;check(w,x,100.);
    puts("Column cache keys valid");
    int count=0;double maxFlux=0,maxSlope=0,maxDivergence=0,maxJump=0,maxW=0;
    for(double contrast:{2.1,5.,8.,12.})
    for(double speed:{0.,3.6,7.5,16.})
    for(double heading:{0.,.4,1.6,3.14,4.71})
    for(double dt:{-16200.,0.,5000.,17800.}){
        apply(w,SeaBreeze);w.from=heading;w.speed=speed;w.contrast=contrast;w.epoch=0.;
        auto a=at(w,dt);
        if(a.pattern!=SeaBreeze)continue;
        for(double X:{-41500.,-32500.,0.,19500.,37500.,63000.,68500.}){
            marine::Head head(a,X,dt);double y0=head.y;
            double gradient=(front(a,X+.05,dt)-front(a,X-.05,dt))/.1;
            maxSlope=std::max(maxSlope,std::abs(gradient+head.nx/head.ny));
            for(double r:{-3500.,-1350.,-600.,-100.,0.,140.,360.,740.,1500.,3170.,3500.}){
                auto sample=[&](double Y,double h){
                    auto v=effects(a,X,Y,h+40.,h,dt);
                    assert(std::isfinite(v.x+v.y+v.z));
                    assert(landFraction(a,X,Y,dt,h)>=0.&&landFraction(a,X,Y,dt,h)<=1.);
                    maxW=std::max(maxW,std::abs(v.z));
                    return v;
                };
                double energy=0;
                auto y=y0+r/head.ny;
                for(int k=0;k<=160;k++){
                    double h=head.top*k/160.;
                    auto v=sample(y,h);
                    auto normal=[&](Wind v){return v.x*head.nx+v.y*head.ny;};
                    if(k==0||k==160)assert(std::abs(v.z)<1.e-10);
                    if(k==160)assert(std::abs(v.x)+std::abs(v.y)<1.e-10);
                    energy+=(k==0||k==160?1.:k%2?4.:2.)*normal(v);
                    if(k%8==4){
                        double div=(normal(sample(y+.05/head.ny,h))-normal(sample(y-.05/head.ny,h))+
                          sample(y,h+.05).z-sample(y,h-.05).z)/.1;
                        maxDivergence=std::max(maxDivergence,std::abs(div));
                    }
                }
                maxFlux=std::max(maxFlux,std::abs(energy/480.));
                ++count;
            }
        }
    }
    printf("%d columns, peak |w| %.3f m/s, slope mismatch %.3g, normal divergence max %.3g /s, mean net transport residual %.3g m/s\n",count,maxW,maxSlope,maxDivergence,maxFlux);
    assert(maxSlope<1.e-6&&maxDivergence<1.e-6&&maxFlux<1.e-4);
}
