#pragma once
#include "Mesh.hpp"
#include "Solar.hpp"
#include "SurfaceWear.hpp"
// Small rigid aircraft used on the flight line and in the air.
// Positions use right / forward / up in metres. The tug's aft fitting is
// also the physical cable endpoint. Every section is authored in this frame.
namespace airside {
using V=Axis;
using Paint=Vec3;
constexpr double pi=3.141592653589793;
constexpr Paint cream{236,234,221},snow{242,245,241},steel{123,132,139},ink{30,36,43},
      rubber{34,35,38},light{199,204,206},red{194,47,35},glass{65,98,114},trim{87,111,132};
constexpr Paint fleet[]={red,{43,84,141},{219,139,46},{76,139,142},{182,48,65},{90,110,73}};
inline Paint tone(Paint c,double gain){return {float(gain*c.x),float(gain*c.y),float(gain*c.z)};}
inline Paint point(V p){return {float(p.x),float(p.y),float(p.z)};}
inline V xyz(Paint p){return {p.x,p.y,p.z};}
inline V heading(double a){return {sin(a),cos(a),0.};}
struct Frame {
    V o,r,f,u;
    Frame(V centre,double h=0,double pitch=0,double bank=0,double k=1.):o(centre){
        V level=heading(h),right{level.y,-level.x,0},up{0,0,1};
        f=level*cos(pitch)+up*sin(pitch);
        V flat=right.cross(f);
        r=right*cos(bank)-flat*sin(bank);u=r.cross(f);
        r=r*k;f=f*k;u=u*k;
    }
    V at(V p)const{return o+r*p.x+f*p.y+u*p.z;}
    V at(double x,double y,double z)const{return at({x,y,z});}
    V rotate(V p)const{return r*p.x+f*p.y+u*p.z;}
};
struct Shape {
    Mesh& m;
    Frame basis;
    // Geometry is relit by the common outdoor grade. Bake a mild
    // directional response for these untextured surfaces only.
    V sun{.7874,-.4843,.3817};
    Mesh* glazing=nullptr;
    V viewer{};
    bool enamel=false;
    wear::Finish finish{};
    // Offline baking of stationary panes retains both sides. Cull them
    // against the current viewer when reusing the grid geometry.
    bool parkedCanopy=false;
    void lightVertex(V p,V normal,Paint info,float kind){
        glazing->push_back({point(at(p)-viewer),point(basis.rotate(normal).unit()),info,kind});
    }
    Paint acrylic(Paint opaque)const{return glazing?Paint{-1.f,0.f,0.f}:opaque;}
    V at(V q)const{return basis.at(q);}
    V at(double x,double y,double z)const{return basis.at(x,y,z);}
    void v(V p,V n,Paint c,float ao=1.f){
        // The software path and parked scenery retain the prelit palette.
        // The live airframes use the interpolated loft normals in Metal.
        if(enamel){
            m.push_back({point(at(p)),point(n),tone(c,ao/255.f),1.0078125f});
            if(finish.use)finish.apply(m.back(),p);
            return;
        }
        float incidence=float(std::max(0.,n.dot(sun))),albedo=float(.662+.135*n.z);
        Paint rgb{c.x*(albedo+.524f*incidence),c.y*(albedo+.477f*incidence),c.z*(albedo+.054f+.37f*incidence)};
        m.push_back({point(at(p)),point(n),tone(rgb,ao/255.f),1.f});
        if(finish.use)finish.apply(m.back(),p);
    }
    void tri(V a,V b,V c,Paint colour,V outside={0,0,0}){
        auto n=(b-a).cross(c-a);
        if(n.dot(outside)<0){std::swap(b,c);n=n*(-1);}
        V normal=basis.rotate(n).unit();
        v(a,normal,colour);v(b,normal,colour);v(c,normal,colour);
    }
    void face(V a,V b,V c,V d,Paint col,V outside={0,0,0},float foot=1.f){
        auto n=(b-a).cross(d-a);
        if(n.dot(outside)<0){std::swap(a,b);std::swap(c,d);n=n*(-1);}
        V normal=basis.rotate(n).unit();
        v(a,normal,col,foot);v(b,normal,col,foot);v(c,normal,col);
        v(a,normal,col,foot);v(c,normal,col);v(d,normal,col);
    }
    void box(V a,V b,Paint col,bool close=true){
        V p{a.x,b.y,a.z},q{b.x,a.y,a.z},t{b.x,b.y,a.z},u{a.x,a.y,b.z},l{a.x,b.y,b.z},r{b.x,a.y,b.z};
        face(u,r,b,l,col);
        face(a,q,r,u,col,{0,-1,0},.77f);face(t,p,l,b,col,{0,1,0},.77f);
        face(p,a,u,l,col,{-1,0,0},.77f);face(q,t,b,r,col,{1,0,0},.77f);
        if(close)face(a,p,t,q,col);
    }
    void beam(V a,V b,double r,double end,Paint col,int sides=6,bool caps=false){
        V axis=(b-a).unit();
        V v=axis.cross(std::abs(axis.x)>.79?V{0,1,0}:V{1,0,0}).unit(),w=axis.cross(v);
        V prev=v;
        for(int j=1;j<=sides;j++){
            double u=j*2*pi/sides;
            V next=v*std::cos(u)+w*std::sin(u);
            V p=a+prev*r,q=a+next*r,s=b+prev*end,t=b+next*end;
            if(r>0&&end>0)face(p,q,t,s,col);
            else if(r>0)tri(p,q,s,col);else tri(p,t,s,col);
            if(caps&&r>0)tri(a,q,p,col);
            if(caps&&end>0)tri(b,s,t,col);
            prev=next;
        }
    }
    void wheel(V centre,double radius,double half,int count=10){
        if(count>=10&&glazing){
            // Rounded shoulders with a dark bead, a recessed light rim
            // and an unpainted axle. No fixed wheel spokes during rolling.
            struct Ring{double x,r;};
            const Ring rim[]={{0.,1.},{.53,.99},{.84,.917},{1.,.77},{.94,.588},{.82,.53},
                              {.876,.51},{.873,.426},{.65,.362},{.65,.166},{1.06,.141},{1.06,0.}};
            const Paint shoe{43,45,48},edge{185,184,174},hub{87,94,101};
            const Paint paint[]={rubber,shoe,shoe,rubber,ink,edge,edge,steel,hub,steel,hub};
            int around=16;
            for(double sign:{-1.,1.})for(int j=0;j<around;++j){
                double q=2.*pi*j/around,w=2.*pi*(j+1)/around;
                V d{0,std::cos(q),std::sin(q)},e{0,std::cos(w),std::sin(w)};
                auto here=[&](Ring a,V u){return centre+V{half*sign*a.x,0.,0.}+u*(a.r*radius);};
                for(int k=0;k<11;++k){
                    auto left=rim[k],right=rim[k+1];
                    auto normal=(d+e)*(.5*half*(right.x-left.x))+V{sign*radius*(left.r-right.r),0.,0.};
                    if(right.r==0.)tri(here(left,d),here(left,e),here(right,d),paint[k],normal);
                    else face(here(left,d),here(left,e),here(right,e),here(right,d),paint[k],normal);
                }
            }
            return;
        }
        V a{half,0,0};
        beam(centre-a,centre+a,radius,radius,rubber,count,true);
        if(count>=8)beam(centre-a*1.10,centre+a*1.10,radius*.52,radius*.52,steel,count,true);
    }
    // Elliptic body stations. Window areas follow the loft and its normals.
    struct Section {double y,z,rx,rz;};
    static V ring(Section r,double a){return {r.rx*cos(a),r.y,r.z+r.rz*sin(a)};}
    template<class Colour>void loft(Section a,Section b,int sides,Colour paint,
                                    const Section* before=nullptr,const Section* after=nullptr){
        auto p=ring(a,0.),q=ring(b,0.);
        for(int j=1;j<=sides;j++){
            double r=2*pi*j/sides;
            auto s=ring(a,r),t=ring(b,r);
            Paint col=paint(std::sin(r-pi/sides),std::cos(r-pi/sides));
            V n{cos(r-pi/sides),0,sin(r-pi/sides)};
            if((col.x<0&&glazing)||((before||after)&&sides>=10)){
                // Use a common tangent at the joint between each pair
                // of sections. The windscreen and the painted fuselage
                // now share smooth normals at the sill and around the roof.
                auto normal=[](Section c,Section l,Section h,double angle){
                    V across{-c.rx*std::sin(angle),0.,c.rz*std::cos(angle)};
                    if(c.rx<.0001)return V{0.,c.y==l.y?-1.:1.,0.};
                    V slope=(ring(h,angle)-ring(c,angle)).unit()+
                             (ring(c,angle)-ring(l,angle)).unit();
                    return slope.cross(across).unit();
                };
                const auto& low=before?*before:a;
                const auto& high=after?*after:b;
                double angle=r-2.*pi/sides;
                V A=normal(a,low,b,angle),B=normal(b,a,high,angle);
                V C=normal(b,a,high,r),D=normal(a,low,b,r);
                if(col.x<0&&glazing){
                    const Paint clean{.122f,.22f,.264f};
                    if(parkedCanopy||(at(p)-viewer).dot(basis.rotate(A+B+C+D))<0.){
                        lightVertex(p,A,clean,5.5f);lightVertex(q,B,clean,5.5f);lightVertex(t,C,clean,5.5f);
                        lightVertex(p,A,clean,5.5f);lightVertex(t,C,clean,5.5f);lightVertex(s,D,clean,5.5f);
                    }
                }else{
                    auto put=[&](V pos,V norm){v(pos,basis.rotate(norm).unit(),col);};
                    if(b.rx>.0001){put(p,A);put(q,B);put(t,C);}
                    if(a.rx>.0001){put(p,A);put(t,C);put(s,D);}
                }
            }else if(a.rx<.0001)tri(p,q,t,col,n);
            else if(b.rx<.0001)tri(p,q,s,col,n);
            else face(p,q,t,s,col,n);
            p=s;q=t;
        }
    }
    void section(Section a,Section b,int sides,Paint c){
        loft(a,b,sides,[&](double,double){return c;});
    }
    void hoop(Section s,Paint col,double width,int n=12){
        auto a=s,b=s;a.y-=width*.5;b.y+=width*.5;
        a.rx+=.014;b.rx+=.014;a.rz+=.014;b.rz+=.014;
        for(int k=0;k<n;k++){
            double i=k*pi/n,j=(k+1)*pi/n;
            face(ring(a,i),ring(b,i),ring(b,j),ring(a,j),col);
        }
    }
};
}
#include "Standby.hpp"
#include "Marshalling.hpp"
#include "NearbyPilot.hpp"
namespace airside {
constexpr double towHeight=towing::axleHeight;
constexpr V aftEye{0.,-towing::tugArm,towing::tugEyeZ};
#include "Remorqueur.hpp"
#include "ClubSails.hpp"
inline void sailplane(Shape a,int detail,Paint mark,bool gear=false,bool two=false,bool trainer=false,bool school=false){
    clubglider::shell(a,detail,mark,gear,two,trainer,school);
    for(double s:{1.,-1.}){
        struct Wing{double x,le,chord,z;};
        Wing ribs[]={{.2,.45,.982,.072},{3.49,.396,.833,.145},{6.52,.29,.594,.244},{8.38,.105,.367,.341},{8.93,-.13,.173,.452},{8.985,-.219,.111,.721}};
        if(trainer){
            ribs[0]={.23,.61,1.35,.129};ribs[1]={2.95,.576,1.224,.187};
            ribs[2]={5.96,.463,.884,.255};ribs[3]={8.116,.368,.656,.307};
            ribs[4]={8.43,.322,.541,.321};ribs[5]={8.50,.235,.396,.333};
            a.beam({s*8.397,.005,.294},{s*8.397,.005,.231},.06,.04,mark,7,true);
            a.wheel({s*8.397,.005,.214},.05,.024,detail?8:5);
        }else if(gear&&detail){
            // Replaceable rounded tip skid under the single-seater.
            V tip=standby::wingContact(false,s);
            a.beam(tip+V{0.,-.083,.044},tip+V{0.,0.,.032},.009,.032,cream,8,true);
            a.beam(tip+V{0.,0.,.032},tip+V{0.,.129,.048},.032,.008,cream,8,true);
        }
        for(int i=0;i<5;i++){
            auto at=[&](int k,double v,double t){
                auto r=ribs[k];return V{s*r.x,r.le-v*r.chord,r.z+t*r.chord};
            };
            auto color=i==4||(trainer&&i==3)?mark:snow;
            if(detail>1){
                standby::airfoil(a,s,at,color,color.x==snow.x,i);
                clubglider::fitting(a,s,at,i,trainer);
            }
            else if(!detail)a.face(at(i,0,0),at(i+1,0,0),at(i+1,1,0),at(i,1,0),color,{0,0,1});
            else{
                a.face(at(i,0,0),at(i+1,0,0),at(i+1,.31,.084),at(i,.31,.084),color,{0,0,1});
                a.face(at(i,.31,.084),at(i+1,.31,.084),at(i+1,1,0),at(i,1,0),color,{0,0,1});
                a.face(at(i,0,0),at(i,.32,-.035),at(i+1,.32,-.035),at(i+1,0,0),cream,{0,0,-1});
                a.face(at(i,.32,-.035),at(i,1,0),at(i+1,1,0),at(i+1,.32,-.035),cream,{0,0,-1});
                a.beam(at(i,.77,.03),at(i+1,.77,.03),.005,.003,trim,3);
            }
        }
        clubglider::empennage(a,detail,s,mark,trainer,school);
    }
    if(gear){
        a.wheel({0,.125,-.427},.176,.053,detail==2?12:detail?8:5);
        a.wheel({0,-4.462,-.076},.085,.027,detail?8:5);
    }
}
} // namespace airside
#include "HighWing.hpp"
