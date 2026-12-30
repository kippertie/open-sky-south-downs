#pragma once
#include "GrobAero.hpp"
#include "Landing.hpp"
#include "LaunchPlan.hpp"

namespace grob {
// SI tyre and spring model. Every contact is solved about the current
// loaded CG. There is no switch to a prescribed roll or take-off path.
inline constexpr double stiffness(int i){return i==2?38500.:118000.;}
inline constexpr double axleX(int i){return i==2?rearX:mainX;}
inline constexpr double axleY(int i){return (i==2?0.:i==0?-.5:.5)*track;}
inline constexpr double axleZ(int i){return i==2?rearZ:mainZ;}
inline constexpr double radius(int i){return i==2?rearR:mainR;}
inline Axis centreOfWheel(const Flight& f,int i){
    return fieldroll::point(f,axleX(i),axleY(i),axleZ(i));
}
inline double tyreGap(const Flight& f,const Land& land,int i){
    return fieldroll::gap(land,centreOfWheel(f,i))-radius(i);
}
inline double propGap(const Flight& f,const Land& land,double turn=0.){
    // At running speed report the clearance of the complete turning
    // disc if safely clear. When near terrain, cranking or stopped use
    // the actual pair of blades, with the same phase convention as Strike.
    const auto& e=f.tourer.engine;
    const Axis shaft=fieldroll::point(f,propellerX,0.,propellerZ);
    const auto grade=fieldroll::grade(land,shaft.x,shaft.y);
    const double a=f.right.z-grade.along(f.right),b=f.up.z-grade.along(f.up);
    if(e.rpm>=420.){
        const Axis low=(f.right*a+f.up*b).unit();
        const double disc=fieldroll::gap(land,shaft-low*(diameter*.5));
        if(disc>.02)return disc;
    }
    // Either blade may pass through the lowest point between steps.
    // Reduce the angle modulo a half-turn to get the closest point on
    // the swept arc. In particular, a parked horizontal blade stays high.
    const double mid=e.azimuth-turn*.5;
    const double delta=std::remainder(std::atan2(b,a)-mid,M_PI);
    const double az=mid+std::clamp(delta,-.5*turn,.5*turn);
    const Axis radial=f.right*std::cos(az)+f.up*std::sin(az);
    const double width=.033+.007*e.coarse+.014*e.feather;
    const Axis tip=radial*(diameter*.5-width);
    return std::min({fieldroll::gap(land,shaft)-.10,fieldroll::gap(land,shaft-tip)-width,
                     fieldroll::gap(land,shaft+tip)-width});
}
inline void rest(Flight& f,const Land& land){
    auto& state=f.tourer;
    auto& gear=state.gear;
    const double wt=state.load.mass()*g;
    gear.load[2]=wt*(mainX+f.cgShift)/(mainX-rearX);
    gear.load[0]=gear.load[1]=(wt-gear.load[2])*.5;
    gear.ground=true;
    for(int i=0;i<3;i++)gear.compression[i]=gear.load[i]/stiffness(i);
    f.pitch=.106;f.bank=0.;f.z=land.contactHeight(f.x,f.y)+.98;
    for(int k=0;k<7;k++){
        f.setAxes();
        double a=tyreGap(f,land,0)+gear.compression[0];
        double b=tyreGap(f,land,1)+gear.compression[1];
        double tail=tyreGap(f,land,2)+gear.compression[2];
        f.z-=(a+b)*.5;
        f.bank+=std::clamp((b-a)/track,-.04,.04);
        f.pitch+=std::clamp((tail-.5*(a+b))/(mainX-rearX),-.04,.04);
    }
    f.setAxes();
    state.wingClearance=f.z+height(0)-land.contactHeight(f.x,f.y);
    state.propClearance=propGap(f,land);
    f.landing.rolling=true;
    f.landing.surface=land.surface(f.x,f.y);
    f.ias=f.tas=f.vario=f.needle=0.;
    f.structure.vmax=f.structure.vne=speedLimit(f.z);
}

inline void groundLoads(Flight& f,const Land& land,const Demand& controls,Axis vel,
                        aero::Loads& loads,double dt,double turn){
    auto& state=f.tourer;
    auto& gear=state.gear;
    auto& l=f.landing;
    const bool wasDown=gear.ground;
    l.speed=std::hypot(vel.x,vel.y);
    gear.parked=controls.parking;
    gear.toe[0]=clamp01(controls.portBrake);
    gear.toe[1]=clamp01(controls.starboardBrake);
    const double steerLimit=(.60-.47*aero::smooth(6.,25.,l.speed));
    gear.steer=aero::relax(gear.steer,-steerLimit*(f.surfaces.rudder/(30.*rad)),14.,dt);
    const double agl=f.z-land.contactHeight(f.x,f.y);
    state.wingClearance=agl+height(0);
    state.propClearance=agl+propellerZ-diameter*.5;
    bool loaded=false,mains=false;
    state.tipClearance=state.wingClearance;
    const Axis spin=f.forward*f.rollRate+f.right*f.pitchRate-f.up*f.yawRate;
    auto body=[&](Axis a){return Axis{a.dot(f.forward),a.dot(f.right),-a.dot(f.up)};};
    if(agl<15.){
        state.propClearance=propGap(f,land,turn);
        if(state.propClearance<=0.||fieldroll::gap(land,fieldroll::point(f,.08,0.,-.475))<0.||
           fieldroll::gap(land,fieldroll::point(f,-tailArm,0.,tailHeight))<0.){
            fieldroll::fail(f,Contact::Terrain);return;
        }
        for(int side:{-1,1}){
            const double flex=side<0?f.flexLeft:f.flexRight;
            for(double y:{1.2,3.0,5.,7.,halfSpan}){
                const double z=height(y)+flexShape(y)*flex-.062*chord(y);
                auto p=fieldroll::point(f,quarter(y),side*y,z);
                state.tipClearance=std::min(state.tipClearance,fieldroll::gap(land,p));
                if(state.tipClearance<0.){
                    l.tip=side;
                    fieldroll::fail(f,Contact::Terrain,side);return;
                }
            }
        }
    }
    l.shock*=std::exp(-dt*5.);
    for(int i=0;i<3;++i){
        bool main=i<2;
        Axis point=centreOfWheel(f,i);
        const double stroke=agl<5.?radius(i)-fieldroll::gap(land,point):-1.;
        gear.compression[i]=std::max(0.,stroke);
        gear.load[i]=0.;
        if(stroke>=0.){
            const auto s=land.surface(point.x,point.y);
            if(main)l.surface=s;
            auto soil=fieldroll::ground(s);
            auto grade=fieldroll::grade(land,point.x,point.y);
            if(soil.speedLimit<=0.||grade.slope()>.19){
                fieldroll::fail(f,Contact::Surface);return;
            }
            const Axis normal=Axis{-grade.x,-grade.y,1.}.unit();
            const Axis r=point-Axis{f.x,f.y,f.z}-normal*(radius(i)-stroke);
            const Axis contact=vel+spin.cross(r);
            const double sink=-contact.dot(normal);
            auto straight=(f.forward-normal*normal.dot(f.forward)).unit();
            auto right=straight.cross(normal);
            const double a=main?0.:gear.steer;
            const Axis forward=straight*std::cos(a)+right*std::sin(a);
            right=forward.cross(normal);
            const double along=contact.dot(forward);
            const double slip=contact.dot(right);
            if(stroke>(main?.165:.108) || (gear.mainAir>0. && main &&
               (sink>soil.sinkLimit || std::abs(slip)>7.5 || l.speed>soil.speedLimit+2.))){
                fieldroll::fail(f,Contact::Hard);return;
            }
            if(main&&gear.mainAir>0.){
                l.sink=std::max(l.sink,sink);l.shock=std::max(l.shock,sink);
                if(gear.mainAir>1.)l.distance=0;
            }
            const double resistance=s==FieldSurface::Runway?.014:
                                    s==FieldSurface::Grass?.037:soil.rolling;
            const double bump=.004*soil.roughness*aero::smooth(.3,5.,l.speed)*
                             (std::sin(1.5*point.x-1.72*point.y)+.55*std::sin(2.91*point.x+.94*point.y));
            // Soft extension damping lets a wheel go light instead of
            // accelerating it downwards into an abrupt break in grade.
            const double damping=(main?8560.:2240.)*(sink<0?.55:1.);
            const double load=std::max(0.,stiffness(i)*(stroke+bump)+sink*damping);
            gear.load[i]=load;
            loaded=loaded||load>3.;
            mains=mains||(main&&load>3.);
            const double brake=main?(gear.parked?.96:gear.toe[i]):0.;
            const double grip=s==FieldSurface::Runway?.64:.47;
            const double lateral=grip*std::tanh(slip/(.23+.082*std::abs(along)));
            const double rolling=resistance*std::tanh(along/.24);
            const double braking=brake*grip*std::tanh(along/.17);
            const double share=std::max(1.,std::hypot(lateral,braking)/grip);
            Axis force=(normal-right*(lateral/share)-forward*(rolling+braking/share))*load;
            loads.apply(body(r),body(force));
            gear.spin[i]=aero::relax(gear.spin[i],along*(1.-.85*brake)/radius(i),66.,dt);
        }else{
            gear.spin[i]*=std::exp(-dt*(main&&gear.toe[i]>0.?18.:.65));
        }
        gear.angle[i]=std::remainder(gear.angle[i]+gear.spin[i]*dt,2.*M_PI);
    }
    gear.mainAir=mains?0.:gear.mainAir+dt;
    gear.ground=loaded;
    gear.brakeHold=gear.parked&&gear.load[0]>100.&&gear.load[1]>100.&&l.speed<.11;
    gear.airTime=loaded?0.:gear.airTime+dt;
    gear.groundTime=loaded?gear.groundTime+dt:0.;
    l.rolling=loaded;
    if(loaded)l.distance+=l.speed*dt;
    if(gear.airTime>.65)gear.departed=true;
    if(!loaded&&wasDown&&gear.departed&&l.sink>.4)l.bounced=true;
    if(gear.airTime>2.){l.sink=0.;l.bounced=false;}
    if(gear.departed&&!loaded)state.airDistance+=l.speed*dt;
}
}
