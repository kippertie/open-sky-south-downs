#pragma once
#include "HerdFormat.hpp"
#include "Mesh.hpp"
#include <array>
#include <cmath>
#include <algorithm>
namespace grazing {
using V=Axis;
using C=Vec3;
inline uint32_t scramble(uint32_t n){
    n^=n>>16;n*=0x7feb352d;n^=n>>15;n*=0x846ca68b;return n^(n>>16);
}
inline double uniform(uint32_t n){return (scramble(n)>>8)/16777216.;}
inline double sat(double a){return std::max(0.,std::min(1.,a));}
inline double smooth(double a){a=sat(a);return a*a*(3.-2.*a);}
inline double lerp(double a,double b,double k){return a+(b-a)*k;}
inline V between(V a,V b,double k){return a+(b-a)*k;}
constexpr C rgb(float r,float g,float b){return {r/255.f,g/255.f,b/255.f};}
inline C dim(C a,double k){return {float(a.x*k),float(a.y*k),float(a.z*k)};}
inline C mix(C a,C b,double t){float k=float(t);return {a.x+(b.x-a.x)*k,a.y+(b.y-a.y)*k,a.z+(b.z-a.z)*k};}
inline C f3(V a){return {float(a.x),float(a.y),float(a.z)};}
constexpr C iron=rgb(36,34,34),black=rgb(42,38,35),coffee=rgb(63,49,43),tail=rgb(71,54,46);
constexpr C milkWhite=rgb(239,232,215),bone=rgb(206,187,146),wool=rgb(232,224,201);
constexpr C skin=rgb(194,141,123),mahogany=rgb(137,68,42),tagYellow=rgb(224,180,55);
struct Colours {
    C main,patch,brow,leg;
};
inline constexpr Colours breeds[]={
    {wool,wool,black,black},
    {rgb(224,216,196),wool,iron,black},
    {rgb(230,222,204),wool,milkWhite,rgb(201,188,163)},
    {rgb(136,128,115),wool,milkWhite,milkWhite},
    {rgb(143,107,76),wool,coffee,coffee},
    {rgb(219,210,185),wool,rgb(157,133,111),wool},
    {rgb(87,71,59),coffee,rgb(63,50,37),coffee},
    {wool,wool,rgb(126,115,103),rgb(167,155,136)},
    {rgb(54,48,43),black,black,iron},
    {rgb(121,76,53),mahogany,rgb(119,71,52),rgb(108,66,48)},
    {rgb(224,203,169),milkWhite,rgb(221,195,155),rgb(201,181,152)},
    {rgb(112,73,50),milkWhite,milkWhite,milkWhite},
    {rgb(167,105,63),rgb(178,116,76),rgb(157,96,59),rgb(133,79,46)},
    {iron,milkWhite,iron,iron},
    {rgb(173,102,57),mahogany,rgb(155,90,52),rgb(131,75,42)},
    {rgb(169,95,67),rgb(226,217,201),rgb(183,112,77),rgb(217,206,185)},
    {rgb(54,52,51),milkWhite,iron,rgb(212,208,192)},
    {rgb(155,77,47),milkWhite,mahogany,milkWhite},
    {rgb(180,130,79),milkWhite,rgb(141,91,49),rgb(138,81,46)},
    {rgb(161,85,51),milkWhite,mahogany,milkWhite},
    {rgb(132,69,40),coffee,rgb(115,66,44),black},
    {rgb(191,184,169),milkWhite,rgb(170,162,151),rgb(143,135,120)},
    {rgb(178,93,48),mahogany,rgb(156,77,42),mahogany},
    {black,iron,iron,black},
    {rgb(194,153,100),bone,rgb(170,128,79),black},
    {rgb(65,54,44),black,rgb(69,52,39),black},
    {rgb(156,150,141),rgb(205,201,191),rgb(151,145,136),rgb(84,77,69)},
    {rgb(57,45,38),milkWhite,coffee,milkWhite},
    {rgb(170,108,64),bone,rgb(142,91,56),rgb(130,83,55)},
    {rgb(137,84,49),bone,rgb(108,73,54),coffee},
    {wool,coffee,coffee,coffee},{rgb(122,103,84),wool,coffee,black}
};
static_assert(std::size(breeds)==32);
constexpr bool pied(int c){
    return c==Friesian||c==RedPied||c==Hereford||c==Galloway||c==Ayrshire||c==Shorthorn||c==Piebald;
}
struct Date {
    double time,year,night,summer,spring,evening,sunlit;
    double turnout[Families];
    Date(double t,int day,double sun):time(t){
        year=day?day+.5+t/86400.:177.5;
        year-=365.*std::floor((year-1.)/365.);
        summer=smooth((year-63.)/66.)*smooth((333.-year)/72.);
        spring=smooth((year-54.)/40.)*smooth((208.-year)/107.);
        double hr=12.+std::remainder(t/3600.,24.);
        evening=std::exp(-.19*(hr-17.)*(hr-17.))+.7*std::exp(-.267*(hr-6.)*(hr-6.));
        sunlit=smooth((sun+.014)/.29);
        night=1.-sunlit;
        turnout[Sheep]=.765+.235*summer-.132*spring*(1.-summer);
        turnout[Milk]=(.054+.946*summer)*(1.-.332*evening-.251*night);
        turnout[Beef]=(.193+.807*summer)*(1.-.104*night);
        turnout[Pony]=.54+.46*summer-.26*night;
        turnout[Deer]=.267+.636*std::min(1.,evening+.314*night);
        turnout[Caprine]=.763+.237*summer;
    }
};
// Shoulder heights in metres. The encoded mark supplies the species and
// the draft a shared herd clock. Birth and antler dates vary within a season.
// Day numbers are not hemisphere-independent, this is British countryside.
struct DeerYear {
    double buckMin,buckMax,doeMin,doeMax;
    double firstBirth,window,cast,span,clean;
};
inline constexpr DeerYear deerYears[]={
    {1.072,1.364,.924,1.124,138.,34., 80.,34.,237.},
    {.632,.749,.606,.722,   125.,39.,308.,39., 94.},
    {.843,.949,.738,.874,   152.,37.,103.,32.,235.},
    {.724,.945,.574,.699,   128.,43., 88.,40.,244.},
    {.462,.519,.442,.503,     1.,365.,107.,52.,241.},
    {.511,.550,.501,.539,   137.,39.,  0., 0.,  0.}
};
inline DeerKind localDeer(const Head& r){return DeerKind(std::min(5,int(r.mark>>5)));}
inline double wrapDays(double t){return t-365.*std::floor(t/365.);}
inline double deerAge(const Head& r,double year){
    auto k=deerYears[localDeer(r)];
    double born=k.firstBirth+k.window*uniform(257u*r.draft+r.mark+389u);
    return wrapDays(year-born);
}
// Different visual frames even for animals that share the same basic
// skeleton. Heights describe a representative cow, not a show standard.
struct BovineBuild {
    double height,back,ribs,head,throat,belly;
};
inline constexpr BovineBuild cattleFrame[]={
    {1.286,.97,1.031,1.047,.032,-.015}, // Angus
    {1.263,.99,.997,.984,.0,.006},       // Red Poll
    {1.395,1.035,1.056,1.037,.012,-.012},// Charolais
    {1.331,.993,1.049,1.046,.019,-.024}, // Hereford
    {1.121,1.082,1.139,1.063,.057,-.057},// Highland
    {1.193,1.05,1.105,1.02,.058,-.03},   // Belted Galloway
    {1.362,1.01,1.018,1.013,.014,.006},
    {1.314,1.015,1.034,1.029,.015,-.009},
    {1.43,.996,.954,.976,-.026,.036},    // Friesian
    {1.406,1.021,.96,.973,-.023,.028},
    {1.238,.974,.924,.961,-.03,.034},    // Jersey
    {1.318,1.014,.953,.994,-.027,.023}
};
static_assert(std::size(cattleFrame)==Bay-Angus);
inline double born(const Head& a){
    auto f=family(a.coat);
    return f==Sheep||f==Caprine?58.+(a.mark%44):29.+(a.mark%76);
}
inline double juvenilePresence(const Head& a,double year){
    if(!(a.coat&young))return 1.;
    Family f=family(a.coat);
    if(f==Deer){
        double age=deerAge(a,year);
        return smooth(age/6.)*smooth((287.-age)/27.);
    }
    double earliest=born(a);
    return smooth((year-earliest)/8.)*smooth((289.+a.mark%60-year)/14.);
}
struct Life {
    uint32_t id;
    int type;
    DeerKind deer=RedDeer;
    bool spots=false,rack=false;
    double baby=0.,velvet=0.,beam=0.,dapples=0.,fleece=0.;
    Family m;
    bool juvenile,hill,warm,rest;
    double size,face,feast,nap,look,stroll,swing,rise,flick,tag;
    V feet,along;
    Colours shades;
    static constexpr double turn=6.283185307179586;
    Life(const Head& r,uint32_t key,const Date& d,double opacity,double x,double y,double distance):
         id(key),type(r.coat&species),m(family(type)),juvenile((r.coat&young)!=0),
         hill((r.coat&upland)!=0),warm(d.summer>.5),tag((r.coat&marked)?double(r.mark)+1.:0.),shades(breeds[type]){
        bool lamb=m==Sheep||m==Caprine;
        double phase=turn*uniform(key+624);
        size=1.;
        if(lamb){
            constexpr double build[]={1.,.948,.913,.889,.866,.956,.906,1.012};
            double height=m==Sheep?build[type]*(hill?.964:1.):type==WildGoat?.92:.984;
            size=height*(.92+.158*uniform(key+10));
            if(juvenile){
                double days=std::max(.0,d.year-born(r));
                baby=1.-smooth(days/187.);
                size*=.461+.543*(1.-std::exp(-days/113.));
                if(type==GreyHill){
                    double lighten=smooth((days-14.)/191.);
                    shades.main=mix(rgb(48,45,42),rgb(129,124,119),lighten);
                    shades.leg=mix(coffee,milkWhite,smooth(days/148.));
                    shades.brow=mix(iron,wool,smooth(days/108.));
                }
            }
            if(m==Sheep){
                // Sheep in the same parcel are normally shorn together.
                // Clip a little later on the hills. Allow regrowth over
                // the rest of summer and retain a lighter lamb fleece.
                double clip=146.+(hill?19.:0.)+34.*uniform(257u*r.draft+r.mark+621);
                double days=d.year-clip;
                double winter=1.-smooth(days/2.67);
                fleece=juvenile?1.-.623*baby:.127+.873*std::max(winter,smooth(days/174.));
                fleece*=.931+.103*uniform(key+7);
                if(type==Speckle||type==Mule){
                    shades.brow=mix(shades.brow,coffee,uniform(id+139)*.364);
                    shades.leg=mix(wool,coffee,.183+.382*uniform(id+633));
                }
            }
        }
        if(m==Pony){
            double h=uniform(id+10);
            double height=type==Fell?lerp(1.321,1.42,h):type==Dun?lerp(1.292,1.471,h):
                          type==Piebald?lerp(1.391,1.589,h):lerp(1.463,1.684,h);
            size=height/1.57;
            if(juvenile){
                double age=std::max(.0,d.year-born(r));
                baby=1.-smooth(age/259.);
                size*=.604+.332*(1.-std::exp(-age/168.));
            }
        }
        if(m==Milk||m==Beef){
            const auto& form=cattleFrame[type-Angus];
            size=form.height/(m==Milk?1.41:1.44)*(.94+.121*uniform(id+10));
            if(juvenile){
                double age=std::max(.0,d.year-born(r));
                baby=1.-smooth(age/234.);
                size*=.561+.405*(1.-std::exp(-age/144.));
            }
            if(type==Highland){
                double colour=uniform(id+8111);
                if(colour<.079)shades={coffee,coffee,coffee,iron};
                else if(colour<.185)shades={rgb(189,147,93),bone,rgb(185,137,80),rgb(155,115,76)};
                else if(colour<.249)shades={rgb(207,191,163),wool,bone,bone};
            }else if(type==Jersey){
                double tan=uniform(id+565);
                shades.main=mix(rgb(132,86,53),rgb(208,169,112),tan);
                shades.brow=dim(shades.main,.822);
            }else if(type==RedPoll){
                shades.main=mix(rgb(123,63,39),rgb(99,44,32),uniform(id+538));
                shades.brow=dim(shades.main,.987);
            }else if(type==Galloway&&uniform(id+584)<.118){
                shades={rgb(132,91,63),milkWhite,rgb(118,81,57),coffee};
            }
        }
        if(m==Deer){
            // The top three bits of a family mark are reserved for the
            // local species. They also keep a doe and fawn consistent.
            deer=localDeer(r);
            const DeerYear& bounds=deerYears[deer];
            double age=juvenile?deerAge(r,d.year):365.;
            baby=juvenile?1.-smooth(age/136.):0.;
            double height=type==Stag?lerp(bounds.buckMin,bounds.buckMax,uniform(id+10)):
                                     lerp(bounds.doeMin,bounds.doeMax,uniform(id+10));
            // The first weeks are quite leggy. The torso fills out while
            // growth in height slows into the following winter.
            size=height/1.159;
            if(juvenile)size*=.428+.526*(1.-std::exp(-age/97.));
            constexpr C summer[]={rgb(149,98,65),rgb(159,94,53),rgb(173,116,71),
                                  rgb(132,87,59),rgb(145,84,51),rgb(172,133,94)};
            constexpr C winter[]={rgb(106,81,64),rgb(105,95,81),rgb(130,107,82),
                                  rgb(94,79,69),rgb(121,84,60),rgb(149,128,99)};
            double weight=uniform(id+561);
            C fur=mix(winter[deer],summer[deer],d.summer);
            if(deer==Fallow||deer==Sika)dapples=d.summer*(deer==Sika?.685:.86);
            if(deer==Fallow&&weight<.176){
                fur=weight<.039?rgb(214,205,187):rgb(78,68,61);
                dapples=0.;
            }
            if(juvenile){
                double retain=deer==Muntjac?49.:deer==WaterDeer?58.:94.;
                double fresh=smooth((retain-age)/31.);
                if(deer==WaterDeer||deer==Muntjac)fur=mix(fur,coffee,.634*fresh);
                if(deer!=Fallow||weight>=.176)dapples=std::max(dapples,.946*fresh);
            }
            spots=dapples>.048;
            shades.main=fur;shades.patch=milkWhite;
            shades.brow=mix(fur,coffee,deer==Muntjac?.637:.328);
            shades.leg=mix(fur,bone,.175);
            if(type==Stag&&!juvenile&&deer!=WaterDeer){
                double shed=bounds.cast+bounds.span*uniform(id+862);
                double growth=wrapDays(d.year-shed);
                double clean=wrapDays(bounds.clean+18.*(uniform(id+862)-.5)-shed);
                beam=smooth((growth-12.)/(clean-22.));
                velvet=1.-smooth((growth-clean+5.)/10.);
                rack=beam>.064;
            }
        }
        if(m==Caprine){
            double shade=uniform(key+27);
            if(type==WildGoat&&shade<.424)
                shades={rgb(165,134,100),wool,coffee,black};
            else if(shade<.256)
                shades={rgb(149,97,63),bone,black,coffee};
            else if(shade>.878)
                shades={iron,bone,black,iron};
            else shades={rgb(217,204,175),bone,rgb(188,162,121),wool};
        }
        double restRate=lamb?.158:m==Deer?.267:m==Pony?.041:.209;
        double appetite=uniform(key+13);
        // A group of habitual grazers and another that takes breaks.
        // Finish a whole number of short circuits before lying down.
        // Blending a wrapped angle back to a resting direction would
        // cause a half-turn in one frame during a change of posture.
        double ticket=uniform(key+538);
        double pool=.215+restRate*1.315;
        nap=0.;
        double yaw=r.bearing*(turn/256.);
        // Most members of a group feed in a similar direction. Their
        // short individual steps need not be in lockstep.
        double step=(d.time+int(r.mark)*47)*(.0038+.0026*uniform(r.mark+47))+.143*uniform(key+47);
        if(ticket<pool){
            // A continuous clock with level portions at both ends.
            // Vary the duration of a nap smoothly with daylight and time.
            double phase=step/5.+uniform(key+664);
            double u=phase-std::floor(phase);
            double rate=std::clamp((restRate*(1.-.52*d.evening)+d.night*.125)/pool,.03,.712);
            double start=.5*rate,end=1.-start;
            double ramp=.0067;
            nap=std::max(1.-smooth((u-start+ramp)/ramp),smooth((u-end)/ramp));
            step=2.*sat((u-start)/(1.-rate));
        }
        rest=nap>.5;
        double loop=step-std::floor(step);
        double walk=loop*6.,a=std::floor(walk);
        double progress=walk-a;
        double part=smooth((progress-.628)/.235);
        stroll=(1.-nap)*std::sin(3.14159265*part);
        swing=part*turn*(lamb?1.:1.5);
        double circle=(a+part)*(turn/6.);
        // A few short grazing steps between long pauses, contained inside
        // the pre-cleared footprint. Position, stride and phase are seekable.
        double rho=(lamb?.221:m==Pony?.351:.367)*size;
        feet={x+rho*std::cos(yaw+circle),y+rho*std::sin(yaw+circle),0.};
        double heading=yaw+circle+1.57079632679;
        along={std::cos(heading),std::sin(heading),0.};
        double presence=lerp(.231,.636,appetite)+(m==Pony?.128:lamb?.057:0.);
        double p=d.time*(.108+.109*uniform(key+848))+phase;
        double signal=std::sin(p)+.34*std::cos(1.54*p+phase)+.117*std::sin(p*3.25);
        double eating=smooth(.5+1.556*(signal+presence+.29*d.evening));
        feast=lerp(std::min(.99,eating*(1.-.43*stroll)),.199+.049*signal,nap);
        rise=.0073*std::sin(1.97*d.time+phase)+.021*std::abs(std::sin(swing))*stroll;
        face=.015*std::sin(3.111*d.time+phase)+.019*std::cos(.845*d.time+phase);
        look=.177*std::sin(.48*d.time+phase)+.141*std::cos(.815*d.time+phase);
        flick=std::sin(5.918*d.time+phase)*std::pow(sat(.529+.463*std::sin(.811*d.time+phase)),4);
        if(distance>396.){face=look=flick=0.;}
        double tone=.865+.228*uniform(key+804);
        if(hill&&lamb)tone*=.966;
        if(type==Highland)tone*=.724+.528*uniform(key+23);
        shades.main=dim(shades.main,tone);shades.patch=dim(shades.patch,tone);
        shades.brow=dim(shades.brow,tone);shades.leg=dim(shades.leg,tone);
        if(juvenile&&m==Sheep&&type!=GreyHill)
            shades.main=mix(shades.main,milkWhite,.127);
        // Keep tint independent of distance. Fade occurs in size only.
        size*=opacity;
    }
};
} // namespace grazing
