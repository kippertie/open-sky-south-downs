#pragma once
#include "TowStart.hpp"
#include "Soaring.hpp"
// The Robin is a banked point-mass aircraft with longitudinal power,
// rotation, wheel friction, a tug pilot and an aft tow eye. The sailplane
// uses the normal spanwise solver once its main wheel unloads. No position
// or velocity constraint ties the aircraft together.
namespace towing {
using aero::sat;
using aero::smooth;
using aero::relax;
using aero::gravity;
inline double wrap(double a){return std::remainder(a,2.*M_PI);}
inline Axis position(const Flight& f){return {f.x,f.y,f.z};}
inline Axis groundSpeed(const Flight& f){return {f.extra[0],f.extra[1],f.extra[2]};}
inline double horizontal(Axis a){return std::hypot(a.x,a.y);}
#include "TrailingLine.hpp"
inline void disconnect(Flight& f,End why){
    State& t=f.tow;if(!t.engaged())return;
    unload(f);
    t.clearTurn=t.bank<-.08?-1:1; // continue a turn or break right in the straight case
    t.end=why;t.detached=f.time;t.tension=0.;t.extension=0.;t.lastEnd=hook(f);
    if(t.onWheel){
        t.onWheel=false;
        f.landing.rolling=true;f.landing.speed=horizontal(groundSpeed(f));f.landing.surface=FieldSurface::Runway;
        f.landing.distance=0.;
    }
}
#include "TowCloud.hpp"
inline void choose(Flight& f,const Land& land,const Weather& w,Axis wind){
    auto& t=f.tow;
    double height=t.tug.z-t.field;
    if(!t.engaged()||t.tugGround||height<90||t.signal>=0)return;
    if(t.destination==Downs){
        if(t.tug.y<t.aim.y&&height>645.)t.signal=f.time;
        else if((height<=645.&&horizontal(t.aim-t.tug)<160.&&t.lowered>3.)||f.time>828.){
            t.shortTow=true;t.signal=f.time;
        }
        return;
    }
    if(height<195.)return;
    // Sample at flight rate when the two aircraft enter the same updraught.
    // The slower column survey alone can skip a good core on a quick pass.
    if(height>std::max(228.,std::min(500.,t.heightLimit()-32.))&&
       t.liftTime>.72&&f.airLift>1.19&&wind.z>1.09){
        t.found=true;t.signal=f.time;
        t.shortTow=height<500.;
        return;
    }
    if(f.time<t.checkAfter)return;
    t.checkAfter=f.time+2.;
    std::vector<soaring::ThermalCore> cores;
    // The tug looks for a living column near Lasham. Work only at the
    // current meteorological time. Forecast drift over the remaining climb
    // instead of stepping or re-seeding the player's atmospheric solver.
    double target=t.field+std::min(std::clamp(height+34.,562.,775.),
                                   std::max(235.,t.heightLimit()-20.));
    soaring::thermalCores(land,w,f.time,target,-34220.,35580.,5250.,cores);
    double best=-1.e20;Axis choice{};uint32_t id=0;
    double rise=std::max(0.,target-t.tug.z)/3.25;
    Axis heading=forward(t.heading);
    for(auto& c:cores){
        if(c.lift<.82||c.radius<35.||c.remaining<18.)continue;
        Axis p{c.x,c.y,target};
        double dist=horizontal(p-t.tug);
        double turn=std::abs(wrap(std::atan2(c.x-t.tug.x,c.y-t.tug.y)-t.heading));
        double reach=std::max(rise,dist/34.+turn*7.);
        if(c.remaining<reach+11.||reach>165.)continue;
        // In strong winds allow a little more downwind travel during
        // the intercept. A full wind drift tends to lead the feeding
        // column. Only the local tug changes course.
        double drift=.69+(.75-.69)*std::clamp((w.speed-9.)*.5,0.,1.);
        p.x+=drift*wind.x*reach;p.y+=drift*wind.y*reach;
        if(!land.within(p.x,p.y)||p.x< -40600.||p.y>43000.)continue;
        double ahead=(p-t.tug).dot(heading);
        double error=std::abs(reach-rise)+.024*std::max(0.,rise*34.-dist);
        double score=.88*std::min(c.lift,4.5)+.007*std::min(c.radius,250.)
           -.042*error-.011*reach-.30*turn-.0004*std::max(0.,-ahead);
        if(t.found&&t.target==c.id)score+=2.5;
        if(score>best){best=score;choice=p;id=c.id;}
    }
    if(best>-1.e18){
        t.found=true;t.target=id;t.aim=choice;
    }else if(!t.found||height<465.){
        t.found=false;t.aim={-34220.,35580.,t.field+610.};
    }
    // The decision is based on the glider's sampled lift, not the tug's.
    if(height>500.&&t.liftTime>.64&&(f.airLift>1.15|| (t.found&&horizontal(t.aim-position(f))<140.&&f.airLift>.68))){
        t.found=true;t.signal=f.time;
    }
    if(t.signal<0.&&((height>620.&&!t.found)||height>808.||f.time>310.)){
        t.found=false;t.signal=f.time;
    }
}
inline double routeBank(const Flight& f,Axis wind,double speed,const Weather& w){
    auto& t=f.tow;
    if(!t.engaged()){
        double age=f.time-t.detached;
        double clear=t.clearTurn*.332*smooth(.86,3.1,age);
        // Clear the sailplane first, then start home. Approach the return
        // leg on a tangent so that a nearby release doesn't send the Robin
        // back through the same thermal.
        if(age<11.)return clear;
        Axis home=t.launch-t.tug;
        double distance=horizontal(home),offset=std::asin(std::min(1.,1430./std::max(1.,distance)));
        double course=std::atan2(home.x,home.y)-t.clearTurn*(offset+.78*sat(1.-distance/1430.));
        course-=std::asin(std::clamp(wind.dot(right(course))/std::max(20.,speed),-.55,.55));
        double returning=std::clamp(.69*wrap(course-t.heading),-.4,.4);
        return clear+smooth(11.,18.,age)*(returning-clear);
    }
    if(t.tug.z-t.field<72.)return 0.;
    // A local launch first climbs out, rather than immediately doing a
    // tight half orbit back over the strip. Vary the initial sector across
    // days. The 09 departures in the sample usually bent north, while
    // many 27 tows flew almost straight for their first two kilometres.
    uint32_t day=fronts::key(w.ordinal,t.runway,w.seed);
    bool east=t.runway==9;
    double spread=fronts::pick(day,439);
    double sense=fronts::pick(day,715)<(east?.78:.46)?-1.:1.;
    Axis to=t.aim-t.tug;
    double target=std::atan2(to.x,to.y);
    if(t.destination==Local&&(!t.found||t.aim.z-t.tug.z>horizontal(to)*.103+72.)){
        // A climbing racetrack around the selected column. Enter it on a
        // tangent, then roll out to cross the actual rising air at height.
        double bearing=std::atan2(to.x,to.y);
        double radius=570.+std::min(350.,std::max(0.,t.aim.z-t.tug.z));
        double pass=std::asin(std::clamp(radius/std::max(horizontal(to),radius),0.,1.));
        target=bearing-sense*(pass+.63*sat(1.-horizontal(to)/radius));
    }
    target-=std::asin(std::clamp(wind.dot(right(target))/std::max(20.,speed),-.55,.55));
    double command=wrap(target-t.heading);
    // Keep turns moderate, allowing for the eye and the glider cutting
    // inside the flight path of the Robin in a turn.
    double bank=std::clamp(.69*command,-.34,.34);
    if(t.destination==Local&&t.signal<0.){
        double gain=t.tug.z-t.field;
        double arc=east?.93+1.35*spread:.13+1.22*spread;
        double limit=east?.151+.086*spread:.055+.066*spread;
        double course=t.bearing+sense*arc;
        course-=std::asin(std::clamp(wind.dot(right(course))/std::max(20.,speed),-.5,.5));
        double leave=std::clamp(.31*wrap(course-t.heading),-limit,limit);
        // Hand the turn over to the column search gradually. Begin the
        // search sooner if the lower layer is closing the climb window.
        double over=std::max(smooth(197.,299.,gain),smooth(82.,102.,f.time-t.start));
        over=std::max(over,smooth(t.heightLimit()-218.,t.heightLimit()-76.,gain));
        bank=leave+(bank-leave)*over;
    }
    if(t.signal>=0.){
        bank*=1.-smooth(0.,4.,f.time-t.signal);
        // The emergency wing rock is reserved for the wave-off. A
        // routine invitation to release over lift is just an on-screen cue.
        double time=f.time-t.signal-15.;
        if(time>0.)bank=.207*std::sin(2.57*time);
    }
    return bank*smooth(72.,119.,t.tug.z-t.field);
}
#include "TugReturn.hpp"
inline void tug(Flight& f,const Land& land,const Weather& w,Axis pull,double dt){
    State& t=f.tow;
    if(!t.engaged()&&recovery::advance(f,land,w,dt))return;
    auto sample=w.sample(land,t.tug.x,t.tug.y,t.tug.z,f.time);
    Axis wind{sample.x,sample.y,sample.z};
    double density=ship::sigma(t.tug.z),sigma=std::sqrt(density);
    Axis u=t.velocity-wind;
    double v=std::max(1.,u.length()),ias=v*sigma;
    checkRoute(f,land,w,wind,dt);
    choose(f,land,w,wind);
    bool tied=t.engaged();
    double demand=tied?smooth(t.start,t.start+1.05,f.time):0.;
    if(!t.rolling&&tied)demand=.13*smooth(1.4,2.2,f.time);
    double target=towSpeed(f.ballast);
    // When the glider starts running in on the Robin, allow a few extra
    // knots and stop lowering the nose quite so quickly. A glider flying
    // in a strong updraught outruns a tug levelling at fixed IAS. Use
    // the sag and closing rate, so the rope comes taut progressively.
    double ease=0.;
    if(tied&&!t.tugGround&&t.range<rope+.008&&t.tug.z>t.field+60.){
        double closing=(groundSpeed(f)-t.velocity).dot(forward(t.heading));
        ease=sat((rope-t.range)*.63+closing*1.12)*smooth(50.,145.,145.-t.tension);
        target+=2.8*ease;
    }
    double near=t.tug.z-t.field;
    double heightLimit=t.heightLimit();
    double cruise=smooth(heightLimit-96.,heightLimit+12.,near);
    if(!t.tugGround){
        if(tied){
            // In rising air below a cloud or while levelling, pitch alone
            // cannot hold speed and prevent a climb. Reduce engine power
            // before the nose lowers, then restore it as the air clears.
            bool limited=heightLimit<t.planned()-1.;
            double level=std::max(cruise,t.signal>=0.?smooth(0.,1.3,f.time-t.signal):0.);
            if(limited)level=std::max(level,smooth(heightLimit-66.,heightLimit-12.,near));
            double power=.452+.072*(target-ias)+.00082*f.ballast;
            double sink=limited?std::clamp((heightLimit-near)*.092-wind.z,-2.4,3.):0.;
            if(limited)power+=.12*sink;
            else if(t.signal>=0.&&cruise<.45)power+=.19;
            demand=1.-level*(1.-std::clamp(power,.056,.89));
        }else{
            double age=f.time-t.detached;
            // Keep the engine warm on the descending turn and accelerate
            // into the return. Reduce power progressively at higher speed.
            demand=std::clamp(.46+.031*(43.-ias)-.13*smooth(0.,14.,age),.15,.73);
            if(near<69.)demand=.97;
        }
    }
    t.power=relax(t.power,demand,3.65,dt);
    double rpm=945.+t.power*(1470.+std::min(190.,ias*5.5));
    if(!tied&&!t.tugGround)rpm=std::max(rpm,2140.+std::min(185.,4.*ias));
    t.rpm=relax(t.rpm,rpm,6.,dt);
    t.propeller=std::fmod(t.propeller+t.rpm*dt*(2.*M_PI/60.),2.*M_PI);
    // Smooth static thrust to power-limited at flight speed. The 180 hp
    // engine drives a fixed-pitch prop. Include density and a hot-day loss.
    double temp=std::clamp(1.-.0038*(w.airTemperature(t.tug.z,f.time)-15.),.82,1.08);
    double thrust=t.power*(102500.*density*temp)/std::sqrt(1175.+v*v);
    double qS=.5*1.225*ias*ias*13.6;
    Axis old=t.velocity;
    if(t.tugGround){
        Axis level=forward(t.bearing);
        double run=old.dot(level);
        auto plane=fieldroll::grade(land,t.tug.x,t.tug.y);
        double slope=std::clamp(plane.along(level),-.075,.075);
        double lift=std::min(.97,qS*(.56+.74*smooth(23.,28.,ias))/(tugMass*gravity));
        double drag=qS*(.039+.032*lift);
        double accel=(thrust-pull.dot(level)-drag)/tugMass-gravity*(.021*(1.-lift)+slope);
        if(!tied)accel=-3.25;
        else if(!t.rolling){
            // Take up the slack at a walk, pause with the line just taut.
            double creep=std::clamp(1.28*(rope+.027-t.range),0.,.83);
            accel=std::clamp((creep-run)*4.8,-1.48,.72)*smooth(1.4,2.,f.time);
            if(t.range>rope-.014&&run<.12&&t.start==0)t.start=f.time+1.1;
            if(f.time>6.3&&t.start==0)t.start=f.time+.75;
            if(t.start>0&&f.time>=t.start)t.rolling=true;
        }
        double ground=std::max(0.,run+dt*accel);
        t.velocity=level*ground;t.velocity.z=slope*ground;
        t.tug=t.tug+(old+t.velocity)*(.5*dt);
        t.tug.z=land.contactHeight(t.tug.x,t.tug.y)+axleHeight;
        t.pitch=relax(t.pitch,std::atan(slope)+.108*smooth(23.,28.3,ias),5.,dt);
        if(!tied)trail(t,land,wind,dt);
        if(tied&&t.rolling&&ias>=27.75&&ground>12.){
            t.tugGround=false;
            t.climb=std::max(0.,slope)*ground+.32;
        }
        return;
    }
    double commanded=routeBank(f,wind,v,w);
    t.bank+=std::clamp(1.55*(commanded-t.bank),-.20,.20)*dt;
    double cl=std::min(1.6,tugMass*gravity/(std::max(100.,qS)*std::cos(t.bank)));
    double drag=qS*(.041+.058*cl*cl+.007*(1.-smooth(31.,37.,ias)));
    Axis wing=right(t.heading);
    t.rate=(gravity*std::tan(t.bank)-wing.dot(pull)/tugMass)/std::max(19.,v);
    // A crosswind creates a crab angle. Air velocity already contains
    // it at rotation. Let the nose weathercock into it continuously so
    // the stern fitting never steps sideways as the tyres unload.
    double track=wrap(std::atan2(u.x,u.y)+t.rate*dt);
    t.heading=wrap(t.heading+dt*std::clamp(3.1*wrap(track-t.heading)+t.rate,-.24,.24));
    double accel=(thrust-drag-pull.dot(u.unit()))/tugMass;
    // Pitch is used to hold tow speed. Excess shaft work lifts the
    // combination. An unusually heavy or draggy glider reduces the climb.
    double desired=(accel+.49*(ias-target))*v/gravity;
    if(tied)desired=std::clamp(desired,-1.,6.1);
    else {
        double age=f.time-t.detached;
        desired=near<69.?2.5:1.1-smooth(.34,4.2,age)*(ias<42.?6.6:4.9);
        if(near<225.&&age>15.)desired=std::max(desired,std::clamp(.038*(187.-near)-wind.z,-2.1,2.3));
    }
    if(tied&&t.signal>=0.)desired=std::min(desired,1.52);
    if(tied&&near>heightLimit-45.){
        double clearance=heightLimit-near;
        double rate=heightLimit<t.planned()-1.?std::clamp(clearance*.092-wind.z,-2.4+1.31*ease,3.):
                                             std::clamp(clearance*.041,-2.,2.);
        // Avoid accelerating through the tow envelope to chase a falling
        // base. If the air is too strong, ask for an early release.
        desired=std::min(desired,std::max(rate,(ias-target-1.1)*.79-3.1));
    }
    double floor=land.height(t.tug.x,t.tug.y);
    if(!tied&&t.tug.z-floor<140.)desired=std::max(desired,1.4);
    if(tied&&near<10.)desired=std::max(desired,.46+.51*smooth(28.,31.,ias));
    t.climb+=std::clamp(1.42*(desired-t.climb),-2.34,2.08)*dt;
    double next=std::max(19.,v+dt*(accel-gravity*t.climb/v));
    t.velocity=forward(track)*std::sqrt(std::max(100.,next*next-t.climb*t.climb))+wind;
    t.velocity.z+=t.climb;
    t.tug=t.tug+(old+t.velocity)*(.5*dt);
    if(t.tug.z<floor+axleHeight){t.tug.z=floor+axleHeight;t.velocity.z=std::max(.15,t.velocity.z);}
    t.pitch=relax(t.pitch,.068+std::atan2(t.climb,v)-.0018*(ias-30.),3.,dt);
    if(!tied)trail(t,land,wind,dt);
}
inline Axis ropeForce(Flight& f,double dt){
    auto& t=f.tow;
    if(!t.engaged())return {};
    Axis h=hook(f),p=aft(t),lead=p-h;
    double length=lead.length();
    // Kelvin–Voigt axial spring. No pushing, no force over slack. Relative
    // closing speed includes both moving eyes and therefore the pitch
    // transient and the glider's angular velocity as the slack comes out.
    double stretch=length-rope;
    double rate=(length-t.range)/dt;
    t.range=length;t.extension=std::max(0.,stretch);
    t.tension=stretch>0?std::max(0.,5300.*stretch+1420.*rate*sat(stretch/.039)):0.;
    t.lastEnd=h;
    if(t.tension>=weakLimit){disconnect(f,Parted);return {};}
    if(!t.onWheel){
        double up=(h.z-p.z)/rope,side=lead.dot(right(t.heading))/rope;
        bool high=up>.153||(up>.118&&t.tension>1600.);
        t.out=std::max(0.,t.out+dt*((high||std::abs(side)>.58||length<rope*.67)?1.:-3.));
        if(t.out>.49){disconnect(f,Upset);return {};}
    }
    if(t.signal>=0&&f.time-t.signal>23.){disconnect(f,WaveOff);return {};}
    return lead*(t.tension/std::max(1.e-5,length));
}
inline Axis advance(Flight& f,const Land& land,const Weather& w,const Controls& c,double dt){
    State& t=f.tow;
    if(!t.present(f.time))return {};
    if(t.engaged()&&((f.pilot.active&&f.pilot.cable>=.57)||(!f.pilot.active&&c.releaseSerial)))
        disconnect(f,t.onWheel?Aborted:Released);
    Axis pull=ropeForce(f,dt);
    tug(f,land,w,pull,dt);
    return pull;
}
}
