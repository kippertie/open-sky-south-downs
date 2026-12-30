// Included in both Objective-C++ and the compiled Metal source. UV maps a
// real leaf or a complete internode. All distances here are model metres.
#ifdef __METAL_VERSION__
#define LOCAL thread
#else
#pragma once
#include "Tree.hpp"
namespace treelab {
using float2=simd_float2;
using float3=V;
using float4=F;
using uint=uint32_t;
using std::sin;using std::cos;using std::exp;using std::round;using std::abs;
using std::sqrt;using std::pow;
inline V cross(V x,V y){return simd_cross(x,y);}
inline float dot(V x,V y){return simd_dot(x,y);}
inline V normalize(V x){return unit(x);}
inline float saturate(float x){return sat(x);}
#define LOCAL
#endif
struct Organ {
    float4 origin,end;         // centreline endpoints + radii
    float4 east,north;         // leaf vectors or transported radii
    float4 lastEast,lastNorth;
    float4 light;              // sun, sky, pigment, wind phase
    float4 shape;              // class, displacement error, length or perimeter, v origin
};
struct Point {float3 p,n;float2 uv; float flex;};
inline float ease(float x){float a=saturate(x);return a*a*(3.f-2.f*a);}
inline float3 vector3(float4 a){return float3{a.x,a.y,a.z};}
inline Point evaluate(LOCAL const Organ& s,float u,float v){
    constexpr float turn=6.28318530718f;
    Point z;
    if(s.shape.x==0){
        float3 axis=vector3(s.east),side=vector3(s.north),n=vector3(s.end);
        float len=s.shape.z;
        if(s.lastEast.w>0){
            float width=(1-u)*(.76f+.92f*u);
            float y=(2*v-1)*width;
            float edge=sqrt(dot(side,side));
            float curl=.23f*u*u;
            float fold=edge*(.18f*abs(y)+.044f*y*y);
            z.p=vector3(s.origin)+axis*u+side*y-curl*len*float3{0,0,1}-n*fold;
            z.n=normalize(n+normalize(side)*(.25f*y)+normalize(axis)*(.46f*u));
            z.uv=float2{u,y};z.flex=1;
            return z;
        }
        float width=pow(max(.0000001f,sin(u*3.14159265f)),.79f);
        if(u==0||u==1)width=0;
        float y=(2*v-1)*width;
        float rib=(u-abs(y)*(.129f+.11f*u)-.024f*y*y)*8+(y<0?.35f:0);
        float tooth=sin(rib*3.14159265f);
        float phase=s.light.w*turn;
        y*=1-.117f*tooth*tooth*tooth*tooth-.019f*sin(214*u+17*y+phase)-.008f*sin(633*u+phase);
        float w=abs(y);
        float main=exp(-w/(.009f+.022f*(1-u)));
        float vein=exp(-22.f*abs(rib-round(rib)))*(1-w);
        float curl=.22f*u*u-.045f*sin(u*3.14159265f);
        float relief=.0075f*main+.0025f*vein+.00075f*sin(92*u+7*y)*sin(y*72)
                    +.00016f*sin(437*u+37*y+phase)*sin(y*177+u*28);
        float fold=.057f*y*y+.022f*w-relief;
        z.p=vector3(s.origin)+axis*u+side*y-len*(float3{0,0,curl}+n*fold);
        z.n=normalize(n+normalize(side)*(.46f*y+.12f*main*(y<0?-1:1))+
                            normalize(axis)*(.44f*u-.14f*cos(u*3.14159f)));
        z.uv=float2{u,y};z.flex=1;
    }else{
        float t=u==1.f?0.f:u*turn;
        float3 x=vector3(s.east)*(1-v)+vector3(s.lastEast)*v;
        float3 y=vector3(s.north)*(1-v)+vector3(s.lastNorth)*v;
        float3 n=normalize(x*cos(t)+y*sin(t));
        float r=s.origin.w*(1-v)+s.end.w*v;
        float h=s.shape.w+v*s.east.w;
        float flow=1.25f*sin(t*6+h*5)+.49f*sin(t*13-h*17);
        float groove=.5f+.5f*cos(t*19+flow);
        float grain=sin(t*47+h*14+flow*2)*sin(t*23+h*32);
        float chip=sin(t*139+h*196+flow)*sin(t*163-h*89+2.f*grain);
        float d=1+.05f*sin(5*t+h*.85f)-.049f*groove*groove*groove*groove
                    +.009f*grain+.0027f*chip+.00042f*sin(t*607+193*h+chip)*sin(843*h+flow);
        z.p=vector3(s.origin)*(1-v)+vector3(s.end)*v+n*r*d;
        z.n=n;
        z.uv=float2{u*s.shape.z,h};
        z.flex=max(0.f,1-r*18);
    }
    return z;
}
inline float3 motion(float3 p,float flex,float leaf,float phase,float4 wind,float4 gust){
    float h=saturate(p.z/12.f);
    float t=gust.x;
    float w=wind.x*(1-.62f*wind.y);
    float wave=sin(t*3.67f+dot(p,float3{.47f,1.32f,-.76f})+gust.z);
    float dx=gust.y*h*h;
    flex+=(.94f-flex)*ease((p.z-.8f)/3.7f);
    p.x+=dx+flex*h*w*.021f*wave;
    p.y+=.23f*dx+flex*h*w*.013f*cos(t*2.78f+p.y+gust.z);
    p.z-=dx*dx*.046f+flex*h*w*.01f*wave;
    if(leaf>0)p.z+=leaf*wind.w*min(wind.x,10.f)*.005f*sin(t*(8+.32f*wind.x)+phase*29+p.x*3+p.y);
    return p;
}
#undef LOCAL
#ifndef __METAL_VERSION__
}
#endif
