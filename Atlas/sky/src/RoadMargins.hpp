#pragma once
#include "Ridge.hpp"

// Short-lived geometry lookup while generating mapped hedges. Using
// the centre of the nearest raster cell here leaves repeating holes
// along a hedge running nearly parallel with a road.
namespace verge {
using ridge::XY;
class Network {
    struct Section { XY start,d; float inverse,half; };
    static constexpr int pitch=96,cols=24000/pitch,rows=1+9000/pitch;
    std::vector<std::vector<Section>> blocks;
    static int col(float x){return std::clamp(int(x/pitch),0,cols-1);}
    static int row(float y){return std::clamp(int(y/pitch),0,rows-1);}
public:
    Network():blocks(cols*rows){}
    void add(XY a,XY b,float half){
        auto d=b-a;
        if(d.dot(d)<.001f)return;
        const float pad=half+4.f;
        int i0=col(std::min(a.x,b.x)-pad),i1=col(std::max(a.x,b.x)+pad);
        int j0=row(std::min(a.y,b.y)-pad),j1=row(std::max(a.y,b.y)+pad);
        Section line{a,d,1.f/d.dot(d),half};
        for(int j=j0;j<=j1;j++)for(int i=i0;i<=i1;i++)
            blocks[j*cols+i].push_back(line);
    }
    bool clear(XY p,float h)const{
        // Leave room for a brittle outer spray and for the verge.
        float margin=std::clamp(1.19f+.55f*h,1.93f,3.67f);
        for(const auto& s:blocks[row(p.y)*cols+col(p.x)]){
            auto d=p-s.start;
            d=d-s.d*ridge::sat(d.dot(s.d)*s.inverse);
            float r=s.half+margin;
            if(d.dot(d)<r*r)return false;
        }
        return true;
    }
};
struct Briar{XY p;float h,width;};
inline Briar briar(XY p,XY line,XY normal,uint32_t key,int count,float height){
    float offset=.57f*(ridge::grain(key+12)-.5f);
    float sway=.226f*std::sin(.32f*p.x-.384f*p.y)+.69f*(ridge::grain(key+10)-.5f);
    float crown=.18f*std::sin(.97f*p.x+.607f*p.y)+.043f*std::sin(.139f*p.y-.415f*p.x);
    return {p+line*(offset/count)+normal*sway,
            std::clamp(height*(1.f+crown),.83f,3.15f),
            1.28f+.43f*ridge::grain(key+2)};
}
}
