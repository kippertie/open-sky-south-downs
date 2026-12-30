#include "Core.hpp"
#include <fstream>
#include <cstring>

namespace {
constexpr int west=10200,south=3300,width=2400,rows=1500;
constexpr int nxWind=width/10+1, nyWind=rows/10+1;
template<class T>
double sample(const T* data,int stride,double x,double y) {
    int i=int(x),j=int(y);
    const auto* p=data+j*stride+i;
    x-=i;y-=j;
    return (p[0]*(1-x)+p[1]*x)*(1-y)+(p[stride]*(1-x)+p[stride+1]*x)*y;
}
double base(const Land& g,double x,double y){
    double beyond=RangeGrid::edge(x,y);
    if(g.region&&beyond>=50.)return g.region->height(x,y);
    double z=sample(g.z.data(),g.nx,std::clamp(x/g.cell,0.,double(g.nx-1)-.0001),
                  std::clamp(y/g.cell,0.,double(g.ny-1)-.0001));
    if(g.region&&beyond>0.)z+=(g.region->height(x,y)-z)*(beyond/50.);
    return z;
}
double ramp(double x){
    double t=std::clamp((x-.5)/90.,0.,1.);
    return t*t*(3.-2.*t);
}
template<class T> double detail(const std::vector<T>& grid,double x,double y){
    return sample(grid.data(),width,x-west-.5,y-south-.5);
}
}

bool Land::load(std::string path) {
    nx=2400; ny=900; cell=10; z.resize(nx*ny);
    crestCm.clear();crestCover.clear();crestWind.clear();
    std::ifstream f(path, std::ios::binary);
    if(!f.read((char*)z.data(),z.size()*sizeof(float)))return false;
    // Standalone callers can still load a 0.6 grid. Scene::load requires the
    // sidecar for the 0.7 landscape. Reject any truncated or mismatched data.
    const auto folder=path.substr(0,path.find_last_of("/\\")+1);
    region.reset();
    rangeCover.clear();
    std::ifstream extra(folder+"Range.bin",std::ios::binary);
    if(extra){
        auto grid=std::make_shared<RangeGrid>();
        if(!grid->load(extra))return false;
        std::ifstream limb(folder+"LashamHeight.bin",std::ios::binary);
        if(limb&&!grid->loadLimb(limb))return false;
        std::ifstream skyline(folder+"Skyline.bin",std::ios::binary);
        if(skyline&&!grid->loadSkyline(skyline))return false;
        if(grid->limb.empty()||!grid->loadXC(folder))return false;
        region=grid;
        // Pre-aggregated from the render surveys. Never page camera tiles
        // on the weather thread or change air motion with the view radius.
        bool full=!grid->limb.empty();
        std::ifstream map(folder+(full?"Air50.bin":"RangeAir.bin"),std::ios::binary);
        if(full&&!map)return false;
        if(map){
            char type[8];
            rangeCover.resize(full?2160*1208*4:540*200*4);
            if(!map.read(type,8)||std::memcmp(type,full?"SDMAP050":"SDCV2001",8)||
               !map.read((char*)rangeCover.data(),rangeCover.size())||
               map.peek()!=std::char_traits<char>::eof())return false;
        }
    }
    convectionCover.clear();
    std::ifstream coverMap(folder+"AirSurface.bin",std::ios::binary);
    if(coverMap){
        char type[8];
        convectionCover.resize(480*180*4);
        if(!coverMap.read(type,8)||std::memcmp(type,"SDCV5001",8)||
           !coverMap.read((char*)convectionCover.data(),convectionCover.size())||
           coverMap.peek()!=std::char_traits<char>::eof())return false;
    }
    std::ifstream local(folder+"Crest.bin",std::ios::binary);
    if(!local)return true;
    char magic[8];uint32_t hdr[4];
    if(!local.read(magic,8)||std::memcmp(magic,"SDCREST1",8)||
       !local.read((char*)hdr,sizeof(hdr))||hdr[0]!=west+502000||
       hdr[1]!=south+108000||hdr[2]!=width||hdr[3]!=rows)return false;
    std::vector<uint16_t> fine(width*rows),low((nxWind-2)*(nyWind-2));
    std::vector<uint8_t> canopy(width*rows);
    if(!local.read((char*)fine.data(),fine.size()*sizeof(uint16_t))||
       !local.read((char*)canopy.data(),canopy.size())||
       !local.read((char*)low.data(),low.size()*sizeof(uint16_t))||
       local.peek()!=std::char_traits<char>::eof())return false;
    crestCm.swap(fine);crestCover.swap(canopy);
    crestWind.resize(nxWind*nyWind);
    for(int j=0;j<nyWind;j++)for(int i=0;i<nxWind;i++){
        float v=z[west/10+i+(south/10+j)*nx];
        if(i&&j&&i+1<nxWind&&j+1<nyWind){
            double w=crestWeight(west+i*10,south+j*10);
            v+=w*(.01*low[(j-1)*(nxWind-2)+i-1]-v);
        }
        crestWind[i+j*nxWind]=v;
    }
    return true;
}

double Land::crestWeight(double x,double y)const{
    if(crestCm.empty())return 0;
    // Independent Hermite skirts preserve first derivatives at each edge
    // and give smooth corners when both weights fall below one.
    return ramp(std::min(x-west,west+width-x))*ramp(std::min(y-south,south+rows-y));
}
double Land::height(double x,double y) const {
    double w=crestWeight(x,y);
    if(w==0)return base(*this,x,y);
    double h=.01*detail(crestCm,x,y);
    return w==1?h:w*h+(1-w)*base(*this,x,y);
}
double Land::flowHeight(double x,double y)const{
    if(!crestWind.empty()&&x>west&&x<west+width&&y>south&&y<south+rows)
        return sample(crestWind.data(),nxWind,(x-west)/10,(y-south)/10);
    return base(*this,x,y);
}
double Land::cover(double x,double y,double fallback)const{
    double w=crestWeight(x,y);
    if(w==0)return fallback;
    return w*.125*detail(crestCover,x,y)+(1-w)*fallback;
}
double Land::meshStep(double x,double y)const{
    if(region&&region->country&&!xc::contains(x,y))return 60;
    if(x<0||x>=24000||y<0||y>=9000)return 300;
    if(!crestCm.empty()&&x>=west&&x<west+width&&y>=south&&y<south+rows)
        return x>=10500&&x<12300&&y>=3600&&y<4500?2.5:5;
    if(x>=9300&&x<15000&&y>=3000&&y<4800)return 10;
    return y>=2100&&y<5400?30:60;
}
// A boundary vertex on a fine patch always lies on the segment of the
// coarser neighbour. The far mesh keeps every such vertex on its perimeter.
double Land::meshVertex(double x,double y)const{
    if(x==std::floor(x/300)*300){
        double d=std::max(meshStep(x-1,y),meshStep(x,y));
        if(d<300){
            double b=std::floor(y/d)*d;
            if(y>b){double t=(y-b)/d;return (1-t)*height(x,b)+t*height(x,b+d);}
        }
    }
    if(y==std::floor(y/300)*300){
        double d=std::max(meshStep(x,y-1),meshStep(x,y));
        if(d<300){
            double a=std::floor(x/d)*d;
            if(x>a){double t=(x-a)/d;return (1-t)*height(a,y)+t*height(a+d,y);}
        }
    }
    return height(x,y);
}
double Land::meshHeight(double x,double y)const{
    double d=meshStep(x,y),a=std::floor(x/d)*d,b=std::floor(y/d)*d;
    double u=(x-a)/d,v=(y-b)/d;
    double p=meshVertex(a+d,b),q=meshVertex(a,b+d);
    if(u+v<=1)return (1-u-v)*meshVertex(a,b)+u*p+v*q;
    return (u+v-1)*meshVertex(a+d,b+d)+(1-v)*p+(1-u)*q;
}
