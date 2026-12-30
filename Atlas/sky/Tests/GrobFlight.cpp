// Direct control of the actual integrator over sea-level test ground.
// The fixture has zero weather unless a wind is explicitly requested.
#include "GrobStart.hpp"
#include "Soaring.hpp"
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <string>
namespace {
double level=0;
Wind wind;
}
Wind Weather::sample(const Land&,double,double,double,double)const{return wind;}
double Land::height(double,double)const{return level;}
void soaring::lowerClouds(const Land&,const Weather&,double,double,double,double,Field&){}
void soaring::thermalCores(const Land&,const Weather&,double,double,double,double,double,std::vector<ThermalCore>&){}
namespace {
using namespace grob;
constexpr double dt=1./120.;
struct Rig{
    Land land;Weather w;
    Flight f;Controls c;
    Load payload{178,58};
    double x0=0,y0=0,z0=0,bearing=0;
    double depart=0,liftOff=0,at15=0,run=0,rise=0,minGap=100,peak=0;
    double roll()const{return std::cos(bearing)*(f.y-y0)+std::sin(bearing)*(f.x-x0);}
    double across()const{return std::cos(bearing)*(f.x-x0)-std::sin(bearing)*(f.y-y0);}
    double height()const{return f.z-z0;}
    double turn()const{return std::remainder(f.hdg-bearing,2*M_PI);}
    void start(Start mode,double alt=0.,bool grass=false){
        w.speed=w.thermal=w.turbulence=0.;
        w.from=airdrome::lasham.heading();
        land.field=[grass](double,double){return grass?FieldSurface::Grass:FieldSurface::Runway;};
        if(mode==Start::Sail||mode==Start::Cruise){
            level=-1000.;
            f.z=alt;f.hdg=0.;c.assist=1.;airborne(f,c,mode,payload);
        }else{
            level=alt;f=runway(land,w,c,mode,payload);
        }
        x0=f.x;y0=f.y;z0=f.z;bearing=f.hdg;
    }
    void step(){
        f.step(dt,c,land,w);
        assert(std::isfinite(f.tas)&&std::isfinite(f.pitch)&&std::isfinite(f.z));
        auto& gear=f.tourer.gear;
        if(!rise&&gear.load[2]<1.)rise=f.ias*3.6;
        if(gear.ground&&!depart)run=roll();
        if(!depart&&gear.airTime>.12){depart=f.time;liftOff=f.ias*3.6;}
        if(!at15&&height()>15.)at15=roll();
        minGap=std::min(minGap,f.tourer.propClearance);
        peak=std::max(peak,std::abs(f.bank));
    }
    void trace()const{
        const auto& t=f.tourer;auto& e=t.engine;
        std::printf("%4.1f %4.0f %5.1f %6.1f %4.1f %5.2f %5.1f %5.1f %5.1f %5.1f %4.0f %4.0f %4.0f %4.0f %4.0f %5.2f %5.2f %6.2f %4.2f\n",
            f.time,roll(),across(),height(),f.ias*3.6,f.climb,f.pitch/rad,f.bank/rad,turn()/rad,f.alpha/rad,
            e.rpm,e.thrust,t.gear.load[0],t.gear.load[1],t.gear.load[2],f.extra[4],f.extra[3],f.extra[6],f.g);
    }
};
void run(std::string name,int duration){
    Rig rig;
    const bool cruise=name=="cruise",glide=name=="glide",power=name=="climb";
    auto& c=rig.c;auto& f=rig.f;
    rig.start(cruise||power||name=="best"?Start::Cruise:glide?Start::Sail:Start::Runway,0,name=="grass");
    if(power||name=="best"){ 
        grob::engineInit(f.tourer,c.piston,Start::Runway);
        f.tas=f.ias=110./3.6;
        f.alpha=.054;f.pitch=.154;f.setAxes();
        c.trim=trimAt(rig.payload,f.ias);
    }
    std::puts("Time  run  drift height  IAS  climb   deg  bank  turn alpha  RPM    T  port stbd tail   pull stick rudder g");
    rig.trace();
    if(name=="test"||name=="three"||name=="raw")f.tourer.launchHelp=false;
    if(name=="cross")wind={.4,-4.5,0};
    double pitchIntegral=0.;
    for(int i=0;i<duration*120&&!f.crashed;i++){
        if(!(glide||cruise))c.piston.throttle=1.;
        if(name=="test"||name=="best"||name=="three"){
            const bool rolling=f.tourer.gear.ground;
            const double centre=std::clamp(-rig.across()*.023,-.16,.16);
            const double error=centre-rig.turn();
            if(name=="cross")wind={.4,-4.5,0};
            c.rudder=rolling?std::clamp(error*1.9-.7*f.yawRate,-.4,.4):0.;
            c.stick=std::clamp(-.92*f.bank-.31*f.rollRate,-.45,.45);
            double air=f.ias*3.6;
            if(!f.tourer.gear.departed&&air<83.&&name!="best"){
                double m=name=="three"?.12:(.106-.056*aero::smooth(28.,55.,air)+.071*aero::smooth(72.,82.,air));
                c.pull=std::clamp(3.2*(m-f.pitch)-.36*f.pitchRate,-.70,.68);
            }else{
                double alpha=std::clamp(.052+.00175*(110.-air),.018,.125);
                const double target=std::clamp(.158+.008*(air-110.),.035,.261);
                pitchIntegral=std::clamp(pitchIntegral+(target-f.pitch)*.13*dt,-.15,.15);
                c.pull=std::clamp(1.7*(target-f.pitch)-.33*f.pitchRate+.82*(alpha-.055)+pitchIntegral,-.42,.40);
                if(air<90.)c.pull=.27;
            }
        }
        rig.step();
        if(i%120==119)rig.trace();
    }
    if(f.crashed)rig.trace();
    std::printf("%s crash %d sink %.3f runway %.1f liftoff %.1f 15m %.1f rise %.1f propgap %.3f roll %.2f\n",
                name.c_str(),int(f.landing.impact),-rig.height()/std::max(f.time,.001),rig.run,rig.liftOff,
                rig.at15,rig.rise,rig.minGap,rig.peak/rad);
}
}
int main(int argc,char** argv){run(argc>1?argv[1]:"runway",argc>2?std::atoi(argv[2]):35);}

