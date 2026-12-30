#pragma once
#include "Scene.hpp"
#include "PlacesRecords.hpp"
#include "AirModels.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace activity::places {
using V=Axis;
using Colour=Vec3;
using airside::Frame;
using airside::Shape;
inline constexpr double pi=3.14159265358979323846;
inline constexpr V vertical{0.,0.,1.};
inline V vector(Vec3 q){return {q.x,q.y,q.z};}
inline Vec3 position(V q){return {float(q.x),float(q.y),float(q.z)};}
inline double cycle(double t,double span){return t-std::floor(t/span)*span;}
inline double ease(double x){double u=std::clamp(x,0.,1.);return u*u*(3.-2.*u);}
inline double tween(double x,double a,double b){return a+(b-a)*x;}
inline double unit(uint32_t seed){
    seed^=seed>>16;seed*=0x7feb352du;seed^=seed>>15;seed*=0x846ca68bu;seed^=seed>>16;
    return double(seed>>8)/16777216.;
}
inline Colour tone(Colour c,double factor){
    return {float(c.x*factor),float(c.y*factor),float(c.z*factor)};
}
inline V horizontal(double heading){return {std::sin(heading),std::cos(heading),0.};}
inline V rightward(double heading){return {std::cos(heading),-std::sin(heading),0.};}
inline double bearing(V q){return std::atan2(q.x,q.y);}
inline double turn(double a,double b){return std::remainder(b-a,2.*pi);}
inline V light(const Scene& s){return {s.cam.sun.x,s.cam.sun.y,s.cam.sun.z};}
inline bool sphere(const Scene& s,V p,double r){
    const V delta=p-vector(s.cam.eye);
    const double depth=delta.dot(vector(s.cam.front));
    if(depth+r<.06)return false;
    const double h=s.cam.tanH,v=h/std::max(.5,s.rig.aspect);
    return std::abs(delta.dot(vector(s.cam.right)))<=depth*h+r*std::hypot(1.,h)&&
           std::abs(delta.dot(vector(s.cam.up)))<=depth*v+r*std::hypot(1.,v);
}
inline double floor(const Scene& s,double x,double y){
    if(auto page=s.district.find(x,y);page&&!page->relief.mesh.empty()&&!page->core){
        double step=page->relief.step>0?page->relief.step:page->pitch();
        int n=int(600./step);
        double u=(x-page->x)/step,v=(y-page->y)/step;
        int i=std::clamp(int(u),0,n-1),j=std::clamp(int(v),0,n-1);
        const size_t at=6u*(j*n+i);
        if(at+5<page->relief.mesh.size()){
            auto a=page->relief.mesh.data()+at;
            u=std::clamp(u-i,0.,1.);v=std::clamp(v-j,0.,1.);
            if(u+v<=1.)return a[0].p.z*(1.-u-v)+a[1].p.z*u+a[2].p.z*v;
            return a[5].p.z*(u+v-1.)+a[1].p.z*(1.-v)+a[2].p.z*(1.-u);
        }
    }
    return s.land.meshHeight(x,y);
}
inline V onGround(const Scene& s,V q,double inset=.018){
    q.z+=floor(s,q.x,q.y)+inset;
    return q;
}
inline bool openGround(const Scene& s,V q,bool yard=false){
    if(!s.land.within(q.x,q.y))return false;
    const auto surface=s.land.surface(q.x,q.y);
    if(surface==FieldSurface::Water||surface==FieldSurface::Wood||surface==FieldSurface::Runway)return false;
    if(!yard&&surface==FieldSurface::Built){
        // National cover is generalised to 20 m and can borrow a nearby
        // pavilion's cell. In the close survey, trust the roof exclusion.
        if(s.district.find(q.x,q.y)||RangeGrid::original(q.x,q.y))return false;
    }
    return true;
}
inline Frame grounded(const Scene& s,V p,double heading,double axle,double track,double size=1.){
    const V f=horizontal(heading)*(axle*.5*size),r=rightward(heading)*(track*.5*size);
    const auto height=[&](V q){return floor(s,q.x,q.y);};
    const double a=height(p+f+r),b=height(p+f-r),c=height(p-f+r),d=height(p-f-r);
    double pitch=std::atan2(.5*(a+b-c-d),axle*size);
    double bank=std::atan2(.5*(b+d-a-c),track*size);
    p.z=.25*(a+b+c+d)+.036;
    return Frame{p,heading,pitch,bank,size};
}
struct Clock {
    double seconds=0.,hour=12.;
    int ordinal=172,serial=172,weekday=6;
    bool weekend=false;
    Clock(const Weather& w,double elapsed):seconds(w.epoch+elapsed){
        const double day=std::floor((43200.+seconds)/86400.);
        serial=(w.ordinal?w.ordinal:172)+int(std::clamp(day,-1000000.,1000000.));
        ordinal=soaring::ordinalDay(serial);
        // The solar calendar has no year selector. Use a consistent
        // simulated week with the 2026 calendar's Thursday epoch.
        weekday=((serial+2)%7+7)%7;
        weekend=weekday>=5;
        hour=cycle(43200.+seconds,86400.)/3600.;
    }
};
inline constexpr Colour dark{43,44,43},metal{93,101,103},wheelRubber{42,43,41},
      glass{60,90,98},window{91,117,121},white{228,226,214},yellow{220,152,45};
inline constexpr float mineralTag=1.1015625f;
inline void mineralMound(Scene& s,V centre,double direction,double width,double length,double height,
                         Colour pigment,uint32_t seed,int lod){
    constexpr int maxSide=38,maxRing=9;
    const int sides=lod>1?maxSide:lod?28:19;
    const int rings=lod>1?maxRing:lod?7:5;
    const V along=horizontal(direction),across=rightward(direction);
    const double drift=unit(seed+335u)*2.*pi,wash=unit(seed+701u)*2.*pi;
    std::array<V,maxSide*maxRing> nodes{},normals{};
    std::array<Colour,maxSide*maxRing> shades{};
    auto id=[&](int i,int j){return std::clamp(j,0,rings-1)*maxSide+(i+sides)%sides;};
    for(int j=0;j<rings;++j){
        const double rim=1.-.928*j/(rings-1.);
        const double profile=std::pow(std::max(0.,1.-std::pow(rim,1.43)),1.16);
        for(int i=0;i<sides;++i){
            const double u=i*2.*pi/sides;
            const double lobe=1.+.122*std::sin(3.*u+drift)+.082*std::sin(5.*u-wash)+.048*std::sin(11.*u+drift*.77);
            const double shoulder=1.+.086*std::sin(6.*u+1.94*j+wash)+.041*std::cos(12.*u-1.70*j);
            const double r=rim*lobe*shoulder;
            const V offset=along*(length*r*std::cos(u))+across*(width*r*std::sin(u));
            const V creep=(along*(length*.19+length*.051*std::cos(j*.91+wash))
                          -across*(width*.13+width*.040*std::sin(j*.71+drift)))*(1.-rim);
            const double washout=.11*std::sin(4.*u+2.3*rim+wash)+.068*std::cos(8.*u+.7*j+drift);
            const double h=height*std::clamp(profile+washout*ease((1.-rim)*6.)*ease(rim*5.),.0,.97);
            const V point=onGround(s,centre+offset+creep,j?h:.018);
            nodes[id(i,j)]=point;
            // This gentle value gradient is tied to distance from the
            // toe. Individual triads have continuous colours and normals.
            const double dark=.72+.24*ease((1.-rim)*3.4);
            const double stratum=.057*std::sin(rim*19.1+2.6*std::sin(u+drift))+.032*std::cos(8.1*u+.42*j+wash);
            shades[id(i,j)]=tone(pigment,dark+stratum+.059*unit(seed+unsigned(i)*113u+unsigned(j)*7117u));
        }
    }
    for(int j=0;j<rings;++j)for(int i=0;i<sides;++i){
        V n=(nodes[id(i+1,j)]-nodes[id(i-1,j)]).cross(nodes[id(i,j+1)]-nodes[id(i,j-1)]).unit();
        if(n.z<0.)n=n*(-1.);
        normals[id(i,j)]=(n*.90+vertical*(.10+(j==0?.17:0.))).unit();
    }
    Shape shape{s.moving,Frame{{}},light(s)};
    auto put=[&](int i){shape.v(nodes[i],normals[i],shades[i]);s.moving.back().kind=mineralTag;};
    auto triangle=[&](int a,int b,int c){
        if((nodes[b]-nodes[a]).cross(nodes[c]-nodes[a]).z<0.)std::swap(b,c);
        put(a);put(b);put(c);
    };
    for(int j=0;j<rings-1;++j)for(int i=0;i<sides;++i){
        triangle(id(i,j),id(i+1,j),id(i,j+1));
        triangle(id(i+1,j),id(i+1,j+1),id(i,j+1));
    }
    const V tip=onGround(s,centre+along*(.18*length)-across*(.13*width),height*.955);
    for(int i=0;i<sides;++i){
        int a=id(i,rings-1),b=id(i+1,rings-1);
        if((nodes[b]-nodes[a]).cross(tip-nodes[a]).z<0.)std::swap(a,b);
        put(a);put(b);
        shape.v(tip,vertical,tone(pigment,.99));s.moving.back().kind=mineralTag;
    }
}
inline void sphereMesh(Shape& a,V p,double radius,Colour colour,int level){
    const int sides=level>2?14:level>1?10:6;
    const int tiers=level>2?7:level>1?5:3;
    for(int j=0;j<tiers;++j){
        const double lo=-pi*.5+pi*j/tiers,hi=lo+pi/tiers;
        for(int k=0;k<sides;++k){
            const double u=k*2.*pi/sides,v=(k+1)*2.*pi/sides;
            auto q=[&](double angle,double elev){
                return p+V{std::cos(angle)*std::cos(elev),std::sin(angle)*std::cos(elev),std::sin(elev)}*radius;
            };
            const V b=q(u,lo),c=q(v,lo),d=q(v,hi),e=q(u,hi);
            auto put=[&](V q){a.v(q,a.basis.rotate(q-p).unit(),colour);};
            if(j>0){put(b);put(c);put(d);}
            if(j+1<tiers){put(b);put(d);put(e);}
        }
    }
}
inline void strip(Scene& s,V a,V b,double width,Colour colour){
    const auto edge=(b-a).cross(vertical).unit()*(width*.5);
    const auto eye=vector(s.cam.eye);
    const auto first=s.moving.size();
    V p=onGround(s,a+edge,.037),q=onGround(s,a-edge,.037);
    const int steps=std::clamp(int(std::ceil((b-a).length()/((eye-a).length()<120.?1.6:5.))),1,67);
    Shape m{s.moving,Frame{{}},light(s)};
    for(int i=1;i<=steps;++i){
        const V here=a+(b-a)*(double(i)/steps);
        V u=onGround(s,here+edge,.037),v=onGround(s,here-edge,.037);
        m.face(p-eye,q-eye,v-eye,u-eye,colour,vertical);
        p=u;q=v;
    }
    for(size_t i=first;i<s.moving.size();++i)s.moving[i].kind=elements::localActorTag(elements::pitchTag());
}
} // namespace activity::places
