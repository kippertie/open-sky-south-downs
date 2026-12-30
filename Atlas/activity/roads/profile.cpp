// Measure the actual metal surfaces separately from trim, mirrors, wheels
// and windows. All output is in mm at nominal ride height. Coordinate x
// runs rearwards from the front bumper to match a side elevation.
#include "CarBody.hpp"
#include <map>
#include <cstdio>
#include <cstring>
#include <stdexcept>
using namespace groundfleet;
namespace c=groundfleet::cars;
int main(){
    std::puts("name,length,width,top,wheelbase,overhang,tyre,tip_x,tip_z,hood_axle_z,scuttle_x,scuttle_z,bow,ridge,front_shoulder,rear_shoulder,roof_front_x,roof_front_z,roof_rear_x,roof_rear_z,rear_glass_x,rear_glass_z,rear_deck_z,bonnet_clearance");
    for(auto& spec:c::menu){
        c::Car car(spec,3);car.decks();
        auto base=car.windshield(1.,0.,0.),nose=car.endPanel(1.,0.,1.);
        auto glass=car.windshield(-1.,0.,0.),boot=car.endPanel(-1.,0.,1.);
        auto screen=car.windshield(1.,0.,1.),rear=car.windshield(-1.,0.,1.);
        std::map<double,double> p;
        double ridge=0.,clearance=10.;
        double bow=-100.,atAxle=0.;
        // Deck centre vertices in the highest-detail mesh. We also
        // measure the departure from a straight chord and the shoulder.
        for(const auto& q:car.parts){
            if(q.p.x<car.nose-1.e-4)continue;
            if(std::abs(q.p.y)<.0001)p[q.p.x]=q.p.z;
        }
        if(p.size()<2)throw std::runtime_error(spec.key);
        auto h=[&](double x){
            auto hi=p.lower_bound(x);
            if(hi==p.begin())return hi->second;
            if(hi==p.end())return p.rbegin()->second;
            auto lo=std::prev(hi);
            return c::mix(lo->second,hi->second,(x-lo->first)/(hi->first-lo->first));
        };
        for(auto [x,z]:p){
            double f=(x-base.x)/(nose.x-base.x);
            if(f>0&&f<1)bow=std::max(bow,z-c::mix(base.z,nose.z,f));
        }
        for(auto& q:car.parts)if(q.p.x>car.nose-.0001)ridge=std::max(ridge,q.p.z-h(q.p.x));
        // Even when the scuttle is ahead of the front axle as on vans,
        // the shoulder must not enter either wheel arch.
        for(int j=0;j<=500;j++){
            double x=c::mix(car.base,car.toe,j/500.);
            clearance=std::min(clearance,car.belt(x)-car.low(x,.018));
        }
        atAxle=h(car.ax);
        std::printf("%s",spec.key);
        for(double x:{spec.length,spec.width,spec.height,spec.base,spec.front,car.r*2.,
            car.front-nose.x,nose.z,atAxle,car.front-base.x,base.z,bow,ridge,
            car.belt(car.ax),car.belt(-car.ax),car.front-screen.x,screen.z,
            car.front-rear.x,rear.z,car.front-glass.x,glass.z,boot.z,clearance})
            std::printf(",%.0f",x*1000.);
        std::puts("");
    }
}
