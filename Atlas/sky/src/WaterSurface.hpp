#pragma once
#include "Scene.hpp"
#include "WaterCrew.hpp"

namespace activity::water {
inline bool waterMask(uint32_t mask){
    return (mask&255u)<128u&&((mask>>29)&3u)!=2u&&!(mask>>31)&&((mask>>8)&255u)<=27u;
}
inline bool nationalWater(const Scene& scene,double x,double y,bool marine){
    if(!scene.land.region||!scene.land.region->country)return false;
    unsigned cover=scene.land.region->country->nationalCover(x,y);
    return cover==6||(marine&&cover==0);
}
// Evaluate the triangles that were streamed for this frame. A wake may
// cross several detail pages or run alongside a bank whose elevation rises
// above the cached centreline. Every patch keeps its own surface datum.
inline bool waterPoint(const Scene& scene,Axis& p,bool marine){
    auto* tile=scene.district.find(float(p.x),float(p.y));
    if(tile){
        if(tile->map.empty())return false;
        if(!waterMask(tile->at(float(p.x),float(p.y))))return false;
        const auto& surface=tile->relief;
        double step=surface.step;
        if(surface.draw&&step>=2.5&&step<=10.){
            int stride=int(600./step);
            if(surface.mesh.size()>=size_t(6*stride*stride)){
                double x=(p.x-tile->x)/step,y=(p.y-tile->y)/step;
                int i=std::clamp(int(x),0,stride-1),j=std::clamp(int(y),0,stride-1);
                double u=x-i,v=y-j;
                const auto* f=surface.mesh.data()+6*(j*stride+i);
                double z=u+v<=1.?(1.-u-v)*f[0].p.z+u*f[1].p.z+v*f[2].p.z:
                                 (u+v-1.)*f[5].p.z+(1.-u)*f[2].p.z+(1.-v)*f[1].p.z;
                if(std::abs(z-p.z)>(marine?.62:.36))return false;
                p.z=z;
            }
        }
        p.z+=.028;
        return true;
    }
    if(!nationalWater(scene,p.x,p.y,marine))return false;
    p.z+=.033;
    return true;
}

inline Vec3 yn(Axis p){return {float(p.x),float(p.y),float(p.z)};}

inline void foamPatch(Scene& scene,Axis p,Axis tangent,double length,double width,
                      float opacity,uint32_t key,bool marine,Vec3 colour){
    if(opacity<.021f||length<.11||width<.023)return;
    Axis side{-tangent.y,tangent.x,0.};
    if(!waterPoint(scene,p,marine))return;
    Axis start=p;
    start.z-=.028;
    Axis perimeter[6];
    for(int i=0;i<6;++i){
        double angle=i*2.*M_PI/6.;
        double ragged=.80+.42*grain(key+273u*uint32_t(i));
        perimeter[i]=start+(tangent*(std::cos(angle)*length)+side*(std::sin(angle)*width))*ragged;
        if(!waterPoint(scene,perimeter[i],marine))return;
    }
    // All water motion shares the existing depth-tested translucent
    // pass. In opaque scenery alpha-to-coverage left disconnected dots
    // on the surface and the single-sample fallback lost opacity.
    auto& out=scene.nearbyGlass;
    const Axis eye{scene.cam.eye.x,scene.cam.eye.y,scene.cam.eye.z};
    const auto material=elements::wakeTag();
    const auto edgeColour=blend(colour,marine?Vec3{.45f,.59f,.63f}:Vec3{.47f,.57f,.55f},.19f);
    Vertex centre{yn(p-eye),{0,0,opacity},colour,material};
    Vertex rim[6];
    for(int i=0;i<6;++i){
        float phi=float(i*2.*M_PI/6.);
        rim[i]={yn(perimeter[i]-eye),{std::cos(phi),std::sin(phi),opacity*.247f},edgeColour,material};
    }
    for(int j=0;j<6;++j)out.insert(out.end(),{centre,rim[j],rim[(j+1)%6]});
}

// Scan the cells touched between two ribbon rows. At reduced detail,
// a single pair of rows can straddle several two-metre survey cells.
inline bool waterSpan(const Scene& scene,bool sea,const std::array<Axis,4>& border){
    struct Edge {double x0,y0,x1,y1,slope;};
    std::array<Edge,4> edges;
    for(size_t i=0;i<edges.size();++i){
        Axis a=border[i],b=border[(i+1)%border.size()];
        if(a.y>b.y)std::swap(a,b);
        edges[i]={a.x,a.y,b.x,b.y,b.y>a.y?(b.x-a.x)/(b.y-a.y):0.};
    }
    const auto [low,high]=std::minmax_element(border.begin(),border.end(),
        [](Axis a,Axis b){return a.y<b.y;});
    const reach::Page* tile=nullptr;
    for(int y=int(std::floor(low->y*.5))*2;y<high->y;y+=2){
        double left=std::numeric_limits<double>::infinity(),right=-left;
        for(const auto& edge:edges){
            if(edge.y1<=y||edge.y0>=y+2)continue;
            const double x0=y>edge.y0?edge.x0+(y-edge.y0)*edge.slope:edge.x0;
            const double x1=y+2<edge.y1?edge.x0+(y+2-edge.y0)*edge.slope:edge.x1;
            left=std::min({left,x0,x1});
            right=std::max({right,x0,x1});
        }
        if(left>=right)continue;
        const int end=int(std::ceil(right*.5))*2;
        for(int x=int(std::floor(left*.5))*2;x<end;){
            if(!tile||x<tile->x||x>=tile->x+reach::size||y<tile->y||y>=tile->y+reach::size)
                tile=scene.district.find(float(x+1),float(y+1));
            if(tile){
                if(tile->map.empty())return false;
                const int stop=std::min(end,tile->x+reach::size);
                const auto* first=tile->map.data()+tile->cell(float(x+1),float(y+1));
                for(const auto* p=first;p<first+(stop-x)/2;++p)if(!waterMask(*p))return false;
                x=stop;
            }else{
                if(!nationalWater(scene,x+1.,y+1.,sea))return false;
                // The national cover grid and page boundaries align at 20 m.
                x=(int(std::floor(x/20.))+1)*20;
            }
        }
    }
    return true;
}

// A ribbon of changing width. Each output sample lies on a water triangle.
template<class Stroke>
inline void wavelet(Scene& scene,bool sea,Vec3 colour,int steps,Stroke shape,
                    float tag=elements::rippleTag(),float length=1.f){
    const Axis eye{scene.cam.eye.x,scene.cam.eye.y,scene.cam.eye.z};
    constexpr int count=3;
    Vertex rows[2][count];
    const auto world=[&](const Vertex& v){return eye+Axis{v.p.x,v.p.y,v.p.z};};
    bool previous=false;
    for(int i=0;i<=steps;i++){
        float u=float(i)/steps;
        Axis centre,delta;
        float alpha=shape(u,centre,delta);
        auto* now=rows[i&1];auto* last=rows[1-(i&1)];
        bool safe=true;
        for(int j=0;j<count;++j){
            float edge=float(j-1);
            Axis p=centre+delta*edge;
            if(!waterPoint(scene,p,sea)){safe=false;break;}
            p.z-=.009;
            now[j]={yn(p-eye),{u*length,edge,alpha*(j==1?1.f:.319f)},colour,tag};
        }
        if(safe&&previous&&waterSpan(scene,sea,{world(last[0]),world(last[2]),world(now[2]),world(now[0])}))
            for(int j=0;j<count-1;++j)scene.nearbyGlass.insert(scene.nearbyGlass.end(),
            {last[j],last[j+1],now[j],last[j+1],now[j+1],now[j]});
        previous=safe;
    }
}

} // namespace activity::water
