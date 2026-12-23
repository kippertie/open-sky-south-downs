#pragma once
#include "Scene.hpp"

namespace fieldlife {
// Match the clamped linear Metal sampler at cell centres. Only height is
// interpolated. Crop bearing and growth remain exact categorical values.
inline float coverHeight(const Image& field,float x,float y){
    float u=std::clamp(x*.2f-.5f,0.f,float(field.w-1));
    float v=std::clamp(field.h-.5f-y*.2f,0.f,float(field.h-1));
    int i=int(u),j=int(v),k=std::min(i+1,field.w-1);
    auto row=[&](int n){
        auto p=field.pixels.data()+n*field.w;
        return (p[i]>>24)*(1-(u-i))+(p[k]>>24)*(u-i);
    };
    return .125f*(row(j)*(1-(v-j))+row(std::min(j+1,field.h-1))*(v-j));
}
inline elements::Breeze sheltered(elements::Breeze b,const Image& field,float x,float y){
    if(b.load<=0.f||field.pixels.empty())return b;
    auto at=[&](float d){return coverHeight(field,x-d*b.east,y-d*b.north);};
    b.load*=elements::fieldExposure(at(6.f),at(14.f),at(29.f));
    return b;
}
} // namespace fieldlife
