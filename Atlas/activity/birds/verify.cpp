#include "BirdActivity.hpp"
#include "AtlasGeodesy.hpp"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <set>

using activity::Birds;
using namespace activity::birds;
namespace {constexpr double tau=activity::birds::turn;}
#include "Flock.hpp"

static void test(bool ok,const char* failure){
    if(ok)return;
    std::cerr<<failure<<'\n';
    std::exit(1);
}

static Axis locate(double lat,double lon){
    Axis result{};
    test(ukgeo::locate(lat,lon,result.x,result.y,true),"Film place could not be projected");
    return result;
}

static double horizontal(Axis p){return std::hypot(p.x,p.y);}

static void aim(Scene& s,Axis eye,Axis target,float lens){
    Axis forward=(target-eye).unit(),right=forward.cross({0,0,1}).unit();
    Axis up=right.cross(forward).unit();
    s.cam.eye=airside::point(eye);s.cam.front=airside::point(forward);
    s.cam.right=airside::point(right);s.cam.up=airside::point(up);s.cam.tanH=lens;
    s.rig.aspect=16./9.;
}

static double landscape(const Land& land,Axis p){
    double z=land.height(p.x,p.y);
    auto type=land.surface(p.x,p.y);
    if(type==FieldSurface::Wood)z+=27.;
    else if(type==FieldSurface::Built)z+=15.;
    return z;
}

static double clearance(const Land& land,Axis eye,Axis target){
    double floor=HUGE_VAL;
    constexpr int steps=40;
    for(int i=0;i<=steps;++i){
        Axis p=eye+(target-eye)*(double(i)/steps);
        floor=std::min(floor,p.z-landscape(land,p));
    }
    return floor;
}

static void row(std::ostream& out,const char* name,Axis eye,Axis target,double lens,int ordinal,double time,char mode){
    Axis d=target-eye;
    double yaw=std::atan2(d.x,d.y)*180./pi,tilt=std::atan2(d.z,horizontal(d))*180./pi;
    double fov=2.*std::atan(lens)*180./pi;
    out<<std::fixed<<std::setprecision(6)<<name<<' '<<eye.x+502000.<<' '<<eye.y+108000.
       <<" 12 "<<yaw<<' '<<tilt<<' '<<fov<<" 1440 "<<ordinal<<" 12 "<<mode<<' '<<time<<' '<<eye.z<<'\n';
}

static void models(){
    constexpr double wingRate=1.5707963267949;
    for(unsigned i=0;i<SpeciesCount;++i){
        Species role=Species(i);
        auto m=anatomy[role];
        size_t previous=0;
        for(int detail=0;detail<3;++detail){
            Mesh mesh;
            Shape set{mesh,Frame{{},0.,0.,0.,m.span},{.53,-.42,.73}};
            bird(set,role,detail,0.,.04,.08,.04,.65,.75);
            test(mesh.size()>previous&&mesh.size()%3==0&&mesh.size()<4500,"Incorrect bird level-of-detail triangle budgets");
            previous=mesh.size();
            double edge=0.;
            for(const auto& v:mesh){
                test(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z),"Invalid animated bird geometry");
                edge=std::max(edge,std::abs(double(v.p.x)));
            }
            test(edge*2.>m.span*.80&&edge*2.<m.span*1.12,"Bird model outside its expected wingspan");
            Mesh downstroke,upstroke;
            Shape down{downstroke,set.basis,set.sun},up{upstroke,set.basis,set.sun};
            bird(down,role,detail,-wingRate,.84,0.,0.,.65,.75);
            bird(up,role,detail,wingRate,.84,0.,0.,.65,.75);
            test(downstroke.size()==upstroke.size(),"Flap topology changed between frames");
            double motion=0.;
            for(size_t k=0;k<downstroke.size();++k)
                motion=std::max(motion,std::abs(double(downstroke[k].p.z-upstroke[k].p.z)));
            test(motion>m.span*.22,"Wing tips did not flex across a supported flap");
        }
    }
}

struct Shot {
    const char* label;
    double lat,lon,radius,start,end;
    int ordinal;
    Species species;
    unsigned group;
    bool core=false;
};

struct FrameChoice {
    Birds::Group group{};
    Birds::Actor leader{};
    double time=0.;
    double score=HUGE_VAL;
};

static FrameChoice choose(const Birds& layer,const Land& land,const Shot& shot,Weather weather){
    FrameChoice answer;
    Axis place=locate(shot.lat,shot.lon);
    weather.ordinal=shot.ordinal;
    for(double t=shot.start;t<=shot.end;t+=13.)layer.nearby(place.x,place.y,shot.radius,weather,t,true,[&](const Birds::Group& g){
        if(g.role!=shot.species||g.fade<.98||g.count<shot.group)return;
        if(shot.core&&(g.point.x<450.||g.point.x>23550.||g.point.y<900.||g.point.y>8500.))return;
        if(horizontal(g.velocity)<4.)return;
        double cost=std::hypot(g.point.x-place.x,g.point.y-place.y)+.019*std::abs(t-(shot.start+shot.end)*.5);
        if(cost>=answer.score)return;
        bool found=false;
        layer.participants(land,g,[&](const Birds::Actor& a){
            if(found)return;
            answer={g,a,t,cost};
            found=true;
        });
    });
    return answer;
}

static void detailTake(Birds& layer,Scene& s,const Shot& shot,const FrameChoice& choice,std::ostream& list){
    std::string name;
    for(const char* p=shot.label;*p&&*p!=' ';++p)name+=*p;
    name+="Detail";
    Axis eye{},target{};
    double time=0.,best=-HUGE_VAL,camLens=0.;
    for(int step=-9;step<=9;++step){
        const double mid=choice.time+step*.043;
        layer.nearby(choice.group.point.x,choice.group.point.y,120.,s.atmosphere,mid,true,[&](const Birds::Group& group){
            if(group.seed!=choice.group.seed)return;
            bool lead=false;
            layer.participants(s.land,group,[&](const Birds::Actor& a){
                if(lead)return;
                lead=true;
                Axis along{a.velocity.x,a.velocity.y,0};along=along.unit();
                Axis side{along.y,-along.x,0};
                auto sun=soaring::sunlight(s.atmosphere.ordinal,s.atmosphere.solarTime(mid));
                Axis light{sun.x,sun.y,sun.z};
                for(double sign:{-1.,1.})for(double front:{3.4,6.7,8.7}){
                    const double centre=shot.species==Starling?8.3:11.6;
                    double crossing=std::sqrt(std::max(12.,centre*centre-front*front));
                    Axis look=a.point+along*front+side*(sign*crossing)+Axis{0.,0.,-1.81};
                    double space=clearance(s.land,look,a.point);
                    if(space<3.6||!s.land.within(look.x,look.y))continue;
                    Axis view=(a.point-look).unit();
                    double skyline=45.;
                    for(double d:{24.,54.,110.,235.,460.,950.,2300.}){
                        auto p=a.point+view*d;
                        skyline=std::min(skyline,p.z-landscape(s.land,p));
                    }
                    double wing=.20+.8*std::abs(along.dot(view));
                    double rhythm=std::sin(a.phase);
                    double score=std::clamp(skyline,-12.,42.)*.08+space*.014+wing*1.3+
                                 .95*(-view.dot(light))+.5*(1.-std::abs(rhythm-.24));
                    if(score<=best)continue;
                    best=score;eye=look;target=a.point;time=mid;
                    camLens=shot.species==Starling?.096:shot.species==Raven?.19:.22;
                }
            });
        });
    }
    test(std::isfinite(best),"No safe close camera in the chosen motion window");
    row(list,name.c_str(),eye,target,camLens,shot.ordinal,time,'B');
    std::cout<<name<<" sightline clearance "<<clearance(s.land,eye,target)<<" m, range "<<(target-eye).length()<<" m\n";
    if(shot.species==Pinkfoot){
        Axis along{choice.group.velocity.x,choice.group.velocity.y,0};along=along.unit();
        Axis side{along.y,-along.x,0};
        Axis centre=choice.leader.point-along*62.5;
        double best=-HUGE_VAL;
        for(double sign:{-1.,1.})for(double distance:{71.,96.,122.}){
            Axis look=centre+side*(distance*sign)+along*41.+Axis{0.,0.,-18.};
            double h=landscape(s.land,look);
            look.z=std::max(look.z,h+6.);
            double room=clearance(s.land,look,centre);
            double score=room*1.5+.34*(centre.z-look.z)-.01*distance;
            if(score>best){best=score;eye=look;}
        }
        row(list,"NorfolkSkein",eye,centre,.59,shot.ordinal,choice.time,'B');
    }
}

static void takes(Birds& layer,Scene& s,Weather w,std::ostream* list){
    constexpr Shot wanted[]={
        {"Chiltern red kite", 51.6387,-.9110,7300.,-2700.,11000.,171,Kite,1},
        {"Eryri raven", 53.069,-4.075,6800.,-4400.,13800.,160,Raven,1},
        {"North Sea gannets",54.142,-.116,9000.,-4600.,9400.,164,Gannet,2},
        {"Norfolk winter pinkfeet",52.826,.486,9500.,-17000.,-1100.,24,Pinkfoot,13},
        {"South Downs observer buzzard",50.890,-.387,6500.,-6100.,12500.,173,Buzzard,1,true},
        {"Somerset winter starlings",51.153,-2.812,8500.,11800.,19200.,31,Starling,12},
    };
    test(layer.ready(),"Bird data unavailable for camera verification");
    for(const auto& shot:wanted){
        auto chosen=choose(layer,s.land,shot,w);
        if(!std::isfinite(chosen.score))std::cerr<<"Missing film species: "<<shot.label<<'\n';
        test(std::isfinite(chosen.score),"No synthetic bird encountered near the scene");
        const auto& g=chosen.group;
        const auto& a=chosen.leader;
        w.ordinal=shot.ordinal;s.atmosphere=w;
        Axis along{a.velocity.x,a.velocity.y,0};along=along.unit();
        Axis side{along.y,-along.x,0};
        double offset=shot.group>=10?125.:78.;
        double angle=shot.group>=10?.31:.22;
        Axis target=a.point;
        if(shot.group>=10)target=target-along*29.;
        Axis eye=target+side*offset+along*(shot.group>=10?101.:52.)+Axis{0.,0.,shot.group>=10?44.:18.};
        eye.z=std::max(eye.z,s.land.height(eye.x,eye.y)+10.);
        aim(s,eye,target,float(angle));
        s.cam.sun=soaring::sunlight(w.ordinal,w.solarTime(chosen.time));
        s.clearMotion();
        layer.sampleLift(s,chosen.time,true);
        layer.draw(s,chosen.time);
        unsigned members=0;
        layer.participants(s.land,g,[&](const Birds::Actor& individual){
            ++members;
            test(individual.point.z>s.land.height(individual.point.x,individual.point.y)+3.2,"Bird below its terrain clearance");
        });
        test(members>0,"Habitat pass failed its terrain check");
        const std::vector<Vertex>& vertices=s.moving;
        bool rendered=false;
        for(const auto& v:vertices)rendered|=(airside::xyz(v.p)-a.point).length()<1.7;
        test(rendered,"Chosen bird failed the camera mesh pass");
        auto position=[&](double dt,bool viewMode,const Weather& weather){
            std::optional<Birds::Group> same;
            layer.nearby(g.point.x,g.point.y,4100.,weather,chosen.time+dt,viewMode,[&](const Birds::Group& o){
                if(o.seed==g.seed)same=o;
            });
            return same;
        };
        auto before=position(-.55,true,w),after=position(.55,true,w),again=position(0.,true,w);
        test(before&&after&&again,"Group disappeared over a fractional time seek");
        Axis step=(after->point-before->point)*(1./1.10);
        test(horizontal(step-g.velocity)<.18,"Heading/speed misaligned with bird movement");
        test((again->point-g.point).length()==0.,"An identical local time produced a different flock position");
        if(shot.core)test(!position(0.,false,w),"Regional programmes overlapped the incumbent South Downs birds");
        auto weather=w;
        weather.epoch=chosen.time;
        bool epochMatch=false;
        layer.nearby(g.point.x,g.point.y,4100.,weather,0.,true,[&](const Birds::Group& same){
            epochMatch|=same.seed==g.seed&&(same.point-g.point).length()==0.;
        });
        test(epochMatch,"Time seeking with a weather epoch changed the bird position");
        std::cout<<shot.label<<" ordinal="<<w.ordinal<<" t="<<chosen.time<<" lens="<<angle
                 <<" eye="<<eye.x<<','<<eye.y<<','<<eye.z<<" aim="<<target.x<<','<<target.y<<','<<target.z
                 <<" heading="<<std::atan2(g.velocity.x,g.velocity.y)*180./pi<<" speed="<<horizontal(step)
                 <<" count="<<members<<" vertices="<<vertices.size()<<" canopy ray clearance="
                 <<clearance(s.land,eye,a.point)<<'\n';
        if(list)detailTake(layer,s,shot,chosen,*list);
    }
}

static void seasons(const Birds& layer,Weather w){
    Axis wet=locate(52.826,.486),land=locate(50.945,-.312);
    unsigned geese[2]{},swallows[2]{},dark=0;
    for(unsigned season=0;season<2;++season){
        w.ordinal=season?170:26;
        for(int t=-17400;t<=19800;t+=270){
            layer.nearby(wet.x,wet.y,11000.,w,t,true,[&](const Birds::Group& a){geese[season]+=a.role==Pinkfoot||a.role==Brent;});
            layer.nearby(land.x,land.y,9500.,w,t,true,[&](const Birds::Group& a){swallows[season]+=a.role==Swallow;});
        }
        for(int t=-40300;t<=-35000;t+=95)layer.nearby(land.x,land.y,9500.,w,t,true,[&](const Birds::Group&){++dark;});
    }
    test(geese[0]>0&&!geese[1]&&swallows[1]>0&&!swallows[0]&&!dark,"Seasonal migration or night timing check failed");
    std::cout<<"Midwinter and midsummer sampled group passes, geese "<<geese[0]<<'/'<<geese[1]
             <<", swallows "<<swallows[0]<<'/'<<swallows[1]<<", midnight "<<dark<<'\n';
}

struct FlockStudy {
    static void boundary(const Birds& regional,const Land& land,Weather weather){
        // Test the existing model itself, including dt integration, winds,
        // ridge search and thermal drift. The first local crows are a
        // separate species from the regional ravens.
        double maximumDrift=0.,nearest=HUGE_VAL;
        unsigned pairs=0,shared=0,regionalInCore=0;
        for(unsigned sample=0;sample<3;++sample){
            weather.ordinal=166;
            weather.from=sample==1?1.72:sample==2?4.63:.42;
            weather.speed=sample==1?13.7:sample==2?11.4:6.5;
            weather.day=sample==2?soaring::Single:soaring::Legacy;
            weather.thermal=sample==1?3.45:1.32;
            Life local;
            local.placeFlocks(land,weather);
            Life::Flock previous{},next{};
            local.advanceFlocks(previous,nullptr,land,weather,0.,0.);
            constexpr std::array<Species,6> mapped={Pigeon,Buzzard,Gull,Kite,Raven,Starling};
            for(int tick=1;tick<=9600;++tick){
                double t=.125*tick;
                local.advanceFlocks(next,&previous,land,weather,t,.125);
                previous.swap(next);
                if(tick%144)continue;
                for(int i=Life::original;i<Life::birds;++i){
                    const auto& c=previous[i];
                    maximumDrift=std::max(maximumDrift,std::max({0.,-c.x,c.x-24000.,1300.-c.y,c.y-7500.}));
                }
                for(double x:{4750.,19050.})regional.nearby(x,4320.,12400.,weather,t,false,[&](const Birds::Group& group){
                    bool similar=group.role==Buzzard||group.role==Gull||group.role==Kite||group.role==Raven;
                    bool core=group.point.x>0.&&group.point.x<24000.&&group.point.y>1300.&&group.point.y<7500.;
                    shared+=similar&&core;
                    regionalInCore+=!similar&&core;
                    if(!similar)return;
                    for(int i=Life::original;i<Life::birds;++i){
                        const auto& state=previous[i];
                        auto species=mapped[local.homes[i-Life::original].species];
                        if(species!=group.role)continue;
                        nearest=std::min(nearest,std::hypot(state.x-group.point.x,state.y-group.point.y));
                        ++pairs;
                    }
                });
            }
        }
        test(pairs&&nearest>=1800.&&shared==0&&regionalInCore>0,"Incumbent/range birds overlap, or all regional core birds were removed");
        std::cout<<"Live core boundary, maximum incumbent drift beyond home strip "<<maximumDrift
                 <<" m, nearest same-species regional group "<<nearest<<" m, pairs "<<pairs
                 <<", distinct regional core pass samples "<<regionalInCore<<'\n';
    }
};

static void thermal(Birds& layer,Scene& s,Weather w,std::ostream* list){
    Axis place=locate(51.353,-1.611);
    w.ordinal=171;w.thermal=3.2;w.speed=3.6;s.atmosphere=w;
    std::vector<soaring::ThermalCore> candidates;
    for(double t=-2000.;t<3600.;t+=71.){
        soaring::thermalCores(s.land,w,t,470.,place.x,place.y,12700.,candidates);
        for(auto core:candidates){
            Axis eye{core.x+130.,core.y+330.,485.};
            Axis at{core.x,core.y,470.};
            aim(s,eye,at,.36f);
            s.cam.sun=soaring::sunlight(w.ordinal,w.solarTime(t));
            layer.sampleLift(s,t,true);
            if(!layer.liftGroups())continue;
            auto g=layer.liftGroup(0);
            Axis view=g.point+Axis{87.,110.,15.};
            aim(s,view,g.point,.22f);
            layer.sampleLift(s,t,true);
            if(!layer.liftGroups())continue;
            auto now=layer.liftGroup(0);
            if((now.point-g.point).length()>.02)continue;
            std::vector<soaring::ThermalCore> local;
            soaring::thermalCores(s.land,w,std::floor(8.*t)/8.,g.point.z,g.point.x,g.point.y,130.,local);
            test(!local.empty()&&g.velocity.z>0.,"Observed lift cue missed real nearby upward lift");
            s.clearMotion();layer.draw(s,t);
            bool rendered=false;
            for(const auto& vertex:s.moving)rendered|=(airside::xyz(vertex.p)-g.point).length()<2.1;
            test(rendered,"Actual lift cue generated no visible bird");
            std::cout<<"Actual lift cue ordinal=171 t="<<t<<" thermal=3.2 wind_speed=3.6 lens=.22 eye="
                     <<view.x<<','<<view.y<<','<<view.z<<" aim="<<g.point.x<<','<<g.point.y<<','<<g.point.z
                     <<" lift="<<local.front().lift<<" climb="<<g.velocity.z<<'\n';
            if(list){
                Axis along{g.velocity.x,g.velocity.y,0};along=along.unit();
                Axis side{along.y,-along.x,0};
                Axis close=g.point+along*6.7+side*9.1+Axis{0.,0.,-1.8};
                row(*list,"ThermalDetail",close,g.point,.21,171,t,'L');
            }
            return;
        }
    }
    test(false,"No live thermal bird cue could be verified");
}

int main(int argc,char** argv){
    test(argc==3||argc==4,"usage: verify ASSET_ROOT INSTALLED_RESOURCES [CLOSE_TAKE_LIST]");
    Birds layer;
    test(!layer.load("/this/does/not/exist")&&!layer.ready(),"Invalid directory produced a flock layer");
    test(layer.load(argv[1]),"BirdHabitat binary failed to load");
    Scene s;
    test(s.land.load(std::string(argv[2])+"/Downs.bin"),"Installed baseline terrain unavailable");
    Weather w;w.seed=17;w.from=.42;w.speed=6.5;w.ordinal=171;
    std::cout<<std::fixed<<std::setprecision(3);
    std::ofstream shots;
    if(argc==4){shots.open(argv[3]);test(bool(shots),"Cannot write close camera list");}
    models();takes(layer,s,w,argc==4?&shots:nullptr);seasons(layer,w);thermal(layer,s,w,argc==4?&shots:nullptr);
    FlockStudy::boundary(layer,s.land,w);
    s.atmosphere=w;
    Axis eye=locate(51.6387,-.9110);
    eye.z=s.land.height(eye.x,eye.y)+125.;
    aim(s,eye,eye+Axis{-.08,1.,-.065},.8391f);
    s.cam.sun=soaring::sunlight(w.ordinal,0.);
    auto begin=std::chrono::steady_clock::now();
    size_t maximum=0,good=0;
    for(int i=0;i<1200;++i){
        s.clearMotion();layer.sampleLift(s,double(i),true);layer.draw(s,double(i));
        maximum=std::max(maximum,s.moving.size());
        good+=!s.moving.empty();
    }
    auto us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-begin);
    std::cout<<"Bird frame CPU "<<us.count()/1200.<<" us, peak vertices "<<maximum<<", active frames "<<good<<'\n';
}
