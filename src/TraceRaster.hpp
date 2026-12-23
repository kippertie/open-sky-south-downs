#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#ifdef __APPLE__
#include <dispatch/dispatch.h>
#endif

// Keep the original fixes and their order. Draw inside the small LCD tile
// instead of sending thousands of overlapping stroke operations to AppKit.
namespace flighttrace {
struct Raster {
    struct Pixel { unsigned rgb; unsigned char edge,ink,opacity; };
    struct Stroke {
        float ax,ay,bx,by,radius,casing;
        unsigned rgb;
        float opacity;
    };
    int width,height;
    std::vector<Stroke> strokes;
    std::vector<Pixel> mask;
    std::vector<unsigned> rgba;
    void reset(int w,int h){
        strokes.clear();
        width=w;height=h;mask.assign(w*h,{});rgba.resize(w*h);
    }
    // Input coordinates in pixels from lower left. Walk newest to oldest.
    void line(float ax,float ay,float bx,float by,float radius,float casing,unsigned rgb,float opacity=1.f){
        float r=casing+.5f;
        if(std::min(ax,bx)>width+r||std::max(ax,bx)<-r||
           std::min(ay,by)>height+r||std::max(ay,by)<-r)return;
        strokes.push_back({ax,ay,bx,by,radius,casing,rgb,opacity});
    }
    void strokeRows(const Stroke& stroke,int first,int end){
        auto [ax,ay,bx,by,radius,casing,rgb,opacity]=stroke;
        float dx=bx-ax,dy=by-ay,r=casing+.5f;
        int loX=std::max(0,int(std::min(ax,bx)-r)),hiX=std::min(width-1,int(std::max(ax,bx)+r));
        int loY=std::max(first,int(std::min(ay,by)-r)),hiY=std::min(end-1,int(std::max(ay,by)+r));
        float inv=1.f/std::max(1.e-8f,dx*dx+dy*dy);
        for(int y=loY;y<=hiY;++y){
            float v=y+.5f-ay;
            auto row=mask.data()+(height-1-y)*width;
            for(int x=loX;x<=hiX;++x){
                auto& p=row[x];
                if(p.ink==255)continue;
                float u=x+.5f-ax,t=std::clamp((u*dx+v*dy)*inv,0.f,1.f);
                float a=u-t*dx,b=v-t*dy,d2=a*a+b*b;
                if(d2>=r*r)continue;
                float d=std::sqrt(d2);
                auto cover=[d](float size){return int(255.f*std::clamp(size+.5f-d,0.f,1.f)+.5f);};
                int alpha=cover(radius);
                if(alpha>p.ink){
                    if(!p.ink){p.rgb=rgb;p.opacity=unsigned(255*opacity+.5f);}
                    else {
                        unsigned mix=0;
                        for(int k:{0,8,16})mix|=(((p.rgb>>k&255)*p.ink+(rgb>>k&255)*(alpha-p.ink))/alpha)<<k;
                        p.rgb=mix;
                    }
                    p.ink=alpha;
                }
                p.edge=std::max<int>(p.edge,cover(casing));
            }
        }
    }
    void renderRows(int first,int end){
        for(const auto& stroke:strokes)strokeRows(stroke,first,end);
        for(int i=(height-end)*width;i<(height-first)*width;++i){
            auto p=mask[i];
            if(!p.edge){rgba[i]=0;continue;}
            unsigned inside=(p.ink*p.opacity+127)/255,outline=((p.edge-p.ink)*237+127)/255;
            auto channel=[&](int k,unsigned bg){return ((p.rgb>>k&255)*inside+bg*outline+127)/255;};
            rgba[i]=channel(16,5)|(channel(8,13)<<8)|(channel(0,19)<<16)|((inside+outline)<<24);
        }
    }
    // Split by output rows, never by time. Even after hours of circling
    // each pixel sees its original newest-first order without a lock.
    void finish(){
#ifdef __APPLE__
        if(strokes.size()>512){
            constexpr int bands=4;
            dispatch_apply_f(bands,DISPATCH_APPLY_AUTO,this,[](void* ctx,size_t i){
                auto& tile=*static_cast<Raster*>(ctx);
                tile.renderRows(tile.height*int(i)/bands,tile.height*int(i+1)/bands);
            });
            return;
        }
#endif
        renderRows(0,height);
    }
};
}
