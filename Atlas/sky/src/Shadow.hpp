#pragma once
#include "Mesh.hpp"
#include "Solar.hpp"
#include "JMMould.hpp"

// Project into a horizontal reference plane along the solar ray. The
// receiver's actual elevation is used in the fragment so the silhouette
// bends over the terrain. The CPU fallback uses the five-segment plan.
// Metal receives a closed loft in metres relative to the aircraft centre.
struct ShipShadow {
    struct Segment {float x,y,dx,dy;};
    Vec3 centre{};
    Segment part[5]{};
    std::vector<Vec3> shell,tugShell;
    Vec3 tugCentre{};
    void shapeOf(const Flight&);
    float sx=2.06288f,sy=-1.26880f;
    void set(const Flight& f,soaring::Sun sun={}){
        sx=sun.sx();sy=sun.sy();
        centre={float(f.x),float(f.y),float(f.z)};
        auto segment=[&](Axis a,Axis b){
            auto x=[&](Axis v){return float(v.x-sx*v.z);};
            auto y=[&](Axis v){return float(v.y-sy*v.z);};
            return Segment{x(a),y(a),x(b-a),y(b-a)};
        };
        if(f.isGrob()){
            auto fixed=[&](double x,double z){return f.forward*(x+f.cgShift)+f.up*z;};
            auto wing=fixed(grob::quarter(0),grob::height(0));
            auto tip=fixed(grob::quarter(grob::halfSpan),grob::height(grob::halfSpan));
            part[0]=segment(wing,tip-f.right*grob::halfSpan+f.up*f.flexLeft);
            part[1]=segment(wing,tip+f.right*grob::halfSpan+f.up*f.flexRight);
            auto tail=fixed(-grob::tailArm,grob::tailHeight);
            auto neck=fixed(-1.62,0.);
            part[2]=segment(fixed(grob::nose,grob::propellerZ),neck);
            part[3]=segment(tail-f.right*1.69,tail+f.right*1.69);
            part[4]=segment(neck,fixed(-4.73,0.));return;
        }
        auto local=[&](double x,double z){
            return f.forward*(x+lak17::dx+f.cgShift)+f.up*(z+lak17::dz);
        };
        Axis root=local(lak17::quarter(0.),lak17::height(0.));
        Axis tip=local(-.161,lak17::height(9.));
        part[0]=segment(root,tip-f.right*9.+f.up*f.flexLeft);
        part[1]=segment(root,tip+f.right*9.+f.up*f.flexRight);
        Axis neck=local(-1.15,lak17::axis);
        part[2]=segment(local(1.97,.004),neck);
        Axis tail=local(-3.932,lak17::tailZ);
        part[3]=segment(tail-f.right*lak17::tailHalf,tail+f.right*lak17::tailHalf);
        part[4]=segment(neck,local(-4.17,lak17::axis));
    }
    float mask(float x,float y,float z) const{
        float h=centre.z-z;
        if(h<0||h>142.f)return 0;
        x+=h*sx-centre.x;
        y+=h*sy-centre.y;
        if(x*x+y*y>32.f*32.f)return 0;
        float blur=.06f+.009f*h,cover=0;
        for(int i=0;i<5;i++){
            auto a=part[i];
            float u=x-a.x,v=y-a.y;
            float t=std::clamp((u*a.dx+v*a.dy)/(.0001f+a.dx*a.dx+a.dy*a.dy),0.f,1.f);
            u-=t*a.dx;v-=t*a.dy;
            float r=i<2?.49f-.34f*t:i==2?.345f:i==3?.17f:.12f;
            float opacity=std::clamp(.5f+(r-std::sqrt(u*u+v*v))/(2.f*blur),0.f,1.f);
            cover=std::max(cover,opacity*std::min(1.f,r/blur));
        }
        return cover*std::min(1.f,(142.f-h)*.021f);
    }
};
