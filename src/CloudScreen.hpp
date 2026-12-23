#pragma once
#include "CloudVolume.hpp"
#include <array>

// Resolve just the small receiving patch around the antisolar point.
// First-hit depths are still required to occlude intervening terrain,
// but tiny, near-transparent wisps must not take over the whole shadow.
// A one-dimensional light path combines overlapping volumes before
// attenuation. Return a single extinction-weighted distance in metres.
// No frame history, texture readback or screen-position quantisation.
namespace soaring::volume {
inline float shadowRange(const ViewCam& view,const Field& field,float aspect){
    if(view.sun.z<=.02f||field.empty())return 1.f;
    Vec3 ray{-view.sun.x,-view.sun.y,-view.sun.z};
    float z=dot3(view.front,ray),h=std::max(.5f,aspect);
    if(z<-.22f||std::abs(dot3(view.right,ray))>view.tanH*z+.29f||
       std::abs(dot3(view.up,ray))>view.tanH*z/h+.29f)return 1.f;
    constexpr float stride=6.f;
    constexpr int count=150;
    std::array<float,count> extinction{};
    bool relevant=false;
    for(const auto& cell:field){
        if(cell.kind>.5f||cell.water<.004f||cell.depth<=2.f)continue;
        float reach=cell.base-view.eye.z;
        if(reach>.25f*cell.depth||reach+1.25f*cell.depth< -900.f)continue;
        if(std::abs(cell.x-view.eye.x)>900.f+1.4f*(cell.rx+std::abs(cell.shearX))||
           std::abs(cell.y-view.eye.y)>900.f+1.4f*(cell.ry+std::abs(cell.shearY)))continue;
        Projected p{};
        if(!p.setup(view,cell,library(),256,144,view.tanH/h))continue;
        auto d=p.local(ray);
        float a=0,b=count*stride;
        if(!Projected::slab(p.origin.z-low,d.z,height,a,b)||!Projected::slab(p.origin.x+radius,d.x,2*radius,a,b)||
           !Projected::slab(p.origin.y+radius,d.y,2*radius,a,b))continue;
        int start=std::max(0,int(a/stride)),end=std::min(count,int(b/stride)+1);
        relevant=true;
        for(int k=start;k<end;++k){
            Vec3 q=add(p.origin,scale(d,stride*(k+.5f)));
            extinction[k]+=p.k*p.fade*stride*p.density(q);
        }
    }
    if(!relevant)return 1.f;
    float t=1.f,range=0.f;
    for(int i=0;i<count;++i){
        float w=t*Projected::opacity(extinction[i]);
        range+=stride*(i+.5f)*w;
        t-=w;
    }
    // Assign the remaining transmitted beam to the far fade. A small
    // amount of condensate thus fades in gradually at a broken edge.
    return range+t*(count*stride);
}
}
