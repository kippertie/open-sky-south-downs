#pragma once
#include <cmath>
#include <functional>
#include <cstdint>
#include <algorithm>
#include <vector>
#include <string>
#include <array>
#include <tuple>
#include "British.hpp"
#include "Structure.hpp"
#include "RangeGrid.hpp"
// SI, radians. x east, y north, z up. Origin OSGB 502000,108000. Heading clockwise from +north. Positive roll right wing down. 
struct Flight;
struct Axis;
enum class FieldSurface : uint8_t { Grass, Rough, Crop, Road, Water, Wood, Built, LowCrop, Ploughed, Runway };
enum class Contact : uint8_t { None, Terrain, Hard, Gear, Surface, Tree, Building, Obstacle };
struct Landing {
 FieldSurface surface=FieldSurface::Grass;
 Contact impact=Contact::None;
 bool rolling=false,stopped=false,loop=false,bounced=false;
 int tip=0,hitSide=0; // -1 left, +1 right. tip records any drag during this run.
 double speed=0,distance=0,sink=0; // current ground speed, run length and peak normal sink
 double slip=0,turn=0,shock=0,tipTime=0,stroke=0;
};
struct Land {
 std::shared_ptr<const RangeGrid> region;
 bool within(double x,double y)const{
    if(!region)return x>=25&&x<=23975&&y>=25&&y<=8975;
    if(region->country)return RangeGrid::inside(x,y,25.);
    return RangeGrid::original(x,y,25.)&&(y<=RangeGrid::shoulder-25||!region->limb.empty());
 }
 int nx=0, ny=0;
 double cell=10;
 std::vector<float> z; // rows south to north, sample at x=ix*cell
 // EA DTM and first-return excess. Values are south-first, at cell centres.
 std::vector<uint16_t> crestCm;
 std::vector<uint8_t> crestCover;
 std::vector<float> crestWind;
 // Fractional cover of each 50 m cell, north first. Optional for older worlds.
 std::vector<uint8_t> convectionCover;
 // Same four fractions outside the detailed map, in 200 m cells south first.
 std::vector<uint8_t> rangeCover;
 // Wood, water, dry and live fractions. The original northern strip
 // and range maps share a backing rectangle, with an unmapped corner.
 // Use the south-first XC survey there, never the empty rectangle.
 const uint8_t* airCover(double x,double y)const{
    if(x>=0&&x<24000&&y>=0&&y<9000&&convectionCover.size()==480*180*4){
        return &convectionCover[4*((179-int(y/50.))*480+int(x/50.))];
    }
    if(x>=RangeGrid::west&&x<RangeGrid::east&&y>=-16200&&
       (y<RangeGrid::shoulder||(x<RangeGrid::armEast&&y<RangeGrid::north))){
        if(rangeCover.size()==2160*1208*4){
            int i=std::min(2159,int((x-RangeGrid::west)/50.));
            int j=std::clamp(int((y-RangeGrid::south)/50.),0,1207);
            return &rangeCover[4*(j*2160+i)];
        }
        if(rangeCover.size()==540*200*4&&y<RangeGrid::shoulder){
            int i=std::min(539,int((x-RangeGrid::west)/200.));
            int j=std::clamp(int((y-RangeGrid::south)/200.),0,199);
            return &rangeCover[4*(j*540+i)];
        }
    }
    return region&&region->country?region->country->coverAt(x,y):nullptr;
 }
 // The scene installs deterministic world queries independently of draw distance.
 std::function<Contact(Flight&,Axis,const Land&)> obstacle;
 std::function<FieldSurface(double,double)> field;
 std::function<double(double,double,const Land&)> runwayHeight;
 // Simulated drill or furrow axis, anticlockwise from east in the map plane.
 std::function<double(double,double)> rowBearing;
 FieldSurface surface(double x,double y) const {
    if(region&&region->country&&!gb::detailed(x,y)){
        using S=FieldSurface;
        constexpr S surfaces[]={S::Water,S::Grass,S::Wood,S::Built,S::Road,S::Road,S::Water,S::Rough};
        return surfaces[region->country->nationalCover(x,y)];
    }
    return field?field(x,y):FieldSurface::Grass;
 }
 double contactHeight(double x,double y) const {
    return runwayHeight?runwayHeight(x,y,*this):height(x,y);
 }
 bool load(std::string file);
 double height(double x,double y) const;
 double flowHeight(double x,double y) const;
 double cover(double x,double y,double fallback) const;
 double meshStep(double x,double y) const;
 double meshVertex(double x,double y) const;
 double meshHeight(double x,double y) const;
 double crestWeight(double x,double y) const;

};
struct Wind { double x=0,y=0,z=0,rain=0,ridge=0; };
namespace fronts {
enum Pattern { Ordinary, Overgrowth, Stratus, HillFog, GroundFog, Mist, Drizzle,
               Showers, Thunder, Strong, SeaBreeze, HighBases, Count };
}
struct Weather {
 double from=0.42, speed=8.5, turbulence=0.35, thermal=0;
 int day=0; uint32_t seed=17; double epoch=0; // experimental weather preset and phase, seconds
 // Day 0 keeps the original fixed-light, warmed-up benchmark.
 int ordinal=0;
 double heating=1, moisture=0; // relative ground absorption and vapour offset in kg/kg
 // Local donors only. 0 main plumes, 1 scattered, 2 full coverage.
 int fieldSources=2;
 // Hold only the lighting direction. Lift, clouds and traffic keep moving.
 bool holdSun=false;double sunAnchor=0.;
 // Meteorological inputs. Forecast deltas arrive smoothly over a UTC
 // window. epoch is seconds from noon, independent of the lighting lock.
 struct Trend {
    double hour=14,hours=3,temperature=0,moisture=0,lapse=0,uplift=0,heating=0;
    bool active()const{return temperature||moisture||lapse||uplift||heating;}
    double fraction(double t)const{
        double u=std::clamp(.5+(12.+t/3600.-hour)/std::max(1.,hours),0.,1.);
        return u*u*(3.-2.*u);
    }
 } trend;
 double lapse=5.8,uplift=0,contrast=0; // °C/km, cm/s, land minus sea °C
 auto forcingKey()const{
    return std::make_tuple(lapse,uplift,contrast,trend.hour,trend.hours,trend.temperature,
                           trend.moisture,trend.lapse,trend.uplift,trend.heating);
 }
 int templateIndex=-1; // name of the starting recipe, never an input to the solver
 // Snapshot outputs at the selected time. Re-evaluate for flight or scrub.
 fronts::Pattern pattern=fronts::Ordinary;
 double coverage=1.,severity=0.;
 double development=.7,temperatureBias=0,frontKm=9.; // amount, °C anomaly, distance inland at noon
 // Negative shear follows the preset. Manual is the vector wind
 // change in m/s over 1500 m. The front clock survives a change of time origin.
 double shearMS=-1.;
 double cloudBaseMSL=0.; // target in metres, zero follows the weather
 double mixingDepth=1.; // multiplier on convective depth for a fixed surface heat input
 double airTemperature(double altitude,double seconds)const{
    double season=ordinal?std::cos((ordinal-202.)*2.*M_PI/365.):.65;
    double solar=std::cos((epoch+seconds-7600.)*2.*M_PI/86400.);
    return 11.6+7.4*season+3.1*solar+std::clamp(temperatureBias+trend.temperature*trend.fraction(epoch+seconds),-20.,20.)-.0064*altitude;
 }
 double solarTime(double elapsed)const{return epoch+(holdSun?sunAnchor:elapsed);}
 bool datedSky()const{return day!=0||ordinal!=0;}
 // Resolved windward lift multiplier, shared by the planner and live slope view.
 double ridgeGain(double east,double north,double seconds)const;
 Wind sample(const Land &land,double x,double y,double z,double t) const;
 // Intensity at a point in world metres and seconds of flight. 1 = 8 mm/h,
 // with headroom for up to 32 mm/h under thunderous cells.
 double rainAt(const Land&,double x,double y,double z,double t) const;
};
#include "FES.hpp"
#include "GrobGeometry.hpp"
struct Controls {
 double stick=0, pull=0, rudder=0, trim=0, brake=0, assist=1; // +/-1 positive right, aft, right, nose up; brake/assist 0..1
 int flap=0; // detents -1..3
 double gear=0; // commanded gear position, 0 retracted / 1 extended
 bool vent=false; // direct-vision sliding panel requested open
 // One press requests one complete pull, even between solver ticks.
 uint32_t releaseSerial=0;
 bool scoop=false,nozzle=false; // hinged DV intake and panel air control
 fes::Controls electrical;
 bool holdRelease=false; // hand on the cable for the ground run
 grob::Demand piston;
};
#include "PilotMotion.hpp"
struct Axis {
 double x=0,y=0,z=0;
 Axis operator+(Axis a) const{return {x+a.x,y+a.y,z+a.z};}
 Axis operator-(Axis a) const{return {x-a.x,y-a.y,z-a.z};}
 Axis operator*(double k) const{return {x*k,y*k,z*k};}
 double dot(Axis a)const{return x*a.x+y*a.y+z*a.z;}
 Axis cross(Axis a)const{return {y*a.z-z*a.y,z*a.x-x*a.z,x*a.y-y*a.x};}
 double length()const{return std::sqrt(dot(*this));}
 Axis unit()const{return *this*(1./std::max(1.e-10,length()));}
};
#include "TowState.hpp"
struct FlowHistory {
    // Fraction of separated flow on each strip, left then right at each station.
    static constexpr int stations=16;
    std::array<double,2*stations> separation{};
    double wake=0,wakeDrag=0,tail=0,fin=0,flexRateL=0,flexRateR=0;
    std::array<double,2*stations> induced{};
    std::array<double,2*stations> attached{}, rawAlpha{}, gust{}, filtered{};
    std::array<double,2*stations> far{};
    double convected=0, wakeBuffet=0, wakeOffset=0;
    bool initialized=false, meanOnly=false;
    uint32_t seed=0x452bd43u;
};
struct Deflections {
 double left=0,right=0,elevator=0,rudder=0,flap=0,brake=0; // radians trailing edge down, positive rudder right, brake 0..1
 double gear=0; // actual travel, 0 retracted / 1 extended
};
struct StripLoad {
 float alpha=0,lift=0,drag=0,wind=0; // radians, N upward, N drag, ambient wind m/s up
};
struct Flight {
 int launchLayout=0; // flyable Lasham ground fixtures, independent of the camera
 double x=9500,y=5400,z=333, hdg=1.65,pitch=0,bank=0, tas=28, beta=0;
 double climb=0, vario=-0.7, needle=-0.7, airLift=0, g=1, time=0;
 double windEast=0,windNorth=0; // ambient velocity at the last centre probe, for trace drift
 double rollRate=0,yawRate=0, pitchRate=0, alpha=0, extra[24]={};
 Axis forward,right,up; // Body triad. Euler angles are only for instruments.
 FlowHistory flow;
 Deflections surfaces;
 PilotMotion pilot;
 towing::State tow;
 fes::State motor;
 grob::State tourer;
 bool isGrob()const{return tourer.equipped;}
 double powerWatts()const{return isGrob()?tourer.engine.watts:motor.watts;}
 std::array<StripLoad,2*FlowHistory::stations> strips{};
 Axis specific{0,0,-9.80665}, moments{}; // body FRD, specific force m/s² and moments Nm
 double downwash=0,tailAlpha=0,tailLift=0,finForce=0;
 double flexLeft=0,flexRight=0,cgShift=0,ballast=0,ias=28; // metres up, aft CG offset m, ballast kg, indicated m/s
 double buffet=0,stall=0,shudder=0;
 // Local flow cues are part of the flight record. Positive across means
 // rising on the right. The audio path does not inspect thermal locations.
 double acrossFlow=0,airSurge=0,finGust=0,tailGust=0;
 double rootSep=0,tipSep=0,sepL=0,sepR=0,clWing=0,cdWing=0;
 double profileDrag=0, inducedDrag=0, surfaceDrag=0, detachedDrag=0;
 double gearDrag=0, brakeDrag=0, bodyDrag=0, tailDrag=0; // diagnostic forces N
 double unsteady=0; // normalised buffet intensity 0..1
 Structure structure{};
 bool crashed=false;
 Landing landing{};
 double vent=0; // 0..1 opening phase, 0 shut
 double rain=0,wetness=0; // current intensity (8 mm/h units, 0..4) and retained film (0..1)
 double condensation=0,portDry=0,noseDry=0; // internal moisture and clearing plumes
 double waterTravel=0; // integrated air distance in m, for canopy streak phase on replay
 void setAxes(){
    forward={sin(hdg)*cos(pitch),cos(hdg)*cos(pitch),sin(pitch)};
    Axis lateral{cos(hdg),-sin(hdg),0};
    right=lateral*cos(bank)-lateral.cross(forward)*sin(bank);
    up=right.cross(forward);
 }
 void step(double dt,const Controls&,const Land&,const Weather&);
 template<bool touring> void integrate(double dt,const Controls&,const Land&,const Weather&);
};
