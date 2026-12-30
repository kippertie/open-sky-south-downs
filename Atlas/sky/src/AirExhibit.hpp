#pragma once
#include "AirActivity.hpp"

namespace airshow {
using A=activity::Air;
struct View {A::Role role;bool gear;};
inline constexpr View aircraft[]={
    {A::HighWing,false},{A::LowWing,false},{A::Turboprop,false},{A::Turboprop,true},
    {A::Jet,false},{A::Jet,true},{A::Widebody,false},{A::Widebody,true},
    {A::HighWing,false},{A::HighWing,false},{A::HighWing,false},{A::HighWing,false},
    {A::Turboprop,false},{A::Jet,false},{A::Widebody,false},
    {A::Turboprop,true},{A::Jet,true},{A::Widebody,true}
};
inline bool draw(Mesh& mesh,int item,uint32_t seed,double t,int tier){
    using namespace airside;
    if(item<0||size_t(item)>=std::size(aircraft)||tier<0||tier>2||!std::isfinite(t))return false;
    if(item>=8&&item<=11){
        Shape shape{mesh,Frame{{},pi*.5}};
        shape.enamel=true;
        bool trainer=item>=10;
        sailplane(shape,tier,trainer?red:fleet[(seed>>8)%6],trainer,item>8,trainer,item==11);
    }else{
        auto [role,gear]=aircraft[item];
        A::Track a;
        a.role=role;a.mode=gear?A::Approach:A::Through;
        a.serial=seed;a.speed=96.;a.age=t;
        a.fade=1.;a.arrivalDistance=gear?1300.:23000.;
        double scale=1.;
        Shape shape{mesh,Frame{{},pi*.5,0.,0.,scale}};
        shape.enamel=true;
        A::geometry(shape,a,tier);
    }
    return !mesh.empty();
}
} // namespace airshow
