#pragma once
// Included by WeatherSystems.hpp inside fronts. Templates only fill controls.
// Lapse is the free-air environmental lapse rate, upward motion is cm/s,
// and contrast is the daytime difference between land and sea temperature.
struct Recipe {
    double heating,grams,rough,celsius,bearing,knots,lapse,uplift,contrast,depth=1.;
};
inline constexpr Recipe choices[]={
    {1,     0,.35, 0, 24,10,5.8, 0,0},
    {1.09, .5,.39, 1,263,10,6.2, 2,0},
    { .42, .8,.13,-2,244,12,4.2, 3,0},
    { .38,1.2,.19,-4,346,15,3.8, 1,0},
    { .33,1.0,.07,-5, 42, 3,3.4, 0,0},
    { .69, .5,.14,-2,162, 6,4.6, 0,0},
    { .48,1.1,.24,-3,233,12,4.3, 7,0},
    {1.07,1.4,.46, 0,249,14,6.7, 4,0},
    {1.22,1.4,.67, 3,211,13,7.9, 7,0},
    {1.34,-.1,.49, 4,290, 8,6.6, 0,0},
    {1.12, .1,.36, 3,355, 7,5.8, 0,8},
    {1.20,-.8,.37, 2,313, 9,5.8, 0,0,1.35}
};
static_assert(sizeof(choices)/sizeof(*choices)==Count);
inline bool natural(Pattern p){return p==Ordinary||p==HighBases;}

// Parameterised air-mass diagnosis, not a numerical weather forecast.
// No saved pattern, named preset or previously computed intensity is read.
// The storm population uses a common advecting grid as instability varies.
inline Weather at(const Weather& input,double elapsed){
    Weather w=input;
    double t=input.epoch+elapsed;
    w.pattern=Ordinary;w.development=.7;w.coverage=1.;w.severity=0.;
    if(w.day==soaring::Legacy||w.day==soaring::Single)return w;
    if(w.trend.active()){
        const auto d=w.trend;
        double f=d.fraction(t);
        w.temperatureBias=std::clamp(w.temperatureBias+f*d.temperature,-20.,20.);
        w.moisture=std::clamp(w.moisture+f*d.moisture,-.006,.004);
        w.heating=std::clamp(w.heating+f*d.heating,.12,1.9);
        w.uplift=std::clamp(w.uplift+f*d.uplift,-10.,20.);
        w.lapse=std::clamp(w.lapse+f*d.lapse,2.,9.6);
        w.trend={};
    }
    const double q=1000.*w.moisture;
    // Surface heat lags the sun. Forced ascent can maintain a system
    // after the ground cools. A fixed sun is a lighting override only.
    const double solar=w.ordinal&&(w.contrast>2.||q>.54)?fade((soaring::sunlight(w.ordinal,t-4800.).z+.07)/.62):1.;
    double drive=w.heating*solar+.073*w.uplift;
    double instability=w.lapse+.85*(w.mixingDepth-1.);
    double moist=fade((q-.54)/.66);
    double lift=fade((drive-.62)/.52);
    double deep=fade((instability-5.97)/.67);
    double convection=moist*lift*deep;
    if(convection>.001){
        w.severity=fade((instability-6.84)/.94)*fade((drive-.95)/.53)*fade((q-.76)/.54);
        w.pattern=w.severity>.5?Thunder:Showers;
        w.coverage=convection;
        w.development=clip(.46+.13*moist+.10*lift+.10*w.severity+.006*w.uplift);
    }else if(q>.24&&w.lapse<5.35&&w.heating<.85){
        // A shallow cool, moist layer. Weak winds favour pooling. A
        // deeper forced layer can precipitate from the same cloud deck.
        double damp=q-.075*w.temperatureBias+.36*(.6-w.heating);
        w.development=clip(.39+.29*damp);
        w.coverage=fade((q-.24)/.24)*fade((5.35-w.lapse)/.52)*fade((.85-w.heating)/.18);
        if(damp>1.21&&w.uplift<2.)w.pattern=w.speed<3.?GroundFog:HillFog;
        else if(w.uplift>=2.)w.pattern=damp>1.&&w.uplift>4.?Drizzle:Stratus;
        else w.pattern=Mist;
    }else if(w.contrast>2.&&drive>.20){
        w.pattern=SeaBreeze;
        w.development=clip(w.contrast*.1)*fade((drive-.20)/.64);
        w.coverage=fade((w.contrast-2.)/3.)*fade((drive-.20)/.64);
    }else if(q>.27&&w.lapse>=5.35&&w.lapse<6.65&&w.mixingDepth<=1.15){
        w.pattern=Overgrowth;
        w.development=clip(.52+.32*q+.025*w.uplift);
        // Spreadout thins as the cap gives way to deep convection.
        w.coverage=fade((q-.27)/.23)*fade((6.65-w.lapse)/.35)*
                   (1.-fade((q-.39)/.16)*fade((instability-5.65)/.32)*fade((drive-.3)/.32));
    }else if(q<=-.5&&w.mixingDepth>1.1){
        w.pattern=HighBases;
    }else if(w.heating>=1.16&&instability>6.25){
        w.pattern=Strong;
        w.development=clip(.46+.85*(w.heating-1.));
    }
    return w;
}
inline void diagnose(Weather& w){
    auto d=at(w,0.);
    w.pattern=d.pattern;w.development=d.development;
    w.coverage=d.coverage;w.severity=d.severity;
}
inline const char* description(const Weather& w){
    if(w.day==soaring::Legacy)return "Ridge wind";
    if(w.day==soaring::Single)return "Practice thermal";
    if(w.pattern==Ordinary&&w.moisture<-.002&&!w.cloudBaseMSL)return "Blue thermals likely";
    constexpr const char* names[]={"Local convection","Cumulus spreadout","Low stratus",
        "Hill fog","Valley fog","Mist","Stratus with drizzle","Showers possible",
        "Thunderstorms possible","Strong convection","Sea-breeze convergence","High bases favoured"};
    return names[w.pattern];
}
inline void apply(Weather& w,Pattern p){
    const auto& r=choices[p];
    w.day=soaring::Fair;w.templateIndex=p==Ordinary?soaring::Fair:4+int(p);
    w.heating=r.heating;w.moisture=.001*r.grams;w.turbulence=r.rough;
    w.temperatureBias=r.celsius;w.mixingDepth=r.depth;w.cloudBaseMSL=0.;
    w.shearMS=-1.;w.frontKm=9.;
    w.lapse=r.lapse;w.uplift=r.uplift;w.contrast=r.contrast;w.trend={};
    w.speed=r.knots*(1852./3600.);w.from=r.bearing*M_PI/180.;
    diagnose(w);
}
inline void loadPreset(Weather& w,int index){
    constexpr int building=4+int(Count);
    apply(w,index>4&&index<building?Pattern(index-4):Ordinary);
    if(index==building)w.trend={12.25,4.5,3.,.0014,2.1,7.,.22};
    w.templateIndex=index;w.thermal=0.;
    if(index==soaring::Blue)w.moisture=-.0035;
    if(index==soaring::Shear){w.shearMS=british::mps(12.);w.mixingDepth=.87;}
    if(index==soaring::Single){w.epoch=45.;w.seed=17;w.day=soaring::Single;}
    if(!index)w.day=soaring::Legacy;
    diagnose(w);
}
inline int menuIndex(const Weather& w){
    return w.templateIndex>=0?w.templateIndex:w.day;
}
