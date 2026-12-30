#include "ReachViews.hpp"
#include "FieldSurface.hpp"
#include <cstdio>
#include <chrono>
#include <fstream>
#include <sstream>
#include "XCFlyover.hpp"
int main(int argc,char**argv){
    if(argc!=4){fprintf(stderr,"XCViews RESOURCES SHOTS OUTPUT\n");return 2;}
    auto epoch=std::chrono::steady_clock::now();
    auto s=std::make_unique<Scene>();
    if(!s->load(argv[1])){std::fprintf(stderr,"Scene load failed\n");return 1;}
    std::fprintf(stderr,"Loaded in %.2fs\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-epoch).count());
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
        for(int k=0;k<4;k++)probe.step(*s,a);
        const auto tile=s->district.find(x,y);
        if((xc::contains(x,y)&&!tile)||s->district.faults){std::fprintf(stderr,"Missing page %s\n",name.c_str());return 6;}
        if(tile)std::fprintf(stderr,"%s elevation %.1f local %.1f id %d field %d faults %d\n",name.c_str(),ground,tile->height(x,y,s->land),tile->id,int(fieldroll::classify(*tile,x,y)),s->district.faults);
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
        renderCPU(*s,image);
        std::ofstream out(std::string(argv[3])+"/"+name+".ppm",std::ios::binary);
        out<<"P6\n"<<image.w<<" "<<image.h<<"\n255\n";
        for(auto p:image.pixels)out.write(reinterpret_cast<char*>(&p),3);
        if(!out)return 7;
    }
    return 0;
}
