#define Air OriginalAir
#include "AirActivity.hpp"
#undef Air
#include "../../../../check/air/study/AirActivity.hpp"
#include "AtlasGeodesy.hpp"
#include "NeighbourFlights.hpp"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>

using activity::Air;
using activity::OriginalAir;
constexpr double pi=3.141592653589793;

static void check(bool condition,const char* failure){
    if(!condition)throw std::runtime_error(failure);
}

static Axis locate(double latitude,double longitude){
    Axis p{};
    check(ukgeo::locate(latitude,longitude,p.x,p.y,true),"could not project sample location");
    return p;
}

static Weather day(int ordinal,double direction){
    Weather w;
    w.ordinal=ordinal;
    w.from=direction;
    w.speed=7.;
    w.seed=17;
    w.day=soaring::Fair;
    w.thermal=1.5;
    return w;
}

template <class A,class B>
static bool same(const A& a,const B& b){
    return a.serial==b.serial&&(a.point-b.point).length()==0.&&(a.direction-b.direction).length()==0.
        &&a.speed==b.speed&&a.rise==b.rise&&a.bank==b.bank&&a.fade==b.fade
        &&a.age==b.age&&a.arrivalDistance==b.arrivalDistance
        &&int(a.role)==int(b.role)&&int(a.mode)==int(b.mode);
}

struct Region {
    const char* name;
    double latitude,longitude;
};

static constexpr Region regions[]={
    {"London",51.500,-.070},{"South Downs",50.900,-.385},{"Lasham",51.186,-1.033},
    {"Eryri",53.069,-4.075},{"Cairngorms",57.098,-3.638},{"Dartmoor",50.593,-3.969},
    {"Mid Wales",52.43,-3.44},{"Norfolk",52.70,.78},{"Yorkshire Wolds",53.94,-.65},
    {"Lake District",54.45,-3.00},{"Peak District",53.34,-1.78},{"Somerset",51.20,-2.877},
    {"Glasgow",55.873,-4.432},{"Manchester",53.357,-2.274},{"Edinburgh",55.950,-3.372},
};

static bool clear(const Land& land,const Air::Track& a){
    if(a.fade<.07)return false;
    if(a.point.z>1850.)return true;
    double height=land.contactHeight(a.point.x,a.point.y);
    if(a.mode==Air::Departure)return a.point.z>height+(a.role<=Air::LowWing?28.:31.);
    if(a.mode==Air::Approach)return a.point.z>height+17.;
    Axis before=a.point-a.direction*460.,after=a.point+a.direction*460.;
    return a.point.z>std::max({height,land.height(before.x,before.y),land.height(after.x,after.y)})
                     +(a.role<=Air::LowWing?83.:170.);
}

static void frame(Scene& s,Axis eye,Axis target){
    Axis f=(target-eye).unit();
    Axis r=f.cross({0.,0.,1.}).unit();
    Axis u=r.cross(f).unit();
    s.cam={airside::point(eye),airside::point(r),airside::point(u),airside::point(f)};
    s.cam.tanH=.24f;
}

static void stable(const Air& candidate,const Air& absent,const Air& broken,const OriginalAir& legacy){
    size_t tested=0;
    for(int ordinal:{15,104,195,287})for(double heading:{0.,pi*.5,pi*1.5})for(const auto& region:regions){
        const auto pos=locate(region.latitude,region.longitude);
        Weather w=day(ordinal,heading);
        for(double t=-39140.;t<35400.;t+=681.)for(int level:{0,2}){
            std::map<uint32_t,OriginalAir::Track> prior;
            legacy.nearby(pos.x,pos.y,46000.,w,t,level,[&](auto p){
                check(prior.emplace(p.serial,p).second,"legacy frame has duplicate aircraft");
            });
            auto scan=[&](const Air& a,bool allowStudy){
                std::set<uint32_t> seen;
                size_t count=0;
                a.nearby(pos.x,pos.y,46000.,w,t,level,[&](const auto& p){
                    check(seen.insert(p.serial).second,"candidate frame has duplicate actor");
                    if(p.mode<=Air::Approach){
                        check(prior.count(p.serial)&&same(p,prior.at(p.serial)),"candidate moved a legacy aircraft");
                        ++count;
                    }else check(allowStudy,"an invalid or missing sidecar loaded actors");
                });
                check(prior.size()==count,"candidate removed a legacy aircraft");
                tested+=count;
            };
            scan(candidate,true);
            scan(absent,false);
            scan(broken,false);
        }
    }
    std::cout<<"Compared "<<tested<<" legacy poses bit-for-bit with valid, absent and invalid study files\n";
}

struct Take {
    Air::Track actor{};
    double time=0.,cost=1.e9;
};

static Take take(const Air& air,const Land& land,Weather w,Region r,Air::Mode mode,double side){
    Axis pos=locate(r.latitude,r.longitude);
    Take best;
    for(double t=-10500.;t<11200.;t+=5.)air.nearby(pos.x,pos.y,15000.,w,t,2,[&](auto a){
        if(a.mode!=mode||a.fade<.985||!clear(land,a))return;
        if(mode==Air::Departure&&(a.direction.x*side<.7||a.role<Air::Turboprop||a.departureDistance>5600.))return;
        double agl=a.point.z-land.contactHeight(a.point.x,a.point.y);
        if(agl<(mode==Air::Rural?215.:125.)||agl>2250.)return;
        double cost=std::hypot(pos.x-a.point.x,pos.y-a.point.y)+std::abs(t)*.12;
        if(cost<best.cost)best={a,t,cost};
    });
    return best;
}

static void verifyTake(const Air& air,Scene& scene,Weather w,const char* name,const Take& take){
    check(take.cost<1.e9,"missing reproducible take");
    const Air::Track& a=take.actor;
    const double time=take.time;
    auto seek=[&](double t,Weather weather){
        Air::Track picked{};
        air.nearby(a.point.x,a.point.y,1650.,weather,t,2,[&](auto p){if(p.serial==a.serial)picked=p;});
        check(picked.serial==a.serial&&picked.fade>.8,"actor lost continuity near its chosen frame");
        return picked;
    };
    const auto delta=(seek(time+.75,w).point-seek(time-.75,w).point)*(1./1.5);
    check((delta.unit()-Axis{a.direction.x,a.direction.y,a.rise/a.speed}.unit()).length()<.015,
          "actor heading or climb gradient disagrees with its path");
    const double v=std::hypot(delta.x,delta.y);
    check(std::abs(v-a.speed)<.04,"actor ground speed disagrees with its path");
    if(a.mode==Air::Departure)check(delta.z>1.8&&std::abs(delta.z-a.rise)<.04,"departure did not climb");
    auto offset=w;
    offset.epoch=time;
    check(same(a,seek(0.,offset))&&same(a,seek(time,w)),"seeking changes an actor");

    const Axis side{a.direction.y,-a.direction.x,0.};
    const auto eye=a.point+side*(a.mode==Air::Departure?315.:125.)+a.direction*94.+Axis{0.,0.,-33.};
    frame(scene,eye,a.point);
    scene.atmosphere=w;
    scene.cam.sun=soaring::sunlight(w.ordinal,w.solarTime(time));
    scene.trafficLevel=2;
    scene.clearMotion();
    air.draw(scene,time);
    bool targetMesh=false;
    for(const auto& m:scene.moving){
        check(std::isfinite(m.p.x+m.p.y+m.p.z+m.n.x+m.n.y+m.n.z),"non-finite vertex");
        targetMesh|=(airside::xyz(m.p)-a.point).length()<15.;
        if(m.p.z<1880.)check(m.p.z>scene.land.contactHeight(m.p.x,m.p.y)+5.,"aircraft mesh intersects terrain");
    }
    check(targetMesh,"target has no visible mesh");
    Flight own;
    own.x=eye.x;own.y=eye.y;own.z=eye.z;own.time=time;
    scene.contacts.count=0;
    air.report(scene,own);
    bool contact=false;
    for(unsigned i=0;i<scene.contacts.count;++i){
        const auto& p=scene.contacts.points[i];
        Axis shown{own.x+p.east,own.y+p.north,own.z+p.vertical};
        contact|=(a.point-shown).length()<.01&&p.powered;
    }
    check(contact,"rendered actor missing in receiver");
    const auto p=a.point;
    std::cout<<name<<" ordinal "<<w.ordinal<<" from "<<w.from<<" t "<<time<<" eye "
             <<eye.x<<' '<<eye.y<<' '<<eye.z<<" target "<<p.x<<' '<<p.y<<' '<<p.z
             <<" speed "<<v<<" climb "<<delta.z<<" mesh "<<scene.moving.size()<<'\n';
}

struct Counts {
    int lowJet=0,oldLight=0,newLight=0,gliders=0,powered=0;
};

static void calibration(const Air& candidate,const Land& land,const std::string& resources){
    const auto begin=std::chrono::steady_clock::now();
    neighbours::Traffic local;
    check(local.load(resources,land),"could not load established glider and powered-aircraft routes");
    std::array<Axis,std::size(regions)> pos{};
    for(size_t i=0;i<pos.size();++i)pos[i]=locate(regions[i].latitude,regions[i].longitude);
    std::cout<<"Season, region, average low jets, legacy light altitude band, new light altitude band, existing gliders, existing powered in altitude band\n";
    for(const auto& season:std::array<std::pair<int,const char*>,4>{{
            {15,"winter"},{104,"spring"},{195,"summer"},{287,"autumn"}}}){
        std::array<Counts,std::size(regions)> bins{};
        Weather w=day(season.first,pi*1.5);
        local.restart(land,w,-10800.,2);
        int frames=0;
        for(int time=-10800;time<10800;time+=180){
            const auto& installed=local.update(land,w,time,2);
            for(size_t n=0;n<pos.size();++n){
                Axis centre=pos[n];
                auto& bin=bins[n];
                candidate.nearby(centre.x,centre.y,20000.,w,time,2,[&](const auto& p){
                    if(!clear(land,p))return;
                    if(p.role>=Air::Jet){
                        bin.lowJet+=p.point.z<2200.;
                    }else if(p.role<=Air::LowWing){
                        double agl=p.point.z-land.contactHeight(p.point.x,p.point.y);
                        if(agl<180.||agl>=2450.)return;
                        if(p.mode<=Air::Approach)++bin.oldLight;
                        else ++bin.newLight;
                    }
                });
                for(const auto& p:installed){
                    if(p.role==neighbours::Model||std::hypot(p.pose.p.x-centre.x,p.pose.p.y-centre.y)>20000.)continue;
                    if(p.role==neighbours::HighWing||p.role==neighbours::LowWing){
                        double agl=p.pose.p.z-land.contactHeight(p.pose.p.x,p.pose.p.y);
                        bin.powered+=agl>=180.&&agl<2450.;
                    }else ++bin.gliders;
                }
            }
            ++frames;
        }
        for(size_t n=0;n<pos.size();++n){
            const auto& a=bins[n];
            if(n==1||n==2)check(a.newLight<frames/4,"added light aircraft undercut the local soaring scene");
            std::cout<<season.second<<", "<<regions[n].name<<", "<<double(a.lowJet)/frames<<", "
                     <<double(a.oldLight)/frames<<", "<<double(a.newLight)/frames<<", "
                     <<double(a.gliders)/frames<<", "<<double(a.powered)/frames<<'\n';
        }
    }
    std::cout<<"Calibration seconds "<<std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count()<<'\n';
}

template<class Layer>
static double performance(const Layer& layer,Axis pos,Weather w){
    const auto start=std::chrono::steady_clock::now();
    size_t seen=0;
    for(int frame=0;frame<12000;++frame)layer.nearby(pos.x,pos.y,50500.,w,frame,2,[&](const auto& a){seen+=a.fade>0.;});
    check(seen>10000,"unexpectedly empty performance workload");
    return std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/12000.;
}

int main(int argc,char** argv){
    try{
        check(argc==5,"verify STUDY_ROOT ORIGINAL_ROOT INVALID_STUDY_ROOT INSTALLED_RESOURCES");
        Air candidate,absent,broken;
        OriginalAir legacy;
        check(candidate.load(argv[1])&&candidate.studyReady(),"candidate failed to load");
        check(absent.load(argv[2])&&!absent.studyReady()&&legacy.load(argv[2]),"legacy database unavailable");
        check(broken.load(argv[3])&&!broken.studyReady(),"corrupt study file damaged legacy loading");
        Scene scene;
        check(scene.land.load(std::string(argv[4])+"/Downs.bin"),"installed terrain unavailable");
        std::cout<<std::fixed<<std::setprecision(3);
        std::cout<<std::unitbuf;
        stable(candidate,absent,broken,legacy);
        const Weather west=day(195,pi*1.5),east=day(195,pi*.5);
        const Region runway{"Gatwick",51.1537,-.1821};
        verifyTake(candidate,scene,west,"Gatwick westbound",take(candidate,scene.land,west,runway,Air::Departure,-1.));
        verifyTake(candidate,scene,east,"Gatwick eastbound",take(candidate,scene.land,east,runway,Air::Departure,1.));
        Take rural;
        const Region* chosen=nullptr;
        for(const auto& region:regions){
            if(std::string(region.name)=="London")continue;
            const auto t=take(candidate,scene.land,west,region,Air::Rural,0.);
            if(t.cost<rural.cost){rural=t;chosen=&region;}
        }
        check(chosen,"study has no eligible rural light aircraft");
        verifyTake(candidate,scene,west,chosen->name,rural);
        calibration(candidate,scene.land,argv[4]);
        auto centre=locate(51.5,-.07);
        auto before=performance(legacy,centre,west),after=performance(candidate,centre,west);
        std::cout<<"Busy London 50.5 km indexed scan microseconds/frame, base "<<before<<", study "<<after<<'\n';
    }catch(const std::exception& failure){
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
