#pragma once
#include "Core.hpp"
#include "Reach.hpp"

// Samples share the renderer's parcel codes. Distinguish standing crop from
// stubble, pasture and unmanaged ground, even through the regional transition.
namespace fieldroll {
inline bool shortCereal(uint32_t plot){
    unsigned cover=(plot>>16)&255;
    return ((plot>>8)&255)>180&&cover>=29&&cover<128;
}
// Match reach::surface without building its mesh on the physics thread.
// Shore pages resolve twice as many samples, with odd outer vertices
// pinned to the 10 m edges shared with their neighbouring pages.
template<class Page>
inline double floorAt(const Page& tile,double x,double y,const Land& land){
    int d=tile.river?5:10,n=600/d;
    double i=(x-tile.x)/d,j=(y-tile.y)/d;
    int u=std::clamp(int(i),0,n-1),v=std::clamp(int(j),0,n-1);
    double a=i-u,b=j-v;
    auto z=[&](int c,int r){
        float X=tile.x+d*c,Y=tile.y+d*r;
        if(d==5){
            if((c==0||c==n)&&(r&1))return .5f*(tile.height(X,Y-5,land)+tile.height(X,Y+5,land));
            if((r==0||r==n)&&(c&1))return .5f*(tile.height(X-5,Y,land)+tile.height(X+5,Y,land));
        }
        return tile.height(X,Y,land);
    };
    if(a+b<=1.)return (1.-a-b)*z(u,v)+a*z(u+1,v)+b*z(u,v+1);
    return (a+b-1.)*z(u+1,v+1)+(1.-b)*z(u+1,v)+(1.-a)*z(u,v+1);
}
inline FieldSurface classify(uint32_t plot,unsigned surfaceCode,bool water){
    using S=FieldSurface;
    if(water)return S::Water;
    if(surfaceCode>=6)return S::Built;
    if(surfaceCode==1||surfaceCode==3||surfaceCode==4)return S::Road;
    if((plot>>24)>24)return S::Wood;
    if((plot>>24)>5||surfaceCode==2||surfaceCode==5)return S::Rough;
    unsigned use=(plot>>8)&255,density=(plot>>16)&255;
    // The parcel survey contains treatment and cover but no measured crop
    // heights. Use the shader's worked-soil class (128) for furrows and the
    // lower-cover part of the cereal class (224) as a short crop proxy.
    // Density below 29 has no visible stalks and includes exclusion strips.
    if(use>180&&density>=29)return shortCereal(plot)?S::LowCrop:S::Crop;
    if(use>102&&use<165&&density>=29)return S::Ploughed;
    if(use==0||use>75)return S::Rough;
    return S::Grass;
}
inline FieldSurface classify(const reach::Page& tile,double x,double y){
    using S=FieldSurface;
    int i=tile.cell(float(x),float(y));
    unsigned q=tile.map[i],route=(q>>8)&255;
    if((q&255)<128)return S::Water;
    if(!tile.built.empty()&&tile.built[i].roof)return S::Built;
    // Tools/Reach.py downsamples these 1 m survey codes by area. Treat
    // thin or partially covered paths as rough. Full-value rail ballast
    // (104), paving and roads are unsuitable. Runways use their own codes.
    if(route==44||route==210||route==225)return S::Grass;
    if(route>74)return S::Road;
    if(route)return S::Rough;
    if(((q>>16)&255)>24)return S::Wood;
    if(((q>>16)&255)>4||tile.pasture.empty())return S::Rough;
    unsigned tag=tile.pasture[i],kind=(tag>>5)&7;
    // Regional cut parcels use the same worked material as core class 128.
    // The narrow headland has shorter growth, as in MeadowSurface.hpp.
    if(kind==3)return (tag>>8)>=7?S::Crop:S::LowCrop;
    if(kind==4)return S::Ploughed;
    if(kind==5)return S::LowCrop;
    if(kind>=6)return S::Wood;
    if(kind==1)return S::Grass;
    return S::Rough;
}
}
