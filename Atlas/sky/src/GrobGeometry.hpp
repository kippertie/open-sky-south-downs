#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Shared by the G 109 B artwork, control rig, contact and 32-strip solver.
// FRU in metres, measured from a reference CG 335 mm behind the wing datum.
// Dynamic moment arms include the displacement due to crew and fuel.
// Type dimensions and the assumptions used here are in activity/air/g109b.
namespace grob {
constexpr double rad=0.017453292519943295, g=9.80665;
constexpr double span=17.4, halfSpan=span*.5, area=19., mac=1.1247, taper=.55;
constexpr double datum=.335, nose=datum+2.215, length=8.10;
constexpr double rootChord=2.*area/(span*(1.+taper)), tipChord=rootChord*taper;
constexpr double aileronStart=4.66,aileronEnd=8.455,brakeStart=2.26,brakeEnd=3.62;
constexpr double wingHinge=.765,tailHinge=.695,finHinge=.664;
constexpr double tailHeight=1.264,finBottom=-.245,tailSpan=3.38,tailArm=4.655;
constexpr double propellerX=nose-.265,propellerZ=.043,diameter=1.60;
constexpr double mainX=datum+.077, track=1.70, mainZ=-.866, mainR=.190;
constexpr double rearX=mainX-4.695, rearZ=-.415, rearR=.115;
constexpr double eyeX=.092, eyeY=-.252, eyeZ=.428;
constexpr double vne=240./3.6, va=170./3.6;
constexpr double dry=630.,emptyArm=.36,crewArm=.083,tankArm=1.,fuelDensity=.70;
constexpr double gross=850.,usable=98.,unusable=2.;
inline double clamp01(double u){return std::clamp(u,0.,1.);}
inline double lerp(double a,double b,double u){return a+(b-a)*u;}
inline double eta(double y){return clamp01(std::abs(y)/halfSpan);}
inline double chord(double y){return lerp(rootChord,tipChord,eta(y));}
inline double quarter(double y){return datum-.25*chord(y);}
inline double height(double y){return -.250+.058*std::abs(y);}
inline double incidence(double){return 2.55*rad;}
inline double hinge(double y){return 1.-.232/chord(aileronStart)+.043*(aileronStart-std::abs(y))/(aileronEnd-aileronStart);}
inline double tailChord(double y){return lerp(.965,.567,clamp01(2*std::abs(y)/tailSpan));}
inline double tailQuarter(double y){return -tailArm-.305*clamp01(2*std::abs(y)/tailSpan);}
inline double finEta(double z){return clamp01((z-finBottom)/(tailHeight-finBottom));}
inline double finChord(double z){return lerp(1.48,.865,finEta(z));}
inline double finQuarter(double z){return lerp(-3.98,-4.90125,finEta(z));}
inline double flexShape(double y){double a=eta(y);return a*a*(1.5-.5*a);}
inline double rollSurface(double stick,bool starboard){
    const double a=std::clamp(starboard?-stick:stick,-1.,1.);
    // Nominal control travel, differential bellcrank. Preserve a linear
    // response through neutral instead of a 2:1 slope change there.
    return std::asin((76.5*a-25.5*a*a)/235.);
}
inline double elevator(double trim,double pull){
    return std::clamp(trim-.372*std::clamp(pull,-1.,1.),-std::asin(112./293.),std::asin(102./293.));
}
inline double rudder(double pedal){return pedal*30.*rad;}
// Door frame is the local level reference. A positive trim command
// unloads the stick in slower flight. Limits are taken at the elevator.
inline double neutral(double trim){return -.0115-.188*trim-.055*trim*trim;}
inline double trimFor(double angle){
    return std::clamp((std::sqrt(std::max(0.,.188*.188-4.*.055*(angle+.0115)))-.188)/.11,-1.,1.);
}
inline double speedLimit(double altitude){
    // Type placard, indicated. Hold the last entry above the table.
    constexpr double kph[]={240.,225.,214.,203.,192.};
    double u=std::clamp(altitude*.001-2.,0.,4.);
    int i=std::min(3,int(u));
    return lerp(kph[i],kph[i+1],u-i)/3.6;
}

enum class Pitch : uint8_t { Fine, Cruise, Feather };
enum class Start : uint8_t { Sail, Cruise, Runway, Parked };
struct Load {
    // The factory example mass includes equipment. The player can carry
    // a second occupant. Values represent this simulation only.
    double crew=160,litres=60;
    bool two()const{return crew>110.;}
    double fuelMass()const{return (std::clamp(litres,0.,usable)+unusable)*fuelDensity;}
    double mass()const{return dry+crew+fuelMass();}
    double arm()const{return (dry*emptyArm+crew*crewArm+fuelMass()*tankArm)/mass();}
    double shift()const{return arm()-datum;}
    bool valid()const{
        return (two()?crew>=140.&&crew<=220.:crew>=70.)&&litres>=0.&&litres<=usable&&
               mass()<=gross+.00001&&arm()>=.271&&arm()<=.427;
    }
};
struct Demand {
    double throttle=0,portBrake=0,starboardBrake=0;
    Pitch pitch=Pitch::Feather;
    bool ignition=false,parking=false,heat=false;
    uint32_t crank=0;
};
struct Engine {
    double throttle=0,rpm=0,azimuth=0,coarse=0,feather=1,watts=0,thrust=0;
    double torque=0,advance=0,slipstream=0,startTime=0;
    double litresHour=0,oil=68,head=92,oilBar=0,amps=-2.7,volts=12.45;
    double runTime=0,charge=1,rough=0,heat=0,over=0;
    bool firing=false,cranking=false,ignition=false;
    Pitch selected=Pitch::Feather;
    uint32_t cranked=0;
};
struct Carriage {
    // Wheel order is port, starboard, tail.
    double compression[3]{},spin[3]{},angle[3]{},load[3]{},toe[2]{};
    double steer=0,groundTime=0,airTime=0;
    bool parked=false,ground=false,departed=false,brakeHold=false;
    double mainAir=0;
};
struct State {
    bool equipped=false;
    // A scenario can start with nonzero weather time. It still needs an
    // initial velocity and wake, but resuming a replay must preserve both.
    bool primeAir=false;
    Start origin=Start::Sail;
    Load load;
    Engine engine;
    Carriage gear;
    double tab=0;
    double commanded=0;
    double incidence=0;
    double densityAlt=0;
    double approach=0;
    double propClearance=0,wingClearance=100.,tipClearance=100.;
    double throttleHand=0,airDistance=0;
    // Pilot assistance is available only for an aligned runway start.
    bool launchHelp=false;
    double centreX=0,centreY=0,fieldLevel=0,bearing=0,assistPull=0;
    double rudderAssist=0,stickAssist=0,pullAssist=0;
};
}
