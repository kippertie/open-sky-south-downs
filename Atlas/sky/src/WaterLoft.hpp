#pragma once
#include "RidgeColour.hpp"
#include <array>

namespace activity::water::craft {

struct Station {double x,wide,sheer;};
struct Shell {
    double length,beam,port,deck,draft;
    Vec3 paint,stripe,top,inside;
    double water=.86;
    bool open=false,polished=false;
    double band=0.;
};

// Keep the measured stations at every distance. Fair the port and
// starboard sides separately from the flat transom and from the deck.
template<typename Boat,size_t N>
void shell(Boat& m,const Station (&line)[N],const Shell& s){
    bool fair=m.close(102.),fine=m.close(244.);
    bool stripe=m.near(s.length>18.?1560.:s.beam>2.?730.:354.);
    bool open=s.open&&m.near(681.);
    std::array<Station,2*N> rows;
    int count=0;
    for(int i=0;i<int(N);++i){
        rows[count++]=line[i];
        if(!fair||i+1==int(N))continue;
        auto a=line[std::max(0,i-1)],b=line[i],c=line[i+1],d=line[std::min(int(N)-1,i+2)];
        double t0=(c.x-b.x)/(c.x-a.x),t1=(c.x-b.x)/(d.x-b.x);
        auto midpoint=[&](double p,double q,double r,double t){
            double e=.125*(t0*(r-p)-t1*(t-q));
            return std::clamp(.5*(q+r)+e,std::min(q,r),std::max(q,r));
        };
        rows[count++]={(b.x+c.x)*.5,midpoint(a.wide,b.wide,c.wide,d.wide),
                       midpoint(a.sheer,b.sheer,c.sheer,d.sheer)};
    }
    double floor=std::max(.067,s.deck*.22);
    auto at=[&](int i,int layer,int side){
        auto row=rows[i];
        double x=row.x*s.length,w=row.wide*s.beam,top=s.deck+row.sheer;
        double band=std::min(top*.46,s.band>0.?s.band:s.deck*.205);
        double rim=std::min({.049,.07*s.beam,w*.36});
        auto p=[&](double y,double z){return Axis{x,s.port+side*y,z};};
        switch(layer){
            case 0:return p(w*(stripe?.52:s.water),-s.draft);
            case 1:return p(w*s.water,.009);
            case 2:return p(w*(s.water+(1.-s.water)*.365),band);
            case 3:return p(w,top);
            case 4:return p(w-rim,top-.012);
            default:return p((w-rim)*.77,floor);
        }
    };
    int levels[6]={0,1,2,3,4,5};
    int first=0;
    if(!stripe){levels[2]=0;first=2;}
    else if(!fine){levels[1]=0;first=1;}
    int end=open?5:3;
    Vec3 dark{40,41,38},inside=ridge::scaled(s.inside,.91f);
    Vec3 below=ridge::scaled(s.paint,.271f);
    below={below.x+dark.x*.62f,below.y+dark.y*.62f,below.z+dark.z*.62f};
    Vec3 pigments[]={below,below,s.stripe,s.paint,s.top,inside};
    for(int side:{-1,1}){
        for(int k=first+1;k<=end;++k){
            int lo=levels[k-1],hi=levels[k];
            Vec3 paint=pigments[hi];
            float finish=hi==3&&s.polished?1.05078125f:1.f;
            auto edge=[&](int i){
                Axis bottom=at(i,lo,side),top=at(i,hi,side);
                Axis tangent=at(std::min(count-1,i+1),hi,side)-at(std::max(i-1,0),hi,side);
                Axis n=m.normal((top-bottom).cross(tangent)*side);
                float ambient=hi==5?.76f:hi==3?.91f:1.f;
                return std::array<Vertex,2>{{m.point(bottom,n,paint,finish,hi==5?1.f:ambient),
                                               m.point(top,n,paint,finish,hi==5?ambient:1.f)}};
            };
            auto prev=edge(0);
            for(int i=1;i<count;++i){
                auto current=edge(i);
                if(side>0)m.patch(prev[0],prev[1],current[1],current[0]);
                else m.patch(prev[0],current[0],current[1],prev[1]);
                prev=current;
            }
        }
    }
    Vec3 deck=s.open?ridge::scaled(s.inside,open?.85f:.89f):s.top;
    for(int i=1;i<count;++i){
        m.quad(at(i-1,end,-1),at(i,end,-1),at(i,end,1),at(i-1,end,1),deck);
    }
    for(int i:{0,count-1}){
        for(int k=first+1;k<=end;++k){
            int lo=levels[k-1],hi=levels[k];
            int sign=i==0?1:-1;
            auto col=hi==3?s.paint:pigments[hi];
            m.quad(at(i,lo,sign),at(i,lo,-sign),at(i,hi,-sign),at(i,hi,sign),col);
        }
    }
}
} // namespace activity::water::craft
