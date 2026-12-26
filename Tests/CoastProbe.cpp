// Independent diagnostics using the same public weather API on both builds.
// Compile from Nimbus against matching build/verify objects. Pass the bundle's
// Resources folder, followed by --quick for the front-only comparison.
#include "Soaring.hpp"
#include "GlideComputer.hpp"
#include <cassert>
#include <cstdio>
#include <string>
namespace {
constexpr double west=1200., east=22800., speed=30., desired=.35;
constexpr double start=1800.; // 12:30 UTC, June 21
// Dry polar. Include the turn load of the track follower in the net estimate.
double sink(double z,double omega=0.){
    namespace p=instrument::polar;
    double load=std::hypot(1.,omega*speed/9.80665);
    double eas=speed*std::sqrt(ship::sigma(z)/load);
    assert(eas>=p::firstEas&&eas<=p::firstEas+p::last);
    return p::interpolate(eas-p::firstEas,0.).sink*std::pow(load,1.5)*
           std::sqrt(ship::sigma(p::referenceAltitude)/ship::sigma(z));
}
struct Stats {
    double sum=0,square=0,lo=1.e9,hi=-1.e9;
    int n=0;
    void add(double a){assert(std::isfinite(a));++n;sum+=a;square+=a*a;lo=std::min(lo,a);hi=std::max(hi,a);}
    double mean()const{return sum/std::max(1,n);}
    double sd()const{return std::sqrt(std::max(0.,square/std::max(1,n)-mean()*mean()));}
};
// Flat reference surface at 100 m MSL removes terrain from time/space comparisons.
// Probe both sides of the instantaneous front, with no height-axis information.
void section(const Weather& day,double z){
    Stats peak,where,trough,width,onLine,arrivalShift,delta,windJump;
    int shifted=0;double threshold=sink(z)+desired;
    for(int minute=0;minute<=20;minute+=2)for(double x=west;x<=east;x+=300.){
        const double t=start+60.*minute;
        const auto w=fronts::at(day,t);
        const double y=fronts::front(w,x,t);
        auto sample=[&](double d){return fronts::effects(w,x,y+d,z,z-100.,t);};
        // Verify the flight clock and the UTC slider describe the same instant.
        auto launch=day;launch.epoch+=t;
        auto now=fronts::at(launch,0.);
        auto b=fronts::effects(now,x,y,z,z-100.,0.);
        assert(std::abs(fronts::front(now,x,0.)-y)<1.e-6);
        auto a=sample(0.);
        assert(std::abs(a.z-b.z)+std::abs(a.y-b.y)+std::abs(a.x-b.x)<1.e-6);
        double high=-1.e9,low=1.e9,offset=0.,span=0.;
        for(int j=-60;j<=60;++j){
            double dz=sample(50.*j).z;
            if(dz>high){high=dz;offset=50.*j;}
            low=std::min(low,dz);if(dz>=threshold)span+=50.;
        }
        peak.add(high);where.add(offset);trough.add(low);width.add(span);onLine.add(a.z);
        windJump.add(sample(-1500.).y-sample(1500.).y);
        auto later=fronts::at(day,t+180.);
        double moved=fronts::front(later,x,t+180.);
        arrivalShift.add(moved-y);
        double change=std::abs(fronts::effects(later,x,moved,z,z-100.,t+180.).z-a.z);
        delta.add(change);shifted+=change>.5;
    }
    printf("  front %4.0fm  peak %.2f ± %.2f [%.2f, %.2f] at %+.0fm ± %.0f  min %+.2f  width %.0fm  jump %.2f  line %.2f  3min |dw| %.2f (>0.5 %.1f%%) drift %+.0f ± %.0fm\n",
        z,peak.mean(),peak.sd(),peak.lo,peak.hi,where.mean(),where.sd(),trough.mean(),width.mean(),windJump.mean(),
        onLine.mean(),delta.mean(),100.*shifted/delta.n,arrivalShift.mean(),arrivalShift.sd());
}
// Visible convergence cells only. No ordinary cumulus or high decks.
// Markers use the same visibility proxy as Tests/Markers.cpp.
void markers(const Weather& day,double z){
    Stats air,offset;int working=0;
    for(int minute=0;minute<=20;minute+=2){
        double t=start+60.*minute;
        auto w=fronts::at(day,t);
        soaring::Field out;
        fronts::append(out,w,12000.,fronts::front(w,12000.,t),t,23000.);
        for(auto& c:out){
            if(c.x<west||c.x>east||c.base<z+100.||c.water<.15||c.depth<80.||c.kind!=0)continue;
            double dz=fronts::effects(w,c.x,c.y,z,z-100.,t).z;
            air.add(dz);offset.add(c.y-fronts::front(w,c.x,t));working+=dz>=sink(z)+desired;
        }
    }
    printf("  markers %.0fm  n=%d  offset %+.0fm ± %.0f  beneath %.2fm/s  usable %.1f%%\n",
        z,air.n,offset.mean(),offset.sd(),air.mean(),100.*working/std::max(1,air.n));
}
struct Run {
    Stats net;
    int works=0;
    double stretch=0.,gap=0.,longest=0.,maxGap=0.;
    void add(double rate,double dx){
        net.add(rate);
        if(rate>=desired){++works;stretch+=dx;gap=0.;}
        else {stretch=0.;gap+=dx;}
        longest=std::max(longest,stretch);maxGap=std::max(maxGap,gap);
    }
    void report(const char* name)const{
        printf("    %-7s net %+5.2fm/s  usable %5.1f%% time  longest %.2fkm  largest gap %.2fkm\n",
            name,net.mean(),100.*works/net.n,.001*longest,.001*maxGap);
    }
};
// A fixed-height sampling path, no perfect lift-axis or cloud information.
// Look 500 m east on the surface front, compensating for the current wind.
// Constant 30 m/s TAS, turn rate capped at 4°/s. Report consecutive projected
// eastbound distance yielding >=0.35 m/s net. No altitude integration, search
// or feedback from the measured lift. Full weather includes terrain, thermals,
// gusts and return shells. Front result uses the identical path and polar.
void traverse(const Weather& day,const Land& land,double z){
    double x=west,y=fronts::front(fronts::at(day,start),x,start),heading=0.;
    Run front,all;Stats miss;
    constexpr double aim=500.,dt=1.,limit=4.*ship::rad;
    for(int i=0;x<east;++i){
        assert(i<1800&&land.within(x,y));
        const double t=start+i*dt,h=z-land.flowHeight(x,y);
        assert(h>100.);
        auto w=fronts::at(day,t);
        auto air=day.sample(land,x,y,z,t);
        auto sea=fronts::effects(w,x,y,z,h,t);
        miss.add(std::abs(y-fronts::front(w,x,t)));
        double lead=aim/speed;
        double target=fronts::front(fronts::at(day,t+lead),x+aim,t+lead);
        double command=std::atan2(target-y-lead*air.y,aim-lead*air.x);
        double omega=std::clamp((command-heading)/dt,-limit,limit);
        heading+=omega*dt;
        double dx=std::min(east-x,dt*(speed*std::cos(heading)+air.x));
        assert(dx>0.);
        x+=dx;y+=dt*(speed*std::sin(heading)+air.y);
        auto loss=sink(z,omega);
        front.add(sea.z-loss,dx);all.add(air.z-loss,dx);
    }
    printf("  track %4.0fm  %ds  mean absolute cross-track %.0fm\n",z,all.net.n,miss.mean());
    front.report("front");all.report("total");
}
}
int main(int argc,char** argv){
    const bool quick=argc>2&&std::string(argv[2])=="--quick";
    Land land;if(!quick&&(argc<2||!land.load(std::string(argv[1])+"/Downs.bin")))return 1;
    printf("Sea breeze, 21 June, from 12:30 UTC, 21.6 km east, seed 17. Dry sink %.2f m/s at 600 m.\n",sink(600.));
    for(int direction:{355,175}){
        Weather w;w.ordinal=172;w.seed=17;fronts::apply(w,fronts::SeaBreeze);
        w.from=direction*ship::rad;
        printf("%s %03d° %.1f kt\n",direction==355?"Opposing":"Following",direction,british::knots(w.speed));
        for(double z:{300.,600.,900.})section(w,z);
        markers(w,600.);fflush(stdout);
        if(!quick)traverse(w,land,600.);
        fflush(stdout);
    }
}
