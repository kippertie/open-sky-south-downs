#pragma once
#include "Mesh.hpp"

// Local maxima from the 1 m first-return surface. Radius depends on vigour:
// a low hedgerow can have several stems in the footprint of one mature crown.
// Rank the entire close-in survey together so suppression cannot depend
// on the order in which the 300 m rendering tiles are built.
namespace grove {
struct Site {
    float x,y,h;
    uint32_t key;
};
inline uint32_t hashAt(int x,int y){
    uint32_t v=uint32_t(x)*0x8da6b343u+uint32_t(y)*0xd8163841u;
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;v^=v>>16;
    return v;
}
struct Survey {
    static constexpr int west=10200,south=3300,nx=8,ny=5;
    std::array<std::vector<Site>,nx*ny> tiles;
    static bool contains(int x,int y){
        return x>=west&&x<west+300*nx&&y>=south&&y<south+300*ny;
    }
    auto& tile(int x,int y){return tiles[(x-west)/300+nx*((y-south)/300)];}
};
template<class Canopy>
Survey scan(Canopy sample){
    Survey result;
    // A winner must have a cluster of adjoining returns. This rejects
    // isolated interpolation spikes without losing a narrow thorn hedge.
    constexpr int step=3,border=4;
    constexpr int cols=300*Survey::nx/step+2*border,rows=300*Survey::ny/step+2*border;
    std::vector<Site> points(cols*rows);
    for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
        int a=Survey::west+step*(i-border),b=Survey::south+step*(j-border);
        float h=0,peak=0,px=0,py=0,sx=0,sy=0;
        for(int dy=0;dy<step;dy++)for(int dx=0;dx<step;dx++){
            float ax=a+.5f+dx,ay=b+.5f+dy;
            float z=sample(ax,ay);
            if(z<.48f)continue;
            if(z>peak){peak=z;px=ax;py=ay;}
            h+=z;sx+=ax*z;sy+=ay*z;
        }
        if(peak<.68f || h<1.48f*peak)continue;
        float tx=.49f*px+.51f*(sx/h),ty=.49f*py+.51f*(sy/h);
        float live=std::min(30.f,.884f*peak+.116f*h/(step*step));
        uint32_t key=hashAt(a,b);
        if(live<2.65f){
            // Resolve short, intermittent scrub into groups on broken
            // banks. Keep the higher return peaks intact.
            float local=.25f*std::sin(tx*.17f-ty*.083f)+.19f*std::cos(ty*.235f+tx*.129f);
            float probability=.325f+.21f*live+local;
            if(float(key&0xffu)/255.f>probability)continue;
            tx+=.75f*(float((key>>8)&0xffu)/255.f-.5f);
            ty+=.75f*(float((key>>16)&0xffu)/255.f-.5f);
        }
        points[j*cols+i]={tx,ty,live,key};
    }
    // Suppression uses only *accepted* crowns. A single local-maximum
    // pass would leave bald patches on the sides of broad tree canopies.
    std::vector<int> order;order.reserve(cols*rows/2);
    for(int k=0;k<cols*rows;k++)if(points[k].h>0)order.push_back(k);
    std::sort(order.begin(),order.end(),[&](int a,int b){
        auto &p=points[a],&q=points[b];
        return p.h==q.h?p.key<q.key:p.h>q.h;
    });
    std::vector<uint8_t> accepted(cols*rows);
    for(int k:order){
        auto t=points[k];
        int i=k%cols,j=k/cols;
        bool clear=true;
        for(int a=std::max(0,j-border);clear&&a<=std::min(j+border,rows-1);a++)
            for(int b=std::max(0,i-border);b<=std::min(i+border,cols-1);b++){
                int u=a*cols+b;
                if(!accepted[u])continue;
                auto o=points[u];float dx=o.x-t.x,dy=o.y-t.y;
                float radius=std::clamp(1.86f+.23f*o.h+.152f*t.h,2.50f,10.5f);
                if(t.h<4.f)radius*=.72f+.55f*((o.key>>6)&255u)/255.f;
                if(dx*dx+dy*dy<radius*radius){clear=false;break;}
            }
        if(!clear)continue;
        accepted[k]=true;
        if(Survey::contains(int(t.x),int(t.y)))result.tile(int(t.x),int(t.y)).push_back(t);
    }
    return result;
}

// Direct sunlight reaching the crown shoulder, sampling the sunward
// obstruction angle instead of assigning random per-plant brightness.
template<class Canopy>
float exposure(const Land& land,Canopy sample,const Site& t,float z){
    float shade=0;
    for(float d:{3.f,6.f,10.f,16.f,24.f,35.f,49.f}){
        if(d<t.h*.36f)continue;
        float x=t.x+.852f*d,y=t.y-.524f*d;
        float sky=sample(x,y)+float(land.height(x,y));
        shade=std::max(shade,(sky-z-.76f*t.h-.413f*d)/(1.9f+.19f*t.h+.08f*d));
    }
    return 1.f-.36f*std::min(1.f,shade);
}
} // namespace grove
