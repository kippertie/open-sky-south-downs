#pragma once
#include "BirdPlumage.hpp"

namespace activity::birds {

struct Gesture {
    double phase=0.,effort=.42,bank=0.,pitch=0.,fold=0.,look=0.,legs=0.;
};
#include "BirdPlan.hpp"
#include "MuteSwan.hpp"
#include "PaddlingBird.hpp"
#include "FlightBird.hpp"

// Optical distance in wingspans for the default field of view. The
// most detailed contour is reserved for encounters inside 19 spans.
inline int viewingTier(double distance,bool full){
    if(!full)distance*=1.29;
    return full&&distance<19.?3:distance<100.?2:distance<308.?1:0;
}

inline void posed(Shape s,Species role,int detail,Gesture g,uint32_t seed,unsigned ordinal,
                  double light,double legacyVariation){
    Appearance a=appearance(role,seed,ordinal);
    if(role==Swan){
        Morph m=plumageOf(role,a);
        MuteSwan{s,m,a,g,detail}.draw();
    }else if((role==Greylag||role==Mallard)&&g.fold>.995&&g.legs<.01){
        Morph m=plumageOf(role,a);
        PaddlingBird{s,role,m,a,g,detail}.draw();
    }else FlightBird(s,role,a,g,detail).draw();
}

inline void bird(Shape s,Species role,int detail,double phase,double effort,double bank,double pitch,
                 double light,double variant){
    posed(s,role,detail,{phase,effort,bank,pitch},uint32_t(variant*4294967295.),172,light,variant);
}

} // namespace activity::birds
