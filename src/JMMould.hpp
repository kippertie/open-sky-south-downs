#pragma once
#include "Airframe.hpp"
#include <cmath>
#include <algorithm>

// JM's external geometry. This is independent of the SD-18's quadrature.
// x forward, y outboard on either wing and z up in the drawing frame.
// At installation the extended wheel centre coincides with the solver axle.
namespace lak17 {
inline constexpr double hookX=1.226, teX=-1.560;
inline constexpr double dx=-.095, dz=-.155;
inline constexpr double axis=.250, inlet=axis-.280;
inline constexpr double flap0=.380, split=3.802, join=5.50, outer=8.852,
                        returnStart=8.855, brake0=1.50, brake1=2.90;
struct Rib { double y, chord, leading, hinge, thickness; };
// AMM 2.2.1 chords at the six stated 18 m sections. The join is interpolated
// separately using the wing drawing. Hinge columns are distances from LE
// read from 2.2.1_01 and the upper seal drawing, with a continuous run-out.
inline constexpr Rib ribs[]={
    {0.,    .741,.334,.620,.150},
    {1.2,   .711,.334,.596,.131},
    {4.60,  .625,.334,.526,.131},
    {5.50,  .566,.281,.470,.130},
    {6.50,  .500,.215,.391,.129},
    {8.,    .380,.090,.303,.128},
    {8.855, .226,-.045,.184,.110}
};
inline Rib plan(double y){
    y=std::clamp(std::abs(y),0.,returnStart);
    int j=1;while(j<6&&y>ribs[j].y)++j;
    auto a=ribs[j-1],b=ribs[j];double s=(y-a.y)/(b.y-a.y);
    auto mix=[&](double p,double q){return p+s*(q-p);};
    return {y,mix(a.chord,b.chord),mix(a.leading,b.leading),mix(a.hinge,b.hinge),mix(a.thickness,b.thickness)};
}
inline double quarter(double y){auto s=plan(y);return s.leading-.25*s.chord;}
inline double height(double y){
    // 3 degree inner dihedral. The steeper outer leg is fitted to the
    // unloaded front view in 1.5. Elastic displacement is added separately.
    y=std::abs(y);
    return axis+.026+std::min(join,y)*.0524077793+std::max(0.,y-join)*.097;
}
inline double incidence(double y){
    // Chord line relative to the AMM side-view datum, for rendering only.
    double v=ship::eta(y);
    return (.63-1.06*v*v)*ship::rad;
}
// Upper and lower ordinates reduced from the illustrated B-B section,
// normalised to chord. Separate thickness and mean-line interpolation is
// an approximation where individual section coordinates are unavailable.
struct Foil { double u,high,low; };
inline constexpr Foil bb[]={
    {0.,0.,0.},{.002,.0083,-.0053},{.005,.014,-.0075},{.010,.0198,-.0096},
    {.02,.0283,-.0127},{.04,.0406,-.0162},{.08,.0574,-.0204},{.12,.0701,-.0233},
    {.17,.0818,-.0253},{.22,.0892,-.027},{.30,.0979,-.0289},{.39,.1014,-.0298},
    {.47,.0989,-.0299},{.55,.0933,-.0294},{.63,.0821,-.0281},{.70,.0664,-.026},
    {.74,.0548,-.0247},{.78,.0399,-.0231},{.8,.0324,-.0221},{.85,.0174,-.0189},
    {.9,.0111,-.0154},{.95,.006,-.0085},{.99,.002,-.0023},{1.,.00066,-.00066}
};
inline double ordinate(double x,double side,double thickness,double bend){
    int a=0,b=int(sizeof(bb)/sizeof(*bb))-1;
    while(b-a>1){int k=(a+b)/2;if(bb[k].u<x)a=k;else b=k;}
    double u=(x-bb[a].u)/(bb[b].u-bb[a].u);
    double h=ship::mix(bb[a].high,bb[b].high,u),l=ship::mix(bb[a].low,bb[b].low,u);
    return .5*((h+l)*bend+side*(h-l)*thickness/.1312);
}
inline constexpr double tailHalf=1.220, tailZ=axis+1.112;
}
