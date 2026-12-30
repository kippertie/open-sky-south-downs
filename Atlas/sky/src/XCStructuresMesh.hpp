#pragma once
#include "XCStructuresShape.hpp"
#include "Ridge.hpp"

namespace xc::structures {
// Use the same fine-line vertex format as the Downs' mapped landmarks.
// Position remains in metres. Only the raster footprint expands with range.
struct Painter {
    Mesh& dst;
    static Vec3 point(Axis p){return {float(p.x),float(p.y),float(p.z)};}
    void line(Axis a,Axis b,double radius,Vec3 colour){
        auto d=b-a;
        double length=d.length();
        if(length<.0001)return;
        auto encode=[&](double v){return uint32_t(std::clamp(128.+v*127.5/length,0.,255.));};
        float n=float(encode(d.x)|(encode(d.y)<<8)|(encode(d.z)<<16));
        auto rgb=ridge::scaled(colour,.84f/255.f);
        auto vertex=[&](Axis p,float side){
            return Vertex{point(p),{side,float(radius),n},rgb,1.125f};
        };
        auto l=vertex(a,0),r=vertex(a,1),u=vertex(b,0),v=vertex(b,1);
        dst.insert(dst.end(),{l,u,v,l,v,r});
    }
    void column(Axis a,Axis b,double lower,double upper,Vec3 colour){
        int faces=lower>1.6?12:8;
        auto edge=[&](int i){
            double t=i*(6.283185307179586/faces);
            return Axis{std::cos(t),std::sin(t),0};
        };
        auto u=edge(0);
        for(int i=0;i<faces;++i){
            auto v=edge(i+1);
            auto p=point(b+u*upper),q=point(b+v*upper);
            ridge::quad(dst,point(a+u*lower),point(a+v*lower),q,p,colour,.89f);
            ridge::triangle(dst,point(b),p,q,colour);
            u=v;
        }
    }
    void blade(Axis a,Axis b,Axis chord,double root,double tip,Vec3 colour){
        auto offset=(b-a).cross(chord).unit()*.044;
        Axis u=a-chord*root,v=b-chord*tip,w=b+chord*tip,z=a+chord*root;
        ridge::quad(dst,point(u+offset),point(v+offset),point(w+offset),point(z+offset),colour);
        ridge::quad(dst,point(z-offset),point(w-offset),point(v-offset),point(u-offset),colour);
        auto rim=[&](Axis p,Axis q){
            ridge::quad(dst,point(p-offset),point(q-offset),point(q+offset),point(p+offset),colour);
        };
        rim(u,v);rim(v,w);rim(w,z);rim(z,u);
    }
};
inline const Page* page(const Land& land,double x,double y){
    return land.region&&land.region->country?land.region->country->towers.page(x,y):nullptr;
}
inline void draw(Mesh& dst,const Land& land,double x,double y){
    auto p=page(land,x,y);
    if(!p)return;
    Painter brush{dst};
    land.region->country->towers.visit(*p,
        [&](const Site& s){post(land,s,base(land,s),brush);},
        [&](const Site& a,const Site& b,bool high){cables(land,a,b,high,brush);});
}
} // namespace xc::structures
