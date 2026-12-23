#pragma once
#include "Aero.hpp"
#include "JMMould.hpp"

// Coefficients describe the simulator's synthetic airframe and surface
// classes. All integration is in the solver substep, including the transition
// through wheel contact. Neither drawing order nor wall time enters the model.
namespace fieldroll {
using aero::sat;
using aero::smooth;
using aero::relax;
using aero::gravity;
struct Ground {
    double rolling,roughness,sinkLimit,speedLimit;
    double across=0.,angle=0.;
};
inline double massRatio(const Flight& f){
    return ship::dryMass/(ship::dryMass+std::max(0.,f.ballast));
}
inline Ground ground(FieldSurface s){
    switch(s){
        case FieldSurface::Runway: return {.023,.035,2.7,41.};
        case FieldSurface::Grass: return {.067,.18,2.8,36.};
        case FieldSurface::Rough: return {.103,.65,2.1,29.};
        case FieldSurface::LowCrop: return {.119,.78,2.05,30.};
        case FieldSurface::Ploughed: return {.149,.94,1.95,29.};
        case FieldSurface::Crop:  return {.164,1.,1.7,22.};
        default: return {0.,0.,0.,0.};
    }
}
inline Ground wheelSurface(const Flight& f,const Land& land,Axis at){
    auto s=f.landing.surface;
    Ground model=ground(s);
    if(s!=FieldSurface::Ploughed||!land.rowBearing)return model;
    // A wheel driven across the furrows meets more resistance. Only the
    // soil model depends on their bearing; the mapped ground stays fixed.
    model.angle=land.rowBearing(at.x,at.y);
    model.across=std::abs(std::cos(f.hdg+model.angle));
    model.rolling+=.046*model.across;
    model.roughness+=.27*model.across;
    model.sinkLimit-=.20*model.across;
    model.speedLimit-=2.*model.across;
    return model;
}
struct Grade {
    double x,y; // dz/dx, dz/dy
    double along(Axis a)const{return x*a.x+y*a.y;}
    double slope()const{return std::hypot(x,y);}
};
inline Grade grade(const Land& land,double x,double y){
    // Several tyre lengths soften triangle creases without losing earth banks.
    constexpr double k=1.3;
    return {(land.contactHeight(x+k,y)-land.contactHeight(x-k,y))/(2*k),
            (land.contactHeight(x,y+k)-land.contactHeight(x,y-k))/(2*k)};
}
inline Axis point(const Flight& f,double fore,double span,double up){
    return Axis{f.x,f.y,f.z}+f.forward*(fore+f.cgShift)+f.right*span+f.up*up;
}
inline Axis tyre(const Flight& f){
    double e=f.surfaces.gear;
    return point(f,ship::gearAxleX(e),0,ship::gearAxleZ(e))-
        (f.forward*f.forward.z+f.up*f.up.z).unit()*.18;
}
inline double gap(const Land& land,Axis p){return p.z-land.contactHeight(p.x,p.y);}
inline double tailGap(const Flight& f,const Land& land){
    return gap(land,point(f,-3.762+lak17::dx,0,.165+lak17::dz))-.08;
}
struct Wing {
    double clearance=1.e6,span=0;
    int side=0;
};
inline Wing wing(const Flight& f,const Land& land){
    Wing result;
    for(int side:{-1,1}){
        double flex=side<0?f.flexLeft:f.flexRight;
        for(double s:{1.2,3.,4.6,5.5,6.5,8.,lak17::returnStart,9.}){
            double bend=(flex-f.structure.mode)*ship::flexShape(s)+f.structure.mode*Structure::shape(ship::eta(s));
            double d;
            if(s==9.)d=gap(land,point(f,-.568,side*s,.927+bend));
            else {
                auto rib=lak17::plan(s);
                d=gap(land,point(f,lak17::quarter(s)+lak17::dx,side*s,
                                lak17::height(s)+lak17::dz-.036*rib.chord+bend));
            }
            if(d<result.clearance)result={d,s,side};
        }
    }
    return result;
}
inline void fail(Flight& f,Contact cause,int side=0){
    f.landing.impact=cause;f.landing.hitSide=side;
    f.landing.rolling=false;f.landing.stopped=false;f.crashed=true;
}
inline bool strike(Flight& f,const Land& land,Axis prior){
    if(!land.obstacle)return false;
    auto cause=land.obstacle(f,prior,land);
    if(cause==Contact::None)return false;
    fail(f,cause,f.landing.hitSide);
    return true;
}
inline bool hull(const Flight& f,const Land& land){
    return gap(land,point(f,.96,0,-.415))<=0 || gap(land,point(f,.66,0,.60))<=0 ||
           gap(land,point(f,2.08,0,-.267))<=0 || gap(land,point(f,-4.12,1.22,1.21))<=0 ||
           gap(land,point(f,-4.12,-1.22,1.21))<=0;
}
inline void wind(Flight& f,Axis ambient){
    f.windEast=ambient.x;f.windNorth=ambient.y;
    Axis air=Axis{f.extra[0],f.extra[1],f.extra[2]}-ambient;
    f.tas=air.length();f.ias=f.tas*std::sqrt(ship::sigma(f.z));f.climb=f.extra[2];
}
inline void touch(Flight& f,const Land& land,Axis prior,Axis ambient){
    if(strike(f,land,prior))return;
    // The maximum span is 9 m. Away from the terrain avoid querying every
    // rib or loading the ground-cover maps for an aircraft at altitude.
    if(f.z-land.height(f.x,f.y)>45.)return;
    auto tyrePoint=tyre(f);
    double wheel=gap(land,tyrePoint),tail=tailGap(f,land);
    Wing tip=wing(f,land);
    bool body=hull(f,land);
    if(!body&&wheel>0&&tail>0&&tip.clearance>0)return;
    auto& l=f.landing;
    l.surface=land.surface(tyrePoint.x,tyrePoint.y);
    auto soil=wheelSurface(f,land,tyrePoint);
    Grade plane=grade(land,tyrePoint.x,tyrePoint.y);
    Axis v{f.extra[0],f.extra[1],f.extra[2]};
    Axis right{std::cos(f.hdg),-std::sin(f.hdg),0};
    Axis ahead{-right.y,right.x,0};
    l.speed=std::hypot(v.x,v.y);
    double sink=std::max(0.,(plane.along(v)-v.z)/std::sqrt(1.+plane.x*plane.x+plane.y*plane.y));
    l.sink=std::max(l.sink,sink);
    double attitude=f.pitch-std::atan(plane.along(ahead));
    bool dragging=tip.clearance<=0.;
    if(f.up.z<.76||attitude<-.115||attitude>.245||wheel>.48||
       (dragging&&(tip.span<5.5||tip.clearance<-.17||wheel>.24||sink+tip.side*f.rollRate*tip.span>4.))){
        fail(f,Contact::Terrain,dragging?tip.side:0);return;
    }
    if(f.surfaces.gear<.999){fail(f,Contact::Gear);return;}
    // Penetration beyond plausible tyre compression is already a strike,
    // e.g. a start below the surface or a discontinuous terrain step.
    if(body||wheel<-.10||tail<-.10){fail(f,Contact::Terrain);return;}
    if(!soil.speedLimit||plane.slope()>.155||std::abs(plane.along(right))>.115){
        fail(f,Contact::Surface);return;
    }
    double sideSpeed=v.dot(right);
    // The undercarriage has a fixed energy capacity. Ballast increases
    // the impact energy for the same normal approach velocity.
    double sinkLimit=soil.sinkLimit*std::sqrt(massRatio(f));
    if(sink>sinkLimit||l.speed>soil.speedLimit||std::abs(sideSpeed)>7.5||v.dot(ahead)<0.){
        fail(f,Contact::Hard);return;
    }
    // A small normal rebound retains the free-flight solver until the next
    // crossing. Avoid a stream of repeated rebounds at solver frequency.
    if(!l.bounced&&!dragging&&wheel<=0.&&sink>.63*sinkLimit&&tail>0.){
        l.bounced=true;f.z-=wheel;
        f.extra[2]=plane.along(v)+.30*sink;
        wind(f,ambient);return;
    }
    l.rolling=true;l.shock=sink;
    if(dragging){l.tip=tip.side;l.tipTime=.05;}
    if(std::abs(sideSpeed)>3.7-.8*soil.across){
        l.loop=true;
        l.turn=-std::copysign(.16,sideSpeed);
    }
    // Close wheel or tail penetration at touchdown. Tip-first and tail-first
    // arrivals settle to the main wheel over the next few solver steps.
    f.z-=std::min({0.,wheel,tail,tip.clearance});
    f.extra[2]=plane.along(v);
    wind(f,ambient);
}
inline void advance(Flight& f,const Land& land,Axis prior,Axis ambient,double dt){
    auto& l=f.landing;
    f.time+=dt;
    Axis contact=tyre(f);
    l.surface=land.surface(contact.x,contact.y);
    auto soil=wheelSurface(f,land,contact);
    Grade plane=grade(land,contact.x,contact.y);
    if(!soil.speedLimit||plane.slope()>.18||l.speed>soil.speedLimit+1.){
        fail(f,Contact::Surface);return;
    }
    Axis right{std::cos(f.hdg),-std::sin(f.hdg),0};
    Axis ahead{-right.y,right.x,0};
    Axis velocity{f.extra[0],f.extra[1],0};
    double along=velocity.dot(ahead),across=velocity.dot(right);
    double brake=f.surfaces.brake;
    double control=smooth(3.,21.,l.speed),life=smooth(0.,4.,l.speed);
    // Wheel-track displacement combines two wavelengths in metres. Filter
    // transitions between adjacent parcel materials in the suspension.
    double road=std::sin(.97*contact.x+1.21*contact.y)+.43*std::sin(2.26*contact.y-2.64*contact.x);
    if(soil.across>0.){
        // Group the furrows into bands the suspension can follow at speed.
        double phase=contact.y*std::cos(soil.angle)-contact.x*std::sin(soil.angle);
        road+=.44*soil.across*std::sin(phase*3.9);
    }
    double ratio=massRatio(f);
    double load=sat(1.-.41*control*(1.-brake)*ratio);
    l.stroke=relax(l.stroke,.022*soil.roughness*road*life-.009*l.shock,31.,dt);
    l.shock=relax(l.shock,0.,13.,dt);
    // At low speed gravity rolls a single-wheel aircraft onto one wing.
    // Ailerons retain authority while there is airflow over the wing.
    double bank=f.bank+std::atan(plane.along(right));
    double slope=std::atan(plane.along(ahead));
    double roll=1.8*control*f.extra[3]+(.60-1.9*control)*bank+.045*road*soil.roughness*life;
    if(l.tipTime>0.)roll+=.27*l.tip;
    double fall=1.-smooth(0.,8.,l.speed);
    roll+=fall*std::copysign(.49,bank==0.?1.:bank);
    f.rollRate+=dt*(roll-(2.8+1.8*control)*f.rollRate);
    f.bank+=dt*f.rollRate;
    double target=slope+.14-.085*control+.034*f.extra[4]*control;
    f.pitchRate+=dt*(52.*(target-f.pitch)-12.*f.pitchRate);
    f.pitch+=dt*f.pitchRate;
    f.flexLeft=relax(f.flexLeft,-.055,5.,dt);
    f.flexRight=relax(f.flexRight,-.055,5.,dt);
    f.structure.mode=relax(f.structure.mode,0.,8.,dt);
    f.setAxes();
    // Transfer drag to the actual down-going wing. The sign of the yaw
    // moment reverses with the point of contact, including on a traverse.
    Wing tip=wing(f,land);
    int drag=tip.clearance<.012?tip.side:0;
    if(drag){
        if(tip.span<5.||tip.clearance<-.16||f.rollRate*drag>1.1){
            fail(f,Contact::Terrain,drag);return;
        }
        if(l.speed>6.){
            if(l.tip!=drag)l.tipTime=0.;
            l.tip=drag;l.tipTime+=dt;
        }
        f.bank+=drag*std::min(0.,tip.clearance)/tip.span;
        if(f.rollRate*drag>0.)f.rollRate=0.;
        if(!l.loop&&l.speed>9.&&l.tipTime>.29-.17*soil.roughness){
            l.loop=true;l.turn=drag*.16;
        }
    }else l.tipTime=std::max(0.,l.tipTime-dt);
    double rudder=.31*f.extra[6]*control;
    double yaw=rudder+drag*(.14+.21*soil.roughness)*smooth(0.,12.,l.speed)-std::clamp(across*.035,-.16,.16);
    // Once the nose has swung through the skid the drag arm shortens.
    // Let lateral friction scrub off the remaining speed.
    if(l.loop)yaw=std::copysign(1.43*life*sat(2.34-std::abs(l.turn)),l.turn);
    f.yawRate=relax(f.yawRate,yaw,4.8,dt);
    f.hdg=std::remainder(f.hdg+f.yawRate*dt,2.*M_PI);
    if(l.loop)l.turn+=f.yawRate*dt;
    // Airbrakes dump lift. Only the last part of the travel applies wheel
    // brake. Resolve lateral tyre slip separately from rolling resistance.
    double lock=smooth(.76,1.,brake);
    // Tyre traction scales with normal load, brake torque and aerodynamic
    // drag are limited by the hardware and airspeed respectively.
    double decel=gravity*(soil.rolling*load+.28*lock*std::min(load,ratio))+.00118*l.speed*l.speed*ratio;
    if(drag)decel+=.48+1.15*soil.roughness;
    if(l.loop)decel+=1.1;
    auto toward=[](double value,double amount){return std::copysign(std::max(0.,std::abs(value)-amount),value);};
    along=toward(along-dt*gravity*plane.along(ahead),dt*decel);
    across=toward(across-dt*gravity*plane.along(right),dt*(3.8+soil.roughness));
    Axis next=ahead*along+right*across;
    l.speed=next.length();
    if(l.speed<.04){next={};l.speed=0.;}
    l.slip=across;
    f.x+=next.x*dt;f.y+=next.y*dt;l.distance+=l.speed*dt;
    f.setAxes();
    // Keep both wheels outside the displayed ground. Compression follows
    // micro-relief, with no head-position dependence or random time jitter.
    double air=gap(land,tyre(f));
    double tail=tailGap(f,land);
    if(tail<0.){
        f.pitch+=std::max(-.035,tail/3.86);
        f.pitchRate=std::min(f.pitchRate,0.);
        f.setAxes();air=gap(land,tyre(f));tail=tailGap(f,land);
    }
    double dz=std::max({l.stroke-air,-tail,dt*(plane.along(next)-.65-gravity*dt)});
    if(dz>.11||air>.55||hull(f,land)){fail(f,Contact::Terrain);return;}
    f.z+=dz;
    f.extra[0]=next.x;f.extra[1]=next.y;
    f.extra[2]=relax(f.extra[2],dz/dt,25.,dt);
    wind(f,ambient);
    // Feed the head, instruments and sound from the same contact loads.
    f.g=std::clamp(1.+1.15*l.shock-.34*soil.roughness*life*road,.35,4.5);
    Axis impulse=(next-velocity)*(1./dt)+Axis{0,0,gravity*f.g};
    f.specific={impulse.dot(f.forward),impulse.dot(f.right),-impulse.dot(f.up)};
    f.moments={};
    f.buffet=life*soil.roughness*std::abs(road)*.42;
    f.shudder=.4*f.buffet;f.unsteady=0;f.stall=0;
    f.vario=relax(f.vario,0.,2.,dt);f.needle=relax(f.needle,f.vario,1.85,dt);
    if(strike(f,land,prior))return;
    if(l.speed==0.&&drag){
        l.rolling=false;l.stopped=true;
        f.extra[2]=f.climb=f.pitchRate=f.rollRate=f.yawRate=0.;
        f.buffet=f.shudder=0.;
    }
}
} // namespace fieldroll
