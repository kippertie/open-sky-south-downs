#include "Convection.hpp"
#include <limits>

namespace {
double sat(double x) { return std::clamp(x,0.,1.); }
double smooth(double a) { a=sat(a); return a*a*(3.-2.*a); }
double hash01(int i,int j) {
    unsigned h=unsigned(i)*0x8da6b343u ^ unsigned(j)*0xd8163841u ^ 0x0354b75du;
    h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
    return h/4294967296.;
}
// Continuous non-periodic eddies. Each scale is independently seeded.
double noise(double x,double y,int seed){
    int i=int(floor(x)),j=int(floor(y));
    auto fade=[](double t){return t*t*t*(10.+t*(-15.+6*t));};
    double a=fade(x-i),b=fade(y-j);
    auto row=[&](int k){return (1.-a)*hash01(i+seed,k)+a*hash01(i+1+seed,k);};
    return 2.*((1-b)*row(j)+b*row(j+1))-1.;
}
}

namespace soaring {
double convection::eddyNoise(double x,double y,int seed){return noise(x,y,seed);}

// Direct-beam transmission through a sheared ellipsoid. Relative liquid
// water falls quadratically to zero at the edge. Integrate its exact chord
// above the receiver, including a receiver *inside* the layer.
double transmittance(const Cloud& c,double x,double y,double z,Sun sun) {
    if(c.water<=0 || z>=c.base+c.depth || c.rx<=0 || c.ry<=0 || c.depth<=0)return 1.;
    if(sun.z<=0)return 1.;
    const double sx=sun.sx(),sy=sun.sy();
    double u=(x-c.x+(c.base-z)*sx)/c.rx;
    double v=(y-c.y+(c.base-z)*sy)/c.ry;
    double a=(c.depth*sx-c.shearX)/c.rx;
    double b=(c.depth*sy-c.shearY)/c.ry;
    double A=a*a+b*b+4., centre=(2.-a*u-b*v)/A;
    double q=A*centre*centre-u*u-v*v;
    if(q<=0)return 1.;
    double half=std::sqrt(q/A), lo=std::max(-half,(z-c.base)/c.depth-centre);
    if(lo>=half)return 1.;
    double integral=(half-lo)*(q-A*(half*half+half*lo+lo*lo)/3.);
    // Effective extinction ~0.012/m for 0.08 g/m³ and r_eff 10 microns.
    return std::exp(-.012*c.water*c.depth*integral/sun.depth());
}

void upperClouds(const Weather& w,double seconds,double x,double y,double radius,Field& out){
    out.clear();
    if(w.day!=Fair && w.day!=Shear)return;
    convection::aloft(w.day,w.ordinal,w.seed,w.speed,w.from,fronts::at(w,seconds).moisture,seconds+w.epoch,
                      x,y,radius,out);
}

void clouds(const Land& land,const Weather& w,double seconds,double x,double y,double radius,Field& out){
    lowerClouds(land,w,seconds,x,y,radius,out);
    if(w.day==Fair||w.day==Shear)
        convection::aloft(w.day,w.ordinal,w.seed,w.speed,w.from,fronts::at(w,seconds).moisture,seconds+w.epoch,
                          x,y,radius,out);
}
void lowerClouds(const Land& land,const Weather& w,double seconds,double x,double y,double radius,Field& out){
    out.clear();
    if(!w.day)return;
    double t=seconds+w.epoch;
    auto& state=convection::world(w,land,t,true);
    auto now=fronts::at(w,seconds);
    for(size_t i:state.cloudCandidates(x,y,radius,t)){
        const auto& a=state.active[i];
        Cloud c;
        if(!a.body(state.env,t,c))continue;
        fronts::adjust(c,now,seconds,a.h);
        double r=radius+std::max(c.rx,c.ry)+std::hypot(c.shearX,c.shearY);
        if(convection::sq(c.x-x)+convection::sq(c.y-y)<=r*r)out.push_back(c);
    }
    fronts::append(out,now,x,y,seconds,radius,&land);
}
namespace {
// Read the same instantaneous air as the aircraft, including neighbouring
// sink shells. Diagnostic queries must not disturb its local probe cache.
double plumeAt(convection::World& s,double x,double y,double z,double h,double t){
    Wind total{};
    if(auto* bin=s.candidates(x,y)){
        for(size_t k:*bin)s.active[k].contribute(s.env,x,y,z,h,t,total);
    }else for(auto& other:s.active)other.contribute(s.env,x,y,z,h,t,total);
    if(s.patternState.contrast<=2.)return total.z;
    double elapsed=t-s.patternState.epoch;
    return total.z*fronts::landFraction(fronts::at(s.patternState,elapsed),x,y,elapsed,h);
}
bool readCore(const Land& land,convection::World& s,const convection::Pulse& p,double t,ThermalCore& c){
    if(c.remaining< -39.||c.remaining>p.feed+30.)return false;
    double h=c.z-land.flowHeight(c.x,c.y);
    Wind own{};
    p.contribute(s.env,c.x,c.y,c.z,h,t,own);
    if(own.z<=.025)return false;
    c.lift=plumeAt(s,c.x,c.y,c.z,h,t);
    return c.lift>.025;
}
constexpr double spacing=1360.;
uint32_t legacyID(int i,int j){
    return convection::scramble(uint32_t(i)*0xfa01d37du+uint32_t(j)*0x3eb0232bu);
}
bool cyclicCore(const Land& land,const Weather& w,double t,int i,int j,double z,ThermalCore& c){
    double drift=-w.speed*(.58*(t+w.epoch)+.061*z);
    double x=drift*std::sin(w.from)+spacing*(i+.14+.72*hash01(i,j));
    double y=drift*std::cos(w.from)+spacing*(j+.14+.72*hash01(i+31,j-17));
    if(!land.within(x,y))return false;
    double h=z-land.flowHeight(x,y);
    if(h<=0.||h>=1580.)return false;
    Weather clear=w;clear.thermal=0.;
    double lift=w.sample(land,x,y,z,t).z-clear.sample(land,x,y,z,t).z;
    if(lift<=.025)return false;
    c={legacyID(i,j),x,y,z,(85.+48.*hash01(i+51,j+27)+.045*h)*1.69,lift,
       std::numeric_limits<double>::infinity()};
    return true;
}
}
double ringLift(const Land& land,const Weather& w,double seconds,const ThermalCore& c,double radius){
    // An angular mean, not an extrapolation of a hot point at the axis.
    // Keep the flight's advancing cloud clock and local wing cache intact.
    // Coarse terrain motion is evaluated around the circle too. Exclude
    // transient mechanical buffeting from the predicted rate of climb.
    constexpr int N=12;
    double t=seconds+w.epoch;
    auto* s=w.day?&convection::world(w,land,t,true):nullptr;
    auto now=fronts::at(w,seconds);
    Weather steady=w;steady.day=Legacy;steady.turbulence=0.;
    if(s)steady.thermal=0.;
    double sum=0.;
    for(int i=0;i<N;++i){
        double x=c.x+radius*std::cos(i*(2.*M_PI/N)),y=c.y+radius*std::sin(i*(2.*M_PI/N));
        if(!land.within(x,y))continue;
        double h=c.z-land.flowHeight(x,y);
        if(h<=0.)continue;
        auto air=steady.sample(land,x,y,c.z,seconds);
        double rate=air.z+std::max(0.,air.ridge)*(w.ridgeGain(x,y,seconds)-1.);
        if(s){
            rate+=plumeAt(*s,x,y,c.z,h,t);
            if(!fronts::natural(now.pattern))rate+=fronts::effects(now,x,y,c.z,h,seconds).z;
        }
        sum+=rate;
    }
    return sum/N;
}

size_t thermalColumn(const Land& land,const Weather& w,double seconds,const ThermalCore& marker,
                     const double* heightsMSL,size_t count,ThermalCore* out){
    using namespace convection;
    if(!out||!heightsMSL||!count)return 0;
    const ThermalCore key=marker;
    for(size_t k=0;k<count;++k)out[k]={key.id,0.,0.,heightsMSL[k],0.,0.,0.};
    if(!std::isfinite(seconds+key.x+key.y+key.z)||!land.within(key.x,key.y))return 0;
    size_t valid=0;
    if(w.day){
        double t=seconds+w.epoch;
        auto& s=world(w,land,t,true);
        const Pulse* p=nullptr;
        if(auto* bin=s.candidates(key.x,key.y)){
            for(size_t i:*bin)if(s.active[i].id==key.id){p=&s.active[i];break;}
        }else for(const auto& a:s.active)if(a.id==key.id){p=&a;break;}
        if(!p||t<=p->start||t>=p->start+p->crestAt+p->feed+39.)return 0;
        for(size_t k=0;k<count;++k){
            double z=heightsMSL[k];
            if(!(z>0.&&z<2600.&&z>p->h&&z<p->peak))continue;
            auto c=p->axis(s.env,z,t);
            if(land.within(c.x,c.y)&&readCore(land,s,*p,t,c)){out[k]=c;++valid;}
        }
    }else if(w.thermal>0.){
        double d=w.speed*(.58*(seconds+w.epoch)+.061*key.z);
        int i=int(std::floor((key.x+d*std::sin(w.from))/spacing));
        int j=int(std::floor((key.y+d*std::cos(w.from))/spacing));
        if(key.id!=legacyID(i,j))return 0;
        for(size_t k=0;k<count;++k){
            double z=heightsMSL[k];
            if(z>0.&&z<2600.&&cyclicCore(land,w,seconds,i,j,z,out[k]))++valid;
        }
    }
    return valid;
}
double workingBand(const Land& land,const Weather& w,double seconds){
    if(!w.day||w.day==Single)return 1250.;
    using namespace convection;
    auto& env=world(w,land,seconds+w.epoch,true).env;
    double cap=env.cap+28.;
    if(w.day==Blue)return cap;
    if(env.target)return std::max(310.,std::min(cap,env.target)-55.);
    // First saturation of a weak parcel. Check individual condensation
    // levels as well before entering or continuing a climb.
    double lower=0.,upper=cap;
    for(int i=0;i<11;i++){
        double z=.5*(lower+upper);
        double ambient=env.temperature(z,cap);
        double q=env.q-.00000053*z+.00011;
        if(q>Profile::capacity(ambient+.16,Profile::pressure(z)))upper=z;else lower=z;
    }
    return std::max(310.,upper-55.);
}
void thermalCores(const Land& land,const Weather& w,double seconds,double z,
                  double east,double north,double radius,std::vector<ThermalCore>& out){
    using namespace convection;
    out.clear();
    if(!std::isfinite(seconds+east+north+z+radius)||radius<=0.||z<=0.||z>=2600.)return;
    auto inside=[&](double x,double y){
        return land.within(x,y)&&sq(x-east)+sq(y-north)<=sq(radius);
    };
    if(w.day){
        double t=seconds+w.epoch;
        auto& s=world(w,land,t,true);
        // Keep the aircraft's space-time cache intact. Cull at this
        // altitude and retain adjacent sink shells in the final reading.
        auto probe=[&](const Pulse& p){
            if(z<=p.h||z>=p.peak||t<=p.start||t>=p.start+p.crestAt+p.feed+39.)return;
            auto c=p.axis(s.env,z,t);
            if(inside(c.x,c.y)&&readCore(land,s,p,t,c))out.push_back(c);
        };
        if(w.day!=Single&&radius<32000.){
            // Traffic queries and the tow seek several local climbs per
            // second. Reuse the full wing-probe index, including cells
            // crossing the boundaries of the survey. No duplicate work
            // on a parcel that straddles several bins.
            thread_local std::vector<uint32_t> seen;
            thread_local uint32_t stamp=0;
            if(++stamp==0){seen.clear();++stamp;}
            if(seen.size()<s.active.size())seen.resize(s.active.size());
            // The southern edge is aligned to the 600 m terrain pages,
            // not a whole kilometre. Use the same origin as candidates().
            constexpr int block=World::binSize;
            int firstX=gb::west+block*std::max(0,int(std::floor((east-radius-gb::west)/block)));
            int firstY=gb::south+block*std::max(0,int(std::floor((north-radius-gb::south)/block)));
            for(int y=firstY;y<=north+radius&&y<gb::north;y+=block)
            for(int x=firstX;x<=east+radius&&x<gb::east;x+=block){
                double dx=std::max(0.,std::abs(x+.5*block-east)-.5*block);
                double dy=std::max(0.,std::abs(y+.5*block-north)-.5*block);
                if(dx*dx+dy*dy>radius*radius)continue;
                if(auto* bin=s.candidates(x+1.,y+1.))for(size_t k:*bin)if(seen[k]!=stamp){
                    seen[k]=stamp;probe(s.active[k]);
                }
            }
        }else for(const auto& p:s.active)probe(p);
    }else if(w.thermal>0){
        // Legacy practice stream. Its cyclic columns never exhaust their feed.
        double dx=-std::sin(w.from)*w.speed*(.58*(seconds+w.epoch)+.061*z);
        double dy=-std::cos(w.from)*w.speed*(.58*(seconds+w.epoch)+.061*z);
        double x0=std::max(east-radius,double(gb::west)),x1=std::min(east+radius,double(gb::east));
        double y0=std::max(north-radius,double(gb::south)),y1=std::min(north+radius,double(gb::north));
        for(int j=int(std::floor((y0-dy)/spacing));j<=int(std::floor((y1-dy)/spacing));++j)
        for(int i=int(std::floor((x0-dx)/spacing));i<=int(std::floor((x1-dx)/spacing));++i){
            ThermalCore c;
            if(cyclicCore(land,w,seconds,i,j,z,c)&&inside(c.x,c.y))out.push_back(c);
        }
    }
    auto d=[&](const ThermalCore& c){return sq(c.x-east)+sq(c.y-north);};
    std::sort(out.begin(),out.end(),[&](const auto& a,const auto& b){return d(a)==d(b)?a.id<b.id:d(a)<d(b);});
}
} // namespace soaring

double Weather::rainAt(const Land& land,double x,double y,double z,double t) const {
    if(day!=soaring::Fair&&day!=soaring::Shear)return 0.;
    if(!std::isfinite(x+y+z+t+epoch))return 0.;
    auto now=fronts::at(*this,t);
    if(!fronts::natural(now.pattern))return fronts::effects(now,x,y,z,std::max(0.,z-land.flowHeight(x,y)),t).rain;
    return soaring::convection::world(*this,land,t+epoch,true).rainAt(x,y,z,t+epoch);
}

// Patches of less effective upslope flow convect through the incoming
// airstream. Longer across the wind than along it. The slower second
// layer also slides laterally, so repeated beats see different gaps.
// Affects the upward part only. Keep lee descent and wind reversal intact.
double Weather::ridgeGain(double x,double y,double seconds)const{
    if(speed<=0.||turbulence<=0.)return 1.;
    double t=seconds+epoch,u=-std::sin(from),v=-std::cos(from);
    double along=u*x+v*y,across=u*y-v*x;
    int k=int(seed&32767);
    double pace=std::min(speed,13.);
    double a=noise((along-.86*pace*t)/183.,across/382.,7411+k);
    double b=noise((along-.54*pace*t)/126.,(across+.22*pace*t)/233.,-5319-k);
    double gap=smooth((.82*a+.38*b-.34)/.46);
    double rough=smooth(turbulence/.32)*smooth(speed/3.);
    // Usually just a few percent either side of the underlying flow.
    // In a lull an otherwise good slope can cease to support a glider.
    return 1.+rough*(.059-.073*a-.049*b-
                    (.76+.13*smooth((turbulence-.30)/.38))*gap);
}

// A diagnostic terrain flow model. No site-specific masks, no CFD.
// The incoming wind is sampled in meteorological "from" convention.
Wind Weather::sample(const Land& land,double x,double y,double z,double t) const {
    const double u=-sin(from), v=-cos(from);
    // Feed the broad slope probes a 10 m mean of the local 1 m DTM.
    // Individual earthworks still count for collision and visual clearance.
    const double ground=land.flowHeight(x,y), h=std::max(0.,z-ground);
    auto hill=[&](double a,double b=0.) {
        return land.flowHeight(x+u*a-v*b,y+v*a+u*b);
    };
    // Estimate upwind skyline and lee wind deficit.
    double shadow=0.,backSlope=0.;
    for(double d : {75.,160.,320.,640.,1200.}) {
        double above=hill(-d)-ground;
        shadow=std::max(shadow,(above-h)/(d+50.));
        // A crest can be below the pilot yet stand above the lee valley.
        // Account for its descending streamline over the first few slopes.
        backSlope=std::max(backSlope,(above-.14*h)/(d+122.));
    }
    double wake=smooth(shadow/.21);
    // Smooth out small-scale relief progressively with altitude.
    // Look a little downstream to obtain an upwind displacement of
    // the strongest lift aloft. Average across wind to account for
    // an oblique ridge, gaps and finite width spurs.
    double slope=0.,speedup=0.,side=0.,continuous=0.,uneven=0.;
    auto band=[&](double r,double weight) {
        const double shift=std::min(.7*r,.52*h);
        const double a=shift+r,b=shift-r,s=.61*r;
        const double L=hill(a,s), R=hill(a,-s), C=hill(a);
        const double l=hill(b,s), rgt=hill(b,-s), c=hill(b);
        const double fwd=.54*C+.23*(L+R);
        const double aft=.54*c+.23*(l+rgt);
        slope+=weight*(fwd-aft)/(2*r);
        speedup+=weight*(ground-.5*(fwd+aft))/r;
        side+=weight*(.72*(R-L)+.28*(rgt-l))/(2*s);
        // Air can spill round a narrow knoll. Where all three streamlines
        // cross a connected windward face, the up-current persists higher.
        // Keep only the common part of the rise; gaps, spurs and an
        // oblique or reversed wind all reduce it from the terrain alone.
        continuous+=weight*std::max(0.,std::min({C-c,L-l,R-rgt}))/(2*r);
        uneven+=weight*std::abs((L-l)-(R-rgt))/(4*r);
    };
    band(52.+.66*h,.29);
    band(160.+.9*h,.45);
    band(400.+1.12*h,.26);
    const double aloft=exp(-h/540.);
    const double shear=.71+.29*(1.-exp(-h/39.));
    const double base=speed*shear;
    const double flow=base*(1.+.80*aloft*std::clamp(speedup,-.25,.35)-.47*wake);
    const double bend=base*aloft*.46*std::clamp(side,-.44,.44);
    const double carry=(std::exp(-h/1150.)-aloft)*smooth(h/110.);
    const double rise=base*(aloft*.60*tanh(slope/.60)+carry*.48*tanh(continuous/.48))*(1.-.28*wake);
    double lee=smooth((backSlope-.009)/.14)*(1.-smooth((slope+.018)/.10));
    double descent=base*std::exp(-h/420.)*(.112*lee+.23*std::max(0.,-slope));
    Wind out{u*flow-v*bend,v*flow+u*bend,rise-descent};
    if(out.z>0.)out.z*=ridgeGain(x,y,t);
    out.ridge=out.z;

    // Keep gusts and practice columns in phase when launching at the weather probe.
    t+=epoch;
    if(turbulence>0 && speed>0) {
        // A coherent gust field carried downwind. Mechanical turbulence
        // increases over steep faces and in the lee. The 17 m and 5 m
        // components vary appreciably across the span. Sample the same
        // moving field at every probe so jolts produce real strip loads.
        double a=x*u+y*v-speed*t*.84, b=y*u-x*v;
        double strength=turbulence*speed*aloft*(.040+.127*std::abs(slope)+.12*uneven+.23*wake+.046*lee);
        double shearA=a+.31*z, shearB=b-.49*z;
        double p=noise(shearA/109.,shearB/93.,17);
        double q=noise((a-.63*z)/51.,(b+.94*z)/48.,-29);
        double r=noise((shearA-.7*b)/17.,(shearB+.7*a)/17.,103);
        double micro=noise((a+1.2*z)/5.,(b+.73*z)/5.,-557);
        strength*=1.28+.64*noise(a/245.,b/182.,187);
        // Broad air masses move all probes together in rough conditions.
        // Leave the ordinary day and the span-scale spectrum unchanged.
        const double rough=smooth((turbulence-.4)/.6);
        if(rough>0.){
            double roll=noise((a+.27*z)/245.,(b-.31*z)/176.,521);
            double heave=noise((a-.51*z)/158.,(b+.35*z)/227.,-761);
            double scale=rough*speed*aloft*(.11+.075*lee+.06*wake);
            out.x+=scale*(u*roll-.57*v*heave);
            out.y+=scale*(v*roll+.57*u*heave);
            out.z+=scale*(1.25*heave-.50*roll);
        }
        out.x+=strength*(.72*q-.21*r+.43*p+.085*micro);
        out.y+=strength*(p-.31*q+.25*r-.09*micro);
        out.z+=strength*(1.12*p+.92*q+.83*r+.54*micro);
    }
    if(day){
        auto& state=soaring::convection::world(*this,land,t,true);
        state.local(x,y,z,h,t,out);
        auto now=fronts::at(*this,t-epoch);
        if(fronts::natural(now.pattern))out.rain=state.rainAt(x,y,z,t);
        else{
            auto e=fronts::effects(now,x,y,z,h,t-epoch);
            out.x+=e.x;out.y+=e.y;out.z+=e.z;out.rain=e.rain;
        }
    }else if(thermal>0 && h<1580.) {
        // Optional synthetic blue thermals. Centres drift and lean,
        // surrounded by a broad compensating downdraught.
        double dx=x-u*speed*(.58*t+.061*z);
        double dy=y-v*speed*(.58*t+.061*z);
        constexpr double pitch=1360.;
        int i0=int(floor(dx/pitch)),j0=int(floor(dy/pitch));
        for(int i=i0-2;i<=i0+2;i++) for(int j=j0-2;j<=j0+2;j++) {
            const double px=dx-pitch*(i+.14+.72*hash01(i,j));
            const double py=dy-pitch*(j+.14+.72*hash01(i+31,j-17));
            double seed=hash01(i+51,j+27);
            double width=(85.+48.*seed+.045*h)*1.69;
            double d2=(px*px+py*py)/(width*width);
            if(d2>=18.) continue;
            double life=.5+.5*sin(seed*19.+t*.015);
            double gain=thermal*(2.65+1.35*seed)*(.2+.8*life)*smooth(h/100.)*smooth((1580.-h)/400.);
            out.z+=gain*soaring::convection::circulation(d2,py/width,.78*smooth(h/215.))*smooth((18.-d2)*.25);
            double entrain=.15*gain*exp(-.4*d2)/width;
            out.x-=px*entrain;
            out.y-=py*entrain;
        }
    }
    return out;
}
