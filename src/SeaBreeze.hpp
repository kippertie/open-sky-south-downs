#pragma once
// Included by WeatherSystems.hpp inside fronts. All distances are metres.
// Local sections normal to the front, inspired by aircraft observations in
// Wood et al., QJRMS 125 (1999), and the density-current scaling reviewed in
// Miller et al., Rev. Geophys. 41 (2003). This diagnostic approximation
// omits along-front pressure gradients, Coriolis turning and terrain blocking.
namespace marine {
struct Curve {double y,slope;};
// Smooth the surveyed shoreline with a cubic spline. A continuous normal
// matters here: the inflow follows the head even over the harbour mouths.
inline Curve shoreline(double x){
    constexpr double shore[]={-9.6,-9.8,-9.4,-9.5,-10.1,-10.3,-11.6,-12.8,-14.3,-11.9,
        -9.8,-9.,-8.4,-7.4,-7.,-6.8,-6.7,-6.3,-5.6,-4.5,-3.8,-3.4,-3.8,-4.2,-4.9,-5.8,
        -6.8,-7.8,-8.2,-9.5,-10.8,-11.6,-12.2,-10.4,-7.4,-3.6};
    double r=std::clamp((x+40500.)/3000.,-1.,36.);
    int i=int(std::floor(r));
    auto k=[&](int n){return shore[std::clamp(i+n,0,35)];};
    double a=k(-1),b=k(0),c=k(1),d=k(2),v=r-i;
    double A=(a+4.*b+c)/6., B=(c-a)/2., C=(a-2.*b+c)/2., D=(d-a+3.*(b-c))/6.;
    return {1000.*(A+v*(B+v*(C+v*D))),(B+v*(2.*C+3.*v*D))/3.};
}

// Warm land is on the positive side of the front normal. Use absolute
// weather time throughout. Compute travel from the specified contrast at
// noon, so changing the solar forcing cannot jump the front backwards.
struct Head {
    double y,nx,ny,focus,lean,speed,top,arrest;
    Head(const Weather& w,double x,double elapsed){
        double t=w.epoch+elapsed,along=-std::sin(w.from)*w.speed,offshore=std::cos(w.from)*w.speed;
        double contrast=std::clamp(w.contrast,0.,12.);
        // Fraction of surface contrast retained in a shallow mixed current.
        double reduced=9.81*(.32*contrast)/290.;
        double intrinsic=std::sqrt(reduced*(225.+20.*contrast));
        double advance=std::clamp(.55*intrinsic-.39*offshore,0.,4.6);
        Curve coast=shoreline(x);
        // Two overlapping scales of deformation, with smaller scallops
        // travelling along the contact. Their slopes rotate the wind jump.
        double u=x-.64*along*t;
        double a=.00048*u+.00102*t+6.2831853*pick(w.seed,316);
        double b=.00113*u-.00261*t+6.2831853*pick(w.seed,317);
        double c=.00224*u+.00355*t+6.2831853*pick(w.seed,318);
        double sa=std::sin(a),sb=std::sin(b),sc=std::sin(c);
        double ca=std::cos(a),cb=std::cos(b),cc=std::cos(c);
        y=coast.y+1000.*w.frontKm+24000.*std::tanh(advance*t/24000.)
            +328.*sa+139.*sb+58.*sc;
        double slope=coast.slope+(.00048*328.)*ca+(.00113*139.)*cb+(.00224*58.)*cc;
        ny=1./std::sqrt(1.+slope*slope);nx=-slope*ny;
        double opposing=offshore*ny-along*nx;
        // Interference between advancing lobes and transient convective
        // pulses changes where the inflow concentrates. A following wind
        // softens the head, while very strong offshore flow stalls it.
        focus=fade(.64+.25*ca-.24*cb+.24*sc+.18*std::sin(.0038*u-.0068*t+.72*sa));
        lean=.085+.046*std::clamp(opposing,-6.,7.)+.16*sb;
        arrest=1.-fade((offshore-intrinsic)/4.6);
        speed=arrest*std::max(0.,.84*intrinsic+.81*std::min(6.,opposing));
        double depth=std::clamp(1.+.46*(w.mixingDepth-1.)+.069*(w.lapse-5.8),.72,1.32);
        top=std::clamp((990.+530.*amount(w)+156.*focus)*depth,740.,2110.);
    }
    // Normal offset of the sloping updraught. The head leads the
    // surface front, the air above it is swept back in an opposed flow.
    double axis(double h)const{return 116.+87.*focus-h*(lean+.000091*h);}
    double centre(double h)const{return y+axis(h)/ny;}
};

// The flight sampler queries suppression and convergence separately.
// A vertical profile also probes many heights of the same column. Reuse
// the exact last section in this thread only. No rounded time or position.
inline const Head& section(const Weather& w,double x,double elapsed){
    struct Last {
        double x,t,from,speed,contrast,lapse,mixing,development,inland;
        uint32_t seed;
        Head value;
    };
    static thread_local Last last={0.,0.,0.,-1.,0.,0.,0.,0.,0.,0,Head(Weather{},0.,0.)};
    double t=w.epoch+elapsed;
    if(last.x!=x||last.t!=t||last.from!=w.from||last.speed!=w.speed||last.seed!=w.seed||
       last.inland!=w.frontKm||last.contrast!=w.contrast||last.lapse!=w.lapse||last.mixing!=w.mixingDepth||last.development!=w.development){
        last={x,t,w.from,w.speed,w.contrast,w.lapse,w.mixingDepth,w.development,w.frontKm,w.seed,Head(w,x,elapsed)};
    }
    return last.value;
}

// A streamfunction in the local (normal distance, height) plane. F is
// a compact step from 1 on the marine side to 0 ahead of the front.
// Psi = speed * h (1 - h²/H²)^4 * F((d-axis)/width).  Derivatives with
// respect to height and minus distance give normal and upward velocity.
// Thus warm air is displaced by a finite flux through the shallow nose.
// The same transport feeds an offshore return above H/3 and vanishes at H.
struct Circulation {
    double flow=0.,lift=0.,spread=0.;
    void add(double distance,double width,double widen,double weight){
        double r=distance/width;
        if(r<=-1.){flow+=weight;return;}
        if(r>=1.)return;
        double q=r*r;
        double f=.5-r*(.9375+q*(-.625+.1875*q));
        double b=weight*.9375*sq(1.-q)/width;
        flow+=weight*f;lift+=b;
        // For the derivative of the width, r is relative to this term.
        spread+=b*r*widen;
    }
};
inline void clouds(Field& out,const Weather& w,double x,double y,double elapsed,double radius){
    const double t=w.epoch+elapsed;
    constexpr double pitch=1180.;
    double drift=-.64*std::sin(w.from)*w.speed*t;
    double target=targetBase(w);
    for(int k=int(std::floor((x-radius-3000.-drift)/pitch));k<=int(std::floor((x+radius+3000.-drift)/pitch));k++){
        auto id=key(k,0,w.seed+0x553b1u);
        auto draw=[&](int n){return pick(id,n);};
        double X=drift+pitch*(k+.5+.68*(draw(1)-.5));
        Head head(w,X,elapsed);
        // The sources are advected with the along-front wind. The cloud
        // deepens over stronger surges and breaks into shreds in the gaps.
        double a=amount(w),f=head.focus;
        double vapour=std::clamp(w.moisture*1000.,-4.,2.5);
        double base=target?target+(draw(3)-.5)*std::min(190.,target*.5):
            1010.-135.*vapour-98.*f+138.*(draw(3)-.5);
        double supply=fade((head.speed-.95)/4.15)*fade((head.top-base)/450.);
        double pulse=.5+.5*std::sin(.0048*t+draw(5)*6.2831853);
        double build=supply*fade((f-.04+.29*(pulse-.5))/.85);
        double water=build*(.46+.48*a)*(.73+.27*pulse)*w.coverage;
        if(water<.003)continue;
        Cloud c{};
        c.x=X;c.y=head.centre(std::max(0.,base-90.))+152.*(draw(2)-.5);
        c.base=base;c.depth=(96.+build*(225.+420.*a))*(.69+.53*draw(6));
        c.rx=(420.+627.*build)*(.73+.59*draw(7));
        c.ry=(240.+366.*build)*(.78+.49*draw(8));
        c.shearX=-std::sin(w.from)*w.speed*c.depth*.087;
        c.shearY=head.centre(base-90.+.8*c.depth)-head.centre(base-90.);
        if(std::hypot(c.x-x,c.y-y)>radius+std::max(c.rx,c.ry)+std::hypot(c.shearX,c.shearY))continue;
        c.water=water;c.id=id;c.age=.69-.36*build;
        c.seconds=t+draw(9)*666.;c.rise=build*(1.01+1.25*f);
        c.spread=.21f;out.push_back(c);
    }
}
} // namespace marine
inline double coast(double x){return marine::shoreline(x).y;}
inline double front(const Weather& w,double x,double elapsed){
    return marine::section(w,x,elapsed).y;
}
inline double axisY(const Weather& w,double x,double /*zMSL*/,double agl,double elapsed){
    return marine::section(w,x,elapsed).centre(std::max(0.,agl));
}
inline double landFraction(const Weather& w,double x,double y,double elapsed,double agl=0.){
    if(w.pattern!=SeaBreeze)return 1.;
    const auto& head=marine::section(w,x,elapsed);
    double d=(y-head.y)*head.ny;
    // A warm column cut off at its root can still be active higher up.
    // Offset the edge towards the sea with height and partly release
    // the damping above the cold inflow. Suppression lingers aloft
    // because detached thermals there have no sustained surface source.
    double h=std::max(0.,agl);
    double cold=1.-fade((d+890.+.59*h)/(1090.+.23*h));
    double depth=1.-.41*fade((h/head.top-.24)/.49);
    return 1.-.93*w.coverage*head.arrest*cold*depth;
}
inline void convergence(Wind& wind,const Weather& w,double x,double y,double /*z*/,double agl,double elapsed){
    const auto& head=marine::section(w,x,elapsed);
    double h=std::max(0.,agl),s=h/head.top;
    if(s>=1.||head.speed<=0.)return;
    double d=(y-head.y)*head.ny-head.axis(h);
    if(d>=3180.)return;
    double f=head.focus;
    marine::Circulation c;
    // In a gap the same displacement is distributed over a wider band.
    // Strong jets concentrate it at the head, with overturning flanks.
    c.add(d,670.+.42*h,.42,1.53*f);
    c.add(d,3150.,0.,1.-f);
    c.add(d+1400.,1090.,0.,-.34*f);
    c.add(d-1720.,1460.,0.,-.19*f);
    double g=1.-s*s,u=head.speed*g*g*g;
    double transport=u*g*h;
    wind.z+=transport*c.lift;
    double normal=u*(1.-9.*s*s)*c.flow+transport*c.spread-(head.lean+.000182*h)*transport*c.lift;
    wind.x+=normal*head.nx;wind.y+=normal*head.ny;
}
