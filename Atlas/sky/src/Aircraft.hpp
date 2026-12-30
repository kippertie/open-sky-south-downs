#pragma once
#include "Solar.hpp"
#include "Mesh.hpp"
#include "HandRanges.hpp"

// Shared exterior canopy sections, metres from the nominal pilot eye. The
// crown is a half ellipse. At angle t its lateral position and height are
// halfWidth * sin(t) and rim + (crown - rim) * cos(t), respectively.
namespace shell18 {
// One travel transform for the moving window geometry and its wear map.
inline constexpr Axis slideAxis{.008,1.,-.144};
inline Axis panelDisplacement(double phase){
    double t=std::clamp(phase,0.,1.);
    return slideAxis*(-.161*t*t*(3.-2.*t));
}
struct Station { double x, halfWidth, rim, crown; };
inline constexpr Station canopy[] = {
    {-.49,.285,-.205, .114}, {-.30,.300,-.199, .127},
    { .00,.315,-.226, .124}, { .20,.314,-.256, .101},
    { .40,.308,-.286, .063}, { .60,.297,-.317, .016},
    { .80,.277,-.349,-.044}, {1.00,.249,-.380,-.116},
    {1.20,.207,-.419,-.197}, {1.33,.167,-.445,-.259},
    {1.40,.144,-.456,-.296}
};

// Cuts follow the blown shell. All distances are relative to the eye, so
// the canopy seen from the seat has the same edges as the one in chase.
inline double corner(double theta) {
    double u=std::clamp(1.-std::cos(theta)/.185,0.,1.);
    return 1.-std::sqrt(1.-u*u);
}
inline double rearCut(double theta) { return -.320 + .181*(1-std::cos(theta))+.045*corner(theta); }
inline double frontCut(double theta) {
    // The windscreen rises out of the sill, leaving a deep arch over the
    // footwell. Allow for the shrinking height of the ellipse as the cut
    // travels forward. A linear sweep in cos(theta) pinches the centre.
    double c=std::cos(theta);
    return 1.023+.047*(1.-corner(theta))+.230*1.32*c/(1.+.32*c);
}

// Shape-preserving Hermite interpolation avoids small creases at each
// station and overshoot at the maximum girth of the cockpit.
inline double slope(double left,double right) {
    return left*right<=0 ? 0 : 2*left*right/(left+right);
}
template<class T> inline double blend(T p,T a,T b,T q,double t,double T::*member) {
    double dx=b.x-a.x, g=(b.*member-a.*member)/dx;
    double i=a.x==p.x?g:slope((a.*member-p.*member)/(a.x-p.x),g);
    double j=b.x==q.x?g:slope((q.*member-b.*member)/(q.x-b.x),g);
    return a.*member + dx*t*(i+t*(3*g-2*i-j+t*(i+j-2*g)));
}
inline Station at(double x) {
    constexpr int count=sizeof(canopy)/sizeof(*canopy);
    if(x<=canopy[0].x)return canopy[0];
    for(int k=1;k<count;++k)if(x<=canopy[k].x){
        const auto &a=canopy[k-1], &b=canopy[k];
        auto f=[&](double Station::*m) {
            return blend(canopy[std::max(0,k-2)],a,b,canopy[std::min(count-1,k+1)],(x-a.x)/(b.x-a.x),m);
        };
        return {x,f(&Station::halfWidth),f(&Station::rim),f(&Station::crown)};
    }
    return canopy[count-1];
}
}
// Use -1 for unlit material export. Modes 1 through 5 colour the wing strips.
void grobGlass(Mesh&,const Flight&,Axis head,soaring::Sun);
void cockpitRotor(Mesh&,const Flight&,Axis eye,soaring::Sun sun);
struct FlightPortrait;
std::vector<uint32_t> exteriorOrder(const FlightPortrait*);
void drawAircraft(Mesh&, const Flight&, Axis eyeBody, bool wingsOnly, int diagnostics,soaring::Sun sun,Mesh& scratch,
                  cockpit::HandRanges* hands=nullptr,const FlightPortrait* portrait=nullptr,bool clearCoat=false);
void drawAircraft(Mesh&, const Flight&, Axis eyeBody, bool wingsOnly, int diagnostics=0,soaring::Sun sun={});
