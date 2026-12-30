#pragma once
#include "Scene.hpp"
#include "AirModels.hpp"
#include "TrafficAircraft.hpp"
#include "Conspicuity.hpp"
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

// A generalized traffic database. Each row describes one statistically
// supported flow and its eight UTC rates. Flight poses are generated wholly
// in simulation time, with no source tracks or real aircraft identities.
struct Air {
    enum Role : uint8_t { HighWing, LowWing, Turboprop, Jet, Widebody };
    enum Mode : uint8_t { Through, Approach, Departure, Rural };

    struct Track {
        Axis point{}, direction{};
        double speed=0., rise=0., bank=0., fade=0., age=0., arrivalDistance=0., departureDistance=0.;
        uint32_t serial=0;
        Role role=Jet;
        Mode mode=Through;
    };

private:
    struct Flow {
        float x=0.,y=0.,z=0.,bearing=0.,speed=0.,rise=0.,half=0.,spread=0.,mix=0.;
        std::array<float,8> rate{};
        std::array<std::array<float,8>,4> seasons{};
        uint32_t stream=0;
        uint32_t directionStream=0;
        Role role=Jet;
        Mode mode=Through;
        uint8_t end=0;
        double dx=0.,dy=0.,peak=0.;
    };
    static constexpr int grid=24000;
    static constexpr int west=gb::west-72000,south=gb::south-72000;
    static constexpr int columns=(gb::east-gb::west+144000+grid-1)/grid;
    static constexpr int rows=(gb::north-gb::south+144000+grid-1)/grid;
    static constexpr int recordBytes=76;
    static constexpr int studyBytes=176;
    static constexpr unsigned maxFlows=24000;
    static constexpr double daySeconds=86400.,bandSeconds=10800.;
    std::vector<Flow> flows;
    std::vector<std::vector<uint32_t>> index;
    uint32_t baseCount=0;

    static double eased(double q) {
        q=std::clamp(q,0.,1.);
        return q*q*(3.-2.*q);
    }
    static uint32_t hash(uint32_t value) {
        return elements::airways::scramble(value);
    }
    static double random(uint32_t key) {
        return double(hash(key))*(1./4294967296.);
    }
    static int cell(double coordinate,int origin) {
        return int(std::floor((coordinate-origin)/grid));
    }
    static uint32_t u32(const unsigned char* p){
        return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
    }
    static float real(const unsigned char* p){
        auto bits=u32(p);
        float f=0.f;std::memcpy(&f,&bits,sizeof(f));
        return f;
    }
    template<size_t N>
    static void fingerprint(uint32_t& hash,const unsigned char (&bytes)[N]){
        for(auto c:bytes)hash=(hash^c)*16777619u;
    }
    static void geometry(Flow& a,const unsigned char* row){
        a.x=real(row);a.y=real(row+4);a.z=real(row+8);a.bearing=real(row+12);
        a.speed=real(row+16);a.rise=real(row+20);a.half=real(row+24);a.spread=real(row+28);a.mix=real(row+32);
    }
    static void spatial(Flow& a,uint32_t n,std::vector<std::vector<uint32_t>>& ranges){
        a.dx=std::sin(a.bearing);a.dy=std::cos(a.bearing);
        const double padx=a.half*(std::abs(a.dx)+.09)+a.spread*(std::abs(a.dy)+.09)+2100.;
        const double pady=a.half*(std::abs(a.dy)+.09)+a.spread*(std::abs(a.dx)+.09)+2100.;
        int left=std::clamp(cell(a.x-padx,west),0,columns-1);
        int right=std::clamp(cell(a.x+padx,west),0,columns-1);
        int bottom=std::clamp(cell(a.y-pady,south),0,rows-1);
        int top=std::clamp(cell(a.y+pady,south),0,rows-1);
        for(int y=bottom;y<=top;++y)for(int x=left;x<=right;++x)ranges[y*columns+x].push_back(n);
    }
    static bool light(Role role) {return role<=LowWing;}
    static double period(const Flow& flow) {
        return 3600./(1.42*flow.peak);
    }
    static double rateAt(const Flow& flow,double utc,int ordinal) {
        double time=utc-daySeconds*std::floor(utc/daySeconds);
        double band=time/bandSeconds-.5;
        int base=int(std::floor(band));
        double blend=eased(band-base);
        int index=(base+8)%8;
        auto hour=[&](const auto& rate){return rate[index]+blend*(rate[(index+1)%8]-rate[index]);};
        if(flow.mode<=Approach)return hour(flow.rate);
        if(!ordinal)return hour(flow.seasons[2]);
        double date=std::floor(utc/daySeconds);
        date-=365.*std::floor(date/365.);
        constexpr double centres[]={15.,104.,195.,287.};
        int n=int(std::upper_bound(centres,centres+4,date)-centres)-1;
        double start=n<0?centres[3]-365.:centres[n];
        double end=n==3?centres[0]+365.:centres[n+1];
        double w=eased((date-start)/(end-start));
        double earlier=hour(flow.seasons[(n+4)%4]),later=hour(flow.seasons[(n+5)%4]);
        return earlier+w*(later-earlier);
    }
    static double trafficScale(int level,const Flow& flow) {
        if(level==0)return light(flow.role)?0.:.78;
        constexpr double factors[]={0.,.55,1.,1.4};
        return factors[std::clamp(level,0,3)];
    }
    static bool activeDirection(const Flow& flow,const Weather& w) {
        if(flow.mode==Through||flow.mode==Rural)return true;
        if(flow.end==2)return std::cos(w.from-flow.bearing)*w.speed>=-5.5;
        // Paired reciprocal records have the same slot and class selection.
        // One operates at a time even in calm or crosswind conditions.
        constexpr double pi=3.141592653589793;
        double bearing=flow.bearing-(flow.end==1?pi:0.);
        double into=std::cos(w.from-bearing)*w.speed;
        bool first=std::abs(into)<1.25?(hash(flow.directionStream?flow.directionStream:flow.stream)&1u)==0:into>0.;
        return flow.end==(first?0:1);
    }
    static Track place(const Flow& f,uint32_t serial,double elapsed,double now) {
        double variation=random(serial+1)*2.-1.;
        double heading=f.bearing+((f.mode==Approach||f.mode==Departure)?0.:.084*variation);
        Axis along{std::sin(heading),std::cos(heading),0.};
        Axis side{along.y,-along.x,0.};
        double speed=f.speed*(1.+(f.mode==Approach?.06:.09)*(random(serial+2)*2.-1.));
        double progress=elapsed*speed;
        double lifetime=double(f.half)/speed;
        double lateral=f.spread*(random(serial+3)*2.-1.);
        Track a{};
        a.point={f.x,f.y,f.z};
        a.direction=along;
        a.speed=speed;
        a.serial=serial;
        a.age=now;
        a.role=f.role;
        a.mode=f.mode;
        if(f.mode==Approach){
            // A slight deceleration leaves a constant-gradient final in
            // 3-D. The primary axis comes from the runway thresholds.
            double brake=5.5;
            progress-=.5*brake*elapsed*elapsed/lifetime;
            progress+=.5*brake*lifetime;
            progress=std::clamp(progress,-double(f.half),double(f.half));
            a.speed=speed-brake*elapsed/lifetime;
            a.point=a.point+along*progress+side*lateral;
            a.point.z+=f.rise*progress;
            a.rise=f.rise*a.speed;
            a.arrivalDistance=10075.-progress;
            double mix=random(serial+4)*100.;
            int coded=int(f.mix);
            if(mix<coded/1000)a.role=Widebody;
            else if(mix<coded/1000+coded%1000)a.role=Turboprop;
            a.fade=eased((elapsed+lifetime)/15.)*eased((lifetime-elapsed)/8.);
            return a;
        }
        if(f.mode==Departure){
            // An airborne climb from the public runway axis, with a
            // smooth, modest fan as the aircraft accelerates away.
            const double u=std::clamp(.5+.5*elapsed/lifetime,0.,1.);
            const double travelled=2.*f.half*(.82*u+.18*u*u);
            const double turn=(light(f.role)?440.:1920.)*(random(serial+12)*2.-1.);
            const double s=travelled/(2.*f.half);
            const double drift=lateral*(.03+.97*s)+turn*s*s*s;
            a.point=a.point+along*(travelled-f.half)+side*drift;
            Axis tangent=along+side*((.97*lateral+3.*turn*s*s)/(2.*f.half));
            a.direction=tangent.unit();
            a.speed=speed*(.82+.36*u)*tangent.length();
            a.bank=std::atan(6.*turn*s*a.speed*a.speed/(4.*f.half*f.half*9.80665));
            double grade=f.rise*(1.+.13*(random(serial+14)*2.-1.));
            a.point.z+=f.rise*(travelled-f.half)+(grade-f.rise)*travelled;
            a.rise=grade*speed*(.82+.36*u);
            a.departureDistance=travelled;
            if(!light(f.role)){
                double mix=random(serial+4)*100.;
                const int coded=int(f.mix);
                if(mix<coded/1000)a.role=Widebody;
                else if(mix<coded/1000+coded%1000)a.role=Turboprop;
            }
            a.fade=eased((elapsed+lifetime)/5.)*eased((lifetime-elapsed)/12.);
            return a;
        }
        // Fly a continuous, broad bend. Motion, bank and pointing use the
        // derivatives of the same path and do not depend on frame rate.
        constexpr double pi=3.141592653589793;
        double bend=(light(f.role)?730.:1930.)*(2.*random(serial+5)-1.);
        double phase=(progress/f.half)*pi*.85;
        double dPhase=pi*.85/f.half;
        a.point=a.point+along*progress+side*(lateral+bend*std::sin(phase));
        Axis derivative=along+side*(bend*dPhase*std::cos(phase));
        a.direction=derivative.unit();
        a.speed=speed*derivative.length();
        a.bank=std::atan(-bend*dPhase*dPhase*speed*speed*std::sin(phase)/9.80665);
        double spread=light(f.role)?185.:f.z>=7900.?340.:f.z>=3100.?220.:120.;
        a.point.z+=spread*(random(serial+6)*2.-1.);
        double flatten=light(f.role)?123.:185.;
        double transit=std::tanh(elapsed/flatten);
        a.point.z+=f.rise*flatten*transit;
        a.rise=f.rise*(1.-transit*transit);
        if(f.role>=Jet){
            // Generic airport vectors retain clear separation from very
            // low gliding. Observed low finals use runway-aligned paths.
            const double minimum=f.z<1800.?960.:1490.;
            if(a.point.z<minimum){a.point.z=minimum;a.rise=0.;}
        }
        a.fade=eased((elapsed+lifetime)/25.)*eased((lifetime-elapsed)/27.);
        return a;
    }
    static bool separated(const Land& land,Track& track) {
        if(track.point.z>1850.)return true;
        double floor=land.contactHeight(track.point.x,track.point.y);
        if(track.mode==Approach)return track.point.z>floor+17.;
        if(track.mode==Departure)return track.point.z>floor+(light(track.role)?28.:31.);
        auto before=track.point-track.direction*460.;
        auto after=track.point+track.direction*460.;
        double first=land.height(before.x,before.y),last=land.height(after.x,after.y);
        double margin=light(track.role)?144.:205.;
        floor=std::max(floor,.5*(first+last))+margin;
        double need=floor-track.point.z;
        // The coarse surveyed flight levels are kept unless nearby terrain
        // requires additional clearance. The shoulder avoids an abrupt
        // pitch change as an aircraft crosses a higher ridge.
        constexpr double shoulder=82.;
        if(need>-shoulder){
            if(need>=shoulder)track.point.z+=need;
            else track.point.z+=(need+shoulder)*(need+shoulder)/(4.*shoulder);
            double grade=std::clamp((last-first)/920.,-.09,.09);
            double blend=std::clamp(.5+.5*need/shoulder,0.,1.);
            track.rise+=(track.speed*grade-track.rise)*blend;
        }
        return true;
    }
    static double scale(const Track& a) {
        return 1.+.16*(random(a.serial+11)-.5);
    }
    static airside::commercial::Family type(const Track& a){
        return airside::commercial::choose(a.role==Turboprop,a.role==Widebody,a.serial);
    }
    static airside::commercial::Setting setting(const Track& a){
        return airside::commercial::setting(type(a),a.mode==Approach,a.mode==Departure,
                    a.arrivalDistance,a.departureDistance,a.age,a.serial);
    }
    static double jetScale(const Track& a) {
        // The distant sky shader takes a wingspan relative to 64 metres.
        return airside::commercial::plans[type(a)].span/64.;
    }
    static elements::Passage passage(const Scene& s,const Track& a,double distance) {
        Axis d=a.point-airside::xyz(s.cam.eye);
        double dx=a.direction.x,dy=a.direction.y;
        double grade=a.rise/a.speed;
        const auto sun=s.cam.sun;
        double axis=std::abs((sun.x-d.x/distance)*dx+(sun.y-d.y/distance)*dy+
                             (sun.z-d.z/distance)*grade);
        double glint=.035+.86*eased((.18-axis)*5.5)*eased(sun.z*4.5);
        double fade=a.fade*eased((d.z-100.)/270.)*eased((51000.-distance)/13000.);
        double contrast=(1.-.32*eased(distance/49000.))*eased((d.z/distance-.036)*32.);
        double humidBand=a.point.z*.0032+a.age*.0007+.071*s.atmosphere.ordinal+.23*s.atmosphere.seed;
        double moisture=.45+.27*std::sin(humidBand)+.16*std::cos(a.age*.00048)+
                        std::clamp(s.atmosphere.moisture*48.,-.12,.12);
        double ice=a.mode==Through?eased((a.point.z-7900.)/1580.)*eased((moisture-.22)*4.1):0.;
        double life=ice>.001?28.+154.*eased((moisture-.21)*1.66):0.;
        double eastWind=12.+5.*std::sin(humidBand*.3)-.53*s.atmosphere.speed*std::sin(s.atmosphere.from);
        double northWind=5.*std::cos(humidBand*.3)-.53*s.atmosphere.speed*std::cos(s.atmosphere.from);
        double cross=northWind*dx-eastWind*dy;
        double trueSpeed=a.speed-eastWind*dx-northWind*dy;
        return {float(d.x),float(d.y),float(d.z),float(a.speed),float(dx),float(dy),float(fade),
                float(ice),float(jetScale(a)),float(grade),float(glint),float(contrast),float(cross),
                float(trueSpeed),float(life),float(a.point.x*dx+a.point.y*dy+9200.*random(a.serial+13)),
                float(std::cos(a.bank)),float(std::sin(a.bank)),float(sun.x*dy-sun.y*dx),sun.z};
    }

    static void model(Scene& s,const Track& a,double distance) {
        using namespace airside;
        double factor=std::clamp(double(s.cam.tanH)/.84,.16,1.10);
        double apparent=distance*factor;
        double reach=light(a.role)?282.:a.role==Turboprop?913.:a.role==Jet?1275.:1850.;
        double middle=light(a.role)?790.:a.role==Turboprop?3190.:a.role==Jet?4410.:6800.;
        int detail=apparent<reach?2:apparent<middle?1:0;
        double size=light(a.role)?scale(a):1.;
        double h=std::atan2(a.direction.x,a.direction.y);
        double pitch=std::atan2(a.rise,a.speed)+(a.mode==Approach?.081:.021);
        Frame frame{a.point,h,pitch,a.bank,size};
        Shape shape{s.moving,frame,{s.cam.sun.x,s.cam.sun.y,s.cam.sun.z}};
        shape.enamel=s.parked;
        if(light(a.role)&&detail==2){shape.glazing=&s.nearbyGlass;shape.viewer=xyz(s.cam.eye);}
        geometry(shape,a,detail);
        double twilight=eased((.095-s.cam.sun.z)/.18);
        if(twilight>.01)positionLights(s,a,frame,distance,twilight);
    }
    static void positionLights(Scene& s,const Track& a,const airside::Frame& frame,
                               double distance,double twilight) {
        using namespace airside;
        Axis eye=xyz(s.cam.eye),right=xyz(s.cam.right),up=xyz(s.cam.up);
        V rightTip=a.role==LowWing?V{4.353,-.154,.191}:V{5.511,.293,.782};
        V tail=a.role==LowWing?V{0.,-4.38,.276}:V{0.,-5.538,.38};
        if(!light(a.role)){
            commercial::Geometry p{Shape{s.moving,frame},setting(a),0,{}};
            rightTip=p.wingTip(1.);
            tail={0.,p.tail+.084,p.h*.674};
        }
        V leftTip{-rightTip.x,rightTip.y,rightTip.z};
        double radius=std::clamp(distance*std::max(.19,double(s.cam.tanH))*.0017,.08,23.);
        double dim=twilight*a.fade*eased((22000.-distance)/14500.);
        auto lamp=[&](V external,Paint colour,double power){
            if(power*dim<.012)return;
            Axis p=frame.at(external);
            Axis facing=(eye-p).unit();
            constexpr V rim[]={{1,0,0},{0,1,0},{-1,0,0},{0,-1,0},{1,0,0}};
            for(int i=0;i<4;++i){
                auto edge=[&](int j){return point(p+right*(rim[j].x*radius)+up*(rim[j].y*radius));};
                auto normal=point(facing);
                constexpr float emitter=neighbours::lights::emitter;
                s.moving.push_back({point(p),normal,tone(colour,power*dim),emitter});
                s.moving.push_back({edge(i),normal,{},emitter});
                s.moving.push_back({edge(i+1),normal,{},emitter});
            }
        };
        Axis toward=(eye-a.point).unit();
        const double ahead=toward.dot(frame.f.unit());
        const double aside=toward.dot(frame.r.unit());
        if(ahead>-.48){
            if(aside<.33)lamp(leftTip,{1.f,.014f,.008f},8.2);
            if(aside>-.33)lamp(rightTip,{.008f,1.f,.28f},6.8);
        }
        if(ahead<.43)lamp(tail,{1.f,.97f,.88f},5.3);
        double t=a.age+random(a.serial+16)*1.6;
        double phase=t-1.6*std::floor(t/1.6);
        double flash=eased((.09-std::abs(phase-.12))/.07);
        if(flash>.02){
            lamp(leftTip-V{0,.25,0},{1.f,.99f,.96f},19.*flash);
            lamp(rightTip-V{0,.25,0},{1.f,.99f,.96f},19.*flash);
        }
    }

public:
    static void geometry(airside::Shape shape,const Track& a,int detail){
        using namespace airside;
        Paint accent=fleet[(a.serial>>8)%6];
        if(a.role==HighWing)tourer(shape,detail,accent,a.age*237.);
        else if(a.role==LowWing)robin(shape,detail,accent,a.age*228.,0.,0.,true);
        else commercial::Geometry{shape,setting(a),detail,accent}.draw();
    }
    bool ready() const {return !flows.empty();}
    bool studyReady() const{return flows.size()>baseCount;}

    bool load(const std::string& root) {
        static_assert(sizeof(float)==4&&std::numeric_limits<float>::is_iec559);
        std::ifstream file(root+"/Activity/AirFlows.bin",std::ios::binary);
        unsigned char header[16]{};
        if(!file.read(reinterpret_cast<char*>(header),sizeof(header))||std::memcmp(header,"OSAAIR02",8)!=0||
           u32(header+12)!=recordBytes)return false;
        uint32_t count=u32(header+8);
        if(!count||count>maxFlows)return false;
        uint32_t baseline=2166136261u;
        fingerprint(baseline,header);
        std::vector<Flow> loaded;
        loaded.reserve(count);
        std::vector<std::vector<uint32_t>> ranges(columns*rows);
        for(uint32_t n=0;n<count;++n){
            unsigned char row[recordBytes];
            if(!file.read(reinterpret_cast<char*>(row),sizeof(row)))return false;
            fingerprint(baseline,row);
            for(int offset=0;offset<68;offset+=4)if(!std::isfinite(real(row+offset)))return false;
            Flow a;
            geometry(a,row);
            for(int k=0;k<8;++k)a.rate[k]=real(row+36+4*k);
            a.stream=u32(row+68);a.role=Role(row[72]);a.mode=Mode(row[73]);a.end=row[74];
            a.peak=*std::max_element(a.rate.begin(),a.rate.end());
            if(a.x<gb::west-30000||a.x>gb::east+30000||a.y<gb::south-30000||a.y>gb::north+30000||
               a.z<100.||a.z>16000.||std::abs(a.bearing)>3.142||a.speed<20.||a.speed>350.||
               std::abs(a.rise)>24.||a.half<1000.||a.half>62000.||a.spread<0.||a.spread>16000.||
               a.mix<0.||a.mix>100100.||!a.stream||a.stream>count||a.role>Widebody||a.mode>Approach||
               a.end>2||row[75]||a.peak<=0.||a.peak>180.||*std::min_element(a.rate.begin(),a.rate.end())<0.)return false;
            if(a.mode==Approach&&(a.role!=Jet||a.rise>=0.||a.half>14000.))return false;
            if(a.mode==Through&&(a.mix||a.end))return false;
            spatial(a,n,ranges);
            loaded.push_back(a);
        }
        if(file.peek()!=std::char_traits<char>::eof())return false;
        flows.swap(loaded);
        index.swap(ranges);
        baseCount=count;
        loadStudy(root,baseline);
        return true;
    }

private:
    bool loadStudy(const std::string& root,uint32_t baseline){
        std::ifstream file(root+"/Activity/AirStudy.bin",std::ios::binary);
        unsigned char header[24]{};
        if(!file.read(reinterpret_cast<char*>(header),sizeof(header))||std::memcmp(header,"OSASTD01",8)||
           u32(header+12)!=studyBytes||u32(header+16)!=baseCount||u32(header+20)!=baseline)return false;
        uint32_t count=u32(header+8);
        if(!count||count>maxFlows-baseCount)return false;
        std::vector<Flow> pending;
        pending.reserve(count);
        for(uint32_t n=0;n<count;++n){
            unsigned char row[studyBytes];
            if(!file.read(reinterpret_cast<char*>(row),sizeof(row)))return false;
            Flow a;
            geometry(a,row);
            if(!std::isfinite(a.x+a.y+a.z+a.bearing+a.speed+a.rise+a.half+a.spread+a.mix)||
               a.x<gb::west-21000||a.x>gb::east+21000||a.y<gb::south-21000||a.y>gb::north+21000||
               a.z<70.||a.z>7000.||std::abs(a.bearing)>3.142||a.speed<24.||a.speed>195.||
               a.half<1400.||a.half>24000.||a.spread<0.||a.spread>5200.||a.mix<0.||a.mix>100100.)return false;
            for(int s=0;s<4;++s)for(int k=0;k<8;++k){
                float v=real(row+36+(8*s+k)*4);
                if(!std::isfinite(v)||v<0.||v>128.)return false;
                a.seasons[s][k]=v;
                a.peak=std::max(a.peak,double(v));
            }
            a.stream=u32(row+164);a.directionStream=u32(row+168);
            a.role=Role(row[172]);a.mode=Mode(row[173]);a.end=row[174];
            if(a.stream<0x80000000u||a.directionStream>baseCount||a.role>Widebody||a.end>2||a.peak<=0.||row[175])return false;
            if(a.mode==Departure){
                if(a.rise<.025||a.rise>.18||a.half>9000.||a.spread>1000.)return false;
                if(light(a.role)&&a.mix)return false;
            }else if(a.mode==Rural){
                if(!light(a.role)||a.mix||a.end||a.directionStream||std::abs(a.rise)>.5)return false;
            }else return false;
            pending.push_back(a);
        }
        if(file.peek()!=std::char_traits<char>::eof())return false;
        flows.reserve(baseCount+count);
        for(auto& a:pending){
            spatial(a,uint32_t(flows.size()),index);
            flows.push_back(a);
        }
        return true;
    }

public:

    template<class Visitor>
    void nearby(double east,double north,double radius,const Weather& weather,
                double seconds,int level,Visitor visit) const {
        if(!ready())return;
        double today=(weather.ordinal>0?weather.ordinal-1:0)*daySeconds;
        const double elapsed=seconds+weather.epoch+today;
        if(!std::isfinite(east+north+radius+elapsed)||std::abs(elapsed)>4.e9||radius<0.||radius>96000.||
           east<west-1000000.||east>west+columns*grid+1000000.||
           north<south-1000000.||north>south+rows*grid+1000000.)return;
        double utc=elapsed+43200.;
        int x0=std::max(0,cell(east-radius,west)),x1=std::min(columns-1,cell(east+radius,west));
        int y0=std::max(0,cell(north-radius,south)),y1=std::min(rows-1,cell(north+radius,south));
        if(x0>x1||y0>y1)return;
        const double radius2=radius*radius;
        // Union the lists for the cells this eye can see. The set is
        // local to the call so deterministic seeks and simultaneous view
        // and contact queries do not need to maintain cache state.
        std::array<uint64_t,(maxFlows+63)/64> visible{};
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
            for(auto n:index[y*columns+x])visible[n/64]|=uint64_t(1)<<(n%64);
        }
        for(size_t k=0;k<(flows.size()+63)/64;++k)for(auto bits=visible[k];bits;bits&=bits-1){
            uint32_t n=uint32_t(64*k+__builtin_ctzll(bits));
            const Flow& f=flows[n];
            double dx=east-f.x,dy=north-f.y;
            double broadRadius=radius+f.half+f.spread+2200.;
            if(dx*dx+dy*dy>broadRadius*broadRadius)continue;
            double density=trafficScale(level,f);
            if(f.mode>=Departure&&light(f.role)){
                double storm=weather.pattern==fronts::Thunder?.08:weather.pattern==fronts::Drizzle?.75:1.;
                density*=storm*(1.-.86*eased((weather.speed-10.)/10.));
            }
            if(density<=0.||!activeDirection(f,weather))continue;
            double spacing=period(f);
            const double halfTime=f.half/(f.speed*.90);
            uint32_t key=hash(f.stream*0xab4cbd19u+weather.seed*0x4c519b37u);
            double phase=random(key);
            int64_t oldest=int64_t(std::floor((utc-halfTime)/spacing-phase))-1;
            int64_t newest=int64_t(std::floor((utc+halfTime)/spacing-phase));
            for(int64_t slot=oldest;slot<=newest;++slot){
                uint32_t serial=hash(uint32_t(slot)*0x5bd1e995u+key);
                double jitter=(f.mode==Approach||f.mode==Departure)?.20:.42;
                double event=(slot+phase+.5+jitter*(random(serial+8)*2.-1.))*spacing;
                double t=utc-event;
                if(std::abs(t)>=halfTime||random(serial+7)*f.peak*1.42>=density*rateAt(f,event,weather.ordinal))continue;
                Track a=place(f,serial,t,elapsed);
                double x=a.point.x-east,y=a.point.y-north;
                if(a.fade>0.&&x*x+y*y<=radius2)visit(a);
            }
        }
    }

    void report(Scene& s,const Flight& own) const {
        nearby(own.x,own.y,6000.,s.atmosphere,own.time,s.trafficLevel,[&](Track a){
            if(a.fade<.42||std::abs(a.point.z-own.z)>1360.||!separated(s.land,a))return;
            bool jet=a.role==Jet||a.role==Widebody;
            s.contacts.report(s.land,own,a.point,std::atan2(a.direction.x,a.direction.y),true,
                              a.speed,a.mode==Approach?.37:a.mode==Departure?.82:.66,jet);
        });
    }

    void draw(Scene& s,double seconds) const {
        if(!ready())return;
        s.trafficSky={};
        constexpr unsigned maxFlights=24;
        struct Distant {elements::Passage actor;double priority;Mode mode;};
        std::array<Distant,maxFlights> sky{};
        unsigned count=0;
        const Axis eye=airside::xyz(s.cam.eye),forward=airside::xyz(s.cam.front);
        nearby(eye.x,eye.y,50500.,s.atmosphere,seconds,s.trafficLevel,[&](Track a){
            Axis view=a.point-eye;
            double range=view.length();
            if(range<10.)return;
            bool jet=a.role==Jet||a.role==Widebody;
            double optical=std::clamp(double(s.cam.tanH)/.84,.22,1.08);
            bool shader=jet&&s.cam.sun.z>.015f&&range>7300./std::sqrt(optical)&&view.z/range>.068;
            double limit=light(a.role)?6500./std::sqrt(optical):a.role==Turboprop?13800./std::sqrt(optical):25500.;
            if(!shader&&range>limit)return;
            if(!shader&&view.dot(forward)<-70.&&range>1250.)return;
            if(!separated(s.land,a))return;
            if(shader){
                auto visual=passage(s,a,range);
                if(visual.fade<.001f||visual.contrast<.001f)return;
                // Prioritize resolving traffic in view but leave room for
                // the canopy's reflected upper sky behind the camera.
                double score=range*(view.dot(forward)>0.?1.:1.68);
                unsigned i=count;
                if(i==maxFlights){
                    if(score>=sky.back().priority)return;
                    --i;
                }else ++count;
                while(i>0&&sky[i-1].priority>score){sky[i]=sky[i-1];--i;}
                sky[i]={visual,score,a.mode};
                return;
            }
            if(a.fade>.07)model(s,a,range);
        });
        for(unsigned i=0;i<count;++i){
            s.trafficSky.flights[i]=sky[i].actor;
            elements::airways::bin(s.trafficSky,sky[i].actor,i);
            if(sky[i].mode==Approach)++s.trafficSky.arrivals;
            if(sky[i].mode==Departure)++s.trafficSky.departures;
            if(sky[i].actor.h+s.cam.eye.z>=7900.f)++s.trafficSky.cruise;
        }
        s.trafficSky.count=count;
    }
};

} // namespace activity
