#include "CloudFlights.hpp"
#include "ThermalTurn.hpp"
#include <cassert>
#include <cstdio>

// Command the existing 120 Hz pilot controls to hold an initial heading.
// The release glider and weather models advance freely throughout the leg.
static void level(Session& s,double course){
    const auto& f=s.f;
    double steer=.55*std::remainder(course-f.hdg,2*M_PI)-1.35*f.bank-.45*f.rollRate;
    double pull=.048*(f.ias-28.)-.075*(f.climb-f.airLift+.73);
    auto move=[](double& hand,double a){
        double to=thermalturn::pointer(std::clamp(a,-.66,.66));
        hand+=std::clamp(to-hand,-.011,.011);
    };
    move(s.x,steer);move(s.y,pull);
}
static void frontLegs(Land& land){
    // Reuse the new cockpit release at fixed heading and two offsets.
    // Neither the wind nor the height is pinned. No lookup of future lift.
    for(double offset:{0.,-2100.,2100.}){
        Session s;
        auto start=cloudflights::starts[9];
        assert(start.pattern==fronts::SeaBreeze);
        start.north+=offset;
        cloudflights::configure(s,start);
        s.reset();s.setPaused(false);
        double course=s.f.hdg,airChange=0.,begin=s.f.z;
        for(int i=0;i<90*30;i++){
            s.advanceWith(1./30.,land,[&](Session& r){level(r,course);});
            assert(!s.ended&&!s.outside&&!s.f.crashed&&!s.paused);
            assert(std::isfinite(s.f.x+s.f.y+s.f.z+s.f.ias));
            airChange+=s.f.airLift/30.;
            if((i+1)%900==0)printf("Start offset %+.0f m north, %.0f s, height %.1f m, change %+.1f m, air %+.2f m/s mean, %+.1f kt net, %.0f m east\n",
              offset,s.f.time,s.f.z,s.f.z-begin,airChange/s.f.time,british::knots((s.f.z-begin)/s.f.time),s.f.x-start.east);
        }
        if(offset==0.)assert(s.f.z>begin+80.);
        else assert(s.f.z<begin);
        fflush(stdout);
    }
}
int main(int argc,char** argv){
    Land land;
    assert(argc>1&&land.load(std::string(argv[1])+"/Downs.bin"));
    if(argc==3&&std::string(argv[2])=="--coast"){
        frontLegs(land);
        return 0;
    }
    Session s;
    for(auto& start:cloudflights::starts){
        cloudflights::configure(s,start);
        s.reset();s.setPaused(true);
        assert(s.air.pattern==start.pattern&&s.air.seed==17);
        assert(s.f.time==start.seconds&&s.air.epoch==start.epoch&&s.air.ordinal==172);
        const auto initial=s.f;
        assert(s.f.x==start.east&&s.f.y==start.north&&s.f.z==start.altitude);
        assert(std::abs(s.f.hdg-start.heading*ship::rad)<1.e-8);
        assert(!s.review&&!s.advanced&&s.paused);
        double clearance=s.f.z-land.contactHeight(s.f.x,s.f.y);
        double floor=clearance;
        s.setPaused(false);
        for(int i=0;i<60*30;++i){
            s.advanceWith(1./30.,land,[&](Session& r){level(r,initial.hdg);});
            assert(std::isfinite(s.f.bank+s.f.z+s.f.x+s.f.ias));
            floor=std::min(floor,s.f.z-land.contactHeight(s.f.x,s.f.y));
            assert(!s.ended&&!s.outside&&!s.f.crashed&&!s.paused);
        }
        assert(std::abs(s.f.time-start.seconds-60.)<.00001);
        assert(std::abs(s.replayDuration()-60.)<.00001&&s.advanced&&s.beginReplay(15.));
        assert(s.review);
        s.reset();
        assert(!s.review&&s.f.z==initial.z&&s.f.time==initial.time);
        printf("%-23s %4.0f m initial clearance, %4.0f m minimum, 60 s, replay and reset OK\n",start.label,clearance,floor);
    }
}
