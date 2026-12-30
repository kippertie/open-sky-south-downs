#pragma once
#include "WaterCrew.hpp"

namespace activity::water::craft {

constexpr double tau=6.283185307179586;
constexpr Vec3 cedar{173,119,75}, mahogany{104,62,45}, cream{230,216,179}, canvas{191,177,140},
               zinc{145,151,146}, charred{43,44,39}, brass{190,145,81}, sailTan{153,78,55},
               signalRed{188,53,45}, nonslip{109,119,113}, rope{192,174,126}, portRed{230,55,47},
               starboardGreen{68,189,122};

template<size_t N>
void sheerBead(Vessel& m,const Station (&rows)[N],double span,double width,double z,
               double y,double radius,Vec3 colour){
    if(!m.fine||m.range>660.*m.farDetail)return;
    for(double side:{-1.,1.})for(size_t i=1;i<N;++i){
        const auto a=rows[i-1],b=rows[i];
        m.spar({a.x*span,y+side*a.wide*width,z+a.sheer},
              {b.x*span,y+side*b.wide*width,z+b.sheer},radius,colour,5);
    }
}

// Follow the hull's sheer, including the high foredeck. A toe rail
// cannot be a straight strip through the curved sides of a bow.
template<size_t N>
void caprail(Vessel& m,const Station (&rows)[N],double deck,double rise,Vec3 outside,Vec3 inside,double width=1.){
    if(!m.near(1030.))return;
    for(double side:{-1.,1.}){
        Axis prev{},old{};
        for(size_t i=0;i<N;++i){
            Axis p{rows[i].x*m.length,side*rows[i].wide*m.beam*width,deck+rows[i].sheer};
            Axis q=p+Axis{0.,0.,rise},r=q;r.y*=.951;
            Axis low=p;low.z-=.039;
            if(i){
                m.quad(prev,low,q,old,outside);
                if(m.close(523.)){
                    Axis rail=old;rail.y*=.951;
                    m.quad(rail,old,q,r,inside);
                    m.spar(old,q,.018,inside,5);
                }
            }
            if(m.close(235.)&&i&&i+1<N)m.spar(r,p+Axis{0,-side*.082,0},.029,inside);
            prev=low;old=q;
        }
    }
}

inline void wheelhouseDetails(Vessel& m,double a,double b,double width,double D,double roof,Vec3 paint){
    if(!m.close(549.))return;
    double z=roof+.074;
    for(double s:{-1.,1.}){
        m.traveller(a+.145,b-.24,width*.811*s,z+.012,.022,zinc);
        m.vent(a+.391,width*s*.48,z,.122);
        if(m.close(208.)){
            Axis lo{a-.012,s*.644*width,D+.144};
            m.spar(lo,lo+Axis{0,0,.875},.021,steel,5);
            m.spar(lo+Axis{0,0,.875},lo+Axis{.095,0,.875},.018,steel,5);
        }
    }
    if(m.close(233.)){
        m.box(a-.052,a+.089,.322,D+.052,D+1.84,blend(paint,navy,.303f),steel,0,.019);
        m.box(a-.089,a-.038,.271,D+.091,D+1.762,paint,steel);
        m.box(a-.102,a-.079,.219,D+.986,D+1.629,glass,steel);
        m.spar({a-.115,.273,D+.836},{a-.115,.086,D+.836},.024,steel,5);
        m.box(a-.143,a+.012,.42,D+.044,D+.113,zinc,nonslip);
    }
    m.hatch(b-.776,0,z+.013,.211,.207);
}

inline void tube(Vessel& m,Axis a,Axis b,double r0,double r1,Vec3 col,int sides=6){
    m.taper(a,b,r0,r1,col,sides);
}

inline void bench(Vessel& m,double x,double y,double span,double seat,Vec3 upholstery){
    m.box(x-.173,x+.153,span*.5,seat-.075,seat+.025,mahogany,upholstery,y,.034);
    m.box(x-.185,x-.129,span*.5,seat+.021,seat+.414,upholstery,blend(upholstery,ivory,.13f),y,.021);
}

inline void fenders(Vessel& m,double x,double spread,double deck,double radius=0.105){
    if(!m.fine||m.range>380.*m.farDetail)return;
    for(double dir:{-1.,1.}){
        double y=spread*dir;
        m.spar({x,y*.95,deck+.013},{x+.015,y,deck-.167},.012,rope,5);
        m.orb({x+.015,y,deck-.252},{radius,radius*.76,radius*1.72},rubber,7);
    }
}

inline void pairLights(Vessel& m,double x,double y,double z,double scale){
    if(!m.close(740.))return;
    for(double side:{-1.,1.}){
        m.box(x-scale,x+scale,.194*y,z-.82*scale,z-.336*scale,navy,steel,.834*side*y,.008);
        m.spar({x,side*y*.77,z-.12},{x,side*y,z-.41*scale},.014,steel);
    }
    m.navigationLight({x,y,z},scale,portRed);
    m.navigationLight({x,-y,z},scale,starboardGreen);
}

inline void winch(Vessel& m,double x,double y,double z,double width,Vec3 paint){
    m.box(x-.35*width,x+.32*width,width*.50,z,z+.13*width,zinc,steel,y,width*.08);
    Axis l{x,y-.39*width,z+.40*width},r{x,y+.39*width,z+.40*width};
    m.spar(l,r,width*.213,rope,9);
    m.spar(l-Axis{0,width*.05,0},l,width*.297,paint,9);
    m.spar(r,r+Axis{0,width*.048,0},width*.297,paint,9);
    for(double v:{-1.,1.})
        m.spar({x,y+v*.417*width,z+.091*width},{x,y+v*.417*width,z+.40*width},width*.081,zinc,6);
}

inline void radar(Vessel& m,Axis at,double width,double salt){
    if(!m.fine||m.range>960.*m.farDetail)return;
    double heading=cycle(1.76*m.time+salt,tau);
    Axis v{std::cos(heading)*width,std::sin(heading)*width,0.};
    m.spar(at-v,at+v,std::max(.037,width*.073),cream,5);
    m.orb(at,{width*.209,width*.209,width*.146},ivory,8);
}

} // namespace activity::water::craft
