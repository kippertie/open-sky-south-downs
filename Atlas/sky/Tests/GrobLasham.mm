// Check the actual airfield mesh and its ground contact in all four
// launch configurations. Run with the full national resource directory.
#import <Foundation/Foundation.h>
#include "Scene.hpp"
#include "ClubDetail.hpp"
#include "GrobStart.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>

int main(int argc,char** argv){ @autoreleasepool {
    assert(argc==2);
    auto scene=std::make_unique<Scene>();
    assert(scene->load(argv[1],false));
    const auto& s=*scene;
    assert(s.clubs&&s.clubs->liners==5);
    size_t surfaces[3]={};
    for(const auto& v:s.world){
        if(v.kind<1.625f||v.n.z<44.f||v.n.z>46.f)continue;
        if(v.p.x< -35350.||v.p.x> -33280.||v.p.y<34710.||v.p.y>36120.)continue;
        int material=int(v.n.z)-44;
        assert(material>=0&&material<3);
        assert(std::isfinite(v.p.x)&&std::isfinite(v.p.y)&&std::isfinite(v.p.z));
        assert(std::isfinite(v.c.x)&&std::isfinite(v.c.y)&&std::isfinite(v.c.z));
        ++surfaces[material];
    }
    for(size_t count:surfaces)assert(count>100);
    printf("Ground material vertices: asphalt=%zu concrete=%zu paint=%zu. Static club triangles=%zu.\n",
           surfaces[0],surfaces[1],surfaces[2],s.clubs->triangles);
    auto& land=s.land;
    auto testFixture=[&](double x,double y,Contact wanted){
        Flight f;Controls ctrl;
        grob::config(f,ctrl,grob::Start::Runway,{170.,40.});
        f.x=x;f.y=y;grob::rest(f,land);
        auto cause=land.obstacle(f,{f.x,f.y,f.z},land);
        if(cause!=wanted){
            fprintf(stderr,"Fixture %.2f %.2f got %d expected %d\n",x,y,int(cause),int(wanted));
            std::abort();
        }
    };
    testFixture(-34117.,35717.,Contact::None);
    testFixture(-34763.,35223.,Contact::Building);
    testFixture(-34231.37,35798.97,Contact::Building);
    for(int i=0;i<4;++i){
        Weather w;
        w.from=airdrome::lasham.heading()-(i&1?M_PI:0.);
        w.ordinal=(i&2)?5:180;
        Controls c;
        auto f=grob::runway(land,w,c,grob::Start::Runway,{170.,40.});
        assert(f.launchLayout==i);
        const auto plan=airdrome::line::plan(w);
        double length=plan.west()?airdrome::lasham.along(f.x,f.y):
                                  airdrome::lasham.length()-airdrome::lasham.along(f.x,f.y);
        for(double along=0;along<length-20.;along+=2.){
            double x=f.x+std::sin(f.hdg)*along,y=f.y+std::cos(f.hdg)*along;
            assert(land.surface(x,y)==FieldSurface::Runway);
            f.x=x;f.y=y;grob::rest(f,land);
            assert(land.obstacle(f,{f.x,f.y,f.z},land)==Contact::None);
            f=grob::runway(land,w,c,grob::Start::Runway,{170.,40.});
        }
        c.piston.throttle=1.;
        double lift=0.;
        for(int j=0;j<120*42;++j){
            f.step(1./120.,c,land,w);
            if(!lift&&f.tourer.gear.mainAir>.13)
                lift=std::hypot(f.x-plan.at(0.,152.).x,f.y-plan.at(0.,152.).y);
            assert(!f.crashed);
        }
        double agl=f.z-land.contactHeight(f.x,f.y);
        assert(lift>100.&&lift<800.&&agl>15.);
        printf("Runway setting %d: %.0f m of clear centreline, liftoff at %.0f m, %.1f m AGL after 42 s.\n",
               i,length-20.,lift,agl);
    }
    return 0;
}}
