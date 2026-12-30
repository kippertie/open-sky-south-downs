// Rebuild from sky/ after creating Resources, XC and the Britain ground
// and cover grids. Set R to the resource directory and TMP to a scratch
// folder. Never overwrite a file that a running application has mapped.
//
// c++ -std=c++17 -O3 -fblocks -DSOUTH_DOWNS_PILOT -DOPEN_SKY_GENERATE_DONORS -Isrc Tests/GBDonors.cpp src/Land.cpp -lz -o "$TMP/survey"
// "$TMP/survey" "$R" "$TMP/Donors.bin"
// cmp "$TMP/Donors.bin" "$R/Britain/Donors.bin"
// c++ -std=c++17 -O3 -fblocks -DSOUTH_DOWNS_PILOT -Isrc Tests/GBWeather.cpp src/Land.cpp src/Weather.cpp -lz -o "$TMP/weather"
// "$TMP/weather" "$R"
//
// The file is little endian. OSGBMET1, count and stride (two uint32s)
// precede 36-byte xc::Donor records. These are derived from the same
// elevation and cover grids and carry their accompanying attributions.
// The modelled exposures and plumes are for simulation only.
// Cross-check the same thermal index, clocks, clouds and live probes
// used in flight. Run without NDEBUG against the complete Britain app.
#include "Core.hpp"
#include "Convection.hpp"
#include "WeatherLab.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>
using namespace soaring;
using Clock=std::chrono::steady_clock;
static double elapsed(Clock::time_point t){return std::chrono::duration<double>(Clock::now()-t).count();}
static bool finite(const Wind& v){return std::isfinite(v.x+v.y+v.z+v.ridge+v.rain);}
struct Place {const char* name;double x,y,z;};
static constexpr Place places[]={
    {"Lasham",-44000.,33000.,610.},{"Wight",-69490.,-22673.,610.},
    {"Ben Nevis",-285350.,663250.,900.},{"Plymouth",-254000.,-50000.,610.},
    {"Caernarfon",-255000.,256000.,610.},{"Yorkshire",-28100.,369100.,610.},
    {"Lake District",-175000.,414000.,740.},{"Aboyne",-150000.,690000.,610.},
    {"Inverness",-230000.,738000.,610.},{"Thurso",-192000.,859000.,610.}};
static void sample(const Land& l,const Weather& w,const Place& p){
    auto& state=convection::world(w,l,0.);
    constexpr double r=16000.;
    std::vector<ThermalCore> near,wide;
    thermalCores(l,w,0.,p.z,p.x,p.y,34000.,wide);
    Field cloud;
    auto start=Clock::now();
    thermalCores(l,w,0.,p.z,p.x,p.y,r,near);
    lowerClouds(l,w,0.,p.x,p.y,r,cloud);
    double query=1.e3*elapsed(start);
    size_t i=0;
    for(const auto& q:wide){
        if(std::hypot(q.x-p.x,q.y-p.y)>r)continue;
        assert(i<near.size());
        auto& c=near[i++];
        assert(c.id==q.id&&c.x==q.x&&c.y==q.y&&c.lift==q.lift);
    }
    assert(near.size()==i&&!near.empty()&&!cloud.empty());
    auto c=*std::max_element(near.begin(),near.end(),[](auto& a,auto& b){return a.lift<b.lift;});
    assert(c.lift>.55);
    auto* cells=state.candidates(c.x,c.y);
    assert(cells&&cells->size()<state.active.size()/50);
    // Compare indexed wing and core readings with all unculled parcels.
    double h=c.z-l.flowHeight(c.x,c.y);
    Wind full{},indexed{};
    for(auto& a:state.active)a.contribute(state.env,c.x,c.y,c.z,h,0.,full);
    state.local(c.x,c.y,c.z,h,0.,indexed);
    assert(std::abs(full.z-indexed.z)<1.e-7&&std::abs(c.lift-indexed.z)<1.e-7);
    assert(std::isfinite(ringLift(l,w,0.,c,95.)));
    double levels[]{c.z-70.,c.z,c.z+70.};
    ThermalCore column[3]{};
    assert(thermalColumn(l,w,0.,c,levels,3,column)>0);
    assert(column[1].id==c.id&&column[1].lift==c.lift);
    start=Clock::now();
    for(int k=0;k<4096;k++){
        double t=k/420.,x=p.x+28.*t,y=p.y+8.*sin(k*.37);
        auto v=w.sample(l,x,y,l.flowHeight(x,y)+510.,t);
        assert(finite(v));
    }
    double micros=1.e6*elapsed(start)/4096.;
    fprintf(stderr,"%-14s %4zu cores / %4zu clouds, %.2f m/s strongest, %.2f ms query, %.2f us per flight probe\n",
            p.name,near.size(),cloud.size(),c.lift,query,micros);
}
int main(int argc,char**argv){
    if(argc!=2)return 2;
    auto land=std::make_unique<Land>();auto& l=*land;
    if(!l.load(std::string(argv[1])+"/Downs.bin"))return 3;
    Weather w;w.day=Fair;w.ordinal=149;w.speed=4.;w.from=4.36332;w.thermal=.65;
    auto start=Clock::now();
    convection::OuterFields outer;outer.reset(l,w.day,w.seed);
    double millis=1.e3*elapsed(start);
    size_t count=0;
    for(auto& bucket:outer.sites)for(auto& source:bucket){
        assert(l.within(source.x,source.y)&&!source.marine);
        auto i=int(std::floor(source.x/convection::pitch));
        auto j=int(std::floor(source.y/convection::pitch));
        assert(!convection::OuterFields::coupled(i,j));
        if(count%251==0){
            assert(l.airCover(source.x,source.y)[1]<=150);
            assert(std::abs(source.h-l.flowHeight(source.x,source.y))<.2);
        }
        ++count;
    }
    assert(count==25529);
    fprintf(stderr,"Decoded %zu outer fields in %.2f ms\n",count,millis);
    start=Clock::now();
    auto& s=convection::world(w,l,0.);
    size_t extras=0;
    for(auto& a:s.active)extras+=a.outer;
    fprintf(stderr,"Noon %.3f s, %zu regional pulses, %zu total, %zu coupled collectors\n",
            elapsed(start),extras,s.active.size(),s.collectors.size());
    assert(extras>0&&s.collectors.size()<500000);
    for(double x:{double(gb::west)-4.,double(gb::east)+4.})
        for(double y:{double(gb::south)-4.,double(gb::north)+4.})assert(s.candidates(x,y));
    for(const auto& p:places)sample(l,w,p);
    std::vector<ThermalCore> a,b;
    thermalCores(l,w,0.,610.,-397000.,240000.,16000.,a);
    assert(a.empty()); // offshore control
    thermalCores(l,w,0.,610.,-150000.,690000.,16000.,a);
    weatherlab::Observer lab;
    lab.setAir(w,43200.);lab.x=-150000.;lab.y=690000.;lab.alt=610.;
    lab.extentFor(l);lab.limit();assert(lab.inRange(lab.x,lab.y));
    lab.inspect(l);
    assert(!lab.columns.empty()&&!lab.sources.empty()&&finite(lab.probe));
    convection::world(w,l,1800.);
    thermalCores(l,w,0.,610.,-150000.,690000.,16000.,b);
    assert(!a.empty()&&a.size()==b.size());
    for(size_t i=0;i<a.size();++i)assert(a[i].id==b[i].id&&a[i].lift==b[i].lift);
    thermalCores(l,w,-32400.,610.,-150000.,690000.,16000.,b);
    assert(b.empty());
    w.ordinal=0;w.day=Single;
    thermalCores(l,w,0.,610.,-150000.,690000.,16000.,b);
    assert(b.empty());
    w.day=Fair;
    thermalCores(l,w,0.,610.,-150000.,690000.,16000.,b);
    assert(!b.empty());
    fprintf(stderr,"Clock rewind, dark, single and fixed-light checks passed\n");
}
