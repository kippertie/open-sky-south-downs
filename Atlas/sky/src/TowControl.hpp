#pragma once
#include "TowDynamics.hpp"
namespace towing {
// Local wake of the powered tug, in its own moving frame. The centre of
// the slipstream lies below the normal tow position. Shed rotation has
// opposite sign outside the two cores. Velocity is bounded near a vortex.
struct Wake {
    Axis r,f;
    double side,down,span,load;
    Wake(const Flight& g):r(right(g.tow.heading)),f(forward(g.tow.heading)){
        auto& t=g.tow;
        Axis d=position(g)-t.tug;
        side=r.dot(d);
        double lag=std::clamp(-d.dot(f)/std::max(20.,g.tas),0.,3.);
        double a=t.bank;
        down=d.z+lag*(t.climb+1.83);
        span=3.52*std::cos(a);
        load=t.engaged()?smooth(23.,30.,g.ias)*t.power:0.;
    }
    Axis at(Axis offset,double bank)const{
        double y=side+offset.dot(r),z=down+offset.z;
        double l=y+span,a=z-span*bank,u=y-span,b=z+span*bank;
        double gain=load*6.3;
        double inner=gain/(1.7+l*l+a*a),outer=gain/(1.7+u*u+b*b);
        return Axis{0.,0.,outer*u-inner*l}+r*(inner*a-outer*b)-f*(load*2.7*std::exp(-.23*(y*y+z*z)));
    }
};
// The stick just before separation carries both the speed trim and the
// moment of the taut line. Letting it snap straight to neutral pitches
// the glider well past a normal climb. Trade excess speed for height,
// separate from the tug and ease off to trim. Never steer a manual tow.
inline Controls handover(Flight& f,const Controls& user,double dt){
    auto& t=f.tow;auto c=user;
    double age=f.time-t.detached;
    if(!t.assist||age<0.||age>=13.||f.crashed||f.landing.rolling||
       (t.end==Connected||t.end==Aborted)||f.z<t.field+65.)return c;
    double assist=1.-smooth(6.,13.,age);
    double v=std::max(19.,f.ias);
    double cl=aero::v2*(1.+f.ballast/ship::dryMass)/(v*v*std::max(.78,std::cos(f.bank)));
    double alpha=(2.76+9.94*(std::min(1.48,cl)-.710))*ship::rad-.33*f.surfaces.flap;
    double expected=.959*(cl-.710)-2.17*f.surfaces.flap-.51*user.trim-1.54*f.cgShift;
    double aim=25.1*std::sqrt(1.+f.ballast/ship::dryMass);
    double theta=alpha-.026+std::clamp(.030*(f.ias-aim),-.112,.19);
    double pull=std::clamp(expected+3.4*(theta-f.pitch)-.49*f.pitchRate,-.82,.52);
    double bank=-t.clearTurn*(t.end==Parted||t.end==Upset?.09:.24)*smooth(.35,1.9,age)*(1.-smooth(3.4,5.7,age));
    double roll=std::clamp(1.66*(bank-f.bank)-.54*f.rollRate,-.65,.65);
    // Independent takeover. Turning into a thermal does not cancel pitch
    // relief. Once an axis has been taken back it stays with the pilot.
    auto mix=[&](double cmd,double correction,double &weight){
        weight=std::max(0.,weight-6.*dt*smooth(.025,.18,std::abs(cmd)));
        return cmd+weight*assist*correction*(1.-std::abs(cmd));
    };
    c.pull=mix(c.pull,pull,t.pitchHelp);c.stick=mix(c.stick,roll,t.rollHelp);
    return c;
}
inline Controls command(Flight& f,const Controls& user,double dt){
    auto& t=f.tow;Controls c=user;
    c.holdRelease=t.engaged()&&(t.onWheel||f.z-t.field<50.);
    if(!t.engaged())return handover(f,c,dt);
    if(c.holdRelease){
        c.gear=1.;
        // Anticipate an assisted flap selection while the Robin accelerates.
        // The hand may reach early but the lever must stay in its detent
        // until the speed trigger or the tug's lift-off.
        if(t.rolling&&t.travel>1.&&f.ias>=50./3.6)t.flapSpeed=true;
        // Reduce the launch flap as the Robin lifts off and accelerates
        // to climb speed. Holding +3 to cruise leaves little elevator.
        if(t.assist&&c.flap==1&&t.tugGround)c.flap=t.flapSpeed?(f.ballast>0.?3:2):0;
        bool expected=t.assist&&user.flap==1&&t.rolling&&t.tugGround&&
                      ((!t.flapSpeed&&f.ias>12.25)||(t.flapSpeed&&f.ias>26.05));
        f.pilot.launchGrip(c,dt,expected);
    }
    if(t.onWheel)return c;
    Axis lead=t.tug-position(f),side=right(t.heading);
    double v=std::max(f.tas,18.);
    // Follow the same arc. The tangent at the glider lags the tug heading,
    // so matching headings would drag the glider to the inside of turns.
    double lag=horizontal(lead)/v;
    double lateral=lead.dot(side)+.5*t.rate*lag*horizontal(lead);
    double lateralRate=(t.velocity-groundSpeed(f)).dot(side)-t.rate*horizontal(lead);
    double height=lead.z+(t.tugGround?.56:1.17);
    double climb=t.velocity.z-f.climb;
    t.vertical=height;t.lateral=lateral;t.sideSpeed=lateralRate;
    t.warning=std::max(0.,t.warning+dt*(f.surfaces.brake>.12?1.:-1.5));
    if(t.warning>14.&&t.signal<0.)t.signal=f.time-15.;
    if(!t.assist)return c;
    double turn=std::clamp(t.bank+.012*lateral+.044*lateralRate,-.55,.55);
    double wheel=t.tugGround?0.:smooth(1.3,15.,t.tug.z-t.field);
    turn*=.5+.5*wheel;
    // A light tow assist works exclusively through the control linkages.
    // Full stick commands override it. No position snap, altitude clamp or
    // attitude write is applied to the sailplane in free air.
    double roll=std::clamp(2.22*(turn-f.bank)-.58*f.rollRate,-.83,.83);
    double loading=(1.+f.ballast/ship::dryMass)/std::max(.72,std::cos(f.bank));
    double cl=aero::v2*loading/(f.ias*f.ias);
    double alpha=(2.76+9.94*(std::min(1.48,cl)-.710))*ship::rad-.33*f.surfaces.flap;
    // Equilibrium elevator measured on the same section solver. The
    // torque depends on the line of action relative to the CG, including
    // the propulsive force below the fuselage. Low-pass it like a pilot.
    double expected=.959*(cl-.710)-2.17*f.surfaces.flap-.51*user.trim;
    Axis line=(aft(t)-hook(f)).unit();
    double leverage=std::clamp(.432*line.dot(f.forward)+(1.131+f.cgShift)*line.dot(f.up),.04,.76);
    t.relative=relax(t.relative,t.tension*leverage,6.,dt);
    expected-=1.86*f.cgShift*std::clamp(cl/.72,.55,1.45);
    expected-=.00079*t.relative*std::clamp(1150./(v*v),.55,2.);
    double desired=alpha+std::clamp((t.velocity.z-f.airLift+.52*height)/v,-.185,.232);
    t.lagPitch=std::clamp(t.lagPitch+dt*(.0075*std::clamp(height,-4.,4.)-.033*t.lagPitch),-.19,.19);
    double pull=std::clamp(expected+1.54*(desired-f.pitch)+.028*height+.084*climb-.44*f.pitchRate+t.lagPitch,-.982,.77);
    c.pull=std::clamp(c.pull+(1.-std::abs(c.pull))*pull,-1.,1.);
    c.stick=std::clamp(c.stick+(1.-std::abs(c.stick))*roll,-1.,1.);
    c.assist=std::max(.92,c.assist);
    return c;
}
inline void launchRoll(Flight& f,const Land& land,Axis ambient,Axis pull,const Controls& c,double dt){
    State& t=f.tow;
    auto at=position(f);
    double mass=ship::dryMass+f.ballast,weight=mass*gravity;
    auto a=forward(t.bearing),r=right(t.bearing);
    double run=groundSpeed(f).dot(a),slip=groundSpeed(f).dot(r);
    double authority=smooth(4.,22.,f.ias);
    auto grade=fieldroll::grade(land,f.x,f.y);
    double slope=grade.along(a);
    // Support the windward wing during take-up. Conserve the angle along
    // the actual strip, then hand it over to the ailerons as speed builds.
    t.raised=smooth(.12,1.57,f.time);
    t.runner=t.rolling?smooth(3.55,6.25,run):0.;
    if(t.runner<1.){
        t.releaseRun=t.travel;t.runnerOff=f.time;t.runnerSpeed=run;
    }
    double neutral= -std::atan(grade.along(r));
    double rack=t.wingRest+(neutral-t.wingRest)*t.raised;
    double across=ambient.dot(r);
    double drive=(c.stick+std::clamp(across*.011,-.115,.115))*authority;
    double trim=t.assist?neutral:0.;
    if(t.runner<.001){f.bank=rack;f.rollRate=0.;}
    else{
        double correct=t.assist?6.8*(trim-f.bank):.41*(f.bank-neutral);
        f.rollRate+=dt*(2.55*drive+correct-3.5*f.rollRate+(rack-f.bank)*(1.-t.runner)*21.);
        f.bank+=dt*f.rollRate;
    }
    double stand=.139+slope;
    double pressure=t.assist?std::clamp(double(f.pilot.flap)-1.,0.,2.)*.027:0.;
    double desired=stand+authority*(.099*c.pull-.052-pressure+.015*f.ballast/150.);
    f.pitchRate+=dt*(43.*(desired-f.pitch)-10.4*f.pitchRate);
    f.pitch+=f.pitchRate*dt;
    double off=(at-t.launch).dot(r);
    double target=std::clamp(-.46*off-.38*slip,-1.,1.);
    double pedal=f.extra[6];
    if(t.assist)pedal+=.52*target;
    double yaw=wrap(f.hdg-t.bearing);
    double crab=std::clamp(-across/std::max(9.,f.ias),-.46,.46);
    double bias=smooth(13.,24.,f.ias)*crab;
    f.yawRate+=dt*(.94*pedal*authority+4.2*(bias-yaw)-3.7*f.yawRate+.00115*pull.dot(r));
    f.hdg+=dt*f.yawRate;
    f.setAxes();
    Axis rel=groundSpeed(f)-ambient;
    Axis u{std::max(2.5,rel.dot(f.forward)),rel.dot(f.right),-rel.dot(f.up)};
    f.alpha=std::atan2(u.z,u.x);f.beta=std::atan2(u.y,std::hypot(u.x,u.z));
    auto forces=aero::evaluate(f,{u,u,u,u},1.225*ship::sigma(f.z),dt);
    Axis aerodynamic=f.forward*forces.force.x+f.right*forces.force.y-f.up*forces.force.z;
    double normal=std::max(0.,weight-aerodynamic.z-pull.z);
    double friction=.023+.31*smooth(.72,.97,f.surfaces.brake);
    double longitudinal=(pull.dot(a)+aerodynamic.dot(a)-normal*friction)/mass-gravity*slope;
    double next=t.rolling?std::max(0.,run+longitudinal*dt):0.;
    double side=(pull.dot(r)+aerodynamic.dot(r))/mass;
    double tyre=std::clamp(7.9*(run*(yaw-bias)-slip),-.54*normal/mass,.54*normal/mass);
    slip=t.rolling?slip+(side+tyre)*dt:0.;
    double distance=(run+next)*.5*dt;
    t.travel+=distance;
    Axis move=a*distance+r*(slip*dt);
    f.x+=move.x;f.y+=move.y;
    f.z-=fieldroll::gap(land,fieldroll::tyre(f));
    double tail=fieldroll::tailGap(f,land);
    if(tail<0){f.pitch+=tail/4.02;f.pitchRate=std::min(0.,f.pitchRate);f.setAxes();f.z-=fieldroll::gap(land,fieldroll::tyre(f));}
    Axis velocity=a*next+r*slip;
    velocity.z=(f.z-at.z)/dt;
    f.extra[0]=velocity.x;f.extra[1]=velocity.y;f.extra[2]=velocity.z;
    f.g=1.;f.specific={longitudinal,side+tyre,-gravity};f.moments=forces.moment;
    f.airLift=ambient.z;f.time+=dt;
    fieldroll::wind(f,ambient);
    f.flexLeft=f.flexRight=relax(f.flexLeft,-.054+.152*sat(1.-normal/weight),5.,dt);
    auto contact=fieldroll::wing(f,land);
    if(contact.clearance<-.008&&run>2.){
        disconnect(f,Aborted);
        f.landing.tip=contact.side;f.landing.tipTime=.08;
        if(run>12.)fieldroll::fail(f,Contact::Terrain,contact.side);
        return;
    }
    if(fieldroll::strike(f,land,at))return;
    if(std::abs(off)>19.5||t.travel>1390.||f.surfaces.gear<.98){disconnect(f,Aborted);return;}
    if(t.rolling&&normal<weight*.029&&f.ias>19.45&&run>6.){
        t.relative=t.tension*.35;t.onWheel=false;
        f.extra[2]=std::max(.20+slope*run,f.extra[2]+.14);f.z+=.008;
        f.vario=f.needle=0.;f.extra[7]=ambient.z;
    }
}
}
