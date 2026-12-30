#include "ReachBuild.hpp"
#include "FieldSurface.hpp"
#include <cstdio>
int main(int argc,char** argv){
    if(argc!=2)return 1;
    std::string root=argv[1];
    Land land;
    reach::Region region;
    if(!land.load(root+"/Downs.bin")||!region.load(root))return 2;
    constexpr int edge=421,w=-34945,s=35015;
    std::vector<float> heights(edge*edge,-1000.f);
    std::vector<float> surface(edge*edge,-1.f);
    for(int u=(w-reach::west)/600;u<=(w+edge-reach::west)/600;++u)
    for(int v=(s-reach::south)/600;v<=(s+edge-reach::south)/600;++v){
        reach::Page t;
        if(!t.load(region,u+v*reach::columns))return 3;
        for(int y=std::max(t.y,s);y<std::min(s+edge,t.y+600);++y)
        for(int x=std::max(t.x,w);x<std::min(w+edge,t.x+600);++x){
            heights[(y-s)*edge+x-w]=fieldroll::floorAt(t,x,y,land);
            surface[(y-s)*edge+x-w]=((t.at(x,y)>>8)&255);
        }
    }
    for(auto p:{&heights,&surface})
        if(fwrite(p->data(),sizeof(float),p->size(),stdout)!=p->size())return 4;
}

