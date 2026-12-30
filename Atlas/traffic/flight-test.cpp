#include "NeighbourFlights.hpp"
#include "AirContacts.hpp"
#include <chrono>
#include <cstdio>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <numeric>
using T=std::chrono::steady_clock;
using namespace neighbours;
static double ms(T::time_point a){return std::chrono::duration<double,std::milli>(T::now()-a).count();}
static void check(bool v,const char* msg){if(!v)throw std::runtime_error(msg);}
struct Stats {
    double minAlt=1.e9,avgAlt=0,maxSpeed=0,minGap=1.e9,maxCross=0,climb=0,up=0,turns=0,low=0,water=0;
    int hits=0,visits=0,old=0,exterior=0;
    std::set<int> seen;
    void record(const Land& land,const Neighbour& view,const Neighbour* prev,const Glider* g,double dt){
        auto& a=view.pose;V p=a.p;
        double agl=p.z-land.height(p.x,p.y);
        minAlt=std::min(minAlt,agl);avgAlt+=agl;
        minGap=std::min(minGap,RangeGrid::oldGap(p.x,p.y));
        if(RangeGrid::original(p.x,p.y))++old;
        if(!land.within(p.x,p.y))++exterior;
        seen.insert(xc::index(p.x,p.y));
        check(std::isfinite(a.h+a.pitch+a.bank+p.x+p.y+p.z+view.track+view.groundspeed),"nonfinite aircraft");
        check(std::abs(a.bank)<.87&&std::abs(a.pitch)<.28,"attitude limit");
        if(prev){
            check(view.id==prev->id,"aircraft continuity");
            V d=p-prev->pose.p;
            double speed=d.length()/dt;
            maxSpeed=std::max(maxSpeed,speed);
            if(g&&g->circling){++turns;climb+=d.z/dt;up+=d.z>0.;}
            check(speed<82.,"jump or impossible speed");
        }
        if(g)maxCross=std::max(maxCross,g->region.distance(p));
        if(agl<190.)low++;
        water+=Excursion::water(land,p);
        visits++;
        if(agl<415.){
            auto& towers=land.region->country->towers;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                if(auto cell=towers.page(p.x+dx*600.,p.y+dy*600.)){
                    towers.visit(*cell,[&](const auto& s){
                        if(std::hypot(p.x-s.x,p.y-s.y)>32.+s.rotor)return;
                        if(p.z<land.height(s.x,s.y)+s.h+12.)++hits;
                    },[](auto&,auto&,bool){});
                }
            }
        }
    }
    void report(const char* kind){
        if(!visits)return;
        printf("%s poses %d, tiles %zu, agl min/mean %.2f/%.2f m, peak speed %.1f m/s, lowest gap %.1f m, furthest diversion %.1f km, below 190m %.2f%%, over sea %.2f%%\n",kind,visits,seen.size(),minAlt,avgAlt/visits,maxSpeed,minGap,maxCross/1000.,100*low/visits,100*water/visits);
        printf("  old %d, exterior %d, tower proximity %d, circling %.2f%%, mean turn climb %.2f m/s, positive turns %.1f%%\n",old,exterior,hits,100.*turns/visits,climb/std::max(1.,turns),100.*up/std::max(1.,turns));
    }
};
static bool same(const Neighbour& a,const Neighbour& b){
    auto x=a.pose,y=b.pose;
    // Interpolating from a longer history can shift the low bits when
    // the fractional phase is recovered from a larger clock reading.
    return a.id==b.id&&std::abs(angle(a.track-b.track))<1.e-8&&std::abs(a.groundspeed-b.groundspeed)<1.e-6&&
        (x.p-y.p).length()<1.e-6&&std::abs(angle(x.h-y.h))<1.e-8&&
        std::abs(x.pitch-y.pitch)<1.e-8&&std::abs(x.bank-y.bank)<1.e-8;
}
static void windSweep(const std::string& root){
    Land land;check(land.load(root+"/Downs.bin")&&land.region&&land.region->country,"load terrain");
    Traffic sky;check(sky.load(root,land),"load traffic");
    std::set<int> ridges;
    size_t samples=0;
    double low=1.e9,peak=0.,gap=1.e9,passing=1.e9,lift=0.;
    for(int speed:{7,10,14,19})for(int dir=0;dir<360;dir+=30){
        Weather w;w.speed=double(speed);w.from=double(dir)*rad;w.ordinal=172;
        sky.restart(land,w,0.,3);
        for(int j=0;j<600;++j){
            auto& view=sky.update(land,w,double(j),3);
            for(size_t i=0;i<sky.fleet.size();++i){
                auto& g=sky.fleet[i];
                if(!g.region.active)continue;
                check(g.lane>=0&&speed<19,"ridge activation");
                V p=view[i].pose.p;
                check(land.within(p.x,p.y)&&!RangeGrid::original(p.x,p.y),"ridge footprint");
                check(p.z>Excursion::obstacle(land,p,60.)+16.,"ridge obstruction");
                double agl=p.z-land.height(p.x,p.y);
                check(agl>60.&&view[i].groundspeed<74.,"ridge height or speed");
                low=std::min(low,agl);
                peak=std::max(peak,view[i].groundspeed);
                gap=std::min(gap,RangeGrid::oldGap(p.x,p.y));
                lift+=w.sample(land,p.x,p.y,p.z,j).ridge;
                for(size_t k=i+1;k<sky.fleet.size();++k)
                    passing=std::min(passing,(view[k].pose.p-p).length());
                ridges.insert(g.lane);++samples;
            }
        }
    }
    check(samples&&passing>25.&&lift>.52*samples,"ridge support or passing distance");
    printf("48 winds, %zu working ridges, %zu poses, mean uplift %.2f m/s, lowest %.1f m AGL, peak %.1f m/s, closest to original map %.0f m, closest pair %.1f m\n",
           ridges.size(),samples,lift/samples,low,peak,gap,passing);
}
static void run(int argc,char** argv){
    check(argc>=2,"provide resource folder");
    std::string root=argv[1];
    if(argc>2&&std::string(argv[2])=="wind"){windSweep(root);return;}
    int seconds=argc>2?std::stoi(argv[2]):360, preset=argc>3?std::stoi(argv[3]):0;
    int level=argc>4?std::stoi(argv[4]):2, hz=argc>5?std::stoi(argv[5]):1;
    check(seconds>=1&&hz>=1,"bad duration or rate");
    Weather w;w.day=soaring::Fair;w.from=4.4;w.speed=6.2;w.ordinal=198;
    if(preset>0&&preset<fronts::Count)fronts::apply(w,fronts::Pattern(preset));
    if(preset==-1){w.day=soaring::Legacy;w.thermal=1.;w.speed=5.;w.ordinal=0;}
    if(preset==-2){w.day=soaring::Blue;w.moisture=-.0035;}
    if(preset==-3){w.day=soaring::Legacy;w.thermal=0.;}
    if(preset==-4){w.day=soaring::Single;}
    if(preset==-5){w.epoch=-11.*3600.;}
    if(preset==-6){w.day=soaring::Shear;fronts::loadPreset(w,soaring::Shear);}
    if(preset==-7){w.ordinal=290;w.from=11.*rad;w.speed=10.1;w.moisture=-.00045;w.epoch=-2700.;}
    if(preset==-8){w.ordinal=148;w.from=250.*rad;w.speed=8.9;w.moisture=-.00042;w.epoch=4800.;}
    if(preset==-9){w.day=soaring::Legacy;w.thermal=1.;w.speed=18.;w.ordinal=0;}
    if(argc>6)w.seed=std::stoul(argv[6]);
    Land land;check(land.load(root+"/Downs.bin")&&land.region&&land.region->country,"load terrain");
    Traffic sky;
    auto t=T::now();check(sky.load(root,land),"load traffic");
    size_t clubs=0;double legs=0;
    for(auto& region:sky.region.sectors){clubs+=region.local;legs+=flat(region.a-region.b);}
    printf("traffic setup %.2f ms, %zu club areas, %zu task legs %.1f km, %zu circuit strips\n",ms(t),clubs,sky.region.sectors.size()-clubs,legs/1000.,sky.region.strips.size());
    check(clubs&&legs&&sky.region.strips.size()&&sky.originalLanes<sky.routes.lanes.size(),"empty XC routes");
    t=T::now();
    auto weather=fronts::at(w,0.);
    if(!fronts::dense(weather.pattern)&&weather.pattern!=fronts::Thunder&&preset!=-5)
        w.sample(land,-61500.,78600.,820.,0.);
    printf("weather %.1f ms, preset %d, pattern %d, seed %u\n",ms(t),preset,int(weather.pattern),w.seed);fflush(stdout);
    for(int d=0;d<=3;++d){
        t=T::now();auto& view=sky.update(land,w,0.,d);
        size_t local=0,xc=0,ridges=0;
        std::set<unsigned> ids;
        for(auto& v:view)check(ids.insert(v.id).second,"duplicate flight");
        for(auto& g:sky.fleet){local+=g.region.local;xc+=g.region.active;ridges+=g.region.active&&g.lane>=0;}
        printf("  level %d restart %.2f ms original %zu, XC gliders %zu (%zu local, %zu ridge), circuit aircraft %zu\n",d,ms(t),view.size()-xc-sky.practice.size(),xc,local,ridges,sky.practice.size());
        if(!d||fronts::dense(weather.pattern)||weather.pattern==fronts::Thunder||preset==-5)check(view.empty(),"air traffic in disabled conditions");
        if(preset==-3||preset==-4)check(xc==ridges,"no thermal support");
        if(preset==0&&d==2&&w.seed==17)check(xc>ridges&&!sky.practice.empty(),"expected fair-day traffic");
        for(auto& a:view){
            if(a.role==Model||RangeGrid::original(a.pose.p.x,a.pose.p.y))continue;
            Flight f;f.x=a.pose.p.x-160.;f.y=a.pose.p.y;f.z=a.pose.p.z;
            instrument::Contacts receiver;
            receiver.report(land,f,a.pose.p,a.track,a.role==HighWing||a.role==LowWing,a.groundspeed);
            check(receiver.count==1&&std::abs(receiver.points[0].range-160.)<1.e-6,"receiver report");
        }
    }
    auto previous=sky.update(land,w,0.,level);
    double dt=1./hz;
    Stats gliders,school;
    std::vector<double> times;
    size_t rewind=0;
    std::map<int,std::vector<Neighbour>> snapshots;
    for(int j=1;j<=seconds*hz;++j){
        t=T::now();auto& view=sky.update(land,w,j*dt,level);times.push_back(ms(t));
        check(view.size()==previous.size(),"counts changed in replay window");
        for(size_t i=0;i<sky.fleet.size();++i){
            auto& g=sky.fleet[i];
            if(g.region.active)gliders.record(land,view[i],&previous[i],&g,dt);
        }
        for(size_t i=view.size()-sky.practice.size();i<view.size();++i)school.record(land,view[i],&previous[i],nullptr,dt);
        previous=view;
        if((seconds*hz-j)<118*hz&&j%hz==0)snapshots[j]=view;
    }
    for(auto& [j,past]:snapshots){
        auto& now=sky.update(land,w,j*dt,level);
        check(now.size()==past.size(),"replay count changed");
        for(size_t i=0;i<past.size();++i)check(same(now[i],past[i]),"replay pose changed");
        rewind+=now.size();
    }
    std::sort(times.begin(),times.end());size_t n=times.size();
    printf("  %zu frames, %zu replay checks, mean / p50 / p95 / p99 / peak ms %.4f %.4f %.4f %.4f %.4f\n",n,rewind,std::accumulate(times.begin(),times.end(),0.)/n,times[n/2],times[n*95/100],times[n*99/100],times.back());
    gliders.report("gliders");school.report("practice");fflush(stdout);
    for(auto* s:{&gliders,&school})check(s->minAlt>47.&&s->hits==0&&s->old==0&&s->exterior==0,"clearance failed");
    check(sky.update(land,w,seconds,0).empty(),"off did not clear aircraft");
}
int main(int argc,char** argv){
    try{run(argc,argv);return 0;}catch(std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
