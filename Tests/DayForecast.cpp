#include "DayForecast.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
int main(int argc,char** argv){
    using D=weatherlab::DayForecast;
    Land land;
    assert(argc>1&&land.load(std::string(argv[1])+"/Downs.bin"));
    Weather w;w.day=soaring::Fair;w.ordinal=172;w.speed=5.;
    if(argc>2){
        int pattern=std::atoi(argv[2]);
        if(pattern>=0)fronts::apply(w,fronts::Pattern(pattern));else w.day=-pattern;
    }
    D day;
    auto start=std::chrono::steady_clock::now();
    auto elapsed=[&]{return std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();};
    int count=0;
    assert(day.build(land,w,12090.,7770.,{},[&](int k,const weatherlab::Hour& h){
        assert(k==count++&&h.utc==k*1800.);
        for(int i=0;i<D::levels;++i)assert(h.lift[i]>=0&&h.cloud[i]>=0&&h.cloud[i]<=1.);
        assert(h.brokenness>=0&&h.brokenness<=1.&&h.ratio>=0.&&h.ratio<=10.);
        printf("%02d:%02d UTC   %4.2f m/s   %5.1f active   %5.1f new/h   %2.0f%% broken   ratio %4.2f   cap %4.0f   base %4.0f   max cover %.2f   %.2f s\n",
            k/2,k%2*30,h.strength,h.density,h.frequency,100.*h.brokenness,h.ratio,h.cap,h.base,
            *std::max_element(h.cloud.begin(),h.cloud.end()),elapsed());fflush(stdout);
    }));
    assert(count==D::count);
    if(argc==2){
        assert(day.hours[0].density==0.&&day.hours[29].density>0.&&day.hours[29].frequency>0.);
        assert(day.hours[29].strength>0.&&day.hours[29].base>0.);
    }
    if(argc==2){
        // Verify progressive and fast paths agree, then compare a scrubbing
        // checkpoint to the normal independent flight solver at the same time.
        D cached;
        int hour=0;
        using World=soaring::convection::World;
        World::Checkpoint noon{0.,{},{},{},{},soaring::convection::Profile(w)};
        assert(cached.build(land,w,12090.,7770.,{},{},[&](int k,const World& world){
            assert(hour++==k&&world.tick==k*3600.-43200.);
            if(k==12)noon={world.tick,world.sites,world.stores,world.active,world.rolls,world.env};
        }));
        assert(hour==25);
        for(int k=0;k<D::count;++k){
            const auto& a=day.hours[k];const auto& b=cached.hours[k];
            assert(a.lift==b.lift&&a.cloud==b.cloud&&a.base==b.base&&a.cap==b.cap);
            assert(a.strength==b.strength&&a.density==b.density&&a.frequency==b.frequency);
            assert(a.brokenness==b.brokenness&&a.ratio==b.ratio);
        }
        World live;
        live.sync(w,land,0.,false);
        assert(live.env.theta==noon.env.theta&&live.env.cap==noon.env.cap&&live.env.q==noon.env.q);
        assert(live.active.size()==noon.active.size());
        for(size_t i=0;i<live.active.size();++i){
            auto& a=live.active[i];auto& b=noon.active[i];
            assert(a.id==b.id&&a.start==b.start&&a.x==b.x&&a.y==b.y&&a.peak==b.peak&&a.lcl==b.lcl);
        }
        int done=0;
        assert(!cached.build(land,w,12090.,7770.,[&]{return done==3;},[&](int,const D::Hour&){++done;}));
        assert(done==3);
        printf("Fast and full sections match. All checkpoints visited. Noon agrees with flight solver. Mid-run cancellation OK.\n");
    }
    assert(!day.build(land,w,12090.,7770.,[]{return true;}));
}
