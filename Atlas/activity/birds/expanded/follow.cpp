// Replay a chosen specimen or its companions in the exact regional
// scheduler. Output a world-space track for a moving inspection camera.
#include "BirdActivity.hpp"
#include "BirdExhibit.hpp"
#include <cstdio>
#include <cmath>
#include <sstream>
#include <fstream>
#include <iomanip>
int main(int argc,char**argv){
    if(argc!=4)return 3;
    activity::Birds birds;
    if(!birds.load(argv[1]))return 4;
    auto s=std::make_unique<Scene>();
    if(!s->land.load(std::string(argv[1])+"/Downs.bin"))return 5;
    std::ifstream spec(argv[2]);
    std::ofstream out(argv[3]);
    out<<std::setprecision(14)<<"take,frame,t,ordinal,seed,kind,span,east,north,height,ve,vn,vz,phase,bank,effort,fade\n";
    std::string name;
    double x,y,t0,fps;
    uint32_t id;
    int day,count;
    while(spec>>name>>day>>id>>x>>y>>t0>>fps>>count){
        Weather w{};
        w.day=soaring::Legacy;
        w.ordinal=day;
        w.from=.42;
        w.speed=6.5;
        w.seed=17;
        int frames=0;
        for(int i=0;i<count;i++){
            double t=t0+i/fps;
            birds.nearby(x,y,3200.,w,t,true,[&](const activity::Birds::Group& g){
                birds.participants(s->land,g,[&](const auto& a){
                    if(a.seed!=id)return;
                    ++frames;
                    out<<name<<','<<i<<','<<t<<','<<day<<','<<a.seed<<','<<int(a.role)<<','<<a.scale<<','
                       <<a.point.x<<','<<a.point.y<<','<<a.point.z<<','<<a.velocity.x<<','<<a.velocity.y<<','<<a.velocity.z
                       <<','<<a.phase<<','<<a.bank<<','<<a.effort<<','<<g.fade<<'\n';
                });
            });
        }
        fprintf(stderr,"%s · %d / %d\n",name.c_str(),frames,count);
    }
    return out?0:6;
}
