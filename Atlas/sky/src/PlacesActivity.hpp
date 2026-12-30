#pragma once
#include "PlacesSports.hpp"
#include "PlacesGatherings.hpp"
#include "PlacesWorks.hpp"
#include "PlacesQuarryMask.hpp"
#include "PlacesQuarryProps.hpp"
#include <cstring>
#include <fstream>

namespace activity {
// Mapped pitches, quarry/yard pads, private circulation and individually
// checked industrial outlets. Loading and rendering have no network or
// simulation side effects. The same clock works in flight and on a seek.
class Places {
    using Site=places::Site;
    using Point=places::Point;
    using V=places::V;
    static constexpr int size=1800,width=(gb::east-gb::west+size-1)/size;
    static constexpr int height=(gb::north-gb::south+size-1)/size;
    struct Bin {int cell;uint32_t first,last;};
    std::vector<Site> sites;
    std::vector<Point> points;
    std::vector<Bin> bins;
    places::QuarryMask dressing;
    places::QuarryProps quarrySet;
    places::Fleet fleet;
    places::Gatherings gatherings;
    static int column(double x){return int(std::floor((x-gb::west)/size));}
    static int row(double y){return int(std::floor((y-gb::south)/size));}
    static int cell(const Site& r){return row(r.y)*width+column(r.x);}
    struct Candidate {
        const Site* site=nullptr;
        double distance=0.,apparent=0.,base=0.;
    };
    template<size_t N>
    struct Nearest {
        std::array<Candidate,N> items{};
        size_t used=0;
        void add(Candidate c){
            if(used==N&&c.distance>=items[N-1].distance)return;
            size_t i=std::min(N-1,used);
            while(i&&items[i-1].distance>c.distance){
                items[i]=items[i-1];--i;
            }
            items[i]=c;used=std::min(used+1,N);
        }
    };

public:
    bool load(const std::string& root){
        std::vector<Site> loaded;
        std::vector<Point> routes;
        if(!places::loadSites(root,loaded,routes))return false;
        auto count=loaded.size();
        std::stable_sort(loaded.begin(),loaded.end(),[](const Site& a,const Site& b){return cell(a)<cell(b);});
        std::vector<Bin> pages;pages.reserve(loaded.size()/4);
        for(uint32_t i=0;i<count;++i){
            const int index=cell(loaded[i]);
            if(pages.empty()||pages.back().cell!=index)pages.push_back({index,i,i+1});
            else pages.back().last=i+1;
        }
        sites.swap(loaded);points.swap(routes);bins.swap(pages);
        places::QuarryMask ground;
        ground.load(root);
        dressing=std::move(ground);
        places::QuarryProps props;
        props.load(root);
        quarrySet=std::move(props);
        places::Fleet machinery;
        machinery.load(root);
        fleet=std::move(machinery);
        places::Gatherings temporary;
        temporary.load(root);
        gatherings=std::move(temporary);
        return true;
    }

    bool quarryMask(double x,double y,Image& mask,Vec3& bounds)const{
        return dressing.window(x,y,mask,bounds);
    }

    void draw(Scene& s,double seconds)const{
        if(bins.empty()||s.land.z.empty()||!std::isfinite(seconds+s.atmosphere.epoch)||
           !std::isfinite(s.cam.eye.x+s.cam.eye.y+s.cam.eye.z))return;
        const V eye=places::vector(s.cam.eye);
        constexpr double horizon=12300.;
        if(gb::outside(eye.x,eye.y)>horizon)return;
        const double zoom=std::clamp(double(s.cam.tanH)/.84,.30,1.08);
        const double quality=std::clamp(double(s.quality.range),.48,1.);
        const places::Clock time{s.atmosphere,seconds};
        Nearest<18> sources;
        Nearest<15> mechanics;
        Nearest<24> pitches;
        const size_t begin=s.moving.size();
        const int loX=std::max(0,column(eye.x-horizon)),hiX=std::min(width-1,column(eye.x+horizon));
        const int loY=std::max(0,row(eye.y-horizon)),hiY=std::min(height-1,row(eye.y+horizon));
        for(int j=loY;j<=hiY;++j){
            const int first=j*width+loX,last=j*width+hiX;
            auto i=std::lower_bound(bins.begin(),bins.end(),first,[](const Bin& a,int b){return a.cell<b;});
            for(;i!=bins.end()&&i->cell<=last;++i)for(uint32_t k=i->first;k<i->last;++k){
                const auto& r=sites[k];
                const bool stack=places::emitter(r.kind),sport=places::sport(r.kind);
                const double limit=(stack?10450.:sport?1440.+530.*quality:1600.+430.*quality);
                const double horizontal=std::hypot(r.x-eye.x,r.y-eye.y);
                double extent=stack?std::max(16.,2.05*r.width):sport?.60*std::hypot(r.width,r.length):
                                  std::max(18.,20.+std::hypot(r.offsetX,r.offsetY));
                if(!stack&&!sport&&r.count>1)
                    extent=std::max(extent,r.auxB+18.+std::hypot(points[r.first].x-r.x,points[r.first].y-r.y));
                if(horizontal*zoom>limit+extent||horizontal>horizon||!s.land.within(r.x,r.y))continue;
                const double ground=stack?s.land.height(r.x,r.y):places::floor(s,r.x,r.y);
                const V centre{r.x,r.y,ground+(stack?.68*r.length:1.32)};
                const double distance=(centre-eye).length(),apparent=distance*zoom;
                const double allowance=stack?extent+.69*r.length+240.:extent;
                if(apparent>limit+extent||!places::sphere(s,centre,allowance))continue;
                const Candidate candidate{&r,distance,apparent,ground};
                if(stack)sources.add(candidate);
                else if(sport)pitches.add(candidate);
                else mechanics.add(candidate);
            }
        }
        places::Puffs puffs;
        for(size_t i=0;i<sources.used;++i){
            const Candidate& hit=sources.items[i];
            const Site& r=*hit.site;
            const V base{r.x,r.y,hit.base};
            if(places::sphere(s,base+places::vertical*(r.length*.5),r.length*.5+r.width+6.))
                places::stack(s,r,base,hit.apparent);
            places::vapour(s,r,base,time,hit.apparent,puffs);
        }
        if(s.cam.sun.z>-.033f){
            for(size_t i=0;i<mechanics.used&&s.moving.size()-begin<36000;++i){
                const Candidate& hit=mechanics.items[i];
                const Site& r=*hit.site;
                const double rain=hit.apparent<1150.?s.atmosphere.rainAt(s.land,r.x,r.y,hit.base+1.,seconds):0.;
                places::work(s,r,r.count?points.data()+r.first:nullptr,hit.apparent,rain,time,puffs,fleet.find(r.seed));
            }
            for(size_t i=0;i<pitches.used&&s.moving.size()-begin<82000;++i){
                const Candidate& hit=pitches.items[i];
                if(!gatherings.uses(*hit.site,time))places::sports(s,*hit.site,time,hit.apparent);
            }
            quarrySet.draw(s,time.seconds,time,zoom,puffs);
            gatherings.draw(s,time,seconds,zoom);
        }
        puffs.finish(s);
    }
};
} // namespace activity
