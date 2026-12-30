#pragma once
#include "XCArchitectureShape.hpp"
#include "XCStructuresStrike.hpp"

namespace xc::architecture {
// The cooling shell is hollow. Clip each swept probe to one vertical
// course, then find whether its radial error crosses the wall thickness.
// A probe wholly inside the throat must not hit a fictitious solid cap.
inline bool shell(Axis a,Axis b,double R,double lo,double hi,double lower,double upper){
    strike::Clip clip;
    if(!clip.edge(lo-a.z-R,lo-b.z-R)||!clip.edge(a.z-hi-R,b.z-hi-R))return false;
    Axis d=b-a;
    double k=(upper-lower)/(hi-lo),dw=d.z*k;
    double u=d.x*d.x+d.y*d.y-dw*dw;
    auto overlaps=[&](double shift,double side){
        double w=lower+shift+k*(a.z-lo),v=a.x*d.x+a.y*d.y-w*dw,f=a.x*a.x+a.y*a.y-w*w;
        auto check=[&](double t){return side*(t*(u*t+2.*v)+f)<=0.;};
        return check(clip.lo)||check(clip.hi)||(side*u>1e-15&&check(std::clamp(-v/u,clip.lo,clip.hi)));
    };
    return overlaps(R,1.)&&overlaps(-R,-1.);
}
inline void contact(const Site& s,double z,double foot,xc::structures::Touch& test){
    Axis mid{s.x,s.y,z},up{0,0,1};
    Axis along{std::cos(s.angle),std::sin(s.angle),0},across{-along.y,along.x,0};
    double r=.5*s.width,l=.5*s.length,h=s.eave,top=s.high;
    if(s.kind==Cooler){
        test.column(mid+up*foot,mid+up*1.8,r,r,{});
        test.check(mid-Axis{r+1.,r+1.,0},mid+Axis{r+1.,r+1.,top},[&](const strike::Probe& p){
            return test.moving(p,mid,[&](Axis a,Axis b,double R){
                if(shell(a,b,R+1.1,1.8,shellHeight(s,0),shellRadius(s,0),shellRadius(s,0)))return true;
                for(int j=0;j<sections;++j){
                    double p=shellRadius(s,j),q=shellRadius(s,j+1);
                    if(shell(a,b,R+.41,shellHeight(s,j),shellHeight(s,j+1),p-.25,q-.25))return true;
                }
                return shell(a,b,R+.57,top-1.2,top,shellRadius(s,sections),shellRadius(s,sections));
            });
        });
        return;
    }
    if(s.kind==Round){
        test.column(mid+up*foot,mid+up*top,r,r,{});
        return;
    }
    if(s.kind==Cupola){
        cupola(s,[&](int,double a,double b,double low,double high){
            test.column(mid+up*low,mid+up*high,a,b,{});
        });
        if(s.width>20.f){
            test.column(mid+up*foot,mid+up*h,r,r,{});
            return;
        }
    }
    if(s.kind==Chapter){
        test.column(mid+up*foot,mid+up*h,r,r,{});
        test.column(mid+up*h,mid+up*top,r,0.,{});
        return;
    }
    if(s.kind==Lantern){
        double base=h+.28*(top-h),cornice=h+.83*(top-h);
        test.column(mid+up*foot,mid+up*h,r,r,{});
        test.column(mid+up*h,mid+up*base,r,.5*r,{});
        test.column(mid+up*base,mid+up*cornice,.5*r,.5*r,{});
        test.column(mid+up*cornice,mid+up*top,.5*r,0.,{});
        return;
    }
    double bound=std::hypot(l,r)+1.;
    strike::Solid body{s.x,s.y,float(along.x),float(along.y),float(l),float(r),float(z+foot),
                       float(z+(s.kind==Keep||s.kind==Hall?top:h)),
                       s.kind==Nave||s.kind==Cloister?float(top-h):0.f,Contact::Building};
    test.check(mid+Axis{-bound,-bound,foot},mid+Axis{bound,bound,top},[&](const strike::Probe& p){
        return test.moving(p,{},[&](Axis a,Axis b,double R){return strike::Probe{a,b,R,p.side}.hit(body);});
    });
    if(s.kind==Spire)test.column(mid+up*h,mid+up*top,r,0.,{});
    if(s.kind==Belfry&&s.palette==4){
        test.column(mid+up*h,mid+up*top,.51,.32,{});
        return;
    }
    if(s.kind==Belfry||s.kind==Spire||s.kind==Screen)pinnacles(s,[&](double x,double y,double radius,double high){
        auto p=mid+along*x+across*y;
        double k=h+.47*(high-h);
        test.column(p+up*h,p+up*k,radius,.86*radius,{});
        test.column(p+up*k,p+up*high,radius,0.,{});
    });
}
inline bool hit(const Land& land,Flight& f,Axis prior,strike::Envelope& aircraft){
    auto all=registry(land);
    if(!all||all->sites.empty()||xc::structures::legacy(f.x,f.y))return false;
    Axis origin{f.x,f.y,f.z},sweep=prior-origin;
    if(sweep.dot(sweep)>36.)sweep={};
    xc::structures::Touch test{f,aircraft,sweep,sweep.length()};
    auto visit=[&](const Site& s){
        if(test.struck)return;
        double reach=12.+test.step,r=reach+.5*(s.length+s.width);
        if(std::abs(s.x-f.x)>r||std::abs(s.y-f.y)>r)return;
        double z=land.height(s.x,s.y);
        if(f.z>z+s.high+reach)return;
        if(!aircraft.count)aircraft.place(f,origin+sweep);
        contact(s,z,foundation(land,s,z),test);
    };
    // Even the largest model has a half diagonal under 100 m. Include
    // the swept wingtip span and the maximum accepted integration step.
    constexpr double margin=121.;
    int l=int(std::floor((f.x-west-margin)/600.)),r=int(std::floor((f.x-west+margin)/600.));
    int b=int(std::floor((f.y-south-margin)/600.)),t=int(std::floor((f.y-south+margin)/600.));
    for(int j=b;j<=t&&!test.struck;++j)for(int i=l;i<=r&&!test.struck;++i)
        all->visit(west+i*600,south+j*600,visit);
    return test.struck;
}
} // namespace xc::architecture
