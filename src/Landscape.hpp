#pragma once
#include "Scene.hpp"
#include "Chalk.hpp"
#include <cmath>

// An 8-bit height above local ground in the otherwise unused soil alpha.
// Crowns, hedges and roofs follow the actual sun without a second map.
// This close-range approximation assumes locally level ground.
namespace landscape {
struct Shadows {
    int w,h;
    float pixels;
    std::vector<uint8_t> shade;
    Shadows(const Image& map):w(map.w),h(map.h),pixels(w/24000.f),shade(size_t(w)*h,0){}
    void mark(int i,float z){
        shade[i]=std::max(shade[i],uint8_t(std::clamp(z*8.f+.5f,0.f,255.f)));
    }
    void plant(float x,float y,float height,float breadth,const Land&,unsigned seed){
        float X=x*pixels-.5f,Y=(9000.f-y)*pixels-.5f;
        float r=std::max(1.06f,.395f*height*breadth*pixels);
        for(int row=std::max(0,int(Y-r));row<=std::min(h-1,int(Y+r));++row){
            for(int col=std::max(0,int(X-r));col<=std::min(w-1,int(X+r));++col){
                float d=((col-X)*(col-X)+(row-Y)*(row-Y))/(r*r);
                if(d>=1.f)continue;
                seed=seed*1664525u+1013904223u;
                mark(row*w+col,height*std::min(1.f,(1-d)*2.5f)*(.80f+.20f*float(seed>>24)/255.f));
            }
        }
    }
    void apply(Image& map,bool local=false){
        for(size_t i=0;i<shade.size();i++){
            const unsigned height=shade[i];
            auto& pixel=map.pixels[i];
            pixel=(pixel&0x00ffffffu)|(height<<24);
        }
        std::vector<uint8_t>().swap(shade);
    }
};

// Premultiplied RGBA box filter. These levels are used by the portable
// renderer only. Metal builds its own mip chain on the GPU.
inline void pyramid(const Image& original,std::vector<Image>& mip,int count){
    mip.clear();mip.reserve(count);
    for(int n=0;n<count;n++){
        const Image& in=n?mip.back():original;
        if(in.w<2||in.h<2)break;
        auto &out=mip.emplace_back();
        out.w=in.w/2;out.h=in.h/2;out.pixels.resize(out.w*out.h);
        for(int y=0;y<out.h;y++){
            auto *a=in.pixels.data()+2*y*in.w,*b=a+in.w;
            for(int x=0;x<out.w;x++,a+=2,b+=2){
                constexpr unsigned m=0x00ff00ffu;
                unsigned rb=(a[0]&m)+(a[1]&m)+(b[0]&m)+(b[1]&m)+0x00020002u;
                unsigned ga=((a[0]>>8)&m)+((a[1]>>8)&m)+((b[0]>>8)&m)+((b[1]>>8)&m)+0x00020002u;
                out.pixels[y*out.w+x]=((rb>>2)&m)|(((ga>>2)&m)<<8);
            }
        }
    }
}
}
