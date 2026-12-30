#pragma once
#include "TrailMotion.hpp"

// Local metres, +Y along the path. The four contacts of a lateral walk
// are near quarter intervals. The body advances while a planted hoof
// moves back by exactly the distance travelled, even with a smaller cob.
namespace bridle {
using pathmotion::V;
using pathmotion::Slope;
using pathmotion::cycle;
constexpr double turn=2.*pathmotion::pi;
struct Step{
    V root,upper,knee,fetlock,pastern,sole;
    double roll,flight;
    bool stance;
};
struct Pose{
    V croup,barrel,withers,poll,muzzle,seat;
    Step legs[4]; // left hind, left fore, right hind, right fore
    double roll,nod;
};
inline double length(int seed){return 1.802+.108*std::sin(.7126*seed);}
inline double stature(int seed){return .965+.051*std::cos(.216*seed);}
inline double phase(double metres,int seed){
    return cycle(metres/(length(seed)*stature(seed))+.00073*seed);
}
inline Pose walk(double u,int seed,Slope slope){
    const double t=u*turn;
    Pose p;
    p.roll=.023*std::cos(t-.824);
    p.nod=.038*std::sin(2*t-.725);
    const double bob=.017*std::cos(2*t+.066);
    const double pitch=slope.fore*.78,tilt=slope.across*.27;
    p.croup={-.028*std::sin(t-.62),-.557,1.239+bob-pitch*.557};
    p.barrel={p.roll*.571,-.093,1.156+.006*std::sin(2*t)-pitch*.093};
    p.withers={.018*std::sin(t-.416),.453,1.208-bob*.78+pitch*.453};
    p.poll={.037*std::sin(t+.27),1.015-.42*p.nod,1.958+p.nod+pitch*.831};
    p.muzzle=p.poll+V{.029*std::sin(t+.254),.312-.811*p.nod,-.476-.503*p.nod};
    p.seat={p.roll,-.051+.012*std::cos(2.*t-.137),1.612-.57*bob-pitch*.051};
    for(int leg=0;leg<4;++leg){
        auto& s=p.legs[leg];
        const bool front=leg&1;
        const double d=leg>1?1.:-1.;
        const double a=cycle(u-.25*leg);
        const double stance=front?.638:.613;
        const double v=std::clamp((a-stance)/(1.-stance),0.,1.);
        const double sweep=v*v*v*(10.+v*(-15.+v*6.));
        const double ext=length(seed)*(.5*stance-a+sweep);
        s.stance=a<stance;
        s.flight=std::pow(std::sin(v*pathmotion::pi),2.);
        s.roll=s.flight*(.321-.626*std::sin(3.4*(v-.6)));
        const double y=(front?.652:-.571)+ext,x=d*((front?.147:.169)+.039*s.flight);
        const double lift=s.flight*(front?.156:.134)*(1.+.23*std::sin(v*turn));
        s.sole={x,y,slope.level(x,y)+.002+lift};
        s.pastern=s.sole+V{0,-.026-.047*s.flight,.095-.011*s.flight};
        s.fetlock=s.pastern+V{.006*d,-.049-.025*s.flight,.132-.016*s.flight};
        // Scapula and elbow slide with the moving foreleg. The hind
        // stifle is forward of the hock. The cannon lies below each of
        // those joints and the pastern runs forward towards the toe.
        s.root=(front?p.withers:p.croup)+V{.146*d,front?.056:-.094,.027};
        s.upper=V{d*(front?.168:.181),(front?.374:-.33)+ext*(front?.533:.413),
                  (front?1.022:.944)+tilt*x+.037*s.flight+.014*std::cos(a*turn)+pitch*(front?.412:-.39)};
        const double aLen=front?.431:.474,bLen=front?.389:.391;
        V ray=s.upper-s.fetlock;
        // At full extension the upper joint yields with the shoulder
        // rather than stretching the cannon. Keep the hoof on the path.
        if(ray.length()>aLen+bLen-.005)
            s.upper=s.fetlock+ray.unit()*(aLen+bLen-.005);
        const V guide{d*.045,front?1.:-1.,.0};
        s.knee=launchview::joint(s.upper,s.fetlock,aLen,bLen,guide);
    }
    return p;
}
}

