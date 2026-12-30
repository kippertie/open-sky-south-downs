// Headless session and command regression using the production solver.
// From sky, compile with clang++ -std=c++17 -O2 -Isrc Tests/GrobSession.cpp
// src/Flight.cpp src/Land.cpp src/Weather.cpp -o /tmp/GrobSession
#include "Session.hpp"
#include <cmath>
#include <cstdio>
#include <limits>

namespace {
using grob::Command;
using grob::Pitch;
using grob::Start;
using Key=Session::KeyResult;
constexpr double tick=ReplayTape::step;
constexpr grob::Load load{178.,58.};
constexpr unsigned keyA=0,keyG=5,keyB=11,keyMore=30,keyLess=33,rightArrow=124;

Land flatLand(){
    Land land;
    land.nx=land.ny=2;
    land.cell=24000.;
    land.z.assign(4,100.f);
    land.field=[](double,double){return FieldSurface::Runway;};
    // Include the actual Lasham start coordinates as well as the local
    // airborne release. Every weather and contact probe sees the same plane.
    auto range=std::make_shared<RangeGrid>();
    range->tiles.resize(RangeGrid::tilesX*RangeGrid::tilesY);
    for(auto& tile:range->tiles)tile.fill(1000);
    range->limb.assign(RangeGrid::limbW*RangeGrid::limbH,1000);
    land.region=range;
    return land;
}
Weather still(){
    Weather w;
    w.speed=w.turbulence=w.thermal=0.;
    w.from=airdrome::lasham.heading();
    w.ordinal=172;
    w.epoch=1800.;
    return w;
}
Flight releasePose(double phase=0.){
    Flight f;
    f.x=9500.;f.y=5400.;f.z=1300.;f.hdg=.77;f.time=phase;
    f.setAxes();
    return f;
}
void airborne(Session& s,const Land& land,Start mode,double phase=0.){
    s.aircraft={true,mode,load};
    s.setup={true,still(),releasePose(phase),"Fixture release",0};
    s.reset(&land);
}
void parked(Session& s,const Land& land){
    s.aircraft.payload=load;
    auto w=still();
    Controls controls;
    s.setup={true,w,grob::runway(land,w,controls,Start::Parked,load),"Fixture runway",0};
    s.reset(&land);
}
void run(Session& s,const Land& land,double seconds){
    for(int i=0,n=int(std::lround(seconds/tick));i<n&&!s.ended;++i)s.advance(tick,land);
}
bool close(double a,double b,double epsilon=1.e-8){return std::abs(a-b)<=epsilon;}
bool sameMotion(const Flight& a,const Flight& b,double epsilon=1.e-8){
    return close(a.x,b.x,epsilon)&&close(a.y,b.y,epsilon)&&close(a.z,b.z,epsilon)
        &&close(a.ias,b.ias,epsilon)&&close(a.time,b.time,epsilon);
}
bool samePower(const Flight& a,const Flight& b,double epsilon=1.e-8){
    const auto& e=a.tourer.engine;
    const auto& u=b.tourer.engine;
    return a.isGrob()&&b.isGrob()&&close(e.rpm,u.rpm,epsilon)&&close(e.watts,u.watts,epsilon)
        &&close(e.azimuth,u.azimuth,epsilon)&&close(e.throttle,u.throttle,epsilon)
        &&close(a.tourer.load.litres,b.tourer.load.litres,epsilon)&&e.cranked==u.cranked
        &&e.selected==u.selected&&e.firing==u.firing&&e.ignition==u.ignition;
}
const char* command(Session& s,Command key){return grob::action(s.f,s.ctrl,key);}
bool live(const Session& s){
    return !s.ended&&!s.f.crashed&&!s.outside&&std::isfinite(s.f.ias+s.f.z+s.f.time);
}
struct Checks {
    int count=0,failed=0;
    void test(const char* name,const Session& s,bool passed){
        ++count;
        failed+=!passed;
        const auto& f=s.f;
        const auto& e=f.tourer.engine;
        std::printf("%-34s %s  t=%6.2f  IAS=%6.2f m/s  rpm=%4.0f  fuel=%6.3f L\n",
                    name,passed?"PASS":"FAIL",f.time,f.ias,e.rpm,f.tourer.load.litres);
        if(!passed)
            std::printf("    power %.1f W, ignition %d, firing %d, demand %.3f, pitch %s, crank %u/%u,"
                        " review %d, paused %d, branch %.3f s, drift %.8f m\n",
                        e.watts,e.ignition,e.firing,s.ctrl.piston.throttle,grob::pitchLabel(e.selected),
                        e.cranked,s.ctrl.piston.crank,s.review,s.paused,s.replayDuration(),s.driftMetres);
    }
};

void chooseAircraft(Checks& checks,const Land& land){
    Session s;
    Flight pose=releasePose();
    pose.vent=.65;pose.surfaces.brake=.20;
    pose.bank=.10;pose.setAxes();
    s.setup={true,still(),pose,"Local fixture",0};
    s.ballast=40.;s.cgShift=.02;
    s.reset(&land);s.setPaused(false);run(s,land,.25);
    const bool hadGlider=!s.f.isGrob()&&live(s)&&s.replayDuration()>.2&&s.f.ballast==40.;
    s.aircraft={true,Start::Cruise,load};
    s.reset(&land);
    const auto& f=s.f;
    auto& e=s.f.tourer.engine;
    checks.test("LAK to powered Grob",s,hadGlider&&f.isGrob()&&s.aircraft.selected
                &&f.tourer.origin==Start::Cruise&&close(f.tourer.load.mass(),850.)
                &&f.x==pose.x&&f.y==pose.y&&f.z==pose.z&&f.hdg==pose.hdg&&f.bank==pose.bank
                &&e.firing&&f.powerWatts()>18000.&&s.ctrl.piston.ignition
                &&s.ctrl.piston.pitch==Pitch::Cruise&&f.ballast==0.
                &&!f.motor.active()&&f.surfaces.gear==1.&&s.replayDuration()==0.);
    checks.test("release configuration retained",s,close(f.vent,pose.vent)
                &&s.ctrl.vent&&s.brakeSteps==2&&close(s.ctrl.brake,.20,1.e-6)
                &&close(f.surfaces.brake,.20,1.e-6)&&s.air.epoch==s.setup.weather.epoch);
    s.setPaused(false);run(s,land,.55);
    checks.test("powered airborne first flight",s,live(s)&&f.tas>38.&&e.rpm>1900.
                &&e.firing&&f.powerWatts()>12000.&&!f.tourer.gear.ground);

    s.aircraft.air=Start::Sail;
    s.reset(&land);s.setPaused(false);run(s,land,.8);
    checks.test("restart as feathered Grob",s,live(s)&&f.isGrob()&&f.tourer.origin==Start::Sail
                &&e.selected==Pitch::Feather&&e.feather>.99&&e.rpm==0.
                &&!s.ctrl.piston.ignition&&f.ias>27.&&f.ias<36.&&f.powerWatts()==0.);
}

void timedRelease(Checks& checks,const Land& land){
    Session s;
    airborne(s,land,Start::Cruise,36.);
    const auto initial=s.f;
    s.setPaused(false);run(s,land,tick);
    const bool first=close(s.f.time,36.+tick)&&s.f.ias>initial.ias*.94;
    run(s,land,1.);
    checks.test("timed airborne release",s,first&&live(s)
                &&close(s.air.epoch,still().epoch)&&s.f.ias>initial.ias*.88
                &&s.f.z>initial.z-4.&&s.f.tourer.engine.firing);
}

void startAndControls(Checks& checks,const Land& land){
    Session s;
    parked(s,land);
    const auto settled=s.f;
    const bool rangeAvailable=land.within(settled.x,settled.y);
    s.reset();
    checks.test("headless restart of runway pose",s,rangeAvailable&&s.f.isGrob()
                &&s.f.tourer.origin==Start::Parked&&s.ctrl.piston.parking
                &&sameMotion(s.f,settled)&&s.f.tourer.gear.ground&&!s.f.tourer.engine.firing);
    s.reset(&land);
    auto& f=s.f;
    auto& d=s.ctrl.piston;
    auto& e=f.tourer.engine;
    checks.test("cold runway reset",s,rangeAvailable&&f.tourer.gear.ground&&d.parking
                &&!e.firing&&e.rpm==0.&&!d.ignition&&s.aircraft.selected&&close(s.ground,100.));

    const double litres=f.tourer.load.litres;
    f.tourer.load.litres=0.;
    command(s,Command::Motor);
    const bool fuelInterlock=!d.ignition&&d.crank==0;
    f.tourer.load.litres=litres;
    e.charge=.035;
    command(s,Command::Starter);
    const bool batteryInterlock=!d.ignition&&d.crank==0;
    e.charge=1.;
    checks.test("fuel and starter interlocks",s,fuelInterlock&&batteryInterlock);

    command(s,Command::Motor);
    const bool queued=d.ignition&&d.crank>0;
    command(s,Command::Motor);
    s.setPaused(false);run(s,land,.4);
    checks.test("cancel a pending quick start",s,queued&&!d.ignition&&!e.firing
                &&!e.cranking&&e.startTime<=0.&&e.rpm<1.);

    // A single starter action arms fine pitch and catches the cold engine.
    const auto priorSerial=d.crank;
    command(s,Command::Motor);
    const bool startCommand=d.ignition&&d.pitch==Pitch::Fine&&d.crank!=priorSerial;
    run(s,land,.35);
    checks.test("K starts through cold cranking",s,startCommand&&e.cranked==d.crank
                &&e.cranking&&e.rpm>60.&&!e.firing&&e.volts<12.);
    run(s,land,5.5);
    checks.test("cold start settles at idle",s,live(s)&&e.firing&&e.rpm>550.&&e.rpm<1030.
                &&f.tourer.load.litres<litres&&f.tourer.gear.ground
                &&std::hypot(f.x-settled.x,f.y-settled.y)<.10);

    const double initialThrottle=d.throttle;
    const bool more=s.flightKeyDown(keyMore,false,false,false)==Key::Handled;
    const bool alias=s.flightKeyDown(keyA,false,false,false)==Key::Handled;
    run(s,land,.4);
    const bool rise=close(d.throttle,initialThrottle+.22);
    s.flightKeyUp(keyA);
    s.flightKeyDown(keyLess,false,false,false);
    run(s,land,.2);
    const bool opposing=close(d.throttle,initialThrottle+.22);
    s.flightKeyUp(keyMore);run(s,land,.2);s.flightKeyUp(keyLess);
    checks.test("hold throttle keys and aliases",s,more&&alias&&rise&&opposing
                &&close(d.throttle,initialThrottle+.11)&&s.ctrl.flap==0);
    command(s,Command::Full);
    s.flightKeyDown(keyMore,false,false,false);run(s,land,.12);s.flightKeyUp(keyMore);
    const bool top=d.throttle==1.;
    command(s,Command::Idle);
    s.flightKeyDown(keyLess,false,false,false);run(s,land,.12);s.flightKeyUp(keyLess);
    checks.test("throttle travel clamps at stops",s,top&&d.throttle==0.&&live(s));

    s.changeAirbrake(1);s.changeAirbrake(1);
    s.keys[keyB]=true;
    s.changeAirbrake(1);
    run(s,land,1.05);
    const bool fullSpoiler=s.brakeSteps==3&&s.ctrl.brake==1.&&f.surfaces.brake>.6;
    s.flightKeyUp(keyB);run(s,land,1.3);
    checks.test("B overrides stored airbrake",s,fullSpoiler&&close(s.ctrl.brake,.3)
                &&close(f.surfaces.brake,.3,.10)&&d.portBrake==0.&&d.starboardBrake==0.);

    const bool releaseG=s.flightKeyDown(keyG,false,true,false)==Key::Other;
    const bool toes=s.flightKeyDown(keyG,false,false,false)==Key::Handled;
    run(s,land,.55);
    const bool even=d.portBrake>.40&&close(d.portBrake,d.starboardBrake,.01);
    s.flightKeyDown(rightArrow,true,false,false);
    run(s,land,.45);
    checks.test("G and differential toe brakes",s,releaseG&&toes&&even&&s.ctrl.rudder>.8
                &&d.starboardBrake>.60&&d.portBrake<.25&&d.starboardBrake>d.portBrake+.3
                &&close(s.ctrl.brake,.3)&&std::abs(s.ctrl.stick)<.001);
    s.keys[keyB]=true;run(s,land,.10);
    s.setPaused(true);
    checks.test("pause releases momentary brakes",s,close(s.ctrl.brake,.3)&&d.portBrake==0.
                &&d.starboardBrake==0.&&!s.keys[keyG]&&!s.keys[keyB]&&!s.keys[Session::rightPedal]);
    s.setPaused(false);

    command(s,Command::Motor);
    const bool stoppedCommand=!d.ignition&&d.pitch==Pitch::Feather&&d.throttle==0.;
    run(s,land,9.);
    checks.test("K shuts down and feathers",s,stoppedCommand&&live(s)&&!e.firing&&e.feather>.99
                &&e.selected==Pitch::Feather&&e.rpm<1.&&e.watts==0.);
    const double oldRun=e.runTime;
    command(s,Command::Motor);run(s,land,6.);
    checks.test("K relights on the runway",s,live(s)&&e.firing&&e.selected==Pitch::Fine
                &&e.feather<.01&&e.rpm>550.&&e.runTime>oldRun+4.);
}

void airborneRelight(Checks& checks,const Land& land){
    Session s;
    airborne(s,land,Start::Sail);
    s.setPaused(false);run(s,land,1.);
    const bool cleanGlide=live(s)&&s.f.tourer.engine.feather>.99&&!s.f.tourer.engine.firing;
    command(s,Command::Parking);
    const bool parkedInhibited=!s.ctrl.piston.parking;
    command(s,Command::Motor);run(s,land,4.);
    checks.test("relight from a feathered glide",s,cleanGlide&&parkedInhibited&&live(s)
                &&s.f.tourer.engine.firing&&s.f.tourer.engine.selected==Pitch::Fine
                &&s.f.tourer.engine.feather<.02&&s.f.ias>23.);
    command(s,Command::Full);run(s,land,3.);
    checks.test("relight accepts airborne power",s,live(s)&&s.f.tourer.engine.firing
                &&s.f.tourer.engine.watts>30000.&&s.f.tourer.engine.rpm>1900.
                &&!s.f.tourer.gear.ground&&s.f.tourer.load.litres<load.litres);
    command(s,Command::Magneto);run(s,land,.18);
    checks.test("magneto leaves prop in climb",s,live(s)&&!s.f.tourer.engine.firing
                &&!s.ctrl.piston.ignition&&s.f.tourer.engine.selected==Pitch::Fine
                &&s.f.tourer.engine.feather<.02);
}

void replayAndBranch(Checks& checks,const Land& land){
    Session s;
    airborne(s,land,Start::Cruise);
    s.setPaused(false);
    run(s,land,.60);
    const Flight fork=s.f;
    const double forkTime=s.replayDuration(),forkThrottle=s.ctrl.piston.throttle;
    // A real, time-varying command history matters for re-flight.
    s.flightKeyDown(keyMore,false,false,false);
    run(s,land,.45);
    s.flightKeyUp(keyMore);
    command(s,Command::Less);
    run(s,land,1.15);
    const Flight oldFuture=s.f;
    const double total=s.replayDuration();
    command(s,Command::More); // Pending in the live UI, so it is absent from the last tick.
    const double liveThrottle=s.ctrl.piston.throttle;
    const bool replay=s.beginReplay(5.);
    const bool startAtOldest=s.replayPosition()==0.;
    const bool seek=s.seekReplay(forkTime);
    const bool ignoresKeys=s.flightKeyDown(keyMore,false,false,false)==Key::Other;
    const bool rejectsNaN=!s.seekReplay(std::numeric_limits<double>::quiet_NaN());
    checks.test("seek restores powered frame",s,replay&&startAtOldest&&seek&&ignoresKeys
                &&rejectsNaN&&sameMotion(s.f,fork)&&samePower(s.f,fork)
                &&s.ctrl.piston.ignition&&s.ctrl.piston.pitch==Pitch::Cruise
                &&close(s.ctrl.piston.throttle,forkThrottle));
    const bool refly=s.reFly();
    double drift=0.;
    for(int i=0;i<int(std::lround((total-forkTime)/tick));++i){
        s.advance(tick,land);
        drift=std::max(drift,s.driftMetres);
    }
    checks.test("re-fly uses recorded inputs",s,refly&&live(s)&&s.review&&s.paused
                &&drift<1.e-7&&sameMotion(s.f,oldFuture,1.e-7)&&samePower(s.f,oldFuture,1.e-7));
    const bool returned=s.returnLive();
    checks.test("return live keeps pending power",s,returned&&!s.review&&s.paused
                &&samePower(s.f,oldFuture)&&close(s.ctrl.piston.throttle,liveThrottle));

    const bool reviewAgain=s.beginReplay(total-forkTime);
    const bool takeover=s.takeOver();
    checks.test("take over while under power",s,reviewAgain&&takeover&&!s.review&&s.paused
                &&sameMotion(s.f,fork)&&samePower(s.f,fork)&&close(s.replayDuration(),forkTime)
                &&s.ctrl.piston.ignition&&s.ctrl.piston.pitch==Pitch::Cruise
                &&close(s.ctrl.piston.throttle,forkThrottle)&&s.f.powerWatts()>15000.);
    s.setPaused(false);
    command(s,Command::Idle);
    run(s,land,total-forkTime);
    checks.test("new branch replaces the future",s,live(s)&&!s.review
                &&close(s.replayDuration(),total)&&s.f.tourer.engine.firing
                &&s.f.tourer.engine.watts<oldFuture.tourer.engine.watts*.55
                &&s.f.tourer.load.litres<fork.tourer.load.litres
                &&s.f.tourer.load.litres>oldFuture.tourer.load.litres);

    s.aircraft.selected=false;
    s.setup={true,still(),releasePose(),"LAK fixture",0};
    s.reset(&land);
    checks.test("switch back to the LAK",s,!s.f.isGrob()&&!s.aircraft.selected&&!s.advanced
                &&!s.review&&s.replayDuration()==0.&&s.f.powerWatts()==0.&&!s.ctrl.piston.ignition);
    const bool noPiston=*command(s,Command::Motor)==0;
    const auto g=s.flightKeyDown(keyG,false,false,false);
    const bool flaps=s.flightKeyDown(keyMore,false,false,false)==Key::Flap&&s.ctrl.flap==1;
    const bool flapRepeat=s.flightKeyDown(keyMore,false,false,true)==Key::Handled&&s.ctrl.flap==1;
    s.setPaused(false);run(s,land,.50);
    checks.test("LAK keys retain legacy behavior",s,live(s)&&!s.f.isGrob()&&g==Key::Other
                &&noPiston&&flaps&&flapRepeat&&s.ctrl.flap==1&&s.ctrl.piston.throttle==0.
                &&s.ctrl.piston.portBrake==0.&&s.f.ias>20.);
    s.changeAirbrake(1);s.keys[keyB]=true;run(s,land,.2);
    const bool legacyFull=s.ctrl.brake==1.;
    s.flightKeyUp(keyB);run(s,land,.2);
    checks.test("LAK airbrake override still works",s,live(s)&&legacyFull&&close(s.ctrl.brake,.1)
                &&s.brakeSteps==1&&!s.f.isGrob()&&!s.f.tourer.engine.firing);
}
}

int main(){
    const Land land=flatLand();
    Checks checks;
    chooseAircraft(checks,land);
    timedRelease(checks,land);
    startAndControls(checks,land);
    airborneRelight(checks,land);
    replayAndBranch(checks,land);
    std::printf("%d/%d Grob session checks passed\n",checks.count-checks.failed,checks.count);
    return checks.failed!=0;
}
