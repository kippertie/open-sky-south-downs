#pragma once
#include "Soaring.hpp"
#include "GlideComputer.hpp"
#include <array>
#include <fstream>
#include <vector>
#include <algorithm>

// The shipped table contains only aggregate local cells with support from
// at least three independent flights. It carries no pilot or path identity.
// No modelled sailplane follows a recorded pilot point for point.
namespace neighbours {
using V=Axis;
using fronts::clip;
using fronts::fade;
using fronts::pick;
constexpr double rad=M_PI/180.;
inline V ahead(double h){return {sin(h),cos(h),0.};}
inline V across(V d){return {d.y,-d.x,0.};}
inline double bearing(V p){return atan2(p.x,p.y);}
inline double angle(double a){return std::remainder(a,2.*M_PI);}
inline double flat(V d){return std::hypot(d.x,d.y);}
inline double sq(double x){return x*x;}
inline double ease(double start,double end,double amount){return start+(end-start)*amount;}
inline V towards(V a,V b,double t){return a+(b-a)*t;}
inline double cycle(double time,double length){return time-length*floor(time/length);}
struct Cell {
    double x=0,y=0,direction=0;
    int count=0;
    double height=0,speed=0,grade=0;
    V point()const{return {x,y,0.};}
    V course()const{return {cos(direction),sin(direction),0.};}
};
struct Lane {
    std::vector<V> trace; // z is cumulative horizontal path length
    double height=195.,speed=32.,support=0.,length=0.;
    // Local chord interpolation. Gentle rounding for windward spurs and dips.
    V at(double d)const{
        auto j=std::upper_bound(trace.begin(),trace.end(),d,[](double a,V b){return a<b.z;});
        int i=std::clamp(int(j-trace.begin())-1,0,int(trace.size())-2);
        auto a=trace[i],b=trace[i+1];
        double t=(d-a.z)/(b.z-a.z);
        auto p=towards(a,b,t);
        if(i>0&&i+2<int(trace.size())){
            auto m0=(b-trace[i-1])*((b.z-a.z)/(b.z-trace[i-1].z));
            auto m1=(trace[i+2]-a)*((b.z-a.z)/(trace[i+2].z-a.z));
            p=p+(m0-(b-a))*(t*(1.-t)*(1.-t))+((b-a)-m1)*(t*t*(1.-t));
        }
        return {p.x,p.y,0.};
    }
    V track(double d,double offset)const{
        V p=at(d);
        return p-across((at(d+95.)-at(d-95.)).unit())*offset;
    }
    // Both reversal arcs turn out into the wind. The offset relaxes
    // back to the lift band as the glider straightens and accelerates.
    V patrol(double d,double radius,double left,double right,double bias,double westEntry=820.)const{
        double run=right-left,leg=run+radius*M_PI;
        d=cycle(d,leg*2.);
        bool west=d>=leg;
        double s=d-(west?leg:0.);
        if(s<run){
            double base=west?94.:-43.;
            double x=ease(radius,base,fade(s/1170.));
            return track(west?right-s:left+s,ease(x,-radius,fade(1.-(run-s)/(west?westEntry:820.)))+bias);
        }
        double a=(s-run)/radius;
        return track((west?left:right)+(west?-1.:1.)*radius*sin(a),-radius*cos(a)+bias);
    }
    double lift(const Land& land,Weather w)const{
        w.turbulence=0;w.day=0;w.thermal=0;w.pattern=fronts::Ordinary;
        double sum=0.;
        for(int k=0;k<24;k++){
            auto a=at(length*(k+.5)/24.);
            sum+=w.sample(land,a.x,a.y,land.flowHeight(a.x,a.y)+height,0).ridge;
        }
        return sum/24.;
    }
};
struct Routes {
    std::vector<Cell> turns,passes,cruise;
    std::vector<Lane> lanes;
    // Median tracks are observed *bands*, not a connected line. Reconstruct
    // a flyable centre using the same terrain-flow equation as the pilot.
    // Smooth the candidate line over 450 m so it never snakes from tree to tree.
    Lane section(const Land& land,int lo,int hi)const{
        Lane l;
        Weather w;w.from=0.;w.speed=9.;w.turbulence=0.;
        double weight=0.,sh=0.,sv=0.;
        for(auto c:passes)if(c.x>=lo-800&&c.x<=hi+800){
            weight+=c.count;sh+=c.height*c.count;sv+=c.speed*c.count;
        }
        if(weight<=0)return l;
        l.height=sh/weight;l.speed=sv/weight;l.support=weight;
        std::vector<V> raw;
        for(int x=lo;x<=hi;x+=180){
            double a=0.,b=0.;
            for(auto c:passes){
                double q=x-c.x;
                double k=(1.+std::sqrt(c.count))/(1.+sq(sq(q/1350.)));
                a+=k*(c.y+q*std::tan(c.direction));b+=k;
            }
            double centre=a/b,best=-1.e9,chosen=centre;
            for(int j=-12;j<=12;j++){
                double y=centre+j*45.;
                double h=land.flowHeight(x,y);
                double score=w.sample(land,x,y,h+l.height,0.).ridge-.45*sq(j/11.);
                if(score>best){best=score;chosen=y;}
            }
            raw.push_back({double(x),chosen,0.});
        }
        for(int k=0;k<int(raw.size());k++){
            double sy=0.,sw=0.;
            for(int j=std::max(0,k-7);j<=std::min(int(raw.size())-1,k+7);j++){
                double w=std::exp(-.5*sq((j-k)/2.4));sy+=raw[j].y*w;sw+=w;
            }
            V p{raw[k].x,sy/sw,0.};
            if(k)l.length+=flat(p-l.trace.back());
            p.z=l.length;l.trace.push_back(p);
        }
        return l;
    }
    bool load(std::string root,const Land& land){
        std::ifstream in(root+"/LadderFlow.tsv");
        std::string tag;int n=0;
        if(!(in>>tag>>n)||tag!="SDFLOW1"||n<3||n>8192)return false;
        turns.clear();passes.clear();cruise.clear();lanes.clear();
        for(int i=0;i<n;i++){
            int type;Cell c;
            if(!(in>>type>>c.x>>c.y>>c.direction>>c.count>>c.height>>c.speed>>c.grade)
               ||c.count<3||type<0||type>2||!std::isfinite(c.x+c.y+c.direction+c.height+c.speed+c.grade)
               ||!RangeGrid::inside(c.x,c.y,-150.)||c.height<0.||c.height>3000.||c.speed<4.||c.speed>78.)return false;
            (type==0?turns:type==1?passes:cruise).push_back(c);
        }
        if(turns.empty()||passes.empty()||cruise.empty())return false;
        std::sort(passes.begin(),passes.end(),[](auto a,auto b){return a.x<b.x;});
        // Break at the Arun, Adur and Ouse gaps. Keep reversals clear
        // of the sill at the ends of each of the four observed ridges.
        for(auto r:std::array<std::pair<int,int>,4>{{{-30800,-5950},{-3750,14440},{19100,37100},{44000,49000}}}){
            auto q=section(land,r.first,r.second);
            if(q.length>4000.)lanes.push_back(std::move(q));
        }
        return !lanes.empty();
    }
    // Random draw weighted by observed frequency, clipped to avoid
    // filling a single home field with every glider in the region.
    const Cell& pickCell(const std::vector<Cell>& cells,uint32_t seed,V centre,double radius)const{
        double best=1.e12;
        const Cell* result=&cells.front();
        int i=0;
        for(auto& c:cells){
            V d=c.point()-centre;
            double dd=(d.x*d.x+d.y*d.y)/sq(radius);
            double score=(.000001+pick(seed,i++))*(1.+dd*dd)/std::sqrt(std::min(c.count,42));
            if(score<best){best=score;result=&c;}
        }
        return *result;
    }
};
}
