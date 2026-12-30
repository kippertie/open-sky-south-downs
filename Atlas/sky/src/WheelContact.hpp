#pragma once
#include "AirModels.hpp"
#include "Landing.hpp"
#include "Scene.hpp"
#include "Session.hpp"

// Depth-tested ambient shelter under the fuselage, a short pressed strip
// and a little earth kicked clear of the wheel. These do not replace the
// directional silhouette cast by the airframe or enter the flight solver.
namespace wheelcontact {
using namespace airside;
constexpr float pressure=5.8203125f, dust=5.828125f, compressed=5.8359375f, loose=5.84375f;
inline double fade(double t){
    t=std::clamp(t,0.,1.);
    return t*t*(3.-2.*t);
}
inline void draw(Scene& s,const Flight& f){
    if(!s.parked||!s.groundRelief||s.rig.mode==ViewMode::Pilot||f.surfaces.gear<.8)return;
    V eye=xyz(s.cam.eye),wheel=fieldroll::tyre(f);
    V delta=wheel-eye;
    double d2=delta.dot(delta);
    if(d2>130.*130.)return;
    double gap=fieldroll::gap(s.land,wheel);
    if(gap>1.7||gap<-.24)return;
    double visibility=fade((130.-std::sqrt(d2))/65.);
    V ahead=V{f.forward.x,f.forward.y,0.}.unit();
    V side{ahead.y,-ahead.x,0.};
    auto& mesh=s.nearbyGlass;
    auto lay=[&](V p){
        p.z=s.land.contactHeight(p.x,p.y)+.012;
        return p;
    };
    auto strip=[&](V centre,double width,double length,double weight,int n,float tag){
        if(weight<.004)return;
        auto row=[&](V at,double u,double v){
            return Vertex{point(lay(at+side*(width*u)+ahead*(length*v))-eye),{0.f,0.f,1.f},
                          {float(u),float(v),float(weight)},tag};
        };
        Vertex left=row(centre,-1.,-1.),right=row(centre,1.,-1.);
        for(int i=1;i<=n;i++){
            double v=2.*i/n-1.;
            auto l=row(centre,-1.,v),r=row(centre,1.,v);
            mesh.insert(mesh.end(),{left,right,l,l,right,r});left=l;right=r;
        }
    };
    double body=visibility*fade(1.-gap/1.7);
    strip(wheel+ahead*.33,.583,2.07,.173*body,6,pressure);
    strip(wheel,.198,.334,.43*visibility*fade(1.-gap/.33),2,pressure);
    strip(wheel,.123,.216,.45*visibility*fade(1.-gap/.09),2,pressure);
    V tail=fieldroll::point(f,-3.762+lak17::dx,0.,.165+lak17::dz);
    strip(tail,.131,.254,.51*visibility*fade(1.-fieldroll::tailGap(f,s.land)/.12),2,pressure);
    const auto& run=f.landing;
    if(!(run.rolling||run.stopped)||run.surface!=FieldSurface::Ploughed||run.distance<.01)return;
    // Follow the solver's wheel centres, including the turning radius and
    // lateral slip. Only read back from the current replay cursor. Limit
    // this to one continuous patch of worked earth, the last 64 metres.
    auto row=[&](const Flight& a,V at,double dist){
        double breadth=.103+.008*sin(a.landing.distance*13.65)+.014*std::min(1.,std::abs(a.landing.slip));
        double visible=visibility*fade(a.landing.distance/.55)*fade((64.-dist)/8.);
        V localRight{cos(a.hdg),-sin(a.hdg),0.};
        auto corner=[&](double u){
            return Vertex{point(lay(at+localRight*(breadth*u))-eye),{0.f,0.f,1.f},
                          {float(u),float(a.landing.distance),float(visible)},compressed};
        };
        return std::array<Vertex,2>{corner(-1.),corner(1.)};
    };
    if(auto* history=s.history){
        auto last=row(f,wheel,0.);
        double stamp=f.time,behind=0.;
        size_t n=std::min(history->trailCount(),size_t(ReplayTape::hz*16));
        for(size_t k=1;k<n;k+=2){
            const auto& a=history->trailAgo(k);
            if(a.time>=stamp)continue;
            if(!a.landing.rolling||a.landing.surface!=FieldSurface::Ploughed||stamp-a.time>.11)break;
            stamp=a.time;
            double dist=run.distance-a.landing.distance;
            if(dist>64.25||dist<0.)break;
            if(dist-behind<.24&&a.landing.distance>.28)continue;
            auto pos=fieldroll::tyre(a);
            if((pos-wheel).length()>dist+.75)break;
            auto next=row(a,pos,dist);
            mesh.insert(mesh.end(),{last[0],next[0],last[1],last[1],next[0],next[1]});
            last=next;behind=dist;
        }
    }
    if(run.stopped||run.speed<2.5||d2>85.*85.)return;
    double lift=fade((run.speed-2.5)/12.)*fade(run.distance/2.5)*fade((85.-std::sqrt(d2))/35.)*
                std::clamp(1.-s.breeze.wetGround*1.79,0.,1.);
    if(lift<.005)return;
    auto noise=[](unsigned x){
        x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
        return double(x>>8)*(1./16777216.);
    };
    V right=xyz(s.cam.right),vertical=xyz(s.cam.up);
    V wind{f.windEast,f.windNorth,0};
    // Sample fixed emission times. Parcels expand and lose contrast
    // under gravity. They never appear ahead of the touchdown point.
    // Small chunks separate from the tyre, then fall into the furrow.
    // A small horizontal component keeps them very close to where they
    // were lifted. Fixed birth times make replay and pausing deterministic.
    int current=int(f.time*117.);
    for(int birth=current-53;birth<=current;++birth){
        double age=f.time-birth/117.;
        if(age<=0.)continue;
        unsigned k=uint32_t(birth)*29u+8357u;
        double trail=age*(run.speed+2.8*age);
        if(trail>=run.distance)continue;
        double rise=age*(.59+1.49*noise(k)-4.905*age);
        if(rise<=0.)continue;
        V where=lay(wheel-ahead*(trail+age*(.24+noise(k+1)*2.1))+
                         side*(.033+age*(.39+noise(k+2)*.88))*(noise(k+3)>.5?1.:-1.));
        where.z+=rise;
        double width=.006+.024*std::pow(noise(k+4),1.9);
        double angle=age*(5.+noise(k+5)*22.)+6.28*noise(k+6);
        V one=right*cos(angle)+vertical*sin(angle);
        V two=vertical*cos(angle)-right*sin(angle);
        double w=lift*fade(rise/.024)*fade(age/.018);
        if(w<.004)continue;
        auto speck=[&](double u,double v){
            V q=where+one*(u*width)+two*(v*width);
            return Vertex{point(q-eye),{0.f,0.f,1.f},{float(noise(k+7)),float(v),float(w)},loose};
        };
        auto a=speck(-1.,-.21),b=speck(.68,-.76),c=speck(.92,.33),e=speck(-.26,.67);
        mesh.insert(mesh.end(),{a,b,e,e,b,c});
    }
    int now=int(f.time*43.);
    for(int birth=now-25;birth<=now;birth++){
        double age=f.time-birth/43.,life=age/.56;
        if(life<=0.||life>=1.)continue;
        unsigned k=uint32_t(birth)*51u;
        double trail=age*(run.speed+2.8*age);
        if(trail>=run.distance)continue;
        V origin=wheel-ahead*trail;
        V centre=lay(origin+side*(age*(noise(k)-.5)*1.85)+wind*(.47*age));
        centre.z+=std::max(0.,(1.08+1.32*noise(k+1))*age-3.76*age*age);
        double size=.102+age*(.63+.34*noise(k+2));
        float weight=float(lift*fade(life*9.)*fade(1.-life)*(.094+.154*noise(k+3)));
        auto edge=[&](double x,double y){
            V q=centre+right*(x*size*1.8)+vertical*(y*size);
            return Vertex{point(q-eye),{float(x),float(y),float(noise(k+5))},
                          {float(noise(k+4)),float(life),weight},dust};
        };
        auto a=edge(-1,-1),b=edge(1,-1),c=edge(1,1),d=edge(-1,1);
        mesh.insert(mesh.end(),{a,b,c,a,c,d});
    }
}
}
