// CPU-only coincidence test, using the simulator's own atmosphere and circling polar.
// Markers resources [seed [heightMSL [fieldSources [scenario [windMS]]]]]
// Defaults: seed 17, 600 m MSL, current field-source setting, all 4 scenarios
// (0 fair, 1 strong, 2 high bases, 3 blue), both 0 and 5 m/s. 20 x 7 km
// interior of the Downs sampled at 2-minute intervals, 11:00–14:58 UTC.
// Counts are pulse-time observations, not independent trials or unique sites.
// A Cu marker is >=80 m deep, water >=.15, base >=100 m above the pilot.
// A usable core supports >=.35 m/s net in a centred 33° dry reference turn
// using the flight guide's 12 samples and supply-duration correction.
// Cloud-centred ring and upper (200 m below base) are instantaneous estimates.
// Point is >=1 m/s total air at the base centre projected onto the test plane.
// Stale means the source's trailing 39 s envelope has passed that plane.
// Own matches pulse ID. Nearby requires any counterpart within 500 m.
// Upper-air decks, renderer culling, identifiability, transit time to a cloud
// and pilot technique are intentionally outside the scope of this test.
#include "Convection.hpp"
#include "ThermalGuide.hpp"
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
using namespace soaring;
namespace {
constexpr double stepSeconds=120.;
bool inside(double x,double y){return x>=2000.&&x<22000.&&y>=1000.&&y<8000.;}
bool nearby(double x,double y,double a,double b){return (x-a)*(x-a)+(y-b)*(y-b)<=500.*500.;}
double pct(int a,int b){return b?100.*a/b:NAN;}
double av(double a,int n){return n?a/n:NAN;}
struct Counts {
    int n=0,late=0,point=0,ring=0,own=0,near=0,top=0;
    double seconds=0,base=0;
    void print(const char *label)const{
        if(!n)return;
        printf("  %-7s n=%4d base=%.0fm age=%.0fs stale=%4.1f%% point=%4.1f%% ring=%4.1f%% own=%4.1f%% nearby=%4.1f%% upper=%4.1f%%\n",
               label,n,base/n,seconds/n,pct(late,n),pct(point,n),pct(ring,n),pct(own,n),pct(near,n),pct(top,n));
    }
};
void test(const Land& land,Weather w,const char *name,double z){
    int launches=0,wet=0,working=0,marked=0,dry=0,pre=0,local=0,near=0,coresSeen=0,localSeen=0;
    double duration=0,lag=0;
    Counts all,developing,level;
    Flight f;f.z=z;liftguide::Circle turn(f);
    using Pulse=convection::Pulse;
    for(double t=-3600.;t<10800.;t+=stepSeconds){
        auto& s=convection::world(w,land,t);
        std::unordered_map<uint32_t,const Pulse*> sources;
        std::vector<Cloud> visible;
        for(auto& p:s.active){
            sources[p.id]=&p;
            if(p.local)continue;
            if(inside(p.x,p.y)&&t-p.start>=0&&t-p.start<stepSeconds&&p.peak>z){
                launches++;duration+=p.feed;
                if(p.lcl>z&&p.liquid>0){wet++;lag+=p.wetAt-p.at(z).time;}
            }
        }
        Field field;
        lowerClouds(land,w,t,12000.,4500.,11500.,field);
        for(auto& c:field)if(c.kind==0&&c.base>=z+100&&c.depth>=80&&c.water>=.15
                          &&sources.count(c.id))visible.push_back(c);
        std::vector<ThermalCore> cores,usable;
        thermalCores(land,w,t,z,12000.,4500.,11500.,cores);
        for(auto& a:cores){
            if(a.lift<liftguide::minimum)continue;
            auto it=sources.find(a.id);
            if(inside(a.x,a.y)){coresSeen++;localSeen+=it!=sources.end()&&it->second->local;}
            if(ringLift(land,w,t,a,turn.radius)*liftguide::remainingFactor(a.remaining,turn.period)-turn.sink<liftguide::minimum)continue;
            usable.push_back(a);
            if(!inside(a.x,a.y))continue;
            working++;
            bool own=false,match=false;
            for(auto& c:visible){
                own|=c.id==a.id;
                match|=nearby(a.x,a.y,c.x,c.y);
            }
            marked+=own;near+=match;
            if(it==sources.end())continue;
            if(it->second->local)local++;
            else if(!it->second->lcl||!it->second->liquid)dry++;
            else if(t-it->second->start<it->second->wetAt)pre++;
        }
        for(auto& c:visible){
            if(!inside(c.x,c.y))continue;
            auto& p=*sources.at(c.id);
            bool stale=p.axis(s.env,z,t).remaining < -39.;
            bool own=false,match=false;
            for(auto& a:usable){
                own|=a.id==c.id;
                match|=nearby(a.x,a.y,c.x,c.y);
            }
            auto check=[&](double h){
                ThermalCore q{0,c.x,c.y,h,0,0,0};
                Flight g;g.z=h;liftguide::Circle circle(g);
                return ringLift(land,w,t,q,circle.radius)-circle.sink>=liftguide::minimum;
            };
            bool point=w.sample(land,c.x,c.y,z,t).z>=1.,ring=check(z),top=check(c.base-200.);
            for(auto a:{&all,c.rise>0?&developing:&level}){
                a->n++;a->late+=stale;a->point+=point;a->ring+=ring;a->own+=own;a->near+=match;a->top+=top;
                a->seconds+=c.seconds;a->base+=c.base;
            }
        }
    }
    printf("%-6s %g m/s: %d launches to %.0fm wet=%4.1f%% feed=%.0fs transit=%.0fs | %d cores (local %.1f%%), %d usable (local %.1f%% dry %.1f%% pre %.1f%% marked %.1f%% nearby %.1f%%)\n",name,w.speed,launches,z,pct(wet,launches),av(duration,launches),av(lag,wet),coresSeen,pct(localSeen,coresSeen),working,pct(local,working),pct(dry,working),pct(pre,working),pct(marked,working),pct(near,working));
    all.print("all");developing.print("growing");level.print("level");
    fflush(stdout);
}
}
int main(int argc,char** argv){
    Land land;
    if(argc<2||!land.load(std::string(argv[1])+"/Downs.bin"))return 1;
    for(int day=0;day<4;day++)for(double speed:{0.,5.}){
        if(argc>5&&day!=atoi(argv[5]))continue;
        if(argc>6){if(speed>0.)continue;speed=atof(argv[6]);}
        Weather w;
        fronts::apply(w,day==1?fronts::Strong:day==2?fronts::HighBases:fronts::Ordinary);
        if(day==3)w.day=Blue;
        w.ordinal=172;w.seed=argc>2?atoi(argv[2]):17;w.speed=speed;w.from=.42;
        if(argc>4)w.fieldSources=atoi(argv[4]);
        const char *names[]={"Fair","Strong","High","Blue"};
        test(land,w,names[day],argc>3?atof(argv[3]):600.);
    }
}
