#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <stdexcept>

namespace ukgeo {
struct Position {double lat,lon;};
#include "XCProjection.hpp"

// WGS84 direct and inverse solutions (Vincenty). Only short, regional
// geodesics are accepted here. AIXM EPSG:4326 is lat,lon and angles are
// signed bearings from north. Decreasing angles really are anticlockwise.
constexpr double radians=M_PI/180.,a=6378137.,f=1./298.257223563,b=a*(1-f);
struct Line {
    Position p;
    double alpha1,su,cu,sa,ca,sigma1,sinAlpha,c2,A,B;
    Line(Position start,double az):p(start),alpha1(az*radians){
        double u=std::atan((1-f)*std::tan(p.lat*radians));
        su=std::sin(u);cu=std::cos(u);sa=std::sin(alpha1);ca=std::cos(alpha1);
        sigma1=std::atan2(su,cu*ca);sinAlpha=cu*sa;c2=1-sinAlpha*sinAlpha;
        double q=c2*(a*a-b*b)/(b*b);
        A=1+q/16384*(4096+q*(-768+q*(320-175*q)));
        B=q/1024*(256+q*(-128+q*(74-47*q)));
    }
    double correction(double s)const{
        double c=std::cos(2*sigma1+s),sn=std::sin(s);
        return B*sn*(c+B*.25*(std::cos(s)*(2*c*c-1)-B/6*c*(4*sn*sn-3)*(4*c*c-3)));
    }
    Position along(double metres)const{
        double t=metres/(b*A),s=t;
        for(int i=0;i<5;++i)s=t+correction(s);
        double cs=std::cos(s),sn=std::sin(s),c=std::cos(2*sigma1+s);
        double tmp=su*sn-cu*cs*ca,C=f/16*c2*(4+f*(4-3*c2));
        double lat=std::atan2(su*cs+cu*sn*ca,(1-f)*std::hypot(sinAlpha,tmp));
        double dl=std::atan2(sn*sa,cu*cs-su*sn*ca)-(1-C)*f*sinAlpha*(s+C*sn*(c+C*cs*(2*c*c-1)));
        return {lat/radians,p.lon+dl/radians};
    }
};

inline void segment(std::vector<Position>& path,Position p,Position q,bool linear){
    double dlat=q.lat-p.lat,dlon=q.lon-p.lon;
    if(std::abs(dlat)+std::abs(dlon)>22)throw std::runtime_error("Unrecognised segment");
    if(linear){
        int n=int(std::ceil(std::hypot(dlat,dlon)*40));
        for(int i=1;i<n;++i)path.push_back({p.lat+i*dlat/n,p.lon+i*dlon/n});
    }else if(std::abs(dlat)+std::abs(dlon)>.08){
        auto reduced=[](double x){return std::atan((1-f)*std::tan(x*radians));};
        double u1=reduced(p.lat),u2=reduced(q.lat),s1=std::sin(u1),s2=std::sin(u2),c1=std::cos(u1),c2=std::cos(u2);
        double L=dlon*radians,l=L,az=0,s=0;
        for(int i=0;i<8;++i){
            double x=c2*std::sin(l),y=c1*s2-s1*c2*std::cos(l);
            double sn=std::hypot(x,y),cs=s1*s2+c1*c2*std::cos(l);
            az=std::atan2(x,y);s=std::atan2(sn,cs);
            double sa=c1*x/sn,k=1-sa*sa,C=f/16*k*(4+f*(4-3*k));
            double m=cs-2*s1*s2/k;
            double next=L+(1-C)*f*sa*(s+C*sn*(m+C*cs*(2*m*m-1)));
            if(std::abs(next-l)<1.e-13)break;
            l=next;
        }
        Line ray(p,az/radians);
        double d=b*ray.A*(s-ray.correction(s));
        if(!(d>0. && d<2000000.))throw std::runtime_error("Invalid geodesic");
        int n=int(std::ceil(d/8000.));
        for(int i=1;i<n;++i)path.push_back(ray.along(i*d/n));
    }
    path.push_back(q);
}

inline void arc(std::vector<Position>& path,Position center,double radius,double start,double end){
    double sweep=end-start;
    if(!(radius>.01 && radius<500000. && std::abs(sweep)>.00000001 && std::abs(sweep)<=360.000001))
        throw std::runtime_error("Invalid arc");
    // Limit sagitta to 1.25 m, including on the largest published arc.
    int n=std::max(1,int(std::ceil(std::abs(sweep)*radians/std::min(.09,std::sqrt(10./radius)))));
    for(int i=0;i<=n;++i)path.push_back(Line(center,start+sweep*i/n).along(radius));
}
} // namespace ukgeo
