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
inline void sailplane(Shape a,int detail,Paint mark,bool gear=false,bool two=false,bool trainer=false,bool school=false){
    int n=detail>1?20:detail>0?10:6;
    using S=Shape::Section;
    double bow=two?.78:0.;
    S form[]={{-4.76,.15,0,0},{-4.37,.092,.053,.081},{-2.51,.035,.092,.134},
              {-.73,.013,.22,.273},{.15,0,.318,.365},{.67,.014,.336,.428},
              {1.22+bow,.007,.323,.403},{1.91+bow,-.05,.204,.252},{2.367+bow,-.125,.063,.071},{2.425+bow,-.125,0,0}};
    if(trainer){
        // Rounded tandem trainer with a deeper tail boom, broader wing
        // and a split canopy. Keep the tail skid just above the surface.
        form[0].y=-4.93;form[1]={-4.46,.118,.077,.119};
        form[2]={-2.51,.095,.13,.16};form[3]={-.73,.065,.266,.289};
        form[4]={.15,.053,.353,.402};form[5]={.67,.059,.369,.469};
        form[6]={1.61,.037,.362,.467};form[7]={2.79,-.064,.255,.282};
        form[8]={3.30,-.109,.099,.098};form[9]={3.409,-.132,0.,0.};
    }
    for(int i=0;i<9;i++)a.loft(form[i],form[i+1],n,[&](double h,double side){
        if(i>=5&&i<=6&&h>.12)return a.acrylic(tone(glass,.84+.49*h+.07*side));
        if(school)return i==8||((i<=4||i==7)&&h>-.21&&h<.05)?mark:snow;
        if(trainer)return (h>.07&&h<.34&&i<5)?snow:mark;
        if(i>=7)return mark;
        return i>2&&h<0.&&h>-.3?mark:snow;
    },i?form+i-1:nullptr,i<8?form+i+2:nullptr);
    if(a.parkedCanopy)standby::cabin(a,two);
    else if(a.glazing)gliderCabin(a,two);
    if(detail){a.hoop(form[5],cream,.027);a.hoop(form[7],cream,.024);if(two)a.hoop(form[6],cream,.045);}
    for(double s:{1.,-1.}){
        struct Wing{double x,le,chord,z;};
        Wing ribs[]={{.2,.45,.982,.072},{3.49,.396,.833,.145},{6.52,.29,.594,.244},{8.38,.105,.367,.341},{8.93,-.13,.173,.452},{8.985,-.219,.111,.721}};
        if(trainer){
            ribs[0]={.23,.61,1.35,.129};ribs[1]={2.95,.576,1.224,.187};
            ribs[2]={5.96,.463,.884,.255};ribs[3]={8.116,.368,.656,.307};
            ribs[4]={8.43,.322,.541,.321};ribs[5]={8.50,.235,.396,.333};
            a.beam({s*8.397,.005,.294},{s*8.397,.005,.231},.06,.04,mark,7,true);
            a.wheel({s*8.397,.005,.214},.05,.024,7);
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
            if(a.parkedCanopy)standby::airfoil(a,s,at,color,color.x==snow.x,i);
            else if(!detail)a.face(at(i,0,0),at(i+1,0,0),at(i+1,1,0),at(i,1,0),color,{0,0,1});
            else{
                a.face(at(i,0,0),at(i+1,0,0),at(i+1,.31,.084),at(i,.31,.084),color,{0,0,1});
                a.face(at(i,.31,.084),at(i+1,.31,.084),at(i+1,1,0),at(i,1,0),color,{0,0,1});
                a.face(at(i,0,0),at(i,.32,-.035),at(i+1,.32,-.035),at(i+1,0,0),cream,{0,0,-1});
                a.face(at(i,.32,-.035),at(i,1,0),at(i+1,1,0),at(i+1,.32,-.035),cream,{0,0,-1});
                a.beam(at(i,.77,.03),at(i+1,.77,.03),.005,.003,trim,3);
            }
        }
        a.face({s*.041,-3.47,.167},{s*.034,-4.036,1.166},{s*.012,-4.57,1.21},{s*.015,-4.71,.023},trainer&&!school?mark:cream,{s,0,0});
        a.face({s*.047,-3.91,.921},{s*.044,-4.022,1.124},{s*.027,-4.579,1.174},{s*.027,-4.594,1.043},trainer&&!school?snow:mark,{s,0,0});
        a.face({s*.006,-3.976,1.151},{s*1.432,-4.183,1.148},{s*1.471,-4.501,1.148},{s*.008,-4.556,1.15},snow,{0,0,1});
    }
    if(gear){a.wheel({0,.125,-.427},.176,.053,detail?10:5);a.wheel({0,-4.462,-.076},.085,.027,6);}
}
// A strut-braced four-seat tourer, with a high cabin, fixed main legs,
// raised wing tips and a two-blade propeller. All sizes in local metres.
inline void tourer(Shape a,int detail,Paint accent,double angle){
    const int n=detail>1?20:detail?10:6;
    using S=Shape::Section;
    constexpr S forms[]={{-5.61,.093,0,0},{-5.24,.061,.101,.154},{-2.161,.072,.314,.341},
        {-1.32,.081,.452,.493},{-.73,.091,.518,.592},{.02,.085,.562,.61},
        {.624,.046,.552,.574},{1.106,-.061,.521,.41},{1.963,-.091,.439,.35},
        {2.248,-.081,.38,.295},{2.318,-.087,.23,.195}};
    for(int i=0;i<10;i++){
        a.loft(forms[i],forms[i+1],n,[&](double h,double side){
            if(i>=3&&i<=6&&h>.08&&h<(i==6?1.1:.93))return a.acrylic(tone(glass,.82+.42*h+.06*side));
            if(i>=8||(h>-.31&&h<.022))return accent;
            return h<-.45?cream:snow;
        },i?forms+i-1:nullptr,i<9?forms+i+2:nullptr);
    }
    if(a.glazing){powerCabin(a,true);rotation(a,{0.,2.333,-.086},.934,2);}
    if(detail)for(int i:{4,5,6})a.hoop(forms[i],cream,.038,n);
    a.section(forms[10],{2.46,-.086,.022,.019},n,light);
    for(double s:{-1.,1.}){
        auto at=[&](double x,double v,double u){
            double k=std::clamp((x-2.85)/2.65,0.,1.);
            return V{x*s,.67-.21*k-(1.59-.52*k)*v,.618+x*.032+u*(1.-.29*k)};
        };
        double rib[]={0.,2.85,5.32,5.52};
        for(int j=0;j<3;j++){
            double x=rib[j],q=rib[j+1];
            Paint c=j==2?accent:snow;
            a.face(at(x,0,0),at(q,0,0),at(q,.25,.097),at(x,.25,.097),c,{0,0,1});
            a.face(at(x,.25,.097),at(q,.25,.097),at(q,1,0),at(x,1,0),c,{0,0,1});
            a.face(at(x,0,0),at(q,0,0),at(q,1,0),at(x,1,0),j==2?accent:cream,{0,0,-1});
        }
        a.beam({.473*s,.23,-.26},at(3.24,.33,-.013),.046,.036,cream,4);
        a.face({.024*s,-4.204,.15},{1.72*s,-4.771,.171},{1.744*s,-5.421,.167},
             {.034*s,-5.485,.157},cream,{0,0,1});
        a.face({.044*s,-4.08,.196},{.025*s,-5.03,1.58},{.024*s,-5.686,1.58},
             {.062*s,-5.485,.1},snow,{s,0,0});
        a.face({.052*s,-4.707,1.145},{.047*s,-4.90,1.38},{.042*s,-5.59,1.18},
             {.067*s,-5.57,1.04},accent,{s,0,0});
        V hub{1.212*s,-.47,-1.014};
        a.beam({.327*s,-.434,-.306},hub,.056,.036,steel,6);
        a.wheel(hub,.184,.062,detail?10:6);
        if(detail){
            a.beam(at(2.76,.741,-.011),at(5.3,.74,-.011),.008,.006,ink,4);
            V tip{sin(angle)*s,0.,cos(angle)*s},origin{0,2.333,-.086};
            if(!a.glazing){
                a.beam(origin+tip*.138,origin+tip*.845,.039,.021,ink,5);
                a.beam(origin+tip*.845,origin+tip*.934,.021,.011,light,4);
            }
            if(detail>1)a.beam({s*.482,.081,.135},{s*.572,.072,.601},.018,.015,cream,5);
        }
    }
    V nose{0.,1.641,-1.046};
    a.beam({0.,1.596,-.234},nose,.052,.028,steel,5);
    a.wheel(nose,.152,.048,detail?9:5);
}
}
