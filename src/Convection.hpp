// Deterministic shallow-convection solver. Internal implementation for Weather.cpp and its tests.
// The simulation owns time. A thread-local rolling cache accelerates pure,
// out-of-order (scenario, land, time) queries without changing the answer.
#pragma once
#include "Soaring.hpp"

namespace soaring {

namespace convection {
// Reuse the same spatial basis as the existing terrain gust solver.
double eddyNoise(double x,double y,int seed);
constexpr double step=6., pitch=2380., slab=45., g=9.80665, cp=1005., latent=2.5e6;
constexpr int levels=52;
// L-shaped region plus an upwind fetch of at least 17 km at every edge.
// Fixed source coordinates keep the simulation independent of camera or route.
constexpr int west=-25,east=35,south=-14,north=27,nx=east-west,ny=north-south;
static_assert(west*pitch<RangeGrid::west-17000.&&east*pitch>RangeGrid::east+17000.&&
              south*pitch<RangeGrid::south-17000.&&north*pitch>RangeGrid::north+17000.);
inline double clip(double u){return std::clamp(u,0.,1.);}
inline double ease(double u){u=clip(u);return u*u*(3.-2.*u);}
inline double sq(double u){return u*u;}
inline uint32_t scramble(uint32_t n){
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;n^=n>>16;return n;
}
inline double variate(uint32_t id,uint32_t lane){
    return scramble(id+lane*0x9e3779b9u)*(1./4294967296.);
}

// Two advected moisture layers. Centres, optical thickness and base
// heights are functions of the air mass, never of camera or draw distance.
// A finite tile search bounds work but does not clip the field at the map.
inline void aloft(int day,int ordinal,uint32_t seed,double speed,double heading,double humidity,
                  double t,double x,double y,double radius,Field& out){
    if(day!=Fair&&day!=Shear)return;
    for(int kind:{1,2}){
        bool high=kind==2;
        double pitch=high?11800.:9600.;
        double turn=heading+(high?.68:.33)*(day==Shear?1.:.69);
        double velocity=(high?9.2:3.6)+speed*(high?1.79:1.43);
        double u=-std::sin(turn),v=-std::cos(turn);
        double offset=t*velocity;
        double X=x-offset*u,Y=y-offset*v;
        double R=radius+(high?6100.:4300.);
        uint32_t mass=scramble(seed+uint32_t(ordinal)*8329u+uint32_t(kind)*78799u);
        for(int j=int(std::floor((Y-R)/pitch));j<=int(std::floor((Y+R)/pitch));++j)
        for(int i=int(std::floor((X-R)/pitch));i<=int(std::floor((X+R)/pitch));++i){
            uint32_t id=scramble(mass+uint32_t(i)*0x1cd1342du+uint32_t(j)*0xfba253bbu);
            auto pick=[&](int k){return variate(id,k);};
            double phase=t*(high?.0004:.00059)+6.283185307*pick(1);
            double wet=.54*pick(2)+.3*std::cos(phase)+.5*(day==Shear?.73:.58)
                      +(high?64.:124.)*humidity;
            double density=ease((wet-(high?.39:.58))/.43);
            if(density<=0.)continue;
            Cloud c;
            c.kind=kind;c.id=id;
            c.x=float((i+.04+.92*pick(3))*pitch+offset*u);
            c.y=float((j+.04+.92*pick(4))*pitch+offset*v);
            c.base=float((high?6000:3440)+(pick(5)-.5)*(high?900.:540.)+55.*std::sin(phase));
            c.depth=float((high?260.:180.)+(high?230.:180.)*pick(6));
            c.rx=float((high?1900.:1100.)+(high?2100.:1350.)*pick(7));
            c.ry=float((high?1250.:920.)+(high?1800.:1380.)*pick(8));
            c.water=float(density*((high?.038:.10)+(high?.071:.26)*pick(9)));
            c.age=.5f-.5f*float(std::cos(phase));
            c.seconds=float(t);c.rise=0;
            double stretch=(high?1130.:790.)*(.37+.63*pick(10));
            c.shearX=float(u*stretch);c.shearY=float(v*stretch);
            if(sq(c.x-x)+sq(c.y-y)<=sq(radius+std::max(c.rx,c.ry)+stretch))
                out.push_back(c);
        }
    }
}

struct Profile {
    double ux,uy,shiftX,shiftY,cap,q;
    bool showers=false;
    // Bulk mixed layer. The precharged reference cases retain their fixed sounding.
    double theta=293.15, dawn=293.15, initialQ=0., maxCap=1850., meanSensible=0.;
    double gradient=.00395, moistureGradient=.00000044, inversion=.033;
    // Fit the water content of a representative unsaturated parcel to
    // the selected MSL height. Use the same dry lapse and geometric
    // entrainment as ascend(). Real donors keep their own heat, terrain
    // and evaporation, and must still reach saturation to make cloud.
    double target=0.;
    void setWaterForBase(){
        if(!target)return;
        constexpr double rate=.000725;
        double retained=std::exp(-rate*std::max(0.,target-85.));
        double distance=(1.-retained)*slab/std::expm1(rate*slab);
        double dry=theta-.0094*target+1.25*retained-(g/cp-.0094)*distance;
        double water=capacity(dry,pressure(target))+.00000053*(target-distance)-.00031*retained;
        q=std::clamp(water,.001,.995*capacity(theta,101325.));
    }
    explicit Profile(const Weather& w):ux(-sin(w.from)*w.speed),uy(-cos(w.from)*w.speed) {
        // A smoothly turning and strengthening wind through the mixed layer.
        double turn=w.day==Shear?.42:.078, accel=w.day==Shear?.38:.128;
        shiftX=accel*ux-turn*uy; shiftY=accel*uy+turn*ux;
        if(w.shearMS>=0.){
            // Keep the preset's veering direction, even with a calm surface.
            double scale=w.shearMS/std::hypot(accel,turn);
            shiftX=scale*(-accel*sin(w.from)+turn*cos(w.from));
            shiftY=scale*(-accel*cos(w.from)-turn*sin(w.from));
        }
        showers=w.day==Fair||w.day==Shear;
        cap=w.day==Shear?1510.:1625.;
        q=(w.day==Blue?.00535:w.day==Single?.00912:.00951)+w.moisture;
        if(w.ordinal && w.day!=Single){
            double winter=.5*(1.-std::cos((w.ordinal-192.)*(2*M_PI/365.)));
            theta=dawn=286.45-10.6*winter+std::clamp(w.temperatureBias,-20.,20.);
            q=initialQ=std::clamp((w.day==Blue?.52:.853)*capacity(theta,101325.)+w.moisture,
                                 .001,capacity(theta,101325.)*.994);
            gradient=(w.day==Shear?.00465:.00395)+winter*.0025;
            cap=230.;
            maxCap=(w.day==Shear?1550.:1830.)-560.*winter;
            inversion=(w.day==Shear?.045:.029)+winter*.008;
            // Free-air stability controls thermal depth independently
            // of which template supplied the sounding. Large-scale ascent
            // also raises the lid, even before cloud forms.
            double steep=w.lapse-5.8;
            gradient=std::clamp(gradient-.00088*steep,.00125,.009);
            maxCap+=std::clamp(435.*steep+23.*w.uplift,-670.,515.);
            inversion*=std::clamp(1.-.095*steep,.78,1.29);
            // Growth here scales as sqrt(energy / potential-temperature gradient).
            // Adjust the morning profile and inversion height together, before
            // any saturated plumes form. Terrain and latent heat still matter.
            double depth=std::clamp(w.mixingDepth,.7,1.5);
            gradient/=depth*depth;
            maxCap=std::min(2500.,maxCap*depth);
        }
        target=fronts::targetBase(w);setWaterForBase();
    }
    // Advect a changing sounding through the mixed layer without losing
    // local heat, evaporation or the history of a growing inversion.
    void force(const Weather& w){
        Profile next(w);
        theta+=next.dawn-dawn;dawn=next.dawn;
        q=std::clamp(q+next.initialQ-initialQ,.001,capacity(theta,101325.)*.995);
        initialQ=next.initialQ;gradient=next.gradient;inversion=next.inversion;
        maxCap=next.maxCap;target=next.target;setWaterForBase();
    }
    static double shear(double z){return std::clamp(z/1500.,0.,1.6);}
    static double pressure(double z){return 101325.*std::pow(1.-.0094*z/293.15,3.636);}
    static double capacity(double T,double p) {
        double es=611.2*std::exp(17.67*(T-273.15)/(T-29.65));
        return .622*es/(p-.378*es);
    }
    double temperature(double z,double ceiling)const{
        return theta-.0094*z+inversion*std::clamp(z-ceiling,0.,250.);
    }
    // Encroachment into an initially stable layer: integrate sensible heat
    // against the area of the triangle in the potential-temperature profile.
    // New air entrained through the cap is drier. Surface evaporation supplies
    // water. Manual mode supplies the humidity boundary condition instead.
    void evolve(double sensible,double evaporated,double dt){
        constexpr double rho=1.19;
        meanSensible+=(1.-std::exp(-dt/360.))*(sensible-meanSensible);
        double previous=cap;
        // Include a modest entrainment heat flux from the warm inversion.
        double kinematic=1.18*std::max(0.,sensible-12.)/(rho*cp);
        cap=cap>maxCap?maxCap+(cap-maxCap)*std::exp(-dt/1200.):
            std::min(maxCap,std::sqrt(cap*cap+2.*kinematic*dt/gradient));
        double added=std::max(0.,cap-previous);
        double overflow=std::max(0.,kinematic*dt-.5*gradient*added*(cap+previous));
        double increase=gradient*added+overflow/cap;
        theta+=increase-(theta-dawn)*dt/(meanSensible<28.?9000.:125000.);
        // Drying from mixing with free air above the inversion. Height is in m.
        double upper=std::max(.001,initialQ-.00132-.00000106*(previous+cap)*.5);
        if(target){setWaterForBase();return;}
        q+=(added*(upper-q)+evaporated*dt/rho)/cap;
        q=std::clamp(q,.001,capacity(theta,101325.)*.995);
    }
};

// One heat store per catchment. H is sensible energy accumulated in the
// shallow mixed layer (J/m²) and m evaporated water held there (kg/m²).
struct Patch {
    double x,y,h,incident,latentFraction,skin,H,m,threshold,shade,delay;
    uint32_t id,sequence;
    double absorptance=0,hx=0,hy=0;
    size_t first=0,count=0;
    double focus=0,limit=0,supply=0;
    void absorb(double dt){
        double radiation=std::max(0.,incident*(.235+.765*shade)-58.);
        // Integrate the first-order soil/skin store exactly for uniform forcing.
        double old=skin, gain=radiation*120.;
        skin=gain+(skin-gain)*std::exp(-dt/120.);
        double turbulent=.815*(radiation*dt+old-skin); // 18.5% conduction
        double mixed=std::exp(-dt/1750.);
        H=H*mixed+turbulent*(1.-latentFraction);
        m=m*mixed+turbulent*latentFraction/latent;
        delay-=dt;
    }
};

struct Slice {float time=0,w=0,liq=0;};
// Dimensionless vertical profile. With d = squared elliptical distance
// the area element is constant in d. Integral from zero to infinity is
// A + B - 2*(A+B)/2 = 0. Return flow is concentrated in the shoulder.
// The azimuthal term is odd and leans the sink into one side of the shell.
inline double circulation(double d,double side,double organised=0.){
    // With entrainment the centre becomes a shoulder broad enough to
    // turn in. Match the return term analytically at every intermediate
    // profile. Neither the launch flux nor the axis velocity is increased.
    double B=.49+.33*organised;
    double fall=.5*(.86+B)*d*d;
    return std::exp(-d)*(.86+B*d-fall*(1.+.115*side/std::sqrt(1.+d)));
}
// Reduce the excess in the centre of a well-fed plume without taking
// the same fraction away at the edge of an orbit. The correction has
// zero area integral: x=2d, integral exp(-x)(1+x-x*x) = 1+1-2.
// It is flat at the axis and returns the displaced air in the shell.
inline double coreExchange(double d){
    double x=2.*d;
    return std::exp(-x)*(1.+x-x*x);
}
struct Pulse {
    uint32_t id;
    double x,y,h,start,feed,cap,r,shape,peak;
    double lcl=0,wetAt=0,crestAt=0,evap=0,liquid=0;
    int n=0;
    bool local=false;
    double coherence=0., train=0.;
    double exchange=0., shoulder=0.;
    void organise(const Weather& w){
        // Variation belongs to the parcel, never the glider. Keep the
        // occasional tight bubble, more pronounced in sheared conditions.
        double intact=.52+.48*ease(variate(id,88));
        double storm=fronts::convectiveRain(w.pattern)?1.-w.coverage*(.32+.20*w.severity):1.;
        double broken=w.day==Shear?.38:storm;
        if(w.shearMS>=0.){
            // The existing shear-day coherence loss is gradual in manual mode.
            broken=storm*(1.-.70*ease((w.shearMS-.5)/5.5));
        }
        coherence=intact*broken;
        if(w.ordinal && w.day!=Single){
            // Shallower mixing and modest surface heating favour lateral
            // detrainment. Reserve the steepest profiles for deep, dry or
            // strongly heated air. Keep each parcel consistent in replay.
            double deep=ease((std::max(0.,w.mixingDepth-1.)+
                              .77*std::max(0.,w.heating-1.))/.22);
            double spread=(1.-deep)*(.82+.18*broken);
            exchange=.120*spread*(.92+.16*variate(id,196));
            shoulder=.061*spread*(.72+.38*coherence);
        }
    }
    std::array<Slice,levels> column{};
    double end()const{return start+crestAt+feed+evap;}
    // Integrate an entraining warm parcel in height. k is specific kinetic
    // energy. chi is moist static energy / cp. Water changes phase at fixed
    // chi. Total water and chi are diluted together at each height step.
    double trapped=0.;
    void ascend(const Profile& env,double anomaly,double vapour){
        double T0=env.temperature(h,cap)+anomaly;
        double qt=vapour, k=.5*1.35*1.35;
        double chi=T0+(g*h+latent*qt)/cp;
        // Small packets have a larger mixing interface for each unit
        // of mass. Many dilute before reaching saturation or the lid.
        double rate=local?.00325+.00320*variate(id,6):.00053+.00039*variate(id,6);
        double mix=1.-std::exp(-slab*rate);
        double elapsed=0.,previous=0.;
        column[0]={0.f,1.35f,0.f};
        for(int i=1;i<levels;++i){
            double z=h+i*slab;
            double Tenv=env.temperature(z,cap);
            double qenv=env.q-.00000053*z-.0025*ease((z-cap)/250.);
            chi+=mix*(Tenv+(g*z+latent*qenv)/cp-chi);
            qt+=mix*(qenv-qt);
            double dry=chi-(g*z+latent*qt)/cp;
            double p=Profile::pressure(z), excess=qt-Profile::capacity(dry,p);
            double cloud=0.;
            // Short-lived intralayer eddies lose coherence after a few
            // turnovers. They are a dry sub-cloud closure. Condensed
            // updrafts are carried by the catchment-scale circulation.
            if(local&&(excess>0.||elapsed>2.15*feed||(z-h)*rate>2.32)){
                n=i;column[i]={float(elapsed+2.*slab/std::sqrt(2.*k)),0.f,0.f};
                elapsed=column[i].time;
                break;
            }
            if(excess>0.){
                if(!lcl){
                    double f=clip(-previous/(excess-previous));
                    lcl=z-(1.-f)*slab;
                    wetAt=elapsed+f*slab/std::sqrt(2.*k);
                }
                double lo=0.,hi=excess;
                for(int j=0;j<10;++j){
                    double q=.5*(lo+hi);
                    if(qt-q>Profile::capacity(dry+latent*q/cp,p))lo=q;
                    else hi=q;
                }
                cloud=.5*(lo+hi);
            }
            previous=excess;
            double Tv=(dry+latent*cloud/cp)*(1.+.608*(qt-cloud)-cloud);
            double B=g*(Tv/(Tenv*(1.+.608*qenv))-1.);
            double drag=local?.0031*std::max(1.,102./r):.0031;
            double next=std::max(0.,k+slab*(B-drag*k));
            elapsed+=2.*slab/(std::sqrt(2.*k)+std::sqrt(2.*next));
            n=i;
            // Retain the maximum condensed water in the rising column.
            // A drier last slice must not switch a mature cloud off and on.
            liquid=std::max(liquid,cloud);
            column[i]={float(elapsed),float(std::sqrt(2.*next)),float(liquid)};
            k=next;
            if(k<.025)break;
        }
        peak=h+n*slab;
        crestAt=elapsed;
        evap=lcl?87.+138.*clip(liquid/.00115):0.;
        if(lcl&&env.initialQ){
            double rh=(env.q-env.moistureGradient*cap)/
                       Profile::capacity(env.temperature(cap,cap),Profile::pressure(cap));
            // More condensate survives detrainment into a moist, stable lid.
            // Its lifetime extends beyond that of the supplying thermal.
            trapped=ease((rh-.83)/.22)*ease((peak-cap+25.)/155.)*
                    ease((liquid-.00012)/.00065)*clip((env.inversion-.012)/.024);
            evap+=355.*trapped;
        }
    }

    Slice at(double z)const{
        double f=std::clamp((z-h)/slab,0.,double(n)-.0001);
        int i=int(f); const auto &a=column[i],&b=column[i+1]; float t=float(f-i);
        return {a.time+t*(b.time-a.time),a.w+t*(b.w-a.w),a.liq+t*(b.liq-a.liq)};
    }
    // The first parcel sees the mean wind to this level. Feeding parcels
    // leave a moving convergence line nearer the ground. After supply ends,
    // residual water travels at the wind of the layer where it remains.
    void centre(const Profile& env,double z,double age,double arrival,double &X,double &Y)const{
        double following=std::max(0.,age-arrival);
        double inFeed=std::min(following,feed);
        double residual=following-inFeed;
        double adv=arrival+.88*inFeed+residual;
        double shear=arrival*Profile::shear(.5*(h+z))+residual*Profile::shear(z);
        X=x+env.ux*adv+env.shiftX*shear;
        Y=y+env.uy*adv+env.shiftY*shear;
    }
    // Expansion only above the source. Keep the original source mass,
    // condensation and cloud footprint, and allow more lateral mixing in
    // the rising air. The axis meander stays in original world metres.
    double nominal(double z)const{return r+2.15*std::sqrt(std::max(0.,z-h));}
    double scale(double z)const{
        // Monotone in height for the spatial index. Expansion starts
        // above the source so donor mass and condensation are unchanged.
        return nominal(z)*(1.+(local?.515:.375)*ease((z-h)/260.)+
                           ((local?.46:.39)*coherence+shoulder)*ease((z-h)/215.));
    }
    ThermalCore axis(const Profile& env,double z,double t)const{
        auto q=at(z);
        double X,Y,age=t-start;
        centre(env,z,age,q.time,X,Y);
        double radius=nominal(z);
        double bend=id%253+z*.008+t*.013;
        X-=.24*radius*std::sin(bend);Y-=.19*radius*std::cos(bend*.71);
        return {id,X,Y,z,scale(z),0.,q.time+feed-age,lcl};
    }
    bool body(const Profile& env,double time,Cloud& c)const{
        const double age=time-start;
        if(!lcl || age<=wetAt || age>=crestAt+feed+evap || liquid<=0.)return false;
        double top=peak, condensate=liquid;
        if(age<crestAt){
            int i=1;
            while(i<n&&age>column[i].time)++i;
            double f=clip((age-column[i-1].time)/(column[i].time-column[i-1].time));
            top=h+(i-1+f)*slab;
            condensate=column[i-1].liq+f*(column[i].liq-column[i-1].liq);
        }
        if(top<=lcl)return false;
        double remnant=ease((age-wetAt-feed)/(crestAt-wetAt+evap));
        // Loss of the lower feeder precedes the last condensate reaching
        // cloud top. Thin that detached base into a ragged veil, keeping
        // spreadout under a humid lid for longer. Use the column's own
        // travel time, independent of probe height and viewing direction.
        double detached=train>0.?ease((age-feed-at(h+.48*(lcl-h)).time-10.)/203.):0.;
        // Condensation starts over an existing broad thermal. Keep its
        // footprint nearly fixed while the head ascends through the cap.
        // Detrainment occurs only after arrival at the inversion.
        double lateral=trapped*ease((age-crestAt+12.)/230.);
        double radius=(r+2.15*std::sqrt(lcl-h))*(2.05+1.32*ease((age-wetAt)/(.89*(feed-train))))
                      *(1.+.145*remnant+.76*lateral);
        double bx,by,tx,ty;
        centre(env,lcl,age,wetAt,bx,by);
        centre(env,top,age,std::min(age,crestAt),tx,ty);
        c.x=float(bx);c.y=float(by);c.id=id;
        c.rx=float(radius*shape);c.ry=float(radius/shape);
        c.seconds=float(age-wetAt);
        c.rise=age>=crestAt?0.f:at(top).w;
        c.spread=float(lateral);
        c.base=float(lcl+remnant*(.27+.32*lateral)*(top-lcl));
        c.depth=float((top-lcl)*(1.-(.62+.16*lateral)*remnant));
        c.shearX=float(tx-bx);c.shearY=float(ty-by);
        c.age=float((age-wetAt)/(crestAt+feed+evap-wetAt));
        c.water=float(clip(condensate/.00097)*(1.-remnant)*ease((age-wetAt)/30.)/(1.+.62*lateral));
        c.water*=1.-(.91-.14*lateral)*detached;
        c.age+=float((1.-c.age)*.84*detached);
        c.rain=c.rainDx=c.rainDy=0;
        if(env.showers&&c.depth>300.f&&c.water>.38f){
            // A diagnostic warm-rain closure for the deeper, longer-lived
            // cumuli. Water path and time to coalesce both matter. A cell's
            // collection efficiency is fixed for its life, never per frame.
            double efficiency=ease((variate(id,42)-.63)/.23);
            double path=ease((c.water*c.depth-145.)/330.);
            double ageGate=ease((c.seconds-96.)/112.)*ease((.88-c.age)/.23);
            c.rain=float(efficiency*path*ease((c.water-.38)/.21)*ease((c.depth-300.)/190.)*ageGate);
            // Drops fall through air moving more slowly than the source.
            // The common translational velocity cancels in a moving frame.
            double shear=.5*Profile::shear(c.base);
            c.rainDx=float(-(.085*env.ux+shear*env.shiftX)/5.5);
            c.rainDy=float(-(.085*env.uy+shear*env.shiftY)/5.5);
        }
        return c.depth>.01f&&c.water>.000001f;
    }
    void contribute(const Profile& env,double X,double Y,double z,double height,double t,Wind& v)const{
        double age=t-start;
        if(z<=h||z>=peak||age<=0.||age>=crestAt+feed+39.)return;
        auto q=at(z);
        double offset=age-q.time;
        if(offset< -30.||offset>feed+39.)return;
        double cx,cy;
        centre(env,z,age,q.time,cx,cy);
        double a=scale(z), u=(X-cx)/a, b=(Y-cy)/a;
        if(u*u+b*b>36.)return;
        // Coherent, moving eddies within the plume. The linear transform
        // leaves area unchanged. The wider return flow has the same
        // integrated vertical flux as the undisturbed core.
        double phase=id%253;
        double bend=phase+z*.008+t*.013;
        double tau=phase+t*.042-z*.014;
        double wobble=nominal(z)/a;
        double U=(u+.24*wobble*std::sin(bend))/shape;
        double V=(b+.19*wobble*std::cos(bend*.71))*shape;
        double d=U*U+V*V;
        double envelope=ease((offset+30.)/93.)*ease((feed+39.-offset)/107.);
        double release=ease((z-h)/85.)*ease(height/72.)*envelope;
        if(d>=18.)return;
        double W=release*q.w*ease(age/10.)*ease((peak-z)/65.)*ease((18.-d)*.25);
        double across=U*std::cos(phase)+V*std::sin(phase);
        double organised=coherence*ease((z-h)/215.);
        // Dilution: approximately conserve upward kinetic energy flux
        // across the whole horizontal profile. Area * velocity^3 is
        // constant. The dimensionless integral of max(profile,0)^3 grows
        // by 1 + .235 k + .031 k², fitted by integrating in squared radius.
        // The donor and cloud solver still use the unmodified source flux.
        double original=nominal(z)*(1.+(local?.515:.375)*ease((z-h)/260.));
        double spread=a/original;
        W/=std::cbrt(spread*spread*(1.+organised*(.235+.031*organised)));
        double strength=circulation(d,across,organised);
        if(exchange>0. && W>1.88)
            strength-=exchange*ease((z-h)/215.)*ease((W-1.88)/.91)*coreExchange(d);
        if(d>9.){v.z+=W*strength;return;}
        // Broad coherent lift. An undulating shear zone gives a sustained
        // differential across the wing, with finer eddies at the rim.
        double inner=std::exp(-.74*d)*ease((9.-d)*.5);
        double rim=std::exp(-1.21*sq(d-1.38));
        double mix=eddyNoise(1.45*u+.29*tau,1.45*b+phase,int(id&32767));
        double ax=X-.88*env.ux*t,ay=Y-.88*env.uy*t;
        int seed=int((id>>16)&32767);
        double curl=eddyNoise(ax/44.+z*.019,ay/46.-z*.016,seed);
        double roll=eddyNoise((ax+.45*ay)/23.-z*.014,(ay-.45*ax)/26.+z*.027,seed-37011);
        // Concentrate small-scale breakup on the perimeter. The same
        // moving eddies still load each wing independently.
        double gust=(.143*mix+.062*curl)*inner*(1.-.46*organised)
                    +(.197*curl+.098*roll)*rim;
        v.z+=W*(strength+gust);
        double radial=W*.207*inner*(1.-1.7*ease((z-cap+112.)/300.));
        double twist=W*(.026*inner+.098*rim)*roll;
        // Short transverse gusts under the edge of the growing cell.
        // The fin sees their delayed arrival independently of the wing.
        double cross=eddyNoise(ax/17.+z*.08,ay/21.-z*.053,seed-50313);
        double shear=W*(.118*rim+.026*inner)*cross;
        v.x+=-U*radial+twist*V+W*.26*gust-shear*std::sin(phase);
        v.y+=-V*radial-twist*U-W*.32*gust+shear*std::cos(phase);
    }
};

#include "SurfaceAir.hpp"

struct World {
    int day=0;
    uint32_t seed=0;
    double heading=0,speed=0,tick=0;
    Profile env{Weather{}};
    const void* terrain=nullptr;
    const void* fine=nullptr;
    const void* cover=nullptr;
    const void* range=nullptr;
    const void* regionalCover=nullptr;
    std::vector<Patch> sites;
    std::vector<Exposure> collectors;
    std::vector<Flux> stores;
    std::vector<Pulse> active;
    Rolls rolls;
    std::vector<size_t> near;
    // Only a condensed plume can cast a cloud shadow or rain. The column
    // is immutable after ascent. Preserve release order across compaction
    // and checkpoint restores, so optical depths accumulate identically.
    std::vector<size_t> cloudPool;
    void indexClouds(){
        cloudPool.clear();
        for(size_t i=0;i<active.size();++i)
            if(active[i].lcl&&active[i].liquid>0.)cloudPool.push_back(i);
    }
    std::vector<size_t> rainPool,rainCells;
    // Optical candidates are immutable between release steps. Drop
    // shallow, short-lived bubbles before traversing the display list.
    std::vector<size_t> signPool;
    bool signsIndexed=false;
    bool rainIndexed=false;
    double rainX=1.e9,rainY=0.,rainT=0.;
    Field rainShafts;
    double shaftTime=0.;
    // Rebuild only on the first air query after a release step. Advected
    // bounds cover the entire column and the rewind interval for birds.
    std::vector<std::vector<size_t>> bins;
    bool indexed=false;
    Field high;
    double qx=0,qy=0,qz=0,qt=0;
    int ordinal=0,fieldSources=2;
    double heating=1.,moisture=0.;
    Weather patternState{},forcing{};
    // Clone the evolving state and its independent release sequences. Omit
    // fixed surface geometry, instantaneous cloud images and query caches.
    struct Checkpoint {
        double when;
        std::vector<Patch> sites;
        std::vector<Flux> stores;
        std::vector<Pulse> active;
        Rolls rolls;
        Profile env;
    };
    std::vector<Checkpoint> saves;
    void save(){
        // A full map checkpoint includes every active column. Keep the
        // recent hour and widely spaced restart points for longer seeks.
        saves.erase(std::remove_if(saves.begin(),saves.end(),[&](const Checkpoint& c){
            return c.when<tick-3600.&&std::fmod(c.when,14400.)!=0.;
        }),saves.end());
        saves.push_back({tick,sites,stores,active,rolls,env});
    }
    void restore(const Checkpoint& c){
        tick=c.when;sites=c.sites;stores=c.stores;active=c.active;rolls=c.rolls;env=c.env;
        indexClouds();
        near.clear();indexed=signsIndexed=rainIndexed=false;qx=rainX=1.e9;
    }

    void release(Patch& p,double now,bool single=false){
        auto id=scramble(p.id+(++p.sequence)*0xe995a383u);
        double ratio=clip((p.H-64000.)/130000.);
        Pulse a{};
        a.id=id;a.h=p.h;a.start=now;a.x=p.x;a.y=p.y;
        a.cap=env.cap+135.*(2.*variate(id,17)-1.);
        a.r=65.+60.*variate(id,4)+28.*ratio;
        a.shape=.78+.51*variate(id,19);
        a.feed=149.+150.*variate(id,9)+89.*ratio;
        double mass=80.+40.*variate(p.id,2);
        if(single){
            a.r=122.;a.shape=1.12;a.cap=1610.;a.feed=344.;mass=90.;
        }else if(ordinal){
            a.cap=std::max(p.h+108.,env.cap+88.*(2.*variate(id,17)-1.));
            // Differential convergence changes dilution and width. Launch
            // mass, temperature anomaly and duration share the same fuel.
            mass*=1.17-.21*p.focus;
            a.r*=.82+.115*p.focus;
            a.feed*=.88+.12*p.focus;
        }
        double vapour=std::min(.00083,p.m/mass);
        double anomaly=p.H/(mass*cp);
        a.organise(forcing);
        a.ascend(env,anomaly,env.q-.00000053*p.h+vapour);
        if(ordinal&&!single){
            // A catchment can sustain a train of parcels while its ground
            // flux replenishes the inflow. Freeze the estimate at release
            // for deterministic seek and debit that inflow in collect().
            // Depends on the source and shear, never on cloud presence.
            double heatingNow=ease((env.meanSensible-32.)/119.);
            double shear=std::hypot(env.shiftX,env.shiftY);
            double intact=(.13+.87*a.coherence)*(1.-.62*ease((shear-1.)/6.));
            double depth=ease((a.peak-a.h-290.)/520.);
            a.train=heatingNow*depth*intact*(.22+.78*ease((p.H-74000.)/46000.))*(335.+242.*ratio+212.*variate(id,53));
            a.feed+=a.train;
            p.supply=a.train;
        }
        if(a.lcl&&a.liquid>0.)cloudPool.push_back(active.size());
        active.push_back(a);
        if(ordinal&&!single)rolls.depart(a,env,speed);
        p.H=0.;
        p.m=std::max(0.,p.m-vapour*mass);
        p.delay=(ordinal?.78:.45)*a.feed;
        p.threshold=p.limit=82000.+89000.*variate(id,22);
    }
    // Field-scale thermals. Each packet is supplied by loss from a
    // single donor to its immediate surroundings. No extra surface flux
    // enters the mixed-layer temperature or moisture budget.
    static uint32_t nextLocal(const Exposure& s,const Flux& f){
        return scramble(s.id+0xb542c7e3u+(f.sequence+1)*0xb028bcc1u);
    }
    static double thresholdFor(const Exposure& s,const Flux& f){
        double convergence=std::clamp(1.+.37*f.roll,.65,1.4);
        return (11000.+11800.*variate(nextLocal(s,f),3))/(s.easeRelease*convergence);
    }
    void mixLocal(const Exposure& s,Flux& f,bool keep=true){
        // Select a repeatable subset of physical donor sites, preserving
        // the budgets and the main plume sequence for comparisons.
        if(s.marine||fieldSources<1||(fieldSources==1&&variate(s.id,71)>=.4))return;
        if(f.delay>0.||f.mixedHeat<3400.||env.meanSensible<18.)return;
        if(f.mixedHeat<thresholdFor(s,f))return;
        uint32_t id=nextLocal(s,f);
        Pulse a{};a.local=true;
        a.x=s.x;a.y=s.y;a.h=s.h;a.id=id;a.start=tick+surfaceStep*variate(id,7);
        a.cap=std::max(a.h+80.,env.cap+78.*(2.*variate(id,18)-1.));
        a.shape=.79+.50*variate(id,19);
        a.feed=170.+91.*variate(id,9);
        a.r=67.+32.*variate(id,4);
        // Flux-equivalent launch mass per unit donor area. At 1.35 m/s
        // the envelope integrates to feed-31 s. The centred core minus
        // its broad return flow integrates to 59% positive volume. Allow
        // another two points for the asymmetric shell.
        const double mass=1.19*M_PI*sq(a.r)*1.35*(a.feed-31.)*.61/sq(pitch/6.);
        double vapour=std::min(.00052,f.mixedWater/mass);
        double anomaly=std::min(1.24,f.mixedHeat/(mass*cp));
        f.mixedHeat=std::max(0.,f.mixedHeat-anomaly*mass*cp);
        f.mixedWater=std::max(0.,f.mixedWater-vapour*mass);
        ++f.sequence;f.delay=float(a.feed+30.);
        // A local packet never condenses or feeds the rolls. Always pay
        // its full heat/water cost, even when it will expire unseen.
        if(!keep)return;
        a.organise(forcing);
        a.ascend(env,anomaly,env.q-.00000053*s.h+vapour);
        active.push_back(a);
    }
    void reset(const Weather& w,const Land& ground){
        day=w.day;seed=w.seed;heading=w.from;speed=w.speed;patternState=w;
        ordinal=w.ordinal;fieldSources=w.fieldSources;heating=w.heating;moisture=w.moisture;saves.clear();
        terrain=ground.z.data();fine=ground.crestWind.data();cover=ground.convectionCover.data();
        range=ground.region.get();regionalCover=ground.rangeCover.data();
        forcing=fronts::at(w,w.ordinal?-43200.-w.epoch:0.);
        env=Profile(forcing);sites.clear();active.clear();cloudPool.clear();near.clear();collectors.clear();
        stores.clear();rolls.reset(w);high.clear();
        tick=-1380.;indexed=signsIndexed=rainIndexed=false;qx=rainX=1.e9;
        if(day==Single){
            Patch p{};
            p.id=seed;p.x=11858.;p.y=5645.;p.h=ground.flowHeight(p.x,p.y);
            p.incident=570.;p.latentFraction=.45;p.shade=1.;
            p.threshold=143900.;
            for(int i=1;i<=150;++i){
                p.absorb(step);
                if(p.H>=p.threshold){release(p,-1126.+i*step,true);break;}
            }
            return;
        }
        sites.reserve(nx*ny);active.reserve(nx*ny*4);
        for(int j=south;j<north;++j)for(int i=west;i<east;++i){
            Patch p{};
            p.id=scramble(seed+uint32_t(i)*0xfa01d37du+uint32_t(j)*0x3eb0232bu);
            auto pick=[&](uint32_t k){return variate(p.id,k);};
            p.x=pitch*(i+.05+.90*pick(1));
            p.y=pitch*(j+.05+.90*pick(2));
            bool inside=ground.within(p.x,p.y);
            p.h=inside?ground.flowHeight(p.x,p.y):55.+40.*pick(10);
            p.threshold=p.limit=82000.+89000.*pick(16);
            p.shade=1.;
            if(!ordinal){
                // Fixed-sun reference sounding retained for the W1 tools.
                double forest=inside?clip(ground.cover(p.x,p.y,0.)/12.):0.;
                double exposure=inside?std::clamp(1.-.003*(ground.flowHeight(p.x+70,p.y-45)-p.h),.75,1.18):1.;
                p.incident=(450.+223.*pick(8))*exposure*(1.-.16*forest);
                p.latentFraction=.18+.36*pick(5)+.2*forest;
                p.skin=120.*(p.incident-58.)*.82;
                p.H=p.threshold*pick(15);p.m=.05*pick(21);
            }else{
                // Upwind buffer carries plumes onto the map. Use a finer
                // quadrature where surveyed surface data are available.
                // Use the same 36 stratified stores in every surveyed box.
                // One extra pitch keeps the boundary continuous in onshore flow.
                double gap=RangeGrid::outside((i+.5)*pitch,(j+.5)*pitch);
                bool regional=bool(ground.region);
                int n=(regional?gap<pitch*1.5:i>=0&&i<11&&j>=0&&j<4)?6:
                      (regional?gap<pitch*3.5:i>=-3&&i<14&&j>=-3&&j<7)?3:1;
                p.first=collectors.size();p.count=n*n;
                for(int k=0;k<n*n;k++){
                    uint32_t id=scramble(p.id+15779u*k);
                    double x=pitch*(i+(k%n+.10+.8*variate(id,122))/n);
                    double y=pitch*(j+(k/n+.10+.8*variate(id,123))/n);
                    Exposure s{};
                    s.locate(ground,x,y,id);collectors.push_back(s);
                }
            }
            sites.push_back(p);
        }
        if(ordinal){
            stores.resize(collectors.size());
            tick=-43200.;save();
        }else for(int i=0;i<230;++i) advance();
    }

    // Ventilate the shallow air reservoirs on the same minute cadence
    // as roll transport. Interpolate a section every donor width instead
    // of evaluating the moving head at tens of thousands of field sites.
    void marineExchange(){
        struct Station{double y,normal,trigger,flush;};
        constexpr int n=nx*6;
        std::array<Station,n+1> line;
        for(int i=0;i<=n;++i){
            fronts::marine::Head head(forcing,(west+i/6.)*pitch,tick+30.-forcing.epoch);
            double trigger=forcing.coverage*head.focus*ease(head.speed/7.);
            // Roughly six minutes for a full-strength inflow to
            // ventilate a donor. A weaker surge leaves more time to heat.
            double flush=.15*forcing.coverage*head.arrest*(.64+.36*ease(head.speed/7.));
            line[i]={head.y,head.ny,trigger,flush};
        }
        for(size_t k=0;k<stores.size();++k){
            const auto& s=collectors[k];
            if(s.marine)continue;
            double r=std::clamp((s.x/pitch-west)*6.,0.,double(n));
            int i=std::min(n-1,int(r));double q=r-i;
            const auto& a=line[i];const auto& b=line[i+1];
            double d=(s.y-(a.y+q*(b.y-a.y)))*(a.normal+q*(b.normal-a.normal));
            if(d>1530.)continue;
            auto& f=stores[k];
            if(d<200.){
                // Advect sensible and vapour anomalies out of the cold
                // wake, retaining ground energy and the bulk flux budget.
                double keep=1.-(a.flush+q*(b.flush-a.flush))*(1.-ease((d+890.)/1090.));
                f.heat*=keep;f.water*=keep;
                f.mixedHeat*=keep;f.mixedWater*=keep;
            }
            if(d> -230.){
                // Favour hot donors entering the nose over the next few
                // minutes. Convergence lowers the release threshold but
                // only the stored heat can deliver a new thermal.
                double pinch=sq(std::max(0.,1.-sq((d-650.)/880.)));
                f.roll+=float(.65*pinch*(a.trigger+q*(b.trigger-a.trigger))*(1.-f.roll));
            }
        }
    }

    void sunlightOnTerrain(Sun sun){
        // Coarse horizon interpolated in solar azimuth. Direct beam uses
        // the facet normal, diffuse sky remains when the beam is occulted.
        double a=std::atan2(sun.x,sun.y)*(4./M_PI)+8.;
        int i=int(a)&7,j=(i+1)&7;
        double f=a-std::floor(a);
        double slope=sun.z/std::max(.001,std::hypot(double(sun.x),double(sun.y)));
        double flux=sun.z<=0?0.:forcing.heating*1.36*std::exp(-.13/std::max(.03,double(sun.z)));
        bool transport=int(tick)%60==0;
        if(transport)rolls.transport();
        for(size_t k=0;k<stores.size();k++){
            const auto& s=collectors[k];auto& u=stores[k];
            double horizon=s.horizon[i]+f*(s.horizon[j]-s.horizon[i]);
            double up=std::max(0.f,s.nz*sun.z+s.nx*sun.x+s.ny*sun.y);
            u.shade=float(ease((slope-horizon+.011)/.022));
            u.incoming=float(s.absorptance*flux*(.22*sun.z+.78*up));
            if(transport)u.roll=rolls.at(s.x,s.y);
        }
        if(transport&&forcing.pattern==fronts::SeaBreeze)marineExchange();
    }

    void shade(const Cloud& c,Sun sun){
        ShadowRay ray(c,sun);
        // Conservatively span the local terrain range [-20,300] m MSL.
        double x=ray.cx+140.*ray.sx,y=ray.cy+140.*ray.sy;
        double rw=ray.ex+160.*std::abs(ray.sx),rh=ray.ey+160.*std::abs(ray.sy);
        int i0=std::max(west,int(std::floor((x-rw)/pitch)));
        int i1=std::min(east-1,int(std::floor((x+rw)/pitch)));
        int j0=std::max(south,int(std::floor((y-rh)/pitch)));
        int j1=std::min(north-1,int(std::floor((y+rh)/pitch)));
        for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i){
            auto& p=sites[i-west+nx*(j-south)];
            if(!ordinal){p.shade*=transmittance(c,p.x,p.y,p.h,sun);continue;}
            for(size_t k=p.first;k<p.first+p.count;k++){
                const auto& s=collectors[k];
                if(std::abs(s.x-x)>rw||std::abs(s.y-y)>rh)continue;
                stores[k].shade*=float(s.h<=c.base?ray.below(s.x,s.y,s.h):
                                              transmittance(c,s.x,s.y,s.h,sun));
            }
        }
    }

    // Independent finite stores feed a common release. The hottest viable
    // trigger can move to a different field on each cycle. Collect most of
    // the heat near that trigger, retaining remote stores and excess water.
    void collect(Patch& p){
        size_t trigger=p.first;
        double intensity=-1.,mean=0.;
        for(size_t k=p.first;k<p.first+p.count;k++){
            auto& f=stores[k];const auto& s=collectors[k];
            if(p.supply>0.){
                // Divert a share of recharging heat and vapour into the
                // departing column. Do not reuse it for the next trigger.
                double draw=std::min(.075,p.supply*.00375);
                f.heat*=1.-draw;f.water*=1.-draw;
            }
            double w=s.marine?-1.:f.heat*s.easeRelease*(1.+.88*f.roll);
            mean+=f.heat;
            if(w>intensity){intensity=w;trigger=k;}
        }
        p.H=mean/p.count;
        p.supply=std::max(0.,p.supply-surfaceStep);
        p.delay-=surfaceStep;
        p.focus=stores[trigger].roll;
        p.threshold=p.limit*(1.22-.29*p.focus+.57*std::max(0.,-p.focus));
        if(p.delay>0.||intensity<0.||.74*p.H+.26*intensity<p.threshold)return;
        const auto& lead=collectors[trigger];
        double H=0.,m=0.,mass=0.,mx=0.,my=0.,height=0.,sum=0.;
        double take[36];
        for(size_t k=p.first;k<p.first+p.count;k++){
            const auto& s=collectors[k];auto& f=stores[k];
            double d2=(sq(s.x-lead.x)+sq(s.y-lead.y))/sq(1160.);
            double influence=sq(std::max(0.,1.-d2));
            double kappa=.70+.30*influence;
            take[k-p.first]=kappa;
            H+=f.heat*kappa;m+=f.water*kappa;mass+=kappa;
            double link=f.heat*(.012+influence)*(1.+.6*f.roll);
            mx+=link*s.x;my+=link*s.y;height+=link*s.h;sum+=link;
        }
        if(sum<=0.||H/mass<.69*p.threshold)return;
        p.x=mx/sum;p.y=my/sum;p.h=height/sum;
        p.H=H/mass;p.m=m/mass;
        release(p,tick);
        double drawn=m>0?clip(1.-p.m*mass/m):0.;
        for(size_t k=p.first;k<p.first+p.count;k++){
            auto& u=stores[k];
            u.heat*=1.-take[k-p.first];
            u.water*=1.-drawn*take[k-p.first];
        }
    }

    double cadence()const{return ordinal?surfaceStep:step;}
    void advance(bool keep=true){
        const double dt=cadence();
        Sun sun=sunlight(ordinal,tick+.5*dt);
        if(ordinal && sun.z<=0 && active.empty() && tick<0){tick+=dt;return;}
        forcing=fronts::at(patternState,tick+.5*dt-patternState.epoch);
        if(ordinal&&patternState.trend.active())env.force(forcing);
        if(ordinal)sunlightOnTerrain(sun);
        else for(auto& p:sites)p.shade=1.;
        if(sun.z>0){
            for(size_t i:cloudPool){
                const auto& a=active[i];
                Cloud c;
                if(a.body(env,tick+.5*dt,c)){
                    fronts::adjust(c,forcing,tick+.5*dt-patternState.epoch,a.h);
                    shade(c,sun);
                }
            }
            high.clear();
            // Include every elevated cell that could shadow the source
            // domain, including cells whose centre lies well outside it.
            double radius=.5*pitch*std::hypot(nx,ny)+2100.*std::hypot(sun.sx(),sun.sy());
            aloft(day,ordinal,seed,speed,heading,forcing.moisture,tick+.5*dt,
                  .5*(west+east)*pitch+4800.*sun.sx(),
                  .5*(south+north)*pitch+4800.*sun.sy(),radius,high);
            for(auto& c:high)shade(c,sun);
            // Explicitly shade the stores under the same advancing sea-breeze
            // cumulus and rain shafts as the scene. A solid deck is already
            // represented by the reduced insolation in its weather recipe.
            if(fronts::convectiveRain(forcing.pattern)||forcing.pattern==fronts::SeaBreeze||
               forcing.pattern==fronts::Overgrowth){
                high.clear();
                fronts::append(high,forcing,.5*(west+east)*pitch,.5*(south+north)*pitch,
                               tick+.5*dt-patternState.epoch,.5*pitch*std::hypot(nx,ny));
                for(const auto& c:high)shade(c,sun);
            }
        }
        tick+=dt;
        if(!ordinal||int(tick)%60==0){
            cloudPool.clear();
            size_t out=0;
            for(size_t i=0;i<active.size();++i){
                const auto& a=active[i];
                if(a.end()+180.<tick)continue;
                if(a.lcl&&a.liquid>0.)cloudPool.push_back(out);
                if(out!=i)active[out]=a;
                ++out;
            }
            active.resize(out);
        }
        if(ordinal){
            double sensible=0.,vapour=0.;int n=0;
            for(size_t k=0;k<stores.size();k++){
                double H=0.,m=0.;
                stores[k].charge(collectors[k],H,m);
                // The land boundary layer is not a mean including the sea.
                if(collectors[k].mapped&&!collectors[k].marine){sensible+=H;vapour+=m;++n;}
            }
            if(n>0)env.evolve(sensible/(n*dt),vapour/(n*dt),dt);
            for(auto& p:sites){
                if(p.count>=9)
                    for(size_t k=p.first;k<p.first+p.count;++k)
                        mixLocal(collectors[k],stores[k],keep);
                collect(p);
            }
        }else for(auto& p:sites){
            p.absorb(dt);
            if(p.delay<=0. && p.H>=p.threshold)release(p,tick);
        }
        indexed=signsIndexed=rainIndexed=false;qx=rainX=1.e9;
    }
    void sync(const Weather& w,const Land& land,double t,bool airOnly){
        if(day!=w.day||seed!=w.seed||heading!=w.from||speed!=w.speed||
           patternState.shearMS!=w.shearMS||patternState.cloudBaseMSL!=w.cloudBaseMSL||patternState.forcingKey()!=w.forcingKey()||
           patternState.temperatureBias!=w.temperatureBias||patternState.mixingDepth!=w.mixingDepth||
           (w.contrast>2.&&patternState.frontKm!=w.frontKm)||
           terrain!=land.z.data()||fine!=land.crestWind.data()||cover!=land.convectionCover.data()||
           range!=land.region.get()||regionalCover!=land.rangeCover.data()||
           ordinal!=w.ordinal||fieldSources!=w.fieldSources||heating!=w.heating||moisture!=w.moisture||
           (!ordinal&&day!=Single&&t<tick-126.))reset(w,land);
        // A bird or wing probe may be ahead of or just behind the clock.
        // Released pulse trajectories are immutable for the entire lag window.
        if(day==Single||(airOnly&&tick>t&&t>=tick-126.))return;
        if(ordinal && (tick>t || tick+1800.<=t)){
            for(auto i=saves.rbegin();i!=saves.rend();++i)if(i->when<=t){
                if(tick>t||i->when>tick)restore(*i);
                break;
            }
        }
        // A long seek still evolves every donor, roll and cloud. Do not
        // build intermediate half-hour saves which the final save evicts,
        // or dry field packets certain to expire before the next kept save.
        if(tick+cadence()>t)return;
        const double recent=std::floor(std::min(t,43200.)/1800.)*1800.-3600.;
        while(tick+cadence()<=t){
            const double next=tick+cadence();
            const double checkpoint=std::min(recent,14400.*std::ceil(next/14400.));
            // At most 2.15 feeds, plus two final 45 m steps from
            // k >= .025, a feed, start jitter and the 180 s rewind margin.
            // 3.15*261 + 4*45/sqrt(.05) + 20 + 180 < 1830 seconds.
            const bool keep=!ordinal||next+1920.>=checkpoint;
            advance(keep);
            if(ordinal&&tick>saves.back().when&&tick<=43200.&&
               (tick>=recent||tick==checkpoint)&&std::fmod(tick,1800.)==0)
                save();
        }
    }
    static constexpr int cols=(RangeGrid::east-RangeGrid::west)/1000,rows=(RangeGrid::north-RangeGrid::south+999)/1000;
    const std::vector<size_t>* candidates(double x,double y){
        if(!ordinal||day==Single||x<RangeGrid::west||x>=RangeGrid::east||
           y<RangeGrid::south||y>=RangeGrid::north||!RangeGrid::inside(x,y))return nullptr;
        if(!indexed){
            bins.resize(cols*rows);
            for(auto& b:bins)b.clear();
            for(size_t k=0;k<active.size();++k){
                const auto& p=active[k];
                double age=tick-p.start;
                if(age+surfaceStep<0.||age-126.>p.crestAt+p.feed+39.)continue;
                // mean wind time = max(arrival,age) - 0.12 * fed time.
                // arrival <= age + 30 s. Shear acts up to the column top.
                double lo=std::max(0.,age-126.-.12*p.feed);
                double hi=age+surfaceStep+30.;
                double sh=std::min(hi,p.crestAt+39.)*Profile::shear(p.peak);
                double reach=241.+6.*p.scale(p.peak);
                auto extent=[&](double a,double u,double su){
                    double left=a+std::min(u*lo,u*hi)+std::min(0.,su*sh)-reach;
                    double right=a+std::max(u*lo,u*hi)+std::max(0.,su*sh)+reach;
                    return std::pair<int,int>{int(std::floor(.001*left)),int(std::floor(.001*right))};
                };
                auto [x0,x1]=extent(p.x-RangeGrid::west,env.ux,env.shiftX);
                auto [y0,y1]=extent(p.y-RangeGrid::south,env.uy,env.shiftY);
                for(int j=std::max(0,y0);j<=std::min(rows-1,y1);++j)
                for(int i=std::max(0,x0);i<=std::min(cols-1,x1);++i)
                    bins[j*cols+i].push_back(k);
            }
            indexed=true;
        }
        return &bins[int((y-RangeGrid::south)/1000.)*cols+int((x-RangeGrid::west)/1000.)];
    }
    double rainAt(double x,double y,double z,double t){
        if(!env.showers||z>=2600.)return 0.;
        // Filter the entire field only once per surface update. Include
        // the same lag window as the aircraft and distant bird probes.
        if(!rainIndexed){
            rainPool.clear();
            for(size_t i:cloudPool){
                const auto& p=active[i];
                if(!p.lcl||p.liquid<.00036||p.peak-p.lcl<=300.||variate(p.id,42)<=.63)continue;
                if(tick+surfaceStep<=p.start+p.wetAt+96.||tick-126.>=p.end())continue;
                rainPool.push_back(i);
            }
            rainIndexed=true;
        }
        if(rainPool.empty())return 0.;
        // Keep a separate shower cache. Rain can outlive the feeding
        // plume and the camera can be far from the aircraft on replay.
        bool refresh=sq(x-rainX)+sq(y-rainY)>sq(600.)||std::abs(t-rainT)>8.;
        if(refresh){
            rainCells.clear();rainX=x;rainY=y;rainT=t;
            const double drift=speed+1.6*std::hypot(env.shiftX,env.shiftY);
            for(size_t i:rainPool){
                const auto& p=active[i];
                if(t+8.<=p.start+p.wetAt+96.||t-8.>=p.end())continue;
                double u,v;
                p.centre(env,p.lcl,t-p.start,p.wetAt,u,v);
                // Maximum mature footprint, slanted fall and drift over
                // the cache lifetime. Evaluate the actual cell each tick.
                double reach=600.+7.*p.nominal(p.lcl)+drift*(8.+.5*p.peak/5.5);
                if(sq(x-u)+sq(y-v)<=sq(reach))rainCells.push_back(i);
            }
        }
        // Build the moving footprint once for all the strip probes sharing
        // the same substep. Only the point coordinates differ between them.
        if(refresh||t!=shaftTime){
            shaftTime=t;rainShafts.clear();
            for(auto i:rainCells){
                Cloud c;
                if(active[i].body(env,t,c)&&c.rain>0)rainShafts.push_back(c);
            }
        }
        double rate=0.;
        for(const auto& c:rainShafts)rate+=c.precipitation(x,y,z);
        return clip(rate);
    }
    void local(double x,double y,double z,double height,double t,Wind& v){
        double sh=Profile::shear(z)*ease(height/175.);
        v.x+=env.shiftX*sh;v.y+=env.shiftY*sh;
        if(z>2600.)return;
        if(sq(x-qx)+sq(y-qy)>sq(240.) || std::abs(z-qz)>75. || std::abs(t-qt)>8.){
            near.clear();qx=x;qy=y;qz=z;qt=t;
            const auto* bin=candidates(x,y);
            for(size_t k=0;k<(bin?bin->size():active.size());++k){
                size_t j=bin?(*bin)[k]:k;
                auto& a=active[j];
                if(z<a.h-75.||z>a.peak+75.)continue;
                // Conservative exclusion in the local space-time block.
                if(t<a.start-8.||t>a.end()+60.)continue;
                double lo=a.at(z-75.).time,hi=a.at(z+75.).time;
                if(t-a.start+8.<lo-30.||t-a.start-8.>hi+a.feed+39.)continue;
                double dx=x-a.x,dy=y-a.y;
                double maxDrift=(speed+std::hypot(env.shiftX,env.shiftY)*1.6)*(a.crestAt+a.feed+40.);
                if(dx*dx+dy*dy>sq(240.+6.*a.scale(a.peak)+maxDrift))continue;
                double X,Y;
                a.centre(env,z,t-a.start,.5*(lo+hi),X,Y);
                // Bound the displacement under an 8s time change, 75m
                // altitude change and movement across this 240m disc.
                double shift=std::hypot(env.shiftX,env.shiftY);
                double margin=240.+(speed+shift*1.6)*(8.+.5*(hi-lo))+
                              .05*shift*(a.crestAt+40.);
                if(sq(x-X)+sq(y-Y)>sq(margin+6.*a.scale(z+75.)))continue;
                near.push_back(j);
            }
        }
        double before=v.z;
        for(auto j:near)active[j].contribute(env,x,y,z,height,t,v);
        if(patternState.contrast>2.)
            v.z=before+(v.z-before)*fronts::landFraction(fronts::at(patternState,t-patternState.epoch),x,y,t-patternState.epoch,height);
    }
};

inline World& localWorld(){
    static thread_local World cache;
    return cache;
}
inline World& world(const Weather& w,const Land& land,double t,bool airOnly=false){
    auto& cache=localWorld();
    cache.sync(w,land,t,airOnly);
    return cache;
}
} // namespace convection

} // namespace soaring
