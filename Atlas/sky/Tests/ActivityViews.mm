// Offline proof camera. Optional absolute eye height and the actual
// elapsed flight time make moving actors reproducible to the frame.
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
#include "ReachBuild.hpp"
#include "CountyTraffic.hpp"
#include "HerdActivity.hpp"
#include "PlacesGeometry.hpp"
struct FlockStudy{
    static int write(const Scene& s,const char* target){
        // Core vetoes are from the finished South Downs field treatment,
        // after the hand-placed flock clearances and annual crop masks.
        std::vector<uint8_t> safe(4800*1800);
        for(int y=0;y<1800;y++)for(int x=0;x<4800;x++){
            double e=x*5.+2.5,n=y*5.+2.5;
            if(grazing::Farm::home(s,{e,n,0.},{}))safe[y*4800+x]=1;
        }
        for(auto p:s.life.grazing){
            int x0=int(p.x/5),y0=int(p.y/5);
            for(int y=std::max(0,y0-9);y<=std::min(1799,y0+9);y++)
                for(int x=std::max(0,x0-9);x<=std::min(4799,x0+9);x++){
                    double dx=p.x-(x*5.+2.5),dy=p.y-(y*5.+2.5);
                    if(dx*dx+dy*dy<43.*43.)safe[y*4800+x]=0;
                }
        }
        std::ofstream f(target,std::ios::binary);
        f.write((const char*)safe.data(),safe.size());f.close();
        fprintf(stderr,"Core grazing clearance %zu / %zu pixels\n",size_t(std::count(safe.begin(),safe.end(),1)),safe.size());
        return f?0:2;
    }
};
int main(int argc,char**argv){ @autoreleasepool {
    if(argc!=4){fprintf(stderr,"XCViews RESOURCES SHOTS OUTPUT\n");return 2;}
    auto epoch=std::chrono::steady_clock::now();
    auto s=std::make_unique<Scene>();
    if(!s->load(argv[1],false)){std::fprintf(stderr,"Scene load failed\n");return 1;}
    std::fprintf(stderr,"Loaded in %.2fs\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-epoch).count());
    if(std::string(argv[2])=="--farmcore")return FlockStudy::write(*s,argv[3]);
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
        double seconds=32.,worldHeight=-9999.;
        std::istringstream opts(row);std::string word;
        for(int k=0;k<11;k++)opts>>word;
        if(opts>>seconds){if(opts>>worldHeight&&worldHeight>-1500.)alt=worldHeight-ground;}
        probe.start(*s,ground);
        if(probe.mode=='A'){probe.w.from=270.*ship::rad;probe.w.speed=8.5;}
        if(probe.mode=='E'||probe.mode=='W'){
            probe.w=Weather{};probe.w.ordinal=probe.day;
            probe.w.from=(probe.mode=='E'?90.:270.)*ship::rad;probe.w.speed=7.;
        }
        if(probe.mode=='J'){
            probe.w=Weather{};probe.w.ordinal=probe.day;probe.w.speed=4.85;probe.w.from=4.31;probe.w.moisture=-.00031;
        }
        if(probe.mode=='B'||probe.mode=='L'){
            probe.w=Weather{};probe.w.ordinal=probe.day;probe.w.speed=6.5;
            if(probe.mode=='L'){probe.w.speed=3.6;probe.w.thermal=3.2;}
        }
        estuary::Shot a{name.c_str(),name.c_str(),x,y,ground+alt,0,0,yaw,0,tilt,fov};
        Image image;image.w=width;image.h=width*9/16;
        int tour=-1;
        if(probe.mode=='T'){
            for(int j=0;j<xcinspection::count;j++)if(name==xcinspection::series[j].key)tour=j;
            if(tour<0)return 15;
        }
        auto update=[&](double time){
            if(tour>=0)xcinspection::observe(*s,tour,time,s->rig.aspect);
            else if(probe.session||!probe.day)probe.step(*s,a);
            else{
                double angle=probe.yaw*ship::rad,pitch=probe.tilt*ship::rad;
                ViewCam v;
                v.front={float(sin(angle)*cos(pitch)),float(cos(angle)*cos(pitch)),float(sin(pitch))};
                v.right={float(cos(angle)),float(-sin(angle)),0};
                v.up={float(-sin(angle)*sin(pitch)),float(-cos(angle)*sin(pitch)),float(cos(pitch))};
                v.eye={a.x,a.y,a.level};v.tanH=tan(probe.fov*ship::rad*.5);
                s->observe(v,s->rig.aspect,probe.w,seconds,false,probe.mode=='C');
            }
        };
        for(int k=0;k<4;k++)update(k==0?0:k==1?5.98:3.);
        if(tour>=0 && (std::abs(s->cam.eye.x-x)>.1||std::abs(s->cam.eye.y-y)>.1||
             std::abs(s->cam.eye.z-ground-alt)>.15||s->cockpit))return 17;
        if(probe.mode=='J'){
            // A surveyed pitch can differ from the national height sample
            // by several metres. Wait for the detailed surface before aiming.
            double tx,ty,h;
            if(opts>>tx>>ty>>h){
                a.level=activity::places::floor(*s,tx,ty)+h;
                update(0.);
                std::fprintf(stderr,"Pitch %s aim %.2f %.2f relief %.2f\n",name.c_str(),tx,ty,a.level-h);
            }
        }
        if(probe.mode=='G'){
            // Normal camera position with a subject-relative absolute eye
            // height, just as for the on-road inspection cameras.
            double ex,ny,offset=0.;
            if(!(opts>>ex>>ny>>offset)||!s->pastures)return 24;
            ex-=502000.;ny-=108000.;
            auto tile=s->district.find(ex,ny);if(!tile)return 25;
            double z=fieldroll::floorAt(*tile,ex,ny,s->land);
            a.level=z+offset;
            update(0.);
            Mesh scratch;
            auto stats=s->pastures->draw(*s,scratch,seconds,{});
            fprintf(stderr,"Grazing %s seen=%u/%u blocked=%u sheep=%u beef=%u dairy=%u horse=%u deer=%u goat=%u young=%u triangles=%u height=%.2f detail=%u,%u,%u,%u,%u,%u\n",
                name.c_str(),stats.drawn,stats.considered,stats.blocked,stats.families[0],stats.families[1],
                stats.families[2],stats.families[3],stats.families[4],stats.families[5],stats.young,
                stats.triangles,z,stats.levels[0],stats.levels[1],stats.levels[2],stats.levels[3],stats.levels[4],stats.levels[5]);
        }
        if(probe.mode=='R'){
            // Aim from a measured deck height and verify the actor survived
            // geometry, roof, crossing and road-mask checks at this instant.
            struct Focus{uint32_t route=0,id=0;int part=0;Axis p{};double visible=0.;};
            Focus target;
            double raise=0;
            if(!(opts>>target.route>>target.id>>target.part>>raise)||!s->network)return 23;
            Mesh check;
            auto stats=s->network->draw(check,s->land,s->district,s->traffic,s->cam.eye,s->cam.front,
                seconds+probe.w.epoch,s->cam.sun,s.get(),true,
                [](void* context,const county::Network::Route& r,uint32_t id,int j,int count,const county::flow::Actor& detail,
                   Axis p,Axis h,double d,double alpha){
                      auto& target=*static_cast<Focus*>(context);
                      if(r.key==target.route&&id==target.id&&target.part==j){target.p=p;target.visible=alpha;}
                },&target);
            if(target.visible>0.){
                a.level=target.p.z+raise;
                update(0.);
            }
            fprintf(stderr,"Target %s visible=%.2f height=%.2f at %.2f %.2f count=%d rail=%d people=%d lost=%d/%d/%d/%d submitted=%zu\n",
                    name.c_str(),target.visible,target.p.z,target.p.x,target.p.y,stats.road,stats.trains,stats.people,
                    stats.island,stats.objects,stats.unaligned,stats.cull,check.size()/3);
        }
        std::fprintf(stderr,"Minerals %s %.0f %.0f %.0f revision %u\n",name.c_str(),s->quarryBounds.x,s->quarryBounds.y,s->quarryBounds.z,s->quarry.revision);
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
        fprintf(stderr,"Frame %s eye %.2f %.2f %.2f actor %zu scene %zu active %u\n",name.c_str(),s->cam.eye.x,s->cam.eye.y,s->cam.eye.z,(s->actorEnd-s->actorBegin)/3,s->moving.size()/3,unsigned(s->trafficSky.count));
    }
    }return 0;
}
