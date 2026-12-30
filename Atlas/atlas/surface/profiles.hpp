#pragma once
// Project the actual structural models vertically into the flying-height
// colour and relief sheets. Their absolute heights, paint, roof breaks and
// replacement footprints then agree with the local meshes. No photographs
// or fixed-time shadows are projected.
#include "paint.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace atlas_profiles {
struct Span{
    uint32_t id,first,fixed,local,close,begin,count;
};
struct Point{
    int16_t x,y;
    uint16_t z;
    int16_t u,v;
    uint8_t r,g,b,t;
};
struct Form{
    float x,y,c,s,l,w,low,high;
    uint32_t flags;
};
static_assert(sizeof(Point)==14 && sizeof(Span)==28 && sizeof(Form)==36);
struct Book{
    const uint32_t* header;
    const Span* cells;
    const Form* forms;
    const Point* points;
    explicit Book(const unsigned char* src){
        header=reinterpret_cast<const uint32_t*>(src);
        cells=reinterpret_cast<const Span*>(src+24);
        forms=reinterpret_cast<const Form*>(cells+header[2]);
        points=reinterpret_cast<const Point*>(forms+header[3]);
    }
    bool hidden(float x,float y)const{
        int a=int(std::floor((x+438000.f)/600.f));
        int b=int(std::floor((y+112200.f)/600.f));
        if(a<0||a>=1080||b<0||b>=1700)return false;
        auto id=uint32_t(a+b*1080);
        const Span* last=cells+header[2];
        auto p=std::lower_bound(cells,last,id,[](const Span& u,uint32_t v){return u.id<v;});
        if(p==last||p->id!=id)return false;
        for(uint32_t j=0;j<p->count;j++){
            auto& q=forms[p->begin+j];
            if(!(q.flags&1u))continue;
            float u=x-q.x,v=y-q.y;
            if(std::abs(u*q.c+v*q.s)<=q.l+.7f&&std::abs(v*q.c-u*q.s)<=q.w+.7f)return true;
        }
        return false;
    }
};
struct Layer{
    int n,step,x,y;
    const float* earth;
    uint8_t* rgb;
    uint8_t* kind;
    uint16_t* depth;
    unsigned touched;
    void paint(const Point* p,int e,int b){
        using namespace fields;
        // The projected position is in fortieths of a metre relative to
        // the first sample centre. This keeps adjoining panels identical.
        const auto& a=p[0];const auto& u=p[1];const auto& v=p[2];
        if(a.t==129)return; // rock strata have a separate terrain treatment
        int ax=e+int(a.x),ay=b+int(a.y);
        int bx=e+int(u.x),by=b+int(u.y);
        int cx=e+int(v.x),cy=b+int(v.y);
        int cell=40*step;
        int xi=std::max(0,std::min({ax,bx,cx})),yi=std::max(0,std::min({ay,by,cy}));
        int xe=std::min(cell*(n-1),std::max({ax,bx,cx})),ye=std::min(cell*(n-1),std::max({ay,by,cy}));
        if(xe<xi||ye<yi)return;
        int start=(xi+cell-1)/cell,end=xe/cell;
        int bottom=(yi+cell-1)/cell,top=ye/cell;
        if(start>end||bottom>top)return;
        int64_t ux=bx-ax,uy=by-ay,vx=cx-ax,vy=cy-ay;
        int64_t det=ux*vy-uy*vx;
        // Exclude fascias, undersides and vertical faces, and avoid
        // making a single plank occupy a whole distant 3 metre cell.
        if(det<cell*cell*.126f)return;
        float iz=1.f/float(det);
        float du=float(int(u.z)-int(a.z)),dv=float(int(v.z)-int(a.z));
        float gx=(du*vy-dv*uy)*iz*1.25f,gy=(dv*ux-du*vx)*iz*1.25f;
        if(gx*gx+gy*gy>12.5f)return;
        float tilt=std::clamp(.163f*gy+.049f*gx,-.16f,.16f);
        float light=.976f+tilt;
        int tag=a.t&15;
        if(tag==9)light*=.959f;
        if(tag==11)light*=.932f;
        for(int j=bottom;j<=top;++j)for(int i=start;i<=end;++i){
            int64_t dx=cell*i-ax,dy=cell*j-ay;
            int64_t k=dx*vy-dy*vx,l=dy*ux-dx*uy;
            if(k<0||l<0||k+l>det)continue;
            int at=j*n+i;
            float z=float(a.z)+(float(k)*du+float(l)*dv)*iz;
            auto q=uint16_t(z+.5f);
            if(depth[at]>=q)continue;
            float above=z*.03125f-100.f-earth[at];
            if(above<.65f||!std::isfinite(above))continue;
            // Preserve a surveyed crown higher than a low canopy,
            // platform or porch where the tree itself is clearly seen.
            if(!depth[at]&&above<2.06f&&kind[at]>64)continue;
            if(!depth[at])++touched;
            depth[at]=q;
            auto col=RGB{float(a.r),float(a.g),float(a.b)};
            float fleck=random(uint32_t(x+i*step)*45521u+uint32_t(y+j*step)*7951u)-.5f;
            col=col*light+fleck*7.7f;
            rgb[at*3]=channel(col.r);rgb[at*3+1]=channel(col.g);rgb[at*3+2]=channel(col.b);
            kind[at]=uint8_t(16+std::min(239,int(above*5.f+.5f)));
        }
    }
    void tile(const Book& book,const Span& cell){
        int e=(64300+int(cell.id%1080)*600-x)*40-20*step;
        int b=(-3900+int(cell.id/1080)*600-y)*40-20*step;
        // The fine tier is mostly joinery and handrails. When projected
        // onto metre pixels those become aliased specks on a roof.
        auto a=book.points+cell.first;
        for(unsigned i=0;i+2<cell.fixed+cell.local;i+=3)paint(a+i,e,b);
    }
};
}
extern "C" void skyline_hide(const unsigned char* src,int x,int y,int n,const double* plans,unsigned char* keep){
    atlas_profiles::Book book(src);
    for(int i=0;i<n;i++){
        float u=float(x-502000+plans[i*2]),v=float(y-108000+plans[i*2+1]);
        keep[i]=book.hidden(u,v)?0:1;
    }
}
extern "C" unsigned skyline_top(const unsigned char* src,int n,int step,int x,int y,
                   const uint32_t* active,int length,const float* earth,unsigned char* rgb,
                   unsigned char* kind,uint16_t* depth){
    atlas_profiles::Book book(src);
    atlas_profiles::Layer layer{n,step,x,y,earth,rgb,kind,depth,0};
    for(int i=0;i<length;i++)layer.tile(book,book.cells[active[i]]);
    return layer.touched;
}
