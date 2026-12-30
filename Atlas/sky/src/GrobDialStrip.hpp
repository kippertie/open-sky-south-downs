#pragma once
#include "GrobDialFaces.hpp"

namespace grobdials::detail {
constexpr double stripWidth=10.,stripHeight=2.;
constexpr double meterWidth=4.8,meterHeight=2.;
constexpr Vec3 stripBlack=rgb(0x10171c),stripEdge=rgb(0x2e373f);
constexpr double stripInk=.096;
constexpr double drumInk=.094;

inline void flatCase(Mesh& m,double width,double height,Vec3 body){
    // A shallow inset, with the mounting panel at depth zero.
    const double x=width*.5,z=height*.5;
    const Point corner[]={{-x,-z},{x,-z},{x,z},{-x,z}};
    const Point shoulder[]={{-x+.051,-z+.036},{x-.051,-z+.036},
                            {x-.051,z-.036},{-x+.051,z-.036}};
    for(int i=0;i<4;++i){
        const int j=(i+1)%4;
        const Point t=corner[j]-corner[i],r=t.perp()*(-1./t.length());
        const Axis n=Axis{r.x,-.62,r.z}.unit();
        quad(m,vertex(point(corner[i],.011),n,stripBlack),
               vertex(point(corner[j],.011),n,stripBlack),
               vertex(point(shoulder[j],.081),n,stripEdge),
               vertex(point(shoulder[i],.081),n,stripEdge));
    }
    rect(m,{},width-.102,height-.072,.082,body);
}
struct StripGauge {
    Sweep sweep;
    int divisions,labels;
    std::string_view name,unit;
    double amber,greenLo,greenHi,limit;
};
constexpr StripGauge stripGauges[]={
    {{0.,100.,-64.,64.},10,5,"FUEL QTY","LITRES",-1.,-1.,-1.,-1.},
    {{50.,300.,-64.,64.},10,5,"CYL TEMP","^C",210.,-1.,-1.,250.},
    {{0.,6.,-64.,64.},12,6,"OIL PRESS","BAR",1.,3.,5.,5.},
    {{40.,140.,-64.,64.},10,5,"OIL TEMP","^C",50.,50.,120.,120.},
    {{8.,16.,-64.,64.},12,6,"VOLTS","DC",11.5,12.,14.5,15.},
    {{-40.,40.,-64.,64.},16,8,"AMPS","DC",-15.,0.,31.,35.}
};
constexpr int stripCount=int(sizeof(stripGauges)/sizeof(*stripGauges));
inline Point stripPivot(int index){return {(index+.5-.5*stripCount)*stripWidth/stripCount,-.117};}
inline Mesh engineStripFace(){
    Mesh m;
    flatCase(m,stripWidth,stripHeight,rgb(0x131b21));
    rect(m,{0,-.183},stripWidth-.211,.165,.086,rgb(0x1b4164));
    rect(m,{0,-.104},stripWidth-.213,.012,.088,rgb(0x2d5574));
    for(int i=0;i<stripCount;++i){
        const auto& g=stripGauges[i];
        const Point p=stripPivot(i);
        constexpr double inner=.724,outer=.766;
        const double a=g.sweep.angle(g.sweep.low),b=g.sweep.angle(g.sweep.high);
        arc(m,p,inner+.016,outer,a,b,stripInk,rgb(0x9ca7a9),20);
        if(g.greenHi>g.greenLo){
            arc(m,p,inner,outer,g.sweep.angle(g.greenLo),g.sweep.angle(g.greenHi),
                stripInk+.003,rgb(0x698b64));
        }
        if(g.amber>=g.sweep.low&&g.amber<g.limit){
            const double v=g.greenLo>g.amber?g.greenLo:g.limit;
            arc(m,p,inner,outer,g.sweep.angle(g.amber),g.sweep.angle(v),
                stripInk+.003,rgb(0xbba573));
        }
        if(g.limit>=g.sweep.low){
            const auto u=radial(g.sweep.angle(g.limit));
            stripe(m,p+u*.679,p+u*.779,.027,stripInk+.006,rgb(0xd55a4a));
        }
        for(int k=0;k<=g.divisions;++k){
            const double v=g.sweep.low+(g.sweep.high-g.sweep.low)*k/g.divisions;
            const double theta=g.sweep.angle(v);
            const Point u=radial(theta);
            const bool major=k%g.labels==0;
            stripe(m,p+u*(major?.656:.690),p+u*.749,major?.023:.014,stripInk+.004,ink);
            if(major)numeral(m,p+u*.545,int(std::lround(v)),.109,ink,stripInk,0.,.86);
        }
        lettering(m,{p.x,-.424},g.name,.130,ink,stripInk,0.,.93);
        lettering(m,{p.x,-.638},g.unit,.101,soft,stripInk,0.,.95);
    }
    lettering(m,{0,-.837},"OPEN SKY",.099,rgb(0x829398),stripInk,0.,.92);
    return m;
}
inline void engineStripHands(Mesh& m,const Flight& f){
    const auto& e=f.tourer.engine;
    const double reading[]={f.tourer.load.litres,e.head,e.oilBar,e.oil,e.volts,e.amps};
    for(int i=0;i<stripCount;++i){
        const Point p=stripPivot(i),u=radial(stripGauges[i].sweep.angle(sane(reading[i])));
        const Point t=u.perp();
        const Vec3 paint=rgb(0xec783d);
        constexpr double d=.114;
        flatQuad(m,p+t*.053+u*.039,p-t*.053+u*.039,p-t*.017+u*.681,p+t*.017+u*.681,d,paint);
        flatTri(m,p-t*.017+u*.681,p+u*.735,p+t*.017+u*.681,d,paint);
        stripe(m,p-u*.016,p+u*.102,.146,d+.004,rgb(0x23313d));
    }
}
inline double hourColumn(int i){return (i-2.5)*.52+(i==5?.075:0.);}
inline Mesh rectangularHourFace(){
    Mesh m;
    flatCase(m,meterWidth,meterHeight,rgb(0x151c21));
    rect(m,{.032,.105},3.586,.854,.085,rgb(0x475258));
    rect(m,{.032,.105},3.478,.760,.088,rgb(0x070d12));
    for(int i=0;i<6;++i){
        const Vec3 base=i==5?rgb(0xc3bdab):rgb(0x293238);
        rect(m,{hourColumn(i),.102},.467,.635,drumInk-.002,base);
        rect(m,{hourColumn(i),.177},.461,.385,drumInk-.001,mix(base,ivory,.11));
    }
    lettering(m,{0,-.610},"ENGINE HOURS",.244,soft,drumInk,0.,.94);
    lettering(m,{1.850,-.607},"1/10",.142,grey,drumInk,0.,.82);
    disc(m,{1.103,-.134},.031,drumInk+.009,ivory,10);
    return m;
}
inline void rectangularHourDigits(Mesh& m,const Flight& f){
    const double seconds=std::max(0.,sane(f.tourer.engine.runTime));
    int tenths=int(std::fmod(seconds/360.,1000000.));
    for(int i=5;i>=0;--i){
        numeral(m,{hourColumn(i),.106},tenths%10,.461,
                i==5?rgb(0x22282b):ivory,drumInk+.005,0.,.95);
        tenths/=10;
    }
}
inline void appendPlate(Mesh& m,const Mesh& local,Axis centre,double sx,double sy,double rake){
    const double s=std::sin(rake),c=std::cos(rake);
    for(Vertex v:local){
        const Axis p{sx*v.p.x,sy*(c*v.p.y+s*v.p.z),sy*(c*v.p.z-s*v.p.y)};
        const Axis n{v.n.x/sx,(c*v.n.y+s*v.n.z)/sy,(c*v.n.z-s*v.n.y)/sy};
        v.p=vec(centre+p);
        v.n=vec(n.unit());
        m.push_back(v);
    }
}
}
