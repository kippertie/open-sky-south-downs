#pragma once
#include "Mesh.hpp"
#include "XCArchitecture.hpp"

namespace xc::architecture {
inline const Index* registry(const Land& land){
    return land.region&&land.region->country?&land.region->country->buildings:nullptr;
}
inline double foundation(const Land& land,const Site& s,double z){
    double c=std::cos(s.angle),v=std::sin(s.angle),low=-.65;
    for(double a:{-.5,.5})for(double b:{-.5,.5}){
        double x=a*s.length,y=b*s.width;
        low=std::min(low,land.height(s.x+x*c-y*v,s.y+x*v+y*c)-z-.48);
    }
    return low;
}
// Meridian profiles for the broad library drum and the much narrower
// gatehouse lantern. Each radius is relative to half the mapped width.
struct Ring { double level,radius; };
constexpr Ring library[]={
    {0.,1.},{.056,.994},{.078,.745},{.187,.741},{.337,.706},{.49,.62},
    {.611,.483},{.695,.31},{.748,.144},{.844,.143},{.889,.064},{1.,.008}
};
constexpr Ring gate[]={
    {0.,.97},{.023,1.01},{.072,.946},{.426,.945},{.462,1.},
    {.53,.87},{.597,.52},{.649,.338},{.797,.315},{.844,.39},{.914,.152},{1.,.018}
};
static_assert(std::size(library)==std::size(gate));
template<class Emit> inline void cupola(const Site& s,Emit emit){
    auto profile=s.width>20.f?library:gate;
    for(int j=0;j<int(std::size(library))-1;++j){
        Ring p=profile[j],q=profile[j+1];
        double rise=s.high-s.eave;
        emit(j,p.radius*s.width*.5,q.radius*s.width*.5,s.eave+rise*p.level,s.eave+rise*q.level);
    }
}
// All corner pinnacle bases and summit positions use the same geometry
// for drawing and contact. The spire itself tapers to the centre point.
template<class Emit> inline void pinnacles(const Site& s,Emit emit){
    bool spire=s.kind==Spire,screen=s.kind==Screen;
    double w=std::min(s.length,s.width),r=std::clamp(.084*w,.35,1.16);
    double top=spire?s.eave+std::min(.19*(s.high-s.eave),.62*w):s.high;
    if(screen){
        for(int v=-1;v<=1;++v)emit(0.,v*(s.width*.5-r),r,top);
    }else{
        for(double i:{-1.,1.})for(double j:{-1.,1.})
            emit(i*(s.length*.5-r*.8),j*(s.width*.5-r*.8),r,top);
    }
}
} // namespace xc::architecture
