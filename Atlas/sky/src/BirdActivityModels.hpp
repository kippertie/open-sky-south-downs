#pragma once
#include "AirModels.hpp"
#include <array>

namespace activity::birds {
using airside::Frame;
using airside::Paint;
using airside::Shape;
using airside::V;

inline constexpr double pi=3.141592653589793;
inline constexpr double turn=2.*pi;
enum Species : uint8_t { Kite, Buzzard, Raven, Kestrel, Gull, Gannet, Pinkfoot, Brent,
                         Starling, Pigeon, Swallow, Oystercatcher,
                         Heron, Egret, Swan, Greylag, Mallard, Osprey, Lapwing, Curlew,
                         Swift, Martin, Jackdaw, Rook, Magpie, Pheasant, Tern, Peregrine,
                         Eagle, MarshHarrier, HenHarrier, Puffin, Guillemot, Cormorant,
                         Kittiwake, Grouse, Kingfisher, Goldfinch, Jay, SpeciesCount };
inline constexpr unsigned originalSpecies=Heron;
struct Morph {
    double span,rate,breast,neck,head,bill,tail,chord,sweep,dihedral,finger,fork;
    Paint top,belly,primary,mark,nape,beak,feet;
};
// Original profiles from standard plumage and silhouette characteristics.
// All lengths except wingspan are ratios of the wingspan. The reference
// frame has the forward axis along the bird, and the wing roots at z=0.
inline constexpr Morph anatomy[]={
    {1.79,2.49,.061,.093,.034,.029,.223,1.03,.075,.115,.123,.069,
     {126,65,36},{161,93,49},{47,34,28},{224,209,182},{176,168,151},{202,161,65},{201,160,76}},
    {1.23,3.17,.076,.132,.045,.045,.224,1.43,.018,.225,.147,.009,
     {91,64,45},{150,118,82},{58,43,35},{201,173,128},{118,88,67},{206,159,67},{218,169,65}},
    {1.30,3.51,.061,.122,.043,.078,.251,1.13,.033,.092,.110,.002,
     {33,39,45},{36,38,43},{26,31,39},{48,54,60},{27,33,39},{24,30,36},{32,35,37}},
    {.76,4.57,.057,.154,.045,.035,.235,.93,.139,.082,.025,.025,
     {168,88,43},{213,167,112},{76,56,45},{222,192,142},{125,136,148},{231,167,55},{232,171,76}},
    {1.41,3.37,.063,.154,.044,.073,.190,.97,.115,.128,.011,.008,
     {189,198,205},{241,239,227},{45,58,73},{246,244,235},{242,239,228},{232,176,56},{185,117,111}},
    {1.87,2.86,.056,.183,.032,.095,.194,.85,.173,.073,0.,.000,
     {229,232,225},{245,244,232},{38,47,57},{239,235,220},{211,180,114},{142,168,183},{48,69,64}},
    {1.53,4.32,.071,.207,.036,.045,.157,1.13,.086,.151,.014,.006,
     {126,120,111},{189,180,162},{69,68,70},{175,172,161},{91,77,64},{77,67,69},{201,122,132}},
    {1.19,4.53,.076,.260,.051,.041,.162,1.05,.106,.123,.014,.005,
     {99,97,92},{123,115,104},{65,65,66},{204,201,181},{51,54,53},{44,47,48},{64,67,70}},
    {.395,6.89,.075,.196,.053,.077,.247,1.05,.176,.121,.018,.011,
     {57,65,61},{55,57,59},{48,56,52},{115,116,95},{50,61,59},{184,153,80},{132,99,86}},
    {.77,5.35,.084,.203,.054,.062,.230,1.17,.112,.082,.045,.009,
     {124,134,143},{154,151,160},{83,93,108},{231,232,226},{127,145,151},{111,103,86},{179,106,112}},
    {.337,7.41,.051,.142,.039,.041,.325,.71,.193,.062,0.,.161,
     {46,66,94},{224,217,194},{34,50,76},{217,213,198},{47,62,85},{36,43,51},{61,58,57}},
    {.83,5.29,.071,.165,.043,.136,.188,1.04,.113,.107,.012,.008,
     {40,45,54},{240,237,224},{38,50,58},{242,237,228},{38,46,54},{234,85,39},{194,112,107}},
#include "BirdMorphs.hpp"
};
static_assert(sizeof(anatomy)/sizeof(anatomy[0])==SpeciesCount);

inline Paint shade(Paint a,double gain){return airside::tone(a,gain);}
inline Paint blend(Paint a,Paint b,double t){
    return {float(a.x+(b.x-a.x)*t),float(a.y+(b.y-a.y)*t),float(a.z+(b.z-a.z)*t)};
}
inline double ease(double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);}
} // namespace activity::birds

#include "BirdExpandedModels.hpp"
