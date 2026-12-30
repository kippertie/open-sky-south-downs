#pragma once
#include "TrailAppearance.hpp"

namespace trailshow {
struct Variant {
    const char* id;
    const char* label;
};
inline constexpr Variant walks[]={
    {"summer-hiker","Summer day hiker"},
    {"rambler","Rambler in a fleece"},
    {"expedition-hiker","Long-distance hiker"},
    {"rain-shell","Hiker in a rain shell"},
    {"summit-walker","Winter hill walker"},
    {"trekking-poles","Trekking-pole walker"},
    {"dog-walker","Country dog walker"},
    {"fell-runner","Fell runner"},
    {"young-hiker","Young hiker in a family group"},
    {"dog-walking-pair","A walker with a dog"},
    {"family-group","Family on a trail"},
    {"bridleway-rider","Bridleway rider"}
};
inline constexpr int canineOffset=16;
inline constexpr Variant dogs[]={
    {"border-collie","Border collie"},
    {"labrador","Labrador retriever"},
    {"springer","English springer spaniel"},
    {"jack-russell","Jack Russell terrier"},
    {"whippet","Whippet"},
    {"pembroke-corgi","Pembroke Welsh corgi"},
    {"beagle","Beagle"},
    {"dachshund","Dachshund"}
};
struct Style {
    Axis origin{0.,0.,0.};
    Axis sun{.687,-.475,.551};
    double bearing=1.5707963267948966;
    double scale=1.;
    int tier=2;
};
bool draw(Mesh&,int variant,uint32_t seed,double phase,const Style&);
inline bool draw(Mesh& out,int variant,uint32_t seed,double phase){return draw(out,variant,seed,phase,Style{});}
} // namespace trailshow
