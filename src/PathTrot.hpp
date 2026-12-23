#pragma once
#include "PathMotion.hpp"
namespace pathmotion {
// A steady two-beat jog with the contralateral feet sharing a beat.
// Coordinates in metres relative to the tangent plane of the path.
constexpr double canineStride=.814;
constexpr double plant=.483;
struct Paw {
    V root,joint,ankle,pad;
    double phase,tip;
};
struct Trot {
    V hip,withers,head;
    Paw leg[2][2]; // near/far, hind/fore
};
inline Trot trot(double stride,double seconds){
    Trot t{};
    const double a=2.*pi*stride,load=cos(2.*a+.047);
    // Small compression under load and a quieter head than the back.
    t.hip={.006*sin(a),-.221+.004*sin(2*a+.43),.410+.0075*load};
    t.withers={-.005*sin(a+.28),.139+.003*sin(2*a),.433+.006*cos(2.*a-.15)};
    t.head={.023*sin(seconds*1.34),.373+.009*sin(2.*a-.31),
            .538+.005*cos(2.*a-.51)+.009*cos(seconds*1.95+.28)};
    // The metacarpus folds back on recovery. The longer rear metatarsus
    // drives aft, then stays behind the toes through the forward reach.
    constexpr Knot wrist[]={{0,.376,-.05},{.148,.235,-1.14},{.355,-.039,-1.53},
        {plant,-.386,-5.42},{.563,-.944,-6.1},{.632,-1.178,0.},
        {.72,-.823,7.5},{.824,.072,7.05},{.919,.442,0.},{1.,.376,-.05}};
    constexpr Knot heel[]={{0,.793,-1.42},{.158,.494,-1.93},{.328,.129,-2.45},
        {plant,-.357,-3.72},{.568,-.601,0.},{.702,-.067,6.38},
        {.823,.633,4.08},{.927,.867,0.},{1.,.793,-1.42}};
    constexpr Knot foreLift[]={{0,0,0},{plant,0,0},{.536,.012,.322},{.65,.041,.203},
        {.736,.056,0.},{.825,.044,-.19},{.926,.018,-.32},{1.,0.,0.}};
    constexpr Knot hindLift[]={{0,0,0},{plant,0,0},{.544,.022,.496},{.609,.042,.147},
        {.66,.046,0.},{.752,.032,-.15},{.886,.019,-.09},{1.,0.,0.}};
    constexpr Knot frontReach[]={{0,0,0},{plant,0,0},{.561,.025,.74},{.637,.129,2.09},
        {.739,.421,3.34},{.837,.730,2.70},{.931,.944,1.54},{1.,1.,0.}};
    constexpr Knot rearReach[]={{0,0,0},{plant,0,0},{.566,.044,1.09},{.676,.271,2.87},
        {.776,.575,3.14},{.892,.889,1.95},{.962,.988,.65},{1.,1.,0.}};
    constexpr Knot frontToe[]={{0,0,0},{.453,0,0},{.553,.48,6.2},
        {.668,.97,0.},{.783,.375,-6.12},{.912,-.078,0.},{1.,0,0.}};
    constexpr Knot rearToe[]={{0,0,0},{.45,0,0},{.571,.659,4.11},
        {.642,.809,0.},{.791,.154,-2.7},{.91,-.046,0.},{1.,0.,0.}};
    for(int side=0;side<2;side++)for(int f=0;f<2;f++){
        const double s=side?1.:-1.;
        auto& l=t.leg[side][f];
        const double u=l.phase=cycle(stride+(side==f?.5:0.));
        const double back=f?curve(u,wrist):curve(u,heel);
        const double h=f?curve(u,foreLift):curve(u,hindLift);
        const double advance=f?curve(u,frontReach):curve(u,rearReach);
        const double stroke=cos(2.*pi*(u-.003));
        const double reach=(f?.241:-.237)+canineStride*(plant*.5-u+advance);
        l.tip=f?curve(u,frontToe):curve(u,rearToe);
        l.pad={s*((f?.060:.073)+.16*h),reach,.024+h+.012*std::abs(sin(l.tip))};
        const double end=f?.078:.114;
        l.ankle=l.pad+V{s*.006,-end*sin(back),end*cos(back)};
        // Scapula glides over the ribs. Hip rotates much less. The elbow
        // points back, stifle forward, with a distinct carpus and hock.
        if(f) l.root=t.withers+V{s*.079,.086+.047*stroke,-.055+.005*sin(2.*pi*u)-.0085*stroke*stroke};
        else l.root=t.hip+V{s*.071,.027*stroke,-.004-.004*sin(2.*pi*u)-.0085*stroke*stroke};
        l.joint=launchview::joint(l.root,l.ankle,f?.139:.158,f?.182:.171,{s*.061,f?-1.:1.,.04});
    }
    return t;
}
}
