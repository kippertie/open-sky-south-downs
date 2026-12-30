#include "GrobStart.hpp"
#include "Session.hpp"
#include "GrobLaunch.hpp"
#ifdef FULL_CONTACT
#include "Scene.hpp"
#include "ReachBuild.hpp"
#include "FieldMap.hpp"
#include "Clubs.hpp"
#endif
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <array>
#include <fstream>
using namespace grob;

namespace {
constexpr double dt=1./120.;
constexpr double headingOffset=M_PI;
constexpr double runwayLengthTol=2.;
struct RunwayTrace{
    const Land& land;
    const Weather& w;
    Flight f;
    Controls d;
    Axis init{};
    double bearing=0,along=0,cross=0,agl=0;
    double liftSpeed=0,liftDistance=0,liftTime=0,obstacle15=0,exitHelp=0;
    double groundCross=0,airCrossLow=0,planeCross=0,crossWind=0,headWind=0;
    double minProp=100.,minTip=100.,endAGL=0,climb=0,climbSpeed=0,maxBank=0;
    double maxRoll=0,maxPull=0,maxPedal=0,rain=0,wet=0;
    int groundOutside=0;
    RunwayTrace(const Land& l,const Weather& weather,const Load& load,bool help):land(l),w(weather){
        d.assist=1.;f=runway(l,w,d,Start::Runway,load);
        if(!help)f.tourer.launchHelp=false;
        init={f.x,f.y,f.z};bearing=f.hdg;d.piston.throttle=1.;
    }
    bool step(){
        if(f.crashed||f.structure.failure!=Structure::None)return false;
        f.step(dt,d,land,w);
        const Axis move=Axis{f.x,f.y,f.z}-init;
        const Axis longitudinal{std::sin(bearing),std::cos(bearing),0.};
        const Axis lateral{std::cos(bearing),-std::sin(bearing),0.};
        along=move.dot(longitudinal);cross=move.dot(lateral);
        agl=f.z-land.contactHeight(f.x,f.y);
        maxBank=std::max(maxBank,std::abs(f.bank/rad));
        const auto& t=f.tourer;
        auto& gear=t.gear;
        maxPedal=std::max(maxPedal,std::abs(t.rudderAssist));
        maxPull=std::max(maxPull,std::abs(t.pullAssist));
        maxRoll=std::max(maxRoll,std::abs(t.stickAssist));
        rain=std::max(rain,f.rain*8.);wet=std::max(wet,f.wetness);
        if(gear.ground){
            groundCross=std::max(groundCross,std::abs(cross));
            if(!airdrome::lasham.inside(f.x,f.y,runwayLengthTol))++groundOutside;
        }
        if(agl<16.)airCrossLow=std::max(airCrossLow,std::abs(cross));
        planeCross=std::max(planeCross,std::abs(cross));
        minProp=std::min(minProp,t.propClearance);minTip=std::min(minTip,t.tipClearance);
        const Axis wind{f.windEast,f.windNorth,0.};
        crossWind=std::max(crossWind,std::abs(wind.dot(lateral)));
        headWind=std::max(headWind,-wind.dot(longitudinal));
        if(!liftTime&&gear.mainAir>.13){liftTime=f.time;liftDistance=along;liftSpeed=f.ias*3.6;}
        if(!obstacle15&&agl>15.)obstacle15=along;
        if(!exitHelp&&!t.launchHelp)exitHelp=f.time;
        if(!endAGL&&along>=airdrome::lasham.length()-airdrome::line::station-152.)endAGL=agl;
        if(!climbSpeed&&agl>=45.){climbSpeed=f.ias*3.6;climb=f.climb;}
        return !f.crashed;
    }
    void log(const char* label,const char* payload) const {
        std::printf("%-17s %-8s RW%02d t=%5.1f stop=%d cross/head=%5.2f/%4.1f lift=%6.1fm/%5.1fkmh at15=%6.1f cross grd/low=%5.1f/%5.1f outside=%d prop/tip=%5.2f/%5.2f end=%5.1fm climb=%4.1f/%5.1fkmh assist=%4.1fs peak [%4.2f %4.2f %4.2f] final track=%5.1f agl=%6.1f bankmax=%5.1f rain=%4.1f wet=%.2f\n",
                    label,payload,airdrome::line::plan(w).number(),f.time,int(f.landing.impact),crossWind,headWind,liftDistance,liftSpeed,obstacle15,
                    groundCross,airCrossLow,groundOutside,minProp,minTip,endAGL,climb,climbSpeed,exitHelp,maxRoll,maxPull,maxPedal,planeCross,agl,maxBank,rain,wet);
        std::fflush(stdout);
    }
};
struct Payload {const char* name;Load p;};
const Payload payloads[]={
    {"solo",{75.,5.}},
    {"solo aft",{92.,88.}},
    {"nominal",{160.,60.}},
    {"gross",{178.,58.}},
    {"gross fwd",{217.,2.285714285714}},
    {"gross aft",{150.,98.}},
};
Weather calm(bool west=false){
    Weather w;
    w.from=airdrome::lasham.heading()-(west?M_PI:0.);w.speed=w.thermal=w.turbulence=0.;
    return w;
}
Weather crossCase(bool west,bool port,double cross,double head){
    auto w=calm(west);w.speed=std::hypot(cross,head);
    w.from+=(port?-1.:1.)*std::atan2(cross,head);
    return w;
}
void takeoffs(const Land& land,int shard,int parts,bool quick=false){
    std::puts("RUNWAY starts, full throttle only; runway assist unless noted");
    int sequence=0;
    auto run=[&](const char* name,Weather w,const Payload& p,int seconds=58){
        if(sequence++%parts!=shard)return;
        RunwayTrace rig(land,w,p.p,true);
        for(int i=0;i<seconds*120&&rig.step();++i){}
        rig.log(name,p.name);
    };
    for(bool west:{false,true})for(auto i:{0,2,3,4,5})run(west?"calm west":"calm east",calm(west),payloads[i]);
    Session presets;
    const char* labels[]={"legacy","legacy NE","legacy NW","calm preset","local lift",
                         "Fair","Blue","Single","Shear"};
    for(int i:{0,1,2,4,5,6,7,8}){
        presets.wind=i;presets.applyWeather();
        run(labels[i],presets.air,payloads[3]);
    }
    for(int i=0;i<=4+int(fronts::Count);++i){
        Weather w;fronts::loadPreset(w,i);w.ordinal=172;
        const std::string label="menu "+std::to_string(i)+"/"+std::to_string(int(w.pattern));
        run(label.c_str(),w,payloads[3]);
    }
    for(bool west:{false,true})for(bool port:{false,true}){
        run(port?"xwind L 5.6":"xwind R 5.6",crossCase(west,port,5.56,1.),payloads[3]);
        if(!quick){
            run(port?"xwind L 6.2":"xwind R 6.2",crossCase(west,port,6.2,1.),payloads[3]);
            run(port?"xwind L 8":"xwind R 8",crossCase(west,port,8.,1.),payloads[3]);
        }
    }
}
void cruise(const Land& land){
    std::puts("Cruise/glide releases, hands off");
    for(bool power:{false,true})for(auto alt:{250.,840.,1850.})for(const auto& p:payloads){
        auto w=calm();
        Flight f;Controls d;
        f.x=-34200.;f.y=35580.;f.hdg=airdrome::lasham.heading();f.bank=0.;f.z=alt;
        airborne(f,d,power?Start::Cruise:Start::Sail,p.p);
        const auto v0=f.ias,z0=f.z,heading=f.hdg;
        double qsum=0,rol=0,pit=0,pow=0,minV=200,maxV=0;
        bool shortTest=alt<300.;
        int stop=(shortTest?18:40)*120;
        for(int i=0;i<stop&&!f.crashed;++i){
            f.step(dt,d,land,w);
            rol=std::max(rol,std::abs(f.bank/rad));
            pit=std::max(pit,std::abs(f.pitch/rad));
            minV=std::min(minV,f.ias*3.6);maxV=std::max(maxV,f.ias*3.6);
            if(i>stop/2){qsum+=f.climb;pow+=f.tourer.engine.watts;}
        }
        std::printf("%-6s alt=%4.0f %-9s mass=%5.1f cg=%.3f trim=%+.3f IAS=%6.1f/%6.1f[%5.1f %5.1f] z=%+7.1f avg=%+5.2f final=%+5.2f W=%6.0f bank=%5.1f pitch=%5.1f heading=%+5.1f stop=%d\n",
                    power?"cruise":"glide",alt,p.name,p.p.mass(),p.p.arm(),d.trim,v0*3.6,f.ias*3.6,minV,maxV,
                    f.z-z0,qsum/(stop/2),f.climb,pow/(stop/2),rol,pit,std::remainder(f.hdg-heading,2*M_PI)/rad,int(f.landing.impact));
    }
}
void relight(const Land& land){
    std::puts("Air relights, no altitude hold");
    for(bool windmill:{false,true})for(int scenario:{3,5,6,8})for(size_t v:{0,3}){
        Session presets;presets.wind=scenario;presets.applyWeather();
        const auto w=presets.air;const auto p=payloads[v];
        Flight f;Controls d;
        f.x=-34200.;f.y=35580.;f.hdg=airdrome::lasham.heading();f.bank=0.;f.z=860.;
        airborne(f,d,Start::Sail,p.p);
        const double speed=(windmill?155.:120.)/3.6;
        const double cl=p.p.mass()*g/(.5*1.225*area*speed*speed);
        f.ias=speed;f.tas=f.ias/std::sqrt(ship::sigma(f.z));f.alpha=cl/5.54-.086;f.pitch=f.alpha-(windmill?.12:.04);f.setAxes();
        d.trim=trimAt(p.p,f.ias);
        f.surfaces.elevator=neutral(d.trim);
        f.tourer.tab=d.trim*.355;
        if(windmill)f.tourer.engine.charge=0.;
        d.piston.ignition=true;d.piston.pitch=Pitch::Fine;d.piston.throttle=.18;
        if(!windmill)++d.piston.crank;
        const double startZ=f.z;
        double fired=0.,relightIAS=0.,startInduced=0.,lowest=startZ,vMin=f.ias*3.6;
        for(int i=0;i<12*120&&!f.crashed;++i){
            f.step(dt,d,land,w);
            lowest=std::min(lowest,f.z);
            vMin=std::min(vMin,f.ias*3.6);
            if(!fired&&f.tourer.engine.firing){
                fired=f.time;relightIAS=f.ias*3.6;startInduced=startZ-f.z;
            }
            if(fired>0&&f.time>fired+.7)d.piston.throttle=.52;
            d.stick=std::clamp(-.92*f.bank-.31*f.rollRate,-.45,.45);
        }
        std::printf("%-8s day=%d %-8s fire=%5.2fs at=%5.1fkmh loss=%5.1fm worst=%5.1fm IASmin=%5.1f rpm=%6.0f finalV/S=%5.2f coast=%d\n",
                    windmill?"windmill":"starter",scenario,p.name,fired,relightIAS,startInduced,startZ-lowest,vMin,
                    f.tourer.engine.rpm,f.climb,int(f.landing.impact));
    }
}
}
int main(int argc,char**argv){
    if(argc!=3&&argc!=5)return 1;
    const int shard=argc==5?std::atoi(argv[3]):0,parts=argc==5?std::atoi(argv[4]):1;
    if(shard<0||parts<1||shard>=parts)return 1;
    const std::string directory=argv[1];
#ifdef FULL_CONTACT
    auto scene=std::make_unique<Scene>();
    auto* land=&scene->land;
#else
    auto storage=std::make_unique<Land>();
    auto* land=storage.get();
#endif
    if(!land->load(directory+"/Downs.bin"))return 2;
#ifdef FULL_CONTACT
    auto reach=std::make_shared<reach::Region>();
    if(auto domain=land->region->country)
        reach->landmarks=std::shared_ptr<const xc::places::Atlas>(domain,&domain->places);
    if(!reach->load(directory))return 3;
    scene->district.data=reach;
    auto survey=std::make_shared<strike::Survey>();
    if(!airdrome::install(*scene,directory,*survey))return 4;
    land->field=[survey](double x,double y){return survey->field(x,y);};
    land->runwayHeight=[survey](double x,double y,const Land& l){return survey->height(x,y,l);};
    land->obstacle=[survey](Flight& f,Axis last,const Land& l){return survey->strike(f,last,l);};
#else
    land->field=[](double x,double y){
        return airdrome::paved(x,y)?FieldSurface::Runway:airdrome::mown(x,y)?FieldSurface::Grass:FieldSurface::Rough;
    };
#endif
    if(!std::strcmp(argv[2],"runway"))takeoffs(*land,shard,parts);
    if(!std::strcmp(argv[2],"cruise"))cruise(*land);
    if(!std::strcmp(argv[2],"relight"))relight(*land);
}
