#include "Strike.hpp"
#include "XCStructuresStrike.hpp"
#include "Soaring.hpp"
#include <cstdio>

Wind Weather::sample(const Land&,double,double,double,double)const{return {};}
double Land::height(double,double)const{return 0.;}
void soaring::lowerClouds(const Land&,const Weather&,double,double,double,double,Field&){}
void soaring::thermalCores(const Land&,const Weather&,double,double,double,double,double,std::vector<ThermalCore>&){}

namespace {
bool passed=true;
void check(bool ok,const char* name){
    if(!ok){
        std::fprintf(stderr,"FAIL %s\n",name);
        passed=false;
    }
}

Flight airframe(){
    Flight f;
    f.x=100.;f.y=100.;f.z=30.;f.hdg=0.;
    f.tourer.equipped=true;
    f.tourer.engine.feather=0.;
    f.setAxes();
    return f;
}

Axis centre(const Flight& f){return {f.x,f.y,f.z};}
Axis local(const Flight& f,double x,double y,double z){
    return centre(f)+f.forward*(x+f.cgShift)+f.right*y+f.up*z;
}
Axis blade(const Flight& f,double angle,double span=.735){
    return local(f,grob::propellerX,std::cos(angle)*span,grob::propellerZ+std::sin(angle)*span);
}

strike::Solid object(Axis at,Contact cause=Contact::Obstacle,float width=.015f){
    return {float(at.x),float(at.y),1.,0.,width,width,float(at.z-width),float(at.z+width),0.,cause};
}

Contact hit(Flight& f,const strike::Solid& target,Axis motion={}){
    strike::Grid grid(32,32,160,160);
    grid.add(target);
    strike::Envelope envelope;
    return grid.check(f,centre(f)+motion,envelope);
}

bool wire(Flight& f,Axis p,Axis motion={}){
    strike::Envelope envelope;
    envelope.place(f,centre(f)+motion);
    xc::structures::Touch contact{f,envelope,motion,motion.length()};
    contact.line(p-Axis{0.,0.,.014},p+Axis{0.,0.,.014},.012,{});
    return contact.struck;
}

bool mast(Flight& f,Axis p,Axis motion={}){
    strike::Envelope envelope;
    envelope.place(f,centre(f)+motion);
    xc::structures::Touch contact{f,envelope,motion,motion.length()};
    contact.column(p-Axis{0.,0.,.014},p+Axis{0.,0.,.014},.014,.014,{});
    return contact.struck;
}
}

int main(){
    Flight plane=airframe();
    auto& engine=plane.tourer.engine;
    const auto horizontal=object(blade(plane,0.));
    const auto vertical=object(blade(plane,M_PI*.5));
    check(hit(plane,horizontal)==Contact::Obstacle&&plane.landing.hitSide==0,"parked horizontal propeller");
    check(hit(plane,vertical)==Contact::None,"no phantom vertical blade with the propeller parked sideways");
    engine.azimuth=M_PI*.5;
    check(hit(plane,vertical)==Contact::Obstacle,"parked vertical propeller");
    check(hit(plane,horizontal)==Contact::None,"no phantom horizontal blade with the propeller parked upright");

    const double between=1.07;
    const Axis before=plane.forward*-.58;
    const Axis matched=blade(plane,between)+before*.46;
    const Axis outOfPhase=blade(plane,between)+before*.90;
    engine.rpm=2500.;
    check(hit(plane,object(matched),before)==Contact::Obstacle&&plane.landing.hitSide==0,"moving blade at the corresponding phase and position");
    check(hit(plane,object(outOfPhase),before)==Contact::None,"blade motion does not fill the whole swept disc");
    check(wire(plane,matched,before)&&!wire(plane,outOfPhase,before),"thin conductor uses blade phase and position");
    check(mast(plane,matched,before)&&!mast(plane,outOfPhase,before),"solid national-scenery mast uses blade phase and position");
    engine.azimuth=.07;
    check(hit(plane,object(blade(plane,-.40)))==Contact::Obstacle,"blade motion through the phase wrap while brakes hold");
    engine.rpm=0.;
    check(hit(plane,object(blade(plane,-.40)))==Contact::None,"a stopped shaft has no previous phase motion");

    plane=airframe();
    const double tip=grob::halfSpan-.15;
    const double flex=.58;
    const auto raised=local(plane,grob::quarter(tip),-tip,grob::height(tip)+grob::flexShape(tip)*flex);
    check(hit(plane,object(raised))==Contact::None,"post above the unloaded port tip clears");
    plane.flexLeft=flex;
    check(hit(plane,object(raised))==Contact::Obstacle&&plane.landing.hitSide==-1,"up-bent port tip reaches the post");
    const auto offTip=local(plane,grob::quarter(tip),-grob::halfSpan-.18,raised.z-plane.z);
    check(hit(plane,object(offTip))==Contact::None,"no inherited LAK winglet outside the Grob span");
    const auto tail=local(plane,grob::tailQuarter(1.60),1.60,grob::tailHeight);
    check(hit(plane,object(tail,Contact::Building))==Contact::Building,"wider Grob horizontal tail contacts the building");

    plane=airframe();
    const auto main=[&](int side){
        return object(local(plane,grob::mainX,.5*grob::track*side,grob::mainZ-grob::mainR+.022));
    };
    const auto tailWheel=object(local(plane,grob::rearX,0.,grob::rearZ-grob::rearR+.018));
    plane.surfaces.gear=0.;
    check(hit(plane,main(-1))==Contact::Obstacle&&plane.landing.hitSide==-1,"port main wheel stays down with generic gear control off");
    check(hit(plane,main(1))==Contact::Obstacle&&plane.landing.hitSide==1,"starboard main wheel reports its own side");
    check(hit(plane,tailWheel)==Contact::Obstacle&&plane.landing.hitSide==0,"tailwheel reaches the obstacle independently");
    plane.surfaces.gear=1.;
    plane.tourer.gear.compression[0]=.115;
    plane.tourer.gear.compression[2]=.075;
    check(hit(plane,main(-1))==Contact::None&&hit(plane,tailWheel)==Contact::None,"compressed port main and tail tyres clear the old contact points");
    check(hit(plane,main(1))==Contact::Obstacle,"starboard main tyre remains at its own extension");
    const auto compressed=object(local(plane,grob::mainX,-.5*grob::track,grob::mainZ-grob::mainR+.132));
    check(hit(plane,compressed)==Contact::Obstacle&&plane.landing.hitSide==-1,"raised main tyre still makes contacts at its actual height");

    plane=airframe();
    const Axis crossing=plane.forward*-4.6;
    const double station=4.15;
    const auto at=local(plane,grob::quarter(station),station,grob::height(station))+crossing*.48;
    const auto post=object(at);
    Flight back=plane;
    back.y+=crossing.y;
    check(hit(plane,post)==Contact::None&&hit(back,post)==Contact::None,"neither discrete wing position touches the thin post");
    check(hit(plane,post,crossing)==Contact::Obstacle&&plane.landing.hitSide==1,"fast sweep strikes between positions along the wing");
    const auto old=object(at+crossing*.75);
    check(hit(plane,old,crossing*2.3)==Contact::None,"a position reset does not sweep the airframe across scenery");

    strike::Grid trees(32,32,160,160);
    trees.plant({{float(at.x),float(at.y),float(at.z-.55),4.f,1.3f,0,0,1}});
    strike::Envelope envelope;
    check(trees.check(plane,centre(plane)+crossing,envelope)==Contact::Tree&&plane.landing.hitSide==1,"moving wing catches a thin trunk below the crown");
    strike::Grid clearTrees(32,32,160,160);
    clearTrees.plant({{float(at.x+.87),float(at.y),float(at.z+1.3),4.f,1.3f,0,0,1}});
    envelope.count=0;
    check(clearTrees.check(plane,centre(plane)+crossing,envelope)==Contact::None,"tree raised above the wing path stays clear");
    strike::Grid crown(32,32,160,160),raisedCrown(32,32,160,160);
    crown.plant({{float(plane.x+9.45),float(at.y),float(plane.z-2.2),4.f,3.f,0,0,1}});
    raisedCrown.plant({{float(plane.x+9.45),float(at.y),float(plane.z-.4),4.f,3.f,0,0,1}});
    envelope.count=0;
    check(crown.check(plane,centre(plane)+crossing,envelope)==Contact::Tree&&plane.landing.hitSide==1,
          "swept wing reaches the ellipsoid beyond the trunk");
    check(raisedCrown.check(plane,centre(plane)+crossing,envelope)==Contact::None,
          "the same trajectory clears underneath a raised crown");

    Flight lak=airframe();
    lak.tourer.equipped=false;
    const auto axle=object(local(lak,ship::gearAxleX(1.),0.,ship::gearAxleZ(1.)-.12));
    lak.surfaces.gear=0.;
    check(hit(lak,axle)==Contact::None,"LAK retracted gear remains clear");
    lak.surfaces.gear=.48;
    const auto midway=object(local(lak,ship::gearAxleX(.48)-.13,0.,ship::gearAxleZ(.48)));
    check(hit(lak,midway)==Contact::Obstacle,"LAK gear continues to follow its actuator during travel");
    lak.surfaces.gear=1.;
    check(hit(lak,axle)==Contact::Obstacle,"LAK deployed gear retains its probe");
    const auto winglet=object(local(lak,-.568,9.,.927));
    check(hit(lak,winglet)==Contact::Obstacle&&lak.landing.hitSide==1,"LAK winglet retains its original height and side");

    Flight live=airframe();
    live.ias=live.tas=50.;
    live.extra[1]=live.tas;
    live.time=1.;
    Land land;
    strike::Grid fixtures(32,32,160,160);
    fixtures.add(object(local(live,grob::quarter(7.5)+.12,-7.5,grob::height(7.5))));
    int callbacks=0;
    land.obstacle=[&](Flight& f,Axis prev,const Land&){
        ++callbacks;
        strike::Envelope pose;
        return fixtures.check(f,prev,pose);
    };
    live.step(1./240.,{},land,{});
    check(callbacks==1&&live.crashed&&live.landing.impact==Contact::Obstacle&&live.landing.hitSide==-1,
          "live Grob integration delivers the strike and side through the normal callback");

    if(passed)std::puts("Verified Grob airframe, shaft phases, fixed gear, flex, swept scenery, live diagnostics and LAK contact fixtures.");
    return passed?0:1;
}
