#pragma once
namespace pilotveg {
constexpr int side=512,count=side*side;
inline int at(int x,int y){return (y&511)*side+(x&511);}
// Subtract local exposure using a periodic separable tent. Keep the
// contrast control and the no-scan comparison common to both atlases.
inline void detailBand(std::vector<float>& luma,uint32_t* dst,int channel){

    std::vector<float> mean=luma,tmp(count);
    for(int pass=0;pass<4;pass++){
        for(int i=0;i<side;i++){
            auto pos=[&](int k){return (pass&1)?at(i,k):at(k,i);};
            float sum=0;
            for(int j=-28;j<=28;j++)sum+=mean[pos(j)];
            for(int k=0;k<side;k++){
                tmp[pos(k)]=sum/57;
                sum+=mean[pos(k+29)]-mean[pos(k-28)];
            }
        }
        mean.swap(tmp);
    }
    double energy=0;
    for(int i=0;i<count;i++){luma[i]-=mean[i];energy+=luma[i]*luma[i];}
    float gain=42.f/std::sqrt(1+energy/count);
    for(int i=0;i<count;i++)
        dst[i]|=uint32_t(std::clamp(128.5f+luma[i]*gain,0.f,255.f))<<(8*channel);
}

inline float brightness(uint32_t v){
    return .28f*(v&255)+.59f*((v>>8)&255)+.13f*((v>>16)&255);
}
inline float edgeWeight(float x){
    float t=std::max(0.f,1.f-x);
    return t*t*(3-2*t);
}

inline Image hawthorn(){
    Image input,m;
    if(!input.load([NSBundle.mainBundle pathForResource:@"Habitat" ofType:@"png"].fileSystemRepresentation))return {};
    int hw=input.w,hh=input.h;
    if(hw<1024||hh<1024)return {};
    const auto& habitat=input.pixels;
    std::vector<float> luma(count);
    m.w=m.h=side;
    m.pixels.resize(count);
    {
        auto sample=[&](float u,float v){
            float x=u*(hw/1254.f)-.5f,y=v*(hh/1254.f)-.5f;
            int i=int(x),j=int(y);
            auto row=[&](int k){
                float a=brightness(habitat[k*hw+i]),b=brightness(habitat[k*hw+i+1]);
                return a+(x-i)*(b-a);
            };
            float a=row(j);
            return a+(y-j)*(row(j+1)-a);
        };
        float span=512.f;
        float overlap=64.f;
        float origin=(627-span-overlap)*.5f;
        for(int y=0;y<side;y++){
            float ty=(y+.5f)/side;
            float v=origin+ty*span;
            for(int x=0;x<side;x++){
                float tx=(x+.5f)/side,u=origin+tx*span;
                auto row=[&](float j){
                    float a=sample(u,j);
                    return tx*span<overlap?a+edgeWeight(tx*span/overlap)*(sample(u+span,j)-a):a;
                };
                float a=row(v);
                luma[at(x,y)]=ty*span<overlap?a+edgeWeight(ty*span/overlap)*(row(v+span)-a):a;
            }
        }
        detailBand(luma,m.pixels.data(),0);
    }
    return m;
}
}
