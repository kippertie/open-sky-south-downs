#pragma once
#include "Soaring.hpp"
// Each weather cell has a sparse clock. The luminance of the cloud and
// the sound at a moving cockpit are evaluated from the same event in
// earth coordinates. Rewinding, changing view or frame rate never re-rolls it.
namespace squall {
struct Pulse {
    Axis light;
    double flash=0.,crack=0.,roll=0.,pan=0.;
    // Used in the simulator checks only.
    double distance=0.,age=0.,delay=0.;
};
inline Pulse signal(const Weather& input,double seconds,Axis observer,Axis right={}){
    using namespace fronts;
    Pulse out{};
    auto w=fronts::at(input,seconds);
    if(w.pattern!=Thunder&&at(input,seconds-74.).pattern!=Thunder)return out;
    w.pattern=Thunder;
    double size=grid(w),clock=seconds+w.epoch;
    double drift=clock*w.speed*.84;
    int u=int(std::floor((observer.x+drift*sin(w.from))/size));
    int v=int(std::floor((observer.y+drift*cos(w.from))/size));
    double pan=0.,total=0.;
    for(int j=v-3;j<=v+3;j++)for(int i=u-3;i<=u+3;i++){
        uint32_t id=key(i,j,w.seed+0x61ff50u);
        double period=87.+141.*pick(id,70);
        double phase=clock+period*pick(id,71);
        int k=int(floor(phase/period));
        double age=phase-period*k;
        if(age>74.)continue;
        auto event=at(input,seconds-age);
        if(event.pattern!=Thunder)continue;
        auto c=cell(event,i,j,seconds-age,size,true);
        if(c.rain<1.02f||c.depth<2120.f)continue;
        uint32_t r=key(i,k,id);
        if(pick(r,12)>clip(c.rain*.71))continue;
        Axis source={c.x+(.23*c.shearX)+c.rx*.59*(pick(r,4)-.5),
                     c.y+(.23*c.shearY)+c.ry*.59*(pick(r,5)-.5),
                     c.base+c.depth*(.19+.32*pick(r,6))};
        Axis delta=source-observer;
        double d=delta.length();
        if(d>21100.)continue;
        double power=(.47+.49*pick(r,7))*fade((21100.-d)/6400.);
        double speed=331.3+.606*input.airTemperature(.5*(source.z+observer.z),seconds-age);
        double delay=d/std::clamp(speed,310.,355.);
        // A single diffuse in-cloud discharge. Never brighten the whole
        // framebuffer or pulse the cockpit and menus.
        if(age<.69){
            double value=power*fade(age/.064)*std::exp(-age/.206)*fade((.69-age)/.27);
            if(value>out.flash){
                out.light=source;out.flash=value;out.age=age;out.distance=d;out.delay=delay;
            }
        }
        double t=age-delay;
        if(t<0.||t>9.5)continue;
        double level=power*(1./(1.+d/4090.));
        double snap=level*std::exp(-d/5200.)*fade(t/.035)*std::exp(-t/.28);
        double pulse=1.+.34*std::sin(5.7*t+i)+.18*std::cos(t*2.69+j)+.11*std::sin(11.93*t+k);
        double body=level*fade(t/(.184+.000024*d))*std::exp(-t/(1.73+d*.000054))*pulse*fade((9.5-t)/1.4);
        out.crack+=snap;out.roll+=body;
        total+=body+snap;pan+=right.dot(delta.unit())*(body+snap);
    }
    out.pan=pan/std::max(.001,total);
    out.roll=clip(out.roll);out.crack=clip(out.crack);
    return out;
}
}
