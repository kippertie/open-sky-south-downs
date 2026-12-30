#pragma once
#include "CarWheels.hpp"

// Local x points through the front grille. Origin is midway between axles.
// Build each form once. Side panels, aperture edges, lamp lenses and trim use
// shared coordinates, so a compact body can change size without exposing gaps.
namespace groundfleet::cars {
constexpr P soot{18,22,24},slate{53,60,64},aluminium{190,197,199},enamel{224,226,218},
    vent{24,28,30},privacy{24,35,44},ceramic{11,21,26},seal{29,33,36};
inline double mix(double a,double b,double v){return a+(b-a)*v;}
inline double clamp01(double t){return std::clamp(t,0.,1.);}
inline double sq(double x){return x*x;}
inline double curve(double t){t=clamp01(t);return t*t*(3.-2.*t);}
struct Car:Form {
    const Profile& a;
    WheelFaces centreFaces;
    bool rough,bus,flatbed,swift,retro,tiny,cabrio,large,van,rack,blue;
    double w,r,ax,front,back,top,edge,tail,nose,rf,rr,rw,lip,arch,chine,cove,awning;
    double toe,base,hb,rv,apron,centre;
    Car(const Profile& def,int level):Form(level),a(def){
        rough=a.has(Offroad);bus=a.has(Commercial);flatbed=a.has(Tub);
        swift=a.has(Fast);retro=a.has(Old);tiny=a.has(Small);cabrio=a.has(Open);
        large=a.has(RaisedRoof);van=a.has(Panel);rack=a.has(Rack);blue=a.has(Patrol);
        w=a.width*.5;r=a.rim;ax=a.base*.5;
        front=ax+a.front;back=front-a.length;
        top=a.height;edge=a.waist;
        tail=back+a.tail;nose=front-a.toe;
        rf=front-a.nose;rr=back+a.rear;
        rw=w*(bus?.878:rough?(retro?.878:.793):retro?.854:cabrio?.792:a.has(Boot|Fast)?.717:.771);
        lip=rough?.043:bus?.039:.026;
        // A narrow band of shaded arch must remain visible around a
        // tyre. Tall black cut-outs made the painted part look perched.
        arch=r+(rough?(retro?.077:.065):bus?.054:swift?.032:retro?.047:.039);
        chine=rough?.243:bus?.221:swift?.137:.173;
        cove=retro?.113:bus?.186:tiny?.198:swift||a.has(Electric)?.318:.274;
        if(a.has(Forward))cove=.127;
        if(rough&&retro)cove=.157;
        if(retro&&!rough&&!bus)cove=.181;
        if(a.has(Bubble))cove=.289;
        if(a.has(Round))cove=.291;
        cove=std::min(std::max(cove,a.cut.inset*.001+.056),a.front-arch-.041);
        awning=std::min(rf-(tiny?.387:.501),nose-(tiny?1.177:1.312));
        if(!bus)awning=mix(tail,nose,a.has(Three)?.398:flatbed?.47:.511);
        if(a.has(Forward))awning=nose-1.131;
        if(rough&&retro&&!flatbed)awning=nose-1.11;
        // Ends of the straight flank, ahead and behind which the bumpers
        // wrap to meet it. Keep a little shoulder even on very short ends.
        toe=front-cove;base=std::min(-ax-arch-.019,back+std::min(cove,tail-back-.016));
        hb=top-(cabrio?.067:a.has(Bubble)?.136:a.has(Round)?.105:large?.098:bus?.107:retro?.092:swift&&!a.has(Boot)?.125:.117);
        rv=large?std::min(hb,edge+.864):hb;
        apron=std::min(.085,.56*(tail-back));
        centre=.5*(rf+rr);
    }
    bool fine()const{return lod>=3;}
    P roofPaint()const{
        return a.has(DarkRoof)?P{35,39,44}:a.has(TwoTone)?enamel:body;
    }
    P sillPaint()const{return rough||retro||bus?rubber:pane;}
    static V scaled(V p,V q,double t){return p+(q-p)*t;}
    // Continuous vertex normals on manufactured compound curves. Sharp
    // seams (door shuts, gutters, returns and cut edges) are separate pieces.
    void strip(V p0,V p1,V p2,V p3,V n0,V n1,V n2,V n3,P c,float k){
        if(c.x>=0)c={c.x/255.f,c.y/255.f,c.z/255.f};
        auto write=[&](V p,V n){
            parts.push_back({{float(p.x),float(p.y),float(p.z)},
               {float(n.x),float(n.y),float(n.z)},c,k});
        };
        V a=(p1-p0).cross(p2-p0),b=(p2-p0).cross(p3-p0);
        bool invert=(a+b).dot(n0+n1+n2+n3)<0.;
        if(a.dot(a)>1.e-16){
            write(p0,n0);
            if(invert){write(p2,n2);write(p1,n1);}else{write(p1,n1);write(p2,n2);}
        }
        if(b.dot(b)>1.e-16){
            write(p0,n0);
            if(invert){write(p3,n3);write(p2,n2);}else{write(p2,n2);write(p3,n3);}
        }
    }
    template<class Surface>
    void skin(Surface f,int along,int up,V facing,P c,float k=paint){
        // Derive in UV space before the mesh has been rounded to floats.
        struct UV {V p,n;};
        UV row[2][25];
        for(int i=0;i<=along;++i){
            auto now=row[i&1],last=row[1-(i&1)];
            for(int j=0;j<=up;j++){
                const double u=i/double(along),v=j/double(up),e=.0003;
                auto dx=f(std::min(1.,u+e),v)-f(std::max(0.,u-e),v);
                auto dy=f(u,std::min(1.,v+e))-f(u,std::max(0.,v-e));
                V n=(dx*10000.).cross(dy*10000.);
                if(n.dot(n)<1.e-26)n=facing;
                n=n.unit();
                if(n.dot(facing)<0)n=n*(-1.);
                now[j]={f(u,v),n};
                if(i&&j)strip(last[j-1].p,now[j-1].p,now[j].p,last[j].p,
                    last[j-1].n,now[j-1].n,now[j].n,last[j].n,c,k);
            }
        }
    }
    template<class Surface>
    void ribbon(Surface f,double u0,double v0,double u1,double v1,double u2,double v2,
                double u3,double v3,int n,int rows,V facing,P c,float k=paint){
        skin([&](double u,double v){
            return f(mix(mix(u0,u1,u),mix(u3,u2,u),v),mix(mix(v0,v1,u),mix(v3,v2,u),v));
        },n,rows,facing,c,k);
    }
    template<class Surface>
    void panel(Surface f,double u0,double v0,double u1,double v1,int n,int rows,V facing,P c,float k=paint){
        skin([&](double u,double v){return f(mix(u0,u1,u),mix(v0,v1,v));},n,rows,facing,c,k);
    }
    #include "CarSections.hpp"
    // Lower and upper endpoints of a side panel. z may lie just within an
    // arch at a seam. Details are clipped against both wheel cut-outs below.
    V flank(double sign,double x,double z,double offset=0.)const{
        double t=clamp01((z-chine)/(belt(x)-chine));
        return {x,sign*(width(x,t)+offset),z};
    }
    V sideNormal(double sign,double x,double z)const{
        auto dx=flank(sign,x+.001,z)-flank(sign,x-.001,z);
        auto dz=flank(sign,x,z+.001)-flank(sign,x,z-.001);
        return dz.cross(dx).unit()*sign;
    }
    double low(double x,double extra=0.)const{
        double delta=std::abs(std::abs(x)-ax);
        double radius=arch+extra;
        return delta>=radius?chine:r+std::sqrt(std::max(0.,sq(radius)-sq(delta)));
    }
    void ellipsoid(V mid,V radius,P c,float material,int n=10,int rings=5,double tilt=0.);
    void wheel(double s,double x);
    void bodySides();
    void decks();
    void noseTail();
    #include "CarTrim.hpp"
    #include "CarFront.hpp"
    #include "CarRear.hpp"
    V post(double sign,double u,double t,double offset=0.)const;
    V roofAt(double along,double across,double raised=0.)const;
    V windshield(double sign,double y,double v,double offset=0.)const;
    double door(double t)const;
    bool expedition()const{return rough&&retro&&a.fascia==0;}
    bool oldGlass()const{return expedition()||a.has(Forward|Round)||(retro&&tiny);}
    void quarterLights(double s);
    void cabin();
    void passengerGlass(size_t begin,float material){
        if(cabrio)return;
        // Seat origin follows the door opening even on short vans.
        double row=std::clamp(awning+(bus?.228:.163),nose-1.167,nose-.526);
        double sill=edge+std::clamp((rv-edge-.427)*(bus?.738:.593),-.073,.317);
        for(size_t i=begin;i<parts.size();++i){
            auto& q=parts[i];
            if(q.kind!=glass)continue;
            q.kind=material;
            // Use one stable normal over each aperture to recover the
            // orientation at every viewing angle. A small curvature for
            // the reflection is added in the glass shader afterwards.
            const double dz=std::max(.21,rv+.033-(material==elements::frontGlass()?
                a.cut.scuttle*.001:a.cut.shoulder*.001+.028));
            V axis;
            if(material==elements::frontGlass())axis={dz,0.,nose+cowlLead(1.)-rf};
            else if(material==elements::backGlass())axis={-dz,0.,rr-tail+cowlLead(-1.)};
            else axis={0.,std::copysign(1.,q.p.y),bus?.11:rough?.224:.286};
            axis=axis.unit();
            q.n={float(axis.x),float(axis.y),float(axis.z)};
            float horizontal=std::clamp(float(.625+(double(q.p.x)-row)/6.),.008f,.992f);
            float height=std::clamp(float((double(q.p.z)-sill+.297)/3.2),.009f,.491f);
            q.c={horizontal,float(.5+q.p.y/2.5),height};
        }
    }
    void classicFront();
    void brightwork();
    void screens();
    void roof();
    void inner();
    void bed();
    void fittings();
    void racks();
    void work();
    void patrol();
    void outline();
    void build(){
        if(lod<2){outline();return;}
        bodySides();decks();noseTail();
        size_t begin=parts.size();
        cabin();
        passengerGlass(begin,elements::sideGlass());
        screens();roof();
        if(cabrio)inner();
        if(flatbed)bed();
        fittings();
        if(blue)patrol();
        if(a.has(Rail|Rack|Box|Bike|Board|Trades|Awning))racks();
        if(bus)work();
        if(oldGlass())brightwork();
        for(double s:{-1.,1.})for(double x:{-ax,ax})wheel(s,x);
    }
};
#include "CarPeriod.hpp"
#include "CarPanels.hpp"
#include "CarGlass.hpp"
#include "CarFittings.hpp"
#include "CarDistance.hpp"
} // namespace groundfleet::cars
