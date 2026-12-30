#pragma once
// Sampled Department for Transport AADF and 07–19 public count profiles,
// combined with OpenStreetMap road/route attributes by activity/roads.
// The cursor is purely spatial. No timers, retained actor objects or global
// random stream are needed when a camera switches or the simulator rewinds.
#include "VehicleRoutes.hpp"
#include "Mesh.hpp"
#include <zlib.h>
#include <limits>
#include "StreetPlan.hpp"

namespace county {
namespace flow {
enum Model : uint8_t {
    Legacy, Hatch, Estate, Van, Motorcycle, Rigid, Semi, ServiceBus, Coach,
    DoubleDecker, ResponseCar, Ambulance, Pump, Delivery, Pickup, SUV,
    Diesel, EMU, Express, Freight, Tram, Heritage, Walker, Hiker, Horse, Cycle,
    Models
};
inline constexpr const char* label[]={"old","car","estate","van","motorcycle","rigid","artic",
    "bus","coach","double","police","ambulance","fire","delivery","pickup","suv",
    "diesel","electric","intercity","freight","tram","heritage","walker","hiker","horse","cycle"};
static_assert(sizeof(label)/sizeof(*label)==Models);
inline bool emergency(Model m){return m>=ResponseCar&&m<=Pump;}
inline bool longBody(Model m){return m==Semi||m==Rigid||m==Delivery||(m>=ServiceBus&&m<=DoubleDecker)||m==Pump;}
struct Actor {
    Model model=Legacy;
    uint8_t variant=0,lane=0;
    uint16_t flags=0;
    bool push=false;
    double speed=0.,progress=0.;
    // The kingpin, trailer heading and vehicle tangent are distinct.
    Axis trailer{};
    double bank=0.; // radians towards the inside of a two-wheeler's turn
};

// Three samples estimate the signed curvature in the direction of motion.
// Average two overlapping chords to keep the rider smooth over a survey
// vertex. Lean depends on speed and tends to zero when the queue stops.
template<class Sample>
inline double riderBank(double speed,bool cycling,Sample sample){
    if(speed<.35)return 0.;
    const double h=std::clamp(speed*.51,cycling?2.45:4.7,16.);
    const Axis a=sample(-h),b=sample(-.22*h),c=sample(.22*h),d=sample(h);
    const Axis in=c-a,out=d-b;
    const double r=in.length(),s=out.length(),arc=(r+s)*(.39/1.22);
    if(std::min(r,s)<.37*h||in.dot(out)<.36*r*s)return 0.;
    const double k=(in.x*out.y-in.y*out.x)/(r*s*arc);
    const double limit=cycling?.239:.407;
    return limit*std::tanh(std::atan2(speed*speed*k,9.80665)/limit);
}
inline uint32_t toss(uint32_t x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
}
inline double uniform(uint32_t x){return (toss(x)>>8)*(1./16777216.);}
struct Header {
    char magic[8];
    uint32_t lines[3],points[3],signals[3],crc;
};
struct Line {
    uint32_t key,first;
    uint16_t number;
    uint8_t lanes,group;
    uint16_t flags;
    uint8_t stock,mph;
    float peak,metres,seconds,spacing;
};
struct Signal {
    uint16_t weight;
    uint8_t lanes,flags;
    uint16_t van,rigid,artic,bus,bike,interval; // road pitch (mm), other speed (cm/s)
};
struct Hour {
    float flow,car,van,rigid,artic,bus,bike;
};
static_assert(sizeof(Header)==48&&sizeof(Line)==32&&sizeof(Signal)==16&&sizeof(Hour)==28);
struct Daily {
    // Four classes, sampled on the half hour. The night shoulders close
    // the measured daytime profiles to exactly 24 hours.
    Hour hour[4][24];
    float peak[4]{};
};
struct Clock {
    Hour demand[4];
    float fraction[4];
    double light=1.,rail=1.,hour=12.;
    int day=0;
    explicit Clock(const Daily& d,double t,int ordinal) {
        // Weather time is seconds relative to noon UTC. Use the approximate
        // summertime window of the simulator's repeating 365-day calendar.
        const int offset=int(std::floor((43200.+t)/86400.));
        day=ordinal?((ordinal-1+offset)%365+365)%365+1:0;
        hour=12.+(t-86400.*offset)/3600.;
        if(day>=88&&day<298)hour+=1.;
        if(hour>=24.)hour-=24.;
        int i=int(std::floor(hour-.5));
        float u=float(hour-.5-i);
        for(int k=0;k<4;k++){
            Hour a=d.hour[k][(i+24)%24],b=d.hour[k][(i+25)%24];
            auto mix=[&](float x,float y){return x+u*(y-x);};
            demand[k]={mix(a.flow,b.flow),mix(a.car,b.car),mix(a.van,b.van),mix(a.rigid,b.rigid),
                       mix(a.artic,b.artic),mix(a.bus,b.bus),mix(a.bike,b.bike)};
            fraction[k]=demand[k].flow/d.peak[k];
        }
        auto ramp=[](double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);};
        double season=day?.5+.5*std::cos((day-172.)*(2.*M_PI/365.)):.86;
        double morning=ramp((hour-6.8+1.63*season)/3.);
        double evening=ramp((18.06+3.87*season-hour)/3.);
        light=.032+(.63+.33*season)*morning*evening;
        rail=.069+.72*ramp((hour-4.55)/2.44)*ramp((24.18-hour)/3.);
        rail+=.208*std::max(ramp(1.-std::abs(hour-8.2)/2.),ramp(1.-std::abs(hour-17.24)/2.85));
    }
};
struct Section {
    const Line* lines=nullptr;
    const Signal* signals=nullptr;
    const float* seconds=nullptr;
};
struct Schedule {
    std::shared_ptr<const xc::Mapping> file;
    Header header{};
    Section parts[3];
    Daily pattern{};
    StreetPlan lanes;
    bool ready()const{return file!=nullptr;}
    bool load(const std::string& root,const uint32_t (&rows)[3],const uint32_t (&nodes)[3]){
        *this=Schedule{};
        auto path=root+"/Activity/Movements.bin";
        if(::access(path.c_str(),F_OK)<0)return errno==ENOENT;
        auto data=std::make_shared<xc::Mapping>();
        constexpr size_t minimum=sizeof(Header)+sizeof(pattern.hour);
        if(!data->load(path,minimum,1ull<<30))return false;
        auto raw=data->data();std::memcpy(&header,raw,sizeof header);
        if(std::memcmp(header.magic,"OSFLOW02",8))return false;
        size_t expected=minimum;
        for(unsigned i=0;i<3;i++){
            if(header.lines[i]!=rows[i]||header.points[i]!=nodes[i]||header.signals[i]<rows[i])return false;
            expected+=rows[i]*sizeof(Line)+header.signals[i]*sizeof(Signal)+nodes[i]*sizeof(float);
        }
        if(expected!=data->size())return false;
        // Protect against truncated copy, a mismatched clock table or
        // incomplete data while developing with an optional activity layer.
        if(crc32(0,raw+sizeof(Header),uInt(expected-sizeof(Header)))!=header.crc)return false;
        std::memcpy(pattern.hour,raw+sizeof(Header),sizeof(pattern.hour));
        for(int k=0;k<4;k++){
            float sum=0;
            for(auto h:pattern.hour[k]){
                if(!(h.flow>0&&h.flow<=2.5f&&h.car>=0&&h.van>=0&&h.rigid>=0&&h.artic>=0&&h.bus>=0&&h.bike>=0&&
                     h.car+h.van+h.rigid+h.artic+h.bus+h.bike<25.f))return false;
                sum+=h.flow;pattern.peak[k]=std::max(pattern.peak[k],h.flow);
            }
            if(!(std::abs(sum-24.f)<.002f))return false;
        }
        const auto* cursor=raw+minimum;
        for(int i=0;i<3;i++){
            auto& p=parts[i];
            p.lines=reinterpret_cast<const Line*>(cursor);cursor+=rows[i]*sizeof(Line);
            p.signals=reinterpret_cast<const Signal*>(cursor);cursor+=header.signals[i]*sizeof(Signal);
            p.seconds=reinterpret_cast<const float*>(cursor);cursor+=nodes[i]*sizeof(float);
            uint32_t count=0;
            for(unsigned j=0;j<rows[i];j++){
                const auto& r=p.lines[j];
                if(r.first!=count||!r.number||r.number>header.signals[i]-count||
                   !r.lanes||r.lanes>4||r.stock>6||r.group>=6||!(r.peak>=0.f&&r.peak<12000.f&&
                    r.metres>39.f&&r.metres<5.e5f&&r.seconds>.05f&&r.seconds<5.e5f&&r.spacing>=0&&r.spacing<=4.f))return false;
                if(r.group<4)for(int k=0;k<r.number;++k){
                    auto& s=p.signals[count+k];
                    if(s.interval>4100||!s.lanes||s.lanes>4)return false;
                }
                count+=r.number;
            }
            if(count!=header.signals[i])return false;
        }
        file=std::move(data);
        return lanes.load(root,*this);
    }
};
struct Mix {
    const Signal& a;
    const Signal& b;
    double u;
    Mix(const Signal* data,const Line& line,double distance)
        :Mix(data,line.number,std::clamp(distance*line.number/line.metres-.5,0.,double(line.number-1))){}
    Mix(const Signal* d,int n,double f):a(d[int(f)]),b(d[std::min(n-1,int(f)+1)]),u(f-std::floor(f)){}
    double weight()const{return (a.weight+(int(b.weight)-a.weight)*u)/65535.;}
    const Signal& at()const{return u<.5?a:b;}
};
}
} // namespace county
