// Numerical balance of the G 109 B strip model. Figures in the output
// correspond to still sea-level air at 850 kg. The engine-off row includes
// feathered drag. Forces are independent of the simulator's XC computer.
#include "GrobAero.hpp"
#include <cstdio>
#include <cstdlib>
#include <cassert>

namespace {
Flight reference(){
    Flight f;
    auto& t=f.tourer;
    t.equipped=true;t.load.crew=178.;t.load.litres=58.;
    f.cgShift=t.load.shift();f.flow.meanOnly=true;f.surfaces.gear=1.;
    assert(std::abs(t.load.mass()-850.)<.001 && t.load.valid());
    return f;
}

void tunnel(double kph,double brake,bool scan,double fixedAlpha){
    Flight f=reference();
    auto& t=f.tourer;
    grob::Demand d;
    grob::engineInit(t,d,grob::Start::Sail);
    const double speed=kph/3.6,weight=t.load.mass()*grob::g;
    const double pressure=.5*1.225*speed*speed*grob::area;
    const double need=weight/pressure;
    double alpha=scan?fixedAlpha*grob::rad:(need/5.42-.09);
    double elevator=.034-.068*need;
    f.surfaces.brake=brake;
    const double h=1./180.;
    double lift=0,drag=0,moment=0;
    for(int j=0;j<28;++j){
        f.alpha=alpha;
        f.surfaces.elevator=elevator;
        const Axis u{speed*std::cos(alpha),0,speed*std::sin(alpha)};
        aero::Loads loads;
        for(int k=0;k<(j==0?180:60);++k){
            grob::engineStep(t,d,u.x,0,1.225,h);
            loads=aero::solve<true>(f,{u,u,u,u},1.225,h);
        }
        grob::propulsion(loads,f);
        drag=-loads.force.dot(u)/speed;
        lift=loads.force.x*std::sin(alpha)-loads.force.z*std::cos(alpha);
        moment=loads.moment.y;
        if(j==27 || (std::abs(moment)<.2 && (scan || std::abs(lift-weight)<.2)))break;
        const double incidence=scan?0.:std::clamp((weight-lift)/pressure/5.5,-.05,.05);
        alpha=std::clamp(alpha+.85*incidence,-.13,.37);
        elevator=std::clamp(elevator+.6*moment/(1.48*pressure)-.62*incidence,-.38,.35);
    }
    assert(std::isfinite(drag) && std::isfinite(lift) && std::isfinite(moment));
    std::printf("%3.0f %4.2f %6.2f %6.2f %6.0f %6.1f %5.1f %5.2f %5.0f %5.0f %5.0f %5.0f %4.0f %5.1f %5.3f %5.3f %5.3f\n",
       kph,brake,alpha/grob::rad,elevator/grob::rad,lift,drag,lift/drag,speed*drag/std::hypot(drag,lift),
       f.profileDrag,f.inducedDrag,f.bodyDrag,f.tailDrag,f.gearDrag,moment,lift/pressure,f.stall,f.flexLeft);
}
}
int main(int argc,char** argv){
    std::puts("kmh brk   alpha    ele   lift  drag   L/D  sink  prof   ind  body  tail gear pitch    CL   sep  flex");
    if(argc>1){
        double beta=std::atof(argv[1]);
        for(double a=-4;a<=24;a+=1.)tunnel(75.,beta,true,a);
    }else{
        for(double v:{74.,76.,80.,85.,90.,95.,100.,105.,108.,110.,115.,120.,130.,140.,148.,162.,176.,190.,205.,220.,240.})
            tunnel(v,0,false,0);
        for(double b:{.25,.50,.75,1.})tunnel(115,b,false,0);
    }
}
