#pragma once
#include "Mesh.hpp"

// Only the visual roadbed changes. Retain the triangles which actually
// received fill, with no paint/depth offset, for the tyres and their shadows.
// Keep this independent of the world vertex buffer (discarded after upload).
struct RoadGrade {
    struct Triangle { Vec3 a,b,c; };
    // Scene's outermost ring meets 300 m terrain. The north/east
    // boundary is also outside Land::meshStep's fine-grid domain.
    static double vertex(const Land& land,double x,double y){
        if(x==0||x==24000){
            double a=std::floor(y/300)*300,t=(y-a)/300;
            return land.height(x,a)*(1-t)+land.height(x,a+300)*t;
        }
        if(y==0||y==9000){
            double a=std::floor(x/300)*300,t=(x-a)/300;
            return land.height(a,y)*(1-t)+land.height(a+300,y)*t;
        }
        return land.meshVertex(x,y);
    }
    static double ground(const Land& land,double x,double y){
        if(x>=60&&x<=23940&&y>=60&&y<=8940)return land.meshHeight(x,y);
        x=std::clamp(x,0.,24000.);
        y=std::clamp(y,0.,9000.);
        if(x==0||x==24000||y==0||y==9000)return vertex(land,x,y);
        double d=land.meshStep(x,y),a=std::floor(x/d)*d,b=std::floor(y/d)*d;
        double u=(x-a)/d,v=(y-b)/d;
        double z1=vertex(land,a+d,b),z2=vertex(land,a,b+d);
        if(u+v<=1)return (1-u-v)*vertex(land,a,b)+u*z1+v*z2;
        return (u+v-1)*vertex(land,a+d,b+d)+(1-v)*z1+(1-u)*z2;
    }
    static constexpr int step=40,cols=24000/step,rows=9000/step;
    std::vector<Triangle> faces;
    std::vector<std::vector<uint32_t>> tiles;
    void reset(){
        faces.clear();tiles.clear();
    }
    static int col(double x){return std::clamp(int(x/step),0,cols-1);}
    static int row(double y){return std::clamp(int(y/step),0,rows-1);}
    void add(Vec3 a,Vec3 b,Vec3 c){
        // A submillimetre sliver can collapse or flip when projected
        // back from tile-local space into single-precision world XY.
        double det=double(b.x-a.x)*(c.y-a.y)-double(b.y-a.y)*(c.x-a.x);
        if(std::abs(det)<1.e-7)return;
        if(det<0)std::swap(b,c);
        if(tiles.empty())tiles.resize(cols*rows);
        auto id=uint32_t(faces.size());
        faces.push_back({a,b,c});
        int ex=col(std::max({a.x,b.x,c.x})),ey=row(std::max({a.y,b.y,c.y}));
        for(int j=row(std::min({a.y,b.y,c.y}));j<=ey;j++)
            for(int i=col(std::min({a.x,b.x,c.x}));i<=ex;i++)tiles[j*cols+i].push_back(id);
    }
    static bool intersect(const Triangle& t,double x,double y,double& h){
        const auto& a=t.a;
        double dx=x-a.x,dy=y-a.y;
        double u=t.b.x-a.x,v=t.b.y-a.y,p=t.c.x-a.x,q=t.c.y-a.y;
        double det=u*q-v*p;
        if(std::abs(det)<1.e-7)return false;
        double b=(dx*q-dy*p)/det,c=(u*dy-v*dx)/det;
        if(b<0||c<0||b+c>1.)return false;
        h=a.z+b*(t.b.z-a.z)+c*(t.c.z-a.z);
        return true;
    }
    double height(const Land& terrain,double x,double y)const{
        if(tiles.empty())return terrain.meshHeight(x,y);
        double z=0;
        bool hit=false;
        for(auto id:tiles[row(y)*cols+col(x)]){
            double h;
            if(!intersect(faces[id],x,y,h))continue;
            if(!hit||h>z)z=h;
            hit=true;
        }
        return hit?z:ground(terrain,x,y);
    }
};
