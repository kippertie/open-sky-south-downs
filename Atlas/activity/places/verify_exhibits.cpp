#include "PlacesActivity.hpp"
#include "PlacesExhibit.hpp"

#include <chrono>
#include <cstdio>
#include <limits>
#include <stdexcept>

using namespace activity::places;

namespace {
void check(bool predicate,const char* description){
    if(!predicate)throw std::runtime_error(description);
}

bool same(const Mesh& a,const Mesh& b){
    return a.size()==b.size()&&(a.empty()||!std::memcmp(a.data(),b.data(),a.size()*sizeof(Vertex)));
}

void geometry(const Mesh& m){
    check(m.size()%3==0,"triangle-list layout");
    for(const auto& v:m){
        check(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z+v.c.x+v.c.y+v.c.z),
              "finite geometry and colour");
        const double n=v.n.x*v.n.x+v.n.y*v.n.y+v.n.z*v.n.z;
        check(n>.95&&n<1.05,"unit surface normals");
        check(v.kind>=1.f&&v.kind<2.f,"existing scenery material tag");
    }
}

void exhibits(){
    using namespace workshow;
    Mesh first,other;
    constexpr uint32_t seeds[]={417u,6031u,879561u};
    const int stop=characterOffset+characterCount;
    int n=0;
    size_t counts=0,largest=0;
    for(int species=0;species<stop;++species){
        if(species>=machineCount&&species<characterOffset)
            continue;
        bool vary=false;
        for(uint32_t seed:seeds){
            first.clear();
            check(draw(first,species,seed,.25),"draw registered subject");
            check(first.size()>=270&&first.size()<44000,"subject tessellation budget");
            for(int frame=0;frame<13;++frame){
                const double phase=double(frame)/13.;
                other.clear();
                check(draw(other,species,seed,phase),"draw reproducible subject phase");
                geometry(other);
                for(const auto& v:other)check(v.p.z>-.125f&&v.p.z<20.f,"local ground/height envelope");
                vary|=!same(first,other);
                largest=std::max(largest,other.size());
                counts+=other.size();
            }
            other.clear();
            check(draw(other,species,seed,1.25)&&same(first,other),"phase wraps exactly");
            other.clear();
            check(draw(other,species,seed,.25)&&same(first,other),"replay seeks exactly");
        }
        check(vary,"visible motion through phase cycle");
        other.clear();
        check(draw(other,species,seeds[1],.25),"draw alternative fleet or costume");
        first.clear();
        check(draw(first,species,seeds[0],.25)&&!same(first,other),"different seeds give different geometry or finish");
        ++n;
    }
    check(!draw(first,-1,17u,.20)&&!draw(first,machineCount,17u,.20)&&
          !draw(first,stop,17u,.20)&&!draw(first,0,17u,std::numeric_limits<double>::quiet_NaN()),
          "subject and phase validation");
    Mesh one,two;
    Style changed;
    changed.scale=1.7;
    changed.origin={17.0,29.0,3.0};
    check(draw(one,0,7701u,.375)&&draw(two,0,7701u,.375,changed)&&one.size()==two.size(),"style preserves model");
    for(size_t i=0;i<one.size();++i){
        const auto x=one[i].p,y=two[i].p;
        check(std::abs(y.x-(17.+1.7*x.x))<.00009&&std::abs(y.y-(29.+1.7*x.y))<.00009&&
              std::abs(y.z-(3.+1.7*x.z))<.00009,"metres and exhibit frame");
    }
    std::printf("%d subjects, %zu tested vertices, largest detail mesh %zu\n",n,counts,largest);
}

void camera(Scene& s,V eye,V target,float lens){
    const V front=(target-eye).unit(),right=front.cross(vertical).unit(),up=right.cross(front).unit();
    s.cam.eye=position(eye);s.cam.front=position(front);s.cam.right=position(right);s.cam.up=position(up);
    s.cam.tanH=lens;s.rig.aspect=16./9.;
}

std::vector<GatheringSite> eventRecords(const std::string& root){
    std::ifstream f(root+"/Activity/PlacesEvents.bin",std::ios::binary);
    char sig[8];uint32_t n;
    check(bool(f.read(sig,8))&&!std::memcmp(sig,"OSEVENT1",8)&&f.read(reinterpret_cast<char*>(&n),4)&&
          n>=8&&n<80,"event binary and catalogue count");
    std::vector<GatheringSite> r(n);
    check(bool(f.read(reinterpret_cast<char*>(r.data()),r.size()*sizeof(GatheringSite))),"event binary records");
    return r;
}

void checkFleetRoutes(const Fleet& fleet,const std::string& root){
    std::ifstream f(root+"/Activity/Places.bin", std::ios::binary);
    char sig[8];uint32_t n,arcs;
    check(bool(f.read(sig,8))&&!std::memcmp(sig,"OSPLACE1",8)&&
          f.read(reinterpret_cast<char*>(&n),4)&&f.read(reinterpret_cast<char*>(&arcs),4),
          "base places data");
    std::vector<Site> sites(n);
    std::vector<Point> points(arcs);
    check(bool(f.read(reinterpret_cast<char*>(sites.data()),n*sizeof(Site)))&&
          bool(f.read(reinterpret_cast<char*>(points.data()),arcs*sizeof(Point))),
          "base site and route records");
    std::array<bool,equipment::machineCount> models{};
    size_t yards=0,routes=0,sliced=0;
    for(const auto& r:sites){
        if(r.kind<Quarry||r.kind>Depot)continue;
        ++yards;
        const auto* role=fleet.find(r.seed);
        check(role!=nullptr,"every mapped work site has a fleet assignment");
        models[role->primary]=true;
        if(role->secondary!=255)models[role->secondary]=true;
        if(role->hauler==255)continue;
        models[role->hauler]=true;
        const auto ray=haulSpan(r,points.data()+r.first,*role,true);
        check(ray.last<r.count&&ray.last>ray.first,"working route indices");
        const Point* start=points.data()+r.first+ray.first;
        const Point* end=points.data()+r.first+ray.last;
        check(end->arc-start->arc>=20.f,"minimum checked yard run");
        ++routes;
        if(ray.first>0||ray.last<r.count-1)++sliced;
        const auto reach=[&](size_t kind,int scale){
            return equipment::safeRadius[kind]*scale*.01;
        };
        const double moving=reach(role->hauler,role->haulSize);
        const V primary{r.x,r.y,0.},secondary{r.x+r.offsetX,r.y+r.offsetY,0.};
        for(auto it=start;it!=end;++it){
            const V a{it->x,it->y,0},b{(it+1)->x,(it+1)->y,0},u=b-a;
            auto distance=[&](V p){
                return (p-a-u*std::clamp((p-a).dot(u)/std::max(.001,u.dot(u)),0.,1.)).length();
            };
            const double first=reach(role->primary,role->size);
            check(distance(primary)>=first+moving+.19,"hauler clear of primary kit");
            if(role->secondary!=255){
                const double second=reach(role->secondary,role->secondSize);
                check(distance(secondary)>=second+moving+.19,"hauler clear of secondary kit");
            }
        }
    }
    check(std::all_of(models.begin(),models.end(),[](bool used){return used;}),"all 25 machinery classes deployed");
    check(yards>=1950&&routes>800&&sliced>0,"countrywide yards and clear routes");
    std::printf("Verified equipment at %zu sites, %zu working routes (%zu trimmed)\n",yards,routes,sliced);
}

void eventWorld(const std::string& base,const std::string& root){
    Scene s;
    check(s.land.load(base+"/Downs.bin")&&s.land.region&&s.land.region->country,"countrywide terrain");
    Gatherings gathering;
    Fleet fleet;
    check(gathering.load(root)&&fleet.load(root),"optional event and fleet sidecars");
    checkFleetRoutes(fleet,root);
    activity::Places places;
    check(places.load(root),"integrated activity pack");
    const auto entries=eventRecords(root);
    double worst=0.;
    s.atmosphere.speed=4.85;s.atmosphere.from=4.31;s.atmosphere.moisture=-.00031;
    for(const auto& r:entries){
        const auto aim=onGround(s,{r.x,r.y,1.0});
        const auto heading=horizontal(r.bearing),side=rightward(r.bearing);
        const auto eye=onGround(s,V{r.x,r.y,30.}+heading*(-.60*r.length)+side*(-.33*r.width));
        camera(s,eye,aim,.70f);
        s.atmosphere.ordinal=r.day;
        s.atmosphere.epoch=(.5*(r.opens+r.closes)-12.)*3600.;
        auto gather=[&](double t){
            s.moving.clear();
            const Clock time{s.atmosphere,t};
            const auto tick=std::chrono::steady_clock::now();
            gathering.draw(s,time,t,1.);
            const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-tick).count();
            worst=std::max(ms,worst);
            return s.moving.size();
        };
        const auto size=gather(0.);
        const Mesh first=s.moving;
        std::printf("event %3d type %d x %9.2f y %9.2f mesh %6zu\n",r.day,r.kind,r.x,r.y,size);
        check(size>2200&&size<93000,"surveyed festival visible with bounded geometry");
        geometry(s.moving);
        gather(2.102);
        check(!same(first,s.moving),"event participants and banners move");
        gather(0.);
        check(same(first,s.moving),"event seek is deterministic");
        s.atmosphere.ordinal=r.day-1;
        check(gather(0.)==0,"events use their documented dates");
        s.atmosphere.ordinal=r.day;
        s.atmosphere.speed=21.;
        check(gather(0.)==0,"weather integrates with temporary events");
        s.atmosphere.speed=4.85;
        s.atmosphere.epoch=(r.closes-12.)*3600.+.052;
        check(gather(0.)==0,"event closes at its UTC interval");
        if(r.flags&1){
            s.atmosphere.ordinal=r.day+1;
            s.atmosphere.epoch=(.5*(r.opens+r.closes)-12.)*3600.;
            check(gather(0.)>2200,"second festival day");
        }
    }
    std::printf("Max CPU event draw during check %.2f ms\n",worst);

    s.atmosphere.ordinal=159;s.atmosphere.epoch=-2200.;
    s.cam.sun=soaring::sunlight(s.atmosphere.ordinal,s.atmosphere.epoch);
    const V q{-86886.16,273372.61,1.2};
    const V eye=onGround(s,q+V{58,-79,46.}),target=onGround(s,q);
    camera(s,eye,target,.55f);
    s.moving.clear();
    places.draw(s,0.);
    check(s.moving.size()>5500&&s.moving.size()<190000,"integrated fleet, terrain and quarry props");
    geometry(s.moving);
    std::printf("Integrated Hope quarry mesh %zu\n",s.moving.size());
}
}

int main(int argc,char** argv){
    try {
        exhibits();
        if(argc>2)eventWorld(argv[1],argv[2]);
        return 0;
    }catch(const std::exception& e){
        std::fprintf(stderr,"Exhibit verification: %s\n",e.what());
        return 1;
    }
}
