#pragma once
#include "Mesh.hpp"
#include "XCStructures.hpp"

namespace xc::structures {
// The rendering and contact passes use the same authored points. Thin
// members become camera-facing filaments on screen and capsules in flight.
constexpr Vec3 steel{150,155,154},iron{98,106,107},wood{115,97,76},pale{217,219,215};
constexpr Axis up{0,0,1};
inline Axis direction(const Site& s){return {std::cos(s.angle),std::sin(s.angle),0.};}
inline Axis across(Axis u){return {-u.y,u.x,0.};}
inline double phaseHeight(const Site& s,int row){
    if(row<0)return s.kind==Tower?std::min(9.,s.h*.47):s.h*.918;
    if(row==3)return s.h;
    return s.h*(.62+.143*row)-std::min(1.12,.04*s.h);
}
inline double width(const Site& s,int row){
    if(row<0)return 1.16;
    if(row==3)return 0;
    return std::clamp(s.h*.143,2.4,7.8)*(row==1?1.23:1.);
}
inline double base(const Land& land,const Site& s){return land.height(s.x,s.y);}

template<class Sink>
inline void post(const Land& land,const Site& s,double z,Sink& out){
    const double H=s.h;
    Axis c{s.x,s.y,z},u=direction(s),v=across(u);
    auto at=[&](double x,double y,double h){return c+u*x+v*y+up*h;};
    auto band=[&](double a,double b,double r,double t,Vec3 col){
        if(a<0.&&r>1.){
            for(int i=0;i<8;++i){
                double theta=i*.7853981633974483;
                a=std::min(a,land.height(c.x+r*std::cos(theta),c.y+r*std::sin(theta))-z-.25);
            }
        }
        out.column(c+up*a,c+up*b,r,t,col);
    };
    if(s.kind==Tower||s.kind==Lattice){
        // A square tapered steel truss, with paired braces near the foot.
        int tiers=s.kind==Tower?8:std::clamp(int(H/6.),5,20);
        double foot=s.kind==Tower?std::clamp(.111*H,1.8,7.):std::clamp(.055*H,1.05,5.);
        Axis footing[4];
        for(int i=0;i<4;++i){
            auto p=at(i&2?foot:-foot,(i+1)&2?foot:-foot,-.32);
            p.z=std::min(p.z,land.height(p.x,p.y)-.25);
            footing[i]=p;
        }
        auto node=[&](int i,int k){
            if(!k)return footing[i&3];
            double f=double(k)/tiers;
            double r=foot*(.13+.87*(1.-f)*(1.-f));
            return at(i&2?r:-r,(i+1)&2?r:-r,H*f);
        };
        for(int k=0;k<tiers;++k)for(int i=0;i<4;++i){
            auto a=node(i,k),b=node(i+1,k),p=node(i,k+1),q=node(i+1,k+1);
            out.line(a,p,.119-.047*k/tiers,steel);
            out.line(a,b,.062,iron);out.line(a,q,.054,steel);
            if(k<tiers/2)out.line(b,p,.054,steel);
            if(k+1==tiers)out.line(p,q,.058,steel);
        }
        if(s.kind==Tower){
            for(int row=0;row<3;++row){
                double y=width(s,row),h=phaseHeight(s,row),bar=h+std::min(1.12,.04*H);
                out.line(at(0,-y,bar),at(0,y,bar),.159,steel);
                for(double sign:{-1.,1.}){
                    auto tip=at(0,sign*y,bar);
                    out.line(at(0,0,bar+.068*H),tip,.126,steel);
                    out.line(tip,at(0,sign*y,h),.114,{72,79,80});
                }
            }
        }
    }
    if(s.kind==Pole)out.line(c-up*.5,c+up*H,.14,wood);
    if(s.kind==Pole||(s.kind==Tower&&(s.flags&LowArm))){
        double h=phaseHeight(s,-1);
        out.line(at(0,-1.28,h-.14),at(0,1.28,h-.14),.093,wood);
        for(double sign:{-1.,1.})out.line(at(0,sign*1.16,h-.14),at(0,sign*1.16,h),.071,pale);
        out.line(at(0,0,h-.14),at(0,0,h+.35),.076,iron);
    }
    if(s.kind==Mast||s.kind==Lattice){
        if(s.kind==Mast)band(-.45,H,.214,.108,steel);
        out.line(c+up*(H-1),c+up*(H+1.25),.085,steel);
        int count=s.kind==Lattice?3:1;
        for(int k=0;k<count;++k){
            double level=H-std::min(H*.15,1.65)-k*std::min(3.3,H*.21);
            for(int j=0;j<3;++j){
                auto p=c+up*level;
                double theta=s.angle+j*2.0943951;
                double r=s.kind==Mast?.86:1.5;
                auto end=p+Axis{r*std::cos(theta),r*std::sin(theta),0};
                out.line(p,end,.075,steel);
                out.line(end-up*.87,end+up*1.03,.182,{203,203,191});
            }
        }
    }
    if(s.kind==Chimney){
        double r=std::clamp(.042*H,.32,3.6);
        Vec3 brick=H>27?Vec3{166,151,137}:Vec3{147,100,78};
        band(-.48,.95*H,r*1.28,r,brick);
        band(.95*H,H,r*1.14,r*1.14,{94,90,82});
        if(H>45.)for(int i=0;i<3;++i){
            double h=H*(.63+.1*i);
            band(h,h+.047*H,r*1.17,r*1.16,{182,90,67});
        }
    }
    if(s.kind==Tank||s.kind==Lookout){
        double r=std::clamp(H*(s.kind==Tank?.264:.156),1.6,9.2);
        Vec3 buff=s.kind==Tank?Vec3{189,180,157}:Vec3{148,117,93};
        band(-.54,.66*H,.54*r,.52*r,buff);
        band(.66*H,.76*H,.52*r,r,buff);
        band(.76*H,.94*H,r,r,s.kind==Tank?buff:Vec3{84,95,95});
        band(.94*H,H,r*1.04,.23*r,{111,117,108});
    }
    if(s.kind==Light){
        out.line(c-up*.44,c+up*H,.152,steel);
        for(double b:{H,H-.52}){
            out.line(at(0,-1.,b),at(0,1.,b),.145,iron);
            for(double side:{-.72,0.,.72})out.line(at(.16,side-.23,b),at(.16,side+.23,b),.219,pale);
        }
    }
    if(s.kind==Wind){
        double r=s.rotor,zHub=H-r;
        band(-.52,zHub,.026*H,.012*H,pale);
        const auto hub=at(.028*H,0,zHub);
        out.line(at(-.032*H,0,zHub),hub,std::min(.94,.014*H),{213,216,213});
        out.line(hub,hub+u*(.013*H),std::min(.81,.011*H),iron);
        // Static blade phases vary by unit, with a wider chord near the root.
        for(int i=0;i<3;++i){
            double a=s.seed*(6.283185307/65536.)+2.094395102*i;
            Axis radial=v*std::sin(a)+up*std::cos(a),chord=across(u)*std::cos(a)-up*std::sin(a);
            auto shoulder=hub+radial*(.24*r),tip=hub+radial*r;
            out.blade(hub,shoulder,chord,.022*r,.046*r,pale);
            out.blade(shoulder,tip,chord,.046*r,.006*r,{231,232,228});
        }
    }
}

template<class Sink>
inline void cables(const Land& land,const Site& a,const Site& b,bool high,Sink& out){
    Axis start{a.x,a.y,base(land,a)},end{b.x,b.y,base(land,b)};
    auto delta=end-start;
    double length=std::hypot(delta.x,delta.y);
    int count=std::clamp(int(std::ceil(length/(high?29.:24.))),4,22);
    Axis crossA=across(direction(a)),crossB=across(direction(b)),left=across(delta);
    if(left.dot(crossA)<0.)crossA=crossA*(-1.);
    if(left.dot(crossB)<0.)crossB=crossB*(-1.);
    double sag=std::min(high?8.:1.46,length*.0175);
    int bottom=high?0:-1;
    // Avoid dropping a span into a hillside when pole heights are inferred.
    double za=start.z+phaseHeight(a,bottom),zb=end.z+phaseHeight(b,bottom);
    int checks=std::max(count,int(std::ceil(length/5.)));
    for(int j=1;j<checks;++j){
        double t=double(j)/checks;auto p=start+delta*t;
        auto arm=crossA*((1.-t)*width(a,bottom))+crossB*(t*width(b,bottom));
        double z=std::max({land.height(p.x,p.y),
                           land.height(p.x-arm.x,p.y-arm.y),
                           land.height(p.x+arm.x,p.y+arm.y)});
        double limit=(za+(zb-za)*t-z-2.2)/(4.*t*(1.-t));
        if(limit<0.)return;
        sag=std::min(sag,limit);
    }
    auto curve=[&](int row,double side){
        double lift=(!high&&!side)?.35:0.;
        Axis prev=start+crossA*(side*width(a,row))+up*(phaseHeight(a,row)+lift);
        auto origin=prev;
        auto last=end+crossB*(side*width(b,row))+up*(phaseHeight(b,row)+lift);
        for(int j=1;j<=count;++j){
            double t=double(j)/count;
            auto p=origin+(last-origin)*t-up*(4.*t*(1.-t)*sag);
            out.line(prev,p,high?.042:.024,{113,119,119});
            prev=p;
        }
    };
    if(high){
        for(int k=0;k<3;++k)for(double side:{-1.,1.})curve(k,side);
        curve(3,0);
    }else for(double side:{-1.,0.,1.})curve(-1,side);
}
} // namespace xc::structures
