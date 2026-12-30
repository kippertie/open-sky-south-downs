#pragma once
#include "Scene.hpp"
#include "BirdActivityModels.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

namespace activity {

struct Birds {
    using Species=birds::Species;
    struct Group {
        Axis point{},velocity{};
        double bank=0.,effort=0.,fade=0.,clock=0.,season=0.;
        uint32_t seed=0;
        Species role=birds::Buzzard;
        uint8_t count=0;
        bool cue=false;
        Species companion=birds::SpeciesCount;
    };
    struct Actor {
        Axis point{},velocity{};
        double bank=0.,phase=0.,effort=0.,scale=1.;
        uint32_t seed=0;
        Species role=birds::Buzzard;
        bool cue=false;
        unsigned ordinal=172;
    };

private:
    static constexpr double pi=birds::pi,tau=birds::turn,day=86400.;
    static constexpr int width=6000,columns=(gb::east-gb::west)/width,rows=(gb::north-gb::south)/width;
    static constexpr unsigned recordBytes=28,maxAnchors=290000;
    static constexpr double runout=5200.;
    enum Habitat : uint8_t { Coast=1,Wetland=2,Upland=4,Wooded=8,Sea=16 };
    struct Site {
        float x,y,floor,heading,strength;
        uint32_t seed;
        Species role;
        uint8_t habitat;
    };
    struct Clock {
        double now,utc;
        int ordinal;
    };
    struct Profile {
        double speed,period,duration,altitude,wander,range;
        int birds,spread;
    };
    static constexpr Profile schedule[]={
        {12.3,1240.,310.,98.,50.,1420.,  1, 2}, {12.4,980.,300.,115.,52.,1370., 1, 2},
        {14.1,1150.,310.,93.,55.,1300., 2, 3}, {12.8,930.,270.,28.,21.,880., 1, 1},
        {14.0,780.,280.,40.,35.,1450., 2, 8}, {18.5,1040.,290.,24.,22.,1870., 2, 6},
        {18.0,1050.,220.,94.,51.,1950., 7,24}, {17.0,970.,230.,31.,34.,1550., 5,20},
        {12.4,1020.,260.,40.,28.,760., 7,24}, {16.4,880.,237.,44.,28.,990., 2, 9},
        {10.4,650.,220.,11.,13.,480., 2, 6}, {14.8,850.,230.,16.,19.,1040., 3,12},
#include "BirdProfiles.hpp"
    };
    static_assert(sizeof(schedule)/sizeof(schedule[0])==birds::SpeciesCount);
    std::vector<Site> sites;
    std::vector<std::vector<uint32_t>> index;
    static_assert(birds::SpeciesCount<=64);
    std::vector<uint64_t> localSpecies;
    std::array<std::array<uint8_t,12>,birds::SpeciesCount> calendar{};
    std::array<Group,4> cues{};
    unsigned cueCount=0;
    bool observer=false;
    // One immutable value snapshot per owner-thread substep. The scenery
    // worker never instantiates its own convection world for the birds.
    int64_t liftTick=std::numeric_limits<int64_t>::min();
    double liftEpoch=0.,liftEast=0.,liftNorth=0.;
    size_t liftHeight=0;
    int liftOrdinal=0;
    uint32_t liftSeed=0;
    Weather liftWeather{};

    static uint32_t hash(uint32_t seed){return elements::airways::scramble(seed);}
    static double value(uint32_t seed){return double(hash(seed))*(1./4294967296.);}
    static double signedValue(uint32_t seed){return value(seed)*2.-1.;}
    static double smooth(double x){return birds::ease(x);}
    static double flat(Axis a){return std::hypot(a.x,a.y);}
    static Axis heading(double radians){return {std::sin(radians),std::cos(radians),0.};}
    static Axis lateral(Axis a){return {a.y,-a.x,0.};}
    static Axis asAxis(Vec3 a){return {a.x,a.y,a.z};}
    static Vec3 asPoint(Axis a){return {float(a.x),float(a.y),float(a.z)};}
    static double handoff(double x,double y,Species role){
        if(role!=birds::Kite&&role!=birds::Buzzard&&role!=birds::Raven&&role!=birds::Gull&&role!=birds::Jackdaw)return 1.;
        // Life's ridge birds can drift several kilometres downwind in
        // lift before returning to their home strip. Keep the full drift
        // envelope and a sparse transition before normal regional rates.
        double outside=std::max({0.,-x,x-24000.,1300.-y,y-7500.});
        return smooth((outside-4150.)/1550.);
    }
    static bool waterfowl(Species role){
        return role==birds::Pinkfoot||role==birds::Brent||role==birds::Greylag||role==birds::Swan;
    }
    static bool coastFlight(Species role){
        using namespace birds;
        switch(role){
        case Gull:case Gannet:case Oystercatcher:case Curlew:case Tern:case Puffin:case Guillemot:
        case Cormorant:case Kittiwake:return true;
        default:return false;
        }
    }
    static bool seabird(Species role){
        return role==birds::Gannet||role==birds::Puffin||role==birds::Guillemot||role==birds::Kittiwake;
    }
    static bool flightSwirl(Species role){
        return role==birds::Lapwing||role==birds::Rook||role==birds::Jackdaw||role==birds::Goldfinch;
    }
    static uint64_t mask(Species role){return uint64_t(1)<<role;}
    static Clock clock(const Weather& w,double seconds){
        int ordinal=w.ordinal?w.ordinal:172;
        double time=seconds+w.epoch+day*(ordinal-1.);
        double absoluteDay=std::floor((time+day*.5)/day);
        int yearDay=int(absoluteDay-365.*std::floor(absoluteDay/365.))+1;
        return {time,time+day*.5-absoluteDay*day,yearDay};
    }
    static double dayHeight(Clock t,double x,double y){
        // Day length is evaluated for each habitat region. A frozen sun
        // angle for an edit does not freeze the normal activity clock.
        double latitude=std::clamp(50.87+y/111320.,49.,61.)*(pi/180.);
        double longitude=-.55+x/(111320.*std::cos(latitude));
        double tilt=.4091*std::sin(tau*(t.ordinal-80.)/365.);
        double hour=(t.utc-43200.)*(tau/day)+longitude*(pi/180.);
        return std::sin(latitude)*std::sin(tilt)+std::cos(latitude)*std::cos(tilt)*std::cos(hour);
    }
    double seasonal(Species role,int date) const {
        // Interpolate calendar-month centre values, and retain the true
        // zero period for species predominantly absent from Britain.
        constexpr double midpoint[]={15.5,45.,74.5,105.,135.5,166.,196.5,227.5,258.,288.5,319.,349.5};
        int n=int(std::upper_bound(midpoint,midpoint+12,date)-midpoint)-1;
        double a=n<0?midpoint[11]-365.:midpoint[n];
        double b=n==11?midpoint[0]+365.:midpoint[n+1];
        const auto& values=calendar[role];
        double blend=smooth((date-a)/(b-a));
        double va=values[(n+12)%12],vb=values[(n+13)%12];
        return (va+(vb-va)*blend)/255.;
    }
    static double daily(Species role,double sun,double time,double season){
        double daylight=smooth((sun+.066)/.18);
        double lowSun=1.-smooth((sun-.055)/.38);
        double evening=time>43200.?1.:.28;
        switch(role){
        case birds::Kite:
        case birds::Buzzard:return daylight*(.44+.56*smooth((sun-.045)/.48));
        case birds::Pinkfoot:return daylight*(.35+.65*lowSun);
        case birds::Brent:return daylight*(.55+.45*lowSun);
        case birds::Starling:return daylight*(.48+.52*lowSun*evening*season);
        case birds::Pigeon:return daylight*(.64+.36*lowSun);
        case birds::Swallow:return daylight*(.56+.44*smooth(sun/.48));
        case birds::Osprey:case birds::Eagle:case birds::Swift:case birds::Martin:
            return daylight*(.49+.51*smooth((sun-.045)/.52));
        case birds::Greylag:case birds::Swan:case birds::Pheasant:case birds::Rook:case birds::Goldfinch:
            return daylight*(.62+.38*lowSun);
        default:return daylight*(.73+.27*smooth(sun/.47));
        }
    }
    static double stamina(Species role,double seconds,uint32_t seed,double hover,bool orbit){
        double slow=.5+.5*std::sin(seconds*(.64+.22*value(seed+5u))+3.7*value(seed+9u));
        double fast=.5+.5*std::sin(seconds*1.34+.6*value(seed+4u));
        double beat=smooth((.68*slow+.32*fast-(orbit?.65:.33))*(orbit?4.5:3.2));
        double rest=0.,work=1.;
        switch(role){
        case birds::Kite:rest=.035;work=orbit?.26:.64;break;
        case birds::Buzzard:rest=.051;work=orbit?.29:.70;break;
        case birds::Raven:rest=.12;work=orbit?.38:.79;break;
        case birds::Kestrel:rest=.25;work=.86;break;
        case birds::Gull:case birds::Gannet:rest=.063;work=.82;break;
        case birds::Pinkfoot:case birds::Brent:rest=.64;work=.93;break;
        case birds::Starling:rest=.53;work=.91;break;
        case birds::Pigeon:rest=.29;work=.95;break;
        case birds::Swallow:rest=.035;work=.80;break;
        case birds::Oystercatcher:rest=.40;work=.88;break;
        case birds::Heron:case birds::Egret:rest=.36;work=.89;break;
        case birds::Swan:case birds::Greylag:case birds::Mallard:rest=.61;work=.92;break;
        case birds::Osprey:case birds::Eagle:rest=.03;work=orbit?.24:.66;break;
        case birds::Peregrine:case birds::MarshHarrier:case birds::HenHarrier:rest=.12;work=.75;break;
        case birds::Swift:case birds::Martin:case birds::Tern:rest=.036;work=.83;break;
        case birds::Puffin:case birds::Guillemot:rest=.77;work=.91;break;
        case birds::Kingfisher:rest=.58;work=.95;break;
        case birds::Grouse:case birds::Pheasant:rest=.36;work=.96;break;
        case birds::Kittiwake:rest=.10;work=.79;break;
        case birds::Lapwing:case birds::Goldfinch:rest=.21;work=.95;break;
        default:break;
        }
        return std::clamp(rest+(work-rest)*beat+hover*.37,0.,.98);
    }
    static double flightHeading(const Site& site,const Weather& w,const Clock& event,uint32_t seed){
        auto role=site.role;
        if(role==birds::Kestrel&&w.speed>2.6&&w.speed<15.)return w.from+signedValue(seed+85u)*.38;
        if(role==birds::Swan||role==birds::Greylag)return site.heading+(event.utc<43200.?0.:pi)+signedValue(seed+78u)*.68;
        if(waterfowl(role)){
            // Some autumn and spring transits continue through a region.
            // Winter trips are shorter movements between water and forage.
            if(event.ordinal>248&&event.ordinal<305&&value(seed+71u)<.39)return 3.06+.68*signedValue(seed+75u);
            if(event.ordinal>45&&event.ordinal<114&&value(seed+71u)<.39)return .23+.72*signedValue(seed+75u);
            return site.heading+(event.utc<43200.?0.:pi)+signedValue(seed+78u)*.51;
        }
        if((site.habitat&Coast)&&coastFlight(role))
            return site.heading+(value(seed+93u)<.5?0.:pi)+signedValue(seed+76u)*.22;
        return site.heading+signedValue(seed+73u)*.91;
    }
    static Group path(const Site& s,const Weather& w,const Clock& event,double elapsed,double duration,
                      double strength,uint32_t seed){
        const Species role=s.role;
        const auto& p=schedule[role];
        double bearing=flightHeading(s,w,event,seed);
        Axis along=heading(bearing),side=lateral(along),wind=heading(w.from+pi)*std::min(17.,w.speed);
        double speed=p.speed*(1.+.095*signedValue(seed+29u));
        double length=duration*.5;
        bool hover=role==birds::Kestrel&&w.speed>3.2&&w.speed<14.8&&value(seed+210u)<.71;
        bool swirl=role==birds::Starling&&event.utc>48400.&&strength>.57&&value(seed+26u)<.44;
        bool orbit=(role==birds::Kite||role==birds::Buzzard||role==birds::Raven)&&value(seed+42u)<.66;
        if(role==birds::Osprey||role==birds::Eagle)orbit=value(seed+42u)<(role==birds::Eagle?.76:.55);
        if(flightSwirl(role))swirl=value(seed+26u)<(role==birds::Lapwing?.34:.27);
        const bool dart=role==birds::Swift||role==birds::Martin||role==birds::Swallow||role==birds::Goldfinch;
        const bool quarter=role==birds::HenHarrier||role==birds::MarshHarrier;
        const bool flush=role==birds::Pheasant||role==birds::Grouse;
        double vz=p.altitude + p.wander*signedValue(seed+48u);
        if(role==birds::Kestrel&&hover)vz=21.+17.*value(seed+2u);
        if(role==birds::Raven&&(s.habitat&Upland))vz+=47.;
        if(role==birds::Pinkfoot&&(event.ordinal>253&&event.ordinal<306)&&value(seed+59u)<.29)vz+=120.;
        double p0=tau*value(seed+31u),p1=tau*value(seed+13u);
        auto evaluate=[&](double t){
            double cross=std::sin(p0+t*(dart?.145:quarter?.036:.050));
            double boost=std::sin(p1+t*.039);
            double height=vz+(.21*p.wander+2.)*boost;
            Axis pos{};
            if(orbit||swirl){
                double radius=(swirl?75.:103.)+(swirl?34.:81.)*value(seed+8u);
                double dir=value(seed+44u)<.5?-1.:1.;
                double wag=swirl?.34*std::sin(t*.071+p1):.035*std::sin(t*.041+p1);
                double angle=p0+dir*t*speed/radius+wag;
                double spread=swirl?1.+.22*std::sin(p1+t*.06):1.;
                double shift=.16*t+std::pow(t/length,3)*length*2.22;
                pos=along*(shift+radius*std::sin(angle)*spread)+side*(radius*.81*std::cos(angle)*spread);
                height+= (swirl?4.:12.)*std::cos(angle+p1);
            }else{
                double advance=speed*t;
                if(hover){
                    double width=12.2,stop=22.*signedValue(seed+18u);
                    advance-=speed*.984*width*std::tanh((t-stop)/width);
                }
                double amplitude=role==birds::Swallow?20.:role==birds::Gannet?49.:43.;
                if(quarter){
                    advance-=speed*.15*18.*std::sin(t/18.+p0);
                    amplitude=111.;
                    height+=7.8*cross;
                }
                if(flush){
                    double phase=.5+t/(2.*length);
                    amplitude=11.;
                    advance+=11.*std::sin(pi*phase);
                    height+=16.*std::sin(pi*std::pow(std::clamp(phase,0.,1.),.52));
                }
                if(role==birds::Kingfisher)amplitude=14.;
                if(role==birds::Swift)amplitude=30.;
                if(role==birds::Peregrine){
                    double dip=std::exp(-std::pow((t-21.*std::sin(p1))/21.,2.));
                    height-=34.*dip;
                    advance+=166.*std::tanh((t-21.*std::sin(p1))/21.);
                    amplitude=69.;
                }
                double turn=amplitude*cross;
                pos=along*advance+side*turn;
                if(role==birds::Gannet||role==birds::Oystercatcher)height+=3.7*cross;
                if(role==birds::Puffin||role==birds::Guillemot)height+=1.3*cross;
                if(role==birds::Goldfinch)height+=2.9*std::sin(t*1.59+p1);
                if(role==birds::Lapwing)height+=6.7*std::sin(t*.22+p1);
                if(role==birds::Tern||role==birds::Kittiwake)height+=6.2*std::sin(t*.13+p1);
            }
            pos=pos+wind*(hover?.019:(orbit||swirl)?.19:.32)*t;
            return Axis{s.x+pos.x,s.y+pos.y,s.floor+height};
        };
        auto a=evaluate(elapsed-.20),b=evaluate(elapsed),c=evaluate(elapsed+.20);
        Axis v=(c-a)*2.5,accel=(c+a-b*2.)*25.;
        double sideAcceleration=accel.dot(lateral(v).unit());
        double bank=std::clamp(std::atan(sideAcceleration/9.80665),-.78,.78);
        double hovering=hover?1.-smooth(flat(v)/9.):0.;
        // The apparent face points into the wind during the kestrel's
        // nearly stationary hover. A tiny forward airspeed keeps its
        // facing defined even when the ground track briefly reverses.
        if(hover&&flat(v)<3.)v=along*3.+Axis{0.,0.,v.z};
        double effort=stamina(role,elapsed,seed,hovering,orbit);
        double fade=smooth((elapsed+length)/9.)*smooth((length-elapsed)/11.);
        int count=p.birds+int(p.spread*value(seed+205u));
        if(role==birds::Starling&&swirl)count+=13+int(20.*value(seed+206u));
        if((role==birds::Starling||role==birds::Pigeon)&&strength<.60)count=(count+1)/2;
        if(flightSwirl(role)&&swirl)count+=5+int(12.*value(seed+206u));
        if((role==birds::Kite||role==birds::Buzzard||role==birds::Raven)&&value(seed+80u)<.53)count=1;
        return {b,v,bank,effort,fade,event.now+elapsed,strength,seed,role,uint8_t(count),false};
    }
    static bool clearTerrain(const Land& land,Actor& a){
        double x=a.point.x,y=a.point.y;
        if(a.point.z>1690.)return true;
        if(seabird(a.role)&&land.region&&land.region->country&&
           land.region->country->nationalCover(x,y)!=0)return false;
        double floor=land.height(x,y);
        const auto type=land.surface(x,y);
        const auto ahead=a.point+a.velocity*.70;
        const double terrain=std::max(floor,land.height(ahead.x,ahead.y)-5.);
        const double surface=land.cover(x,y,0.);
        const double canopy=type==FieldSurface::Wood?std::max(24.,surface):
                            type==FieldSurface::Built?std::max(15.,surface):surface;
        double clearance=std::max(4.,canopy+3.4);
        double need=terrain+clearance-a.point.z;
        if(a.role==birds::Kingfisher&&need>13.)return false;
        const double shoulder=std::min(22.,5.+birds::anatomy[a.role].span*6.);
        if(need>=shoulder)a.point.z+=need;
        else if(need>-shoulder)a.point.z+=(need+shoulder)*(need+shoulder)/(4.*shoulder);
        return std::isfinite(a.point.z);
    }
    static Actor member(const Group& g,unsigned n){
        Species role=g.role;
        uint32_t key=hash(g.seed+n*0x936c1977u);
        if(n&&g.companion<birds::SpeciesCount&&value(key+729u)<.28)role=g.companion;
        Axis forward{g.velocity.x,g.velocity.y,0};
        forward=forward.unit();
        Axis side=lateral(forward);
        double longitudinal=0.,across=0.,altitude=0.;
        double swell=std::sin(g.clock*.20+tau*value(g.seed+207u));
        const double ordinal=double(n);
        const double seedPhase=tau*value(key+22u);
        const double propagation=std::sin(g.clock*.81-.54*ordinal+seedPhase*.24);
        if(waterfowl(g.role)){
            // Pairwise stagger makes a loose V or asymmetric skein. The
            // leading bird does not receive a formation offset.
            if(n){
                double row=double((n+1)/2),sign=n%2?1.:-1.;
                double rake=5.25+.58*sign*signedValue(g.seed+61u);
                longitudinal=-row*9.1+1.59*signedValue(key+5u)+.84*propagation;
                across=sign*(row*rake+1.20*signedValue(key+8u)+.69*propagation);
                altitude=.86*std::sin(seedPhase)-.071*row;
                if(g.role==birds::Swan){across*=1.56;longitudinal*=1.48;}
            }
        }else if(n){
            double wide=role==birds::Starling?3.75:role==birds::Swallow?4.7:role<=birds::Kestrel?12.:7.5;
            if(role==birds::Goldfinch||role==birds::Martin)wide=3.9;
            if(role==birds::Rook||role==birds::Jackdaw)wide=4.95;
            if(role==birds::Puffin||role==birds::Guillemot)wide=5.5;
            double density=wide*std::sqrt(ordinal)*(1.+.13*swell);
            double angle=2.399963229728653*ordinal+.27*std::sin(g.clock*.44+seedPhase);
            across=density*std::sin(angle);
            longitudinal=.78*density*std::cos(angle)-.9*ordinal;
            altitude=(role==birds::Starling?.48:1.11)*density*std::sin(seedPhase)*.26+propagation*.69;
        }
        Axis p=g.point+forward*longitudinal+side*across+Axis{0.,0.,altitude};
        Axis v=g.velocity+side*(n?1.05*propagation:0.);
        double rate=birds::anatomy[role].rate*(1.+.073*signedValue(key+90u));
        double phase=std::remainder(tau*rate*g.clock+seedPhase+.18*ordinal,tau);
        double power=std::clamp(g.effort*(1.+.22*signedValue(key+53u))+.055*propagation,0.015,.98);
        double variation=1.+.11*signedValue(key+39u);
        const auto date=std::floor((g.clock+day*.5)/day);
        const unsigned dateOrdinal=unsigned(date-365.*std::floor(date/365.))+1;
        if(role>=birds::originalSpecies)variation=birds::physique(role,birds::appearance(role,key,dateOrdinal));
        return {p,v,g.bank+(n?.067*propagation:0.),phase,power,variation*birds::anatomy[role].span,key,role,g.cue,dateOrdinal};
    }
    static double lookScale(const Scene& s){return std::clamp(double(s.cam.tanH)/.8391,.14,1.21);}
    static bool visible(const Scene& s,const Actor& a,double scale,double& distance){
        Axis v=a.point-asAxis(s.cam.eye);
        distance=v.length();
        double range=schedule[a.role].range/std::sqrt(scale);
        if(distance<1.0||distance>range)return false;
        double depth=v.dot(asAxis(s.cam.front));
        if(depth<.82)return false;
        double h=depth*s.cam.tanH;
        return std::abs(v.dot(asAxis(s.cam.right)))<=h+2.1&&
               std::abs(v.dot(asAxis(s.cam.up)))<=h/std::max(.5,s.rig.aspect)+2.1;
    }
    static void model(Scene& s,const Actor& a,double range,double optical){
        double pixels=range*optical/a.scale;
        int detail=birds::viewingTier(pixels,s.detailedTraffic);
        double heading=std::atan2(a.velocity.x,a.velocity.y);
        double pitch=std::atan2(a.velocity.z,std::max(2.9,flat(a.velocity)))*.62+.042;
        auto begin=s.moving.size();
        birds::Frame frame{a.point-asAxis(s.cam.eye),heading,std::clamp(pitch,-.36,.38),a.bank,a.scale};
        birds::Shape shape{s.moving,frame,{s.cam.sun.x,s.cam.sun.y,s.cam.sun.z}};
        shape.enamel=true;
        birds::Gesture gesture{a.phase,a.effort,a.bank,pitch,0.,.22*signedValue(a.seed+81u)+.25*a.bank,0.};
        if(a.role==birds::Peregrine||a.role==birds::Tern)gesture.fold=.24*smooth((-pitch-.07)/.23);
        if(a.role==birds::Grouse||a.role==birds::Pheasant)gesture.legs=.38*smooth((pitch-.09)/.38);
        birds::posed(shape,a.role,detail,gesture,a.seed,a.ordinal,s.cam.sun.z,value(a.seed+89u));
        float kind=elements::closePlumeTag();
        for(size_t i=begin;i<s.moving.size();++i)s.moving[i].kind=kind;
    }
    static int cell(double v,int origin){return int(std::floor((v-origin)/width));}
    uint64_t supported(double east,double north)const{
        int x=cell(east,gb::west),y=cell(north,gb::south);
        if(x<0||x>=columns||y<0||y>=rows)return 0;
        return localSpecies[y*columns+x];
    }

public:
    bool ready()const{return !sites.empty();}

    bool load(const std::string& root){
        static_assert(sizeof(float)==4&&std::numeric_limits<float>::is_iec559);
        std::ifstream file(root+"/Activity/BirdsHabitat.bin",std::ios::binary);
        auto u32=[](const unsigned char* p){
            return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
        };
        auto real=[&](const unsigned char* p){
            uint32_t bits=u32(p);float value=0.f;std::memcpy(&value,&bits,4);return value;
        };
        unsigned char header[24];
        if(!file.read(reinterpret_cast<char*>(header),sizeof(header))||std::memcmp(header,"OSABRD01",8)||
           u32(header+12)!=recordBytes||u32(header+20)!=12)return false;
        uint32_t count=u32(header+8);
        uint32_t speciesCount=u32(header+16);
        if(!count||count>maxAnchors||(speciesCount!=birds::originalSpecies&&speciesCount!=birds::SpeciesCount))return false;
        decltype(calendar) dates{};
        for(unsigned i=0;i<speciesCount;++i){
            auto& month=dates[i];
            if(!file.read(reinterpret_cast<char*>(month.data()),month.size())||
               *std::max_element(month.begin(),month.end())<100)return false;
        }
        std::vector<Site> next;next.reserve(count);
        std::vector<std::vector<uint32_t>> bins(columns*rows);
        std::vector<uint64_t> habitat(columns*rows);
        for(uint32_t n=0;n<count;++n){
            unsigned char row[recordBytes];
            if(!file.read(reinterpret_cast<char*>(row),sizeof(row)))return false;
            Site s{real(row),real(row+4),real(row+8),real(row+12),real(row+16),u32(row+20),Species(row[24]),row[25]};
            if(!std::isfinite(s.x+s.y+s.floor+s.heading+s.strength)||!gb::contains(s.x,s.y)||
               s.floor< -190.||s.floor>1450.||std::abs(s.heading)>3.142||s.strength<.15||s.strength>1.||
               !s.seed||s.role>=speciesCount||s.habitat>31||row[26]||row[27])return false;
            int x=cell(s.x,gb::west),y=cell(s.y,gb::south);
            if(x<0||x>=columns||y<0||y>=rows)return false;
            bins[y*columns+x].push_back(n);
            habitat[y*columns+x]|=mask(s.role);
            next.push_back(s);
        }
        if(file.peek()!=std::char_traits<char>::eof())return false;
        sites.swap(next);index.swap(bins);localSpecies.swap(habitat);calendar=dates;
        cueCount=0;liftTick=std::numeric_limits<int64_t>::min();
        return true;
    }

    template<class Visitor>
    void nearby(double east,double north,double radius,const Weather& weather,double seconds,
                bool fromObserver,Visitor visit)const{
        double elapsed=seconds+weather.epoch;
        if(!ready()||!std::isfinite(east+north+radius+elapsed)||std::abs(elapsed)>1.e8||radius<=0.||radius>16800.||
           east<gb::west-60000||east>gb::east+60000||north<gb::south-60000||north>gb::north+60000)return;
        Clock now=clock(weather,seconds);
        double dayLevel=dayHeight(now,east,north);
        if(dayLevel<-.132)return;
        double breadth=radius+runout;
        int left=std::max(0,cell(east-breadth,gb::west)),right=std::min(columns-1,cell(east+breadth,gb::west));
        int bottom=std::max(0,cell(north-breadth,gb::south)),top=std::min(rows-1,cell(north+breadth,gb::south));
        double range2=radius*radius,wide2=breadth*breadth;
        std::array<double,birds::SpeciesCount> seasons{};
        for(unsigned r=0;r<seasons.size();++r)seasons[r]=seasonal(Species(r),now.ordinal);
        for(int j=bottom;j<=top;++j)for(int i=left;i<=right;++i)for(auto n:index[j*columns+i]){
            const auto& site=sites[n];
            double x=site.x-east,y=site.y-north;
            if(x*x+y*y>wide2||seasons[site.role]<.025)continue;
            double localProbability=fromObserver?1.:handoff(site.x,site.y,site.role);
            if(localProbability<=0.)continue;
            const auto& p=schedule[site.role];
            uint32_t key=hash(site.seed+uint32_t(weather.seed)*0xe08d221du);
            double period=p.period*(1.+.20*signedValue(key+3u));
            double initial=value(key+4u)*period;
            int64_t slot=int64_t(std::llround((now.now-initial)/period));
            uint32_t seed=hash(key+uint32_t(slot)*0x9f4c2d7bu);
            double event=slot*period+initial+period*.105*signedValue(seed+1u);
            double diff=now.now-event;
            double duration=p.duration*(1.+.28*signedValue(seed+2u));
            if(std::abs(diff)*2.>=duration)continue;
            Clock when=clock(weather,seconds-diff);
            double season=when.ordinal==now.ordinal?seasons[site.role]:seasonal(site.role,when.ordinal);
            double sun=dayHeight(when,site.x,site.y);
            double light=daily(site.role,sun,when.utc,season);
            double shelter=1.-.58*smooth((weather.speed-11.)/11.);
            if(seabird(site.role)||site.role==birds::Gull)shelter=1.-.32*smooth((weather.speed-16.)/12.);
            double disturbance=weather.pattern==fronts::Thunder?.57:weather.pattern==fronts::Drizzle?.78:1.;
            if(value(seed+5u)>site.strength*light*season*shelter*disturbance*localProbability)continue;
            Group a=path(site,weather,when,diff,duration,season,seed);
            double dx=a.point.x-east,dy=a.point.y-north;
            if(dx*dx+dy*dy>range2||a.fade<.08)continue;
            if(!fromObserver&&handoff(a.point.x,a.point.y,a.role)<=0.)continue;
            if(a.role>=birds::originalSpecies&&a.count>=3&&value(seed+1021u)<.57){
                Species companion=birds::SpeciesCount;
                if(a.role==birds::Rook)companion=birds::Jackdaw;
                if(a.role==birds::Jackdaw)companion=birds::Rook;
                if(a.role==birds::Martin)companion=birds::Swallow;
                if(a.role==birds::Greylag)companion=birds::Pinkfoot;
                if(companion<birds::SpeciesCount&&seasons[companion]>.28&&
                   (fromObserver||handoff(a.point.x,a.point.y,companion)>0.)&&
                   (supported(site.x,site.y)&mask(companion)))a.companion=companion;
            }
            visit(a);
        }
    }

    template<class Visitor>
    void participants(const Land& land,const Group& group,Visitor visit)const{
        for(unsigned n=0;n<group.count;++n){
            auto a=member(group,n);
            if(clearTerrain(land,a))visit(a);
        }
    }

    // Invoke on the owner thread after the atmosphere and camera are set.
    // The same snapshot routine works in live flight and observe scrubbing.
    void sampleLift(const Scene& s,double seconds,bool fromObserver=false){
        const bool newMode=observer!=fromObserver;
        observer=fromObserver;
        if(!ready()||s.land.z.empty()||!std::isfinite(seconds)||std::abs(seconds)>1.e8){cueCount=0;return;}
        const auto& w=s.atmosphere;
        auto now=clock(w,seconds);
        const Axis eye=asAxis(s.cam.eye);
        if(dayHeight(now,eye.x,eye.y)<.14||(!w.day&&w.thermal<.68)||
           w.pattern==fronts::Thunder||(!observer&&handoff(eye.x,eye.y,birds::Buzzard)<=0.)){
            cueCount=0;liftTick=std::numeric_limits<int64_t>::min();return;
        }
        // Spatial bins and fixed heights prevent an aircraft's camera or
        // zoom from dragging a visible cue through its source thermal.
        double east=1200.*std::floor(eye.x/1200.)+600.,north=1200.*std::floor(eye.y/1200.)+600.;
        if(!gb::contains(east,north,1.)){cueCount=0;return;}
        constexpr double levels[]={285.,470.,730.,1040.,1390.,1750.};
        size_t height=0;
        while(height+1<std::size(levels)&&eye.z>.5*(levels[height]+levels[height+1]))++height;
        auto tick=int64_t(std::floor(8.*seconds));
        const auto& old=liftWeather;
        if(!newMode&&tick==liftTick&&height==liftHeight&&east==liftEast&&north==liftNorth&&
           liftOrdinal==w.ordinal&&liftSeed==w.seed&&liftEpoch==w.epoch&&
           old.speed==w.speed&&old.from==w.from&&old.day==w.day&&old.thermal==w.thermal&&
           old.forcingKey()==w.forcingKey()&&old.temperatureBias==w.temperatureBias&&old.fieldSources==w.fieldSources&&
           old.mixingDepth==w.mixingDepth&&old.frontKm==w.frontKm&&old.shearMS==w.shearMS&&
           old.cloudBaseMSL==w.cloudBaseMSL&&old.heating==w.heating&&old.moisture==w.moisture&&
           old.pattern==w.pattern&&old.coverage==w.coverage&&old.severity==w.severity&&old.development==w.development)return;
        liftTick=tick;liftHeight=height;liftEast=east;liftNorth=north;liftOrdinal=w.ordinal;liftSeed=w.seed;liftEpoch=w.epoch;
        liftWeather=w;cueCount=0;
        const double sampledSeconds=tick*.125;
        const Clock sampled=clock(w,sampledSeconds);
        const size_t first=height>0?height-1:height;
        const size_t last=std::min(std::size(levels)-1,height+1);
        std::vector<soaring::ThermalCore> upward;
        for(size_t i=first;i<=last;++i){
            double z=levels[i];
            if(std::abs(z-eye.z)>1000.)continue;
            soaring::thermalCores(s.land,w,sampledSeconds,z,east,north,2250.,upward);
            for(auto c:upward){
                if(cueCount==cues.size())return;
                if(c.lift<.89||c.remaining<27.||(!observer&&handoff(c.x,c.y,birds::Buzzard)<=0.))continue;
                double ground=s.land.height(c.x,c.y);
                if(z<ground+110.||z>ground+990.)continue;
                uint32_t id=hash(c.id*0x9b19b353u+4813u);
                size_t band=0;
                double selected=ground+145.+value(id+1u)*582.;
                while(band+1<std::size(levels)&&selected>.5*(levels[band]+levels[band+1]))++band;
                bool repeated=false;
                for(unsigned n=0;n<cueCount;++n)repeated|=cues[n].seed==id;
                if(i!=band||repeated||value(id+2u)>(w.day?.58:.41))continue;
                const uint64_t nearby=supported(c.x,c.y);
                Species role=birds::SpeciesCount;
                if(nearby&(mask(birds::Kite)|mask(birds::Buzzard)|mask(birds::Raven)))
                    role=(nearby&mask(birds::Kite))&&value(id+3u)<.41?birds::Kite:
                         (nearby&mask(birds::Buzzard))?birds::Buzzard:birds::Raven;
                else if(nearby&mask(birds::Eagle))role=birds::Eagle;
                else if((nearby&mask(birds::Osprey))&&seasonal(birds::Osprey,sampled.ordinal)>.40)role=birds::Osprey;
                if(role==birds::SpeciesCount)continue;
                // Gain altitude over several complete turns. The turn
                // extends through the bent column and ends before it resets
                // to a new flight lower in the next climb.
                double cycle=sampled.now+122.*value(id+5u);
                cycle-=122.*std::floor(cycle/122.);
                double climb=std::clamp(.44*c.lift,.42,1.32);
                double altitude=z+(cycle-61.)*climb;
                soaring::ThermalCore higher{};
                if(!soaring::thermalColumn(s.land,w,sampledSeconds,c,&altitude,1,&higher)||higher.lift<.74)continue;
                double direction=value(id+6u)<.5?-1.:1.,speed=schedule[role].speed;
                double orbitRadius=54.+42.*value(id+4u);
                double radius=std::min(orbitRadius,std::max(38.,higher.radius*.64));
                double arc=direction*sampledSeconds*speed/orbitRadius+tau*value(id+7u);
                Axis radial=heading(arc);
                Axis point{higher.x+radial.x*radius,higher.y+radial.y*radius,altitude};
                Axis velocity=lateral(radial)*(speed*direction*radius/orbitRadius)+heading(w.from+pi)*std::min(7.,.42*w.speed);
                velocity.z=climb;
                double bank=std::atan(speed*speed/(9.80665*radius))*direction;
                double fade=smooth((c.lift-.82)/.64)*smooth((c.remaining-25.)/35.)*
                            smooth(cycle/8.)*smooth((122.-cycle)/13.);
                if(fade<.12)continue;
                cues[cueCount++]={point,velocity,bank,.055,fade,sampled.now,.75,id,role,
                                  uint8_t(value(id+8u)>.77?2:1),true};
            }
        }
    }

    void draw(Scene& s,double seconds)const{
        if(!ready()||s.land.z.empty())return;
        double optical=lookScale(s);
        double range=std::min(4500.,2050./std::sqrt(optical));
        size_t first=s.moving.size();
        unsigned visibleBirds=0;
        auto drawGroup=[&](const Group& group){
            if(group.fade<.12||visibleBirds>=160)return;
            double reach=schedule[group.role].range/std::sqrt(optical)+147.;
            if((group.point-asAxis(s.cam.eye)).length()>reach)return;
            for(unsigned n=0;n<group.count;++n){
                Actor a=member(group,n);double distance=0.;
                if(!observer&&handoff(a.point.x,a.point.y,a.role)<=0.)continue;
                if(!visible(s,a,optical,distance)||!clearTerrain(s.land,a)||!visible(s,a,optical,distance))continue;
                model(s,a,distance,optical);
                if(++visibleBirds>=160||s.moving.size()-first>42000)return;
            }
        };
        if(std::abs(double(liftTick)*.125-seconds)<.18)for(unsigned n=0;n<cueCount;++n)drawGroup(cues[n]);
        nearby(s.cam.eye.x,s.cam.eye.y,range,s.atmosphere,seconds,observer,[&](const Group& a){
            if(s.moving.size()-first<42000)drawGroup(a);
        });
    }

    unsigned liftGroups()const{return cueCount;}
    const Group& liftGroup(unsigned index)const{return cues[index];}
};

} // namespace activity
