#pragma once
#include "GrobDialLettering.hpp"
#include "GrobDialDigital.hpp"

namespace grobdials {
enum class Type {
    Airspeed, Altitude, Variometer, Turn, Attitude, Heading, Tach,
    Fuel, OilPressure, OilTemperature, HeadTemperature, Voltage, Hours, Clock, Manifold,
    Blank, OutsideTemperature, DigitalVariometer, Traffic, Transponder, Radio
};

namespace detail {
constexpr double knots=3600./1852.;
constexpr double feet=1./.3048;
inline double airspeedAngle(double speed){
    // The photographed ASI lays the wide low-speed sweep on the outside
    // and the continuation on the inside. Angles are clockwise from top.
    constexpr double dial[]={165.,179.,198.,225.,272.,338.,395.,429.,452.,
                             480.,510.,539.,568.,598.,626.,651.,676.};
    const double value=std::clamp(speed*.10,0.,16.);
    const int i=std::min(15,int(value));
    return (dial[i]+(dial[i+1]-dial[i])*(value-i))*deg;
}
inline double airspeedRadius(double speed){
    return .815-.158*std::clamp((speed-47.)/26.,0.,1.);
}
inline double varioAngle(double v){return (-90.+15.*std::clamp(v,-10.,10.))*deg;}

struct Sweep {
    double low,high,from,to;
    double angle(double v)const{
        double t=std::clamp((v-low)/(high-low),0.,1.);
        return (from+(to-from)*t)*deg;
    }
};
struct Gauge {
    Sweep sweep;
    int intervals,majorEvery;
    std::string_view title,unit;
};
constexpr Gauge tach{{0.,40.,-113.,113.},40,10,"RPM","X 100"};
constexpr Gauge fuel{{0.,100.,-107.,107.},20,5,"FUEL","LITRES"};
constexpr Gauge oilPressure{{0.,6.,-108.,108.},12,2,"OIL PRESS","BAR"};
constexpr Gauge oilTemp{{40.,140.,-108.,108.},10,2,"OIL TEMP","^C"};
constexpr Gauge headTemp{{50.,300.,-109.,109.},10,2,"CYL HEAD","^C"};
constexpr Gauge volts{{8.,16.,-108.,108.},16,4,"VOLTS","DC"};
constexpr Gauge manifold{{5.,35.,-112.,112.},30,5,"MANIFOLD","IN HG"};
constexpr Gauge outsideTemp{{-30.,40.,-74.,120.},14,2,"OUTSIDE","^C"};

inline void strip(Mesh& m,double a,double b,Vec3 c,double inner=.829,double outer=.854){
    arc(m,{},inner,outer,a,b,inkDepth+.002,c);
}
inline void limit(Mesh& m,double a,Vec3 c,double width=.033){
    index(m,a,.782,.855,width,c,inkDepth+.004);
}
inline void airspeedFace(Mesh& m){
    auto band=[&](double lo,double hi,Vec3 colour,double width,double depth){
        const int segments=int(std::ceil((hi-lo)*1.6));
        for(int i=0;i<segments;++i){
            const double v=lo+(hi-lo)*i/segments,w=lo+(hi-lo)*(i+1)/segments;
            const double a=airspeedAngle(v),b=airspeedAngle(w),r=airspeedRadius(v),s=airspeedRadius(w);
            flatQuad(m,radial(a,r-width),radial(b,s-width),radial(b,s),radial(a,r),depth,colour);
        }
    };
    band(0.,160.,rgb(0x687275),.007,inkDepth);
    // Knots converted from the published indicated limits.
    band(83./1.852,170./1.852,green,.023,inkDepth+.002);
    band(170./1.852,240./1.852,gold,.025,inkDepth+.002);
    for(int n=0;n<=160;n+=5){
        if(n>0&&n<20)continue;
        const bool major=n%10==0;
        const double a=airspeedAngle(n),r=airspeedRadius(n);
        const double length=n<53?(major?.047:.023):(major?.082:.047);
        index(m,a,r-length,r,major?.021:.013,major?ink:soft,inkDepth+.003);
    }
    for(int n:{30,40,60,80,100,120,140,160}){
        const double a=airspeedAngle(n),r=airspeedRadius(n)-(n<53?.099:.175);
        Point offset{};
        if(n==30)offset={-.040,-.028};
        if(n==40)offset={0,.048};
        numeral(m,radial(a,r)+offset,n,n<53?.104:.141,ink,inkDepth+.004,0.,.88);
    }
    const auto mark=[&](double v,Vec3 c,double width){
        const double speed=v/1.852,a=airspeedAngle(speed),r=airspeedRadius(speed);
        index(m,a,r-.090,r+.009,width,c,inkDepth+.005);
    };
    mark(240,red,.039);mark(110,blue,.021);
    const double approach=115./1.852;
    const Point u=radial(airspeedAngle(approach)),t=u.perp();
    const double r=airspeedRadius(approach);
    flatTri(m,u*(r+.018),u*(r-.059)+t*.033,u*(r-.059)-t*.033,inkDepth+.007,gold);
    lettering(m,{.237,.195},"AIR SPEED",.077,soft,inkDepth,0.,.92);
    lettering(m,{.237,.083},"KNOTS",.086);
}
inline void altitudeFace(Mesh& m){
    for(int i=0;i<50;++i){
        const double a=2*pi*i/50.;
        const bool major=i%5==0;
        index(m,a,major?.746:.782,.834,major?.025:.015,ink);
        if(major)numeral(m,radial(a,.630),i/5,.173);
    }
    lettering(m,{0,.242},"ALT",.133);
    lettering(m,{-.041,-.353},"FEET",.109);
    const Point window{.329,-.156};
    rect(m,window,.379,.168,faceDepth+.001,rgb(0x637479));
    rect(m,window,.352,.142,faceDepth+.002,rgb(0x0d1417));
    lettering(m,window,"1013",.092,ink,inkDepth+.001);
    lettering(m,{.329,-.277},"HPA",.066,grey);
    knob(m,{-.618,-.616},.099,.142);
}
inline void variometerFace(Mesh& m){
    for(int i=-20;i<=20;++i){
        const double v=i*.5,a=varioAngle(v);
        const bool primary=i%4==0;
        index(m,a,primary?.734:i%2==0?.760:.790,.837,
              primary?.024:i%2==0?.017:.012,primary?ink:soft);
        if(primary)numeral(m,radial(a,.628),std::abs(i/2),.152);
    }
    lettering(m,{.063,.232},"VARIO",.119);
    lettering(m,{.064,-.220},"KNOTS",.104);
    lettering(m,{-.319,.338},"+",.101,soft);
    lettering(m,{-.319,-.326},"-",.101,soft);
}
inline void engineFace(Mesh& m,const Gauge& g){
    for(int i=0;i<=g.intervals;++i){
        const double x=g.sweep.low+(g.sweep.high-g.sweep.low)*i/g.intervals;
        const bool major=i%g.majorEvery==0;
        const double a=g.sweep.angle(x);
        index(m,a,major?.720:.770,.825,major?.023:.016,major?ink:soft);
        if(major)numeral(m,radial(a,.597),int(std::lround(x)),.146,ink,inkDepth,0.,.83);
    }
    lettering(m,{0,-.378},g.title,.134,ink,inkDepth,0.,.93);
    lettering(m,{0,-.568},g.unit,.104,soft);
}
inline void engineMarkings(Mesh& m,Type type){
    auto range=[&](const Gauge& g,double a,double b,Vec3 colour){
        strip(m,g.sweep.angle(a),g.sweep.angle(b),colour,.828,.852);
    };
    switch(type){
        case Type::Tach:
            range(tach,9.,30.,green);
            range(tach,30.,34.,gold);
            limit(m,tach.sweep.angle(34.),red,.032);
            engineFace(m,tach);
            break;
        case Type::Fuel:
            range(fuel,0.,10.,red);
            engineFace(m,fuel);
            break;
        case Type::OilPressure:
            range(oilPressure,3.,5.,green);
            limit(m,oilPressure.sweep.angle(1.),red,.026);
            limit(m,oilPressure.sweep.angle(5.),red,.026);
            engineFace(m,oilPressure);
            break;
        case Type::OilTemperature:
            range(oilTemp,50.,120.,green);
            limit(m,oilTemp.sweep.angle(120.),red);
            engineFace(m,oilTemp);
            break;
        case Type::HeadTemperature:
            limit(m,headTemp.sweep.angle(250.),red);
            engineFace(m,headTemp);
            break;
        case Type::Voltage:
            range(volts,12.,14.5,green);
            engineFace(m,volts);
            break;
        case Type::Manifold:
            engineFace(m,manifold);
            break;
        case Type::OutsideTemperature:
            engineFace(m,outsideTemp);
            break;
        default:break;
    }
}

inline double ballLine(double x){return -.522+.45*x*x;}
inline void ballTube(Mesh& m,double halfLength,double height,double depth,Vec3 colour){
    constexpr int steps=16;
    for(int i=0;i<steps;++i){
        const double a=halfLength*(2.*i/steps-1.),b=halfLength*(2.*(i+1)/steps-1.);
        const Point l{a,ballLine(a)},r{b,ballLine(b)},up{0,height*.5};
        flatQuad(m,l-up,r-up,r+up,l+up,depth,colour);
    }
}
inline void turnFace(Mesh& m){
    for(int side:{-1,1}){
        index(m,side*14*deg,.721,.770,.027,grey);
        index(m,side*26*deg,.687,.807,.060,ivory);
    }
    index(m,0.,.737,.815,.037,ivory);
    lettering(m,{0,-.748},"2 MIN",.097,soft);
    ballTube(m,.498,.157,.039,rgb(0x080d10));
    ballTube(m,.469,.118,.045,rgb(0x354047));
    ballTube(m,.455,.084,.046,rgb(0x253036));
    for(double x:{-.108,.108}){
        const Point p{x,ballLine(x)};
        stripe(m,p+Point{0,-.081},p+Point{0,.080},.025,.087,rgb(0xd6d8c7));
    }
}
constexpr double horizonRadius=.765;
inline void attitudeFace(Mesh& m){
    for(int n:{0,10,20,30,45,60}){
        for(int turn:{-1,1}){
            if(n==0&&turn==1)continue;
            const bool longTick=n==0||n==30||n==60;
            index(m,pi+turn*n*deg,longTick?.774:.803,.846,longTick?.029:.020,
                  longTick?ivory:soft,.105);
        }
    }
    index(m,-90.*deg,.775,.843,.030,ink,.105);
    index(m,90.*deg,.775,.843,.030,ink,.105);
    knob(m,{-.659,-.546},.122,.178);
    knob(m,{.638,-.569},.122,.174);
}
inline void headingFace(Mesh& m){
    knob(m,{-.603,-.623},.105,.139);
    // Fixed index above the moving compass card.
    flatTri(m,{-.038,.847},{0,.757},{.038,.847},.110,gold);
}
inline Mesh compassCard(){
    Mesh m;
    disc(m,{},.829,.047,rgb(0x303b42),rgb(0x1a2229),44);
    arc(m,{},.810,.835,0.,2*pi,.056,rgb(0x404c54),44);
    constexpr std::array<std::string_view,12> names={"N","3","6","E","12","15","S","21","24","W","30","33"};
    for(int i=0;i<72;++i){
        const double a=i*5*deg;
        const bool main=i%6==0,half=i%2==0;
        index(m,a,main?.692:half?.738:.760,.802,main?.022:half?.017:.012,main?ink:soft,.062);
        if(main)lettering(m,radial(a,.580),names[i/6],i%18==0?.177:.145,
                          i%18==0?ivory:ink,.061,-a);
    }
    return m;
}

inline constexpr double hourPlace(int digit){return (digit-2)*.155+(digit==4?.020:0.);}
inline void hoursFace(Mesh& m){
    lettering(m,{0,.361},"ENGINE",.154);
    lettering(m,{0,-.363},"HOURS",.152,ink);
    lettering(m,{.350,-.527},"1/10",.085,soft);
    rect(m,{.015,.005},.870,.265,.043,rgb(0x5c6467));
    rect(m,{.015,.005},.828,.230,.044,rgb(0x07090b));
    for(int i=0;i<5;++i){
        const Vec3 base=i==4?rgb(0xc8c2a7):rgb(0x2b3034);
        const Vec3 shine=i==4?rgb(0xdedbc7):rgb(0x3b4145);
        rect(m,{hourPlace(i),.004},.138,.201,.046,base);
        rect(m,{hourPlace(i),.035},.136,.124,.047,shine);
        rect(m,{hourPlace(i),-.076},.136,.025,.047,scaled(base,.72));
    }
    disc(m,{.248,-.060},.012,.054,ivory,8);
}
inline void clockFace(Mesh& m){
    for(int i=0;i<60;++i){
        const double a=2*pi*i/60.;
        const bool major=i%5==0;
        index(m,a,major?.747:.789,.833,major?.026:.013,major?ink:soft);
        if(major)numeral(m,radial(a,.619),i==0?12:i/5,.163);
    }
    lettering(m,{0,-.299},"ELAPSED",.112,ink,inkDepth,0.,.92);
    knob(m,{.607,-.628},.089,.131);
}

inline Mesh fixedFace(Type type){
    Mesh m;
    if(type==Type::Blank){
        const Rim plate[]={{.995,-.016,rgb(0x0a0d0e)},{1.,.025,rgb(0x121619)},
                           {.974,.049,rgb(0x181d20)}};
        turned(m,{},plate,40,.060);
        disc(m,{},.974,.049,rgb(0x13171a),rgb(0x0c1013),40);
        return m;
    }
    const bool small=type==Type::Fuel||type==Type::OilPressure||type==Type::OilTemperature||
                     type==Type::HeadTemperature||type==Type::Voltage||type==Type::Hours||type==Type::Manifold;
    const Case c=small?Case::Engine:type==Type::Clock?Case::Clock:
        type>=Type::DigitalVariometer?Case::Digital:
        type==Type::Heading||type==Type::Attitude?Case::Gyro:Case::Flight;
    casing(m,c);
    switch(type){
        case Type::Airspeed:airspeedFace(m);break;
        case Type::Altitude:altitudeFace(m);break;
        case Type::Variometer:variometerFace(m);break;
        case Type::Turn:turnFace(m);break;
        case Type::Attitude:attitudeFace(m);break;
        case Type::Heading:headingFace(m);break;
        case Type::Hours:hoursFace(m);break;
        case Type::Clock:clockFace(m);break;
        case Type::DigitalVariometer:digitalVarioFace(m);break;
        case Type::Traffic:trafficFace(m);break;
        case Type::Transponder:transponderFace(m);break;
        case Type::Radio:radioFace(m);break;
        default:engineMarkings(m,type);break;
    }
    return m;
}
}
}
