#pragma once
#include "PlacesEquipment.hpp"
#include "PlacesLineup.hpp"

namespace workshow {
using activity::places::V;
namespace machinery = activity::places::equipment;
inline constexpr auto& machines=machinery::models;
inline constexpr int machineCount=machinery::machineCount;
inline constexpr int characterOffset=32;
struct CharacterInfo {
    const char* id;
    const char* label;
    float width,length,height;
};
inline constexpr CharacterInfo characters[]={
    {"cricket-batter","Cricket batter",.77f,1.26f,1.89f},
    {"cricket-bowler","Cricket swing bowler",.77f,.96f,2.36f},
    {"wicketkeeper","Cricket wicketkeeper",.84f,.93f,1.92f},
    {"football-striker","Village football striker",1.07f,1.23f,1.88f},
    {"rugby-carrier","Village rugby ball carrier",.84f,1.13f,1.95f},
    {"touchline-official","Football touchline official",1.19f,.69f,2.16f},
    {"bowls-player","Lawn bowls player",.63f,.91f,1.85f},
    {"tennis-player","Club tennis player",.76f,1.00f,2.59f},
    {"seated-supporter","Seated cricket supporter",.82f,1.13f,1.53f},
    {"rainy-touchline","Touchline spectator in rainwear",.68f,.58f,1.86f},
    {"highland-dancer","Highland fling dancer",.88f,.66f,2.11f},
    {"caber-competitor","Kilted caber competitor",.92f,1.82f,6.06f},
    {"tug-of-war","Tug of war competitor",.71f,1.23f,1.77f},
    {"fell-runner","Lakeland fell runner",.74f,1.12f,1.83f},
    {"village-volunteer","Village fete volunteer",.69f,.69f,1.82f},
    {"morris-dancer","Morris dancer",1.39f,1.16f,2.20f},
    {"highland-piper","Piper in Highland dress",.82f,1.02f,2.47f},
    {"backhold-wrestler","Cumberland and Westmorland wrestler",1.03f,.96f,1.72f}
};
inline constexpr int characterCount=std::size(characters);
struct Style {
    V origin{};
    double bearing=activity::places::pi*.5;
    double scale=1.;
    V sun{.70,-.46,.545};
    int tier=2;
    int stock=-1;  // optional quarry/yard payload from machinery::Stock
};

inline bool character(activity::places::Shape& a,int variant,uint32_t seed,double phase,int tier=2){
    using namespace activity::places;
    const double u=cycle(phase,1.);
    Kit kit;
    Gesture gesture;
    double t=u*5.46;
    switch(variant-characterOffset){
        case 0:kit=cricketKit(CricketHelmet,seed);gesture={Bat,u};break;
        case 1:kit=cricketKit(CricketWhite,seed);kit.cap=false;gesture={Bowl,u,1.,true};break;
        case 2:kit=cricketKit(CricketKeeper,seed);gesture={Catch,u};break;
        case 3:kit=homeKits[seed%std::size(homeKits)];gesture={Kick,u,1.,true};break;
        case 4:kit=tugKit(seed,seed&1u);gesture={Carry,u};t=u*(2.*pi/9.1);break;
        case 5:kit=refereeKit(seed,false);gesture={PointFlag,u};break;
        case 6:kit=bowlsKit(seed,seed&1u);gesture={Deliver,u};break;
        case 7:kit=tennisKit(seed,seed&1u);gesture={Serve,u};break;
        case 8:{
            kit=spectatorKit(seed,false);gesture={Sit,u};
            Shape seat{a.m,a.basis,a.sun};
            const double size=figureScale(kit,seed);
            seat.basis.r=seat.basis.r*size;seat.basis.f=seat.basis.f*size;seat.basis.u=seat.basis.u*size;
            foldingSeat(seat,tone(kit.top,.78),std::max(0,tier));
            break;
        }
        case 9:kit=spectatorKit(seed,true);gesture={FoldArms,u};break;
        case 10:kit=highlandKit(HighlandDance,seed);gesture={Fling,u};break;
        case 11:kit=highlandKit(HeavyKilt,seed);gesture={CaberLift,std::min(u,caberRelease-.006)};break;
        case 12:
            kit=tugKit(seed,seed&1u);gesture={Tug,u};
            towline(a,{ropeSide,-1.08,ropeHeight},{ropeSide,1.18,ropeHeight},tier);
            break;
        case 13:kit=fellKit(seed);gesture={Sprint,u};t=2./3.46*u;break;
        case 14:kit=volunteerKit(seed);gesture={Scorecard,u};break;
        case 15:kit=morrisKit(seed);gesture={MorrisStep,u};break;
        case 16:kit=highlandKit(PipingUniform,seed);gesture={Piping,u};break;
        case 17:{
            for(int i=0;i<2;++i){
                auto key=seed+9753u*i;
                kit=backholdKit(key);
                Shape partner{a.m,a.basis,a.sun};
                if(i){
                    partner.basis.r=a.basis.r*(-1.);
                    partner.basis.f=a.basis.f*(-1.);
                }
                partner.basis.o=a.basis.o-partner.basis.f*(holdBehind*figureScale(kit,key));
                personFigure(partner,kit,{Backhold,u},t,key,tier,[](V){return 0.;});
            }
            return true;
        }
        default:return false;
    }
    personFigure(a,kit,gesture,t,seed,tier,[](V){return 0.;});
    if(gesture.action==Deliver&&u>=bowlRelease){
        const auto fit=fitFor(kit,seed);
        const double r=.069*fit.size;
        const auto release=fittedPose({Deliver,bowlRelease},t,seed,fit);
        const auto at=greenBowl(release,fit.size);
        sphereMesh(a,{at.x,at.y+2.89*(u-bowlRelease),r},r,{80,71,57},tier>1?2:0);
    }
    return true;
}

// The exhibit uses the production geometry and high-detail parts.
// +X forward, +Y left and +Z up with the default styling.
inline bool draw(Mesh& out,int variant,uint32_t seed,double phase,const Style& style){
    if(!std::isfinite(phase+style.scale+style.bearing+style.origin.x+style.origin.y+style.origin.z+
                      style.sun.x+style.sun.y+style.sun.z)||style.scale<=0.)return false;
    activity::places::Shape a{out,activity::places::Frame{style.origin,style.bearing,0.,0.,style.scale},style.sun};
    if(variant>=characterOffset)return character(a,variant,seed,phase,style.tier);
    if(variant<0||variant>=machineCount)return false;
    auto model=machinery::Model(variant);
    const auto stock=(style.stock>=machinery::Mixed&&style.stock<=machinery::Pallets)
        ?machinery::Stock(style.stock):machinery::naturalStock(model,seed);
    machinery::assemble(a,model,seed,machinery::exhibitMotion(model,phase),stock,style.tier);
    return true;
}
inline bool draw(Mesh& out,int variant,uint32_t seed,double phase){
    return draw(out,variant,seed,phase,Style{});
}
} // namespace workshow
