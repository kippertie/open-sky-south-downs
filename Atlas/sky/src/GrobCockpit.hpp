#pragma once
#include "Aircraft.hpp"
#include "CockpitAtlas.hpp"
#include "GrobDials.hpp"
#include "GrobOccupant.hpp"
#include "GrobShell.hpp"
#include <array>

// Neutral left eye. X right, Y ahead and Z up. Proportions are fitted to
// owner references. The electronics run the simulator's own displays.
namespace grob::cabin {
using P=Axis;
using Colour=Vec3;
namespace ink=grobdials::detail;
using ink::vec;
using ink::rgb;
constexpr P X{1,0,0},Y{0,1,0},Z{0,0,1},N{0,-1,0};
constexpr double pi=3.141592653589793,tilt=mould::tilt;
constexpr double centre=mould::radioOffset;
constexpr Colour alloy=rgb(0xbfc3c0),pale=rgb(0xe5e1cc),rim=rgb(0x12171b),black=rgb(0x080b0e),panel=rgb(0x434c51),
    shale=rgb(0x333e46),knurled=rgb(0x242a30),claret=rgb(0xb52c20),blue=rgb(0x2470a4),
    yellow=rgb(0xe8ad39),green=rgb(0x5b8971),fabric=rgb(0x42566a),rubber=rgb(0x191d21);
constexpr P base{centre,mould::boardDistance,-mould::boardDrop};
inline P origin(double x,double z,double depth=0.){
    const double c=std::cos(tilt),s=std::sin(tilt);
    return {x,base.y+z*s-depth*c,base.z+z*c+depth*s};
}
struct Shop {
    Mesh& m;
    const P flat{0,std::sin(tilt),std::cos(tilt)},normal{0,-std::cos(tilt),std::sin(tilt)};
    void tri(P a,P b,P c,P n,Colour col){
        ink::triangle(m,ink::vertex(a,n,col),ink::vertex(b,n,col),ink::vertex(c,n,col));
    }
    void quad(P a,P b,P c,P d,P n,Colour col){
        ink::quad(m,ink::vertex(a,n,col),ink::vertex(b,n,col),ink::vertex(c,n,col),ink::vertex(d,n,col));
    }
    void block(P p,P a,P b,P c,Colour col){
        auto sides=[&](P w,P h,P u){
            for(double s:{-1.,1.}){
                P v=p+u*s,n=u.unit()*s;
                quad(v-w-h,v+w-h,v+w+h,v-w+h,n,ink::scaled(col,.92+.08*n.z-.055*n.y));
            }
        };
        sides(a,b,c);sides(c,a,b);sides(b,c,a);
    }
    void box(double x,double z,double w,double h,double d,double e,Colour col){
        block(origin(x,z,(d+e)*.5),X*(w*.5),flat*(h*.5),normal*((e-d)*.5),col);
    }
    void dialText(double x,double z,std::string_view t,double size,double depth,Colour col=pale,double width=.91){
        Mesh copy;
        ink::lettering(copy,{0,0},t,size,col,0.,0.,width,.122);
        ink::append(m,copy,origin(x,z,depth),1.,sin(tilt),cos(tilt));
    }
    void rod(P a,P d,double r,double q,Colour col,int k=12,bool cap=true){
        auto axis=(d-a).unit(),x=((std::abs(axis.z)<.92?Z:X).cross(axis)).unit(),z=axis.cross(x);
        auto at=[&](int i){return x*cos(i*2.*pi/k)+z*sin(i*2.*pi/k);};
        P u=x;
        for(int i=1;i<=k;++i){
            auto v=at(i);
            P l=a+u*r,h=a+v*r,g=d+v*q,f=d+u*q;
            ink::quad(m,ink::vertex(l,u,col),ink::vertex(h,v,col),ink::vertex(g,v,col),ink::vertex(f,u,col));
            if(cap){
                if(q>.00001)tri(d,f,g,axis,ink::scaled(col,1.12));
                if(r>.00001)tri(a,h,l,axis*-1.,ink::scaled(col,.74));
            }
            u=v;
        }
    }
    void button(double x,double z,double r,double from,double to,Colour c,int n=16){
        rod(origin(x,z,from),origin(x,z,to),r,r,c,n);
    }
    void fastener(double x,double z,double p){
        button(x,z,.0027,p,p+.001,alloy,9);
        auto dia=(X*cos(x*134.)+flat*sin(x*134.))*.0026;
        auto bottom=origin(x,z,p+.00105);
        rod(bottom-dia,bottom+dia,.00032,.00032,rim,4,false);
    }
    void knob(P p,P direction,double radius,double length,Colour paint){
        P axis=direction.unit();
        rod(p,p+axis*(.14*length),radius*.81,radius,knurled,16);
        rod(p+axis*(.14*length),p+axis*(length*.93),radius,radius*.98,paint,22);
        rod(p+axis*(.93*length),p+axis*length,radius*.98,radius*.835,paint,22);
        P tangent=(std::abs(axis.x)<.85?X:Y).cross(axis).unit(),h=axis.cross(tangent);
        for(int k=0;k<18;++k){
            auto a=pi*k/9.;
            auto d=(tangent*sin(a)+h*cos(a))*radius*.974;
            rod(p+d+axis*(.19*length),p+d+axis*(.88*length),.00043,.00037,ink::scaled(paint,.67),4,false);
        }
    }
    void label(double x,double z,double w,double h,double depth,cockpit::Rect rect,bool display=false){
        auto tex=[&](double u,double v){
            P p=origin(x+w*(u-.5),z+h*(v-.5),depth);
            return Vertex{vec(p),{float((rect.x+u*rect.w)/cockpit::atlasWidth),float(1.-(rect.y+v*rect.h)/cockpit::atlasHeight),0},
                         {1,1,1},display?3.5f:3.f};
        };
        ink::quad(m,tex(0,0),tex(1,0),tex(1,1),tex(0,1));
    }
    void roundBox(double cx,double cz,double w,double h,double radius,double d,double e,Colour c){
        auto loop=[&](int j,double depth){
            int k=(j%24)/6;
            auto a=(k+(j%6)/5.)*pi*.5;
            double x=(w*.5-radius)*((k==0||k==3)?1:-1)+radius*cos(a);
            double z=(h*.5-radius)*(k<=1?1:-1)+radius*sin(a);
            return origin(cx+x,cz+z,depth);
        };
        for(int j=0;j<24;++j){
            P p=loop(j,d),q=loop(j+1,d),u=loop(j,e),v=loop(j+1,e);
            tri(origin(cx,cz,e),u,v,normal,c);
            quad(p,q,v,u,(q-p).cross(normal).unit(),ink::scaled(c,.79));
        }
    }
};


// A single stitched crash pad wraps the panel aperture. Profiled leather,
// welting, seams and screw collars are separate from the instrument faces.
inline constexpr Colour leather=rgb(0x49312d),welt=rgb(0x392422),wax=rgb(0x98765c),
          parchment=rgb(0xf8e5ab),nickel=rgb(0xbcb8aa),lacquer=rgb(0x231c1a);
struct Opening {double x,z,size;grobdials::Type type;};
inline constexpr Opening panelGauges[]={
    {-.126,.040,.081,grobdials::Type::Airspeed},{-.035,.040,.081,grobdials::Type::Attitude},
    {.056,.040,.081,grobdials::Type::Altitude},{.146,.040,.079,grobdials::Type::DigitalVariometer},
    {-.126,-.053,.064,grobdials::Type::Turn},{-.035,-.053,.081,grobdials::Type::Traffic},
    {.056,-.053,.081,grobdials::Type::Transponder},{.146,-.053,.079,grobdials::Type::Radio},
    {.386,.002,.076,grobdials::Type::Tach},{.465,.002,.062,grobdials::Type::Blank},
    {.547,.002,.064,grobdials::Type::Airspeed},{.639,.002,.065,grobdials::Type::OutsideTemperature}
};
// Bake occlusion once. Recesses at the brow, instrument rims and the
// tablet cradle all use the dimensions of the objects in the cabin.
inline void fascia(Shop& g,double cx){
    constexpr int cols=114,rows=34;
    std::array<Vertex,cols+1> lower{},upper{};
    for(int j=0;j<=rows;j++){
        const double z=-.108*std::cos(pi*j/rows);
        const double rounding=std::max(0.,std::abs(z)-.050);
        const double extent=.402+std::sqrt(std::max(0.,.058*.058-rounding*rounding));
        for(int k=0;k<=cols;k++){
            const double dx=extent*(2.*k/cols-1.),x=cx+dx;
            const double edge=std::min(extent-std::abs(dx),.108-std::abs(z));
            double gain=1.-.31*std::exp(-edge/.0067)-.062*std::exp(-(.108-z)/.054);
            for(const auto& dial:panelGauges){
                const double d=std::hypot(x-dial.x,z-dial.z)-dial.size*.5;
                gain*=1.-.27*std::exp(-std::max(0.,d)/.0057);
            }
            const double clamp=std::max(std::abs(x-centre)-.064,std::abs(z-mould::tabletZ)-.096);
            gain*=1.-.28*std::exp(-std::max(0.,clamp)/.026);
            const double gauges=std::max(std::abs(x-.497)-.165,std::abs(z-.073)-.021);
            gain*=1.-.19*std::exp(-std::max(0.,gauges)/.005);
            upper[k]=ink::vertex(origin(x,z,.0003),g.normal,ink::scaled(parchment,gain));
            if(k&&j)ink::quad(g.m,lower[k-1],lower[k],upper[k],upper[k-1]);
        }
        lower.swap(upper);
    }
    for(const auto& dial:panelGauges){
        const double k=.366*dial.size;
        for(double sx:{-1.,1.})for(double sz:{-1.,1.}){
            const double x=dial.x+sx*k,z=dial.z+sz*k;
            if(x>.35&&z<-.021)continue;
            g.button(x,z,.0027,.00034,.00057,ink::scaled(nickel,.54),10);
            g.button(x,z,.00196,.00058,.00137,rim,8);
            const auto c=origin(x,z,.00147);
            const double angle=537.*x-73.*z;
            const P arm=(X*std::cos(angle)+g.flat*std::sin(angle))*.00153;
            g.rod(c-arm,c+arm,.00024,.00024,alloy,4,false);
        }
    }
}
inline void leatherPatch(Shop& g,P p,P q,P u,P v,Colour colour){
    // The grain follows the material through head turns. Use the same
    // fine and broad finish maps as the LAK's painted cockpit fittings.
    auto dye=[&](P pos){
        auto vertex=ink::vertex(pos,N,colour);
        vertex.kind=2.375f;
        vertex.n={float((pos.x+.272*pos.z)*7.44),float((pos.y+.71*pos.z)*7.44),0};
        return vertex;
    };
    ink::quad(g.m,dye(p),dye(q),dye(u),dye(v));
}
inline void border(Shop& g){
    const double cx=.252;
    // Rounded frame with two rows of short stitches. The outer edge turns
    // in towards the footwell before disappearing under the weather seal.
    g.roundBox(cx,0,.962,.257,.073,-.153,-.0022,welt);
    g.roundBox(cx,0,.944,.237,.068,-.0022,-.001,leather);
    fascia(g,cx);
    constexpr int straight=70,shorts=12,corner=9;
    constexpr int side=straight+shorts+2*corner;
    auto point=[&](int j,double spread,double depth){
        int k=j%side;
        double u,v,sgn=j/side%2?-1.:1.;
        const double a=.399,b=.048,r=.062+spread;
        if(k<straight){u=lerp(-a,a,double(k)/straight);v=b+r;}
        else if(k<straight+corner){
            double theta=(k-straight)*pi*.5/corner;u=a+r*sin(theta);v=b+r*cos(theta);
        }else if(k<straight+corner+shorts){
            u=a+r;v=lerp(b,-b,double(k-straight-corner)/shorts);
        }else{
            double theta=(k-straight-corner-shorts)*pi*.5/corner;
            u=a+r*cos(theta);v=-b-r*sin(theta);
        }
        return origin(cx+u*sgn,v*sgn,depth);
    };
    struct Edge{double r,d;Colour c;};
    constexpr Edge edge[]={{-.0035,-.002,welt},{-.0025,.004,welt},{.0002,.009,leather},
        {.0043,.012,leather},{.009,.013,rgb(0x563a34)},{.015,.012,leather},
        {.019,.009,welt},{.021,.003,leather},{.021,-.073,leather}};
    for(int j=0;j<side*2;j++){
        for(unsigned k=1;k<std::size(edge);++k){
            auto a=edge[k-1],b=edge[k];
            auto p=point(j,a.r,a.d),q=point(j+1,a.r,a.d),u=point(j+1,b.r,b.d),v=point(j,b.r,b.d);
            leatherPatch(g,p,q,u,v,b.c);
        }
        g.rod(point(j,.0146,.0127),point(j+1,.0146,.0127),.0011,.0011,welt,6,false);
        for(double offset:{.0049,.0118}){
            P a=point(j,offset,.0134),q=point(j+1,offset,.0134);
            int n=(q-a).length()>.008?2:1;
            for(int i=0;i<n;i++)
                g.rod(a+(q-a)*((i+.18)/n),a+(q-a)*((i+.82)/n),.00035,.00037,wax,4,false);
        }
    }
    for(double x:{-.182,-.077,.020,.108,.193,.321,.477,.584,.657}){
        g.fastener(x,.100,.0004);g.fastener(x,-.100,.0004);
    }
    for(int s:{-1,1}){
        g.fastener(cx+s*.451,.017,.0005);g.fastener(cx+s*.448,-.037,.0005);
    }
}
inline void shroud(Shop& g){
    // Supple top and embossed grilles set into the padding at the base
    // of the windscreen. Lower edges follow the real fuselage sections.
    auto shelf=[](double x,double y){
        const auto ring=mould::at(x+eyeX);
        double a=acos(std::pow(std::min(.999,std::abs(y)/ring.width),1./ring.round));
        double limit=mould::section(ring,a,1).z-.008-eyeZ;
        double v=clamp01((x-.665)/.36);
        double z=lerp(-.173,-.145,v)-.010*std::pow(std::abs(y)/.45,3.);
        z-=.071*std::pow(clamp01((std::abs(y)-.354)/.127),2.4);
        return P{y-eyeY,x,std::min(z,limit)};
    };
    for(int i=0;i<48;++i){
        double a=.478*(i/24.-1.),b=a+.478/24.;
        for(int j=0;j<7;++j){
            double d=.652+j*.054,e=d+.054;
            auto p=shelf(d,a),q=shelf(d,b),u=shelf(e,b),v=shelf(e,a);
            const double h=std::hypot(std::abs(.5*(a+b))-.257,d+.027-.762);
            const double shade=.95-.24*std::exp(-std::max(0.,h-.047)/.021);
            leatherPatch(g,p,q,u,v,ink::scaled(j==6?welt:leather,shade));
            if(j==0)leatherPatch(g,p,q,q-Z*.024,p-Z*.024,leather);
        }
    }
    // A pair of speakers, vent blades and demist ports in the brow.
    for(int s:{-1,1}){
        const P p=shelf(.762,s*.257),n=P{0,-.037,1}.unit();
        const P along=n.cross(X).unit();
        g.rod(p-Z*.004,p+n*.008,.057,.054,welt,32);
        g.rod(p+n*.008,p+n*.012,.052,.05,rubber,32);
        g.rod(p+n*.012,p+n*.013,.047,.047,knurled,32);
        for(int j=-13;j<=13;++j){
            auto a=j*.0033,b=sqrt(.047*.047-a*a);
            g.rod(p+X*a-along*b+n*.0139,p+X*a+along*b+n*.0139,.00085,.00085,black,4,false);
        }
        auto q=shelf(.791,s*.111);
        g.block(q+Z*.004,X*.036,Y*.016,Z*.006,knurled);
        for(int j:{-1,0,1})g.block(q+Z*.010+Y*(.009*j),X*.032,Y*.0016,Z*.0008,black);
        g.roundBox(.252+.082*s,.112,.090,.023,.006,.009,.017,welt);
        g.box(.252+.082*s,.112,.080,.015,.017,.018,black);
        for(int i=0;i<6;++i)g.box(.252+.082*s+(i-2.5)*.012,.112,.001,.012,.018,.021,knurled);
        g.box(.252+.082*s,.112,.079,.0015,.018,.020,panel);
    }
}
inline void rectangle(Shop& g,P p,P halfWidth,P halfHeight,cockpit::Rect r,bool display){
    auto at=[&](double u,double v){
        auto pos=p+halfWidth*(u*2.-1)+halfHeight*(v*2.-1);
        return Vertex{vec(pos),{float((r.x+u*r.w)/cockpit::atlasWidth),
            float(1.-(r.y+v*r.h)/cockpit::atlasHeight),0},{1,1,1},display?3.5f:3.f};
    };
    ink::quad(g.m,at(0,0),at(1,0),at(1,1),at(0,1));
}
inline void wire(Shop& g,P p,P q,P a,P b,double r,Colour c,int n=18){
    P last=p;
    for(int i=1;i<=n;i++){
        double u=double(i)/n,t=1.-u;
        P next=p*(t*t*t)+a*(3*t*t*u)+b*(3*t*u*u)+q*(u*u*u);
        g.rod(last,next,r,r,c,6,false);last=next;
    }
}
inline void roof(Shop& g){
    // Two ball vents above the seats, and the compass suspended just
    // to the pilot's side of the roof mounting bracket.
    P p{.252,.289,.220};
    g.block(p,X*.135,Y*.148,Z*.012,welt);
    g.block(p-Z*.006,X*.131,Y*.145,Z*.014,rim);
    for(double s:{-1.,1.}){
        auto a=p+X*(s*.069)-Z*.017;
        g.rod(a,a-Z*.008,.045,.039,knurled,20);
        g.rod(a-Z*.008,a-Z*.016,.034,.028,rubber,20);
        for(int k=-6;k<=6;k++){
            double y=.004*k,d=std::sqrt(.027*.027-y*y);
            g.rod(a-Z*.016+Y*y-X*d,a-Z*.016+Y*y+X*d,.001,.001,panel,5,false);
        }
        for(int j:{-1,1}){
            P bolt=p+X*(.11*j)+Y*(.113*s);
            g.rod(bolt-Z*.018,bolt-Z*.021,.003,.003,alloy,8);
        }
    }
    const P centre{.181,.514,.116};
    g.block(centre,X*.032,Y*.026,Z*.034,rim);
    g.block(centre+N*.024,X*.034,Y*.004,Z*.036,rubber);
    g.rod(centre,centre+Y*.049,.032,.029,knurled,22);
    g.rod(centre,centre-Y*.029,.030,.029,knurled,24);
    g.rod(centre-Y*.029,centre-Y*.030,.026,.025,black,24);
    for(int i:{-1,1})for(int j:{-1,1}){
        auto q=centre+X*(i*.028)+Z*(j*.030);
        g.rod(q-Y*.028,q-Y*.030,.0025,.0021,alloy,8);
    }
    rectangle(g,centre-Y*.0304,X*.024,Z*.012,cockpit::compass,false);
    auto a=centre+Z*.032;
    auto b=P{.226,.416,.204};
    g.rod(b-X*.018,b+X*.018,.009,.009,black,12);
    P d=b-a,n=d.cross(X).unit();
    g.block((a+b)*.5,d*.51,n.cross(d).unit()*.013,n*.0024,knurled);
    g.block(centre+Z*.038-Y*.010,X*.032,Y*.026,Z*.002,rim);
}
inline void avionics(Shop& g){
    // Tablet on its ball joint. Both charts are generated from the running
    // flight, the open terrain grid, track log and task. All labels are our
    // own, right down to the integrated lower moving map and receiver.
    constexpr double x=centre,z=mould::tabletZ,d=mould::tabletDepth;
    g.roundBox(.257,-.052,.143,.110,.009,.001,.009,rim);
    g.roundBox(.257,-.052,.131,.101,.006,.009,.012,black);
    g.label(.257,-.058,.117,.079,.0125,cockpit::localChart,true);
    g.dialText(.257,-.103,"ATLAS",.005,.013,alloy);
    g.rod(origin(x,.03,.002),origin(x,.028,.064),.013,.016,rubber,16);
    g.roundBox(x,z,.143,.203,.010,d-.012,d-.003,knurled);
    g.roundBox(x,z,.142,.202,.009,d-.004,d-.002,alloy);
    g.roundBox(x,z,.140,.201,.008,d-.002,d-.0005,black);
    g.label(x,z,.125,.181,d,cockpit::nav,true);
    g.button(x,z+.096,.0019,d,d+.0004,knurled);
    g.button(x,z-.095,.0036,d,d+.0004,shale);
    g.button(x,z-.095,.003,d+.0004,d+.0006,rim);
    for(int j:{-1,1}){
        g.roundBox(x+.052*j,z-.097,.018,.017,.003,d-.016,d+.003,knurled);
        g.box(x+.054*j,z-.090,.013,.002,d+.003,d+.004,rim);
        g.roundBox(x+.052*j,z+.099,.018,.012,.002,d-.010,d+.001,knurled);
    }
    g.box(x,z-.108,.010,.014,d-.009,d-.004,pale);
    wire(g,origin(x,z-.114,d-.006),origin(.308,.063,.008),
         origin(.235,-.122,.093),origin(.350,-.030,.038),.00166,pale,24);
    wire(g,origin(.182,.051,.013),origin(.178,-.098,.016),
         origin(.181,.026,.032),origin(.144,-.116,.040),.0017,black);
    g.rod(origin(.179,-.096,.005),origin(.179,-.096,.018),.005,.006,rubber,7);
    // Suction mounted traffic receiver and its power lead at the far screen.
    g.rod({.742,.714,-.256},{.754,.748,-.234},.014,.034,rubber,18);
    g.rod({.735,.718,-.247},{.720,.660,-.241},.012,.010,black,13);
    g.roundBox(.722,.066,.075,.095,.009,.029,.048,rgb(0xeae7e4));
    g.roundBox(.722,.066,.073,.093,.008,.048,.049,rgb(0xf8f7f0));
    for(int j=0;j<3;j++)g.button(.711+.010*j,.095,.0016,.049,.050,rgb(0x6bba80),8);
    g.dialText(.722,.041,"AIR",.0065,.050,rim);
    g.button(.722,.069,.008,.049,.050,alloy,16);
    g.button(.722,.069,.007,.050,.051,pale,16);
    wire(g,origin(.722,.021,.039),origin(.676,-.241,.070),
         origin(.717,-.091,.036),origin(.746,-.153,.077),.0019,pale);
}
inline void ignitionBoard(Shop& g){
    g.dialText(.034,.086,"G-CHIG",.0125,.001,rim,1.10);
    g.roundBox(-.129,.085,.054,.009,.002,.0005,.0012,rubber);
    g.dialText(-.129,.085,"NO SMOKING",.0038,.0016);
    g.dialText(.136,.086,"NAV",.004,.001,rim);
    g.dialText(.365,-.042,"IGNITION",.0046,.001,black);
    g.button(.365,-.073,.019,.001,.003,rim);
    g.button(.365,-.073,.016,.003,.007,alloy);
    g.button(.365,-.073,.010,.007,.009,knurled);
    for(int i=-2;i<=2;i++){
        double a=i*.59;auto p=origin(.365+sin(a)*.015,-.073+cos(a)*.015,.008);
        g.rod(p,p+(X*sin(a)+g.flat*cos(a))*.004,.0005,.0005,black,4,false);
    }
    g.box(.349,-.103,.052,.008,.0004,.0008,rim);
    g.dialText(.349,-.103,"L  R  BOTH  START",.0037,.001,pale);
    // Round blank and a revised radio stack. The small white labels follow
    // the real rows in the right hand panel.
    constexpr const char* titles[]={"ALT","WARN","FUEL","NAV","RAD","TX","LIGHTS",
        "MASTER","OIL","AMPS","PUMP","HEAT","INST","AUX"};
    for(int j=0;j<2;++j){
        for(int i=0;i<7;++i){
            double x=.402+i*.032,z=-.041-j*.039;
            g.box(x,z-.011,.029,.007,.0005,.0017,rim);
            g.dialText(x,z-.011,titles[j*7+i],.00335,.002,pale);
            if(i==1||(i==2))continue;
            g.button(x,z,.008,.001,.004,alloy,8);
            g.button(x,z,.0055,.004,.005,black,10);
            if((i==4||i==0)&&j==1)continue;
            auto p=origin(x,z,.004),q=origin(x,z+((i==0||i==5)?.008:-.008),.020);
            g.rod(p,q,.00195,.00255,nickel,8);
            g.rod(q,q+(q-p)*.23,.0028,.0031,i==6?knurled:alloy,8);
        }
    }
    g.roundBox(.648,-.044,.055,.018,.002,.002,.005,black);
    g.dialText(.648,-.044,"ENGINE HOURS",.004,.0052,alloy);
    // The port throttle is a pull rod at the upper left corner.
    g.dialText(-.145,.120,"THROTTLE",.0044,.015,alloy);
}
inline Mesh board(){
    Mesh result;
    Shop g{result};
    border(g);shroud(g);roof(g);avionics(g);ignitionBoard(g);
    for(auto& v:result)if(v.kind<3.f)v.kind=2.03125f;
    for(int s:{-1,1}){
        // Large side consoles sweep into the carpeted footwells.
        P inner{.252+.427*s,.259,-.511};
        g.block(inner,X*.042,Y*.298,Z*.137,shale);
        g.block(inner+Z*.143,X*.046,Y*.297,Z*.009,knurled);
        g.rod(inner+X*(-.033*s)+Z*.153-Y*.311,inner+X*(-.033*s)+Z*.153+Y*.308,.005,.005,panel,8);
        g.rod({.252+.495*s,.323,-.383},{.252+.499*s,.568,-.377},.009,.009,rim,9);
        g.rod({.252+.464*s,.565,-.340},{.252+.472*s,.596,-.353},.015,.017,alloy,9);
        g.rod({.252+.473*s,.6,-.353},{.252+.470*s,.544,-.345},.006,.007,knurled,12);
        // Floor and footwell around the rudder arc.
        P feet{.252+.252*s,.591,-.732};
        g.block(feet,X*.156,Y*.29,Z*.023,black);
        g.block(feet+Z*.023,X*.15,Y*.253,Z*.003,shale);
        for(int k=-7;k<=7;++k)g.block(feet+Z*.028+X*(k*.016),X*.0032,Y*.235,Z*.001,rubber);
    }
    // Centre tunnel and linked throttle/trim quadrants.
    P c{.252,.224,-.563};
    g.block(c,X*.054,Y*.316,Z*.150,shale);
    g.block(c+Z*.149,X*.057,Y*.317,Z*.010,rim);
    g.block(c+Z*.155+Y*.066,X*.049,Y*.205,Z*.009,panel);
    for(int j:{-1,1}){
        auto p=c+Z*.165+Y*.066+X*(j*.025);
        g.block(p,X*.008,Y*.158,Z*.002,black);
        for(int k=0;k<13;++k)g.block(p+Y*((k-6)*.022)+X*(j*.0135),X*(k%3?.0028:.005),Y*.0007,Z*.001,pale);
    }
    g.roundBox(.252,-.199,.112,.155,.015,-.044,.045,leather);
    g.roundBox(.252,-.198,.104,.150,.014,.045,.047,parchment);
    g.dialText(.252,-.142,"FEATHERING",.006,.048,rim);
    g.dialText(.252,-.184,"PARK  BRAKE",.006,.048,rim);
    g.dialText(.252,-.236,"CARB HEAT",.006,.048,rim);
    return result;
}

inline void instruments(Mesh& m,const Flight& f){
    for(const auto& q:panelGauges)
        grobdials::draw(m,f,q.type,origin(q.x,q.z,.0016),q.size,tilt);
    grobdials::drawEngineStrip(m,f,origin(.497,.073,.002),.331,.043,tilt);
    grobdials::drawHourMeter(m,f,origin(.649,-.075,.002),.057,.027,tilt);
}
inline void controls(const Flight& f,const Controls& c,Shop& g){
    const auto& sys=f.tourer;
    const auto& e=sys.engine;
    auto hot=[&](int i,int j,Colour lens,bool on){
        double x=.402+i*.032,z=-.041-j*.039;
        g.button(x,z,.0083,.0005,.004,rim);
        auto light=on?lens:ink::scaled(lens,.56);
        g.button(x,z,.0067,.004,.010,light);
        g.button(x,z,.0054,.010,.0112,ink::mix(light,pale,on?.22:.07));
    };
    hot(1,0,ink::gold,sys.gear.parked||e.over>.3);
    hot(2,0,green,e.firing);
    hot(1,1,ink::red,e.rpm>300&&e.oilBar<1.1);
    hot(2,1,ink::red,e.amps<-.6);
    for(int i:{0,4}){
        double x=.402+i*.032;
        bool active=i?c.piston.heat:c.piston.ignition;
        auto p=origin(x,-.080,.005),q=origin(x,-.080+(active?.008:-.008),.020);
        g.rod(p,q,.0022,.0029,alloy,8);
        g.rod(q,q+(q-p)*.25,.0032,.0031,i?knurled:claret,8);
    }
    P pin=origin(.365,-.073,.0096);
    double rotation=e.cranking?1.24:c.piston.ignition?.69:-.38;
    P direction=X*cos(rotation)+g.flat*sin(rotation),across=g.normal.cross(direction).unit();
    g.block(pin+g.normal*.007,direction*.013,across*.003,g.normal*.008,knurled);
    g.block(pin+g.normal*.015,direction*.008,across*.0006,g.normal*.0006,pale);
    auto ring=pin+g.normal*.022+direction*.008-Z*.007;
    for(int j=0;j<16;++j){
        auto point=[&](double u){return ring+(X*.011+Y*.002)*cos(u*pi/8.)+Z*(.011*sin(u*pi/8.));};
        g.rod(point(j),point(j+1),.0009,.0009,alloy,6,false);
    }
    auto tag=ring-Z*.040-Y*.004;
    g.block(tag,X*.010,Z*.032,Y*.002,rgb(0x285f44));
    g.block(tag+N*.0008,X*.006,Z*.023,Y*.003,rgb(0xe3e2c7));
    Mesh name;
    ink::lettering(name,{0,0},"G-CHIG",.007,black,0.,0.,1.,.118);
    for(auto v:name){
        P pos=tag+Z*v.p.x-X*v.p.z+N*(.0042-v.p.y);
        v.p=vec(pos);v.n=vec(N);g.m.push_back(v);
    }
    auto hand=sys.throttleHand;
    P t=origin(-.195,.092,.018),q=t+P{-.016,-.139,.016}*(1.-.72*hand);
    g.rod(t-g.normal*.03,t,.009,.007,nickel,14);
    g.rod(t,q,.0026,.0026,alloy,9);
    g.rod(q,q+g.normal*.018,.006,.013,alloy,18);
    g.rod(q+g.normal*.018,q+g.normal*.024,.013,.011,nickel,16);
    g.rod(q+g.normal*.024,q+g.normal*.028,.011,.003,nickel,16);
    // Dual throttle linkage. The centre lever and left push-pull knob
    // respond to the hand position, ahead of induction and shaft response.
    double throttle=sys.throttleHand;
    for(int j:{-1,1}){
        double u=j<0?throttle:.5-.5*c.trim;
        P p{.252+j*.025,.29,-.486},q=p+P{0,(u-.5)*.258,.168-.038*std::abs(2.*u-1.)};
        g.rod(p,q,.005,.005,alloy,10);
        g.rod(q-X*.018,q+X*.018,.017,.017,j<0?knurled:green,14);
        g.rod(q-X*.01,q+X*.01,.018,.018,j<0?rubber:green,14);
        g.rod(q-X*.019,q-X*.021,.011,.010,alloy,12);
    }
    const auto shaft=origin(.252,-.158,.046);
    auto handle=shaft+g.normal*(.031+.036*e.coarse+.073*e.feather);
    g.rod(shaft,handle,.006,.006,nickel,12);
    g.rod(handle-X*.052,handle+X*.052,.015,.015,knurled,15);
    auto park=origin(.252,-.207,.047),stop=park+g.normal*(.018+.04*c.piston.parking);
    g.rod(park,stop,.0043,.0043,alloy,10);
    g.knob(stop,g.normal,.014,.017,rim);
    auto carb=origin(.252,-.254,.047),red=carb+g.normal*(.010+.039*e.heat);
    g.rod(carb,red,.005,.005,alloy,10);
    g.knob(red,g.normal,.014,.013,claret);
    for(int seat=0;seat<2;++seat){
        double x=.504*seat;
        const int outside=seat?1:-1;
        // The simulator records the loaded linkages; both columns move
        // together, including during the assisted take-off and replay.
        double roll=f.time>0.?f.pilot.roll:c.stick;
        double pitch=f.time>0.?f.pilot.pitch:c.pull;
        P root{x,.323,-.720};
        P stick=P{.26*roll,-.126-.289*pitch,1}.unit();
        P head=root+stick*.352;
        g.rod(root,head,.014,.011,knurled,13);
        for(int j=0;j<6;++j){
            auto p=root+stick*(j*.014);
            g.rod(p,p+stick*.007,.057-j*.006,.052-j*.006,rubber,12);
            g.rod(p+stick*.007,p+stick*.014,.052-j*.006,.051-j*.006,rim,12);
        }
        g.rod(head-stick*.108,head,.018,.020,rim,17);
        for(int k=0;k<6;++k){
            auto p=head-stick*(.037+.011*k);
            g.rod(p,p+stick*.0035,.0195,.0193,knurled,15);
        }
        g.rod(head-stick*.018,head,.025,.022,knurled,15);
        g.rod(head-stick*.0001,head+stick*.007,.014,.013,black,12);
        g.rod(head+stick*.007,head+stick*.010,.0083,.0076,claret,12);
        g.rod(head+Y*.018-stick*.017,head+Y*.025-stick*.017,.0053,.0053,yellow,9);
        const double brake=f.surfaces.brake;
        P pivot{x+outside*.189,.336,-.438};
        P lever=pivot+P{0,.128-.250*brake,.139-.031*std::abs(2.*brake-1.)};
        g.rod(pivot,lever,.0085,.0085,alloy,10);
        g.rod(lever-Y*.061,lever+Y*.061,.014,.014,blue,14);
        g.rod(lever-Y*.063,lever-Y*.059,.013,.014,knurled,12);
        g.rod(lever+Y*.061,lever+Y*.065,.014,.012,knurled,12);
        for(int k:{-1,1}){
            double push=k*.072*f.surfaces.rudder/(30.*grob::rad);
            double toe=sys.gear.toe[k>0?1:0];
            P end{x+.095*k,.768+push,-.605};
            auto axis=P{0,.113+.32*toe,1}.unit(),fore=axis.cross(X);
            g.rod(end-Z*.112-Y*.05,end,.012,.010,alloy,11);
            g.block(end,X*.047,fore*.007,axis*.068,shale);
            for(int j=0;j<6;++j){
                P r=end-fore*.008+axis*(-.043+.018*j);
                g.rod(r-X*.044,r+X*.044,.0031,.0031,rubber,6);
            }
            g.rod(end+axis*.069-X*.045,end+axis*.069+X*.045,.007,.007,alloy,9);
        }
    }
}
inline void dress(Mesh& target,const Flight& f,Axis head,soaring::Sun key,size_t start){
    // Remain in camera-relative metres. The panel screen carries UV
    // coordinates in place of a normal and must retain them under roll.
    const P light{key.x,key.y,key.z};
    auto world=[&](P q){return f.right*q.x+f.forward*q.y+f.up*q.z;};
    for(size_t i=start;i<target.size();++i){
        auto& v=target[i];auto p=v.p;
        v.p=vec(world(P{p.x,p.y,p.z}-head));
        if(v.kind==3.125f||v.kind==3.25f){
            v.n.z=cockpit::pilot::storeNormal(world(cockpit::pilot::readNormal(v.n.z)));
            continue;
        }
        if(v.kind>=2.05f)continue;
        auto n=world({v.n.x,v.n.y,v.n.z});
        v.n=vec(n);
        double shine=key.z>0.?std::max(0.,n.dot(light)):0.;
        float l=float(.927+.066*n.z+.169*shine);
        v.c=ink::scaled(v.c,l);
    }
}
inline void draw(Mesh& m,const Flight& f,const Controls& c,Axis head,soaring::Sun sun,int section){
    auto start=m.size();
    if(section<0||section==0){
        static const Mesh cache=board();
        m.insert(m.end(),cache.begin(),cache.end());
    }
    if(section<0||section==1){
        auto first=m.size();
        instruments(m,f);
        for(size_t k=first;k<m.size();++k)m[k].kind=2.03125f;
    }
    if(section<0||section==2){
        Shop b{m};
        controls(f,c,b);
        occupants(m,f,c);
    }
    dress(m,f,head,sun,start);
    if(section<0||section==2)grobGlass(m,f,head,sun);
}
} // namespace grob::cabin
