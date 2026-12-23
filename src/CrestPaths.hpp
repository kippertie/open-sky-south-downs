#pragma once
#include "Ridge.hpp"

// Keep every ground vertex underneath a draped path, even after a terrain
// block changes resolution. A coarse neighbour keeps its shared edge.
namespace crest {
class Paths {
    static constexpr int nx=160,ny=100;
    std::array<uint8_t,nx*ny> fine{};
public:
    static constexpr int span=15;
    bool load(const std::string& root){
        ridge::Map map;
        if(!map.load(root))return false;
        map.segments([&](const ridge::Way& w,ridge::XY a,ridge::XY b){
            bool road=w.kind>=ridge::Lane&&w.kind<=ridge::Dual&&(w.kind>ridge::Lane||w.width>=3.7f);
            if(!road&&(w.kind<ridge::Foot||w.kind>ridge::Track))return;
            a=a-ridge::XY{10200,3300};b=b-ridge::XY{10200,3300};
            auto v=b-a;
            float dd=std::max(1.e-5f,v.dot(v));
            // Account for clipped bends at joins and both wheel tracks.
            const float pad=road?2.f+w.width*.86f:3.f;
            int lo=std::max(0,int((std::min(a.x,b.x)-pad)/span));
            int hi=std::min(nx-1,int((std::max(a.x,b.x)+pad)/span));
            int start=std::max(0,int((std::min(a.y,b.y)-pad)/span));
            int end=std::min(ny-1,int((std::max(a.y,b.y)+pad)/span));
            for(int i=lo;i<=hi;i++)for(int j=start;j<=end;j++){
                ridge::XY p{(i+.5f)*span,(j+.5f)*span};
                ridge::XY d=p-a;
                d=d-v*std::clamp(v.dot(d)/dd,0.f,1.f);
                const float limit=span*.708f+pad;
                if(d.dot(d)<limit*limit)fine[j*nx+i]=1;
            }
        });
        return true;
    }
    bool keep(int x,int y)const{
        if(x<10200||x>=12600||y<3300||y>=4800)return false;
        return fine[(y-3300)/span*nx+(x-10200)/span]!=0;
    }
};
}
