#pragma once
#include "Core.hpp"
#include "JMMould.hpp"
#include "Airframe.hpp"
#include "PilotSites.hpp"
#include <limits>

// Physical envelopes deliberately live outside visibility lists. A thin
// obstacle must remain solid when the pilot turns away or the LOD changes.
namespace strike {
struct Tree {
    float x,y,z,h,r;
    bool shrub;
    static Tree from(const pilotveg::Site& s){
        bool bush=s.type>=12||s.h<2.2f;
        float r=std::clamp(s.width*(bush?.40f:.37f),.2f*s.h,(bush?.94f:.46f)*s.h);
        return {s.x,s.y,s.z,s.h,std::min(r,13.f),bush};
    }
};
struct Solid {
    float x,y,ux,uy,length,width,base,eave,rise;
    Contact cause;
};
// Clip a finite line to a convex volume. Each inequality is expressed at
// both ends, so a segment can strike even when neither endpoint is inside.
struct Clip {
    double lo=0,hi=1;
    bool edge(double a,double b){
        if(a<=0&&b<=0)return true;
        if(a>0&&b>0)return false;
        if(a>0)lo=std::max(lo,a/(a-b));else hi=std::min(hi,a/(a-b));
        return lo<=hi;
    }
    bool slab(double a,double b,double width){return edge(a-width,b-width)&&edge(-a-width,-b-width);}
};
struct Probe {
    Axis a,b;double radius;int side;
    bool hit(const Solid& s)const{
        auto local=[&](Axis p){
            double x=p.x-s.x,y=p.y-s.y;
            return Axis{x*s.ux+y*s.uy,y*s.ux-x*s.uy,p.z};
        };
        Axis u=local(a),v=local(b);
        Clip c;
        if(!c.slab(u.x,v.x,s.length+radius)||!c.slab(u.y,v.y,s.width+radius)||
           !c.edge(s.base-u.z-radius,s.base-v.z-radius))return false;
        double top=s.eave+s.rise+radius,k=s.rise/std::max(.1f,s.width);
        return c.edge(u.z-top+k*u.y,v.z-top+k*v.y)&&c.edge(u.z-top-k*u.y,v.z-top-k*v.y);
    }
    bool hit(const Tree& s)const{
        double rz=(s.shrub?.52:.375)*s.h;
        Axis centre{s.x,s.y,s.z+s.h-rz};
        auto ellipsoid=[&](Axis p){
            return Axis{(p.x-centre.x)/(s.r+radius),(p.y-centre.y)/(s.r+radius),(p.z-centre.z)/(rz+radius)};
        };
        Axis u=ellipsoid(a),v=ellipsoid(b)-u;
        Axis q=u+v*std::clamp(-u.dot(v)/std::max(v.dot(v),1.e-14),0.,1.);
        if(q.dot(q)<=1.)return true;
        // Leave actual space under the outer canopy. The trunk is a
        // separate cylinder which extends partway through the crown.
        if(s.shrub)return false;
        Clip c;
        if(!c.edge(s.z-a.z-radius,s.z-b.z-radius)||!c.edge(a.z-centre.z,b.z-centre.z))return false;
        double x=a.x-s.x,y=a.y-s.y,dx=b.x-a.x,dy=b.y-a.y;
        double t=std::clamp(-(x*dx+y*dy)/std::max(1.e-14,dx*dx+dy*dy),c.lo,c.hi);
        double r=radius+std::clamp(.015*s.h,.055,.39);
        return (x+t*dx)*(x+t*dx)+(y+t*dy)*(y+t*dy)<=r*r;
    }
};
struct Envelope {
    // Five chordwise samples also cover thin posts near the wing root.
    std::array<Probe,6+2*(5*(std::size(lak17::ribs)-1)+3)> lines;
    size_t count=0;
    Axis origin;
    void place(const Flight& f,Axis prior){
        count=0;origin={f.x,f.y,f.z};
        auto body=[&](double fore,double span,double height){
            return origin+f.forward*(fore+f.cgShift)+f.right*span+f.up*height;
        };
        Axis sweep=prior-origin;
        auto probe=[&](Axis a,Axis b,double radius,int side=0){
            lines[count++]={a,b,radius,side};
        };
        probe(body(1.97,0,-.04),body(-.48,0,.04),.32);
        probe(body(.68,0,.15),body(.68,0,.40),.20);
        probe(body(-.48,0,.04),body(-4.15,0,.21),.125);
        probe(body(-4.05,0,.18),body(-4.16,0,1.32),.105);
        probe(body(-4.08,-1.28,1.31),body(-4.08,1.28,1.31),.11);
        if(f.surfaces.gear>.01)
            probe(body(ship::gearAxleX(f.surfaces.gear),0,ship::gearAxleZ(f.surfaces.gear)),body(.01,0,-.29),.16);
        for(int side:{-1,1}){
            double flex=side<0?f.flexLeft:f.flexRight;
            Axis leading{},trailing{};
            for(const auto& rib:lak17::ribs){
                double y=rib.y;
                double bend=(flex-f.structure.mode)*ship::flexShape(y)+f.structure.mode*Structure::shape(ship::eta(y));
                Axis front=body(rib.leading+lak17::dx,side*y,lak17::height(y)+lak17::dz+bend);
                Axis rear=front-f.forward*rib.chord;
                if(y>0){
                    probe(leading,front,.064,side);
                    probe(leading*.75+trailing*.25,front*.75+rear*.25,.071,side);
                    probe((leading+trailing)*.5,(front+rear)*.5,.075,side);
                    probe(leading*.25+trailing*.75,front*.25+rear*.75,.069,side);
                    probe(trailing,rear,.045,side);
                }
                leading=front;trailing=rear;
            }
            Axis winglet=body(-.568,side*9.,.927+flex);
            probe(leading,winglet,.08,side);probe(trailing,winglet,.07,side);
            probe(winglet+sweep,winglet,.08,side);
        }
    }
    template<class T> bool hits(Flight& f,const T& target)const{
        for(size_t i=0;i<count;++i)if(lines[i].hit(target)){
            f.landing.hitSide=lines[i].side;return true;
        }
        return false;
    }
};
// One centre entry per plant. Structures span all the cells they cover.
struct Grid {
    static constexpr int pitch=32;
    int x0,y0,w,h;
    struct Link {int item,next;};
    std::vector<int> heads;
    std::vector<Link> links;
    std::vector<Tree> trees;
    std::vector<Solid> walls;
    Grid(int x,int y,int width,int height):x0(x),y0(y),w((width+31)/32),h((height+31)/32),heads(w*h,-1){}
    template<class Use> void cells(double x,double y,double a,double b,Use use)const{
        int x1=std::clamp(int(std::floor((x-a-x0)/pitch)),0,w-1),x2=std::clamp(int(std::floor((x+a-x0)/pitch)),0,w-1);
        int y1=std::clamp(int(std::floor((y-b-y0)/pitch)),0,h-1),y2=std::clamp(int(std::floor((y+b-y0)/pitch)),0,h-1);
        for(int j=y1;j<=y2;j++)for(int i=x1;i<=x2;i++)use(j*w+i);
    }
    void link(int index,int item){
        links.push_back({item,heads[index]});heads[index]=int(links.size())-1;
    }
    void plant(const pilotveg::Sites& sites){
        trees.reserve(trees.size()+sites.size());links.reserve(links.size()+sites.size());
        for(auto& s:sites)if(s.h>.55f){
            cells(s.x,s.y,0,0,[&](int i){link(i,int(trees.size()));});
            trees.push_back(Tree::from(s));
        }
    }
    void add(Solid s){
        double a=std::abs(s.ux)*s.length+std::abs(s.uy)*s.width;
        double b=std::abs(s.uy)*s.length+std::abs(s.ux)*s.width;
        cells(s.x,s.y,a,b,[&](int i){link(i,-1-int(walls.size()));});walls.push_back(s);
    }
    Contact check(Flight& f,Axis prior,Envelope& craft)const{
        Contact result=Contact::None;
        cells(f.x,f.y,23,23,[&](int cell){
            for(int i=heads[cell];i>=0&&result==Contact::None;i=links[i].next){
                int id=links[i].item;
                if(id>=0){
                    auto& t=trees[id];
                    if(t.z+t.h+9.4<f.z||std::abs(f.x-t.x)>9.4+t.r||std::abs(f.y-t.y)>9.4+t.r)continue;
                    if(!craft.count)craft.place(f,prior);
                    if(craft.hits(f,t))result=Contact::Tree;
                }else{
                    auto& s=walls[-1-id];
                    if(s.eave+s.rise+9.4<f.z)continue;
                    if(!craft.count)craft.place(f,prior);
                    if(craft.hits(f,s))result=s.cause;
                }
            }
        });
        return result;
    }
};
}
