#pragma once
#include "Solar.hpp"
#include "Mesh.hpp"
#include "../Data/Elements.h"
// Visual air traffic, independent of simulation steps and of the viewer.
// Inputs are local ENU metres and seconds relative to 12 UTC. Schematic
// summer corridors and schedule rationale are documented in Research/AirTraffic.md.
namespace elements {
namespace airways {
enum Kind { departure, approach, london, cruise };
struct Flow {
    Kind kind;
    int slots;                    // candidate passes per summer daylight hour
    double east,north;            // tangent intersection in kilometres
    double bearing,turn;          // outbound change in track around the bend
    double width,fan;             // lateral half-width in km, direction variation
    double speed,level,climb;     // m/s, altitude near the crossing, vertical m/s
    double begin,end;             // local section, seconds each side of the bend
};
inline Flow corridor(int index,bool easterly){
    // Local lines terminate as they leave the study area. WILLO traffic
    // is spread over a vectoring fan. No procedural turns or low finals.
    if(index==0)return easterly?
        Flow{departure,9,39.,10.,165., 23.,3.4,8.,163.,3800.,12.,-100.,230.}:
        Flow{departure,9, 9.,12.,196.,-14.,3.8,9.,165.,3800.,12.,-100.,230.};
    if(index==1)return easterly?
        Flow{approach,9,25.,12., 40.,-69.,4.0,11.,143.,3180.,-6.,-230.,117.}:
        Flow{approach,9,27.,11., 44., 24.,4.0,10.,144.,3290.,-5.,-230.,144.};
    if(index==2)return easterly?
        Flow{approach,7,30.,10.,324.,-30.,4.6,9.,146.,3460.,-6.,-234.,148.}:
        Flow{approach,7,39., 9., 20., 42.,4.6,9.,146.,3490.,-6.,-234.,140.};
    // Broader London and Channel traffic. These flows are synthetic.
    constexpr Flow other[]={
        {london,11,  3., 6.,212.,  6.,10., 8.,202.,5720., 8., -214.,224.},
        {london,10, 23., 2.,349.,-10.,10.,10.,199.,6200.,-7., -225.,220.},
        {cruise,7,  9., 8.,139.,  0.,17., 7.,236.,   0., 0., -292.,504.},
        {cruise,6, 15., 2.,317.,  0.,18., 8.,239.,   0., 0., -292.,504.},
        {cruise,7, 12., 7., 49.,  0.,20.,10.,237.,   0., 0., -292.,504.},
        {cruise,6,  7., 2.,229.,  0.,15., 7.,235.,   0., 0., -292.,504.}
    };
    return other[index-3];
}
inline unsigned scramble(unsigned x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
}
struct Draw {
    unsigned bits;
    double next(){bits+=0x9e3779b9u;return double(scramble(bits))*(1./4294967296.);}
    double signedUnit(){return next()*2.-1.;}
};
inline bool east(const Weather& w){return std::sin(w.from)*w.speed>1.25;}
inline double activity(int ordinal,double event,bool local){
    if(!ordinal)return 1.; // the fixed-reference sky always keeps daylight
    // Approximate UTC operating day. Selection at the crossing event means
    // an hour boundary cannot remove a visible aircraft.
    int days=int(std::floor(.5+event/86400.));
    double utc=12.+(event-86400.*days)/3600.;
    double summer=.5+.5*std::cos((ordinal+days-205.)*.017214206);
    double daylight=ease(float((utc-4.1)/1.8))*ease(float((23.3-utc)/2.5));
    return local?(.70+.30*summer)*(.072+.928*daylight):(.83+.17*summer)*(.35+.65*daylight);
}
inline Passage position(const Flow& f,double t,double event,Draw rng,Vec3 eye,const Weather& w,soaring::Sun sun={}){
    constexpr double rad=.017453292519943295;
    const bool level=f.kind==cruise;
    const double bearing=(f.bearing+f.fan*rng.signedUnit())*rad;
    const double turn=f.turn*(1.+.22*rng.signedUnit())*rad;
    const double speed=f.speed+10.*rng.signedUnit();
    const double lateral=f.width*1000.*rng.signedUnit();
    const double initialX=std::sin(bearing),initialY=std::cos(bearing);
    const double finalX=std::sin(bearing+turn),finalY=std::cos(bearing+turn);
    // Integrate a smooth velocity change through a 10–16 km bend.
    // The heading, position and bank agree at both tangent points.
    const double half=36.+19.*rng.next();
    const double blend=std::clamp((t+half)/(2.*half),0.,1.);
    const double u=blend*blend*(3.-2.*blend);
    const double b=std::max(0.,t-half)+half*blend*blend*blend*(2.-blend);
    const double x=f.east*1000.+initialY*lateral+speed*(t*initialX+b*(finalX-initialX));
    const double y=f.north*1000.-initialX*lateral+speed*(t*initialY+b*(finalY-initialY));
    double dx=initialX+u*(finalX-initialX),dy=initialY+u*(finalY-initialY);
    double mag=std::hypot(dx,dy);
    dx/=mag;dy/=mag;
    double lateralAcceleration=speed*3.*blend*(1.-blend)/half*
                                (dy*(finalX-initialX)-dx*(finalY-initialY));
    double bank=std::atan(lateralAcceleration/9.80665);
    double vertical=f.climb*(1.+.13*rng.signedUnit());
    // Separate bands by direction at cruise. Lower traffic climbs or
    // descends through a high, short part of its trip over Sussex.
    double altitude=level?304.8*(30.+(dx>0.?1.:0.)+2.*int(rng.next()*5.)):
        f.level+vertical*t+(f.kind==london?650.:250.)*rng.signedUnit();
    double h=altitude-eye.z,range=std::hypot(x-eye.x,y-eye.y);
    if(h<=120.)return {};
    double fade=ease(float((t-f.begin)/40.))*ease(float((f.end-t)/55.))*ease(float((h-120.)/320.));
    const double size=rng.next()<(level?.45:.085)?.91+.15*rng.next():.525+.08*rng.next();
    const double angleSeed=rng.signedUnit()*3.14159265359;
    // The cylinder's long axis must be nearly perpendicular to the
    // sun/eye half vector for a strong glint. Avoid a periodic flash.
    double distance=std::hypot(h,range);
    double hx=sun.x-(x-eye.x)/distance,hy=sun.y-(y-eye.y)/distance,hz=sun.z-h/distance;
    double alignment=std::abs(hx*dx+hy*dy+hz*vertical/(speed*mag));
    double glint=.035+.965*ease(float((.238-alignment)*5.))*ease(float(sun.z*4.));
    double sideSun=sun.x*dy-sun.y*dx;
    double transmission=(1.-.34*ease(float(range/42000.)))*ease(float((52000.-range)/18000.));
    double skyAngle=ease(float((h/(range+1.)-.032)*18.));
    double ice=0.,life=0.,cross=0.,airspeed=speed;
    if(level){
        // A slowly changing proxy for upper-air humidity, shared between
        // similar flight levels. The boundary-layer control contributes
        // only a small bias. Freeze the persistence for this short transit.
        double band=altitude*.0032+event*.0007+.071*w.ordinal+.23*w.seed;
        double humid=.47+.28*std::sin(band)+.16*std::cos(event*.00048+.31*w.seed)+
                     .14*rng.signedUnit()+std::clamp(w.moisture*48.,-.12,.12);
        ice=ease(float((humid-.16)*4.9));
        life=ice>0.?25.+182.*ease(float((humid-.19)*1.65)):0.;
        double eastWind=15.+5.*std::sin(band*.3)-.78*w.speed*std::sin(w.from);
        double northWind=5.*std::cos(band*.3)-.78*w.speed*std::cos(w.from);
        cross=northWind*dx-eastWind*dy;
        airspeed=speed-(eastWind*dx+northWind*dy);
    }
    if(transmission*skyAngle<=0.&&life==0.)return {};
    return {float(x-eye.x),float(y-eye.y),float(h),float(speed*mag),
            float(dx),float(dy),float(fade),float(ice),float(size),float(vertical/(speed*mag)),
            float(glint),float(transmission*skyAngle),float(cross),float(airspeed),float(life),
            float(x*dx+y*dy+angleSeed*13200.),float(std::cos(bank)),float(std::sin(bank)),float(sideSun),sun.z};
}
inline void bin(Airways& result,const Passage& a,unsigned index){
    // Enclose consecutive wake segments in boxes. In the octahedral map
    // the extrema of a box occur at its edges or where an axis changes sign.
    const unsigned bit=1u<<index;
    const int n=1+int(a.life/7.f);
    float x=a.x,y=a.y;
    for(int i=1;i<=n;i++){
        float age=a.life*(float(i)/n);
        float u=a.x-age*(a.dx*a.airspeed+a.dy*a.crosswind);
        float v=a.y-age*(a.dy*a.airspeed-a.dx*a.crosswind);
        float pad=135.f+3.f*age+.012f*age*age+.008f*(std::abs(u)+std::abs(v)+a.h);
        float x0=std::min(x,u)-pad,x1=std::max(x,u)+pad;
        float y0=std::min(y,v)-pad,y1=std::max(y,v)+pad;
        float xm=std::max({0.f,x0,-x1}),xx=std::max(std::abs(x0),std::abs(x1));
        float ym=std::max({0.f,y0,-y1}),yy=std::max(std::abs(y0),std::abs(y1));
        float h0=std::max(1.f,a.h-110.f),h1=a.h+110.f;
        int l=skyBin(x0/(std::abs(x0)+(x0<0?ym+h0:yy+h1)));
        int r=skyBin(x1/(std::abs(x1)+(x1>0?ym+h0:yy+h1)));
        int b=skyBin(y0/(std::abs(y0)+(y0<0?xm+h0:xx+h1)));
        int t=skyBin(y1/(std::abs(y1)+(y1>0?xm+h0:xx+h1)));
        for(int yy=b;yy<=t;++yy)for(int xx=l;xx<=r;++xx)result.mask[yy*20+xx]|=bit;
        x=u;y=v;
    }
}
}
inline Airways airTraffic(double seconds,Vec3 eye,const Weather& w){
    using namespace airways;
    Airways result{};
    const int ordinal=w.ordinal;
    const double now=seconds+w.epoch;
    const auto sun=soaring::sunlight(ordinal,w.solarTime(seconds));
    // Index from the absolute time. Jitter the slots independently,
    // keeping at least 24 percent of an interval between adjacent aircraft
    // in the same flow. No mutable random sequence and no viewer spawning.
    for(int stream=0;stream<9;++stream){
        const Flow f=corridor(stream,east(w));
        const double spacing=3600./f.slots;
        const double phase=double(scramble(unsigned(stream)+w.seed*59u))*(1./4294967296.);
        int slot=int(std::floor(now/spacing-phase));
        for(int k=slot-2;k<=slot+1;++k){
            const unsigned key=unsigned(k)*0x27d4eb2du+unsigned(stream)*0x85ebca6bu+
                               unsigned(ordinal)*0x6c8e9cf5u+w.seed*0x9e3779b9u;
            Draw random{scramble(key)};
            const double at=(k+phase+.50+.38*random.signedUnit())*spacing;
            const double t=now-at;
            if(t<=f.begin||t>=f.end||random.next()>=activity(ordinal,at,f.kind<=approach))continue;
            const auto a=position(f,t,at,random,eye,w,sun);
            // Leave the bin layout fixed. Keep a hard cap even when the
            // tails of adjacent slots overlap near a change of flow.
            if(a.fade<=0.f||result.count>=24)continue;
            if(f.kind==departure)++result.departures;
            if(f.kind==approach)++result.arrivals;
            if(f.kind==cruise)++result.cruise;
            result.flights[result.count]=a;
            bin(result,a,result.count++);
        }
    }
    return result;
}
} // namespace elements
