#pragma once
#include "PlacesGeometry.hpp"

namespace activity::places {
// Cut the projected court out of the very triangles used to draw the
// ground. A regular net of samples misses diagonal ridges between points
// and can leave holes. Split at each 300 m boundary before choosing the
// lattice, so the core and an adjoining national page may differ.
template<class Emit>
inline void againstTerrain(const Scene& scene,V centre,V right,V forward,double w,double h,Emit emit){
    const double dx=std::abs(right.x)*w+std::abs(forward.x)*h;
    const double dy=std::abs(right.y)*w+std::abs(forward.y)*h;
    const double west=centre.x-dx,east=centre.x+dx,south=centre.y-dy,north=centre.y+dy;
    auto cut=[&](V a,V b,V c){
        // Local coordinates retain sub-centimetre accuracy in Scotland.
        V points[2][10]={{a-centre,b-centre,c-centre}};
        int n=3,k=0;
        auto edge=[&](V direction,double limit){
            if(n<3)return;
            V* in=points[k],*out=points[1-k];
            V last=in[n-1];
            double d=limit-last.dot(direction);
            int m=0;
            for(int i=0;i<n;i++){
                V here=in[i];
                double e=limit-here.dot(direction);
                if((d>0.&&e<0.)||(d<0.&&e>0.))out[m++]=last+(here-last)*(d/(d-e));
                if(e>=0.)out[m++]=here;
                last=here;d=e;
            }
            k=1-k;n=m;
        };
        edge(right,w);edge(right*(-1.),w);
        edge(forward,h);edge(forward*(-1.),h);
        auto cell=points[k];
        for(int j=2;j<n;j++){
            if((cell[j-1]-cell[0]).cross(cell[j]-cell[0]).z<=.000001)continue;
            emit(cell[0]);emit(cell[j-1]);emit(cell[j]);
        }
    };
    for(double ty=300.*std::floor(south/300.);ty<north;ty+=300.)
    for(double tx=300.*std::floor(west/300.);tx<east;tx+=300.){
        auto page=scene.district.find(float(tx+150.),float(ty+150.));
        if(page&&(page->relief.mesh.empty()||page->core))page=nullptr;
        double step=page?(page->relief.step>0?page->relief.step:page->pitch()):scene.land.meshStep(tx+150.,ty+150.);
        double x0=std::max(tx,step*std::floor(west/step)),y0=std::max(ty,step*std::floor(south/step));
        double x1=std::min(tx+300.,east),y1=std::min(ty+300.,north);
        for(double y=y0;y<y1;y+=step)for(double x=x0;x<x1;x+=step){
            if(page){
                int i=int((x-page->x)/step),j=int((y-page->y)/step);
                size_t offset=6u*(j*int(600./step)+i);
                if(offset+5<page->relief.mesh.size()){
                    auto q=page->relief.mesh.data()+offset;
                    cut(vector(q[0].p),vector(q[1].p),vector(q[2].p));
                    cut(vector(q[3].p),vector(q[4].p),vector(q[5].p));
                    continue;
                }
            }
            auto at=[&](double u,double v){return V{u,v,scene.land.meshVertex(u,v)};};
            auto lo=at(x,y),b=at(x+step,y),c=at(x,y+step),hi=at(x+step,y+step);
            cut(lo,b,c);cut(c,b,hi);
        }
    }
}
} // namespace activity::places
