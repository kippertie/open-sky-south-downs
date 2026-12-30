// G 109 B ground-contact regression using the production flight integrator.
// From sky, build with clang++ -std=c++17 -O2 -Isrc Tests/GrobContacts.cpp
// src/Flight.cpp src/Land.cpp src/Weather.cpp -o /tmp/GrobContacts
#include "GrobStart.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>

namespace {
constexpr double east=9500.,north=5400.,elevation=100.;
constexpr double degree=grob::rad,frame=1./120.;

struct Trace {
    unsigned wheels=0,first=0;
    bool allLoaded=false,bounced=false,finite=true;
    double loadedTime=0.,unloadedTime=0.,peakG=0.,loadSkew=0.,propClearance=100.;
    double firstContact=0.,threePointContact=0.;
    void see(const Flight& f,double dt){
        const auto& gear=f.tourer.gear;
        unsigned loaded=0;
        for(unsigned i=0;i<3;++i){
            if(gear.load[i]>3.)loaded|=1u<<i;
            finite=finite&&std::isfinite(gear.load[i])&&gear.load[i]>=0.
                         &&std::isfinite(gear.compression[i])&&gear.compression[i]>=0.;
        }
        if(!first&&loaded){first=loaded;firstContact=f.time;}
        if(!allLoaded&&loaded==7){allLoaded=true;threePointContact=f.time;}
        wheels|=loaded;
        bounced|=f.landing.bounced;
        loadedTime+=gear.ground?dt:0.;
        unloadedTime+=!gear.ground&&wheels?dt:0.;
        peakG=std::max(peakG,f.g);
        const double skew=gear.load[1]-gear.load[0];
        if(std::abs(skew)>std::abs(loadSkew))loadSkew=skew;
        propClearance=std::min(propClearance,f.tourer.propClearance);
        finite=finite&&std::isfinite(f.x+f.y+f.z+f.hdg+f.pitch+f.bank+f.tas+f.climb+f.g);
    }
};

struct Rig {
    Land land;
    Weather weather;
    Flight flight;
    Controls controls;
    grob::Load payload{178.,58.}; // Two seats and fuel at 850 kg.
    Trace trace;
    Axis origin{};
    double bearing=0.;

    explicit Rig(FieldSurface material=FieldSurface::Runway,double crossfall=0.,double grade=0.){
        // Flat terrain for airflow and a contact plane with an exact grade.
        land.nx=land.ny=2;
        land.cell=24000.;
        land.z.assign(4,float(elevation));
        land.field=[material](double,double){return material;};
        land.runwayHeight=[crossfall,grade](double x,double y,const Land&){
            return elevation+crossfall*(x-east)+grade*(y-north);
        };
        weather.speed=weather.thermal=weather.turbulence=0.;
        weather.from=airdrome::lasham.heading();
        controls.assist=0.;
    }
    void recordOrigin(){
        origin={flight.x,flight.y,flight.z};
        bearing=flight.hdg;
        trace={};
    }
    void runway(grob::Start mode){
        flight=grob::runway(land,weather,controls,mode,payload);
        recordOrigin();
    }
    void ground(grob::Start mode,double speed=0.){
        flight={};
        flight.x=east;
        flight.y=north;
        flight.hdg=0.;
        grob::config(flight,controls,mode,payload);
        controls.trim=grob::trimAt(payload,110./3.6);
        flight.surfaces.elevator=grob::neutral(controls.trim);
        flight.tourer.tab=controls.trim*.355;
        grob::rest(flight,land);
        flight.extra[1]=flight.ias=flight.tas=speed;
        recordOrigin();
    }
    void approach(double forward,double sink,std::optional<double> pitch={},double bank=0.,
                  double firstWheelClearance=.13,double side=0.){
        ground(grob::Start::Sail);
        flight.tourer.gear={};
        flight.tourer.gear.departed=true;
        flight.tourer.gear.airTime=3.;
        flight.tourer.gear.mainAir=3.;
        flight.landing={};
        if(pitch)flight.pitch=*pitch*degree;
        flight.bank=bank*degree;
        flight.setAxes();
        // Subsequent wheel order and rebound come from Flight::step.
        double nearest=100.;
        for(int i=0;i<3;++i)nearest=std::min(nearest,grob::tyreGap(flight,land,i));
        flight.z+=firstWheelClearance-nearest;
        flight.time=1.;
        flight.extra[0]=side;
        flight.extra[1]=forward;
        flight.extra[2]=flight.climb=-sink;
        flight.tas=std::hypot(std::hypot(forward,side),sink);
        flight.ias=flight.tas*std::sqrt(ship::sigma(flight.z));
        flight.alpha=flight.pitch+std::atan2(sink,forward);
        recordOrigin();
    }
    void advance(double seconds,double dt=frame){
        for(int i=0,n=int(std::lround(seconds/dt));i<n&&!flight.crashed;++i){
            flight.step(dt,controls,land,weather);
            trace.see(flight,dt);
        }
    }
    void brakes(double left,double right){
        controls.piston.portBrake=left;
        controls.piston.starboardBrake=right;
    }
    double speed()const{return std::hypot(flight.extra[0],flight.extra[1]);}
    double along()const{
        return (flight.x-origin.x)*std::sin(bearing)+(flight.y-origin.y)*std::cos(bearing);
    }
    double across()const{
        return (flight.x-origin.x)*std::cos(bearing)-(flight.y-origin.y)*std::sin(bearing);
    }
    double turn()const{return std::remainder(flight.hdg-bearing,2.*M_PI)/degree;}
    double gearLoad()const{
        const auto& l=flight.tourer.gear.load;
        return l[0]+l[1]+l[2];
    }
    bool healthy()const{
        return !flight.crashed&&flight.landing.impact==Contact::None&&trace.finite;
    }
    bool rolling()const{
        return healthy()&&flight.tourer.gear.ground&&flight.landing.rolling&&!flight.landing.stopped;
    }
    bool impact(Contact cause)const{
        return flight.crashed&&flight.landing.impact==cause&&!flight.landing.rolling&&trace.finite;
    }
};

struct Checks {
    int count=0,failed=0;
    void see(const char* name,const Rig& r,bool passed){
        ++count;
        failed+=!passed;
        const auto& f=r.flight;
        const auto& g=f.tourer.gear;
        std::printf("%-27s %s  %6.2f m %5.2f m/s  heading %+6.2f deg  "
                    "wheels %u/%u  sink %.2f  peak %.2fg  impact %d  damaged %d\n",
                    name,passed?"PASS":"FAIL",r.along(),r.speed(),r.turn(),
                    r.trace.first,r.trace.wheels,f.landing.sink,r.trace.peakG,
                    int(f.landing.impact),int(f.structure.failure));
        if(!passed)
            std::printf("    z %.3f m, bank %.2f deg, gear %.0f/%.0f/%.0f N, prop %.3f m, "
                        "tip %.3f m, rpm %.0f, phase %.3f s\n",
                        f.z,f.bank/degree,g.load[0],g.load[1],g.load[2],f.tourer.propClearance,
                        f.tourer.tipClearance,f.tourer.engine.rpm,f.time);
    }
};

void parked(Checks& checks){
    Rig flat;
    flat.runway(grob::Start::Parked);
    flat.advance(8.);
    const double supported=flat.gearLoad()/(flat.payload.mass()*grob::g);
    checks.see("parked runway start",flat,flat.rolling()&&flat.trace.allLoaded
               &&std::abs(supported-1.)<.05&&flat.speed()<.02
               &&std::hypot(flat.along(),flat.across())<.04&&std::abs(flat.turn())<.5
               &&flat.trace.propClearance>.25&&flat.flight.tourer.engine.rpm==0.);
    for(int side:{-1,1}){
        Rig wind;
        wind.weather.speed=8.;
        wind.weather.from=side*90.*degree;
        wind.ground(grob::Start::Parked);
        wind.advance(30.);
        checks.see(side<0?"parked crosswind port":"parked crosswind starboard",wind,
                   wind.rolling()&&std::abs(wind.turn())<1.5&&wind.trace.allLoaded
                   &&std::hypot(wind.along(),wind.across())<.12&&wind.speed()<.04);
        Rig slope(FieldSurface::Runway,side*.06,.07);
        slope.ground(grob::Start::Parked);
        slope.advance(8.);
        const double tilt=slope.flight.bank/degree,pitch=slope.flight.pitch/degree;
        checks.see(side<0?"parked port crossfall":"parked starboard crossfall",slope,
                   slope.rolling()&&slope.trace.allLoaded&&-side*tilt>2.&&-side*tilt<5.
                   &&pitch>8.&&pitch<12.&&slope.speed()<.03
                   &&std::hypot(slope.along(),slope.across())<.10);
    }
    Rig uphill(FieldSurface::Runway,0.,.07);
    uphill.ground(grob::Start::Parked);
    uphill.advance(2.);
    const double held=uphill.along();
    uphill.controls.piston.parking=false;
    uphill.advance(4.);
    checks.see("rollback after release",uphill,uphill.rolling()&&std::abs(held)<.10
               &&uphill.along()< -2.&&uphill.along()> -8.&&uphill.flight.extra[1]< -1.
               &&std::abs(uphill.across())<.20);
}

void startAndIdle(Checks& checks){
    Rig r;
    r.runway(grob::Start::Parked);
    auto& c=r.controls.piston;
    auto& e=r.flight.tourer.engine;
    const double initialFuel=r.flight.tourer.load.litres;
    ++c.crank;
    r.advance(.5);
    const bool magnetoInterlock=e.rpm==0.&&!e.cranking;
    c.ignition=true;
    r.advance(.5);
    const bool noLatchedCrank=e.rpm==0.&&!e.cranking;
    ++c.crank;
    r.advance(.30);
    checks.see("starter and ignition",r,r.rolling()&&magnetoInterlock&&noLatchedCrank
               &&e.cranking&&e.rpm>60.&&!e.firing&&e.volts<12.);
    r.advance(6.);
    checks.see("cold start then idle",r,r.rolling()&&e.firing&&!e.cranking
               &&e.rpm>550.&&e.rpm<950.&&e.oilBar>.85
               &&r.flight.tourer.load.litres<initialFuel&&e.runTime>4.
               &&r.speed()<.03&&std::abs(r.along())<.10);
    const double firstRun=e.runTime;
    c.ignition=false;
    r.advance(9.);
    const bool stopped=e.rpm<1.&&!e.firing&&e.runTime==firstRun;
    c.ignition=true;
    ++c.crank;
    r.advance(6.);
    checks.see("shutdown and restart",r,r.rolling()&&stopped&&e.firing&&e.rpm>550.
               &&e.runTime>firstRun+4.&&r.speed()<.03&&std::abs(r.along())<.10);

    Rig warm;
    warm.runway(grob::Start::Runway);
    const bool warmSpawn=warm.controls.piston.ignition&&!warm.controls.piston.parking
                         &&warm.flight.tourer.engine.firing;
    warm.controls.piston.parking=true;
    warm.advance(6.);
    checks.see("warm runway idle",warm,warmSpawn&&warm.rolling()
               &&warm.flight.tourer.engine.rpm>730.&&warm.flight.tourer.engine.rpm<875.
               &&warm.trace.allLoaded&&warm.speed()<.03);
}

void taxi(Checks& checks){
    Rig straight;
    straight.ground(grob::Start::Runway);
    straight.controls.piston.throttle=.26;
    straight.controls.pull=.25;
    straight.advance(8.);
    checks.see("straight powered taxi",straight,straight.rolling()
               &&straight.along()>4.&&straight.speed()>1.3&&straight.speed()<4.
               &&std::abs(straight.across())<.45&&std::abs(straight.turn())<4.
               &&straight.trace.unloadedTime<.06&&straight.trace.allLoaded);
    for(int side:{-1,1}){
        Rig steer;
        steer.ground(grob::Start::Runway,3.);
        steer.controls.piston.throttle=.13;
        steer.controls.pull=.25;
        steer.controls.rudder=.35*side;
        steer.advance(3.);
        const double change=side*steer.turn();
        checks.see(side<0?"taxi steers port":"taxi steers starboard",steer,steer.rolling()
                   &&change>11.&&change<38.&&side*steer.across()>.55
                   &&steer.speed()>2.1&&steer.speed()<4.
                   &&steer.flight.tourer.gear.steer*side<-.14&&steer.trace.unloadedTime<.05);
        steer.controls.rudder=0.;
        steer.advance(1.25);
        checks.see(side<0?"port pedals released":"starboard pedals released",steer,steer.rolling()
                   &&std::abs(steer.flight.tourer.gear.steer)<.015
                   &&std::abs(steer.flight.yawRate)<.055);
    }
    Rig uneven(FieldSurface::Grass);
    uneven.land.runwayHeight=[](double,double y,const Land&){
        return elevation+.031*std::sin(.83*(y-north));
    };
    uneven.ground(grob::Start::Runway,5.);
    uneven.controls.piston.throttle=.33;
    uneven.controls.pull=.22;
    uneven.advance(6.);
    checks.see("taxi across grass undulations",uneven,uneven.rolling()&&uneven.trace.allLoaded
               &&uneven.along()>21.&&uneven.speed()<7.5&&uneven.trace.unloadedTime<.3
               &&uneven.trace.propClearance>.28&&std::abs(uneven.turn())<5.);
    for(int side:{-1,1}){
        Rig lateral;
        lateral.ground(grob::Start::Parked,4.);
        lateral.controls.piston.parking=false;
        lateral.flight.extra[0]=side*1.2;
        lateral.advance(1.50);
        checks.see(side<0?"port drift tyre load":"starboard drift tyre load",lateral,
                   lateral.rolling()&&side*lateral.across()>.05&&side*lateral.across()<.75
                   &&std::abs(lateral.flight.extra[0])<.35
                   &&side*lateral.trace.loadSkew>200.&&lateral.trace.allLoaded);
    }
}
void toeBrakes(Checks& checks){
    Rig coast,stop;
    for(Rig* r:{&coast,&stop}){
        r->ground(grob::Start::Parked,7.);
        r->controls.piston.parking=false;
        r->controls.pull=.35;
    }
    stop.brakes(.45,.45);
    coast.advance(2.5);
    stop.advance(2.5);
    checks.see("symmetric toe brakes",stop,coast.rolling()&&stop.rolling()
               &&coast.speed()>5.5&&stop.speed()<.7&&stop.along()>4.
               &&coast.along()-stop.along()>4.&&std::abs(stop.turn())<1.8
               &&stop.trace.propClearance>.25);
    for(int side:{-1,1}){
        Rig r;
        r.ground(grob::Start::Parked,5.);
        r.controls.piston.parking=false;
        r.controls.pull=.35;
        r.brakes(side<0?.54:0.,side>0?.54:0.);
        r.advance(2.);
        const auto& g=r.flight.tourer.gear;
        const int braked=side<0?0:1,other=1-braked;
        checks.see(side<0?"port toe brake turns":"starboard toe brake turns",r,r.rolling()
                   &&side*r.turn()>4.&&side*r.turn()<18.&&side*r.across()>.09
                   &&r.speed()<3.4&&g.toe[braked]>.5&&g.toe[other]<.01);
    }
}

void landings(Checks& checks){
    for(FieldSurface surface:{FieldSurface::Runway,FieldSurface::Grass}){
        const bool grass=surface==FieldSurface::Grass;
        Rig r(surface);
        r.approach(20.,.75);
        r.advance(1.25);
        const double firstRoll=r.flight.landing.distance;
        const bool landed=r.rolling()&&r.trace.allLoaded&&r.trace.wheels==7
                          &&r.trace.threePointContact-r.trace.firstContact<.20
                          &&r.flight.landing.surface==surface&&r.flight.landing.sink>.35
                          &&r.flight.landing.sink<2.15&&r.trace.propClearance>.30
                          &&r.trace.peakG<5.5&&firstRoll>8.&&firstRoll<36.;
        checks.see(grass?"three-point on grass":"three-point on runway",r,landed);
        r.controls.brake=.52;
        r.controls.pull=.34;
        r.brakes(.27,.27);
        r.advance(16.);
        checks.see(grass?"grass roll to a stop":"runway roll to a stop",r,landed&&r.rolling()
                   &&r.flight.landing.distance>firstRoll+65.&&r.flight.landing.distance<245.
                   &&r.speed()<1.25&&std::abs(r.across())<.80&&std::abs(r.turn())<3.
                   &&r.trace.propClearance>.27);
        if(!grass){
            auto& c=r.controls;
            const double stoppedAt=r.along();
            c.piston.parking=true;
            c.piston.pitch=grob::Pitch::Fine;
            c.piston.ignition=true;
            c.brake=0.;
            r.brakes(0.,0.);
            r.advance(2.);
            ++c.piston.crank;
            r.advance(6.);
            const bool restarted=r.flight.tourer.engine.firing;
            c.piston.parking=false;
            c.piston.throttle=.26;
            r.advance(8.);
            checks.see("taxi after a safe landing",r,restarted&&r.rolling()
                       &&r.along()-stoppedAt>3.&&r.speed()>1.&&r.speed()<4.
                       &&std::abs(r.turn())<5.);
        }
    }
    for(double slope:{-.05,.05}){
        Rig r(FieldSurface::Runway,0.,slope);
        // A normal descent towards the runway can climb in world coordinates.
        r.approach(20.,.75-20.*slope);
        r.advance(1.4);
        checks.see(slope<0.?"downhill three-point":"uphill three-point",r,r.rolling()
                   &&r.trace.allLoaded&&r.trace.threePointContact-r.trace.firstContact<.22
                   &&r.flight.landing.sink>.30&&r.flight.landing.sink<2.1
                   &&r.trace.propClearance>.26);
    }
    Rig rebound;
    rebound.approach(24.,1.8,1.);
    rebound.advance(2.5);
    checks.see("recoverable main bounce",rebound,rebound.rolling()
               &&rebound.trace.first!=4&&rebound.trace.bounced
               &&rebound.trace.unloadedTime>.08&&rebound.trace.unloadedTime<1.4
               &&rebound.trace.loadedTime>1.1&&rebound.flight.landing.sink>1.3
               &&rebound.flight.landing.sink<2.7&&rebound.trace.propClearance>.12);

    Rig rough(FieldSurface::Rough);
    rough.approach(24.,2.1,1.);
    rough.advance(.7);
    checks.see("rough ground sink limit",rough,rough.impact(Contact::Hard)
               &&rough.trace.wheels==0&&rough.flight.tourer.propClearance>.10);

    Rig main;
    main.approach(24.,3.30,1.);
    main.advance(.7);
    checks.see("hard main-first arrival",main,main.impact(Contact::Hard)&&main.trace.wheels==0
               &&main.flight.landing.hitSide==0&&main.flight.tourer.propClearance>.10);
    Rig tail;
    tail.approach(24.,3.30,7.);
    tail.advance(.7);
    checks.see("hard tail-first arrival",tail,tail.impact(Contact::Hard)&&tail.trace.first==4
               &&tail.trace.wheels==4&&tail.flight.landing.hitSide==0);
    for(int side:{-1,1}){
        Rig lateral;
        lateral.approach(22.5,.9,5.,0.,.13,side*10.);
        lateral.advance(.7);
        checks.see(side<0?"hard slip to port":"hard slip to starboard",lateral,
                   lateral.impact(Contact::Hard)&&lateral.flight.tourer.propClearance>.10);
    }
}

void strikesAndClearance(Checks& checks){
    for(int side:{-1,1}){
        Rig wing;
        wing.approach(26.,.7,4.,20.*side,1.10);
        wing.advance(.12);
        checks.see(side<0?"port wing terrain strike":"starboard wing strike",wing,
                   wing.impact(Contact::Terrain)&&wing.trace.wheels==0
                   &&wing.flight.landing.tip==side&&wing.flight.landing.hitSide==side
                   &&wing.flight.tourer.tipClearance<0.&&wing.flight.tourer.propClearance>.50);
    }
    Rig parked;
    parked.approach(23.,.8,-15.,0.,.065);
    auto& shaft=parked.flight.tourer.engine;
    shaft.azimuth=0.;
    const double gap=grob::propGap(parked.flight,parked.land);
    shaft.azimuth=M_PI*.5;
    const double upright=grob::propGap(parked.flight,parked.land);
    shaft.azimuth=2.4;
    const double through=grob::propGap(parked.flight,parked.land,1.8);
    shaft.azimuth=0.;
    parked.advance(.0083);
    checks.see("horizontal feather clearance",parked,parked.healthy()&&gap>.35&&
               parked.flight.tourer.propClearance>.35&&upright<0.);
    checks.see("between-step blade strike",parked,through<0.&&std::abs(through-upright)<1.e-9);

    Rig prop;
    prop.approach(23.,.8,-15.,0.,.065);
    prop.advance(.12);
    checks.see("propeller terrain strike",prop,prop.impact(Contact::Terrain)
               &&prop.trace.wheels==0&&prop.flight.landing.tip==0
               &&prop.flight.tourer.propClearance<0.);

    constexpr std::array<FieldSurface,3> surfaces={FieldSurface::Water,FieldSurface::Wood,FieldSurface::Built};
    constexpr std::array<const char*,3> names={"water touchdown","wood touchdown","built surface touchdown"};
    for(size_t i=0;i<surfaces.size();++i){
        Rig r(surfaces[i]);
        r.approach(22.,.90,5.);
        r.advance(.65);
        checks.see(names[i],r,r.impact(Contact::Surface)&&r.trace.wheels==0
                   &&r.flight.tourer.propClearance>.20);
    }
    Rig grade(FieldSurface::Runway,0.,.24);
    grade.approach(21.,.8);
    grade.advance(.8);
    checks.see("over-steep runway",grade,grade.impact(Contact::Surface)&&grade.trace.wheels==0);
    Rig flyby(FieldSurface::Water);
    flyby.approach(28.,0.,4.,8.,2.90);
    flyby.advance(.60);
    checks.see("clear low pass over water",flyby,flyby.healthy()&&flyby.trace.wheels==0
               &&!flyby.flight.tourer.gear.ground&&!flyby.flight.landing.rolling
               &&flyby.flight.tourer.tipClearance>.5&&flyby.flight.tourer.propClearance>.5
               &&flyby.flight.tourer.tipClearance<flyby.flight.tourer.wingClearance-.15);

    Rig airborne(FieldSurface::Water);
    airborne.flight.x=east;
    airborne.flight.y=north;
    airborne.flight.z=elevation+33.;
    airborne.flight.hdg=.10;
    grob::airborne(airborne.flight,airborne.controls,grob::Start::Sail,airborne.payload);
    airborne.recordOrigin();
    airborne.advance(1.2);
    checks.see("airborne start stays clear",airborne,airborne.healthy()&&airborne.trace.wheels==0
               &&!airborne.flight.tourer.gear.ground&&airborne.along()>23.
               &&airborne.flight.tourer.gear.airTime>1.);
}
void frameRate(Checks& checks){
    Rig slow,fast;
    for(Rig* r:{&slow,&fast}){
        r->ground(grob::Start::Runway,4.5);
        r->controls.piston.throttle=.19;
        r->controls.rudder=.28;
        r->brakes(.13,.21);
    }
    slow.advance(2.,1./60.);
    fast.advance(2.,1./240.);
    checks.see("240 Hz substep invariance",slow,slow.rolling()&&fast.rolling()
               &&std::abs(slow.flight.time-fast.flight.time)<1.e-9
               &&std::abs(slow.along()-fast.along())<1.e-7
               &&std::abs(slow.across()-fast.across())<1.e-7
               &&std::abs(slow.turn()-fast.turn())<1.e-6
               &&std::abs(slow.gearLoad()-fast.gearLoad())<1.e-4
               &&std::abs(slow.flight.tourer.engine.rpm-fast.flight.tourer.engine.rpm)<1.e-5);
}
}

int main(){
    Checks checks;
    parked(checks);
    startAndIdle(checks);
    taxi(checks);
    toeBrakes(checks);
    landings(checks);
    strikesAndClearance(checks);
    frameRate(checks);
    std::printf("%d/%d contact checks passed\n",checks.count-checks.failed,checks.count);
    return checks.failed!=0;
}
