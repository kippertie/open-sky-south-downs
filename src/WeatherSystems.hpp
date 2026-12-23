#pragma once
// Mesoscale additions to the parcel solver. The same deterministic cells feed
// the projected volume, ground shadow, rain probes, wet wings and gusts.
// This is a recreational model, independent of real forecasts and NOT weather advice.
namespace fronts {
using soaring::Cloud;
using soaring::Field;
struct Recipe {
    Pattern pattern;int day;
    double heating,moisture,rough,amount,celsius,bearing,knots;
};
// This profile uses only ground-air information. The user can override
// the heating, humidity and depth independently after choosing a dry day.
struct AirMass {double heating,moisture,depth;};
inline AirMass mixedLayer(double dryness){
    double d=2.*std::clamp(dryness,0.,1.)-1.;
    return {.01*std::round(113.+11.*d),-.0001*std::round(5.+5.*d),.01*std::round(123.+20.*d)};
}
inline bool natural(Pattern p){return p==Ordinary||p==HighBases;}
inline constexpr Recipe choices[]={
    {Ordinary,soaring::Fair,1,0,.35,.7,0,24,10},
    {Overgrowth,soaring::Fair,1.09,.00049,.39,.73,1,263,10},
    {Stratus,soaring::Fair,.42,.0008,.13,.79,-2,244,12},
    {HillFog,soaring::Fair,.38,.0012,.19,.71,-4,346,15},
    {GroundFog,soaring::Fair,.33,.0010,.07,.76,-5,42,3},
    {Mist,soaring::Fair,.69,.0005,.14,.61,-2,162,6},
    {Drizzle,soaring::Fair,.48,.0011,.24,.62,-3,233,12},
    {Showers,soaring::Fair,1.07,.0014,.46,.72,0,249,14},
    {Thunder,soaring::Fair,1.22,.0014,.67,.84,3,211,13},
    {Strong,soaring::Fair,1.34,-.0001,.49,.75,4,290,8},
    {SeaBreeze,soaring::Fair,1.12,.0001,.36,.8,3,355,7},
    {HighBases,soaring::Fair,1.20,-.0008,.37,.80,2,313,9}
};
static_assert(sizeof(choices)/sizeof(*choices)==Count);
inline void apply(Weather& w,Pattern pattern) {
    const auto& r=choices[pattern];w.pattern=pattern;w.day=r.day;
    w.heating=r.heating;w.moisture=r.moisture;w.turbulence=r.rough;
    w.development=r.amount;w.temperatureBias=r.celsius;
    w.mixingDepth=1.;
    if(pattern==HighBases){
        auto a=mixedLayer(w.development);
        w.heating=a.heating;w.moisture=a.moisture;w.mixingDepth=a.depth;
    }
    w.speed=r.knots*(1852./3600.);w.from=r.bearing*M_PI/180.;
}
inline int menuIndex(const Weather& w){return w.pattern==Ordinary?w.day:4+int(w.pattern);}
inline double clip(double x){return std::clamp(x,0.,1.);}
inline double fade(double x){x=clip(x);return x*x*(3.-2.*x);}
inline double sq(double x){return x*x;}
inline double bell(double x){return std::abs(x)>4.?0.:std::exp(-x*x);}
inline uint32_t key(int x,int y,uint32_t seed){
    uint32_t a=uint32_t(x)*0x9e3779b9u+uint32_t(y)*0xd39bf235u+seed;
    a^=a>>16;a*=0x21f0aaadu;a^=a>>15;a*=0x735a2d97u;return a^(a>>15);
}
inline double pick(uint32_t seed,int k){return (key(k,int(seed),seed)>>8)*(1./16777216.);}
inline bool sheet(Pattern p){return p==Stratus||p==HillFog||p==Drizzle;}
inline bool convectiveRain(Pattern p){return p==Showers||p==Thunder;}
inline bool foggy(Pattern p){return p==Mist||p==HillFog||p==GroundFog;}
inline bool dense(Pattern p){return sheet(p)||p==GroundFog||p==Mist;}
inline double amount(const Weather& w){return clip(w.development);}

// 3 km knots derived from the southern landfall in Air50, smoothing
// harbour mouths. No fictitious coast at the edge of the northern arm.
inline double coast(double x){
    constexpr double shore[]={-9.6,-9.8,-9.4,-9.5,-10.1,-10.3,-11.6,-12.8,-14.3,-11.9,
        -9.8,-9.,-8.4,-7.4,-7.,-6.8,-6.7,-6.3,-5.6,-4.5,-3.8,-3.4,-3.8,-4.2,-4.9,-5.8,
        -6.8,-7.8,-8.2,-9.5,-10.8,-11.6,-12.2,-10.4,-7.4,-3.6};
    double r=std::clamp((x+40500.)/3000.,0.,34.99999);int i=int(r);
    double d=r-i;
    // Three neighbouring stations define the advancing, rounded nose.
    auto along=[&](int k){return shore[std::clamp(k,0,35)];};
    double a=.23*along(i-1)+.54*along(i)+.23*along(i+1);
    double b=.23*along(i)+.54*along(i+1)+.23*along(i+2);
    return (a+d*(b-a))*1000.;
}
inline double front(const Weather& w,double x,double elapsed){
    double offshore=std::cos(w.from)*w.speed;
    double advance=std::clamp(1.75+.8*amount(w)-.20*offshore,.35,3.8);
    double hours=(elapsed+w.epoch)/3600.;
    double ripple=375.*std::sin(x*.00076+hours*.39)+148.*std::sin(x*.00236-hours*.92);
    double travel=advance*elapsed;
    // The imposed inflow weakens inland. Keep the leading edge moving
    // smoothly through the latter stages of long simulator flights.
    double inland=w.frontKm*1000.+24000.*std::tanh(travel/24000.);
    return coast(x)+inland+ripple;
}
inline double landFraction(const Weather& w,double x,double y,double elapsed){
    if(w.pattern!=SeaBreeze)return 1.;
    return .16+.84*fade((y-front(w,x,elapsed)+1540.)/1760.);
}
inline void convergence(Wind& wind,const Weather& w,double x,double y,double z,double agl,double elapsed){
    double delta=y-front(w,x,elapsed),a=amount(w);
    double lean=delta-.30*std::max(0.,agl-40.);
    double rim=bell(lean/(365.+180.*a+.14*agl));
    double vigour=(.56+.75*a)*std::clamp(.8+.052*std::cos(w.from)*w.speed,.47,1.43);
    double marine=(1.-fade((delta+960.)/1540.))*std::exp(-sq(agl/685.));
    double cross=(front(w,x+150.,elapsed)-front(w,x-150.,elapsed))/300.;
    double strength=std::clamp(3.4+std::cos(w.from)*w.speed+2.1*a,1.,12.);
    wind.y+=strength*marine;wind.x-=std::clamp(cross,-.5,.5)*strength*marine;
    wind.z+=vigour*(2.54*rim-.42*bell((lean+1390.)/930.)-.23*bell((lean-1720.)/910.))*
        fade(agl/100.)*fade((1680.-z)/550.)*(.86+.14*std::sin(.0013*x-.006*elapsed));
}

// Inversion, low-level extinction, and a bank of shallow cloud. Fog
// height is MSL so valley fog fills the hollows and leaves the tops clear.
struct Layer {double bottom,top,falloff,extinction;};
inline Layer layer(const Weather& w){
    double a=amount(w);
    switch(w.pattern){
        case HillFog:return {138.-59.*a,179.+99.*a,42.,.0015+.0057*a};
        case GroundFog:return {-60.,36.+91.*a,20.,.0018+.010*a};
        case Mist:return {-90.,405.+430.*a,165.,.00024+.00114*a};
        case Drizzle:return {-50.,571.+175.*a,115.,.00024+.00064*a};
        case Stratus:return {-60.,705.,181.,.00008+.00025*a};
        case Overgrowth:return {-80.,1160.,250.,.00006*a};
        default:return {};
    }
}
inline double fog(const Weather& w,double z){
    auto q=layer(w);
    return q.extinction<=0.?0.:fade((z-q.bottom)/q.falloff)*fade((q.top-z)/q.falloff);
}
inline double seasonLight(const Weather& w,double time){
    return .3+.7*fade((std::cos((w.epoch+time-3700.)*M_PI/43200.)+.14)/.68);
}
inline double sheetBase(const Weather& w){
    return w.pattern==HillFog?135.:w.pattern==Drizzle?480.:w.pattern==Overgrowth?1120.:645.;
}
inline Cloud cell(const Weather& w,int i,int j,double time,double grid,bool storm){
    double t=time+w.epoch;
    uint32_t id=key(i,j,w.seed+(storm?0x61ff50u:0x341b81u));
    auto draw=[&](int k){return pick(id,k);};
    double a=amount(w),u=-std::sin(w.from),v=-std::cos(w.from);
    double adv=t*w.speed*.84;
    double off=storm?.48:.24;
    double wave=.5+.5*std::sin(.00195*t+draw(7)*2.*M_PI);
    Cloud c{};
    c.x=float(grid*(i+.5+(draw(0)-.5)*off)+u*adv);
    c.y=float(grid*(j+.5+(draw(1)-.5)*off)+v*adv);
    c.id=id;c.seconds=float(315.+t+1230.*draw(2));c.age=.48f;
    if(storm){
        bool heavy=w.pattern==Thunder;
        // Mature showers are local. Some neighbours are just gathering
        // or shedding their last water. Suppress regular rows of equally
        // deep towers without changing the advecting grid's identity.
        double pulse=.08+.92*fade((wave-.17)*1.33);
        double band=.5+.5*std::cos(.89*i+.42*j+.0011*t+pick(id,16)*1.44);
        pulse*=.69+.31*band;
        double strength=(.43+.57*draw(3))*(.43+.76*a)*pulse;
        double core=(heavy?2300.:1400.)*(.73+.49*draw(4))*(.63+.47*a);
        c.rx=core;c.ry=core*(.78+.47*draw(5));c.base=710+310*draw(6)-128*a;
        c.depth=(heavy?3590.:1710.)*(.19+1.02*strength);c.water=std::min(1.,.42+.74*strength);
        c.rise=1.6+3.2*strength;c.spread=heavy?.54f:.31f;
        c.shearX=u*c.depth*.24;c.shearY=v*c.depth*.24;
        // CAP 746, 4.89. In these units 10 mm/h is 1.25. Allow
        // the shaft and the flight logger to distinguish a heavy core
        // from a shower after the windscreen is fully covered.
        c.rain=std::min(heavy?4.:1.19,(heavy?3.62:1.13)*strength*(.38+.71*a)*fade((pulse-.135)/.34));
        c.rainDx=-.023f*w.speed*u;c.rainDy=-.023f*w.speed*v;
    }else{
        bool deep=w.pattern==Overgrowth;
        c.kind=1.f;c.rx=grid*(.87+.17*draw(2)+a*.21);c.ry=grid*(.86+.24*draw(3)+a*.17);
        c.base=sheetBase(w)+float((draw(4)-.5)*(w.pattern==HillFog?90.:136.));
        c.depth=(w.pattern==HillFog?182.:deep?405.:298.)*(.8+.52*wave);
        c.water=std::min(1.,(.63+.42*a)*(.77+.23*wave));
        c.spread=.75;c.shearX=u*grid*.19;c.shearY=v*grid*.19;
        if(w.pattern==Drizzle){
            // Several stratiform cells overlap. Sum the footprints,
            // keeping light rain within about half a millimetre an hour.
            c.rain=.014f+.019f*a;c.rainDx=-.042f*w.speed*u;c.rainDy=-.042f*w.speed*v;
        }
    }
    return c;
}
inline double grid(const Weather& w){
    return w.pattern==Thunder?9650.:w.pattern==Showers?6040.:w.pattern==HillFog?2390.:4850.;
}
template<class Func>inline void visit(const Weather& w,double x,double y,double time,double radius,Func emit){
    bool storm=convectiveRain(w.pattern);
    double g=grid(w),adv=(time+w.epoch)*w.speed*.84;
    double i0=(x+adv*std::sin(w.from))/g,j0=(y+adv*std::cos(w.from))/g;
    double margin=(storm?1.11:1.75)+radius/g;
    for(int j=int(std::floor(j0-margin));j<=int(std::floor(j0+margin));j++){
        for(int i=int(std::floor(i0-margin));i<=int(std::floor(i0+margin));i++){
            if(std::abs(i+.5-i0)>margin||std::abs(j+.5-j0)>margin)continue;
            Cloud c=cell(w,i,j,time,g,storm);
            if(std::hypot(c.x-x,c.y-y)<=radius+std::max(c.rx,c.ry)*(storm?2.1:1.3))emit(c);
        }
    }
}
inline Wind effects(const Weather& w,double x,double y,double z,double agl,double time){
    Wind out{};
    if(w.pattern==SeaBreeze)convergence(out,w,x,y,z,agl,time);
    else if(convectiveRain(w.pattern)||w.pattern==Drizzle){
        bool storm=convectiveRain(w.pattern);
        visit(w,x,y,time,0.,[&](const Cloud& c){
            out.rain+=c.precipitation(x,y,z);
            if(!storm||z>c.base+c.depth)return;
            double dx=x-c.x,dy=y-c.y,rad=std::hypot(dx/c.rx,dy/c.ry);
            if(rad>1.9)return;
            double force=(w.pattern==Thunder?1.38*std::sqrt(double(c.rain)):1.22*c.rain)*fade((c.base+c.depth-z)/c.depth);
            double ring=bell((rad-.89)/.265);
            double spread=force*std::exp(-agl/410.)*bell((rad-.63)/.57);
            out.x+=3.8*spread*dx/c.rx;out.y+=3.8*spread*dy/c.ry;
            out.z+=force*fade(agl/73.)*(1.51*ring-2.54*bell(rad/.59));
        });
        out.rain=std::clamp(out.rain,0.,w.pattern==Thunder?4.:w.pattern==Drizzle?.0625:1.24);
    }
    return out;
}
// Share geometry between lighting, heat stores and the camera.
inline void adjust(Cloud& c,const Weather& w,double t){
    if(w.pattern==SeaBreeze)c.water*=landFraction(w,c.x,c.y,t);
    if(w.pattern==Overgrowth){
        double f=amount(w)*fade((c.seconds-12.)/156.);
        c.spread=std::min(1.f,c.spread+float(f*.5));
        c.rx*=1.+.44*f;c.ry*=1.+.34*f;
    }
}
inline void append(Field& out,const Weather& w,double x,double y,double t,double radius,
                   const Land* land=nullptr){
    if(sheet(w.pattern)||w.pattern==Overgrowth||convectiveRain(w.pattern)){
        visit(w,x,y,t,radius,[&](Cloud c){
            if(w.pattern==HillFog){
                // Lift moist air over the actual windward face. Use a
                // moving footprint so a bank condenses and evaporates
                // continuously as the wind carries it over each ridge.
                const double a=amount(w),u=-std::sin(w.from),v=-std::cos(w.from);
                double exposed=.6;
                if(land){
                    auto level=[&](double along){
                        auto h=[&](double off){return land->flowHeight(c.x+along*u-off*v,c.y+along*v+off*u);};
                        return (.42*h(0.)+.29*(h(380.)+h(-380.)));
                    };
                    double top=level(390.),before=level(-470.);
                    double uplift=fade((top-before+5.)/84.);
                    exposed=fade((.5*(top+before)-78.+39.*a)/118.)*(.29+.71*uplift);
                    exposed=std::max(exposed,.62*uplift*fade((top-65.)/80.));
                }
                c.water*=exposed*(.28+.59*a)*(.52+.48*pick(c.id,14));
                if(c.water<.005f)return;
                c.base+=float(54.-29.*a);c.depth*=.40+.32*pick(c.id,18);
                c.rx*=.41+.21*pick(c.id,20);c.ry*=.33+.23*pick(c.id,22);
                c.shearX*=.38;c.shearY*=.38;
            }
            if(w.pattern==Overgrowth){
                // Spreadout is the remnant of convection. A continuous,
                // opaque pre-dawn sheet would switch off its own sources
                // and never form any actual cumulus below the inversion.
                double phase=t+w.epoch;
                double fill=fade((phase+11500.)/10700.)*
                           fade((soaring::sunlight(w.ordinal,phase).z+.17)/.39);
                double a=amount(w)*fill;
                double active=fade((a+.08-pick(c.id,19))/.21);
                if(active<.01)return;
                c.rx*=.48+.23*a;c.ry*=.33+.34*a;c.water*=active*(.48+.42*a);
                c.depth*=.53+.32*a;
                c.spread=std::min(1.,.71+.37*a);
            }
            out.push_back(c);
            if(w.pattern==Thunder){
                // A broken skirt on the downwind side of mature cells.
                // The dry layers sit below the sunlit crown and share
                // the parent's advection, but never create a second rain
                // return or change the wind sampled by the flight model.
                float activity=float(fade((c.depth-1210.)/1530.));
                if(activity>.01f){
                    Cloud skirt=c;
                    skirt.id^=0x24357c9u;skirt.kind=1;skirt.rain=0;
                    float side=pick(skirt.id,27)>.5?1.f:-1.f;
                    skirt.base+=.117f*c.depth;
                    skirt.x+=c.shearX*2.21f+side*.57f*c.rx;
                    skirt.y+=c.shearY*1.77f-side*.23f*c.ry;
                    skirt.rx*=1.28f+.53f*pick(skirt.id,6);
                    skirt.ry*=.83f+.31f*pick(skirt.id,2);
                    skirt.depth*=.16f+.093f*pick(skirt.id,3);
                    skirt.water*=.55f*activity;skirt.beam=.24f;
                    skirt.shearX*=.69f;skirt.shearY*=.69f;
                    out.push_back(skirt);
                    // Ragged condensate beneath the inflow edge. Its
                    // outline is tied to the storm, never to the view.
                    float baseLayer=float(fade((c.rain-.55)/1.27));
                    if(baseLayer>.01f){
                        Cloud scud=c;
                        scud.id^=0x90ee913u;scud.rain=0.f;
                        scud.x-=.73f*side*c.rx+.32f*c.shearX;
                        scud.y+=.53f*side*c.ry-.48f*c.shearY;
                        scud.base-=c.base*(.044f+.14f*pick(scud.id,27));
                        scud.rx*=.62f+.38f*pick(scud.id,29);
                        scud.ry*=.39f+.34f*pick(scud.id,9);
                        scud.depth=173.f+207.f*pick(scud.id,12);
                        scud.shearX*=.35f;scud.shearY*=.21f;
                        scud.beam=.19f;scud.spread=.49f;
                        scud.water*=.52f*baseLayer;
                        out.push_back(scud);
                    }
                }
            }
            if(w.pattern==Thunder&&c.depth>2110){
                Cloud anvil=c;
                anvil.kind=1;anvil.id^=0x57263u;anvil.base+=.85f*c.depth;
                anvil.x+=c.shearX*1.75f;anvil.y+=c.shearY*1.75f;
                anvil.rx*=1.85f;anvil.ry*=1.59f;anvil.depth*=.18f;anvil.rain=0;
                anvil.water*=.79f;out.push_back(anvil);
            }
        });
    }else if(w.pattern==SeaBreeze){
        // Keep the lifted condensation row attached to the advancing line
        // while the individual plumes form, spread and decay along it.
        double pitch=1420.,drift=-.61*std::sin(w.from)*w.speed*(w.epoch+t);
        for(int k=int(std::floor((x-radius-2500.-drift)/pitch));k<=int(std::floor((x+radius+2500.-drift)/pitch));k++){
            auto id=key(k,0,w.seed+0x553b1u);
            double u=pick(id,1),a=amount(w);
            double cycle=.5+.5*std::sin((t+w.epoch)*.0038+pick(id,5)*6.283185);
            Cloud c{};
            c.x=drift+pitch*(k+.4*u);c.y=front(w,c.x,t)+325.+244.*(pick(id,2)-.5);
            if(std::hypot(c.x-x,c.y-y)>radius+1830)continue;
            c.base=840.+215.*pick(id,3);c.depth=310.+(320.+310.*a)*cycle;
            c.rx=850.+380.*a;c.ry=520.+340.*cycle;
            c.shearX=-std::sin(w.from)*w.speed*32.;c.shearY=127.+std::cos(w.from)*w.speed*16.;
            c.water=clip((.35+.60*a)*(.35+.65*cycle))*seasonLight(w,t);
            c.id=id;c.age=.43;c.seconds=t+w.epoch+u*660.;c.rise=1.65f;c.spread=.28f;
            out.push_back(c);
        }
    }
}
}
