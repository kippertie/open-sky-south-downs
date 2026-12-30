// Render-time centre rotation, distance response, contact and replay.
#include "RoadExhibit.hpp"
#include <cassert>
#include <cstdio>
#include <set>

using namespace groundfleet;
static V vector(P p){return {p.x,p.y,p.z};}

int main(){
    double worst=0.,minClear=2.,maxLocal=0.;
    size_t poses=0,faces=0,vertices=0;
    std::set<int> designs;
    auto& fleet=road::stock();
    for(int i=0;i<cars::count;i++){
        auto& car=cars::menu[i];
        int style=i-cars::first(car.family);
        const auto& r=cars::rims(car);
        assert(r.ratio>.53&&r.ratio<.78&&r.bolts>=4&&r.bolts<=6);
        designs.insert(int(r.type));
        for(int level=0;level<4;level++){
            const auto& src=fleet.body[car.family][style][level];
            const auto& moving=fleet.wheels[car.family][style][level];
            if(level<2){for(auto part:moving.span)assert(!part.last);continue;}
            for(int pos=0;pos<4;pos++){
                auto group=moving.span[pos];
                assert(group.first>group.back&&group.last>group.first&&group.last<=src.size()&&group.first%3==0&&group.last%3==0);
                if(pos)assert(moving.span[pos-1].last<=group.first);
                double axle=(pos&1?.5:-.5)*car.base;
                for(uint32_t idx=group.first;idx<group.last;idx++){
                    auto p=src[idx].p;
                    double radius=std::hypot(p.x-axle,p.z-car.rim);
                    assert((pos>1?p.y:-p.y)>.33*car.width);
                    maxLocal=std::max(maxLocal,radius/car.rim);
                    assert(radius<=car.rim*r.ratio);
                    minClear=std::min(minClear,car.rim-radius);
                }
            }
            Mesh dst;
            auto paint=road::colours(car.family,1591u+i,.31,style);
            for(int frame=0;frame<192;frame++){
                double z=frame*.051;
                V f=V{std::cos(z),std::sin(z),std::sin(.87*z)*.164}.unit();
                V l=V{-std::sin(z),std::cos(z),.115*std::cos(z*1.33)}.unit();
                const V u=f.cross(l).unit();
                l=u.cross(f);
                Vec3 viewer{115315.75f,741832.5f,108.3f};
                V eye=vector(viewer),q={-5.+.314*frame,9.-.123*frame,-4.};
                Placement p{eye+q,f,l,u,.66,&viewer};
                dst.clear();dst.resize(6);
                p.add(dst,src,paint);
                const double speed=(frame%16)*2.3;
                const double metres=frame==0?0.:frame==1?2.*M_PI*car.rim:24811.311+.9174*frame;
                moving.rotate(dst,6,src,p,car,metres,speed);
                const auto s=std::sin(metres/car.rim),c=std::cos(metres/car.rim);
                ++poses;
                for(int j=0;j<4;j++){
                    auto group=moving.span[j];
                    double axle=(j&1?.5:-.5)*car.base;
                    V centre=q+f*axle+u*car.rim;
                    for(size_t k=group.first;k<group.last;k++){
                        auto& v=dst[6+k];
                        auto a=vector(v.p)-centre;
                        auto b=vector(src[k].p);
                        double x=b.x-axle,y=b.y,h=b.z-car.rim;
                        // Inverse transform to the unrotated local datum.
                        double error=std::max({std::abs(a.dot(l)-y),
                            std::abs(c*a.dot(f)-s*a.dot(u)-x),
                            std::abs(s*a.dot(f)+c*a.dot(u)-h)});
                        assert(error<.00001);
                        assert(std::abs(vector(v.n).length()-1.)<.00001);
                        assert(std::isfinite(v.c.x+v.c.y+v.c.z)&&elements::actorMaterial(v.kind)==src[k].kind);
                        worst=std::max(worst,error);
                        ++vertices;
                    }
                    ++faces;
                }
            }
        }
    }
    printf("%d bodies, %zu designs, %zu placements, %zu wheel faces, %zu rotating vertices. "
           "Max %.8f m error, min %.4f m ground clearance, max %.4f outer radius.\n",
           cars::count,designs.size(),poses,faces,vertices,worst,minClear,maxLocal);
}

