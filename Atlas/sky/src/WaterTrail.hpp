#pragma once
#include "WaterFleetCatalog.hpp"
#include "WaterSurface.hpp"

namespace activity::water {
struct Passage {
    double length,beam,speed;
    uint32_t key;
    Drive drive;
    bool marine,canal,catamaran;
};
// Route points are sampled in travelled metres, signed aft of the hull.
// Keeping this stateless also puts the wash on the correct side of a bend
// on the first frame after opening a saved flight or seeking a replay.
template<class PositionAt>
inline void trail(Scene& s,Passage boat,double time,double range,double history,double future,
                  double visibility,PositionAt frame){
    const bool paddle=humanPower(boat.drive),sailing=sail(boat.drive);
    const bool powered=!paddle&&!sailing,sea=boat.marine;
    double length=boat.length,beam=boat.beam,speed=std::abs(boat.speed);
    if(visibility<=.005||speed<.08||length<.5||beam<.2)return;
    auto ease=[](double v){v=std::clamp(v,0.,1.);return v*v*(3.-2.*v);};
    // Hull speed relative to the length of the waterline controls how
    // pronounced the bow crests are. Restrict the fan on canals. The
    // classifier comes from the surveyed route, not the paint scheme.
    double froude=speed/std::sqrt(9.80665*length);
    double pressure=ease((froude-.055)/.411);
    double fast=ease((froude-.56)*1.62);
    double angle=boat.canal?.093:paddle?.197:(sea?.294:.261)-.122*fast;
    double memory=paddle?8.25:sailing?17.6:boat.canal?12.8:sea?22.:14.;
    double run=std::min(history,std::clamp(.68*length+speed*memory,5.,274.));
    double nose=std::min(future,(boat.catamaran?.46:.405)*length);
    double metres=run+nose;
    if(metres<.24)return;
    double phase=(boat.key%127)*.431;
    double light=.61+.39*ease((s.cam.sun.z+.02)*4.);
    double wake=visibility*light*ease(speed/.81);
    double bow=wake*(paddle?.414:sailing?.586:boat.canal?.52:.64)*(.752+.43*pressure);
    bool detail=s.detailedTraffic;
    double pixels=metres/(std::max(.1f,s.cam.tanH)*std::max(1.,range));
    int steps=std::clamp(int(metres*(detail?.89:.39))+6,6,
                         detail?(pixels>.095?42:24):11);
    double foot=std::min(.78,.00146*std::max(1.,range)*std::max(.12f,s.cam.tanH));
    const Vec3 pearl=sea?Vec3{.83f,.91f,.94f}:Vec3{.806f,.877f,.868f};
    const Vec3 silver=sea?Vec3{.653f,.781f,.836f}:Vec3{.636f,.755f,.743f};
    auto beamAt=[&](double aft){
        // Nose parting and a first crest along each shoulder.
        double waterline=ease((aft+nose)/(.259*length));
        double side=(boat.catamaran?.35:.025)+waterline*(boat.catamaran?.158:.466);
        double distance=std::max(0.,aft+.161*length);
        return beam*side+distance*angle*(.51+.49*ease(distance/(.58*length)));
    };
    // Bright outer lip, shadowed trough and a second, softer set from the
    // quarter. Sample to the water triangle independently on each side.
    for(double side:{-1.,1.}){
        int repeats=(detail&&pixels>.055&&range<1030.)?2:1;
        for(int k=0;k<repeats;++k){
            double start=k?(boat.catamaran?.36:.29)*length:-nose;
            double width=run*(k?.747:1.)-start;
            if(width<.42)continue;
            double gain=k?bow*.59:bow;
            double push=side*(.14+.053*std::sin(time*.8+phase));
            wavelet(s,sea,k?silver:pearl,steps,[&](double u,Axis& p,Axis& delta){
                double distance=u*width,aft=start+distance;
                auto here=frame(aft);
                Axis port{-here.f.y,here.f.x,0};
                double ripple=std::sin(.741*distance-time*1.59+phase+push)+
                              .476*std::sin(1.78*distance-time*2.81+push*5.3);
                double span=k?(.381*beam+distance*angle*.744):beamAt(aft);
                double open=span+(.018+.085*u)*ripple;
                p=here.p+port*(side*open);
                double thick=std::max(.081+.098*beam+.032*speed,foot);
                // Groups of short diverging waves leave a scalloped fan.
                // Spread them in proportion to the width of the vessel.
                double swell=.5+.5*std::sin(distance*9.1/(1.5+1.4*beam+.71*speed)
                                         +.63*ripple-1.1*time+phase+2.*push);
                double curvature=std::sin(phase+.65*distance/(.6+.16*speed)-.32*time);
                p=p+port*(side*thick*(.21+.86*u)*(curvature+.76*swell));
                double spread=thick*(k?.78:1.)*(1.24+1.89*u+.45*swell+.138*ripple);
                delta=port*(side*spread);
                double enter=ease(distance/std::max(.13,.063*length));
                double loss=(1.-u)*(1.-u*.56);
                return float(gain*enter*loss*(.64+.435*swell+.128*ripple));
            },elements::bowTag(),float(width));
        }
    }
    // Duller strip of disturbed water from a keel or paddle, a long
    // turbulent prop wash from an engine, separate trails on twin hulls.
    double stern=.369*length;
    double aftLength=run-stern;
    if(aftLength<=.26)return;
    int streams=boat.drive==Drive::Twin||boat.catamaran?2:1;
    for(int i=0;i<streams;++i){
        double offset=streams==1?0.:(i-.5)*beam*(boat.catamaran?.78:.412);
        wavelet(s,sea,powered?pearl:silver,steps,[&](double u,Axis& p,Axis& delta){
            double d=u*aftLength;
            auto here=frame(stern+d);
            Axis port{-here.f.y,here.f.x,0};
            double swirl=.6*std::sin(time*1.89-.83*d+phase)+.4*std::sin(time*1.41-.35*d+2.6*i);
            double breadth=std::max(foot,beam*(streams==1?.341:.201))+
                           d*(powered?(boat.canal?.058:.101):.073);
            p=here.p+port*(offset+swirl*.16*breadth);
            delta=port*(breadth*(.91+.15*swirl));
            double foam=powered?.68+.18*pressure:sailing?.391:.271;
            return float(wake*foam*ease(d/(.105*length))*(1.-u)*(1.-u*.73)*(.907+.086*swirl));
        },elements::washTag(),float(aftLength));
    }
}
} // namespace activity::water
