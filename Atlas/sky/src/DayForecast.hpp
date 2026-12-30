#pragma once
#include "Convection.hpp"
#include <bitset>
#include <functional>

// Local, forward-only forecast for the weather preview. No flight, renderer,
// main-thread weather cache or UI state is mutated. The owner keeps the
// read-only terrain alive until build() has finished or acknowledged a cancel.
namespace weatherlab {
struct DayForecast {
    static constexpr int count=49, levels=30;
    static constexpr double dz=100., radius=8000.;
    struct Hour {
        double utc=0.,rain=0.,strength=0.,density=0.,frequency=0.,brokenness=0.,ratio=0.,cap=0.,base=0.;
        std::array<double,levels> lift{},cloud{};
    };
    std::array<Hour,count> hours{};

private:
    // A fixed equal-area spiral keeps overlapping decks from being counted
    // twice. The section shows the fraction occupied by visible condensate
    // within each altitude bin, independent of the graphics settings.
    static constexpr int probes=384;
    struct Disc {
        double x,y;
        std::array<double,probes> east,north,ground;
        explicit Disc(double a,double b,const Land& land):x(a),y(b){
            for(int i=0;i<probes;++i){
                double r=radius*std::sqrt((i+.5)/probes),angle=i*2.399963229728653;
                east[i]=x+r*std::sin(angle);north[i]=y+r*std::cos(angle);
                ground[i]=land.flowHeight(east[i],north[i]);
            }
        }
        bool inside(double a,double b)const{return (a-x)*(a-x)+(b-y)*(b-y)<=radius*radius;}
    };
    struct Bin {
        Hour out;
        int samples=0,active=0,births=0;
        double elapsed=0.;
        std::array<int,levels> hits{};
        std::vector<float> bases;
        void clouds(const Land& land,const Weather& w,const soaring::convection::World& world,
                    const Disc& disc,double t){
            std::array<std::bitset<probes>,levels> occupied{};
            std::array<double,probes> rain{};
            auto mark=[&](const soaring::Cloud& c){
                if(c.rain>0.)for(int i=0;i<probes;++i)
                    rain[i]+=c.precipitation(disc.east[i],disc.north[i],disc.ground[i]);
                if(c.water<.05f||c.depth<=0.||c.rx<=0.||c.ry<=0.)return;
                if(std::abs(c.x-disc.x)>radius+c.rx+std::abs(c.shearX)||
                   std::abs(c.y-disc.y)>radius+c.ry+std::abs(c.shearY))return;
                if(disc.inside(c.x,c.y)&&c.base<levels*dz)bases.push_back(c.base);
                for(int k=std::max(0,int(c.base/dz));k<levels&&k*dz<c.base+c.depth;++k){
                    // Evaluate inside the layer even if thinner than a bin.
                    double z=.5*(std::max(k*dz,double(c.base))+std::min((k+1)*dz,double(c.base+c.depth)));
                    double h=(z-c.base)/c.depth,area=4.*h*(1.-h)-.025/c.water;
                    if(area<=0.)continue;
                    double x=c.x+h*c.shearX,y=c.y+h*c.shearY;
                    for(int i=0;i<probes;++i){
                        double dx=(disc.east[i]-x)/c.rx,dy=(disc.north[i]-y)/c.ry;
                        if(dx*dx+dy*dy<area)occupied[k].set(i);
                    }
                }
            };
            for(auto index:world.cloudPool){
                soaring::Cloud c{};
                if(world.active[index].body(world.env,t,c)){fronts::adjust(c,w,t-w.epoch,world.active[index].h);mark(c);}
            }
            soaring::Field frontsHere;
            fronts::append(frontsHere,w,disc.x,disc.y,t-w.epoch,radius,&land);
            for(auto& c:frontsHere)mark(c);
            for(auto rate:rain)if(rate*8.>=.05)out.rain+=1./probes;
            // The separate upper-cloud pass starts above the section ceiling.
            for(int j=0;j<levels;++j)out.cloud[j]+=double(occupied[j].count())/probes;
        }
        void sample(const Land& land,const Weather& w,const soaring::convection::World& world,
                    const Disc& disc,double t,double dt){
            using namespace soaring::convection;
            ++samples;elapsed+=dt;
            const auto& e=world.env;
            out.cap+=e.cap;
            // w* = cube root of surface buoyancy flux times mixing depth.
            // Divide by the bulk wind change over the same layer. A display
            // ceiling avoids infinity in still air. This is not a Richardson number.
            double flux=g*std::max(0.,e.meanSensible)/(1.19*cp*e.theta);
            double shear=std::hypot(e.shiftX,e.shiftY)*Profile::shear(e.cap);
            out.ratio+=std::min(9.99,std::cbrt(flux*e.cap)/std::max(.001,shear));
            for(const auto& p:world.active){
                // Main thermals match the default visualiser. Tiny dry eddies
                // would greatly inflate both density and formation frequency.
                double age=t-p.start;
                if(p.local||age<0.||p.peak-p.h<150.)continue;
                if(age<dt&&disc.inside(p.x,p.y))++births;
                if(age>=p.crestAt+p.feed+39.)continue;
                double reach=radius+(std::hypot(e.ux,e.uy)+1.6*std::hypot(e.shiftX,e.shiftY))*(age+30.)+150.;
                if(std::abs(p.x-disc.x)>reach||std::abs(p.y-disc.y)>reach)continue;
                double best=0.,overlap=0.;
                int previous=-2,pairs=0;
                soaring::ThermalCore last{};
                for(int j=std::max(0,int(p.h/dz));j<levels;++j){
                    double z=(j+.5)*dz;
                    if(z>=p.peak)break;
                    if(z<=p.h)continue;
                    auto m=p.axis(e,z,t);
                    if(m.remaining>p.feed+30.||m.remaining< -39.||!disc.inside(m.x,m.y))continue;
                    Wind air{};
                    double agl=z-land.flowHeight(m.x,m.y);
                    p.contribute(e,m.x,m.y,z,agl,t,air);
                    double lift=air.z*fronts::landFraction(w,m.x,m.y,t-w.epoch,agl);
                    if(lift<.5)continue;
                    ++hits[j];out.lift[j]+=lift;
                    best=std::max(best,lift);
                    // Estimate continuity from the overlap of consecutive
                    // rising cores 100 m apart. A bent, sheared axis loses
                    // overlap. Use the mean radius of the two slices.
                    if(previous==j-1){
                        double d=std::min(1.,std::hypot(last.x-m.x,last.y-m.y)/(last.radius+m.radius));
                        overlap+=(2./M_PI)*(std::acos(d)-d*std::sqrt(1.-d*d));
                        ++pairs;
                    }
                    previous=j;last=m;
                }
                // One plume contributes only once to active density even
                // when many levels are rising. This is core air, not net climb.
                if(best>0.){
                    ++active;out.strength+=best;
                    out.brokenness+=1.-p.coherence*(pairs?overlap/pairs:0.);
                }
            }
            clouds(land,w,world,disc,t);
        }
        Hour finish(double utc){
            out.utc=utc;
            if(!samples)return out;
            constexpr double scale=1.e8/(M_PI*radius*radius);
            out.density=scale*active/samples;
            if(elapsed>0.)out.frequency=scale*births*3600./elapsed;
            if(active){out.strength/=active;out.brokenness/=active;}
            out.rain/=samples;out.cap/=samples;out.ratio/=samples;
            for(int j=0;j<levels;++j){
                if(hits[j])out.lift[j]/=hits[j];
                out.cloud[j]/=samples;
            }
            if(!bases.empty()){
                auto mid=bases.begin()+bases.size()/2;
                std::nth_element(bases.begin(),mid,bases.end());out.base=*mid;
            }
            return out;
        }
    };
public:
    // 30-minute columns, each averaging two-minute samples centred on its
    // UTC label. Edge windows are naturally shorter. The full donor solver
    // runs at flight cadence, but needs no rewind checkpoints or GPU work.
    bool build(const Land& land,Weather w,double x,double y,
               std::function<bool()> cancelled={},std::function<void(int,const Hour&)> ready={},
               std::function<void(int,const soaring::convection::World&)> atTime={}){
        using namespace soaring;
        hours={};
        if(cancelled&&cancelled())return false;
        Disc disc(x,y,land);
        convection::World world;
        const bool daily=w.day!=Legacy&&w.day!=Single&&w.ordinal;
        if(daily||w.day==Single)world.reset(w,land);
        int next=0;
        for(int k=0;k<count;++k){
            Bin bin;
            const int utc=k*1800;
            if(cancelled&&cancelled())return false;
            // Fixed exercises have no diurnal evolution. The single thermal
            // is a short scripted encounter, displayed only at noon.
            if(w.day==Single&&utc==43200)bin.sample(land,w,world,disc,0.,0.);
            if(daily)while(next<=86400&&next<utc+900){
                const double t=next-43200.;
                while(world.tick+world.cadence()<=t){
                    if(cancelled&&cancelled())return false;
                    // Same 1,920 s survival bound as World::sync. Keep
                    // every dry eddy that could reach the next checkpoint.
                    // Charge the source stores even when skipping its path.
                    double nextStep=world.tick+world.cadence();
                    double checkpoint=3600.*std::ceil(nextStep/3600.);
                    world.advance(atTime&&nextStep+1920.>=checkpoint);
                }
                if(atTime&&next%3600==0)atTime(next/3600,world);
                bin.sample(land,fronts::at(w,t-w.epoch),world,disc,t,next?120.:0.);
                next+=120;
            }
            hours[k]=bin.finish(utc);
            if(ready)ready(k,hours[k]);
        }
        return true;
    }
};
using Hour=DayForecast::Hour;
} // namespace weatherlab
