#pragma once
#include "Reach.hpp"
#include "Woodland.hpp"
#include "GBNeedles.hpp"
#include <bitset>

// The 12 km survey and the wider terrain share 60 m vertices around
// every edge. Only keep the surrounding blocks and visible close objects.
// Mesh generation never controls the simulation's ground/contact queries.
namespace gb {
constexpr int around=7,nearby=5,reliefCount=around*around,slots=reliefCount+nearby*nearby;
using Aperture=std::bitset<100>;
struct Cell {
    Aperture cut;
    int x=INT32_MIN,y=INT32_MIN;
    reach::Layer layer;
};
inline void terrain(Mesh& m,const Land& land,int X,int Y,const Aperture& cut){
    constexpr int steps=100;
    // One halo vertex for matching central differences in adjacent cells.
    float z[steps+3][steps+3];
    for(int j=-1;j<=steps+1;++j)for(int i=-1;i<=steps+1;++i)
        z[j+1][i+1]=float(land.height(X+60*i,Y+60*j));
    Vertex line[2][steps+1];
    m.reserve(steps*steps*6);
    for(int j=0;j<=steps;++j){
        auto row=line[j&1],prev=line[1-(j&1)];
        for(int i=0;i<=steps;++i){
            float a=(z[j+1][i]-z[j+1][i+2])/120.f,b=(z[j][i+1]-z[j+2][i+1])/120.f;
            float c=1.f/std::sqrt(1.f+a*a+b*b);
            row[i]={{float(X+60*i),float(Y+60*j),z[j+1][i+1]},{a*c,b*c,c},{1.076f,1.02f,.98f},0.f};
            if(i&&j&&!cut[(j-1)/10*10+(i-1)/10]){
                m.push_back(prev[i-1]);m.push_back(prev[i]);m.push_back(row[i-1]);
                m.push_back(row[i-1]);m.push_back(prev[i]);m.push_back(row[i]);
            }
        }
    }
}
// A close woodland and town pass outside the georeferenced building survey.
// Tree crowns and roof silhouettes are representative, not surveyed objects.
inline void life(Mesh& m,const Land& land,int X,int Y){
    needles(m,land,X,Y);
    if(atlas(X+600,Y+600)>=0)return;
    auto tri=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 col){
        for(auto p:{a,b,c})m.push_back({p,{0,0,1},col,1.f});
    };
    float z[21][21];
    for(int j=0;j<=20;j++)for(int i=0;i<=20;i++)z[j][i]=land.height(X+60*i,Y+60*j);
    for(int j=0;j<60;j++)for(int i=0;i<60;i++){
        int x=X+i*20+10,y=Y+j*20+10;
        const uint8_t cls=land.region->country->nationalCover(x,y);
        if(cls!=2&&cls!=3)continue;
        uint32_t seed=uint32_t(x)*371537u+uint32_t(y)*1245883u;
        auto random=[&](){
            seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
            return float(seed>>8)*(1.f/16777216.f);
        };
        random();random();
        float dx=random()*10-5,dy=random()*10-5;
        float a=(i%3*20+10+dx)/60,b=(j%3*20+10+dy)/60;
        int u=i/3,v=j/3;
        float sw=z[v][u],se=z[v][u+1],nw=z[v+1][u],ne=z[v+1][u+1];
        float h=a+b<1?sw+(se-sw)*a+(nw-sw)*b:ne+(nw-ne)*(1-a)+(se-ne)*(1-b);
        float px=x+dx,py=y+dy;
        if(cls==2){
            float slopeX=(a+b<1?se-sw:ne-nw)/60.f,slopeY=(a+b<1?nw-sw:ne-se)/60.f;
            float height=13+10*random();
            // Use the original South Downs tree views. Broad clumps hide
            // the regular cell pitch and loosely follow the ground slope.
            grove::plant(m,m,seed,{px,py,h-.4f},height,1.34f,false,.98f,.36f,slopeX,slopeY);
            if(random()<.72f){
                float ex=dx>0?-8:8,ey=dy>0?-8:8;
                float shortH=height*(.53f+.38f*random());
                grove::plant(m,m,seed,{px+ex,py+ey,h+ex*slopeX+ey*slopeY-.4f},
                             shortH,1.27f,false,.93f,.21f,slopeX,slopeY);
            }
        }else{
            if(random()<.19f){
                grove::plant(m,m,seed,{px,py,h-.38f},9.f+float(i%6),1.15f,false,.94f);
                continue;
            }
            float theta=.17f*std::sin(.002f*x+.0017f*y)+(random()<.48f?1.570796f:0);
            float l=5+4*random(),r=3.4f+2*random(),roof=h+4+4.6f*random();
            float ax=l*std::cos(theta),ay=l*std::sin(theta),bx=-r*std::sin(theta),by=r*std::cos(theta);
            Vec3 p[4],base[4];
            float t=.38f+.26f*random(),s=.22f+.18f*random();
            for(int k=0;k<4;k++){
                int along=(k==1||k==2)?1:-1,side=k>=2?1:-1;
                p[k]={px+along*ax+side*bx,py+along*ay+side*by,roof};
                base[k]=p[k];base[k].z=h-4;
            }
            for(int k=0;k<4;k++){
                float g=k==0?1:k==1?.79f:k==2?.67f:.88f;
                Vec3 wall{t*g,.94f*t*g,.83f*t*g};
                int b=(k+1)&3;
                tri(base[k],base[b],p[b],wall);tri(base[k],p[b],p[k],wall);
            }
            Vec3 a0{px-ax,py-ay,roof+2.5f},a1{px+ax,py+ay,roof+2.5f};
            Vec3 tile{s*1.15f,s*.89f,s*.78f},slate{s*.74f,s*.71f,s*.68f};
            tri(p[0],p[1],a1,tile);tri(p[0],a1,a0,tile);
            tri(p[2],p[3],a0,slate);tri(p[2],a0,a1,slate);
            tri(p[1],p[2],a1,slate);tri(p[3],p[0],a0,tile);
        }
    }
}
struct Window {
    std::array<Cell,slots> cells;
    uint64_t sequence=0;
    template<class Visible>
    void update(const Land& land,const reach::Window& pages,Vec3 eye,Visible visible){
        for(auto& p:cells)p.layer.draw=false;
        if(!land.region||!land.region->country)return;
        for(int pass=0;pass<2;++pass){
            int w=pass?nearby:around,d=pass?1200:6000;
            int ix=int(std::floor((eye.x-west)/d)),iy=int(std::floor((eye.y-south)/d));
            for(int j=iy-w/2;j<=iy+w/2;++j)for(int i=ix-w/2;i<=ix+w/2;++i){
                int x=west+i*d,y=south+j*d;
                float X=x+.5f*d,Y=y+.5f*d;
                if(xc::contains(X,Y))continue;
                bool survey=atlas(X,Y)>=0;
                if(pass&&survey&&(x!=-73200||y!=-23400))continue;
                if(!visible({X-eye.x,Y-eye.y,675.f-eye.z},{.5f*d+12,.5f*d+12,870.f}))continue;
                auto& p=cells[(pass?reliefCount:0)+((j%w+w)%w)*w+(i%w+w)%w];
                // A detailed face owns its complete 600 m area. Cut out
                // exactly those cells, restoring them when a page leaves
                // the cache or its terrain is culled independently.
                Aperture cut;
                if(!pass&&survey&&std::abs(X-eye.x)<7000&&std::abs(Y-eye.y)<7000)
                    for(int b=0;b<10;++b)for(int a=0;a<10;++a){
                        auto q=pages.find(float(x+600*a+300),float(y+600*b+300));
                        cut[b*10+a]=q&&q->relief.draw;
                    }
                if(p.x!=x||p.y!=y||cut!=p.cut){
                    p.x=x;p.y=y;p.cut=cut;p.layer.mesh.clear();
                    if(pass)life(p.layer.mesh,land,x,y);
                    else terrain(p.layer.mesh,land,x,y,cut);
                    p.layer.serial=++sequence;
                }
                p.layer.draw=!p.layer.mesh.empty();
            }
        }
    }
};
}
