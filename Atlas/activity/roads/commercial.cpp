// Exercise the same local meshes, axle projections, trailer rotation and
// camera-relative assembly as a moving vehicle on an inclined bridge.
#include "RoadModels.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace groundfleet;
using namespace county::flow;
namespace rv=groundfleet::road;
namespace {
struct Deck{
    Axis course;
    double along,slope;
    double height(const Land&,double x,double y)const{
        return 28.4+along*(x-10324.125)+slope*(y-86191.);
    }
};
struct Bounds{
    double low=20.,high=-20.,front=-100.,back=100.,half=0.;
    double wheel[4][2]={{20.,20.},{20.,20.},{20.,20.},{20.,20.}};
    void take(const rv::Chassis& spec,const Mesh& m){
        for(auto& q:m){
            auto p=q.p;
            low=std::min(low,double(p.z));high=std::max(high,double(p.z));
            front=std::max(front,double(p.x));back=std::min(back,double(p.x));half=std::max(half,std::abs(double(p.y)));
            int i=0;
            for(auto a:spec){
                if(std::abs(p.x-a.x)<.09 && std::abs(std::abs(p.y)-a.face)<.17){
                    auto& t=wheel[i][p.y>=0];
                    t=std::min(t,double(p.z));
                }
                i++;
            }
        }
    }
};
}
int main(){
    static Land terrain;
    Mesh view;
    const Vec3 eye{10312.,86190.,35.};
    const Axis pos{10324.125,86191.,28.4};
    int styles=0,frames=0,contact=0,fail=0;
    double low=1.,lift=-1.,error=0.;
    long long vertices=0,storage=0,spokes=0;
    double worstRunout=0;
    int peak[]={0,0,0,0};
    std::puts("model,style,selection,metres,axles,tyre,far,small,middle,near,low,high");
    for(auto kind:{Rigid,Semi,Delivery,Pump,Ambulance,ServiceBus,Coach,DoubleDecker}){
        const int n=kind==Rigid?rv::rigidStyles:kind==Semi?rv::articStyles:kind==Delivery?3:
                    kind==Pump||kind==Ambulance?1:2;
        int hit[rv::Stocks::maxStyles]={},pick[rv::Stocks::maxStyles]={};
        for(unsigned j=0;j<256;j++){
            auto k=rv::trim(kind,j);
            if(k<0||k>=n)throw std::runtime_error("style out of range");
            hit[k]++;pick[k]=int(j);
        }
        for(int i=0;i<n;i++){
            auto check=[&](bool ok,const char* why){
                if(!ok&&fail++<20)std::fprintf(stderr,"%s %d: %s\n",label[kind],i,why);
            };
            check(hit[i]>0,"unreachable style");styles++;
            const auto cab=rv::dimensions(kind,i),bed=rv::dimensions(kind,i,true);
            Actor actor;actor.model=kind;actor.variant=uint8_t(pick[i]);
            const int bodies=kind==Semi?2:1;
            int sizes[4]={};
            Bounds edge;
            for(int level=0;level<4;level++){
                for(int u=0;u<bodies;u++){
                    const auto& spec=u?bed:cab;
                    const auto& m=u?rv::stock().trailer[i][level]:rv::stock().body[kind][i][level];
                    check(!m.empty()&&m.size()%3==0,"empty mesh");
                    Bounds b;b.take(spec,m);
                    if(!u&&level==3)edge=b;
                    check(b.low>=-.01&&b.low<.01&&b.high>1.82&&b.high<=4.56,"height");
                    check(b.half>1.&&b.half<1.78&&b.front<spec.front+.65&&b.back>spec.back-.66,"bounds");
                    for(int w=0;w<spec.count;w++)for(int s=0;s<2;s++){
                        check(std::abs(b.wheel[w][s])<.015,"missing tread");
                        if(w>0)check(spec.wheel[w-1].x-spec.wheel[w].x>
                            spec.wheel[w-1].r+spec.wheel[w].r+.02,"axles overlap");
                    }
                    sizes[level]+=int(m.size())/3;
                    storage+=long(m.size())*sizeof(Vertex);
                }
                peak[level]=std::max(peak[level],sizes[level]);
                if(level>0)check(sizes[level-1]<sizes[level],"mesh cost inversion");
            }
            for(double turn:{-.51,0.,.38})for(double slope:{-.19,-.058,0.,.063,.185})
            for(double roll:{-.083,0.,.066})for(double direction:{0.,.574,2.985}){
                if(kind!=Semi&&turn!=0.)continue;
                auto dir=V{std::cos(direction),std::sin(direction),0.};
                actor.trailer={std::cos(turn+direction),std::sin(turn+direction),0.};
                Deck d{dir,slope,roll};
                auto carrier=rv::onDeck(cab,terrain,d,pos,dir,36.,1.);
                const auto follow=rv::trailerFrame(carrier,actor.trailer,terrain,d,33.);
                for(int u=0;u<bodies;u++){
                    const auto& spec=u?bed:cab;
                    const auto& axis=u?follow:carrier;
                    check(std::abs(axis.f.dot(axis.l))<1.e-6&&std::abs(axis.f.dot(axis.u))<1.e-6&&
                          axis.u.z>.93&&std::abs(axis.f.cross(axis.l).dot(axis.u)-1.)<1.e-6,"direction");
                    if(u){
                        double gap=(axis.point({0.,0.,1.19})-carrier.point({-1.81,0.,1.19})).length();
                        error=std::max(error,gap);check(gap<1.e-7,"coupling");
                    }
                    for(auto a:spec)for(double sign:{-1.,1.}){
                        auto t=axis.point({a.x,sign*a.centre(),0.});
                        double z=t.z-d.height(terrain,t.x,t.y);
                        low=std::min(low,z);lift=std::max(lift,z);contact++;
                        check(z>=-.028&&z<.014,"wheel fit");
                    }
                }
                actor.progress=frames==0?0.:16357.2+.613*frames;
                actor.speed=std::fmod(.0175*frames,32.);
                int level=0;
                for(double range:{620.,216.,87.,28.}){
                    view.clear();
                    rv::draw(view,terrain,d,pos,dir,actor,24385,874.,range,.97,true,1.,&eye);
                    check(int(view.size())==sizes[level]*3,"pose count");
                    if(level==3){
                        size_t offset=0;
                        for(int u=0;u<bodies;++u){
                            const auto& axis=u?follow:carrier;
                            const auto& spec=u?bed:cab;
                            const auto& hubs=u?rv::stock().bogie[i]:rv::stock().hubs[kind][i];
                            const auto& mesh=u?rv::stock().trailer[i][level]:rv::stock().body[kind][i][level];
                            check(hubs.count==2*spec.count,"rim count");
                            for(int j=0;j<hubs.count;j++){
                                const auto& h=hubs.faces[j];
                                const auto& a=spec.wheel[j/2];
                                check(a.x==h.axle&&a.r==h.radius,"actual axle");
                                check(h.last<=mesh.size()&&h.first<h.last&&h.last-h.first==72,"lug ring");
                                const auto hub=axis.point({a.x,0.,a.r})-V{eye.x,eye.y,eye.z};
                                const double c=std::cos(actor.progress/a.r),s=std::sin(actor.progress/a.r);
                                for(size_t k=h.first;k<h.last;k++){
                                    auto v=view.at(offset+k).p,p=mesh.at(k).p;
                                    auto delta=V{v.x,v.y,v.z}-hub;
                                    double x=p.x-a.x,z=p.z-a.r;
                                    double runout=std::max({std::abs(delta.dot(axis.f)-x*c-z*s),
                                        std::abs(delta.dot(axis.u)+x*s-z*c),std::abs(delta.dot(axis.l)-p.y)});
                                    worstRunout=std::max(runout,worstRunout);
                                    check(runout<.00001,"wheel rotation");
                                    spokes++;
                                }
                            }
                            offset+=mesh.size();
                        }
                    }
                    frames++;vertices+=view.size();level++;
                    for(auto& v:view){
                        double nl=v.n.x*v.n.x+v.n.y*v.n.y+v.n.z*v.n.z;
                        check(std::abs(nl-1.)<.001&&std::abs(v.p.x)<34.&&std::abs(v.p.y)<28.&&std::abs(v.p.z)<16.,"normal/position");
                        // The blue beacon's peak is 280/255, at most 10% above diffuse white.
                        const double blue=emergency(kind)&&v.kind==elements::fadeActor(lens,true,247)?1.10:1.01;
                        check(std::min({v.c.x,v.c.y,v.c.z})>=0.&&std::max(v.c.x,v.c.y)<=1.01&&v.c.z<=blue&&std::isfinite(v.kind),"paint");
                    }
                }
            }
            std::printf("%s,%d,%d,%.3f,%d,%.3f,%d,%d,%d,%d,%.3f,%.3f\n",label[kind],i,hit[i],
                cab.front-(kind==Semi?bed.back-1.81:cab.back),cab.count+(kind==Semi?bed.count:0),
                cab.first().r*2.,sizes[0],sizes[1],sizes[2],sizes[3],edge.low,edge.high);
        }
    }
    std::fprintf(stderr,"styles=%d poses=%d contacts=%d wheel-height=[%.5f,%.5f] coupling=%.9f vertices=%lld\n",
        styles,frames,contact,low,lift,error,vertices);
    std::fprintf(stderr,"wheel-face vertices=%lld maximum runout=%.9f m\n",spokes,worstRunout);
    std::fprintf(stderr,"mesh-bytes=%lld max-triangles=%d/%d/%d/%d failures=%d\n",
        storage,peak[0],peak[1],peak[2],peak[3],fail);
    return fail||styles!=25||peak[0]>360||peak[1]>1050||peak[2]>3400||peak[3]>7200;
}
