// Find the scheduled fixture, active clock and frame for an inspection by
// measured pitch seed. Uses the same event and surface queries as a flight.
#include "PlacesActivity.hpp"
#include <cstdio>
#include <iostream>
#include <string>
using namespace activity::places;

int main(int argc,char** argv){
    if(argc!=2)return 1;
    auto s=std::make_unique<Scene>();
    if(!s->land.load(std::string(argv[1])+"/Downs.bin"))return 1;
    std::ifstream stream(std::string(argv[1])+"/Activity/Places.bin",std::ios::binary);
    char sig[8];uint32_t n,path;
    if(!stream.read(sig,8)||std::memcmp(sig,"OSPLACE1",8)||!stream.read(reinterpret_cast<char*>(&n),4)||
       !stream.read(reinterpret_cast<char*>(&path),4)||n>200000)return 2;
    std::vector<Site> sites(n);
    if(!stream.read(reinterpret_cast<char*>(sites.data()),n*sizeof(Site)))return 2;
    std::string key;
    double phase,x,y,targetZ,bearing,reach,height,fov;
    uint32_t seed;
    while(std::cin>>key>>seed>>phase>>x>>y>>targetZ>>bearing>>reach>>height>>fov){
        auto v=std::find_if(sites.begin(),sites.end(),[&](const auto& r){return r.seed==seed;});
        if(v==sites.end()||!sport(v->kind))return 3;
        const Site& r=*v;
        const Pitch pitch(r);
        double span=r.kind==Cricket?40.:r.kind==Football?66.:r.kind==Tennis?17.4:r.kind==Bowls?200.:58.;
        double offset=unit(seed+783u)*182.7;
        Weather w{};w.speed=4.85;w.from=4.31;w.moisture=-.00031;
        double y0=s->land.height(r.x,r.y);
        double seconds=0.;
        int day=0;
        for(int d=122;d<=264&&!day;++d){
            w.ordinal=d;
            for(int k=0;k<=21;++k){
                double tic=7200.+900.*(k%2?1:-1)*((k+1)/2);
                seconds=std::round((tic+offset)/span)*span+phase-offset;
                auto rain=w.rainAt(s->land,r.x,r.y,y0+1.,seconds);
                auto e=event(r,Clock{w,seconds},rain,w.speed);
                if(!e.playing||(!e.match&&r.kind!=Tennis))continue;
                day=d;break;
            }
        }
        if(!day){std::fprintf(stderr,"Unavailable %s\n",key.c_str());continue;}
        V at=pitch.point(x,y,targetZ);
        auto aim=onGround(*s,at,0.);
        double yaw=r.bearing+bearing*pi/180.;
        auto eye=aim-horizontal(yaw)*reach+vertical*height;
        std::fprintf(stderr,"%s ground %.2f pitch %.2f x %.2f flags %d orient %.2f\n",
                key.c_str(),aim.z-targetZ,r.width,r.length,r.flags,r.bearing*180/pi);
        std::printf("%s %.3f %.3f %.3f %.5f %.5f %.3f 1440 %d 12 J %.6f %.3f %.4f %.4f %.4f\n",key.c_str(),
                eye.x+502000,eye.y+108000,height,yaw*180/pi,-std::atan2(height,reach)*180/pi,fov,day,seconds,eye.z,at.x,at.y,height+targetZ);
    }
}
