#include "../src/AdaptiveDetail.hpp"
#include "../src/TraceRaster.hpp"
#include <cassert>
#include <cstdio>

int main(){
    graphics::Timing meter;
    for(int i=0;i<59;++i)meter.add(.0167,4.,7.);
    meter.add(.033,4.,7.);
    assert(meter.frames==60 && meter.late==1 && meter.prep==4 && meter.gpu==7);
    meter.add(.7,1.,1.);
    assert(!meter.frames);
    graphics::Controller c;
    assert(!c.quality().automatic);
    auto run=[&](int frames,double hz,double cpu,double gpu){
        for(int i=0;i<frames;++i)c.sample(1./hz,cpu,gpu);
        return c.quality().level;
    };
    assert(run(300,25,36,25)==0); // fixed quality
    c.reset(true);
    assert(run(120,60,12,12)==0); // overlapped CPU and GPU work
    c.sample(.12,100,10);
    assert(run(120,60,9,8)==0); // one stall
    c.sample(1,10,10);
    assert(run(30,60,8,21)==0);
    assert(run(24,60,8,21)==1); // GPU pressure even before missed frames
    assert(run(150,60,7,7)==1); // resist oscillation
    assert(run(180,60,7,7)==0);
    assert(run(30,30,8,8)==2); // missed presentation deadlines
    assert(run(120,30,8,8)==graphics::lastLevel);
    assert(run(2000,60,9,9)==0);
    assert(run(60,60,18,0)==1); // no GPU timing
    c.reset(true);
    assert(run(13,5,150,0)>0); // slow fallback
    c.reset(true);
    for(int i=0;i<50;i++){
        c.suspend();
        assert(run(10,30,24,30)==0);
    }
    c.reset(false);
    assert(!c.quality().automatic && c.quality().settings().scale==1);
    for(int i=1;i<=graphics::lastLevel;++i){
        const auto& a=graphics::levels[i-1];const auto& b=graphics::levels[i];
        assert(a.scale>=b.scale && a.terrain>b.terrain && a.clouds>b.clouds);
        assert(a.shadow>b.shadow && a.softwareClouds>b.softwareClouds);
    }
    // Metal adjusts on presented intervals, even when buffers overlap.
    graphics::Delivery shown;
    shown.presented(10.);shown.presented(0);shown.presented(10.05);
    assert(shown.count==1&&std::abs(shown.period[0]-.05)<1.e-6);
    c.reset(true,30);
    for(int i=0;i<150;i++)c.delivered(1./30,55.);
    assert(c.quality().level==0&&c.quality().range==1.f);
    for(int i=0;i<100;i++){
        float prev=c.quality().range;
        c.delivered(.05,8.);
        assert(std::abs(prev-c.quality().range)<.009f);
    }
    assert(c.quality().level==graphics::lastLevel&&std::abs(c.quality().range-.54f)<1.e-5f);
    for(int i=0;i<1050;i++)c.delivered(1./30,12.);
    assert(c.quality().level==0&&c.quality().range==1.f);
    c.reset(false);
    for(int i=0;i<120;i++)c.delivered(.05,60.);
    assert(c.quality().level==0&&c.quality().range==1.f);
    flighttrace::Raster r;
    r.reset(9,9);
    r.line(-10,7.5,30,7.5,.75,1.5,0xff0000);
    r.line(4.5,-2,4.5,12,.75,1.5,0x0000ff);
    r.finish();
    assert(r.rgba[9+4]==0xff0000ff && r.rgba[8*9+4]==0xffff0000);
    assert(!r.rgba[8*9]); // lower left untouched
    r.reset(9,9);
    r.line(-20,-20,-10,-10,1,2,0x00ff00);
    r.finish();
    for(auto p:r.rgba)assert(p==0);
    r.reset(231,191);
    for(int i=0;i<14400;++i){
        auto point=[](int i){return .035f*i;};
        float t=point(i),u=point(i+1);
        r.line(114+86*std::cos(t),95+85*std::sin(t),114+86*std::cos(u),95+85*std::sin(u),1.8f,3.f,i*255u,.75f);
    }
    auto serial=r;
    serial.renderRows(0,serial.height);
    r.finish();
    assert(r.rgba==serial.rgba);
    puts("Adaptive cadence, recovery, renderer fallback, trace orientation and crossing order passed.");
}
