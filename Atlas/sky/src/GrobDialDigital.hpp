#pragma once
#include "GrobDialLettering.hpp"
#include <cstdio>

namespace grobdials::detail {
constexpr Vec3 deviceBlack=rgb(0x0c1115),deviceTrim=rgb(0x283239);
constexpr Vec3 liquidCrystal=rgb(0x778854),lcdInk=rgb(0x172017);
constexpr Vec3 backlit=rgb(0xb8e4e9),screenInk=rgb(0x17262d);
constexpr double windowDepth=.072,screenDepth=.077;

inline void deviceButton(Mesh& m,Point p,double radius,bool rim=true){
    if(rim)disc(m,p,radius*1.18,windowDepth,rgb(0x343c41),12);
    disc(m,p,radius,windowDepth+.005,rgb(0x343c40),deviceBlack,12);
    disc(m,p,radius*.73,windowDepth+.009,rgb(0x869195),rgb(0x525c60),12);
}
inline void deviceWindow(Mesh& m,Point p,double w,double h){
    rect(m,p,w,h,windowDepth,rgb(0x39434a));
    rect(m,p,w-.033,h-.027,windowDepth+.003,rgb(0x10181d));
}
inline bool avionicsOn(const Flight& f){return sane(f.tourer.engine.volts)>9.5;}

inline double digitalVarioAngle(double v){return (267.5+12.55*std::clamp(v,-10.,10.))*deg;}
inline void digitalVarioFace(Mesh& m){
    // The bright crescent is an original vector face for the panel's
    // round electronic instrument. Motion is painted over the scale.
    disc(m,{},.827,.063,rgb(0x18242a),rgb(0x0b1116),48);
    arc(m,{},.645,.813,digitalVarioAngle(-10.),digitalVarioAngle(10.),windowDepth,backlit,36);
    for(int i=-20;i<=20;++i){
        const double a=digitalVarioAngle(i*.5);
        const bool major=i%4==0;
        index(m,a,major?.657:.684,.715,major?.013:.007,screenInk,screenDepth);
        if(major)numeral(m,radial(a,.761),std::abs(i/2),.075,screenInk,screenDepth,-a,1.03);
    }
    const Point top=radial(digitalVarioAngle(10.),.73),bottom=radial(digitalVarioAngle(-10.),.73);
    lettering(m,top+Point{-.032,.106},"+",.082,backlit,screenDepth);
    lettering(m,bottom+Point{-.019,-.106},"-",.082,backlit,screenDepth);
    lettering(m,{.045,.370},"OPEN SKY",.084,backlit,screenDepth,0.,.93);
    stripe(m,{-.465,-.184},{.486,-.184},.007,screenDepth,rgb(0x4a676c));
    for(double z:{-.29,.29}){
        const Point p{.786,z};
        const Rim profile[]={{.110,.099,deviceBlack},{.116,.120,rgb(0x242b30)},
                             {.103,.151,rgb(0x313b42)}};
        turned(m,p,profile,12,.065);
        disc(m,p,.103,.152,rgb(0x222b32),deviceBlack,12);
    }
    knob(m,{-.518,-.722},.092,.138);
}
inline void digitalVario(Mesh& m,const Flight& f){
    if(!avionicsOn(f)){
        lettering(m,{.015,-.035},"STANDBY",.093,grey,screenDepth);
        return;
    }
    const double v=std::clamp(british::knots(sane(f.needle)),-24.,24.);
    const double a=digitalVarioAngle(v);
    const Point u=radial(a),d=u.perp();
    const Vec3 colour=v<-.18?rgb(0xe2a75b):rgb(0x55c4dd);
    flatTri(m,u*.605,u*.721-d*.027,u*.721+d*.027,screenDepth+.010,colour);
    index(m,a,.728,.808,.026,colour,screenDepth+.010);
    char number[20];
    std::snprintf(number,sizeof number,"%+.1f",std::abs(v)<.05?0.:v);
    lettering(m,{.022,.083},number,.239,ivory,screenDepth,0.,.91);
    lettering(m,{.037,-.083},"VARIO  KT",.078,backlit,screenDepth);
    std::snprintf(number,sizeof number,"%.0f FT MSL",std::clamp(british::feet(sane(f.z)),-9999.,99999.));
    lettering(m,{.047,-.337},number,.103,ivory,screenDepth,0.,.89);
}

inline void trafficFace(Mesh& m){
    deviceWindow(m,{0,-.002},1.392,.631);
    lettering(m,{0,.468},"TRAFFIC",.110,soft,screenDepth);
    lettering(m,{0,-.536},"OPEN SKY",.091,grey,screenDepth);
    const Point rose{.016,.012};
    arc(m,rose,.056,.075,0.,2*pi,screenDepth,rgb(0x475c5d),20);
    for(int i=0;i<12;++i){
        const double a=2*pi*i/12.;
        const Point u=radial(a),d=u.perp();
        flatTri(m,rose+u*.274,rose+u*.189+d*.020,rose+u*.189-d*.020,screenDepth,rgb(0x36484a));
    }
    rect(m,{.471,0.},.325,.213,screenDepth,rgb(0x080d11));
    for(int i=0;i<4;++i)
        rect(m,{-.544,(i-1.5)*.112},.093,.063,screenDepth,rgb(0x263e33));
    knob(m,{-.483,-.693},.088,.134);
}
inline void traffic(Mesh& m,const Flight& f){
    const bool powered=avionicsOn(f);
    if(powered){
        for(int i=0;i<4;++i){
            const Point p{-.544,(i-1.5)*.112};
            rect(m,p,.110,.079,screenDepth+.003,rgb(0x224c39));
            rect(m,p,.070,.048,screenDepth+.004,rgb(0x55d68c));
        }
    }
    // The panel has no traffic receiver state. The lamps report local
    // instrument power and the traffic indicator remains in standby.
    lettering(m,{.469,0.},"--",.117,powered?rgb(0x95604b):grey,screenDepth+.003);
    lettering(m,{.480,-.211},powered?"STBY":"OFF",.067,soft,screenDepth+.002);
}

inline void transponderFace(Mesh& m){
    deviceWindow(m,{.013,.123},1.105,.333);
    lettering(m,{0,.483},"TRANSPONDER",.102,soft,screenDepth,0.,.92);
    lettering(m,{0,-.185},"OPEN SKY",.077,grey,screenDepth);
    lettering(m,{0,-.655},"IDENT",.082,soft,screenDepth);
    for(int i=-2;i<=2;++i)
        deviceButton(m,{i*.229,-.468},i==0?.053:.057);
    deviceButton(m,{-.591,.342},.049);
    deviceButton(m,{.591,.342},.049);
}
inline void transponder(Mesh& m,const Flight& f){
    if(!avionicsOn(f))return;
    rect(m,{.013,.123},1.036,.266,screenDepth-.001,liquidCrystal);
    lettering(m,{-.193,.133},"7000",.185,lcdInk,screenDepth+.001,0.,.85);
    lettering(m,{.338,.177},f.tourer.gear.ground?"STBY":"ALT",.090,lcdInk,screenDepth+.001);
    if(!f.tourer.gear.ground){
        const int fl=int(std::lround(std::clamp(british::feet(sane(f.z))/100.,0.,999.)));
        numeral(m,{.348,.066},fl,.088,lcdInk,screenDepth+.001);
    }
}

inline void radioFace(Mesh& m){
    deviceWindow(m,{0,.179},1.191,.349);
    lettering(m,{0,.489},"COM",.118,soft,screenDepth);
    lettering(m,{.061,-.540},"OPEN SKY",.086,grey,screenDepth);
    for(int side:{-1,1})
        for(double z:{-.044,-.245})deviceButton(m,{side*.642,z},.053);
    knob(m,{-.499,-.608},.128,.151);
    knob(m,{.499,-.608},.108,.143);
    lettering(m,{0,-.271},"VOL / SQ",.068,soft,screenDepth);
}
inline void radio(Mesh& m,const Flight& f){
    if(!avionicsOn(f))return;
    const Vec3 lcd=rgb(0x546250),marks=rgb(0x101c16);
    rect(m,{0,.179},1.121,.285,screenDepth-.001,lcd);
    stripe(m,{.036,.054},{.036,.308},.007,screenDepth+.001,marks);
    lettering(m,{-.257,.201},"122.8",.142,marks,screenDepth+.001,0.,.88);
    lettering(m,{.295,.203},"123.5",.128,marks,screenDepth+.001,0.,.87);
    lettering(m,{-.257,.091},"ACTIVE",.053,marks,screenDepth+.001,0.,.94);
    lettering(m,{.295,.093},"PRESET",.053,marks,screenDepth+.001,0.,.94);
}
}
