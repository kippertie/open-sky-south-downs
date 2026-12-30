#pragma once
#include "Ridge.hpp"
namespace xc::places {
inline const Atlas* atlas(const Land& land){
    return land.region&&land.region->country?&land.region->country->places:nullptr;
}
inline Cell cell(const Land& land,double x,double y){
    auto* data=atlas(land);return data?data->find(x,y):Cell{};
}
// A mapped bridge supersedes each overlapping section of the older
// short-span mesh. Check both position and alignment at several stations
// to keep lower road or rail crossings under the viaduct independent.
template<class SpanT> inline bool replaces(const Land& land,const SpanT& old){
    if(old.points.size()<2)return false;
    float all=0.f,on=0.f;
    auto a=old.points.front();
    for(size_t i=1;i<old.points.size();++i){
        auto b=old.points[i];
        float u=b.x-a.x,v=b.y-a.y,l=std::hypot(u,v);
        int steps=std::max(1,int(std::ceil(l/21.f)));
        all+=l;
        for(int j=0;j<steps;j++){
            float x=a.x+u*(j+.5f)/steps,y=a.y+v*(j+.5f)/steps;
            if(cell(land,x,y).aligned(x,y,u,v,std::min(3.2f,.3f*old.width)))on+=l/steps;
        }
        a=b;
    }
    return all>0&&on>=.43f*all;
}
template<class DeckT> inline void surfaces(Cell c,DeckT& decks){
    if(!c.contains(Deck))return;
    auto& s=*c.span;
    float x=int(s.id%columns)*600-437700,y=int(s.id/columns)*600-111900;
    auto pos=[&](const Point& q){return Vec3{x+q.x*.025f,y+q.y*.025f,q.z*.03125f-100.f};};
    // The surface's high bits carry the lane class. Geometry is organised
    // as triangles ABC and ACD so the traffic sampler can recover direction.
    auto p=c.p;
    for(unsigned i=0;i<s.fixed+s.local;i+=3,p+=3){
        unsigned k=p->tile>>5;
        if(k>0&&k<=3)decks[k-1].push_back({pos(p[0]),pos(p[1]),pos(p[2])});
    }
}
inline void draw(Mesh& m,Cell c,int part){
    if(!c.span)return;
    const auto& e=*c.span;
    auto size=part==0?e.fixed:part==1?e.local:e.close;
    if(!size)return;
    auto p=c.p+(part>0?e.fixed:0)+(part>1?e.local:0);
    const float x=int(e.id%columns)*600-437700,y=int(e.id/columns)*600-111900;
    auto pos=[&](const Point& v){return Vec3{x+.025f*v.x,y+.025f*v.y,v.z*.03125f-100.f};};
    if(part>0&&size>=10000)m.reserve(m.size()+size);
    for(unsigned k=0;k<size;k+=3,p+=3){
        Vec3 rgb{float(p->red),float(p->green),float(p->blue)};
        auto start=m.size();
        ridge::triangle(m,pos(p[0]),pos(p[1]),pos(p[2]),rgb);
        for(int j=0;j<3;++j){
            auto& v=m[start+j];auto& r=p[j];
            v.kind=1.5f;
            bool stone=p->tile==129;
            v.n={r.u/256.f,r.v/256.f,stone?129.f:float(p->tile&15)};
            if(stone)v.c={r.red/255.f,r.green/255.f,r.blue/255.f};
            if(r.tile&16){v.c.x*=.74f;v.c.y*=.75f;v.c.z*=.77f;}
        }
    }
}
template<class Builder> inline void install(Builder& builder){
    auto& scene=builder.s;
    auto* data=atlas(scene.land);
    if(!data)return;
    data->landmarks([&](Cell c){
        size_t start=scene.world.size();
        draw(scene.world,c,0);builder.finish(start,12800.f,true);
    });
}
}
