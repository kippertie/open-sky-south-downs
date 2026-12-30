#pragma once
#include "Strike.hpp"
#include "XCStructuresShape.hpp"

namespace xc::structures {
inline double segment2(Axis a,Axis b,Axis p,Axis q){
    // Closest pair between two finite rods, including parallel pairs and
    // the zero-length point samples used at a stationary wingtip.
    Axis u=b-a,v=q-p,w=a-p;
    double uu=u.dot(u),vv=v.dot(v),uv=u.dot(v),uw=u.dot(w),vw=v.dot(w);
    double det=uu*vv-uv*uv;
    double s=det>1e-14?std::clamp((uv*vw-vv*uw)/det,0.,1.):0.;
    double t=std::clamp((vw+s*uv)/std::max(vv,1e-14),0.,1.);
    s=std::clamp((uv*t-uw)/std::max(uu,1e-14),0.,1.);
    auto d=w+u*s-v*t;
    return d.dot(d);
}
inline bool crossed(Axis a,Axis b,Axis p,Axis q,Axis sweep,double r){
    // Translation of one probe during the integration step sweeps a filled
    // parallelogram. Check all four edges and the portion of the conductor
    // whose normal projection lies on its face.
    double rr=r*r;
    if(segment2(a,b,p,q)<=rr)return true;
    if(sweep.dot(sweep)<1e-16)return false;
    if(segment2(a,b,p+sweep,q+sweep)<=rr||
       segment2(a,b,p,p+sweep)<=rr||segment2(a,b,q,q+sweep)<=rr)return true;
    Axis d=q-p,n=d.cross(sweep);
    double n2=n.dot(n);
    if(n2<1e-16)return false;
    auto l=a-p,h=b-p;
    strike::Clip c;
    auto inside=[&](Axis u){
        return c.edge(-u.dot(l),-u.dot(h))&&c.edge(u.dot(l)-n2,u.dot(h)-n2);
    };
    return inside(sweep.cross(n))&&inside(n.cross(d))&&
           c.slab(l.dot(n),h.dot(n),r*std::sqrt(n2));
}

struct Touch {
    Flight& f;
    strike::Envelope& aircraft;
    Axis sweep;
    double step;
    bool struck=false;

    template<class Test>
    void check(Axis lo,Axis hi,Test test){
        if(struck)return;
        auto overlap=[](double a,double b,double v,double l,double h,double r){
            return strike::overlaps(a,b,v,l-r,h+r);
        };
        for(size_t i=0;i<aircraft.count;++i){
            const auto& p=aircraft.lines[i];
            // Envelope::place adds a separate tip motion probe. The two
            // winglet rods both cover it here, with the correct time range.
            auto d=p.a-p.b-sweep;
            if(!f.isGrob()&&p.side&&d.dot(d)<1e-18)continue;
            const auto start=p.atStart(sweep);
            const Axis travel=p.travel(sweep);
            if(overlap(start.a.x,start.b.x,travel.x,lo.x,hi.x,p.radius)&&
               overlap(start.a.y,start.b.y,travel.y,lo.y,hi.y,p.radius)&&
               overlap(start.a.z,start.b.z,travel.z,lo.z,hi.z,p.radius)&&test(p)){
                f.landing.hitSide=p.side;struck=true;return;
            }
        }
    }
    void line(Axis a,Axis b,double r,Vec3){
        Axis lo{std::min(a.x,b.x)-r,std::min(a.y,b.y)-r,std::min(a.z,b.z)-r};
        Axis hi{std::max(a.x,b.x)+r,std::max(a.y,b.y)+r,std::max(a.z,b.z)+r};
        check(lo,hi,[&](const strike::Probe& p){
            const auto start=p.atStart(sweep);
            return crossed(a,b,start.a,start.b,p.travel(sweep),r+p.radius);
        });
    }
    template<class Test>
    bool moving(const strike::Probe& p,Axis centre,Test test){
        int steps=std::max(1,int(std::ceil(step*(p.to-p.from)/.064)));
        for(int i=0;i<=steps;++i){
            const double fraction=p.from+(p.to-p.from)*(double(i)/steps);
            auto offset=sweep*fraction-centre;
            if(test(p.a+offset,p.b+offset,p.radius))return true;
        }
        return false;
    }
    void column(Axis a,Axis b,double lower,double upper,Vec3){
        double h=b.z-a.z,r=std::max(lower,upper);
        check(a-Axis{r,r,0},b+Axis{r,r,0},[&](const strike::Probe& p){
            return moving(p,a,[&](Axis x,Axis y,double R){
                strike::Clip c;
                if(!c.edge(-x.z-R,-y.z-R)||!c.edge(x.z-h-R,y.z-h-R))return false;
                Axis d=y-x;
                double k=(upper-lower)/h,w=lower+R+k*x.z,dw=d.z*k;
                // Minimise radius error along the clipped centreline.
                double u=d.x*d.x+d.y*d.y-dw*dw,v=x.x*d.x+x.y*d.y-w*dw;
                auto in=[&](double t){return t*(u*t+2.*v)+x.x*x.x+x.y*x.y-w*w<=0.;};
                return in(c.lo)||in(c.hi)||(u>1e-15&&in(std::clamp(-v/u,c.lo,c.hi)));
            });
        });
    }
    void blade(Axis a,Axis b,Axis chord,double root,double tip,Vec3){
        Axis u=(b-a).unit(),v=u.cross(chord);
        double len=(b-a).length(),margin=std::max(root,tip)+.044;
        Axis box{margin,margin,margin};
        Axis lo{std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};
        Axis hi{std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};
        check(lo-box,hi+box,[&](const strike::Probe& p){
            return moving(p,a,[&](Axis x,Axis y,double R){
                strike::Clip c;
                double s=x.dot(u),t=y.dot(u);
                if(!c.edge(-s-R,-t-R)||!c.edge(s-len-R,t-len-R)||
                   !c.slab(x.dot(v),y.dot(v),R+.044))return false;
                double r=R+root+(tip-root)*s/len,w=R+root+(tip-root)*t/len;
                return c.edge(x.dot(chord)-r,y.dot(chord)-w)&&c.edge(-x.dot(chord)-r,-y.dot(chord)-w);
            });
        });
    }
};

inline bool hit(const Land& land,Flight& f,Axis prior,strike::Envelope& aircraft){
    if(!land.region||!land.region->country||legacy(f.x,f.y))return false;
    auto& all=land.region->country->towers;
    Axis origin{f.x,f.y,f.z},sweep=prior-origin;
    if(sweep.dot(sweep)>36.)sweep={}; // a reset or seek
    Touch test{f,aircraft,sweep,sweep.length()};
    auto place=[&]{if(!aircraft.count)aircraft.place(f,origin+sweep);};
    double reach=10.6+test.step;
    auto site=[&](const Site& s){
        if(test.struck)return;
        double r=reach+lateral(s);
        if(std::abs(s.x-f.x)>r||std::abs(s.y-f.y)>r)return;
        double z=base(land,s);
        if(f.z<z-r||f.z>z+s.h+1.3+reach)return;
        place();post(land,s,z,test);
    };
    auto span=[&](const Site& a,const Site& b,bool high){
        if(test.struck)return;
        double r=reach+(high?9.7:1.3);
        double dx=double(b.x)-a.x,dy=double(b.y)-a.y,x=f.x-a.x,y=f.y-a.y;
        if(std::abs(x-.5*dx)>r+.5*std::abs(dx)||std::abs(y-.5*dy)>r+.5*std::abs(dy))return;
        double t=std::clamp((x*dx+y*dy)/(dx*dx+dy*dy),0.,1.);
        x-=t*dx;y-=t*dy;
        if(x*x+y*y>r*r)return;
        double p=base(land,a),q=base(land,b);
        if(f.z< std::min(p,q)-8.-reach||f.z>std::max(p+a.h,q+b.h)+reach+.4)return;
        place();cables(land,a,b,high,test);
    };
    // A 615 m span is owned at its midpoint, up to 307.5 m away.
    constexpr int margin=340;
    int left=int(std::floor((f.x-west-margin)/600.)),right=int(std::floor((f.x-west+margin)/600.));
    int low=int(std::floor((f.y-south-margin)/600.)),high=int(std::floor((f.y-south+margin)/600.));
    for(int j=low;j<=high&&!test.struck;++j)for(int i=left;i<=right&&!test.struck;++i)
        if(auto p=all.page(west+i*600,south+j*600))all.visit(*p,site,span);
    return test.struck;
}
} // namespace xc::structures
