// Independent swept-rectangle check on scheduler output. Cross-road
// comparisons are upper bounds, before the bridge and terrain filters.
#include "Scene.hpp"
#include "ReachBuild.hpp"
#include "CountyTraffic.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
#include <fstream>
#include <map>
#include <set>
#include <iomanip>
#include <algorithm>
using namespace county;
using namespace flow;
struct Traffic {
    uint32_t actor,road;
    int model,lane,kind;
    Axis p,f,l;
    double speed,march;
    double rear,nose,w;
    bool turn;
    double radius(Axis v)const{return .5*(nose+rear)*std::abs(v.dot(f))+w*std::abs(v.dot(l));}
    Axis centre()const{return p+f*((nose-rear)*.5);}
};
struct Totals{
    long count=0,close=0,overlap=0,deep=0;
};
int main(int argc,char** argv){
    if(argc<5)return 1;
    auto net=std::make_unique<Network>();
    if(!net->load(argv[1]))return 2;
    std::ifstream places(argv[2]);
    std::ofstream cases(argv[3]);
    int samples=atoi(argv[4]);
    if(!cases||!places||samples<1)return 3;
    std::cout<<std::fixed<<std::setprecision(3);
    cases<<"site,t,route,second,model,other,actor,next,kind,lane,lane2,speed,speed2,x,y,f,g,ax,ay,angle,side,along,clear,group\n";
    std::string name;
    double e,n;
    long count=0,turns=0;
    std::map<std::string,Totals> totals;
    std::map<std::string,std::pair<long,long>> locations;
    while(places>>name>>e>>n){
        Vec3 eye{float(e-502000),float(n-108000),150.f};
        std::vector<Traffic> cars;
        for(int k=0;k<samples;k++){
            double t=k==0?-5095.:std::round(3557.*((k+5)%17-8)+std::fmod(k*417.351,2749.));
            cars.clear();
            net->actors(eye,t,172,[&](const auto& r,uint32_t id,int j,int,Axis p,Axis f,double limit,double fade,bool,bool,const Actor& actor){
                if(j||r.kind>8||fade<.79||actor.model<1||actor.model>SUV)return;
                double rear=0,front=0,w=0;
                auto m=actor.model;
                if(groundfleet::cars::light(m)){
                    using namespace groundfleet::cars;
                    auto& profile=get(m,choose(m,actor.variant));
                    front=.5*profile.base+profile.front;
                    rear=profile.length-front+(profile.has(Spare)?.165:0.);
                    w=profile.width*.5;
                }else{
                    double h=0.;
                    switch(m){
                        case Motorcycle:h=1.076;w=.389;break;
                        case Semi:h=3.08;w=1.254;break;
                        case Coach:h=6.179;w=1.256;break;
                        case ServiceBus:h=5.661;w=1.256;break;
                        case DoubleDecker:h=5.463;w=1.256;break;
                        case Rigid:h=4.628;w=1.249;break;
                        case Pump:h=4.061;w=1.21;break;
                        case Ambulance:h=3.367;w=1.09;break;
                        case Delivery:h=3.665;w=1.111;break;
                        default:return;
                    }
                    rear=front=h;
                }
                ++count;
                ++locations[name].first;
                cars.push_back({id,r.key,int(m),actor.lane,r.kind,p,f,{-f.y,f.x,0},actor.speed,actor.progress,rear,front,w,false});
                if(m==Semi){
                    Axis g=actor.trailer;
                    ++turns;
                    cars.push_back({id,r.key,int(m),actor.lane,r.kind,p-f*1.81,g,{-g.y,g.x,0},
                        actor.speed,actor.progress,11.715,1.776,1.251,true});
                }
            });
            std::sort(cars.begin(),cars.end(),[](const Traffic& a,const Traffic& b){return a.p.x<b.p.x;});
            for(size_t i=0;i<cars.size();i++){
                auto& a=cars[i];
                for(size_t j=i+1;j<cars.size();j++){
                    auto& b=cars[j];
                    if(b.p.x-a.p.x>25.)break;
                    if(a.actor==b.actor&&a.road==b.road)continue;
                    auto diff=b.centre()-a.centre();
                    if(std::abs(diff.y)>16.8||std::abs(diff.x)>16.8)continue;
                    double angle=b.f.dot(a.f);
                    double clear=-1.e6;
                    for(Axis v:{a.f,b.f,a.l,b.l})clear=std::max(clear,std::abs(diff.dot(v))-a.radius(v)-b.radius(v));
                    if(clear>2.4)continue;
                    bool same=a.road==b.road;
                    auto group=same?(angle<-.6?"opposing":angle<.739?"corner":a.lane==b.lane?"following":"parallel"):
                              (angle<-.8?"other-oncoming":angle<.8?"crossing":"other-merge");
                    auto& result=totals[group];
                    result.count++;result.close+=clear<.399;result.overlap+=clear<-.007;result.deep+=clear<-.20;
                    locations[name].second+=clear<-.04&&same;
                    if(clear<-.007||a.actor==117555867u||b.actor==117555867u){
                        cases<<std::fixed<<std::setprecision(3)<<name<<","<<t<<","<<a.road<<","<<b.road<<","<<label[a.model]<<","
                            <<label[b.model]<<","<<a.actor<<","<<b.actor<<","<<a.kind<<","<<a.lane<<","<<b.lane<<","
                            <<a.speed<<","<<b.speed<<","<<a.p.x<<","<<a.p.y<<","<<a.f.x<<","<<a.f.y<<","<<b.p.x<<","<<b.p.y
                            <<","<<angle<<","<<diff.dot(a.l)<<","<<diff.dot(a.f)<<","<<clear<<","<<group<<"\n";
                    }
                }
            }
        }
    }
    std::cout<<"Candidates "<<count<<" of which articulated "<<turns<<" at "<<locations.size()<<" sites and "<<samples<<" clocks\n";
    std::cout<<"category 2.4m .4m overlap .2m\n";
    for(auto& [p,v]:totals)std::cout<<p<<" "<<v.count<<" "<<v.close<<" "<<v.overlap<<" "<<v.deep<<"\n";
    for(auto& [name,v]:locations)if(v.second>std::max(10L,v.first/100))std::cout<<name<<" "<<v.second<<"/"<<v.first<<"\n";
    return count?0:4;
}
