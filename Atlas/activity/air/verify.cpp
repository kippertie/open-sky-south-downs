#include "AirActivity.hpp"
#include "AtlasGeodesy.hpp"
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <map>
#include <optional>

using activity::Air;

static void check(bool condition,const char* failure){
    if(condition)return;
    std::cerr<<failure<<'\n';
    std::exit(1);
}

static Axis locate(double lat,double lon){
    Axis result{};
    check(ukgeo::locate(lat,lon,result.x,result.y,true),"Could not project waypoint");
    return result;
}

struct Search {
    const char* name;
    double latitude,longitude,radius,minAlt,maxAlt;
    Air::Role role;
    Air::Mode mode;
    bool ground;
};

static std::pair<Air::Track,double> choose(const Air& air,const Search& search,const Weather& weather,const Land& land){
    Axis target=locate(search.latitude,search.longitude);
    double best=HUGE_VAL,take=0.;
    Air::Track picked{};
    for(double t=-3600.;t<4.5*3600.;t+=8.)air.nearby(target.x,target.y,search.radius,weather,t,2,[&](Air::Track a){
        if(a.mode!=search.mode||a.role!=search.role||a.fade<.98||a.point.z<search.minAlt||a.point.z>search.maxAlt)return;
        if(a.mode==Air::Approach&&(a.arrivalDistance<4600.||a.arrivalDistance>9900.))return;
        if(a.point.z<land.contactHeight(a.point.x,a.point.y)+165.)return;
        Axis horizontal{a.point.x-target.x,a.point.y-target.y,0.};
        double cost=horizontal.length()+std::abs(t)*.065;
        if(cost<best){best=cost;picked=a;take=t;}
    });
    check(std::isfinite(best),"No reproducible film pass for requested waypoint");
    return {picked,take};
}

static void frame(Scene& s,Axis eye,Axis target,float tanH){
    Axis f=(target-eye).unit();
    Axis r=f.cross({0.,0.,1.}).unit();
    Axis u=r.cross(f).unit();
    s.cam={airside::point(eye),airside::point(r),airside::point(u),airside::point(f)};
    s.cam.tanH=tanH;
}

int main(int argc,char* argv[]){
    check(argc==3,"usage: verify ASSETS_ROOT INSTALLED_RESOURCES");
    Air air;
    check(!air.load("/this/does/not/exist")&&!air.ready(),"Missing flow database was accepted");
    check(air.load(argv[1])&&air.ready(),"Flow database missing or invalid");
    Scene scene;
    check(scene.land.load(std::string(argv[2])+"/Downs.bin"),"Baseline terrain unavailable");
    Weather weather;
    weather.ordinal=172;
    weather.seed=17;
    weather.epoch=0.;
    weather.from=4.71238898038469;
    weather.speed=8.5;
    scene.atmosphere=weather;
    scene.trafficLevel=2;
    auto collect=[&](Axis centre,double range,double t,int level){
        std::map<uint32_t,Air::Track> tracks;
        air.nearby(centre.x,centre.y,range,weather,t,level,[&](Air::Track a){
            check(tracks.emplace(a.serial,a).second,"Repeated or reciprocal actor in a single frame");
            check(std::isfinite(a.speed+a.rise+a.point.x+a.point.y+a.point.z)&&a.speed>10.&&a.fade<=1.,"Invalid actor pose");
            if(a.mode==Air::Approach){
                check(a.direction.x<.83,"Wrong arrival direction for established west wind");
                check(a.rise<0.&&a.arrivalDistance>=890.&&a.arrivalDistance<=19260.,"Invalid final path or flight gradient");
            }
        });
        return tracks;
    };
    const Search takes[]={
        {"Sussex light aircraft",50.9045,-.5442,17000.,400.,2250.,Air::LowWing,Air::Through,false},
        {"Gatwick final approach",51.1537,-.1821,12800.,240.,1230.,Air::Jet,Air::Approach,true},
        {"Edinburgh final approach",55.9500,-3.3720,12800.,240.,1450.,Air::Jet,Air::Approach,true},
        {"Cairngorms widebody",57.0980,-3.6380,18500.,8300.,12700.,Air::Widebody,Air::Through,true},
    };
    std::cout<<std::fixed<<std::setprecision(3);
    for(const auto& shot:takes){
        const auto selection=choose(air,shot,weather,scene.land);
        const auto& a=selection.first;
        const double t=selection.second;
        const Axis side{a.direction.y,-a.direction.x,0.};
        Axis eye=a.point;
        if(a.point.z>8000.){
            eye=locate(shot.latitude,shot.longitude)+side*8500.+a.direction*4800.;
            eye.z=scene.land.contactHeight(eye.x,eye.y)+62.;
        }else if(shot.ground){
            eye=eye+side*705.+a.direction*520.;
            eye.z=scene.land.contactHeight(eye.x,eye.y)+7.;
        }else eye=eye+side*440.+a.direction*565.+Axis{0.,0.,-32.};
        float tanH=a.point.z>8000.?.31f:shot.ground?.18f:.19f;
        frame(scene,eye,a.point,tanH);
        scene.cam.sun=soaring::sunlight(weather.ordinal,weather.solarTime(t));
        scene.clearMotion();
        air.draw(scene,t);
        size_t first=scene.moving.size();
        unsigned sky=scene.trafficSky.count;
        bool targetMesh=false,targetSky=false,contrail=false;
        for(const auto& v:scene.moving){
            check(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z),"Invalid aircraft geometry");
            if(v.p.z<1860.f)check(v.p.z>scene.land.contactHeight(v.p.x,v.p.y)+10.,"Rendered aircraft intersects terrain");
            targetMesh|=(airside::xyz(v.p)-a.point).length()<16.;
        }
        for(unsigned n=0;n<sky;++n){
            const auto& actor=scene.trafficSky.flights[n];
            Axis absolute=airside::xyz(scene.cam.eye)+Axis{actor.x,actor.y,actor.h};
            if((absolute-a.point).length()<.3){targetSky=true;contrail=actor.ice>.025;}
        }
        check(targetMesh||targetSky,"The selected pass did not appear in the mesh or upper-sky layer");
        auto current=collect(a.point,2100.,t,2),before=collect(a.point,2100.,t-1.,2),after=collect(a.point,2100.,t+1.,2);
        check(current.count(a.serial)&&before.count(a.serial)&&after.count(a.serial),"Actor vanished during adjacent time seeks");
        Axis delta=after.at(a.serial).point-before.at(a.serial).point;
        double step=std::hypot(delta.x,delta.y)*.5;
        check(step>a.speed*.97&&step<a.speed*1.03&&delta.unit().dot(a.direction)>.97,"Model direction disagrees with simulated motion");
        if(a.mode==Air::Approach)check(delta.z<0.,"Approach climbed during forward playback");
        auto restart=collect(a.point,2100.,t,2);
        const Axis restarted=restart.at(a.serial).point;
        check((restarted-current.at(a.serial).point).length()==0.,"A time seek changed the deterministic trajectory");
        auto offset=weather;
        offset.epoch=t;
        bool matched=false;
        air.nearby(a.point.x,a.point.y,2100.,offset,0.,2,[&](Air::Track same){
            matched|=same.serial==a.serial&&(same.point-restarted).length()==0.;
        });
        check(matched,"Weather epoch and simulation seek describe different poses");
        if(a.point.z<2300.){
            Flight own;
            own.x=a.point.x+140.;own.y=a.point.y-170.;own.z=a.point.z+28.;own.time=t;
            scene.contacts.count=0;
            air.report(scene,own);
            check(scene.contacts.count>0,"A nearby aircraft did not reach the cockpit receiver");
        }
        std::cout<<shot.name<<" t="<<t<<" tanH="<<tanH<<" eye="<<eye.x<<','<<eye.y<<','<<eye.z
                 <<" target="<<a.point.x<<','<<a.point.y<<','<<a.point.z<<" speed="<<step
                 <<" m/s mesh="<<first<<" sky="<<sky<<(contrail?" contrail":"")<<'\n';
        if(shot.mode==Air::Approach){
            auto beforeWind=weather;
            weather.from=1.5707963267949;
            bool reciprocal=false;
            Axis centre=locate(shot.latitude,shot.longitude);
            for(double t=0.;t<3600.;t+=35.)air.nearby(centre.x,centre.y,13000.,weather,t,2,[&](Air::Track plane){
                reciprocal|=plane.mode==Air::Approach&&plane.direction.x>.72;
            });
            weather=beforeWind;
            check(reciprocal,"Busy airport lacked a reverse-direction stream for east wind");
        }
    }
    auto noon=collect(locate(51.5,-.07),50000.,0.,2);
    auto night=collect(locate(51.5,-.07),50000.,-9.5*3600.,2);
    check(noon.size()>night.size(),"Measured night and day activity lost their timing");
    auto start=std::chrono::steady_clock::now();
    size_t poses=0;
    Axis central=locate(51.5,-.07);
    int frames=2400;
    for(int t=0;t<frames;++t)air.nearby(central.x,central.y,50500.,weather,t,2,[&](Air::Track){++poses;});
    auto duration=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start);
    std::cout<<"London 50 km radius day/night actors "<<noon.size()<<'/'<<night.size()<<". Indexed scan "
             <<duration.count()/frames<<" us/frame, "<<double(poses)/frames<<" actors/frame\n";

    for(const auto& region:std::array<Search,5>{
            Search{"South Downs",50.900,-.385,20000.,0.,2200.,Air::Jet,Air::Through,true},
            Search{"Lasham",51.186,-1.033,20000.,0.,2200.,Air::Jet,Air::Through,true},
            Search{"Central London",51.500,-.070,20000.,0.,2200.,Air::Jet,Air::Through,true},
            Search{"Eryri",53.069,-4.075,20000.,0.,2200.,Air::Jet,Air::Through,true},
            Search{"Cairngorms",57.098,-3.638,20000.,0.,2200.,Air::Jet,Air::Through,true}}){
        Axis centre=locate(region.latitude,region.longitude);
        unsigned commercial=0,low=0,light=0;
        for(int t=-10800;t<10800;t+=20)air.nearby(centre.x,centre.y,region.radius,weather,t,2,[&](Air::Track a){
            bool jet=a.role>=Air::Jet;
            commercial+=jet;
            low+=jet&&a.point.z<region.maxAlt;
            light+=a.role<=Air::LowWing;
        });
        std::cout<<region.name<<" mean airborne in 20 km: jets "<<commercial/1080.
                 <<", jets below 2,200 m "<<low/1080.<<", light "<<light/1080.<<'\n';
    }
    central.z=scene.land.contactHeight(central.x,central.y)+100.;
    frame(scene,central,central+Axis{0.,1.,.23},.84f);
    scene.cam.sun=soaring::sunlight(weather.ordinal,0.);
    start=std::chrono::steady_clock::now();
    size_t vertices=0;
    for(int t=0;t<420;++t){
        scene.clearMotion();
        air.draw(scene,t);
        vertices=std::max(vertices,scene.moving.size()+scene.nearbyGlass.size());
    }
    duration=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start);
    std::cout<<"London draw preparation "<<duration.count()/420.<<" us/frame, peak "<<vertices<<" vertices\n";
}
