#include "Aero.hpp"
#include "GrobGround.hpp"
#include "GrobLaunch.hpp"
#include "Soaring.hpp"
using namespace aero;

namespace {
// A retained film on the leading edge. Droplet interception increases with
// swept air volume. Evaporation and shedding continue after the shaft has
// passed. These are simulation time scales, not a measured airfoil polar.
void cabinAir(Flight& f,const Weather& w,double dt){
    // Inner acrylic and the outside film have independent time constants.
    // Warm breath persists in a shut cockpit. Ram air clears first by the
    // DV cut-out and the panel outlet, then exchanges the whole cabin.
    double cold=sat((7.-w.airTemperature(f.z,f.time))*.145);
    auto now=fronts::at(w,f.time);
    double damp=sat(.60*f.wetness+.75*f.rain+std::max(0.,now.moisture)*163.);
    if(fronts::foggy(now.pattern))
        damp=sat(damp+.36*now.development*now.coverage);
    double demand=sat(.78*cold+.74*damp+.29*damp*cold-.06);
    double through=.13+.87*sat(std::max(0.,f.tas)/22.);
    double port=sat(f.vent+.63*f.pilot.scoop)*through;
    double nose=f.pilot.nozzle*through;
    f.portDry=relax(f.portDry,port,port>f.portDry?.69:.045,dt);
    f.noseDry=relax(f.noseDry,nose,nose>f.noseDry?.66:.048,dt);
    double air=sat(port+.89*nose);
    double goal=demand*std::exp(-4.4*air);
    double rate=goal>f.condensation?.029+.019*damp:.014+.193*air;
    f.condensation=sat(relax(f.condensation,goal,rate,dt));
}
void surfaceWater(Flight& f,double intensity,double dt){
    f.rain=std::clamp(intensity,0.,4.);
    f.waterTravel+=dt*std::max(0.,f.tas);
    if(f.rain<=0.&&f.wetness<=0.)return;
    double speed=std::clamp(f.tas/28.,0.,2.5);
    double catchRate=f.rain*(.04+.12*speed);
    double drying=.0035+.006*speed*speed;
    double rate=catchRate+drying;
    f.wetness=sat(relax(f.wetness,catchRate/rate,rate,dt));
    if(f.wetness<1.e-6&&f.rain==0.)f.wetness=0.;
}

// Rigging interpolation from Tests/Forces.cpp. Trim moves the elevator
// neutral. The pilot's stick remains a position command at every airspeed.
double trimPosition(double trim){
    double x=v2/square(std::clamp(28.-5.5*trim,20.,65.))-.70991;
    return (-1.0243-15.85*x-3.35*x*x)*rad;
}

Axis inertia(double ballast){
    return {2670.+10.5*ballast,755.+.11*ballast,3330.+10.5*ballast};
}

// Optional feet. Aim for zero crossflow in body axes using the fin alone.
// Forward flight with beta=0 gives V betaDot = -u*r+w*p-g*right.z+Y/m.
// The feedback still sees yaw damping, fin stiffness and real side force.
double coordination(const Flight& f,double stick){
    const double V=std::max(14.,f.tas);
    const double a=std::clamp(f.alpha,-.18,.22),s=std::sin(a),c=std::cos(a);
    const double p=f.rollRate,q=f.pitchRate,r=f.yawRate;
    const Axis I=f.isGrob()?grob::inertia(f.tourer.load):inertia(f.ballast);
    // Do not reinforce an unattended spiral after a small wing drop.
    // Retain yaw damping even with little stick or bank.
    const double intent=std::max({std::abs(p),std::abs(stick),.38*std::abs(f.right.z)});
    const double turn=ship::mix(.56,1.,smooth(.04,.15,intent));
    const double target=(s*p-turn*gravity*f.right.z/V)/c;
    const double dp=(f.moments.x-(I.z-I.y)*q*r)/I.x;
    const double derivative=(s*dp+turn*gravity*(p*f.up.z+r*f.forward.z)/V)/c;
    // Estimate yaw moment apart from the fin, including the gyroscopic
    // term. Rudder authority is proportional to dynamic pressure. Keep
    // the restoring response to beta rather than cancelling the whole fin.
    const auto& finGeometry=f.isGrob()?touringFin:aero::finGeometry;
    const double arm=finGeometry.arm-f.cgShift;
    const double other=f.moments.z+arm*f.finForce+(I.x-I.y)*p*q;
    const double pedalAngle=rudderGain*ship::rudder(1.);
    const double pressure=.5*rho0*square(std::max(16.,f.ias));
    const double authority=pressure*finGeometry.area*arm*finSlope*pedalAngle;
    const double damping=(arm*r-finGeometry.height*p)/(pedalAngle*V);
    return damping+(I.z*(derivative+2.5*(target-r)+2.6*f.beta)-other)/authority;
}

void linkage(Flight& f,const Controls& c,double h){
    double& stick=f.extra[3]; double& pull=f.extra[4];
    double& brake=f.extra[5]; double& pedal=f.extra[6];
    stick=relax(stick,std::clamp(c.stick,-1.,1.),13,h);
    pull=relax(pull,std::clamp(c.pull,-1.,1.),19,h);
    // A piloted session drives the real actuators from the gripped
    // controls. Bench tests can still prescribe deflections directly.
    if(f.pilot.active){f.pilot.step(h,c,f.motor.ready&&!f.tow.engaged()&&!f.landing.rolling&&!f.crashed);f.vent=f.pilot.window;}
    // Manual pedal overrides the coordinator. Release it as the
    // inboard panels depart so a real wing drop is not a roll request.
    const double demand=smooth(.04,.28,std::abs(stick));
    const double departure=smooth(.085+.21*demand,.285+.27*demand,f.rootSep);
    const double assisted=sat(c.assist)*sat(1.-2.*std::abs(c.rudder))*(1.-departure);
    double help=assisted>0?std::clamp(coordination(f,stick),-1.,1.):0.;
    if(f.isGrob()){
        // A tailwheel and rudder can oppose each other on the runway.
        // Let the pilot steer. Blend in yaw coordination after lift-off.
        help*=smooth(0.,.55,f.tourer.gear.airTime)*smooth(11.,20.,f.ias);
    }
    pedal=relax(pedal,std::clamp(c.rudder+assisted*help,-1.,1.),10.,h);
    Deflections& d=f.surfaces;
    if(f.isGrob()){
        auto& s=f.tourer;
        s.tab=relax(s.tab,.355*std::clamp(c.trim,-1.,1.),12.,h);
        d.gear=1.;d.flap=0;
        brake=f.pilot.active?f.pilot.brake:relax(brake,sat(c.brake),4.,h);
        d.brake=brake;
        d.left=grob::rollSurface(stick,false);
        d.right=grob::rollSurface(stick,true);
        d.elevator=grob::elevator(grob::neutral(s.tab/.355),pull);
        d.rudder=grob::rudder(pedal);
        s.commanded=sat(c.piston.throttle);
        s.throttleHand=relax(s.throttleHand,s.commanded,14.,h);
        return;
    }
    d.rudder=ship::rudder(pedal);
    if(f.pilot.active){
        d.flap=f.pilot.flap*ship::flapAngle(1);
        d.gear=f.pilot.gear;
        brake=f.pilot.brake;
    }else{
        brake=relax(brake,sat(c.brake),2.6,h);
        d.flap=relax(d.flap,ship::flapAngle(c.flap),5.,h);
        d.gear+=std::clamp(sat(c.gear)-d.gear,-h/1.65,h/1.45);
    }
    d.brake=brake;
    d.left=ship::flaperon(d.flap,stick,false);
    d.right=ship::flaperon(d.flap,stick,true);
    d.elevator=ship::elevator(trimPosition(c.trim),pull);
}

Axis derivative(Axis w,Axis moment,Axis I){
    Axis drive=moment-w.cross({w.x*I.x,w.y*I.y,w.z*I.z});
    return {drive.x/I.x,drive.y/I.y,drive.z/I.z};
}

// Two coupled modes with opposite aerodynamic cross-stiffness terms.
// Below coalescence both modes ring down. Above it the airstream can
// supply more work per cycle than damping dissipates. See Research/Structure.md.
void elastic(Structure& s,const Flight& f,double h){
    const double ratio=f.ias/s.vne;
    const double gust=f.g-s.meanG;
    s.meanG=relax(s.meanG,f.g,5.,h);
    if(ratio<=.8 && s.flutter==0.)return;
    const double q=square(ratio),wet=f.ballast/120.;
    const double a=square(48.59)/(1.+.12*wet), b=-.35*a*q;
    const double d=square(61.25)/(1.+.05*wet), c=.101*d*q;
    const double damping=1.9+.45*ratio;
    // Load transients, including discrete gusts at the wing and tail,
    // excite the pair. Even a steady load moves the static equilibrium.
    const double pressure=q*smooth(.8,1.,ratio);
    // Reuse the strip solver's convecting pressure fluctuations, including
    // during a smooth speed sweep. The mean-flow lab setting suppresses them.
    const auto& flow=f.flow;
    auto eddy=[&](int k){return flow.meanOnly?0.:flow.gust[k]-flow.filtered[k];};
    const double outer=eddy(count-1)+eddy(count-2), middle=eddy(n)+eddy(n+1);
    const double lift=pressure*(.15*f.g+1.45*gust+.35*(outer-middle));
    const double torque=pressure*(.18+.52*gust+.23*(outer+middle));
    // Implicit midpoint in velocity. Eliminate both midpoint positions
    // analytically. Subcycle only this small solve, holding the strip
    // loads fixed, to reduce the accumulated phase error near resonance.
    const int steps=std::max(1,int(std::ceil(h*960.-1.e-10)));
    const double dt=h/steps,r=dt*.5, k=r*r, diag=1.+2.*damping*r;
    const double A=diag+k*a, B=k*b, C=k*c, D=diag+k*d;
    const double inverse=1./(A*D-B*C);
    for(int i=0;i<steps;++i){
        const double x=s.modeRate+r*(lift-a*s.mode-b*s.twist);
        const double y=s.twistRate+r*(torque-c*s.mode-d*s.twist);
        const double u=(D*x-B*y)*inverse,v=(A*y-C*x)*inverse;
        s.mode+=dt*u; s.twist+=dt*v;
        s.modeRate=2.*u-s.modeRate; s.twistRate=2.*v-s.twistRate;
    }
    // A displacement + velocity norm keeps the indication alive at zero
    // crossings. The thresholds are synthetic, not a measured flutter speed.
    s.flutter=sat(std::sqrt(square(s.mode)+square(s.modeRate)/a+
                  square(s.twist)+square(s.twistRate)/d)/.080);
    if(ratio<=.8 && s.flutter<1.e-8)
        s.mode=s.modeRate=s.twist=s.twistRate=s.flutter=0.;
}
}

void Structure::update(const Flight& f,const double bending[2],double rollAcceleration,double h){
    if(failure!=None)return;
    // The sim's indicated speed is EAS. A separate true-speed ceiling
    // above 4 km models the declining high-altitude red line.
    static const double trueLimit=clean/std::sqrt(ship::sigma(4000.));
    vne=f.z<=4000.?clean:trueLimit*std::sqrt(ship::sigma(f.z));
    if(f.isGrob())vne=grob::speedLimit(f.z);
    const double design=f.isGrob()?grob::va:manoeuvre;
    const double red=f.isGrob()?grob::vne:clean;
    const double speed=f.ias;
    // Beyond the last tabulated altitude preserve a continuous 5 km/h
    // transition even if the true-speed ceiling falls below nominal VA.
    const double start=std::min(design,vne-5./3.6);
    const double fast=sat((speed-start)/(vne-start));
    const auto& d=f.surfaces;
    const double flap=smooth(0.,5.*rad,d.flap);
    const bool operating=d.gear>0. && d.gear<1.;
    vmax=vne;
    if(d.flap>.1*rad)vmax=std::min(vmax,manoeuvre);
    if(operating)vmax=std::min(vmax,gearSpeed);
    const double negative=ship::mix(2.65,1.5,fast);
    gMin=-negative*(1.-std::max(flap,d.brake));
    gMax=ship::mix(ship::mix(5.3,4.,std::max(fast,flap)),3.5,d.brake);

    // Signed force moments at each root. Inertial relief from wing
    // structure, water and roll acceleration opposes the panel loading.
    const double relief=f.g*gravity*(f.isGrob()?103.*3.69:60.*3.45+.5*f.ballast*2.8);
    const double roll=rollAcceleration*(f.isGrob()?1990.:1150.+5.25*f.ballast);
    root[0]=bending[0]-relief-roll;
    root[1]=bending[1]-relief+roll;
    // Keep a finite reverse-load capacity when the placard says zero.
    const double reverse=std::max(1.5,-gMin);
    auto demand=[&](double n){return n>=0.?n/gMax:-n/reverse;};
    const double nominal=f.isGrob()?12740.:5560.;
    load=std::max({demand(f.g),demand(root[0]/nominal),demand(root[1]/nominal)});
    warning=load>1. || f.g<gMin?Overload:None;
    Cause critical=Overload;
    auto component=[&](double stress,Cause cause,bool exceeded){
        if(stress>load){load=stress;critical=cause;}
        if(exceeded && (warning==None || critical==cause))warning=cause;
    };
    // Keep the specified travel within the pressure envelope throughout
    // the interpolation. VLO applies only while the gear is moving.
    const double control=std::max({std::abs(f.extra[3]),std::abs(f.extra[4]),std::abs(f.extra[6])});
    const double travel=1.-fast+fast/3.;
    component(std::min(control*square(speed/design),control/travel),Controls,control>travel);
    component(4.*d.gear*(1.-d.gear)*square(speed/gearSpeed),Gear,operating&&speed>gearSpeed);
    component(flap*square(speed/design),Flap,d.flap>.1*rad&&speed>manoeuvre);
    component(square(.90*speed/red),Speed,speed>vne);
    if(load>1.)warning=critical;

    // The second bending mode and torsional flutter model describe
    // the 18 m wing. Keep its parameters out of the TMG.
    if(!f.isGrob())elastic(*this,f,h);
    if(flutter>.10)warning=Flutter;
    // Explicit synthetic reserve curve. A static 1.5 x proof load
    // lasts over 3 s from pristine condition. Large excesses fail rapidly.
    const double excess=std::max(0.,load-1.);
    damage=sat(damage+h*(.27*square(square(2.*excess))+
                          500.*square(std::max(0.,excess-.5))));
    if(flutter>=1.){failure=Flutter;damage=1.;}
    else if(damage>=1.)failure=critical;
}

#include "Landing.hpp"
#include "TowControl.hpp"
#include "LaunchPlan.hpp"
#include "ElectricFlight.hpp"

void Flight::step(double dt,const Controls& c,const Land& land,const Weather& weather){
    if(crashed || landing.stopped || structure.failure!=Structure::None || dt<=0)return;
    // Bound the structural integration step. Time and all aerodynamic
    // history belong to the instance so replay is independent of rendering.
    if(dt>1./240.+1.e-10){
        int steps=int(std::ceil(dt*240.));
        for(int i=0;i<steps&&!crashed&&!landing.stopped;++i)step(dt/steps,c,land,weather);
        return;
    }
    if(isGrob())integrate<true>(dt,c,land,weather);
    else integrate<false>(dt,c,land,weather);
}

template<bool touring> void Flight::integrate(double dt,const Controls& c,const Land& land,const Weather& weather){
    using Wing=Planform<touring>;
    const auto& lattice=touring?touringLattice:aero::lattice;
    const double h=dt;
    const double density=ship::sigma(z),rho=rho0*density;
    if constexpr(touring)cgShift=tourer.load.shift();
    const double mass=touring?tourer.load.mass():ship::dryMass+ballast;
    const Axis position{x,y,z};
    if(y>34500.&&y<36440.&&x>=-35450.&&x< -32840.)
        launchLayout=airdrome::line::plan(weather).slot;
    Axis pull;
    if(tow.destination!=towing::None)pull=towing::advance(*this,land,weather,c,h);
    bool slipstream=tow.engaged()&&!tow.onWheel;
    towing::Wake wake(*this);
    auto sample=[&](Axis p){
        Wind a=weather.sample(land,p.x,p.y,p.z,time);
        Axis sampled{a.x,a.y,a.z};
        return slipstream?sampled+wake.at(p-position,tow.bank):sampled;
    };
    auto atmosphere=weather.sample(land,x,y,z,time);
    Axis centre{atmosphere.x,atmosphere.y,atmosphere.z};
    if(slipstream){
        Axis v=wake.at({},tow.bank);centre=centre+v;tow.wake=v.z;
    }
    surfaceWater(*this,atmosphere.rain,h);
    cabinAir(*this,weather,h);
    if constexpr(!touring)fes::advance(*this,c,land,weather,rho,h);
    if(!touring&&landing.rolling){
        Controls held=c;
        held.gear=1.;held.assist=0.;
        linkage(*this,held,h);
        fieldroll::advance(*this,land,position,centre,h);
        return;
    }
    Controls cmd=tow.destination==towing::None?c:towing::command(*this,c,h);
    if(tow.engaged()&&tow.onWheel){
        linkage(*this,cmd,h);
        towing::launchRoll(*this,land,centre,pull,cmd,h);
        return;
    }
    if constexpr(touring){
        if(time==0.||tourer.primeAir){
            tourer.primeAir=false;
            const bool ground=tourer.gear.ground;
            const double gamma=pitch-alpha;
            if(!ground){
                extra[0]=tas*std::cos(gamma)*std::sin(hdg)+centre.x;
                extra[1]=tas*std::cos(gamma)*std::cos(hdg)+centre.y;
                extra[2]=tas*std::sin(gamma)+centre.z;
                const Axis u{tas*std::cos(alpha),0,tas*std::sin(alpha)};
                bool save=flow.meanOnly;
                flow.meanOnly=true;
                for(int k=0;k<160;k++)solve<true>(*this,{u,u,u,u},rho,1./180.);
                flow.meanOnly=save;
            }
            extra[7]=centre.z;
        }
    }else if(time==0){
        tas=std::max(10.,tas);
        ias=tas*std::sqrt(density);
        double cl=2.*mass*gravity/(rho*ship::area*tas*tas);
        double gamma=-std::atan((.0100+.0100*square(cl))/cl);
        alpha=(2.761+9.94*(std::min(cl,1.48)-.70991))*rad;
        pitch=gamma+alpha;
        setAxes();
        extra[0]=tas*std::cos(gamma)*std::sin(hdg)+centre.x;
        extra[1]=tas*std::cos(gamma)*std::cos(hdg)+centre.y;
        extra[2]=tas*std::sin(gamma)+centre.z;
        extra[7]=centre.z;
        // Initialise the elastic, circulation and wake histories in
        // equilibrium. A first-frame control input still moves progressively.
        Axis u{tas*std::cos(alpha),0,tas*std::sin(alpha)};
        surfaces.elevator=trimPosition(c.trim);
        const bool frozen=flow.meanOnly;
        flow.meanOnly=true;
        for(int k=0;k<160;++k)solve<false>(*this,{u,u,u,u},rho,1./120.);
        flow.meanOnly=frozen;
    }
    auto body=[&](Axis v){return Axis{v.dot(forward),v.dot(right),-v.dot(up)};};
    auto world=[&](Axis a){return forward*a.x+right*a.y-up*a.z;};
    Axis vel{extra[0],extra[1],extra[2]};
    Axis left=sample(position-right*Wing::halfSpan+up*(Wing::height(Wing::halfSpan)+flexLeft));
    Axis rgt=sample(position+right*Wing::halfSpan+up*(Wing::height(Wing::halfSpan)+flexRight));
    // Unpack first-mode coordinates. Exterior view and contact use the
    // sum at the tip, but the two elastic shapes evolve independently.
    flexLeft-=structure.mode; flexRight-=structure.mode;
    Axis tail=sample(position-forward*(Wing::tailArm-cgShift)+up*Wing::tailHeight);
    Inflow flowAt{body(vel-centre),body(vel-left),body(vel-rgt),body(vel-tail),centre.z,left.z,rgt.z};
    // A short gust reaches the elevator and rudder after the wing.
    // Evaluate the actual eight panel centres. The independent fin sees
    // a lower slice than the horizontal tail in a steeply banked turn.
    Axis tailPanels[8],finWind{},planeWind{};
    for(int j=0;j<4;++j){
        double t=(j+.5)*.25,y=Wing::tailSpan*(t-.5);
        double z=Wing::finBottom+t*(Wing::tailHeight-Wing::finBottom);
        Axis a=sample(position+forward*(Wing::tailQuarter(y)+cgShift)+right*y+up*Wing::tailHeight);
        Axis b=sample(position+forward*(Wing::finQuarter(z)+cgShift)+up*z);
        planeWind=planeWind+a*.25;finWind=finWind+b*.25;
        tailPanels[j]=body(vel-a);
        tailPanels[4+j]=body(vel-b);
    }
    flowAt.tailPanels=tailPanels;
    finGust=relax(finGust,(finWind-centre).dot(right),10.,h);
    tailGust=relax(tailGust,(planeWind-centre).dot(up),10.,h);
    // Each strip samples ambient velocity at its quarter chord.
    // Resolve small-scale eddies across the span before integration.
    Axis local[count];
    double vertical[count];
    for(int i=0;i<count;++i){
        const auto& s=lattice.strip[i];
        double flex=(i&1)?flexRight:flexLeft;
        const double tip=structure.mode*Structure::shape(std::abs(s.y)/Wing::halfSpan);
        Axis p=position+forward*(s.x+cgShift)+right*s.y-up*(s.z-flex*s.flex-tip);
        Axis wind=sample(p);
        local[i]=body(vel-wind);
        vertical[i]=wind.z;
    }
    // Approximate the sharper shear at the edge of a core than the
    // smoothed atmospheric grid resolves. Apply an odd, bounded correction
    // to incident air only. A common vertical velocity gets no roll cue.
    // Equal changes with opposite sign preserve pair-mean incident wind.
    for(int i=0;i<count;i+=2){
        double delta=vertical[i+1]-vertical[i];
        double gain=.095*std::tanh(delta/.62);
        Axis change=body({0.,0.,gain});
        local[i]=local[i]+change;local[i+1]=local[i+1]-change;
        vertical[i]-=gain;vertical[i+1]+=gain;
    }
    flowAt.local=local;flowAt.vertical=vertical;
    airLift=centre.z;
    windEast=centre.x;windNorth=centre.y;
    extra[7]=relax(extra[7],centre.z,1.7,h);
    acrossFlow=relax(acrossFlow,(rgt-left).dot(up),8.,h);
    double transient=centre.z-extra[7];
    double hit=sat(.86*std::abs(transient)+.58*std::abs(tailGust)+.72*std::abs(finGust)+.32*std::abs(acrossFlow));
    airSurge=relax(airSurge,hit,hit>airSurge?10.:2.7,h);
    double rough=sat(2.9*std::abs((left-rgt).dot(up))+3.5*std::abs(transient));
    buffet=relax(buffet,rough,rough>buffet?15.:4.,h);
    alpha=std::atan2(flowAt.centre.z,flowAt.centre.x);
    beta=std::atan2(flowAt.centre.y,std::hypot(flowAt.centre.x,flowAt.centre.z));
    if constexpr(touring)grob::departure(*this,cmd,h);
    linkage(*this,cmd,h);
    double acceleration=0;
    if constexpr(touring){
        auto& engine=tourer.engine;
        const double before=engine.rpm;
        grob::engineStep(tourer,cmd.piston,flowAt.centre.x,z,rho,h);
        acceleration=(engine.rpm-before)*grob::engine_detail::rpmToRadians/h;
        tourer.incidence=alpha;
        tourer.densityAlt=z;
    }
    Loads loads=solve<touring>(*this,flowAt,rho,h);
    if constexpr(touring){
        grob::propulsion(loads,*this,acceleration);
        const double omega=tourer.engine.rpm*grob::engine_detail::rpmToRadians;
        const double sweep=std::max(0.,(omega-.5*h*acceleration)*h);
        grob::groundLoads(*this,land,c.piston,vel,loads,h,sweep);
        if(crashed)return;
        if(tourer.gear.brakeHold){
            // Static brake friction can react the weathercock moment.
            double hold=.65*.5*grob::track*(tourer.gear.load[0]+tourer.gear.load[1]);
            loads.moment.z-=std::clamp(loads.moment.z,-hold,hold);
            yawRate*=std::exp(-h*24.);
        }
    }else fes::load(motor,loads);
    if(tow.engaged())
        loads.apply(body(towing::hook(*this)-position),body(pull));
    specific=loads.force*(1./mass);moments=loads.moment;g=-specific.z/gravity;

    // Gravity split about the aerodynamic impulse. Rotate the velocity
    // with the normal part of that impulse so lift cannot create energy
    // solely through finite integration step size in a high-load pull-up.
    const Axis grav{0,0,-gravity},aeroAccel=world(specific);
    Axis air=vel-centre;
    double speed=std::max(.01,air.length());
    Axis direction=air*(1./speed);
    double along=aeroAccel.dot(direction);
    Axis normal=aeroAccel-direction*along;
    Axis mid=air+grav*(h*.5);
    Axis after=(mid+normal*h).unit()*(mid.length()+along*h)+grav*(h*.5);
    // Contact forces do work in ground coordinates. Use their actual
    // impulse even when the velocity relative to the airmass is zero.
    if constexpr(touring){
        if(tourer.gear.ground||speed<4.)after=air+(grav+aeroAccel)*h;
        if(tourer.gear.brakeHold&&
           std::hypot(aeroAccel.x,aeroAccel.y)<3.5){
            after.x=-centre.x;after.y=-centre.y;
        }
    }
    Axis next=after+centre,move=(vel+next)*(.5*h);

    // Euler's equations in principal axes. Ballast distributed over the
    // inner tanks increases roll and yaw inertia. Mid-rate attitude update
    // via exponential map with roundoff correction, including inverted flight.
    const Axis I=touring?grob::inertia(tourer.load):inertia(ballast);
    Axis rate{rollRate,pitchRate,yawRate};
    Axis half=rate+derivative(rate,moments,I)*(.5*h);
    Axis end=rate+derivative(half,moments,I)*h;
    rollRate=end.x;pitchRate=end.y;yawRate=end.z;
    Axis spin=world(half);
    double theta=h*spin.length(),ct=std::cos(theta),st=std::sin(theta);
    Axis axis=spin.unit();
    auto rotate=[&](Axis a){return a*ct+axis.cross(a)*st+axis*(axis.dot(a)*(1.-ct));};
    forward=rotate(forward).unit();up=rotate(right).cross(forward).unit();right=forward.cross(up);
    hdg=std::atan2(forward.x,forward.y);pitch=std::asin(std::clamp(forward.z,-1.,1.));bank=std::atan2(-right.z,up.z);
    double te=(move.z+(after.dot(after)-square(tas))/(2.*gravity))/h;
    if constexpr(touring){
        // During a powered climb the mechanical instrument senses vertical
        // speed. Fade back to energy compensation in gliding flight.
        te=ship::mix(te,move.z/h,smooth(1000.,9500.,tourer.engine.watts));
        if(tourer.gear.ground)te=0.;
    }
    vario=relax(vario,std::clamp(te,-40.,40.),1.6,h);
    // Mechanical indication only. Keep TE audio and recorder response.
    needle=relax(needle,vario,1.85,h);
    extra[0]=next.x;extra[1]=next.y;extra[2]=next.z;
    tas=after.length();climb=next.z;x+=move.x;y+=move.y;z+=move.z;time+=h;
    ias=tas*std::sqrt(ship::sigma(z));
    structure.update(*this,loads.bending,(end.x-rate.x)/h,h);
    flexLeft+=structure.mode;flexRight+=structure.mode;
    if(structure.failure!=Structure::None){crashed=true;return;}
    if constexpr(touring){
        fieldroll::strike(*this,land,position);
        return;
    }
    if(tow.engaged()&&z-tow.field<12.){
        double gap=fieldroll::gap(land,fieldroll::tyre(*this));
        if(gap<=0&&climb> -1.52&&surfaces.gear>.99&&
            fieldroll::wing(*this,land).clearance>0&&airdrome::paved(x,y)){
            z-=gap;tow.onWheel=true;return;
        }
    }
    fieldroll::touch(*this,land,position,centre);
    if(tow.engaged()&&(landing.rolling||crashed))towing::disconnect(*this,towing::Aborted);
}
