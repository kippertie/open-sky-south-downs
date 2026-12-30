#pragma once
#include "Mesh.hpp"
#include <array>
#include <cmath>
#include <initializer_list>

namespace grobdials::detail {
constexpr double pi=3.14159265358979323846;
constexpr double deg=pi/180.0;
constexpr double faceDepth=.025, inkDepth=.030, handDepth=.063;
constexpr double opening=.861;
constexpr Vec3 rgb(unsigned c){
    return {float((c>>16)&255)/255.f,float((c>>8)&255)/255.f,float(c&255)/255.f};
}
constexpr Vec3 ink=rgb(0xe3e6dd), soft=rgb(0xc5cdc8), grey=rgb(0x8b9798);
constexpr Vec3 ivory=rgb(0xf7f3e0), gold=rgb(0xf5c859), orange=rgb(0xff993f);
constexpr Vec3 green=rgb(0x56ad72), red=rgb(0xf15747), blue=rgb(0x66a6ee);
inline Vec3 mix(Vec3 a,Vec3 b,double t){
    return {float(a.x+(b.x-a.x)*t),float(a.y+(b.y-a.y)*t),float(a.z+(b.z-a.z)*t)};
}
inline Vec3 scaled(Vec3 a,double k){return {float(a.x*k),float(a.y*k),float(a.z*k)};}
inline Vec3 vec(Axis a){return {float(a.x),float(a.y),float(a.z)};}
inline double sane(double x,double fallback=0.){return std::isfinite(x)?x:fallback;}

struct Point {
    double x=0,z=0;
    Point operator+(Point p)const{return {x+p.x,z+p.z};}
    Point operator-(Point p)const{return {x-p.x,z-p.z};}
    Point operator*(double k)const{return {x*k,z*k};}
    double dot(Point p)const{return x*p.x+z*p.z;}
    double length()const{return std::hypot(x,z);}
    Point perp()const{return {-z,x};}
};
struct Rotation {
    double c,s;
    explicit Rotation(double a):c(std::cos(a)),s(std::sin(a)){}
    Point operator()(Point p)const{return {c*p.x-s*p.z,s*p.x+c*p.z};}
};
inline Point radial(double a,double r=1.){return {r*std::sin(a),r*std::cos(a)};}
inline Axis point(Point p,double front){return {p.x,-front,p.z};}
constexpr Axis aft{0,-1,0};

inline Vertex vertex(Axis p,Axis n,Vec3 c){return {vec(p),vec(n),c,2.f};}
inline void triangle(Mesh& m,Vertex a,Vertex b,Vertex c){
    m.push_back(a);m.push_back(b);m.push_back(c);
}
inline void quad(Mesh& m,Vertex a,Vertex b,Vertex c,Vertex d){
    triangle(m,a,b,c);triangle(m,a,c,d);
}
inline void flatTri(Mesh& m,Point a,Point b,Point c,double d,Vec3 col){
    triangle(m,vertex(point(a,d),aft,col),vertex(point(b,d),aft,col),vertex(point(c,d),aft,col));
}
inline void flatQuad(Mesh& m,Point a,Point b,Point c,Point d,double z,Vec3 col){
    quad(m,vertex(point(a,z),aft,col),vertex(point(b,z),aft,col),
           vertex(point(c,z),aft,col),vertex(point(d,z),aft,col));
}
inline void rect(Mesh& m,Point c,double w,double h,double d,Vec3 col){
    const double x=.5*w,z=.5*h;
    flatQuad(m,c+Point{-x,-z},c+Point{x,-z},c+Point{x,z},c+Point{-x,z},d,col);
}
inline void stripe(Mesh& m,Point a,Point b,double width,double depth,Vec3 c){
    const Point v=b-a,h=v.perp()*(.5*width/v.length());
    flatQuad(m,a-h,b-h,b+h,a+h,depth,c);
}
inline void arc(Mesh& m,Point centre,double inner,double outer,double a,double b,
                double depth,Vec3 colour,int segments=0){
    const double sweep=b-a;
    if(segments==0)segments=std::max(1,int(std::ceil(std::abs(sweep)/(9*deg))));
    for(int i=0;i<segments;++i){
        const double lo=a+sweep*i/segments,hi=a+sweep*(i+1)/segments;
        flatQuad(m,centre+radial(lo,inner),centre+radial(hi,inner),
                 centre+radial(hi,outer),centre+radial(lo,outer),depth,colour);
    }
}
inline void disc(Mesh& m,Point p,double r,double depth,Vec3 colour,Vec3 edge,int count=16){
    const Vertex centre=vertex(point(p,depth),aft,colour);
    for(int i=0;i<count;++i){
        const Point a=p+radial(2*pi*i/count,r),b=p+radial(2*pi*(i+1)/count,r);
        triangle(m,centre,vertex(point(b,depth),aft,edge),vertex(point(a,depth),aft,edge));
    }
}
inline void disc(Mesh& m,Point p,double r,double depth,Vec3 colour,int count=16){
    disc(m,p,r,depth,colour,colour,count);
}

struct Rim {
    double r,front;
    Vec3 colour;
};
inline void turned(Mesh& m,Point p,const Rim* start,const Rim* end,int count,double reflect=0.){
    for(const Rim* a=start;a+1<end;++a){
        const Rim& b=a[1];
        const double dr=b.r-a->r, df=b.front-a->front;
        const double inv=1./std::hypot(dr,df);
        auto surface=[&](const Rim& k,Point u){
            const Axis normal{u.x*df*inv,dr*inv,u.z*df*inv};
            // A broad enamel highlight and a narrower glint on the rolled edge.
            const double light=std::max(0.,.26-.53*u.x+.72*u.z);
            const double highlight=reflect*(.16*light+.84*light*light*light);
            return vertex(point(p+u*k.r,k.front),normal,mix(k.colour,rgb(0x9cabb3),highlight));
        };
        Point u=radial(0.);
        for(int i=0;i<count;++i){
            const Point v=radial(2*pi*(i+1)/count);
            quad(m,surface(*a,u),surface(b,u),surface(b,v),surface(*a,v));
            u=v;
        }
    }
}
template<size_t N>
inline void turned(Mesh& m,Point p,const Rim (&profile)[N],int count,double reflect=0.){
    turned(m,p,profile,profile+N,count,reflect);
}
inline void screw(Mesh& m,double a,double size,int slot){
    const Point p=radial(a,.944);
    constexpr double bottom=.141;
    const Rim well[]={{size*1.13,bottom,rgb(0x14171b)},{size*.94,bottom+.008,rgb(0x050708)}};
    const Rim head[]={{size*.86,bottom+.007,rgb(0x1a1d20)},
                      {size*.83,bottom+.019,rgb(0x82888a)},
                      {size*.68,bottom+.025,rgb(0x494c4d)}};
    turned(m,p,well,well+2,10);
    turned(m,p,head,head+3,10,.18);
    disc(m,p,size*.68,bottom+.025,rgb(0x56595b),rgb(0x404447),10);
    const Point along=radial(double(slot)*.631+.4,size*.62);
    stripe(m,p-along,p+along,size*.34,bottom+.028,rgb(0x191c1e));
    const Point edge=along.perp()*.25;
    stripe(m,p-along*.77+edge,p+along*.77+edge,size*.08,bottom+.029,rgb(0x979b9a));
}
enum class Case { Flight, Engine, Gyro, Clock, Digital };
inline void casing(Mesh& m,Case type){
    const double rimGloss=type==Case::Gyro?.15:type==Case::Clock?.085:.10;
    // Black crimped rims. The panel mounting screws sit outside them.
    const Rim bezel[]={{.973,-.026,rgb(0x0a0c0d)},{.996,.008,rgb(0x15191c)},
                       {1.,.036,rgb(0x1c2125)},{.984,.101,rgb(0x252a2e)},
                       {.954,.140,rgb(0x2c3033)},{.914,.147,rgb(0x151a1d)},
                       {.891,.132,rgb(0x090c0e)},{.872,.081,rgb(0x171d22)},
                       {.856,faceDepth,rgb(0x080b0e)}};
    const Rim slender[]={{.979,-.024,rgb(0x0d1012)},{.998,.016,rgb(0x202529)},
                         {1.,.052,rgb(0x30373d)},{.987,.108,rgb(0x465058)},
                         {.956,.141,rgb(0x32393d)},{.924,.145,rgb(0x202528)},
                         {.902,.133,rgb(0x14181b)},{.881,.094,rgb(0x303a40)},
                         {.861,.081,rgb(0x131b20)},{.856,faceDepth,rgb(0x080d10)}};
    if(type==Case::Engine){
        turned(m,{},slender,40,rimGloss);
        screw(m,45*deg,.029,2);
        screw(m,225*deg,.032,0);
    }else turned(m,{},bezel,48,rimGloss);
    const Vec3 paint=type==Case::Digital?rgb(0x101517):rgb(0x171b1e);
    auto glass=[&](Point p){
        const double radius=p.length();
        const double diagonal=(p.z+.43*p.x-.26)/.42;
        const double sheen=std::exp(-diagonal*diagonal)*
                           std::clamp(.56-.43*p.x+.13*p.z,0.,.93);
        const Vec3 face=mix(paint,rgb(0x0a0e11),radius*radius*.54);
        return vertex(point(p,faceDepth),aft,mix(face,rgb(0x455864),sheen*.42));
    };
    const auto centre=glass({});
    constexpr int segments=48;
    for(int i=0;i<segments;++i){
        const Point a=radial(2*pi*i/segments),b=radial(2*pi*(i+1)/segments);
        const auto l=glass(a*.52),r=glass(b*.52);
        triangle(m,centre,r,l);
        quad(m,l,r,glass(b*opening),glass(a*opening));
    }
}
inline void knob(Mesh& m,Point p,double r,double front){
    const Rim profile[]={{r*.95,front-.069,rgb(0x101518)},
                         {r,front-.040,rgb(0x313a40)},{r*.96,front+.002,rgb(0x5b6466)},
                         {r*.75,front+.019,rgb(0x343c40)}};
    turned(m,p,profile,12,.20);
    disc(m,p,r*.74,front+.019,rgb(0x495054),rgb(0x2e373b),12);
    for(int i=0;i<12;++i){
        const double a=(i+.18)*pi/6.;
        stripe(m,p+radial(a,r*.57),p+radial(a,r*.75),r*.085,front+.021,rgb(0x171d21));
    }
}
inline void index(Mesh& m,double a,double inner,double outer,double width,Vec3 colour,double d=inkDepth){
    stripe(m,radial(a,inner),radial(a,outer),width,d,colour);
}

struct Hand {
    double tip,tail,width,depth=handDepth;
    Vec3 colour=ivory;
};
inline void needle(Mesh& m,double a,Hand h){
    const Point u=radial(a),t=u.perp();
    auto p=[&](double across,double along){return u*along+t*(across*h.width);};
    const Point a0=p(-.42,-h.tail),b0=p(.42,-h.tail);
    const Point a1=p(-.54,h.tip*.26),b1=p(.54,h.tip*.26);
    const Point a2=p(-.23,h.tip*.91),b2=p(.23,h.tip*.91),tip=u*h.tip;
    const Point shadow{.030,-.028};
    const double shadowDepth=inkDepth+.003;
    flatQuad(m,a0+shadow,a1+shadow,b1+shadow,b0+shadow,shadowDepth,rgb(0x101518));
    flatQuad(m,a1+shadow,a2+shadow,b2+shadow,b1+shadow,shadowDepth,rgb(0x101518));
    flatTri(m,a2+shadow,tip+shadow,b2+shadow,shadowDepth,rgb(0x101518));
    const double d=h.depth;
    flatQuad(m,a0,a1,b1,b0,d,scaled(h.colour,.78));
    flatQuad(m,a1,a2,u*(h.tip*.91),u*(h.tip*.26),d,h.colour);
    flatQuad(m,u*(h.tip*.26),u*(h.tip*.91),b2,b1,d,scaled(h.colour,.88));
    flatTri(m,a2,tip,b2,d,h.colour);
    auto side=[&](Point l,Point r){
        const Point t=(l-r).perp();
        const Axis n{t.x/t.length(),0,t.z/t.length()};
        const Vec3 c=scaled(h.colour,.43);
        quad(m,vertex(point(l,d-.012),n,c),vertex(point(r,d-.012),n,c),
               vertex(point(r,d),n,c),vertex(point(l,d),n,c));
    };
    side(a0,a1);side(a1,a2);side(b2,b1);side(b1,b0);
    // The rear mass is conspicuously darker than the painted balance arm.
    const Point w=u*(-h.tail*.78);
    stripe(m,w-t*h.width*.33,w+t*h.width*.33,h.width*.33,d+.002,rgb(0x43494a));
}
inline void cap(Mesh& m,Vec3 face=rgb(0x363e42),double depth=.107,double r=.094){
    const Rim profile[]={{r*.96,depth-.051,rgb(0x14191c)},
                         {r,depth-.019,rgb(0x677376)},
                         {r*.81,depth,rgb(0x515c60)}};
    turned(m,{},profile,14,.29);
    disc(m,{},r*.81,depth,face,rgb(0x2a3236),14);
    const Point l{-.034*r/.094,.012},u{.030*r/.094,-.010};
    stripe(m,l,u,.012,depth+.003,rgb(0x202629));
}
inline void append(Mesh& target,const Mesh& source,Axis centre,double radius,double sr,double cr){
    auto rotate=[&](Vec3 v){return Axis{v.x,cr*v.y+sr*v.z,-sr*v.y+cr*v.z};};
    for(Vertex v:source){
        v.p=vec(centre+rotate(v.p)*radius);
        v.n=vec(rotate(v.n));
        target.push_back(v);
    }
}
inline void appendRotated(Mesh& target,const Mesh& source,double angle){
    const Rotation r(angle);
    for(Vertex v:source){
        const Point p=r({v.p.x,v.p.z}),n=r({v.n.x,v.n.z});
        v.p={float(p.x),v.p.y,float(p.z)};
        v.n={float(n.x),v.n.y,float(n.z)};
        target.push_back(v);
    }
}
}
