#define XC_CAPTURE 1
#include "Display.mm"
#include "ReachViews.hpp"
#include "FieldSurface.hpp"
#include <cstdio>
#include <chrono>
#include <fstream>
#include <sstream>
#include "XCFlyover.hpp"
#include "XCInspection.hpp"
#include "Panel.h"
#include "NavComputer.hpp"
#include "AtlasHorizon.hpp"
int main(int argc,char**argv){ @autoreleasepool {
    if(argc!=4){fprintf(stderr,"XCViews RESOURCES SHOTS OUTPUT\n");return 2;}
    auto epoch=std::chrono::steady_clock::now();
    auto s=std::make_unique<Scene>();
    if(!s->load(argv[1],false)){std::fprintf(stderr,"Scene load failed\n");return 1;}
    std::fprintf(stderr,"Loaded in %.2fs\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-epoch).count());
    [NSApplication sharedApplication];
    xcFixture=[NSString stringWithUTF8String:argv[1]];
    auto gpu=MTLCreateSystemDefaultDevice();
    FlightMetal* view=[[FlightMetal alloc]initWithFrame:NSMakeRect(0,0,1280,720) device:gpu];
    if(!gpu||![view setup:*s])return 3;
    s->parkSoftware();
    std::ifstream shots(argv[2]);
    if(!shots)return 10;
    std::string row;
    while(std::getline(shots,row)){
        if(row.empty()||row[0]=='#')continue;
        XCProbe probe;if(!probe.read(row))return 9;
        auto& name=probe.name;int width=probe.width;
        float e=probe.e,n=probe.n,alt=probe.alt,yaw=probe.yaw,tilt=probe.tilt,fov=probe.fov;
        float x=e-502000,y=n-108000;
        if(!s->land.within(x,y))return 5;
        float ground=s->land.height(x,y);
        probe.start(*s,ground);
        estuary::Shot a{name.c_str(),name.c_str(),x,y,ground+alt,0,0,yaw,0,tilt,fov};
        Image image;image.w=width;image.h=width*9/16;
        int tour=-1;
        if(probe.mode=='T'){
            for(int j=0;j<xcinspection::count;j++)if(name==xcinspection::series[j].key)tour=j;
            if(tour<0)return 15;
        }
        auto update=[&](double time){
            if(tour>=0)xcinspection::observe(*s,tour,time,s->rig.aspect);
            else probe.step(*s,a);
        };
        for(int k=0;k<4;k++)update(k==0?0:k==1?5.98:3.);
        if(tour>=0 && (std::abs(s->cam.eye.x-x)>.1||std::abs(s->cam.eye.y-y)>.1||
             std::abs(s->cam.eye.z-ground-alt)>.15||s->cockpit))return 17;
        const auto tile=s->district.find(x,y);
        if((gb::detailed(x,y)&&!tile)||s->district.faults){std::fprintf(stderr,"Missing page %s\n",name.c_str());return 6;}
        if(tile)std::fprintf(stderr,"%s elevation %.1f local %.1f id %d field %d native %d pitch %.1f faults %d\n",name.c_str(),ground,tile->height(x,y,s->land),tile->id,int(fieldroll::classify(*tile,x,y)),bool(tile->native),tile->relief.step,s->district.faults);
        else{
            bool drawn=false;
            for(int k=0;k<gb::reliefCount;++k){
                const auto& p=s->national.cells[k];
                if(p.layer.draw&&x>=p.x&&x<p.x+6000&&y>=p.y&&y<p.y+6000)drawn=true;
            }
            s->photos.update(x,y,true);
            int i=std::floor((x-xc::west)/xc::step),j=std::floor((y-xc::south)/xc::step);
            if(!drawn||(s->photos.mapped(i,j)&&!s->photos.find(i,j)))return 19;
            std::fprintf(stderr,"%s elevation %.1f Britain surface %d faults %d\n",name.c_str(),ground,int(s->land.surface(x,y)),s->district.faults);
        }
        s->photos.update(x,y,true);
        instrument::Controls instruments;
        auto before=s->district.seq;
        int cycles=probe.session?95:6;
        for(int i=0;i<cycles;i++)@autoreleasepool{
            [view readAhead:*s];
            update(3.);
            if(probe.session&&(!(i%4)||i==cycles-1))
                updateDials(s->dials,probe.session->f,&s->land,probe.session.get(),&instruments,&s->contacts);
            [view capture:*s size:CGSizeMake(image.w,image.h)];
        }
        if(probe.mode=='H'&&!checkHorizon(view,*s,probe,a,image))return 21;
        if(s->district.faults)return 12;
        if(probe.session){
            auto& f=probe.session->f;
            fprintf(stderr,"   Session %.2fs %.1fm displacement, %d layers, %u faults\n",f.time,
                std::hypot(f.x-x,f.y-y),int(s->district.seq-before),unsigned(s->district.faults));
            if(f.time<3.||std::hypot(f.x-x,f.y-y)<20.)return 13;
        }
        image.pixels.resize(image.w*image.h);
        [xcResult getBytes:image.pixels.data() bytesPerRow:image.w*4
            fromRegion:MTLRegionMake2D(0,0,image.w,image.h) mipmapLevel:0];
        for(auto& p:image.pixels)p=(p&0xff00)|((p>>16)&255)|((p&255)<<16);
        std::ofstream out(std::string(argv[3])+"/"+name+".ppm",std::ios::binary);
        out<<"P6\n"<<image.w<<" "<<image.h<<"\n255\n";
        for(auto p:image.pixels)out.write(reinterpret_cast<char*>(&p),3);
        if(!out)return 7;
    }
    }return 0;
}
