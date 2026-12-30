#pragma once
// Opt-in weather diagnostics. This layer sees model truth. It is never
// supplied to the flight controller, trace estimator or cockpit computer.
#include "Session.hpp"
#include "GlideComputer.hpp"
#include <optional>
#include <unordered_map>

namespace liftguide {
constexpr double range=5000, minimum=.35;
struct Cue {
    soaring::ThermalCore p{};
    double distance=0, angle=0; // metres, clockwise radians from the nose
    double climb=0; // estimated NET rate in a centred 33 degree turn
};
struct Circle {
    double radius,period,sink;
    explicit Circle(const Flight& f){
        using namespace instrument;
        const double bank=33.*ship::rad,load=1./std::cos(bank);
        if(f.isGrob()){
            // The coordinated turn loads the wing by more than aircraft
            // weight. Its altitude cost still divides by aircraft weight.
            const grobPolar::Condition polar(f.tourer.load.mass()*load,f.z,f.wetness);
            const double reference=grobPolar::minimumSinkEas;
            const double tas=reference*polar.tasScale;
            radius=tas*tas/(9.80665*std::tan(bank));
            period=2.*M_PI*radius/tas;
            sink=polar.sink(reference)*load;
            return;
        }
        // Same reference speed and bank as the independent climbing rig.
        // Scale EAS for ballast. Keep bank loading distinct from water.
        constexpr double speed=27.469;
        double mass=std::sqrt(1.+std::clamp(f.ballast,0.,polar::fullWater)/ship::dryMass);
        double water=(mass-1.)/(std::sqrt(1.+polar::fullWater/ship::dryMass)-1.);
        double scale=1./std::sqrt(ship::sigma(f.z));
        double tas=speed*mass*scale;
        radius=tas*tas/(9.80665*std::tan(bank));
        period=2.*M_PI*radius/tas;
        double normal=speed/std::sqrt(load);
        auto polarRate=polar::interpolate(normal-polar::firstEas,water);
        sink=polarRate.sink*std::pow(load,1.5)*scale*std::sqrt(ship::sigma(polar::referenceAltitude));
        sink+=.5*1.225*ship::area*ship::wetProfileCd*std::clamp(f.wetness,0.,1.)*
              speed*speed*tas/(ship::dryMass*9.80665);
    }
};
inline double remainingFactor(double left,double seconds){
    // The final parcel still has a smooth dying tail. Estimate the mean
    // over a turn at the present height. Do not promise future growth.
    if(left>=68.+seconds||!std::isfinite(left))return 1.;
    auto feed=[](double r){return fronts::fade((r+39.)/107.);};
    double total=0.;
    for(double f:{.125,.375,.625,.875})total+=feed(left-seconds*f);
    return .25*total/std::max(1.e-8,feed(left));
}
// A displayed intercept for a moderate coordinated turn, never a control
// input. Keep the radar dot on the actual column. The tangent includes roll-in
// and the small wind difference between a fed column and a drifting aircraft.
inline double intercept(const Cue& c,const Flight& f,const Weather& w){
    double speed=std::clamp(f.tas,18.,58.),a=c.angle;
    if(std::abs(a)>2.2||c.distance<c.p.radius*.85)return a;
    double turn=a<0?-1.:1.;
    double r=speed*speed/(9.80665*.54);
    double drift=w.speed*(w.day==soaring::Legacy?.42:c.p.remaining>0.?.12:0.)*c.distance/speed;
    double east=c.p.x-f.x+drift*std::sin(w.from),north=c.p.y-f.y+drift*std::cos(w.from);
    double dx=turn*(east*std::cos(f.hdg)-north*std::sin(f.hdg))-r;
    double dy=east*std::sin(f.hdg)+north*std::cos(f.hdg);
    dy-=speed*1.48*std::clamp(1.-turn*f.bank/.50,0.,1.65);
    double dist=std::hypot(dx,dy);
    if(dist<=r+1.)return a;
    double theta=turn*(std::atan2(dx,dy)+std::asin(r/dist));
    return a+std::clamp(std::remainder(theta-a,2.*M_PI),-.48,.48);
}
// Section samples are in world metres. Only the lift guide requests these,
// once per weather sample, never once per display pixel or graphics frame.
struct Tube {
    static constexpr size_t count=19;
    uint32_t id;
    std::array<soaring::ThermalCore,count> slices{};
};
struct Projection { double x=0,y=0,span=0;bool visible=false; };
inline Projection project(const Cue& c,const ViewCam& camera,double width,double height){
    auto dot=[&](Vec3 v){return (c.p.x-camera.eye.x)*v.x+(c.p.y-camera.eye.y)*v.y+(c.p.z-camera.eye.z)*v.z;};
    double depth=dot(camera.front);
    if(depth<3.||camera.tanH<=0.||width<=0.||height<=0.)return {};
    double f=.5*width/(depth*camera.tanH);
    double x=width*.5+f*dot(camera.right), y=height*.5+f*dot(camera.up);
    return {x,y,f*c.p.radius,x>16&&y>30&&x<width-16&&y<height-22};
}
struct Guide {
    bool enabled=false,cycle=false;
    std::optional<uint32_t> pin,autoId;
    std::vector<soaring::ThermalCore> cores;
    std::vector<Cue> cues,candidates;
    std::vector<Tube> tubes;
    struct Reading {double time,air,radius;};
    std::unordered_map<uint32_t,Reading> turns;
    double turnRadius=0.;
    double sectionTime=-1.;
    uint32_t lastTarget=0;
    double sampled=-1,previous=-1;
    double X=0,Y=0,Z=0,heading=0;
    size_t target=0;
    void toggle(){
        enabled=!enabled;cycle=false;clear();
    }
    void clear(){
        sampled=previous=-1;target=0;tubes.clear();turns.clear();sectionTime=-1.;pin.reset();autoId.reset();cues.clear();cores.clear();
    }
    void next(){if(!enabled)toggle();else cycle=true;}
    void update(const Session& s,const Land& land,const ViewCam* view=nullptr){
        if(!enabled)return;
        const auto& f=s.f;
        if(f.time<previous||f.time-previous>.51||std::hypot(f.x-X,f.y-Y)>100.)clear();
        previous=f.time;
        if(f.time-sampled>=.1-1e-6||cycle||std::abs(Z-f.z)>4.){
            soaring::thermalCores(land,s.air,f.time,f.z,f.x,f.y,range,cores);
            sampled=f.time;X=f.x;Y=f.y;Z=f.z;
            for(auto i=turns.begin();i!=turns.end();){
                if(sampled-i->second.time>3.2)i=turns.erase(i);else ++i;
            }
        }
        heading=f.hdg;
        cues.clear();
        candidates.clear();
        candidates.reserve(cores.size());
        Circle turn(f);turnRadius=turn.radius;
        for(const auto& p:cores){
            if(!std::isfinite(p.lift)||p.lift<minimum)continue;
            double dx=p.x-f.x,dy=p.y-f.y,d=std::hypot(dx,dy);
            if(d>range||p.z<land.height(p.x,p.y))continue;
            // Cache only the air reading. Keep the working column live.
            // Distant cells move every update, but their 12-point mean
            // can refresh less often than a thermal within a turn or two.
            auto it=turns.find(p.id);
            bool priority=d<540.||(autoId&&p.id==*autoId)||(pin&&p.id==*pin);
            double cadence=priority?.24:(d<1450.?.437:.95)+fronts::pick(p.id,21)*(d<1450.?.37:1.13);
            if(it==turns.end()||sampled-it->second.time>cadence||std::abs(it->second.radius-turn.radius)>6.){
                double air=soaring::ringLift(land,s.air,sampled,p,turn.radius);
                it=turns.insert_or_assign(p.id,Reading{sampled,air,turn.radius}).first;
            }
            double net=it->second.air*remainingFactor(p.remaining,turn.period)-turn.sink;
            candidates.push_back({p,d,std::remainder(std::atan2(dx,dy)-f.hdg,2.*M_PI),net});
        }
        // Rank actual columns, not a blended centroid. Keep separate
        // opportunities near the glider when only one of them will
        // support a good turn. Group more tightly spaced distant dots.
        auto merit=[&](const Cue& c){
            const auto& p=c.p;
            if(pin&&*pin==p.id)return -1.e5;
            double travel=std::max(0.,c.distance-turn.radius)/std::clamp(f.tas,22.,46.);
            double life=std::clamp((travel+turn.period-p.remaining)*29.,0.,3300.);
            // Keep a working climb while the nose swings past the horizon.
            // Release the preference as it fades or we leave its footprint.
            double close=1.-fronts::fade((c.distance-1.28*p.radius)/210.);
            double alive=fronts::fade((c.climb+.06)/.36);
            // When the overlay is switched on in a working turn, acquire
            // the local core immediately, even if a stronger climb is
            // visible on the nose a kilometre away.
            double onTurn=1.-fronts::fade((c.distance-.78*p.radius)/(.46*p.radius+1.));
            double hold=alive*(925.*onTurn+((autoId&&*autoId==p.id)?270.+1450.*close:0.));
            double heading=std::abs(c.angle);
            // Don't jump to a weak plume under a wing during the
            // straight part of a good intercept. Relinquish a fading
            // target or one the pilot is deliberately steering away from.
            if(autoId&&*autoId==p.id){
                double inbound=(1.-fronts::fade((heading-.29)/.59))*
                               (1.-fronts::fade((c.distance-1220.)/700.));
                hold+=inbound*fronts::fade((c.climb-.24)/.34)*
                      fronts::fade((p.remaining-travel-10.)/turn.period)*1220.;
            }
            // A useful column ahead should beat an equally productive
            // one behind the wing, except when already circling it.
            double turnCost=(heading*335.+780.*fronts::fade((heading-1.22)/.94))*(1.-close);
            return c.distance+life+turnCost+1550.*std::max(0.,.61-c.climb)
                  -720.*std::min(2.25,c.climb)-hold;
        };
        std::stable_sort(candidates.begin(),candidates.end(),[&](const Cue& a,const Cue& b){
            return merit(a)<merit(b);
        });
        for(const auto& c:candidates){
            bool used=std::any_of(cues.begin(),cues.end(),[&](const Cue& b){
                double u=c.p.x-b.p.x,v=c.p.y-b.p.y;
                double spacing=std::clamp(.412*std::min(c.distance,b.distance),360.,750.);
                return u*u+v*v<spacing*spacing;
            });
            if(!used)cues.push_back(c);
        }
        if(cues.empty())autoId.reset();
        if(cues.empty()||!pin||cues[0].p.id!=*pin)pin.reset();
        target=0;
        if(cycle&&cues.size()>1){
            // Cycle in a stable order, even as distances and rankings change.
            uint32_t from=cues.front().p.id;
            uint32_t delta=UINT32_MAX;
            for(size_t i=1;i<cues.size();i++){
                uint32_t distance=cues[i].p.id-from;
                if(distance<=delta){target=i;delta=distance;}
            }
            pin=cues[target].p.id;
        }
        if(!cues.empty())autoId=cues[target].p.id;
        if(sectionTime!=sampled||cycle||(!cues.empty()&&lastTarget!=cues[target].p.id)){
            sectionTime=sampled;tubes.clear();
            if(!cues.empty())lastTarget=cues[target].p.id;
            std::array<double,Tube::count> levels;
            for(int i=0;i<int(levels.size());++i)levels[i]=Z+(i-9)*72.;
            // The display draws at most eight columns. Keep a guard
            // band for head movement, bank, shear and partially clipped
            // tubes. The scope and ranking retain the entire 5 km scan.
            size_t limit=view?16:56;
            for(size_t n=0;n<cues.size()&&tubes.size()<limit;n++){
                auto& cue=cues[n==0?target:n<=target?n-1:n];
                if(n&&view){
                    const auto& c=cue.p;
                    double dx=c.x-view->eye.x,dy=c.y-view->eye.y,dz=c.z-view->eye.z;
                    auto project=[&](Vec3 v){return dx*v.x+dy*v.y+dz*v.z;};
                    double front=project(view->front),side=std::abs(project(view->right));
                    double extra=2.*c.radius+225.;
                    if(front+extra+650.*std::abs(view->front.z)<0.)continue;
                    if(side-extra-650.*std::abs(view->right.z)>std::max(1.,front)*(view->tanH+.28f))continue;
                }
                Tube t{cue.p.id};
                if(soaring::thermalColumn(land,s.air,sampled,cue.p,levels.data(),levels.size(),t.slices.data())>=2)
                    tubes.push_back(t);
            }
        }
        cycle=false;
    }
};
}
