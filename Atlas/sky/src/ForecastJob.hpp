#pragma once
#include "DayForecast.hpp"
#include <atomic>
#include <memory>
#include <mutex>

// One serial worker per visualiser. Each request owns a private solver.
// Snapshots contain weather only. The flight, terrain and GPU remain on
// their owning threads. The owner of Land outlives the queued task.
namespace weatherlab {
struct ForecastJob {
    using World=soaring::convection::World;
    std::atomic<bool> stop{false};
    std::atomic<int> available{0};
    Weather air;
    double east,north;
    DayForecast forecast;
    std::mutex lock;
    std::array<std::shared_ptr<const World::Checkpoint>,25> saved{};
    size_t bytes=0;
    ForecastJob(Weather w,double x,double y):air(w),east(x),north(y){}
    static auto key(const Weather& w){
        return std::make_tuple(w.day,w.ordinal,w.seed,w.forcingKey(),w.speed,w.from,w.heating,w.moisture,
            w.temperatureBias,w.mixingDepth,w.shearMS,w.cloudBaseMSL,w.frontKm,
            w.fieldSources,w.thermal);
    }
    void run(const Land& land){
        forecast.build(land,air,east,north,[this]{return stop.load();},
            [this](int i,const Hour&){available.store(i+1,std::memory_order_release);},
            [this](int i,const World& world){
                if(i==24||stop.load())return;
                size_t cost=world.sites.size()*sizeof(soaring::convection::Patch)+
                    world.stores.size()*sizeof(soaring::convection::Flux)+world.active.size()*sizeof(soaring::convection::Pulse)+
                    sizeof(World::Checkpoint)+world.rolls.field.size()*sizeof(float);
                // Cap rewind storage on the M1. Keep even hours in preference
                // to odd ones when deep summer convection fills the domain.
                if(bytes+cost>(i%2?108u:164u)*1024*1024)return;
                auto snap=std::make_shared<World::Checkpoint>(World::Checkpoint{
                    world.tick,world.sites,world.stores,world.active,world.rolls,world.env});
                bytes+=cost;
                std::lock_guard<std::mutex> hold(lock);saved[i]=std::move(snap);
            });
    }
    // Do not make a long cold seek on the UI thread. A world already
    // warm from flight can be used before the daily chart catches up.
    bool prepare(const Land& land,double second){
        if(!air.day||air.day==soaring::Single)return true;
        auto& local=soaring::convection::localWorld();
        const bool warm=local.terrain==land.z.data()&&key(local.patternState)==key(air);
        if(warm&&local.tick<=second&&local.tick+900.>=second)return true;
        int hour=std::clamp(int((second+43200.)/3600.),0,23);
        std::shared_ptr<const World::Checkpoint> snap;
        {
            std::lock_guard<std::mutex> hold(lock);
            for(int i=hour;i>=0&&!snap;--i)snap=saved[i];
        }
        if(!snap||(snap->when+3600.<second&&available.load()<=hour*2))return false;
        if(!warm)local.reset(air,land);
        if(!warm||local.tick>second||local.tick<snap->when)local.restore(*snap);
        return true;
    }
};
}
