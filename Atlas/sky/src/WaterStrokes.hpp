#pragma once
#include "WaterCraftParts.hpp"

namespace activity::water::craft {
// All strokes are local to the hull. The same calculation drives the wet
// part of the blade, both hands, the seat and the ripples downstream.
inline double strokePhase(Variant v,uint32_t key,double clock){
    uint32_t salt=v==Variant::TouringKayak?92u:v==Variant::OpenCanoe?71u:v==Variant::Punt?5u:4u;
    return cycle(clock/spec(v).period+grain(key+salt),1.);
}
struct Stroke {
    Axis nearGrip,farGrip,tip,otherTip,collar;
    double twist;
};
inline Stroke scull(bool race,double span,double side,double phase){
    // The drive is shorter than the recovery. The sculler's feet are
    // fixed and the sliding seat travels towards the bow on the drive.
    double speed=race?.424:.462;
    double theta=M_PI*(phase<speed?phase/speed:1.+(phase-speed)/(1.-speed));
    double turn=(race?.184:.120)+(race?.810:.609)*std::cos(theta);
    double pressure=std::tanh(3.3*std::sin(theta));
    double bladeZ=.004-.196*pressure;
    double inner=race?.872:.629;
    double outer=race?1.903:1.256;
    Axis pin{race?-.135:-.048,side*(race?.791:.487*span),(race?.333:.384)-side*(race?.026:.008)};
    double sinZ=(bladeZ-pin.z)/outer;
    double cosZ=std::sqrt(std::max(.001,1.-sinZ*sinZ));
    Axis dir{std::sin(turn)*cosZ,side*std::cos(turn)*cosZ,sinZ};
    return {pin-dir*(inner-.052),pin-dir*inner,pin+dir*outer,{},pin,
            (1.-std::tanh(5.6*std::sin(theta)-.71))*.5};
}
inline Stroke stroke(Variant v,double L,double B,double side,double phase){
    if(v==Variant::SingleScull||v==Variant::RowingSkiff)return scull(v==Variant::SingleScull,B,side,phase);
    double t=tau*phase,c=std::cos(t),s=std::sin(t);
    if(v==Variant::TouringKayak){
        double pitch=.881*s,yaw=.418*c;
        Axis shaft{std::sin(yaw)*std::cos(pitch),std::cos(yaw)*std::cos(pitch),-std::sin(pitch)};
        Axis centre{-.087*L+.372+.03*std::sin(2.*t),.092*s,.716+.043*std::cos(2.*t)};
        return {centre+shaft*.325,centre-shaft*.325,centre+shaft*1.105,centre-shaft*1.105,{},-.411*c};
    }
    if(v==Variant::OpenCanoe){
        double station=side<0.?-.257:.236;
        Axis low{L*station+.201+.255*c,side*(.503-.023*s),.596-.163*s};
        Axis shaft=Axis{-.320*c+.061,-.681*side,.872}.unit();
        Axis high=low+shaft*.557,tip=low-shaft*.793;
        return {low,high,tip,{}, {},-.295*side*c};
    }
    // Pivoting the pole places the lower tip in the water to one side.
    // The pole slides back through the hands as it is lifted for recovery.
    Axis lower{-.373*L+.174+.16*c,side*(.51*B+.046),1.675-.074*s};
    Axis shaft=Axis{.139-.375*c,-.123*side,1.}.unit();
    double down=1.80+.453*s;
    return {lower,lower+shaft*.402,lower-shaft*down,lower+shaft*(3.65-down),{},side*.193*s};
}

inline double waterPhase(Variant v,double side){
    if(v==Variant::TouringKayak)return side>0.?.25:.75;
    if(v==Variant::OpenCanoe&&side>0.)return .25-.057;
    if(v==Variant::SingleScull||v==Variant::RowingSkiff)return .221;
    return .25;
}

inline Axis bladeLocation(Variant v,double L,double B,double side,double phase){
    auto a=stroke(v,L,B,side,phase);
    Axis tip=(v==Variant::TouringKayak&&side<0.)?a.otherTip:a.tip;
    if(v==Variant::Punt){
        Axis pole=a.nearGrip-tip;
        return tip+pole*std::clamp(-tip.z/pole.z,0.,1.);
    }
    return tip+(a.nearGrip-tip).unit()*.117;
}
} // namespace activity::water::craft
