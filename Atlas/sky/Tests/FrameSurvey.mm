// Real simulator, offscreen colour target. Warm up each location, then
// measure camera travel at 30 Hz. No readback and no video encoder.
#define XC_CAPTURE 1
#include "Display.mm"
#include "ReachViews.hpp"
#include "FieldSurface.hpp"
#include "XCFlyover.hpp"
#include <chrono>
#include <fstream>
#include <sstream>
#include <iostream>
#include <iomanip>
using Clock=std::chrono::steady_clock;
static double ms(Clock::time_point a,Clock::time_point b){
    return std::chrono::duration<double,std::milli>(b-a).count();
}
int main(int argc,char** argv){@autoreleasepool{
    if(argc!=4)return 2;
    auto scene=std::make_unique<Scene>();
    if(!scene->load(argv[1],false))return 3;
    [NSApplication sharedApplication];
    xcFixture=[NSString stringWithUTF8String:argv[1]];
    auto gpu=MTLCreateSystemDefaultDevice();
    if(!gpu)return 4;
    FlightMetal *view=[[FlightMetal alloc]initWithFrame:NSMakeRect(0,0,1280,720) device:gpu];
    if(![view setup:*scene])return 5;
    scene->parkSoftware();
    std::ifstream positions(argv[2]);
    std::ofstream data(argv[3]);
    if(!positions||!data)return 6;
    data<<"name,frame,eye,agl,width,range,district_tri,actor_tri,moving_tri,setup_ms,gpu_ms,wall_ms,change\n"
        <<std::fixed<<std::setprecision(4);
    std::string row;
    while(std::getline(positions,row)){
        if(row.empty()||row[0]=='#')continue;
        XCProbe p;
        if(!p.read(row))return 7;
        std::istringstream in(row);std::string word;
        for(int i=0;i<11;i++)in>>word;
        double elapsed,travel;
        int nframes;
        if(!(in>>elapsed>>nframes>>travel))return 8;
        double x=p.e-502000.,y=p.n-108000.,z=scene->land.height(x,y);
        p.start(*scene,z);
        auto start=Clock::now();
        // Use the normal flight settings. Keep the pixel dimensions and
        // range fixed so the adaptive controller cannot hide the cost.
        for(int j=-22;j<nframes;++j)@autoreleasepool{
            double t=std::max(0,j)/30.;
            double a=p.yaw*ship::rad,b=p.tilt*ship::rad;
            ViewCam v;
            v.front={float(sin(a)*cos(b)),float(cos(a)*cos(b)),float(sin(b))};
            v.right={float(cos(a)),float(-sin(a)),0};
            v.up={float(-sin(a)*sin(b)),float(-cos(a)*sin(b)),float(cos(b))};
            v.eye={float(x+travel*t*sin(a)),float(y+travel*t*cos(a)),float(z+p.alt)};
            v.tanH=tan(p.fov*.5*ship::rad);
            auto serial=scene->district.seq;
            auto tick=Clock::now();
            [view readAhead:*scene];
            scene->observe(v,scene->rig.aspect,p.w,elapsed+t,false,p.mode=='C');
            if(j==-22)scene->photos.update(v.eye.x,v.eye.y,true);
            if(scene->district.faults)return 9;
            if(j< -13)continue;
            auto before=Clock::now();
            [view capture:*scene size:CGSizeMake(p.width,p.width*9/16)];
            auto after=Clock::now();
            if(j<0)continue;
            auto eye=scene->cam.eye;
            double height=eye.z-scene->land.height(eye.x,eye.y);
            if(!std::isfinite(height)||height<1.1||xcGpuMS<=0.)return 10;
            data<<p.name<<','<<j<<','<<eye.z<<','<<height<<','<<p.width<<','<<scene->quality.range<<','
                <<xcLocalVertices/3<<','<<(scene->actorEnd-scene->actorBegin)/3<<','<<scene->moving.size()/3<<','
                <<ms(tick,before)<<','<<xcGpuMS<<','<<ms(tick,after)<<','<<scene->district.seq-serial<<'\n';
        }
        data.flush();
        fprintf(stderr,"%s %d frames %.2fs with loads\n",p.name.c_str(),nframes,ms(start,Clock::now())*.001);
    }
    return 0;
}}
