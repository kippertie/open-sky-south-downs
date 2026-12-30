#pragma once
#include "GrobDialFaces.hpp"

namespace grobdials::detail {
inline double revolutions(double value,double period){
    return (2*pi/period)*std::fmod(value,period);
}
inline void airspeed(Mesh& m,const Flight& f){
    needle(m,airspeedAngle(sane(f.ias)*knots),{.795,.229,.060,handDepth,ivory});
    cap(m,rgb(0x41484b),.090,.094);
}
inline void altitude(Mesh& m,const Flight& f){
    const double ft=sane(f.z)*feet;
    const double tip=revolutions(ft,100000.);
    const Point p=radial(tip),w=p.perp();
    stripe(m,p*.115,p*.758,.020,.052,rgb(0x697472));
    flatTri(m,p*.746,p*.833-w*.038,p*.833+w*.038,.057,soft);
    needle(m,revolutions(ft,10000.),{.558,.145,.111,.070,rgb(0xd9dfcb)});
    needle(m,revolutions(ft,1000.),{.798,.210,.059,.092,ivory});
    cap(m,rgb(0x4c575b),.113,.090);
}
inline void variometer(Mesh& m,const Flight& f){
    needle(m,varioAngle(sane(f.needle)*knots),{.795,.214,.054,handDepth,ivory});
    cap(m,rgb(0x3e484d),.087,.081);
}
inline void turnIndicator(Mesh& m,const Flight& f){
    const double bank=sane(f.bank),pitch=sane(f.pitch);
    const double turn=(sane(f.pitchRate)*std::sin(bank)+sane(f.yawRate)*std::cos(bank))/
                      std::max(.24,std::cos(pitch));
    const double a=std::clamp(turn/(3.*deg)*26.,-50.,50.)*deg;
    needle(m,a,{.741,.120,.118,.077,ivory});
    cap(m,rgb(0x252b2f),.096,.075);
    const double slip=std::atan2(-sane(f.specific.y),std::max(2.,-sane(f.specific.z,-9.8)));
    const double x=std::clamp(slip*.74,-.366,.366);
    const Point pos{x,ballLine(x)};
    disc(m,pos,.066,.071,rgb(0xb7b8ac),rgb(0x636961),16);
    disc(m,pos+Point{-.014,.022},.030,.076,rgb(0xf5f3da),rgb(0xa9ada0),12);
}
inline double artificialPitch(double pitch){
    return std::clamp(1.38*pitch,-pi*.5,pi*.5);
}
inline void attitudeIndicator(Mesh& m,const Flight& f){
    const double pitch=sane(f.pitch),bank=sane(f.bank);
    const Rotation roll(bank);
    const double horizon=-horizonRadius*std::sin(artificialPitch(pitch));
    auto half=[](double z){return std::sqrt(std::max(0.,horizonRadius*horizonRadius-z*z));};
    // A finite round horizon drum. Insert the exact horizon height into
    // the mesh so that the interface between sky and earth stays sharp.
    std::array<double,24> rows{};
    int count=0;
    for(int i=0;i<=20;++i)rows[count++]=horizonRadius*std::sin(pi*(i/20.-.5));
    if(std::abs(horizon)<horizonRadius-.000001)rows[count++]=horizon;
    std::sort(rows.begin(),rows.begin()+count);
    constexpr double cross[]={-1.,-.49,0.,.49,1.};
    for(int row=0;row+1<count;++row){
        const double lo=rows[row],hi=rows[row+1],l=half(lo),h=half(hi);
        if(hi-lo<1.e-6)continue;
        const bool sky=(lo+hi)*.5>=horizon;
        auto bearing=[&](double x,double z){
            const Point p=roll({x,z});
            const double edge=std::clamp((p.dot(p)/horizonRadius/horizonRadius-.30)*1.13,0.,1.);
            const double band=std::clamp(std::abs(z-horizon)/1.10,0.,1.);
            const Vec3 a=sky?rgb(0x7da7c8):rgb(0x66604b);
            const Vec3 b=sky?rgb(0x2a578c):rgb(0x28251e);
            const Vec3 c=scaled(mix(a,b,band),1.-edge*.30);
            const Axis n=Axis{p.x*.14,-1.,p.z*.14}.unit();
            return vertex(point(p,.055+.011*(1.-edge)),n,c);
        };
        for(int i=0;i<4;++i){
            const Vertex a=bearing(cross[i]*l,lo),b=bearing(cross[i+1]*l,lo);
            const Vertex c=bearing(cross[i+1]*h,hi),d=bearing(cross[i]*h,hi);
            if(l<1.e-5)triangle(m,a,c,d);
            else if(h<1.e-5)triangle(m,a,b,c);
            else quad(m,a,b,c,d);
        }
    }
    const double horizonHalf=half(std::abs(horizon)+.010)-.008;
    if(horizonHalf>.015)
        stripe(m,roll({-horizonHalf,horizon}),roll({horizonHalf,horizon}),.020,.074,ivory);
    for(int n=-85;n<=85;n+=5){
        if(n==0||(std::abs(n)>30&&n%10!=0))continue;
        const double theta=1.38*(n*deg-pitch);
        if(std::abs(theta)>1.09)continue;
        const double z=horizonRadius*std::sin(theta),room=half(z);
        const bool major=n%10==0;
        double width=major?std::min(.227,room-.024):std::min(.126,room-.025);
        if(width<.028)continue;
        stripe(m,roll({-width,z}),roll({width,z}),major?.020:.014,.075,major?ivory:soft);
        if(major&&room>width+.165){
            numeral(m,roll({width+.089,z}),std::abs(n),.082,ivory,.075,bank);
            numeral(m,roll({-width-.089,z}),std::abs(n),.082,ivory,.075,bank);
        }
    }
    const Point p=radial(pi-bank),t=p.perp();
    flatTri(m,p*.668,p*.736-t*.038,p*.736+t*.038,.108,ivory);
    // Stationary aircraft reference, a different depth from the moving drum.
    constexpr double depth=.105;
    for(int s:{-1,1}){
        const Point wing{s*.545,0.},elbow{s*.210,0.},tip{s*.146,-.066};
        stripe(m,wing,elbow,.064,depth,rgb(0x382b12));
        stripe(m,elbow,tip,.064,depth,rgb(0x382b12));
        stripe(m,wing,elbow,.036,depth+.003,gold);
        stripe(m,elbow,tip,.036,depth+.003,gold);
    }
    disc(m,{},.058,depth,rgb(0x342b1c),12);
    disc(m,{},.042,depth+.005,gold,12);
    disc(m,{},.022,depth+.007,rgb(0x252521),12);
}
inline void directionIndicator(Mesh& m,const Flight& f){
    static const Mesh card=compassCard();
    appendRotated(m,card,sane(f.hdg));
    constexpr double d=.093;
    const Vec3 plane=ivory;
    rect(m,{0,-.032},.056,.405,d,plane);
    flatTri(m,{-.028,.170},{.028,.170},{0,.246},d,plane);
    flatQuad(m,{-.310,-.093},{.310,-.093},{.282,-.056},{0,.029},d-.001,plane);
    flatTri(m,{-.310,-.093},{0,.029},{-.282,-.056},d-.001,plane);
    flatQuad(m,{-.130,-.189},{.130,-.189},{.095,-.155},{-.095,-.155},d-.001,plane);
    disc(m,{},.041,d+.003,rgb(0x30383c),12);
}
inline double manifoldPressure(const Flight& f){
    // There is no pressure transducer in Flight. Estimate inlet pressure
    // from ambient standard atmosphere and the throttle's pumping loss.
    const auto& e=f.tourer.engine;
    const double altitude=std::clamp(sane(f.z),-600.,12000.);
    const double ambient=29.92126*std::pow(1.-2.25577e-5*altitude,5.25588);
    const double throttle=std::clamp(sane(e.throttle),0.,1.);
    const double rpm=std::max(0.,sane(e.rpm)),pump=rpm/(rpm+145.);
    return ambient*(1.-pump*(.014+.75*(1.-throttle)));
}
inline void engineHand(Mesh& m,const Gauge& scale,double value,Vec3 colour){
    needle(m,scale.sweep.angle(sane(value)),{.761,.185,.059,.068,colour});
    cap(m,rgb(0x434e51),.091,.085);
}
inline void clockHands(Mesh& m,const Flight& f){
    const double t=std::max(0.,sane(f.time));
    needle(m,revolutions(t,43200.),{.472,.130,.088,.063,rgb(0xe4e1cf)});
    needle(m,revolutions(t,3600.),{.751,.166,.049,.080,ivory});
    needle(m,revolutions(t,60.),{.785,.272,.026,.098,orange});
    cap(m,rgb(0x676e64),.116,.078);
}
inline void hourDrum(Mesh& m,const Flight& f){
    const double elapsed=std::max(0.,sane(f.tourer.engine.runTime));
    const int tenths=int(std::fmod(elapsed/360.,100000.));
    int remaining=tenths;
    for(int i=4;i>=0;--i){
        numeral(m,{hourPlace(i),.011},remaining%10,.140,
                i==4?rgb(0x22272a):ivory,.053);
        remaining/=10;
    }
}

inline void outsideTemperatureHand(Mesh& m,const Flight& f){
    // This fitting reads outside temperature. Fall back to the simulator's
    // standard lapse rate where the cockpit only receives a Flight sample.
    const double degrees=15.-.0065*sane(f.z);
    const double a=outsideTemp.sweep.angle(degrees);
    index(m,a,.145,.733,.035,rgb(0x383a35),handDepth);
    index(m,a,.542,.740,.043,orange,handDepth+.003);
    cap(m,rgb(0x181d20),.081,.071);
}
inline void movingFace(Mesh& m,const Flight& f,Type type){
    const auto& e=f.tourer.engine;
    switch(type){
        case Type::Airspeed:airspeed(m,f);break;
        case Type::Altitude:altitude(m,f);break;
        case Type::Variometer:variometer(m,f);break;
        case Type::Turn:turnIndicator(m,f);break;
        case Type::Attitude:attitudeIndicator(m,f);break;
        case Type::Heading:directionIndicator(m,f);break;
        case Type::Tach:engineHand(m,tach,e.rpm*.01,ivory);break;
        case Type::Fuel:engineHand(m,fuel,f.tourer.load.litres,ivory);break;
        case Type::OilPressure:engineHand(m,oilPressure,e.oilBar,orange);break;
        case Type::OilTemperature:engineHand(m,oilTemp,e.oil,orange);break;
        case Type::HeadTemperature:engineHand(m,headTemp,e.head,orange);break;
        case Type::Voltage:engineHand(m,volts,e.volts,ivory);break;
        case Type::Hours:hourDrum(m,f);break;
        case Type::Clock:clockHands(m,f);break;
        case Type::Manifold:engineHand(m,manifold,manifoldPressure(f),ivory);break;
        case Type::Blank:break;
        case Type::OutsideTemperature:outsideTemperatureHand(m,f);break;
        case Type::DigitalVariometer:digitalVario(m,f);break;
        case Type::Traffic:traffic(m,f);break;
        case Type::Transponder:transponder(m,f);break;
        case Type::Radio:radio(m,f);break;
    }
}
}
