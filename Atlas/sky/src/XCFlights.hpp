#pragma once
#include "LadderRoutes.hpp"
#include "ClubSites.hpp"
#include "XCRoutes.hpp"
#include "XCSlopes.hpp"
#include <sstream>

namespace neighbours {
// These are destinations for synthetic traffic, never a player's route,
// a competition turnpoint file or a traced flight. The centres come from
// the same OSM strip survey and practice tasks as the planning chart.
struct Excursion {
    V a{},b{};
    bool active=false,local=false;
    static bool open(V p,double radius){
        return xc::index(p.x,p.y)>=0&&xc::contains(p.x,p.y,radius)&&
               RangeGrid::oldGap(p.x,p.y)>radius+1600.;
    }
    static bool water(const Land& land,V p){
        auto c=land.airCover(p.x,p.y);
        return c&&c[1]>180&&land.flowHeight(p.x,p.y)<4.;
    }
    // Only tall structures project above the normal terrain allowance.
    // A 600 m cell and its immediate neighbours cover our largest check,
    // including a turbine's full swept radius. Heights are tip elevations.
    static double obstacle(const Land& land,V p,double radius){
        double top=-1.e6;
        auto& towers=land.region->country->towers;
        for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i){
            auto page=towers.page(p.x+i*600.,p.y+j*600.);
            if(!page)continue;
            towers.visit(*page,[&](const auto& site){
                if(site.h<75.||sq(p.x-site.x)+sq(p.y-site.y)>sq(radius+site.rotor))return;
                top=std::max(top,land.flowHeight(site.x,site.y)+site.h);
            },[](auto&,auto&,bool){});
        }
        return top;
    }
    // Distance from a strip or from the nearest point on a practice leg.
    V anchor(V p)const{
        V d=b-a;
        return local?a:a+d*fronts::clip((p-a).dot(d)/d.dot(d));
    }
    double distance(V p)const{return flat(p-anchor(p));}
    V next(V p,V wind,uint32_t seed)const{
        if(local){
            // A local pilot picks another side of the field after a
            // climb. Leave room on the downwind side for a drifting core.
            double h=bearing(p-a);
            double turn=(seed%2?1.:-1.)*(1.48+1.39*pick(seed,46));
            for(int i=0;i<5;++i){
                V q=a+ahead(h+turn+i*1.26)*(3250.+3450.*pick(seed,i))-wind*112.;
                if(open(q,2000.)&&flat(q-p)>3400.)return q;
            }
            return a;
        }
        // A cross-country pilot flies a long leg in either direction,
        // with independently chosen turn areas for the outbound and return.
        V q=flat(p-a)<flat(p-b)?b:a;
        V candidate=q+ahead(2.*M_PI*pick(seed,27))*(2250.*pick(seed,28));
        return open(candidate,2200.)?candidate:q;
    }
    V inward(V p)const{
        // Keep an escape route even near a concave corner of the map.
        V q=anchor(p);
        if(flat(q-p)>1800.&&open(towards(p,q,.35),1200.))return q;
        double best=-1.e20;
        for(int i=0;i<16;++i){
            V v=p+ahead(i*(2.*M_PI/16.))*3400.;
            if(!open(v,1380.))continue;
            double score=(open(v,2970.)?3300.:0.)-distance(v);
            if(score>best){best=score;q=v;}
        }
        return q;
    }
};
struct FlightAreas {
    std::vector<Excursion> sectors;
    std::vector<airdrome::Strip> strips;
    // Each pass has the windward side to the left in the outbound
    // direction. This lets the two reversals turn away from the slope.
    static void addSlopes(const Land& land,Routes& routes){
        if(!land.region||!land.region->country)return;
        for(auto row:slopes){
            V centre{double(row.x),double(row.y),0.};
            V upwind=ahead(row.from*rad),along=across(upwind);
            Lane lane;
            lane.height=184.;lane.speed=31.;lane.support=139.;
            for(int i=0;i<11;++i){
                V p=centre+along*((i-5)*500.)+upwind*row.offset[i];
                if(!Excursion::open(p,885.))break;
                if(i)lane.length+=flat(p-lane.trace.back());
                p.z=lane.length;lane.trace.push_back(p);
            }
            if(lane.trace.size()==11)routes.lanes.push_back(std::move(lane));
        }
    }
    bool supported(const Land& land,Weather w,const Lane& lane,uint32_t id,double scale) const{
        V axis=(lane.at(lane.length)-lane.at(0.)).unit();
        if(w.speed<6.5||w.day==soaring::Single||ahead(w.from).dot(across(axis))>-.68)return false;
        // A remote working ridge may be empty. Bias attendance towards
        // gliding strips and let it taper away in very strong winds.
        double nearest=1.e9;
        V centre=lane.at(lane.length*.5);
        for(auto& area:sectors)if(area.local)nearest=std::min(nearest,flat(area.a-centre));
        double attendance=(.14+.64*std::exp(-sq(nearest/21100.)))*std::sqrt(scale);
        if(pick(id,1)>=attendance*fade((18.5-w.speed)/6.))return false;
        // Test both directions at working height. Ignore isolated hot
        // spots and thermals when deciding whether the slope is usable.
        w.turbulence=0.;w.day=0;w.thermal=0.;w.pattern=fronts::Ordinary;
        double sum=0.;
        int sustained=0;
        for(int k=0;k<24;++k){
            double d=lane.length*((k+.5)/24.);
            double lift=0.;
            for(double offset:{-43.,94.}){
                V p=lane.track(d,offset);
                double z=land.flowHeight(p.x,p.y)+lane.height;
                lift+=.5*w.sample(land,p.x,p.y,z,0.).ridge;
            }
            sum+=lift;sustained+=lift>.54;
        }
        if(sum<24.*.86||sustained<16)return false;
        for(double d=100.;d<lane.length;d+=200.){
            V p=lane.at(d);
            if(Excursion::obstacle(land,p,431.)>land.flowHeight(p.x,p.y)+92.)return false;
        }
        return true;
    }
    void load(const std::string& root,const Land& land){
        sectors.clear();strips.clear();
        if(!land.region||!land.region->country)return;
        std::vector<V> practice;
        std::ifstream fields(root+"/XC/Aerodromes.tsv");
        std::string line;
        while(std::getline(fields,line)){
            std::istringstream in(line);
            V p{};
            double axis;
            int kind;
            std::string label,code;
            if(!(in>>p.x>>p.y)||in.get()!='\t'||!std::getline(in,label,'\t')||
               !std::getline(in,code,'\t')||!(in>>axis>>kind)||!Excursion::open(p,1910.))continue;
            if(kind==1)sectors.push_back({p,p,true,true});
            // Limit low approaches to selected small civil airfields.
            for(auto id:{"EGHP","EGHO","EGHA","EGTB","EGLM","EGTN","EGMA","EGCL",
                         "EGBK","EGSF","EGCF","EGCS","EGNW","EGHU","EGBF","EGSP"})
                if(code==id)practice.push_back(p);
        }
        std::ifstream runways(root+"/XC/Airfields.tsv");
        std::vector<airdrome::Strip> candidates;
        int kind,number;
        airdrome::Strip r{};
        while(runways>>kind>>r.x>>r.y>>r.endX>>r.endY>>r.width>>number)
            if((kind==1||kind==2)&&r.length()>665.&&r.length()<1890.&&
               r.width>11.&&r.width<80.)candidates.push_back(r);
        for(auto p:practice){
            airdrome::Strip best{};
            for(auto strip:candidates){
                V midpoint{(strip.x+strip.endX)*.5,(strip.y+strip.endY)*.5,0.};
                if(flat(midpoint-p)<1050.&&strip.length()>best.length())best=strip;
            }
            if(best.width>0.)strips.push_back(best);
        }
        // Trim both ends of each task leg where it enters the older map.
        // Split a leg at an omitted cell, never bridge a gap in the region.
        for(auto& task:xc::circuits)for(size_t i=1;i<task.points.size();++i){
            auto& x=task.points[i-1];auto& y=task.points[i];
            V a{x.x,x.y,0.},b{y.x,y.y,0.};
            int n=std::max(1,int(std::ceil(flat(b-a)/1500.))),first=-1;
            for(int j=0;j<=n+1;++j){
                V q=towards(a,b,double(j)/n);
                if(j<=n&&Excursion::open(q,3050.)&&!Excursion::water(land,q)){
                    if(first<0)first=j;
                }else if(first>=0){
                    V p=towards(a,b,double(first)/n),r=towards(a,b,double(j-1)/n);
                    if(flat(r-p)>9600.)sectors.push_back({p,r,true,false});
                    first=-1;
                }
            }
        }
    }
};
} // namespace neighbours
