// Register new objects against the simulator's actual terrain, shore and
// transport texture. Process each touched 600 m page once. Coordinates in
// the input are BNG metres, output heights are m ODN.
#include "ReachBuild.hpp"
#include <cstdio>
#include <fstream>
#include <numeric>
#include <vector>
#include <algorithm>

namespace {
struct BngSite {double e,n;};
struct Hit {float z,coarse,step;uint32_t map;};
static_assert(sizeof(Hit)==16&&sizeof(BngSite)==16);
struct Request {int tile; size_t i;};
float plane(const reach::Page& p,const Land& land,ridge::XY xy,float d){
    float x=p.x+d*std::floor((xy.x-p.x)/d),y=p.y+d*std::floor((xy.y-p.y)/d);
    float u=(xy.x-x)/d,v=(xy.y-y)/d;
    auto z=[&](float a,float b){return p.nodeHeight(a,b,land);};
    return u+v<=1.f?(1-u-v)*z(x,y)+u*z(x+d,y)+v*z(x,y+d):
             (u+v-1)*z(x+d,y+d)+(1-v)*z(x+d,y)+(1-u)*z(x,y+d);
}
}
int main(int argc,char** argv){
    if(argc!=4&&argc!=5)return 2;
    std::string root=argv[1];
    std::ifstream in(argv[2],std::ios::binary|std::ios::ate);if(!in)return 3;
    auto length=size_t(in.tellg());
    if(length%sizeof(BngSite)||length>size_t(27000000)*sizeof(BngSite))return 3;
    std::vector<BngSite> pts(length/sizeof(BngSite));
    if(!in.seekg(0).read((char*)pts.data(),length))return 3;
    Land land;if(!land.load(root+"/Downs.bin")||!land.region)return 4;
    reach::Region dataset;if(!dataset.load(root))return 5;
    std::vector<Hit> ans(pts.size(),Hit{0,0,0,0});
    std::vector<uint32_t> plots(argc==5?pts.size():0,0);
    std::vector<Request> todo;todo.reserve(pts.size());
    for(size_t i=0;i<pts.size();++i){
        auto pt=pts[i];float x=float(pt.e-502000.),y=float(pt.n-108000.);
        if(!std::isfinite(x)||!std::isfinite(y)||!reach::contains(x,y))continue;
        int a=int(x-reach::west)/600,b=int(y-reach::south)/600;
        int id=a+reach::columns*b;
        if(dataset.table[id].packed)todo.push_back({id,i});
    }
    std::sort(todo.begin(),todo.end(),[](Request u,Request v){return u.tile<v.tile;});
    size_t pages=0;
    for(size_t i=0;i<todo.size();){
        int key=todo[i].tile;
        reach::Page p;if(!p.load(dataset,key))return 6;
        ++pages;
        do{
            auto j=todo[i++].i;
            ridge::XY point{float(pts[j].e-502000.),float(pts[j].n-108000.)};
            auto z=xcgardens::groundAt(p,land,point);
            if(argc==5){
                int k=p.cell(point.x,point.y);
                uint32_t roof=p.built.empty()?0:p.built[k].roof, surf=p.built.empty()?0:p.built[k].surface;
                plots[j]=roof|(surf<<8)|(uint32_t(p.plotKind(k))<<16);
            }
            ans[j]={z,p.native?plane(p,land,point,5.f):z,p.pitch(),p.at(point.x,point.y)};
        }while(i<todo.size()&&todo[i].tile==key);
    }
    std::fprintf(stderr,"Queried %zu / %zu locations in %zu survey pages\n",todo.size(),pts.size(),pages);
    if(argc==5) {
        std::ofstream g(argv[4],std::ios::binary);
        if(!g.write((char*)plots.data(),plots.size()*sizeof(uint32_t)))return 8;
    }
    std::ofstream f(argv[3],std::ios::binary);
    return f.write((char*)ans.data(),ans.size()*sizeof(Hit))?0:7;
}
