#pragma once
#include "VehicleKit.hpp"
// Smooth sections shared by the smaller, open vehicles. The frame and
// rotating parts are ordinary triangles, ready for the existing fleet cache.
namespace groundfleet {
struct SculptedForm:Form {
    using Form::Form;
    int quality(int far,int small,int medium,int close)const{
        return lod>=3?close:lod==2?medium:lod==1?small:far;
    }
    struct Point{V p,n;};
    static P floats(V p){return {float(p.x),float(p.y),float(p.z)};}
    void smooth(Point a,Point b,Point c,Point d,P col,float material){
        if(col.x>=0)col={col.x/255.f,col.y/255.f,col.z/255.f};
        auto vertex=[&](Point q){parts.push_back({floats(q.p),floats(q.n),col,material});};
        auto face=[&](Point p,Point q,Point r){
            V normal=(q.p-p.p).cross(r.p-p.p);
            if(normal.dot(normal)<1.e-18)return;
            if(normal.dot(p.n+q.n+r.n)<0.)std::swap(q,r);
            vertex(p);vertex(q);vertex(r);
        };
        face(a,b,c);face(a,c,d);
    }
    // Shape around an axis with an elliptical cross section. Angles are
    // supplied as fractions of a full turn, including partial caps and bands.
    template<class Surface>
    void surface(Surface point,int columns,int rows,P shade,float k){
        if(rows<=0||columns<=0)return;
        std::array<Point,49> previous,current;
        if(columns>=int(previous.size()))throw std::length_error("section resolution");
        for(int j=0;j<=rows;j++){
            for(int i=0;i<=columns;++i){
                current[i]=point(double(i)/columns,double(j)/rows);
                if(i&&j)smooth(previous[i-1],previous[i],current[i],current[i-1],shade,k);
            }
            std::swap(previous,current);
        }
    }
    void dome(V p,V dims,P c,float k,int n,int rings,double lean=0.,double lo=-.5,double hi=.5,
              double start=0.,double end=1.){
        double co=std::cos(lean),si=std::sin(lean);
        auto turn=[&](V q){return V{q.x*co+q.z*si,q.y,-q.x*si+q.z*co};};
        auto point=[&](double u,double t){
            double a=M_PI*2.*(start+u*(end-start)),v=M_PI*(lo+t*(hi-lo));
            V r{std::cos(a)*std::cos(v),std::sin(a)*std::cos(v),std::sin(v)};
            V q=turn({r.x*dims.x,r.y*dims.y,r.z*dims.z});
            V normal=turn({r.x/dims.x,r.y/dims.y,r.z/dims.z}).unit();
            return Point{p+q,normal};
        };
        surface(point,n,rings,c,k);
    }
    void pod(V p,V dims,P c,float k=paint,double lean=0.){
        dome(p,dims,c,k,quality(4,5,7,10),quality(2,3,4,5),lean);
    }
    void taper(V a,V b,double r0,double r1,P c,float mat,int n,bool caps=false,double ratio=1.){
        V t=b-a;
        double distance=t.length();
        if(distance<1.e-8)return;
        t=t.unit();
        V x=t.cross(std::abs(t.y)<.95?V{0,1,0}:V{1,0,0}).unit(),y=t.cross(x);
        auto point=[&](double u,double v){
            double angle=2.*M_PI*u;
            double k=r0+(r1-r0)*v;
            V px=x*std::cos(angle),py=y*std::sin(angle);
            return Point{a+(b-a)*v+(px+py*ratio)*k,
                    (px+py*(1./ratio)+t*((r0-r1)/distance)).unit()};
        };
        surface(point,n,1,c,mat);
        if(caps){
            for(int i=1;i<n-1;i++){
                double k=double(i)/n,l=double(i+1)/n;
                tri(point(0,0).p,point(l,0).p,point(k,0).p,c,mat);
                tri(point(0,1).p,point(k,1).p,point(l,1).p,c,mat);
            }
        }
    }
    struct Section {double x,z,half,height;};
    // Smooth along the upper and lower silhouettes, with a crown that
    // can be flattened towards the edge of a pressed metal tank.
    void mould(std::initializer_list<Section> stations,P c,float mat,int n,double y=0.,double edge=1.){
        const int count=int(stations.size());
        auto v=stations.begin();
        auto at=[&](int j,double a){
            auto s=v[j];
            auto f=[&](double k){return std::copysign(std::pow(std::abs(k),edge),k);};
            return V{s.x,y+s.half*f(std::cos(a)),s.z+s.height*f(std::sin(a))};
        };
        auto skin=[&](double u,double t){
            int j=std::clamp(int(std::round(t*(count-1))),0,count-1);
            double theta=u*2*M_PI;
            V tangent=at(j,theta+.05)-at(j,theta-.05);
            V along=at(std::min(count-1,j+1),theta)-at(std::max(0,j-1),theta);
            V nn=tangent.cross(along);
            if(nn.dot(nn)<1.e-17)nn={j?-1.:1.,0.,0.};
            if(v[count-1].x<v[0].x)nn=nn*(-1.);
            return Point{at(j,theta),nn.unit()};
        };
        surface(skin,n,count-1,c,mat);
        for(int j:{0,count-1}){
            if(v[j].half*v[j].height<.000012)continue;
            for(int i=1;i<n-1;i++){
                V a=at(j,0),b=at(j,(2.*M_PI*i)/n),d=at(j,(2.*M_PI*(i+1))/n);
                if(!j)std::swap(b,d);
                tri(a,b,d,c,mat);
            }
        }
    }
};
} // namespace groundfleet
