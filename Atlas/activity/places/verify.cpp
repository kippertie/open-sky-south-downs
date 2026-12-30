#include "PlacesActivity.hpp"
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace activity;
using namespace activity::places;

void expect(bool good,const char* reason){
    if(!good)throw std::runtime_error(reason);
}
void aim(Scene& s,V eye,V target,float lens){
    V front=(target-eye).unit(),right=front.cross(vertical).unit(),up=right.cross(front).unit();
    s.cam.eye=position(eye);s.cam.front=position(front);s.cam.right=position(right);
    s.cam.up=position(up);s.cam.tanH=lens;
    s.rig.aspect=16./9.;
}
struct Counts {size_t vertices;int puffs;};
Counts frame(const Places& activity,Scene& s,double seconds){
    s.moving.clear();
    s.hints.count=0;
    s.airTime=seconds;
    s.cam.sun=soaring::sunlight(s.atmosphere.ordinal,s.atmosphere.epoch+seconds);
    activity.draw(s,seconds);
    expect(s.moving.size()%3==0,"triangle list shape");
    expect(s.hints.count<=plumes::Field::capacity,"plume capacity");
    for(auto& v:s.moving)
        expect(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z+v.c.x+v.c.y+v.c.z),
               "finite mesh and normal");
    for(int i=0;i<s.hints.count;++i){
        const auto& p=s.hints.p[i];
        expect(std::isfinite(p.x+p.y+p.z+p.r+p.red+p.green+p.blue+p.opacity+p.phase+p.stretch),
               "finite puffs");
        expect(p.r>0&&p.z>p.r&&p.opacity>0&&p.opacity<=1.,"valid puff footprint");
        expect(!i||s.hints.p[i-1].z>=p.z,"depth order");
    }
    return {s.moving.size(),s.hints.count};
}
int main(int argc,char** argv){
    try{
        expect(argc>=3,"verify BASE_RESOURCES ACTIVITY_RESOURCE_ROOT");
        Places a;
        expect(a.load(argv[2]),"mapped activity resource");
        QuarryProps dressing;
        expect(dressing.load(argv[2]),"quarry geometry resource");
        Scene s;
        expect(s.land.load(std::string(argv[1])+"/Downs.bin")&&s.land.region&&s.land.region->country,
               "countrywide terrain");
        if(argc>=12){
            const double e=std::stod(argv[3]),n=std::stod(argv[4]),dx=std::stod(argv[5]),dy=std::stod(argv[6]);
            const double agl=std::stod(argv[7]),aimAgl=std::stod(argv[8]),hour=std::stod(argv[9]);
            const double h=s.land.height(e,n);
            s.atmosphere.ordinal=std::stoi(argv[10]);s.atmosphere.speed=5.7;s.atmosphere.from=3.95;
            s.atmosphere.moisture=.0006;
            s.atmosphere.epoch=(hour-12.)*3600.;
            const V target{e,n,h+aimAgl};
            const V eye{e+dx,n+dy,s.land.height(e+dx,n+dy)+agl};
            aim(s,eye,target,std::stof(argv[11]));
            const auto start=std::chrono::steady_clock::now();
            const Counts first=frame(a,s,0.);
            const Mesh old=s.moving;auto p=s.hints;
            const Counts second=frame(a,s,12.42);
            const bool different=old.size()!=s.moving.size()||
                std::memcmp(old.data(),s.moving.data(),std::min(old.size(),s.moving.size())*sizeof(Vertex))!=0||
                p.count!=s.hints.count||std::memcmp(p.p,s.hints.p,std::min(p.count,s.hints.count)*sizeof(plumes::Puff))!=0;
            auto seek=frame(a,s,0.);
            expect(seek.vertices==first.vertices&&seek.puffs==first.puffs&&
                   (!seek.vertices||std::memcmp(old.data(),s.moving.data(),seek.vertices*sizeof(Vertex))==0)&&
                   std::memcmp(p.p,s.hints.p,seek.puffs*sizeof(plumes::Puff))==0,"replay must seek exactly");
            std::printf("target %.1f %.1f %.1f eye %.1f %.1f %.1f vertices %zu %zu puffs %d %d time-varying %d prepared+checks %.1f ms\n",
                target.x,target.y,target.z,eye.x,eye.y,eye.z,
                first.vertices,second.vertices,first.puffs,second.puffs,int(different),
                std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
            return 0;
        }
        auto camera=[&](double x,double y,double z){
            double h=s.land.height(x,y);
            aim(s,{x+75,y-127,h+84.},{x,y,h+z},.58f);
        };
        s.atmosphere.ordinal=136; s.atmosphere.epoch=6660.;
        s.atmosphere.speed=4.3;s.atmosphere.moisture=.0004;
        camera(8600.68,8786.80,1.);
        auto cricket=frame(a,s,0.);
        expect(cricket.vertices>=11000,"cricket figures and pitch furniture");
        s.atmosphere.ordinal=136;s.atmosphere.epoch=-35210.;
        const auto dark=frame(a,s,0.);
        expect(dark.vertices<cricket.vertices,"outdoor events close at night");
        s.atmosphere.ordinal=159;s.atmosphere.epoch=-2200.;
        camera(-86886.16,273372.61,1.5);
        const auto quarry=frame(a,s,0.);
        expect(quarry.vertices>8500,"quarry equipment and site dressing");
        expect(std::any_of(s.moving.begin(),s.moving.end(),[](const auto& v){return v.kind==mineralTag;}),
               "quarry geology material");
        Image surface;
        Vec3 bounds{};
        expect(a.quarryMask(-86886.16,273372.61,surface,bounds)&&surface.w==960&&surface.h==960&&bounds.z==4800.,
               "quarry material window");
        const auto pixel=[&](float x,float y){
            const int i=int((x-bounds.x)*.2f),j=int((y-bounds.y)*.2f);
            return surface.pixels[j*960+i];
        };
        const uint32_t worked=pixel(-86886.16f,273372.61f);
        expect((worked&255u)>180u&&((worked>>8)&255u)==32u,"pale limestone work floor");
        const auto revision=surface.revision;
        expect(a.quarryMask(-86886.16,273372.61,surface,bounds)&&surface.revision==revision,
               "quarry texture remains resident across the same local block");
        expect(!a.quarryMask(-428000.,-103000.,surface,bounds)&&bounds.z==0.f,"no quarry texture offshore");
        auto shape=s.moving;
        frame(a,s,1.4);
        expect(shape.size()!=s.moving.size()||std::memcmp(shape.data(),s.moving.data(),shape.size()*sizeof(Vertex))!=0,
               "quarry equipment moves");
        s.atmosphere.ordinal=102;s.atmosphere.epoch=2700.;
        camera(42484,-5725,65.);
        const auto newhaven=frame(a,s,0.);
        expect(newhaven.vertices>=600&&newhaven.puffs>=6,"Newhaven chimney and vapour");
        auto p=s.hints;
        s.atmosphere.from+=pi*.6;
        frame(a,s,0.);
        expect(p.count!=s.hints.count||std::memcmp(p.p,s.hints.p,std::min(p.count,s.hints.count)*sizeof(plumes::Puff))!=0,
               "vapour bends with weather");
        const double dx=-35500.,dy=319120.;
        const auto z=s.land.height(dx,dy),eye=s.land.height(dx+620.,dy-900.);
        aim(s,{dx+620.,dy-900.,eye+240.},{dx,dy,z+116.},.75);
        const auto drax=frame(a,s,0.);
        expect(drax.vertices>=1000&&drax.puffs>=7,"Drax cooling tower shells and vapour");
        std::printf("Cricket mesh %zu, quarry mesh %zu, Newhaven %d puffs, Drax %d puffs with %zu vertices\n",
            cricket.vertices,quarry.vertices,newhaven.puffs,drax.puffs,drax.vertices);
        return 0;
    }catch(const std::exception& e){
        std::fprintf(stderr,"Places verification: %s\n",e.what());
        return 1;
    }
}
