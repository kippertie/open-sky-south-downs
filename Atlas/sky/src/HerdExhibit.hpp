#pragma once
#include "HerdAnimals.hpp"

namespace herdshow {
enum class Posture { Alert, Feeding, Resting, Walking };
struct Setting {
    Posture posture=Posture::Alert;
    int day=159;
    bool young=false;
    int deer=0;
    bool hillside=false;
    double turn=0.;
    int tier=-1;
};

// Same seasonal life record as in a field. X points forward, Y to the
// animal's left. Pose controls the gait while the head follows the muzzle.
inline bool draw(Mesh& out,int variant,uint32_t seed,double pose,Setting set={}){
    using namespace grazing;
    if(variant<0||variant>31||set.day<1||set.day>366||
       set.deer<0||set.deer>5||!std::isfinite(set.turn+pose))return false;
    uint8_t coat=uint8_t(variant|(set.young?young:0)|(set.hillside?upland:0));
    Head head{0,0,0,coat,0,uint8_t(set.deer<<5)};
    Life a(head,seed,Date(17.*pose,set.day,.85),1.,0.,0.,0.);
    a.feast=set.posture==Posture::Feeding?.999:0.;
    a.stroll=set.posture==Posture::Walking?.97:0.;
    a.nap=set.posture==Posture::Resting?1.:0.;
    a.rest=a.nap>.5;
    a.look=set.turn;
    a.rise=0.;
    a.swing=Life::turn*pose;
    drawAnimal(out,a,{{},{1.,0.,0.},{0.,1.,0.},{0.,0.,1.}},set.tier>=0?set.tier:4);
    return true;
}
} // namespace herdshow
