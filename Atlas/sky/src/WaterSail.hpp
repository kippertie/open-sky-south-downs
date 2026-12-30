#pragma once
#include "RidgeColour.hpp"
#include <array>

namespace activity::water::craft {
enum class Cut { Main, Headsail, Gaff, Topsail, Cat };

// A single sheet carries cross-cut seams, local fullness and leech twist.
// Normals are shared down the sheet, including where the batten pockets
// lie. The renderer is two-sided, so an overlapping back sheet is wrong.
template<class Boat>
void canvasShape(Boat& m,Axis tack,Axis throat,Axis peak,Axis clew,double belly,Vec3 tint,Cut cut){
    const bool triangular=cut!=Cut::Gaff;
    const bool jib=cut==Cut::Headsail,cat=cut==Cut::Cat,modern=cut==Cut::Main||cat;
    const double chord=(clew-tack).length();
    const double height=(throat-tack).length();
    if(chord<.015||height<.015)return;
    const bool near=m.close(157.),middle=m.close(318.),resolved=m.near(782.);
    const int cols=near?8:middle?6:resolved?4:2;
    const int strips=near?std::clamp(int(height*1.12+2.),6,10):middle?6:resolved?4:3;
    // A taut luff and a fuller entry draw fine folds towards the tack.
    // The draft falls away near the foot, gaff and head of the sail.
    const double sign=std::tanh(m.crosswind*.47);
    const double breeze=std::sin(m.time*1.42+(m.key&63));
    const double pressure=.039*sign*(1.-m.luff)+.72*belly/chord;
    const double twist=(jib?.15:triangular?.121:.087)*sign+(.008+.063*m.luff)*breeze;
    Axis base=clew-tack;
    base.z=0.;
    base=base.unit();
    Axis bulge{base.y,-base.x,0.};
    if(bulge.y<0.)bulge=bulge*(-1.);
    const double roach=cat?.143:modern?.063:jib?-.022:triangular?-.016:-.011;
    auto locate=[&](double u,double h){
        // Keep every attachment fixed, including the luff, tack and peak.
        double curve=4.*h*(1.-h);
        auto leading=tack+(throat-tack)*h;
        auto back=clew+(peak-clew)*h+base*(chord*roach*curve*(.59+.88*h));
        Axis p=leading+(back-leading)*u;
        double width=triangular?(1.-h):(.98-.27*h);
        double round=4.*u*(1.-u)*(1.25-.50*u);
        double full=pressure*round*width*(.22+.92*curve);
        double flap=twist*u*curve*(triangular?(.235+.21*h):.50);
        double ripple=.0095*m.luff*std::sin(12.*h+4.21*m.time)*round*curve*width;
        p=p+bulge*(chord*(full+flap+ripple));
        if(jib)p.z-=chord*.041*round*(1.-h);
        return p;
    };
    using Row=std::array<Vertex,9>;
    auto row=[&](double h){
        Row r;
        for(int j=0;j<=cols;++j){
            double u=double(j)/cols;
            Axis p=locate(u,h);
            double v=std::min(h,.994);
            Axis dh=locate(u,v+.002)-locate(u,v-.002);
            Axis dw=locate(u+.002,v)-locate(u-.002,v);
            Axis n=m.normal(dw.cross(dh));
            // Weathering grows towards the foot, and the heavier corner
            // patches are less translucent than the middle of each panel.
            float shade=float(.974+.026*h-.052*std::pow(std::abs(2.*u-1.),8.));
            if((h<.108&&(u<.19||u>.74))||(triangular&&h>.896))shade*=.875f;
            r[j]=m.point(p,n,tint,1.03125f,shade);
        }
        return r;
    };
    auto connect=[&](Row& lower,Row& upper,bool last,float tone,float hem=0.f){
        auto tintSide=[&](Vertex v,float k){
            v.c=ridge::scaled(v.c,k);
            return v;
        };
        for(int j=0;j<cols;++j){
            float k=tone*(1.f-(j==0||j==cols-1?.021f:.0f));
            if(modern&&hem>0.f&&j>=cols*2/3)k=std::min(1.025f,k+.316f);
            auto a=tintSide(lower[j],k),b=tintSide(lower[j+1],k),c=tintSide(upper[j+1],k);
            if(triangular&&last){
                m.mesh.push_back(a);m.mesh.push_back(b);m.mesh.push_back(c);
            }else m.patch(a,b,c,tintSide(upper[j],k));
        }
    };
    Row prev=row(.0);
    for(int j=1;j<=strips;++j){
        double h=double(j)/strips;
        Row next=row(h);
        connect(prev,next,j==strips,1.f);
        if(near&&j!=strips){
            bool batten=modern&&j%2==0;
            auto join=row(h+std::min(.014,(batten?.068:.026)/height));
            connect(next,join,false,batten?.757f:.908f,batten?1.f:0.f);
            prev=join;
        }else prev=next;
    }
    if(middle){
        Vec3 tab=ridge::scaled(tint,.695f);
        m.spar(tack,throat,.011,tab,4);
        for(int j=0;j<strips;++j)
            m.spar(locate(1.,double(j)/strips),locate(1.,double(j+1)/strips),.0085,tab,3);
        if(near){
            m.orb(clew,{.037,.031,.038},tab,6);
            m.orb(tack,{.036,.030,.038},tab,6);
            if(modern||jib){
                // Small contrasting telltales stream back from the leech.
                for(double f:{.353,.728}){
                    Axis p=locate(1.,f);
                    Axis t=p+base*std::min(.247,chord*.064)+bulge*(.06*breeze);
                    t.z+=.018*std::sin(f*7.91+6.7*m.time);
                    m.tri(p,p+Axis{0,0,.028},t,{165,55,38});
                }
            }
        }
    }
}
} // namespace activity::water::craft
