#pragma once
#include <algorithm>
#include <cmath>

namespace graphics {
// The link names the intended display time even when delivery on the main
// run loop is late. Follow consecutive targets, including missed refreshes.
// Use wall time on the timer path, after a reset, or on a discontinuity.
struct DisplayClock {
    double lastStart=0,lastTarget=0;
    double step(double start,double previous,double target,double wall){
        const double delta=target-lastTarget;
        bool continuous=previous==lastStart&&lastTarget>0&&target>0&&
            delta>.001&&delta<=.12&&wall<=.12&&std::abs(delta-wall)<.033;
        lastTarget=target;lastStart=start;
        return continuous?delta:wall;
    }
};

// Discrete steps keep textures reusable between changes. Each shadow map
// covers the same ground. The first cut leaves cockpit resolution alone.
struct Detail {
    float scale, terrain;
    int clouds, softwareClouds, shadow;
};
inline constexpr Detail levels[]={
    {1.f,  1.f, 768,320,512},
    {1.f, .94f, 640,288,448},
    {.92f,.86f, 544,256,384},
    {.84f,.79f, 448,224,320},
    {.76f,.71f, 368,192,288},
    {.68f,.64f, 304,160,256}
};
constexpr int lastLevel=sizeof(levels)/sizeof(Detail)-1;
struct Quality {
    bool automatic=false;
    int level=0;
    int target=60;
    float range=1.f;
    const Detail& settings()const{return levels[level];}
};

// Wall-clock telemetry only. A late tick includes waiting for presentation
// and anything else on the event loop, unlike CPU preparation or GPU work.
struct Timing {
    double prep=0,gpu=0,elapsed=0,sum=0;
    int count=0,misses=0,late=0,frames=0;
    void add(double dt,double cpuMS,double gpuMS){
        if(dt<=0||dt>=.5){*this={};return;}
        elapsed+=dt;sum+=cpuMS;++count;
        if(dt>.020)++misses;
        if(elapsed<1.)return;
        prep=sum/count;gpu=gpuMS;late=misses;frames=count;
        elapsed=sum=0;count=misses=0;
    }
};

class Controller {
    Quality current{};
    double elapsed=0,work=0,spare=0,settle=0;
    int frames=0,late=0,busy=0;
    void clear(){elapsed=work=0;frames=late=busy=0;}
public:
    Quality quality()const{return current;}
    void reset(bool enabled,int fps=60){
        current={enabled,0,fps==30?30:60,enabled?current.range:1.f};
        suspend();
    }
    void suspend(){clear();spare=0;settle=.2;}
    // Measure real presentation cadence, never the time-scaled flight
    // clock. CPU and GPU overlap, so use the busier of the two.
    void sample(double dt,double cpuMS,double gpuMS){
        if(!(dt>0 && dt<.5)){suspend();return;}
        // Interpolate visibility independently from the discrete LOD levels.
        // A stationary frame-rate target never sets the display refresh rate.
        float wanted=current.automatic?1.f-.092f*current.level:1.f;
        float rate=current.automatic?.13f:.36f;
        current.range+=std::clamp(wanted-current.range,-rate*float(dt),rate*float(dt));
        if(!current.automatic)return;
        if(settle>0){settle-=dt;return;}
        double relative=double(current.target)/60.;
        double cost=std::max(cpuMS,gpuMS)*relative;
        elapsed+=std::min(dt,.066/relative);
        work+=std::min(cost,50.);
        ++frames;
        late+=dt*relative>.0176;
        busy+=cost>15.5;
        if(elapsed<.5)return;
        const double meanMS=1000*elapsed*relative/frames,load=work/frames;
        int next=current.level;
        if((meanMS>17.6 && late>=2) ||
           (load>15.5 && busy*2>=frames)){
            next=std::min(lastLevel,next+(meanMS>28||load>26?2:1));
            spare=0;
        }else if(meanMS<17.15 && load<12.4 && late<=1){
            spare+=elapsed;
            if(spare>=4 && next>0)--next;
        }else spare=0;
        clear();
        if(next!=current.level){current.level=next;suspend();}
    }
};
}
