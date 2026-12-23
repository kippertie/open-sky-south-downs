#pragma once
#include <algorithm>
#include <cmath>

// Reference geometry of the synthetic flapped 18 m. Metres, radians. Body
// origin is the dry reference CG, X forward, Y starboard. Heights here are
// positive UP. Add cgShift to X before resolving loads about the actual CG.
// Solver reference surfaces. The external JM loft is in JMMould.hpp.
namespace ship {
constexpr double rad=0.017453292519943295;
constexpr double halfSpan=9., span=18., area=10.5, dryMass=365.;
// Modelled loss of laminar run with a fully wetted leading edge. Shared
// with the computer's energy calculation. Distinct from internal ballast.
constexpr double wetProfileCd=.004;
// ISA troposphere density ratio. The indicated-speed channel uses EAS.
inline double sigma(double h){ return std::pow(1.-2.25577e-5*std::clamp(h,-500.,11000.),4.25588); }
constexpr double nose=2.27, length=6.68, tailArm=4.02, tailSpan=2.58;
constexpr double tailHeight=1.31, finBottom=-.09;
constexpr double flapStart=.30, aileronStart=4.50, aileronEnd=8.80;
constexpr double brakeStart=1.125, brakeEnd=3.375;
constexpr double wingHinge=.76, tailHinge=.67, finHinge=.63;
inline double mix(double a,double b,double t){ return a+(b-a)*t; }
inline double eta(double y){ return std::min(1.,std::abs(y)/halfSpan); }
inline double chord(double y){
    double s=eta(y)*16.;
    // Breaks coincide with strip edges. Integral over both sides = 10.50 m².
    if(s<6.) return mix(.8044444444444444,.69,s/6.);
    if(s<11.)return mix(.69,.51,(s-6.)/5.);
    if(s<14.)return mix(.51,.35,(s-11.)/3.);
    return mix(.35,.21,(s-14.)/2.);
}
inline double quarter(double y){
    double u=eta(y); return .130-.102*u-.340*u*u*u*u;
}
inline double height(double y){
    double u=eta(y); return .067+.45*u+.055*u*u*u*u;
}
inline double incidence(double y){ double u=eta(y); return (2.2-2.65*u*u)*rad; }
inline double flexShape(double y){ double u=eta(y);return u*u*(1.5-.5*u); }
inline double tailChord(double y){return mix(.48,.29,std::min(1.,std::abs(y)*2/tailSpan));}
inline double tailQuarter(double y){return -tailArm-.080*std::min(1.,std::abs(y)*2/tailSpan);}
inline double finEta(double h){return std::clamp((h-finBottom)/(tailHeight-finBottom),0.,1.);}
inline double finChord(double h){return mix(.97,.48,finEta(h));}
inline double finQuarter(double h){return mix(-3.59,-3.99,finEta(h));}
// Main wheel rotates a quarter turn about a fixed trunnion. The doors
// lead the tyre out of the well. Both contact and rendering use this path.
constexpr double gearPivotX=.2265, gearPivotZ=-.2235;
inline double gearAngle(double g){ return 90.*rad*std::clamp((g-.17)/.83,0.,1.); }
inline double gearAxleX(double g){
    double a=gearAngle(g);return gearPivotX-.2365*std::cos(a)-.0765*std::sin(a);
}
inline double gearAxleZ(double g){
    double a=gearAngle(g);return gearPivotZ+.0765*std::cos(a)-.2365*std::sin(a);
}
// Differential flaperons. Positive stick commands right bank. Angles
// are trailing edge down, or right for the rudder. The dry trim setting
// is an offset, so the pilot can run into the actual elevator stops.
inline double flapAngle(int index){return 5.*rad*std::clamp(index,-1,3);}
inline double flaperon(double flap,double stick,bool starboard){
    if(starboard)return .83*flap-rad*stick*(stick>0?21.:14.);
    return .83*flap+rad*stick*(stick>0?14.:21.);
}
inline double elevator(double trimAngle,double pull){
    return std::clamp(trimAngle-pull*rad*(pull>0?17.5:15.),-24.*rad,16.*rad);
}
inline double rudder(double pedal){return pedal*(30.*rad);}
}
