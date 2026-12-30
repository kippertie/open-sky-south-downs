#pragma once
#include "Scene.hpp"
#include <fstream>

// Local detail over the regional colour guide. One additional texture fetch
// also supplies the fixed sun obstruction computed from the 1 m lidar.
namespace chalk {
constexpr float west=10500, north=4500, width=2000, height=1000;
inline float fade(float x,float y){
    const float u=std::clamp(std::min(std::min(x-west,west+width-x),std::min(north-y,y-north+height))/58.f,0.f,1.f);
    return u*u*(3-2*u);
}
inline bool prepare(Image& out,const std::string& root){
    Image m;
    if(!m.load(root+"/Chalk.jpg")||m.w!=4096||m.h!=2048)return false;
    std::vector<unsigned char> mask(2000000);
    std::ifstream f(root+"/Sunlight.bin",std::ios::binary);
    if(!f.read(reinterpret_cast<char*>(mask.data()),mask.size()))return false;
    for(int y=0;y<m.h;++y){
        float v=(y+.5f)*(height/2048.f);
        float fy=std::clamp(v-.5f,0.f,998.99f);
        int iy=int(fy);
        auto* a=mask.data()+iy*2000;
        auto* b=a+2000;
        for(int x=0;x<m.w;++x){
            float u=(x+.5f)*(width/4096.f);
            float fx=std::clamp(u-.5f,0.f,1998.99f);
            int ix=int(fx);
            const float w=fade(west+u,north-v);
            float top=a[ix]+(fx-ix)*(a[ix+1]-a[ix]);
            float bottom=b[ix]+(fx-ix)*(b[ix+1]-b[ix]);
            // Return one texture with a neutral border. The broad shadow
            // layer keeps 20% of its weight inside the detailed rectangle.
            float o=(top+(fy-iy)*(bottom-top))*(.8f/255.f);
            auto& c=m.pixels[size_t(y)*m.w+x];
            auto channel=[&](int k,float dim) {
                float val=float((c>>k)&255u)*(1-dim*o);
                return uint32_t(128.5f+(val-128.f)*w)<<k;
            };
            c=0xff000000u|channel(0,.49f)|channel(8,.404f)|channel(16,.293f);
        }
    }
    out=std::move(m);
    return true;
}
}
