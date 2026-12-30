#pragma once
constexpr double surfaceStep=20.;
// Included within soaring::convection. Geometry is immutable during a day.
// Only the thermal stores and the convergence field enter a time checkpoint.

struct Exposure {
    float x=0,y=0,h=0,nx=0,ny=0,nz=1,absorptance=0,latentFraction=0;
    float lag=0,memory=0,conduction=0,easeRelease=1;
    float horizon[8]{};
    bool mapped=false,marine=false;
    uint32_t id=0;
    void locate(const Land& land,double X,double Y,uint32_t seed){
        x=X;y=Y;id=seed;
        auto pick=[&](unsigned k){return variate(seed,k);};
        bool core=x>=0&&x<24000&&y>=0&&y<9000;
        mapped=core||land.within(x,y);
        h=mapped?land.flowHeight(x,y):38.+51.*pick(1);
        double wood=.08,water=0,dry=.53*pick(2),live=1.-wood-dry;
        double edge=0.;
        if(!mapped&&land.region&&y<xc::south){
            // Upwind ocean buffer. Allow inherited plumes to drift offshore,
            // but do not invent sunlit fields beyond the southern coast.
            h=0.;water=1.;wood=dry=live=0.;
        }else if(mapped){
            // Area quadrature: sample the surroundings as well as the exact
            // trigger point. A cell on a wood or field boundary sheds heat
            // differently to the cell in a uniform stand.
            if(auto centre=land.airCover(x,y)){
                wood=water=dry=live=0;
                double first=0,second=0;
                for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i){
                    double X=x+i*100.,Y=y+j*100.;
                    if(!land.within(X,Y)){X=x;Y=y;}
                    auto v=land.airCover(X,Y);
                    if(!v)v=centre;
                    double weight=(i==0&&j==0?4.:1.)/(12.*255.);
                    wood+=v[0]*weight;water+=v[1]*weight;
                    dry+=v[2]*weight;live+=v[3]*weight;
                    double d=(int(v[2])-int(v[0]))/255.;
                    first+=d/9.;second+=d*d/9.;
                }
                edge=clip(2.*std::sqrt(std::max(0.,second-first*first)));
            }else{
                wood=clip(land.cover(x,y,0.)/12.);
                live=clip(1.-wood-dry);
            }
            nx=float((land.flowHeight(x-50,y)-land.flowHeight(x+50,y))*.01);
            ny=float((land.flowHeight(x,y-50)-land.flowHeight(x,y+50))*.01);
            nz=1.f/std::sqrt(nx*nx+ny*ny+1.f);nx*=nz;ny*=nz;
            for(int i=0;i<8;++i){
                double a=i*M_PI*.25,dx=std::sin(a),dy=std::cos(a);
                for(double d:{60.,170.,325.,650.,1300.,2400.}){
                    double X=x+dx*d,Y=y+dy*d;
                    if(!land.within(X,Y))continue;
                    double top=land.flowHeight(X,Y);
                    if(auto v=land.airCover(X,Y))top+=13.*v[0]/255.;
                    horizon[i]=std::max(horizon[i],float((top-h)/d));
                }
            }
        }
        // Cover-dependent evaporative fraction, albedo, thermal inertia
        // and ground heat loss. Broad priors, not plot-specific measurements.
        marine=water>.82;
        double moisture=.48+.20*wood+.43*water-.24*dry+.055*live+.09*(pick(4)-.5);
        latentFraction=std::clamp(moisture,.18,.94);
        memory=114.+218.*wood+486.*water+35.*live-35.*dry;
        lag=1.-std::exp(-surfaceStep/memory);
        conduction=1.-(.76+.10*dry-.21*water-.04*wood);
        absorptance=(616.+66.*wood-65.*dry-180.*water)*(1.+.12*(pick(9)-.5));
        easeRelease=(.82+.32*pick(8)+.43*edge+.31*std::hypot(nx,ny))*(1.-.7*water);
    }
};

struct Flux {
    // Sensible J/m², stored water kg/m², soil storage J/m², then W/m².
    double heat=0,water=0,skin=0;
    float incoming=0,shade=1,roll=0;
    // A local mixing store receives only energy removed from the larger
    // convergent reservoir. It cannot withdraw directly from its donors.
    double mixedHeat=0.,mixedWater=0.;
    uint32_t sequence=0;
    float delay=0;
    void charge(const Exposure& p,double& sensible,double& vapour){
        double gain=std::max(0.,incoming*(.235+.765*shade)-58.)*surfaceStep;
        // Soil is an exact finite first-order reservoir with a distinct
        // time constant for each surface. Gain already integrates the step.
        double increment=(gain*(p.memory/surfaceStep)-skin)*p.lag;
        skin+=increment;
        double turbulent=(gain-increment)*(1.-p.conduction);
        double dry=turbulent*(1.-p.latentFraction);
        double wet=(turbulent-dry)/latent;
        constexpr double mainTime=1750.,mixingTime=790.;
        const double keep=std::exp(-surfaceStep/mainTime);
        const double retain=std::exp(-surfaceStep/mixingTime);
        // Only turbulent exchange in an actively heated surface layer
        // can collect enough of the lost anomaly to launch a small eddy.
        double collected=.10+.64*ease((dry/surfaceStep-20.)/165.);
        mixedHeat=mixedHeat*retain+collected*(1.-keep)*heat;
        mixedWater=mixedWater*retain+collected*(1.-keep)*water;
        heat=heat*keep+dry;
        water=water*keep+wet;
        delay-=surfaceStep;
        sensible+=dry;vapour+=wet;
    }
};

// Low-level convergence memory in the mean-wind frame. New departures
// reinforce lift nearby, compensated by wider flanking subsidence. With
// shear, neighbouring thermals feel the same convergence as it advects.
// No line anchors, prescribed wavelength, cloud IDs or row positions.
constexpr double rollDiameter(){
    double d=nx+ny;
    for(int i=0;i<10;++i)d=.5*(d+(nx*nx+ny*ny)/d);
    return d*pitch;
}
struct Rolls {
    // Wind-rotated domain, padded for every direction and for the
    // entire upwind fetch. Avoid clamping rolls to the old ridge.
    static constexpr double across=480.,along=1710.;
    static constexpr double centreX=.5*(west+east)*pitch,centreY=.5*(south+north)*pitch;
    static constexpr double diameter=rollDiameter();
    static constexpr int width=3+int(diameter/across),length=3+int(diameter/along);
    std::vector<float> field;
    double u=0,v=0,drift=0,wind=0;
    void reset(const Weather& w){
        field.assign(width*length,0);
        u=-std::sin(w.from);v=-std::cos(w.from);
        drift=std::min(.76,.63*w.speed*60./along);
        wind=ease((w.speed-2.6)/5.)*(w.day==Shear?.80:1.);
    }
    double down(double x,double y)const{return ((x-centreX)*u+(y-centreY)*v)/along+length/2;}
    double cross(double x,double y)const{return ((y-centreY)*u-(x-centreX)*v)/across+width/2;}
    float at(double x,double y)const{
        if(wind<=0.)return 0.f;
        double s=down(x,y),b=cross(x,y);
        int i=int(b),j=int(s);
        if(i<0||j<0||i>=width-1||j>=length-1||s<0||b<0)return 0;
        auto a=field.data()+i+j*width;
        double t=b-i;
        double p=(1.-t)*a[0]+t*a[1];
        double q=(1.-t)*a[width]+t*a[width+1];
        double k=p+(q-p)*(s-j);
        return float(k/std::sqrt(1.+k*k));
    }
    void transport(){
        if(wind<=0.)return;
        for(int j=length-1;j>0;--j)for(int i=1;i<width-1;++i){
            float* p=&field[i+j*width];
            double here=p[0];
            p[0]=.929*(here+drift*(p[-width]-here)+.107*(p[-width]+(j+1<length?p[width]:0.)-2.*here));
        }
    }
    void depart(const Pulse& pulse,const Profile& env,double speed){
        if(wind<=0.||env.meanSensible<=12.)return;
        // Moderate heat flux and wind favour persistent rolls. A vigorous
        // nearly free-convection regime progressively erodes coherence.
        double excitation=wind*ease((env.meanSensible-12.)/59.)*
                            (1.-.58*ease((env.meanSensible-185.)/165.));
        double span=std::clamp((pulse.cap-55.)*.70,490.,1420.)/across;
        double reach=(1900.+std::min(12.,speed)*513.)/along;
        double s=down(pulse.x,pulse.y)+.45*reach,b=cross(pulse.x,pulse.y);
        for(int j=std::max(1,int(s-reach));j<std::min(length,int(s+reach)+1);++j){
            double a=1.-sq((j-s)/reach);
            if(a<=0)continue;
            for(int i=std::max(1,int(b-3.*span));i<std::min(width-1,int(b+3.*span)+1);++i){
                double d=sq((i-b)/span);
                double core=sq(std::max(0.,1.-d))-(1./3.)*sq(std::max(0.,1.-d/9.));
                auto& q=field[i+width*j];
                q=float(std::clamp(q+1.37*excitation*a*a*core,-4.,4.));
            }
        }
    }
};

// Extend the original, interacting XC donor field with one representative
// exposed patch per eligible catchment. Use the original lattice and fetch
// test so no source square belongs to both models. Only the detailed area
// has 36 sub-patches, coupled soil stores, shadow feedback and roll transport.
// Elsewhere a deterministic recharge opportunity follows the surface sun,
// cover, lee horizon and evolving mixed-layer heat. Released parcels share
// the existing entrainment, condensation and flight model in full.
struct OuterFields {
    static constexpr int phases=39;
    std::array<std::vector<Exposure>,phases> sites;
    static bool coupled(int i,int j){
        return i>=west&&i<east&&j>=south&&j<north&&
               xc::outside((i+.5)*pitch,(j+.5)*pitch)<=fetch+.5*pitch;
    }
    void reset(const Land& land,int day,uint32_t seed){
        for(auto& slot:sites)slot.clear();
        if(day==Single||!land.region||!land.region->country)return;
        // Survey geometry stays fixed as weather changes. The seed
        // only changes release phases and parcel properties. Loading
        // this small table avoids random reads across both GB rasters.
        auto& map=*land.region->country;
        for(uint32_t i=0;i<map.donorSize();++i){
            auto d=map.donorAt(i);
            uint32_t cell=uint32_t(d.i)*0xfa01d37du+uint32_t(d.j)*0x3eb0232bu;
            uint32_t survey=scramble(17u+cell);
            Exposure s{};
            s.x=pitch*(d.i+.05+.90*variate(survey,1));
            s.y=pitch*(d.j+.05+.90*variate(survey,2));
            s.h=d.h*.1f;
            s.nx=d.nx/32767.f;s.ny=d.ny/32767.f;s.nz=d.nz/32767.f;
            s.absorptance=d.absorptance/64.f;s.latentFraction=d.latent/65535.f;
            s.conduction=d.conduction/65535.f;s.easeRelease=d.release/16000.f;
            for(int k=0;k<8;k++)s.horizon[k]=d.horizon[k]/16000.f;
            s.mapped=true;s.id=scramble(seed+cell);
            sites[int(variate(s.id,85)*phases)].push_back(s);
        }
    }
    static double flux(const Exposure& s,const Weather& w,Sun sun){
        if(sun.z<=0)return 0.;
        double a=std::atan2(sun.x,sun.y)*(4./M_PI)+8.;
        int i=int(a)&7,j=(i+1)&7;
        double f=a-std::floor(a);
        double horizon=s.horizon[i]+f*(s.horizon[j]-s.horizon[i]);
        double slope=sun.z/std::max(.001,std::hypot(double(sun.x),double(sun.y)));
        double up=std::max(0.f,s.nz*sun.z+s.nx*sun.x+s.ny*sun.y);
        double beam=ease((slope-horizon+.011)/.022);
        double strength=w.ordinal?1.36*w.heating*std::exp(-.13/std::max(.03,double(sun.z))):2.12;
        return strength*s.absorptance*(.22*sun.z+.78*up)*(.235+.765*beam);
    }
    // A 20 s phase is shared by both the fixed-light and dated modes.
    // A long seek may omit expired packets. Keep arrivals within the same
    // 1,920 s history bound as the original dry micro-plumes.
    void advance(double now,double dt,const Weather& w,Sun sun,const Profile& env,
                 std::vector<Pulse>& active,std::vector<size_t>& cloudPool)const{
        int step=int(std::floor(now/surfaceStep));
        if(step==int(std::floor((now-dt)/surfaceStep))||sun.z<=0||
           (w.ordinal&&env.meanSensible<20.))return;
        auto phase=(step%phases+phases)%phases;
        for(const auto& s:sites[phase]){
            uint32_t id=scramble(s.id+0x51dc1379u+uint32_t(step)*0xe995a383u);
            double beam=flux(s,w,sun);
            double heat=std::max(0.,beam-58.)*(1.-s.conduction)*(1.-s.latentFraction);
            double fuel=ease((heat-29.)/171.)*(w.ordinal?ease((env.meanSensible-19.)/99.):1.);
            if(variate(id,91)>=fuel*std::min(1.,.48+.39*s.easeRelease))continue;
            Pulse a{};
            a.outer=true;a.id=id;a.h=s.h;a.x=s.x;a.y=s.y;
            a.start=now+surfaceStep*variate(id,41);
            a.cap=std::max(a.h+108.,env.cap+88.*(2.*variate(id,17)-1.));
            a.r=86.+62.*variate(id,4)+14.*fuel;
            a.shape=.78+.51*variate(id,19);
            a.feed=195.+140.*variate(id,9)+56.*fuel;
            a.organise(w);
            double anomaly=(.72+.62*variate(id,5)+.32*fuel)*std::min(1.14,.84+.18*s.easeRelease);
            double vapour=.00016+.00049*s.latentFraction+.00015*variate(id,6);
            a.ascend(env,anomaly,env.q-.00000053*s.h+vapour);
            if(a.end()+180.>now+1919.)continue;
            if(a.lcl&&a.liquid>0.)cloudPool.push_back(active.size());
            active.push_back(a);
        }
    }
};
