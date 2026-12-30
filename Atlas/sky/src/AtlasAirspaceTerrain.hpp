#pragma once
#include "XCAirspace.hpp"
#include "Core.hpp"

namespace skychart {
// A height above the sea is a height above MSL in this simulation.
// Do this once per edition, before sharing the chart with the N1. Check
// the complete bounding box plus a two-cell shore buffer. The fallback
// for mixed coast or rugged terrain keeps the full plan outline and the
// map pin and section use the actual simulated surface at each point.
inline bool overSea(NSRect bounds,const xc::Grid& terrain,size_t& remaining){
    auto column=[](double x){return int(std::floor((x+502000.)/20.));};
    auto row=[](double y){return int(std::floor((y+108000.)/20.));};
    int left=std::max(0,column(NSMinX(bounds))-2);
    int right=std::min(34999,column(NSMaxX(bounds))+2);
    int bottom=std::max(0,row(NSMinY(bounds))-2);
    int top=std::min(49999,row(NSMaxY(bounds))+2);
    if(right<left||top<bottom)return false;
    size_t area=size_t(right-left+1)*size_t(top-bottom+1);
    if(area>remaining)return false;
    remaining-=area;
    for(int j=bottom;j<=top;++j)for(int i=left;i<=right;++i)
        if(terrain.nationalCover(20.*i-501990.,20.*j-107990.)!=0)return false;
    return true;
}
inline Chart withTerrain(Chart chart,const Land* land){
    if(!chart||chart->surveyed||!chart->current(time(nullptr))||
       !land||!land->region||!land->region->country)return chart;
    auto copy=std::make_shared<Atlas>(*chart);
    size_t budget=32000000;
    for(auto& v:copy->zones)
        if(v.topAGL)v.overWater=overSea(v.rect,*land->region->country,budget);
    copy->surveyed=true;
    Chart prepared=copy;
    // Avoid reviving an edition after a removal, renewal or clock change.
    if(prepared->current(time(nullptr))&&
       std::atomic_compare_exchange_strong(&localAtlas,&chart,prepared))return prepared;
    if(auto latest=local())return latest;
    return std::make_shared<Atlas>();
}
} // namespace skychart
