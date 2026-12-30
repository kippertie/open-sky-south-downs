#pragma once
#include "PlacesLineup.hpp"

namespace activity::places::fair {
enum PavilionStyle:uint8_t { TradeStall, DayCanopy, ShowMarquee };
inline constexpr Colour canvas{229,223,198},timber{143,111,74},casing{107,114,107};
inline constexpr Colour canopyColours[]={{109,53,59},{58,94,102},{64,110,85},{174,123,60},
                                      {72,84,122},{153,143,118},{196,185,151}};
struct CanvasSpec {
    double width,length,eave,rise;
    bool stripes,closed;
};
inline CanvasSpec dimensions(PavilionStyle p){
    if(p==TradeStall)return {2.86,2.48,2.12,.72,true,false};
    if(p==DayCanopy)return {4.66,4.07,2.23,1.15,true,false};
    return {8.23,11.69,2.57,1.69,false,true};
}
inline void knot(Shape& m,V centre,V d,double r,Colour colour,int lod){
    if(lod)m.beam(centre-d*.010,centre+d*.018,r,r*.94,colour,lod>1?7:5,true);
}

template<class Ground>
inline void canopy(Shape& a,PavilionStyle plan,uint32_t seed,double seconds,double wind,int lod,Ground floorAdjust){
    const auto d=dimensions(plan);
    const double w=d.width*.5,v=d.length*.5,z=d.eave,h=d.rise,overhang=plan==TradeStall?.099:.169;
    const double compression=plan==DayCanopy?.14:plan==TradeStall?.47:.74;
    const auto fabric=canopyColours[seed%std::size(canopyColours)];
    const bool stripes=d.stripes&&seed%5u!=1u;
    const Colour rope{150,129,102},fixture=tone(casing,1.12),base=tone(canvas,1.015);
    const int panels=lod>1?(plan==ShowMarquee?10:8):lod?6:3;
    const double gust=std::clamp(wind*.103,.11,1.);
    auto roof=[&](double side,double across,double along){
        const double x=side*(w+overhang)*(1.-across),y=along*(v+overhang)*tween(across,1.,compression);
        const double billow=std::sin(pi*along)*std::sin(across*pi)*
                            (.029+.049*gust*std::sin(seconds*1.8+side*.9+along*3.2));
        const double seam=.029*std::cos(along*panels*pi)*std::sin(across*pi);
        return V{x,y,z+h*across+billow+seam};
    };
    for(double side:{-1.,1.}){
        for(int i=0;i<panels;++i){
            const double l=double(i)*2./panels-1.,r=double(i+1)*2./panels-1.;
            const auto paint=(stripes&&i%2==0)?fabric:plan==TradeStall&&!stripes?tone(fabric,1.18):base;
            const auto pigment=tone(paint,.91+unit(seed+uint32_t(i)*811u)*.16);
            const int steps=lod>1?4:lod?3:2;
            for(int j=0;j<steps;++j){
                const double p=double(j)/steps,q=double(j+1)/steps;
                const V a0=roof(side,p,l),b=roof(side,p,r),c=roof(side,q,r),d0=roof(side,q,l);
                a.face(a0,b,c,d0,pigment,{side,0.,1.});
                if(lod>1)a.beam(a0+vertical*.006,d0+vertical*.006,.008,.006,tone(paint,.90),4);
            }
            const V p=roof(side,0.,l),q=roof(side,0.,r);
            const V lower{0,0,-.173-.051*gust};
            a.face(p,q,q+lower,p+lower*.91,tone(pigment,.87),{side,0,0});
            if(lod){
                const V u{0,0,-z+.121};
                a.beam(p+lower,q+lower,.013,.013,tone(paint,.82),5);
                if(d.closed){
                    const V h0=p+u+V{-side*overhang,0,0},h1=q+u+V{-side*overhang,0,0};
                    const V r0=p+V{-side*(overhang+.019),0,-.094},s0=q+V{-side*(overhang+.015),0,-.098};
                    const double t=unit(seed+uint32_t(i)*197u);
                    if(i>1&&i<panels-1&&i%4<2){
                        const V A=h0+(r0-h0)*.33,B=h1+(s0-h1)*.33;
                        const V C=h1+(s0-h1)*.82,D=h0+(r0-h0)*.82;
                        a.face(h0,h1,B,A,tone(base,.88+.071*t),{side,0,0});
                        a.face(D,C,s0,r0,tone(base,.90+.060*t),{side,0,0});
                        a.face(A,B,C,D,{129,146,145},{side,0,0});
                        a.beam(A+(B-A)*.51,D+(C-D)*.51,.011,.011,base,4);
                        a.beam(A+(D-A)*.50,B+(C-B)*.50,.011,.011,base,4);
                    }else a.face(h0,h1,s0,r0,tone(base,.88+.084*t),{side,0,0});
                }
            }
        }
    }
    for(double end:{-1.,1.}){
        for(int i=0;i<panels;++i){
            const double p=double(i)/panels,q=double(i+1)/panels;
            const double x0=w*(p*2.-1.),x1=w*(q*2.-1.);
            const auto high=[&](double x){
                const double u=1.-std::abs(x)/w;
                return V{x,end*tween(u,v+overhang,(v+overhang)*compression),z+h*u};
            };
            const auto lo=[&](double x,double drop){return V{x,end*(v+overhang),z-drop};};
            const Colour dye=(stripes&&i%2==0)?fabric:base;
            a.face(lo(x0,.023),lo(x1,.023),high(x1),high(x0),tone(dye,1.015),{0,end,1});
            a.face(lo(x0,.194),lo(x1,.194),lo(x1,.023),lo(x0,.023),tone(dye,.91),{0,end,0});
            if(d.closed&&i!=panels/2&&i!=panels/2-1)
                a.face(lo(x0,z-.078),lo(x1,z-.078),lo(x1,.16),lo(x0,.16),
                       tone(canvas,.88+.11*unit(seed+uint32_t(i)*271u)),{0,end,0});
        }
        if(lod)a.beam({-w,end*v,z-.078},{w,end*v,z-.078},.028,.028,fixture,5);
    }
    for(double side:{-1.,1.}){
        a.beam({side*w,-v,z-.079},{side*w,v,z-.079},.027,.027,fixture,lod>1?6:4);
        const int posts=plan==ShowMarquee?4:2;
        for(int i=0;i<posts;++i){
            const V p{side*w,v*((i*2./(posts-1.))-1.),.008};
            const double adjust=std::clamp(floorAdjust(a.at(p)),-.45,.45);
            const V bottom=p+vertical*adjust,top=p+vertical*(z-.055);
            a.beam(bottom,top,.036,.032,fixture,lod>1?7:5,true);
            if(lod){
                knot(a,top,{0,0,1},.044,tone(fixture,.80),lod);
                if(plan!=TradeStall){
                    const V anchor=p+V{side*(plan==ShowMarquee?1.03:.66),p.y/v*.30,.041};
                    const V g=anchor+vertical*std::clamp(floorAdjust(a.at(anchor)),-.51,.51);
                    a.beam(top,g,.012,.011,rope,lod>1?5:3);
                    a.beam(g-vertical*.078,g+V{side*.014,0,.073},.021,.017,casing,6,true);
                }
            }
        }
    }
}
inline void picnicTable(Shape& a,double n,Colour wood,int lod){
    const double half=.79*n,w=.376*n,h=.743*n;
    for(int i=0;i<5;++i){
        const auto f=(i+.5)/5.;
        const V p{-w+f*w*2.,-half,h};
        a.box(p+V{-w*.19,0,-.045},p+V{w*.19,2.*half,.018},tone(wood,.89+.055*(i%3)),false);
    }
    for(double end:{-1.,1.}){
        const double y=half*.68*end;
        for(double sign:{-1.,1.}){
            a.beam({sign*w*.74,y,h-.042},{sign*w*1.69,y,.011},.052,.039,wood,5);
            a.box({sign*.64*n-.135,y-.04,.44},{sign*.64*n+.135,y+.06,.51},tone(wood,.80),false);
        }
        a.box({-w*1.81,y-.036,.388},{w*1.81,y+.036,.461},tone(wood,.74),false);
    }
    for(double side:{-1.,1.}){
        const double x=side*.64*n;
        a.box({x-.131,-half,.445},{x+.131,half,.491},tone(wood,.97),false);
        if(lod>1)for(double y:{-.49,.49})
            a.beam({x,y,.489},{x,y,.499},.017,.017,casing,6,true);
    }
}
inline void salesTable(Shape& a,uint32_t seed,double width,double length,int lod,bool food,bool fabric){
    const double deck=.817;
    const Colour wood=tone(timber,.91+.22*unit(seed+31u));
    if(fabric)
        a.box({-width,-length,.522},{width,length,deck},tone(canopyColours[(seed+27u)%std::size(canopyColours)],1.16),false);
    else a.box({-width,-length,deck-.065},{width,length,deck},wood,false);
    for(double x:{-.82,.82})for(double end:{-.77,.77}){
        const V p{x*width,end*length,.015};
        a.beam(p,p+vertical*(deck-.07),.039,.036,wood,lod?6:4);
    }
    if(lod){
        const int racks=lod>1?5:3;
        for(int i=0;i<racks;++i){
            const uint32_t k=seed+uint32_t(i)*191u;
            const double x=width*((i+.5)*2./racks-1.);
            if(food&&i%3!=0){
                const Colour bowls[]={ {167,129,76},{159,96,67},{176,169,121},{145,137,97} };
                const auto c=bowls[k%std::size(bowls)];
                const V p{x,(unit(k+213u)-.50)*length,deck};
                a.beam(p,p+vertical*.083,.068,.119,{174,146,111},lod>1?9:6,true);
                a.beam(p+vertical*.085,p+vertical*.116,.100,.082,c,lod>1?8:6,true);
                if(lod>1)for(int j=0;j<5;++j){
                    const auto x0=(unit(k+uint32_t(j)*313u)-.5)*.13;
                    const V q=p+V{x0,(unit(k+uint32_t(j)*797u)-.5)*.134,.103};
                    a.beam(q,q+vertical*.042,.034,.029,tone(c,.88+.22*unit(k+uint32_t(j)*1027u)),6,true);
                }
            }else{
                const V p{x-width*.119,-length*.49,deck+.013};
                a.box(p,p+V{width*.237,length*.71,.118+.134*unit(k)},tone(wood,1.07),false);
                if(lod>1)a.box(p+V{.06,length*.711,.077},p+V{width*.188,length*.718,.104},
                              {214,206,179},false);
            }
        }
    }
}
} // namespace activity::places::fair
