#pragma once
#include "AtlasStreetIndex.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

// Source ways often end halfway through a gentle bend. Within one way
// the national pack has a common mitre. At the join of two ways the two
// perpendicular cuts can leave a wedge missing through the road and kerb.
namespace xcstreets {
struct StreetJoints {
    struct End {
        uint32_t point;
        unsigned segment;
        bool last;
    };
    std::vector<Segment> roads;
    unsigned matched=0;

    // Traverse the first segment into the vertex and the second one out.
    // Either can have been digitised in the opposite direction.
    static bool meet(Segment& a,bool tail,Segment& b,bool finish){
        using ridge::XY;
        if(&a==&b||a.kind!=b.kind||a.half!=b.half||a.half<1000||a.half>7500)return false;
        if((a.flags&(tail?4:2))||(b.flags&(finish?4:2)))return false;
        auto& ax=tail?a.rx:a.lx;
        auto& ay=tail?a.ry:a.ly;
        auto& bx=finish?b.rx:b.lx;
        auto& by=finish?b.ry:b.ly;
        int sign=tail==finish?-1:1;
        if(ax==sign*bx&&ay==sign*by)return false;
        auto heading=[](const Segment& p){
            return XY{(p.bx-p.ax)/32.f,(p.by-p.ay)/32.f};
        };
        XY f=heading(a),g=heading(b);
        float p=f.length(),q=g.length();
        if(p<.25f||q<.25f||p>18.1f||q>18.1f)return false;
        f=f*((tail?1.f:-1.f)/p);g=g*((finish?-1.f:1.f)/q);
        float cosine=f.dot(g);
        if(cosine<.12f)return false;
        XY m=(f+g).left()*(1.f/(1.f+cosine));
        // Avoid folding an outer pavement or reversing a short section.
        float outer=.001f*a.half+(a.kind<=2?2.23f:1.73f);
        if(outer*std::abs(m.dot(f))>.47f*std::min(p,q))return false;
        int x=int(std::lround(m.x*10000.f))*(tail?1:-1);
        int y=int(std::lround(m.y*10000.f))*(tail?1:-1);
        ax=int16_t(x);ay=int16_t(y);bx=int16_t(sign*x);by=int16_t(sign*y);
        return true;
    }
    // Each street segment belongs to its midpoint. Collect nearby segments
    // before fitting mitres, then let each survey draw just the area it
    // owns. This also deals with ways crossing a corner of four pages.
    void adjoining(const reach::Page& tile){
        constexpr int width=600*32,pad=40*32;
        for(int slot=0;slot<9;++slot){
            Index src(tile.adjoining[slot]);
            int dx=(slot%3-1)*width,dy=(slot/3-1)*width;
            for(unsigned k=0;k<src.count;++k){
                Segment s;
                std::memcpy(&s,src.bytes+sizeof(s)*k,sizeof(s));
                int x=s.ax+dx,y=s.ay+dy,u=s.bx+dx,v=s.by+dy;
                // Include a second length for the neighbour of an end.
                // Test at full precision before narrowing from page offsets.
                if(std::min(x,u)>width+pad||std::max(x,u)<-pad||
                   std::min(y,v)>width+pad||std::max(y,v)<-pad||
                   std::abs(x-u)>580||std::abs(y-v)>580)continue;
                s.ax=int16_t(x);s.ay=int16_t(y);
                s.bx=int16_t(u);s.by=int16_t(v);
                roads.push_back(s);
            }
        }
    }
    explicit StreetJoints(const Index& idx,const reach::Page* tile=nullptr):roads(idx.count){
        if(idx.count)std::memcpy(roads.data(),idx.bytes,idx.count*sizeof(Segment));
        if(tile)adjoining(*tile);
        if(roads.empty())return;
        std::vector<End> ends;
        ends.reserve(2*roads.size());
        auto point=[](int16_t x,int16_t y){return (uint32_t(uint16_t(x))<<16)|uint16_t(y);};
        for(unsigned i=0;i<roads.size();++i){
            auto& s=roads[i];
            ends.push_back({point(s.ax,s.ay),i,false});
            ends.push_back({point(s.bx,s.by),i,true});
        }
        std::sort(ends.begin(),ends.end(),[](const End& a,const End& b){
            return a.point!=b.point?a.point<b.point:a.segment<b.segment;
        });
        for(size_t i=0,j;i<ends.size();i=j){
            for(j=i+1;j<ends.size()&&ends[j].point==ends[i].point;++j){}
            if(j-i!=2)continue; // dead end or intersection
            auto a=ends[i],b=ends[i+1];
            matched+=meet(roads[a.segment],a.last,roads[b.segment],b.last);
        }
    }
};
} // namespace xcstreets
