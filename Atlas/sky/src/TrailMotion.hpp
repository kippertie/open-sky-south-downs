#pragma once
#include "PathMotion.hpp"
#include "TrailAppearance.hpp"
namespace launchview {
#include "WingStride.hpp"
}

namespace trailfit {
inline pathmotion::Pace runPace(double travelled,double speed,double stature,uint32_t seed){
    const double length=std::clamp(1.68+(speed/stature-2.07)*.42+
                                  .106*(std::sin(seed*.2902)),1.49,2.40);
    double phase=pathmotion::cycle(travelled/(length*stature)+.397*seed+.121*std::sin(seed*.688));
    return {phase,length,(seed&1u)!=0};
}
inline pathmotion::Hiker jog(pathmotion::Pace gait,double chin,double yaw,pathmotion::Slope grade,
                            const pathmotion::Pair& shoes){
    using namespace pathmotion;
    constexpr double plant=.397;
    constexpr Knot roll[]={{0,-.117,.48},{.09,-.023,.61},{.18,.029,.49},{.30,.236,2.54},
        {plant,.692,4.89},{.532,.881,0.},{.691,.45,-3.42},{.86,-.121,-2.01},{1.,-.117,.48}};
    constexpr Knot pendulum[]={{0,0,0},{plant,0,0},{.48,.028,.56},{.56,.107,1.95},
        {.68,.405,3.72},{.81,.824,2.41},{.95,.988,.39},{1.,1.,0.}};
    constexpr Knot lift[]={{0,0,0},{plant,0,0},{.483,.085,1.02},{.600,.196,0.},
        {.735,.11,-.74},{.901,.053,-.43},{1.,0.,0.}};
    const double phase=cycle(gait.phase),theta=phase*2*pi;
    // The free running posture uses the same CMU sample as the launch
    // runner. Support and stride length are solved on the path plane.
    const auto lead=launchview::wingstride::sample(phase,1.);
    const double norm=std::hypot(1.,grade.fore),co=1./norm,si=grade.fore/norm,angle=std::atan(grade.fore);
    pathmotion::Hiker h{};
    auto& body=h.pose;
    body.hip={.52*lead.m[0]+.008*std::sin(theta),.025+.19*lead.m[1],0.};
    double z=.948-.026*std::cos(theta*2.-.62)+.20*lead.m[2]+.013*grade.fore;
    for(int i=0;i<2;++i){
        const double side=i?1.:-1.,p=h.u[i]=cycle(phase+i*.50);
        const auto& shoe=shoes[i];
        const double toe=h.ankleRoll[i]=curve(p,roll);
        const double air=h.clearance[i]=curve(p,lift);
        const double radius=shoe.at(shoe.support,toe);
        const double y=gait.length*(plant*.50-p+curve(p,pendulum))+
                    co*shoe.at(shoe.roll,toe)-si*(radius-shoe.support[Shoe::zero]);
        const double x=side*(.074+.114*air);
        const double reach=std::hypot(x-body.hip.x,y-body.hip.y);
        auto& leg=body.leg[i];
        leg.end={x,y,grade.level(x,y)+radius*norm+air-.002};
        leg.toe=toe-angle;
        leg.root=body.hip+V{side*.083,-side*.014*std::cos(theta),-.017};
        h.contact[i]=co*shoe.at(shoe.touch,toe)+si*radius;
        z=softMin(z,leg.end.z+std::sqrt(std::max(.027,.843*.843-reach*reach)),.012);
    }
    body.hip.z=z;
    body.chest=body.hip+V{.017*std::cos(theta),.152+.084*grade.fore,.493};
    body.neck=body.chest+V{0,.044,.052};
    body.head=body.neck+V{0,.061,.086};
    body.turn=yaw+.032*std::cos(theta-.27);
    body.tilt=chin+.047-.075*grade.fore+.023*std::sin(theta*2.);
    body.curl=.62;
    for(int i=0;i<2;++i){
        const double side=i?1.:-1.,a=theta+i*pi;
        auto& leg=body.leg[i];
        leg.root.z+=z;
        leg.joint=launchview::joint(leg.root,leg.end,.436,.420,{side*.12,1.,.061});
        auto& arm=body.arm[i];
        arm.root=body.chest+V{side*.175,.031*std::sin(a),-.041};
        const auto motion=launchview::wingstride::sample(phase+.5*i,1.);
        const V rear=launchview::mix(V{side*.20,-.36*std::cos(a+.328),-.90}.unit(),motion.upper(side),.62);
        const V wrist=launchview::mix(V{-side*.14,.89+.30*std::sin(a+.691),.23+.43*std::cos(a-.10)}.unit(),
                                     motion.lower(side),.62);
        arm.joint=arm.root+rear.unit()*.311;
        arm.end=arm.joint+wrist.unit()*.262;
        arm.along=(arm.end-arm.joint).unit();
        arm.palm={-side,.22,.075};
    }
    return h;
}
// Retarget only the lateral part of the captured arm swing. The poles
// and any wave are solved afterwards, using the fitted upper arm roots.
// Scanned garments keep their original rig and measurements.
inline void fitArms(launchview::Pose& pose,Figure fit,bool running){
    for(int i=0;i<2;i++){
        const double s=i?1.:-1.;
        auto& arm=pose.arm[i];
        Axis upper=(arm.joint-arm.root).unit(),lower=(arm.end-arm.joint).unit();
        arm.root.x=pose.chest.x+s*fit.pivot;
        arm.root.z+=.003;
        // Near the hip the upper and lower arm stay clear of the cloth.
        // At a run the forearm can cross in front of the ribs.
        const double width=fit.waist+.049+(running?.009:.004);
        const double minimum=(width-fit.pivot-.019*std::abs(upper.y))/.311;
        upper.x=s*std::clamp(std::max(minimum,upper.x*s*.74),.054,running?.249:.197);
        arm.joint=arm.root+upper.unit()*.311;
        if(running){
            lower.x=.82*lower.x-s*.046;
        }else{
            const double y=arm.joint.y+lower.y*.262-pose.hip.y;
            const double limit=(fit.pelvis+.043-.08*std::min(1.,std::abs(y)*2.67)
                                 -s*(arm.joint.x-pose.hip.x))/.262;
            lower.x=s*std::clamp(std::max(limit,s*lower.x),-.24,.179);
        }
        arm.along=lower.unit();
        arm.end=arm.joint+arm.along*.262;
    }
}
// The elbow trails the wrist. A little movement stays in the forearm,
// but the hand does not swing right back past the hip on every stride.
inline void holdLine(launchview::Pose& pose,double phase){
    const double u=phase*2.*pathmotion::pi;
    auto& arm=pose.arm[1];
    const Axis target=pose.chest+Axis{.268+.009*std::sin(u),.269+.041*std::sin(u+.491),-.429+.034*std::cos(u)};
    const auto bend=launchview::joint(arm.root,target,.311,.262,{.433,-1.02,-.651});
    arm.joint=arm.root+(bend-arm.root).unit()*.311;
    arm.end=arm.joint+(target-arm.joint).unit()*.262;
    arm.along=(arm.end-arm.joint).unit();
    arm.palm={-1.,.29,.083};
}
struct Pole {pathmotion::V tip,grip,axis;bool planted;};
inline Pole pole(pathmotion::Hiker& h,pathmotion::Pace pace,pathmotion::Slope grade,int i){
    using namespace pathmotion;
    constexpr double hold=.53;
    const double side=i?1.:-1.,u=cycle(pace.phase+(i?.5:0.)+.115);
    const double stroke=u<=hold?0.:ease(hold,1.,u);
    const double lift=u<=hold?0.:.10*std::sin(pi*stroke);
    const double x=side*(.276+.06*stroke),y=pace.length*(.31-u+stroke)-.082;
    const V tip{x,y,grade.level(x,y)+lift+.011};
    const V direction=V{-side*.072, .24+.46*u-.58*stroke,.96}.unit();
    const V target=tip+direction*1.124;
    auto& a=h.pose.arm[i];
    // The grip and the hand use the same frame. Account for the
    // volume of the palm between wrist and stick as the shaft leans.
    const V across=V{0,1,0}.cross(direction).unit();
    const V forward=direction.cross(across);
    const V offset=(across*(side*.044)-forward*.043-direction*.055)*.926;
    const V adjusted=target+offset;
    a.joint=launchview::joint(a.root,adjusted,.311,.262,{side*.36,-.76,-1.03});
    a.joint=a.root+(a.joint-a.root).unit()*.311;
    a.end=a.joint+(adjusted-a.joint).unit()*.262;
    const V grip=a.end-offset;
    const auto shaft=(grip-tip).unit();
    a.along=(forward*.7445+shaft*.6676).unit();
    a.palm=across*(-side);
    return {tip,grip,(grip-tip).unit(),u<=hold};
}
} // namespace trailfit
