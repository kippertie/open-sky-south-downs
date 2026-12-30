#pragma once
// Mesoscale additions to the parcel solver. The same deterministic cells feed
// the projected volume, ground shadow, rain probes, wet wings and gusts.
// This is a recreational model, independent of real forecasts and NOT weather advice.
namespace fronts {
using soaring::Cloud;
using soaring::Field;
inline double clip(double x){return std::clamp(x,0.,1.);}
inline double fade(double x){x=clip(x);return x*x*(3.-2.*x);}
#include "AirMass.hpp"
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
inline bool adjustableBase(int day,Pattern p){
    return (day==soaring::Fair||day==soaring::Shear)&&!foggy(p);
}
inline double targetBase(const Weather& w){
    return adjustableBase(w.day,w.pattern)?w.cloudBaseMSL:0.;
}
inline bool dense(Pattern p){return sheet(p)||p==GroundFog||p==Mist;}
inline double amount(const Weather& w){return clip(w.development);}

#include "SeaBreeze.hpp"

// Inversion, low-level extinction, and a bank of shallow cloud. Fog
// height is MSL so valley fog fills the hollows and leaves the tops clear.
struct Layer {double bottom,top,falloff,extinction;};
inline Layer unscaledLayer(const Weather& w){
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
inline Layer layer(const Weather& w){
    auto layer=unscaledLayer(w);layer.extinction*=w.coverage;return layer;
}
inline double fog(const Weather& w,double z){
    auto q=layer(w);
    return q.extinction<=0.?0.:fade((z-q.bottom)/q.falloff)*fade((q.top-z)/q.falloff);
}
inline double seasonLight(const Weather& w,double time){
    return .3+.7*fade((std::cos((w.epoch+time-3700.)*M_PI/43200.)+.14)/.68);
}
inline double sheetBase(const Weather& w){
    if(double target=targetBase(w))return target;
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
        double deep=w.severity;
        // Mature showers are local. Some neighbours are just gathering
        // or shedding their last water. Suppress regular rows of equally
        // deep towers without changing the advecting grid's identity.
        double pulse=.08+.92*fade((wave-.17)*1.33);
        double band=.5+.5*std::cos(.89*i+.42*j+.0011*t+pick(id,16)*1.44);
        pulse*=.69+.31*band;
        double strength=(.43+.57*draw(3))*(.43+.76*a)*pulse;
        double core=(1400.+900.*deep)*(.73+.49*draw(4))*(.63+.47*a);
        c.rx=core;c.ry=core*(.78+.47*draw(5));c.base=710+310*draw(6)-128*a;
        if(double target=targetBase(w))c.base=target+(draw(6)-.5)*std::min(310.,target*.6);
        c.depth=(1710.+1880.*deep)*(.19+1.02*strength);c.water=std::min(1.,.42+.74*strength);
        c.rise=1.6+3.2*strength;c.spread=w.pattern==Thunder?.54f:.31f;
        c.shearX=u*c.depth*.24;c.shearY=v*c.depth*.24;
        // CAP 746, 4.89. In these units 10 mm/h is 1.25. Allow
        // the shaft and the flight logger to distinguish a heavy core
        // from a shower after the windscreen is fully covered.
        c.rain=std::min(1.19+2.81*deep,(1.13+2.49*deep)*strength*(.38+.71*a)*fade((pulse-.135)/.34));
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
            c.rain=(.014f+.019f*a)*fade((w.uplift-4.)/2.);c.rainDx=-.042f*w.speed*u;c.rainDy=-.042f*w.speed*v;
        }
    }
    c.water*=w.coverage;
    c.rain*=w.coverage;
    return c;
}
inline double grid(const Weather& w){
    return convectiveRain(w.pattern)?9650.:w.pattern==HillFog?2390.:4850.;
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
    if(w.pattern==SeaBreeze){
        convergence(out,w,x,y,z,agl,time);
        out.x*=w.coverage;out.y*=w.coverage;out.z*=w.coverage;
    }
    else if(convectiveRain(w.pattern)||w.pattern==Drizzle){
        bool storm=convectiveRain(w.pattern);
        visit(w,x,y,time,0.,[&](const Cloud& c){
            out.rain+=c.precipitation(x,y,z);
            if(!storm||z>c.base+c.depth)return;
            double dx=x-c.x,dy=y-c.y,rad=std::hypot(dx/c.rx,dy/c.ry);
            if(rad>1.9)return;
            double force=(w.severity*1.38*std::sqrt(double(c.rain))+(1.-w.severity)*1.22*c.rain)*fade((c.base+c.depth-z)/c.depth);
            double ring=bell((rad-.89)/.265);
            double spread=force*std::exp(-agl/410.)*bell((rad-.63)/.57);
            out.x+=3.8*spread*dx/c.rx;out.y+=3.8*spread*dy/c.ry;
            out.z+=force*fade(agl/73.)*(1.51*ring-2.54*bell(rad/.59));
        });
        out.rain=std::clamp(out.rain,0.,w.pattern==Drizzle?.0625:1.24+2.76*w.severity);
    }
    return out;
}
// Share geometry between lighting, heat stores and the camera.
inline void adjust(Cloud& c,const Weather& w,double t,double ground=90.){
    // The flight sampler chooses the same rain population at the exact
    // observation time, including on a short rewind across onset.
    if(!natural(w.pattern))c.rain=0.;
    if(w.pattern==SeaBreeze)c.water*=landFraction(w,c.x,c.y,t,c.base-ground);
    if(w.pattern==Overgrowth){
        double f=w.coverage*amount(w)*fade((c.seconds-12.)/156.);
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
                float activity=float(fade((c.depth-1210.)/1530.)*fade((w.severity-.5)/.18));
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
                    float baseLayer=activity*float(fade((c.rain-.55)/1.27));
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
                anvil.water*=.79f*fade((w.severity-.5)/.18)*fade((c.depth-2110.)/310.);out.push_back(anvil);
            }
        });
    }else if(w.pattern==SeaBreeze){
        marine::clouds(out,w,x,y,t,radius);
    }
}
}
