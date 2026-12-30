// CPU-only pilot decision experiment. Arrival RESOURCES [seed [fieldSources [day [windMS]]]]
// At each decision use exactly the Cu geometry thresholds and area of Markers.cpp.
// Include *all* targets chosen at departure, even if they evaporate on the way.
// Model a 30 m/s cruise at 35:1, leading the selected base by 88% of surface
// wind (the solver's nominal fed-column drift). No future changes are known at
// departure. Test a centred dry 33 degree ring at 0, 60 and 120 s. Compare with
// the same ring 1500 m either side, an estimate of background lift opportunities.
// Each trial is an instantaneous net climb estimate at arrival. No actual flight,
// course tracking, searching, cloud identification or intervening lift is assumed.
#include "Convection.hpp"
#include "ThermalGuide.hpp"
#include <cstdio>
#include <cstdlib>
#include <unordered_set>
using namespace soaring;
namespace {
constexpr double altitude=600.,cruise=30.,glide=35.,offset=1500.;
bool inside(const Cloud& c){return c.x>=2000.&&c.x<22000.&&c.y>=1000.&&c.y<8000.;}
bool marker(const Cloud& c){return c.kind==0&&c.base>=altitude+100&&c.depth>=80&&c.water>=.15;}
struct Counts {
    int n=0,working=0,visible=0,controls=0,controlWorking=0;
    void add(bool works,bool visibleAgain,int tested,int good){
        ++n;working+=works;visible+=visibleAgain;controls+=tested;controlWorking+=good;
    }
};
double percent(int n,int d){return d?100.*n/d:NAN;}
void run(const Land& land,Weather w,const char *name){
    Counts result[3][3]{};
    const double east=-std::sin(w.from)*w.speed,north=-std::cos(w.from)*w.speed;
    for(double t=-3600.;t<10800.;t+=120.){
        Field targets;
        lowerClouds(land,w,t,12000.,4500.,11500.,targets);
        for(int k=0;k<=2;k++){
            const double delay=k*60.,now=t+delay;
            Flight f;f.z=altitude-delay*cruise/glide;
            liftguide::Circle turn(f);
            Field current;
            lowerClouds(land,w,now,12000.,4500.,12500.,current);
            std::unordered_set<uint32_t> present;
            for(auto& c:current)if(marker(c))present.insert(c.id);
            for(auto& c:targets){
                if(!marker(c)||!inside(c))continue;
                const double x=c.x+.88*east*delay,y=c.y+.88*north*delay;
                auto ring=[&](double side){
                    ThermalCore q{0,x+side,y,f.z,0.,0.,0.};
                    return ringLift(land,w,now,q,turn.radius)-turn.sink>=liftguide::minimum;
                };
                int tested=0,good=0;
                for(double side:{-offset,offset}){
                    if(!land.within(x+side,y))continue;
                    ++tested;good+=ring(side);
                }
                const bool works=ring(0.),visible=present.count(c.id)>0;
                result[0][k].add(works,visible,tested,good);
                result[c.rise>0?1:2][k].add(works,visible,tested,good);
            }
        }
    }
    const char* groups[]={"all","growing","level"};
    for(int i=0;i<3;++i){
        auto& row=result[i];
        printf("%-6s %g m/s %-7s n=%4d",name,w.speed,groups[i],row[0].n);
        for(int k=0;k<3;++k){
            auto& a=row[k];
            printf(" | %3ds ring %4.1f%% (%d) control %4.1f%% visible %4.1f%%",
                   k*60,percent(a.working,a.n),a.working,
                   percent(a.controlWorking,a.controls),percent(a.visible,a.n));
        }
        puts("");
    }
    fflush(stdout);
}
}
int main(int argc,char** argv){
    Land land;
    if(argc<2||!land.load(std::string(argv[1])+"/Downs.bin"))return 1;
    for(int day=0;day<2;day++)for(double speed:{0.,5.}){
        if(argc>4&&day!=atoi(argv[4]))continue;
        if(argc>5){if(speed>0.)continue;speed=atof(argv[5]);}
        Weather w;
        fronts::apply(w,day?fronts::Strong:fronts::Ordinary);
        w.ordinal=172;w.seed=argc>2?atoi(argv[2]):17;w.speed=speed;w.from=.42;
        if(argc>3)w.fieldSources=atoi(argv[3]);
        run(land,w,day?"Strong":"Fair");
    }
}
