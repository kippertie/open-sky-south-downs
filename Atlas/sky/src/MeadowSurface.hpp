#pragma once
#include "AtlasTramlines.hpp"
// Project the wider mapped parcels onto the same plant model as the
// original 24 x 9 km strip. A root must land on a displayed triangle.
namespace fieldlife {
inline bool inStrip(float x,float y){return x>=0&&x<24000&&y>=0&&y<9000;}
inline float floorAt(const Scene& s,float x,float y){
    if(inStrip(x,y))return float(s.land.meshHeight(x,y));
    auto p=s.district.find(x,y);
    if(!p||p->relief.mesh.empty())return float(s.land.height(x,y));
    float d=p->relief.step>0?p->relief.step:p->pitch();int n=int(600/d);
    float i=(x-p->x)/d,j=(y-p->y)/d;
    int u=std::min(n-1,int(i)),v=std::min(n-1,int(j));
    float a=i-u,b=j-v;
    auto m=p->relief.mesh.data()+6*(v*n+u);
    return a+b<1?m[0].p.z*(1-a-b)+m[1].p.z*a+m[2].p.z*b:
                 m[5].p.z*(a+b-1)+m[1].p.z*(1-b)+m[2].p.z*(1-a);
}
// The short turf at gliding clubs is painted over the survey. A parcel
// underneath can be a standing crop, or empty. Read the same premultiplied
// atlas texel as the terrain before planting any close stems. Runways, hard
// stands and light markings are deliberately absent from the green mask.
inline uint32_t shortTurf(const Scene& s,float x,float y){
    auto uv=elements::airside(x,y);
    if(uv.u<0.f||s.clubGround.w!=2304||s.clubGround.pixels.empty())return 0;
    const auto rgba=s.clubGround.pixels[std::min(int(uv.v),4095)*2304+std::min(int(uv.u),2303)];
    const int a=rgba>>24,r=rgba&255,g=(rgba>>8)&255,b=(rgba>>16)&255;
    if(a<135||g-b<18||r-b<11||g+17<r||!airdrome::mown(x,y)||airdrome::paved(x,y))return 0;
    return rgba;
}
inline uint32_t plotAt(const Scene& s,float x,float y,Planting* stand=nullptr){
    if(inStrip(x,y))return s.cultivation.pixels[index(x,y)];
    auto p=s.district.find(x,y);
    if(!p||p->core||!p->relief.draw)return 0;
    int index=p->cell(x,y);
    unsigned q=p->map[index],tag=p->pasture[index],kind=(tag>>5)&7;
    if(!kind||(q&255)<148||((q>>8)&255)>0||((q>>16)&255)>4||(q>>29)>0)return 0;
    unsigned rim=tag>>8;
    if(rim<2)return 0;
    if(stand&&kind==3){
        stand->tag=(tag&255u)|(p->cultivation.empty()?256u:0u);
        stand->edge=float(rim);
    }
    // Crops have a headland. Preserve a narrow fringe below the ears.
    int use=kind==3&&rim>=7?214:kind==2?90:kind==4?128:kind==1||kind==5?32:64;
    unsigned density=kind==2||kind==3?247:kind==5?163:kind==4?114:94;
    return (density<<16)|(use<<8)|(tag&31);
}
inline elements::Breeze exposure(const Scene& s,float x,float y){
    if(inStrip(x,y))return sheltered(s.breeze,s.cultivation,x,y);
    auto b=s.breeze;
    auto sample=[&](float d){
        float a=x-d*b.east,v=y-d*b.north;
        auto p=s.district.find(a,v);
        return p?((p->at(a,v)>>16)&255)*.125f:0.f;
    };
    b.load*=elements::fieldExposure(sample(6),sample(14),sample(29));
    return b;
}
inline uint32_t turfColour(const Scene& s,float x,float y){
    if(inStrip(x,y))return s.ground.pixels[(4499-int(y*.5f))*12000+int(x*.5f)];
    if(!reach::original(x,y)&&!s.photos.horizon.pixels.empty()){
        float u,v;auto& img=s.photos.at(x,y,u,v,s.breeze.springCover>.5f);
        return img.pixels[std::clamp(int(v*img.h),0,img.h-1)*img.w+std::clamp(int(u*img.w),0,img.w-1)];
    }
    auto [i,j]=reach::atlas(x,y);
    return s.regional.pixels[int(j)*10800+int(i)];
}
}
