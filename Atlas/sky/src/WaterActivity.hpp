#pragma once
// Movement geometry for the water reaches baked under activity/water.
// Map features © OpenStreetMap contributors, ODbL 1.0. Contains OS data
// © Crown copyright and database right 2026, Open Government Licence v3.
#include "Scene.hpp"
#include "WaterDispatch.hpp"
#include "WaterTrail.hpp"
#include "PoolBirds.hpp"
#include <cerrno>

namespace activity {
namespace water {
enum Flags : uint16_t { Closed=1, Reverse=2, Marine=4 };

struct Header {
    char magic[8];
    uint32_t routes,nodes,links;
};
struct Reach {
    uint32_t first,count,key;
    uint16_t kind,flags;
    float speed,length,beam,phase,idle;
};
struct Node {
    float x,y,z,arc,east,north;
};
static_assert(sizeof(Header)==20 && sizeof(Reach)==36 && sizeof(Node)==24);

struct FleetHeader {
    char magic[8];
    uint32_t count,routes;
    uint64_t reaches;
};
struct Assignment {
    uint32_t key;
    uint16_t variant,kind; // low byte route kind, high bit fresh sweep and terrain checks
    float length,beam,speed;
};
static_assert(sizeof(FleetHeader)==24 && sizeof(Assignment)==20);

inline uint64_t reachStamp(const Reach* routes,size_t count){
    auto bytes=reinterpret_cast<const uint8_t*>(routes);
    uint64_t stamp=UINT64_C(14695981039346656037);
    for(size_t i=0;i<count*sizeof(Reach);++i)stamp=(stamp^bytes[i])*UINT64_C(1099511628211);
    return stamp;
}

inline double bankMargin(const Reach& route){
    return route.kind<=Cruiser?.46:(route.flags&Marine)?3.9:1.25;
}

// Limit optional data in the loader as well as in the offline survey. The
// model-specific paddle and oar clearance is in addition to hull beam.
inline double wetSpan(Variant variant,double beam){
    switch(variant){
        case Variant::Punt:return std::max(beam,1.12*beam+.94);
        case Variant::RowingSkiff:return .974*beam+2.67;
        case Variant::SingleScull:return 5.48;
        case Variant::TouringKayak:return std::max(beam,2.52);
        case Variant::OpenCanoe:return std::max(beam,2.20);
        default:return beam;
    }
}

inline bool accepts(const Reach& r,const Assignment& a){
    if(a.key!=r.key||(a.kind&255u)!=r.kind||(a.kind&0x7f00u)||a.variant<Count||a.variant>=variantCount||
       !(a.length>=3.0f&&a.beam>=.30f&&a.speed>.37f&&a.speed<19.f)||
       !fitsRole(Variant(a.variant),Kind(r.kind)))return false;
    const double margin=bankMargin(r);
    if(a.kind&0x8000u){
        const auto& standard=spec(Variant(a.variant));
        return a.length<=std::max(r.length+1.1*margin,standard.length*1.04)&&
            a.beam<=std::max(r.beam+margin,standard.beam*1.06)&&
            wetSpan(Variant(a.variant),a.beam)<=std::max(r.beam+1.8*margin,6.2);
    }
    return a.length<=r.length+1.1*margin&&wetSpan(Variant(a.variant),a.beam)<=r.beam+1.8*margin;
}

inline double scheduledArc(const Reach& route,double length,double clock){
    double span=length+route.idle*route.speed;
    double seconds=cycle(clock,span/route.speed);
    return cycle(route.phase*span+seconds*route.speed,span);
}

struct Position {
    Axis p,f;
    double arc;
};
inline Position at(const Node* path,size_t count,double arc,int direction){
    const auto last=path+count-1;
    auto b=std::upper_bound(path+1,last,arc,[](double s,const Node& n){return s<n.arc;});
    const auto& a=b[-1];
    double t=std::clamp((arc-a.arc)/(b->arc-a.arc),0.,1.);
    auto mix=[&](double u,double v){return u+(v-u)*t;};
    Axis forward{mix(a.east,b->east)*direction,mix(a.north,b->north)*direction,0};
    return {{mix(a.x,b->x),mix(a.y,b->y),mix(a.z,b->z)},forward.unit(),arc};
}

inline void paddleRipples(Scene& scene,const Reach& route,const Node* path,const Position& here,
                          Variant model,double time,double range){
    if(range>405.)return;
    const bool sea=route.flags&Marine,closed=route.flags&Closed;
    const int sign=route.flags&Reverse?-1:1;
    const Drive mode=spec(model).drive;
    const double period=spec(model).period;
    const double total=path[route.count-1].arc;
    const double phase=craft::strokePhase(model,route.key,time);
    const Vec3 soft=sea?Vec3{.66f,.78f,.79f}:Vec3{.65f,.74f,.68f};
    // A stationary pool left at each loaded part of the stroke. Sample
    // the boat's earlier pose along its route and offset by the wet blade
    // in that frame. A bend or a reversed route therefore turns the wake.
    for(double side:{-1.,1.}){
        if(model==Variant::Punt&&side!=((route.key&4u)?-1.:1.))continue;
        double stroke=craft::waterPhase(model,side);
        double passed=cycle(phase-stroke,1.);
        Axis local=craft::bladeLocation(model,route.length,route.beam,side,stroke);
        if(model==Variant::OpenCanoe&&side>0.)
            local=craft::bladeLocation(model,route.length,route.beam,side,stroke+.057);
        for(int n=0;n<3;++n){
            const double age=(n+passed)*period;
            double arc=here.arc-sign*age*route.speed;
            if(!closed&&(arc<=0.||arc>=total))continue;
            auto p=at(path,route.count,closed?cycle(arc,total):arc,sign);
            Axis transverse{-p.f.y,p.f.x,0};
            double fade=std::min(1.,age*8.)*std::exp(-.716*age);
            Axis centre=p.p+p.f*local.x+transverse*(local.y+side*age*.071);
            Axis along=(p.f+transverse*(side*.418)).unit();
            uint32_t seed=route.key+(side>0.?17u:0u);
            float opacity=float((mode==Drive::Oars?.56:.43)*fade);
            foamPatch(scene,centre,along,.174+.126*age,.070+.064*age,opacity,seed,sea,soft);
            if(age<1.61)foamPatch(scene,centre-transverse*(side*.106),transverse,.140+.091*age,.054,
                opacity*.58f,seed+211u,sea,soft);
        }
        if(range>216.)continue;
        double p=phase+(model==Variant::OpenCanoe&&side>0.?.057:0.);
        auto live=craft::stroke(model,route.length,route.beam,side,p);
        auto tip=(model==Variant::TouringKayak&&side<0.)?live.otherTip:live.tip;
        if(tip.z>=-.019)continue;
        auto spot=craft::bladeLocation(model,route.length,route.beam,side,p);
        Axis port{-here.f.y,here.f.x,0};
        auto contact=here.p+here.f*spot.x+port*spot.y;
        float strength=float(std::min(.48,(-tip.z-.019)*3.4));
        foamPatch(scene,contact,here.f,.151,.087,strength,route.key+197u,sea,soft);
    }
}

inline void wake(Scene& scene,const Reach& route,const Node* path,const Position& here,double time,double range,
                 Variant model){
    const Drive drive=spec(model).drive;
    if(humanPower(drive)){paddleRipples(scene,route,path,here,model,time,range);return;}
    const bool marine=route.flags&Marine,closed=route.flags&Closed;
    const int sign=route.flags&Reverse?-1:1;
    constexpr double reach[]={19.,36.,17.,38.,71.,118.};
    constexpr double spread[]={.033,.062,.075,.105,.145,.175};
    constexpr double strength[]={.43,.66,.44,.57,.75,.98};
    const bool stock=original(model);
    const unsigned profile=stock?route.kind:sail(drive)?(route.length<6.5?Dinghy:Yacht):
                           route.length>16.?Ferry:(marine?Coaster:Cruiser);
    const bool sternWash=stock?route.kind==Ferry:drive==Drive::Twin&&route.length>=17.;
    double trail=(reach[profile]+(profile==Ferry?.63*route.length:0.))*(.85+.33*grain(route.key+843u));
    if(!stock)trail*=std::clamp(route.speed*.31,.36,1.11);
    double total=path[route.count-1].arc;
    if(!closed){
        double available=sign>0?here.arc:total-here.arc;
        trail=std::min(trail,available-.48*route.length);
    }
    if(trail<3.)return;
    bool engine=!sail(drive);
    Vec3 milk=marine?Vec3{.78f,.87f,.87f}:Vec3{.76f,.83f,.78f};
    Vec3 swell=marine?Vec3{.62f,.73f,.77f}:Vec3{.61f,.71f,.67f};
    double shade=.68+.32*std::clamp(double(scene.cam.sun.z)*2.2,0.,1.);
    auto basin=[&](double d){
        double arc=here.arc-sign*(route.length*.475+d);
        return at(path,route.count,closed?cycle(arc,total):arc,sign);
    };
    // Pressure waves peel out at a shallow angle and break into short
    // shoulders. The fan follows the wake's actual history around bends.
    int waves=range<300.?17:range<680.?11:6;
    for(int i=0;i<waves;++i){
        uint32_t key=route.key+1847u*uint32_t(i)+501u;
        double q=(.21+i+.59*grain(key))/waves;
        double aft=q*trail;
        Position f=basin(aft);
        Axis side{-f.f.y,f.f.x,0.};
        double wave=std::sin(time*(1.11+.13*profile)-q*26.+grain(key+5u)*3.);
        double root=.337*route.beam,open=(root+spread[profile]*aft)*(1.+.12*wave);
        double dissipate=(1.-q)*(1.-q);
        double strengthAtPoint=strength[profile]*dissipate*shade;
        for(double flank:{-1.,1.}){
            uint32_t seed=key+(flank>0.?97u:0u);
            if(q>.25&&grain(seed+50u)<.19+.30*q)continue;
            double jog=(grain(seed+37u)-.5)*(.13+.12*open);
            Axis centre=f.p+side*(flank*(open+jog));
            Axis along=(f.f+side*(flank*(-.40-.55*grain(seed+3u)))).unit();
            double longSide=(.19+.37*grain(seed+4u))*(trail/waves);
            double shortSide=(.046+.025*route.beam)*(.61+.79*grain(seed+6u));
            float opacity=float(strengthAtPoint*(.30+.35*grain(seed+7u))*(.84+.16*wave));
            foamPatch(scene,centre,along,longSide,shortSide,opacity,seed,marine,swell);
            if(range<390.&&q<.66&&grain(seed+29u)>.28f){
                Axis inside=centre-side*(flank*shortSide*1.8)-along*(longSide*.67);
                foamPatch(scene,inside,along,longSide*.58,shortSide*.48,opacity*.58f,seed+30u,marine,milk);
            }
        }
    }
    // Two overlapping propeller streams are only used on large vessels.
    // Small boats leave one lightly aerated strip, with quiet water between
    // the pressure waves. Each packet spreads and fades with its distance.
    if(!engine){
        // At sailing speeds only the near transom leaves visible flecks.
        if(range<390.){
            for(int i=0;i<6;++i){
                uint32_t key=route.key+1901u*uint32_t(i);
                double q=(i+.22)/6.,d=(1.9+6.7*q)*route.beam*.50;
                auto f=basin(d);
                Axis side{-f.f.y,f.f.x,0.};
                Axis p=f.p+side*((grain(key+48u)-.5)*route.beam*.24);
                foamPatch(scene,p,f.f,.34+.89*grain(key+21u),.07+.11*grain(key+31u),
                          float(.58*(1.-q)*strength[profile]*shade),key,marine,swell);
            }
        }
        return;
    }
    if(sternWash){
        // A wide aerated pool leaves the transom before separating into
        // the two propeller streams. Its lobes roll sideways and fan out.
        int lobes=range<510.?13:8;
        for(int i=0;i<lobes;++i){
            uint32_t key=route.key+1307u*uint32_t(i)+6190u;
            double q=(i+.36)/lobes;
            double aft=.014*trail+q*.22*trail;
            auto f=basin(aft);
            Axis side{-f.f.y,f.f.x,0.};
            double eddy=.5+.5*std::sin(time*(1.82+.2*grain(key+9u))-q*13.4+grain(key)*3.);
            double cross=(grain(key+2u)-.5)*route.beam*(.48+.38*q);
            Axis p=f.p+side*cross;
            Axis lash=(f.f+side*(grain(key+10u)-.5)*1.18).unit();
            double length=(1.25+.32*route.beam*grain(key+15u))*(1.-.35*q);
            double width=route.beam*(.088+.085*grain(key+17u))*(.74+.30*eddy);
            float opacity=float((.98-.71*q)*(.63+.28*eddy)*shade);
            foamPatch(scene,p,lash,length,width,opacity,key,marine,milk);
        }
    }
    int streaks=range<420.?21:range<810.?15:8;
    int screws=drive==Drive::Twin?2:1;
    for(int s=0;s<screws;++s){
        double fraction=profile==Ferry?.81:profile==Coaster?.68:.55;
        for(int i=0;i<streaks;++i){
            uint32_t key=route.key+6127u*uint32_t(i)+891773u*uint32_t(s);
            double q=(.15+i+.64*grain(key))/streaks;
            double aft=fraction*trail*q;
            auto f=basin(aft);
            Axis side{-f.f.y,f.f.x,0.};
            double spread=(.087+.136*q)*route.beam+(profile==Ferry?.023:.008)*aft;
            double bubble=.62+.38*std::sin(time*2.11+q*39.1+11.4*grain(key+17u));
            double cross=(screws>1?(s-.5)*route.beam*.37:0.)+
                         (grain(key+21u)-.5)*spread*2.+spread*.14*bubble;
            Axis centre=f.p+side*cross;
            Axis bearing=(f.f+side*(.29*(grain(key+7u)-.5))).unit();
            double length=(.43+1.05*grain(key+5u))*std::max(.44,fraction*trail/streaks);
            double width=spread*(.27+.55*grain(key+13u))*(.71+.29*bubble);
            float opacity=float((1.-q)*(1.-q)*strength[profile]*shade*(.44+.51*bubble));
            foamPatch(scene,centre,bearing,length,width,opacity,key,marine,milk);
            if(range<310.&&i<streaks/2){
                Axis smaller=centre+side*(spread*(.31+.49*grain(key+30u)))+bearing*(length*.78);
                foamPatch(scene,smaller,bearing,.66*length,.50*width,opacity*.57f,key+33u,marine,milk);
            }
        }
    }
}

inline void drawReach(Scene& scene,const Reach& surveyed,const Node* data,double clock,
                      const Assignment* assignment=nullptr){
    Reach route=surveyed;
    Variant model=Variant(route.kind);
    if(assignment&&accepts(surveyed,*assignment)){
        model=Variant(assignment->variant);
        route.length=assignment->length;route.beam=assignment->beam;route.speed=assignment->speed;
    }
    const Drive drive=spec(model).drive;
    double distance=data[route.count-1].arc;
    double arc=scheduledArc(route,distance,clock);
    if(arc>=distance)return;
    int direction=(route.flags&Reverse)?-1:1;
    if(direction<0)arc=distance-arc;
    Position here=at(data,route.count,arc,direction);
    Axis eye{scene.cam.eye.x,scene.cam.eye.y,scene.cam.eye.z};
    Axis front{scene.cam.front.x,scene.cam.front.y,scene.cam.front.z};
    Axis right{scene.cam.right.x,scene.cam.right.y,scene.cam.right.z};
    Axis relative=here.p-eye;
    constexpr double rangeLimit[]={1585.,1450.,1180.,2510.,2490.,4650.};
    constexpr double radius[]={16.,11.,13.,26.,26.,106.};
    double perspective=std::clamp(.8391/std::max(.08f,scene.cam.tanH),.77,1.39);
    double range=relative.length(),along=relative.dot(front);
    double limit=std::min(5200.,rangeLimit[route.kind]*perspective);
    double cull=radius[route.kind];
    if(humanPower(drive))limit=std::min(limit,1230.*perspective);
    if(!original(model))cull=std::max(cull,double(route.length)*.62+spec(model).height*.42);
    if(range>limit||along< -cull||
       std::abs(relative.dot(right))>std::max(0.,along)*scene.cam.tanH+cull)return;

    bool sea=route.flags&Marine;
    double wind=std::clamp(scene.atmosphere.speed,0.,24.);
    Axis port{-here.f.y,here.f.x,0.};
    Axis windTo{-wind*std::sin(scene.atmosphere.from),-wind*std::cos(scene.atmosphere.from),0.};
    Axis apparent=windTo-here.f*route.speed;
    double crosswind=port.dot(apparent);
    double headwind=-here.f.dot(apparent);
    double luff=std::clamp((headwind*.62-std::abs(crosswind))*.28,0.,1.);
    double t=cycle(clock,131891.);
    double wave=cycle(double(route.key)*.0131,2.*M_PI)+t*(sea?1.25:1.91);
    double roll=(sea?.042:.012)*std::sin(wave)+.010*std::sin(.67*wave);
    if(sail(drive)){
        double lever=route.kind==Dinghy?.260:.177;
        roll+=lever*std::tanh(crosswind*.172);
    }
    double pitch=(sea?.018:.003)*std::sin(wave*.76+1.67)+.002*std::sin(wave*1.11);
    double swell=sea?.082:route.kind==Narrowboat?.012:.035;
    if(humanPower(drive)){swell*=.51;roll*=.73;}
    Axis horizontalF=here.f,position=here.p;
    position.z+=.045+swell*std::sin(wave*.88);
    Axis f=horizontalF*std::cos(pitch)+Axis{0,0,std::sin(pitch)};
    Axis u=f.cross(port);
    Axis tilted=port*std::cos(roll)+u*std::sin(roll);
    const size_t first=scene.moving.size();
    Vessel mesh{scene.moving,position-eye,f,tilted,f.cross(tilted),route.length,route.beam,range,t,crosswind,
                luff,scene.cam.sun.z,route.key,scene.detailedTraffic,livery[(route.key>>14)%std::size(livery)],perspective};
    drawVessel(mesh,model);
    for(size_t i=first;i<scene.moving.size();++i)scene.moving[i].kind=elements::localActorTag(scene.moving[i].kind);
    // Every hull displaces water, including under reduced graphics
    // settings. Keep flecks and paddle droplets for the nearer passes.
    const bool loop=route.flags&Closed;
    double behind=loop?distance:direction>0?arc:distance-arc;
    double ahead=loop?distance:distance-behind;
    bool cat=model==Variant::SailingCat||model==Variant::BeachCat||model==Variant::FastCatFerry;
    double visibility=elements::ease((limit-range)/(.227*limit));
    trail(scene,{route.length,route.beam,route.speed,route.key,drive,sea,route.kind==Narrowboat,cat},
          t,range,behind,ahead,visibility,[&](double aft){
        double station=arc-direction*aft;
        return at(data,route.count,loop?cycle(station,distance):station,direction);
    });
    if(range<limit*.62&&scene.detailedTraffic)wake(scene,route,data,here,t,range,model);
}
} // namespace water

struct Water {
    static constexpr int pitch=3000;
    static constexpr int columns=(gb::east-gb::west)/pitch,rows=(gb::north-gb::south)/pitch;
    static constexpr int cells=columns*rows;
    static_assert(columns==216 && rows==340);
private:
    std::shared_ptr<const xc::Mapping> file;
    const uint32_t* offsets=nullptr;
    const uint32_t* links=nullptr;
    const water::Reach* routes=nullptr;
    const water::Node* nodes=nullptr;
    uint32_t routeCount=0;
    std::vector<water::Assignment> fleet;
    uint32_t configured=0;
    poolbirds::Layer swimmers;

    static int col(double x){return std::clamp(int((x-gb::west)/pitch),0,columns-1);}
    static int row(double y){return std::clamp(int((y-gb::south)/pitch),0,rows-1);}
    void loadFleet(const std::string& root){
        auto path=root+fleetName;
        if(::access(path.c_str(),F_OK)<0)return;
        xc::Mapping data;
        constexpr size_t head=sizeof(water::FleetHeader),stride=sizeof(water::Assignment);
        if(!data.load(path,head+stride,head+45000*stride))return;
        water::FleetHeader info{};
        std::memcpy(&info,data.data(),head);
        if(std::memcmp(info.magic,"OSFLEET1",8)||info.routes!=routeCount||!info.count||
           info.count>info.routes||data.size()!=head+info.count*stride||
           info.reaches!=water::reachStamp(routes,routeCount))return;

        using RouteId=std::pair<uint32_t,uint32_t>;
        std::vector<RouteId> index;
        index.reserve(routeCount);
        for(uint32_t i=0;i<routeCount;++i)index.emplace_back(routes[i].key,i);
        std::sort(index.begin(),index.end());
        std::vector<water::Assignment> pending(routeCount);
        uint32_t previous=0;
        for(uint32_t i=0;i<info.count;++i){
            water::Assignment variant{};
            std::memcpy(&variant,data.data()+head+i*stride,stride);
            if(i&&variant.key<=previous)return;
            previous=variant.key;
            auto at=std::lower_bound(index.begin(),index.end(),RouteId{variant.key,0u});
            if(at==index.end()||at->first!=variant.key||!water::accepts(routes[at->second],variant))return;
            if(at+1!=index.end()&&(at+1)->first==variant.key)return;
            pending[at->second]=variant;
        }
        configured=info.count;
        fleet=std::move(pending);
    }
public:
    static constexpr const char* name="/Activity/WaterRoutes.bin";
    static constexpr const char* fleetName="/Activity/WaterFleet.bin";

    bool load(const std::string& root){
        *this=Water{};
        swimmers.load(root);
        const auto path=root+name;
        if(::access(path.c_str(),F_OK)<0)return errno==ENOENT;
        auto map=std::make_shared<xc::Mapping>();
        if(!map->load(path,sizeof(water::Header)+(cells+1)*4,64ull*1024*1024))return false;
        water::Header header{};
        std::memcpy(&header,map->data(),sizeof(header));
        if(std::memcmp(header.magic,"OSWATER1",8)||!header.routes||header.routes>45000||
           header.nodes>1800000||header.nodes<header.routes*3||header.links>600000||
           header.links<header.routes)return false;
        size_t bytes=sizeof(header)+4ull*(cells+1+header.links)+
                     sizeof(water::Reach)*uint64_t(header.routes)+sizeof(water::Node)*uint64_t(header.nodes);
        if(map->size()!=bytes)return false;
        auto index=reinterpret_cast<const uint32_t*>(map->data()+sizeof(header));
        auto refs=index+cells+1;
        auto records=reinterpret_cast<const water::Reach*>(refs+header.links);
        auto points=reinterpret_cast<const water::Node*>(records+header.routes);
        if(index[0]||index[cells]!=header.links)return false;
        for(int i=0;i<cells;++i){
            if(index[i+1]<index[i]||index[i+1]>header.links)return false;
            for(uint32_t j=index[i];j<index[i+1];++j)
                if(refs[j]>=header.routes||(j!=index[i]&&refs[j]<=refs[j-1]))return false;
        }
        uint32_t start=0;
        for(uint32_t i=0;i<header.routes;++i){
            const auto& r=records[i];
            if(r.first!=start||r.count<3||r.count>22000||r.count>header.nodes-start||r.kind>=water::Count||
               (r.flags&~7u)||!(r.phase>=0.f&&r.phase<1.f)||!(r.idle>=0.f&&r.idle<4000.f)||
               !(r.speed>.3f&&r.speed<19.f)||!(r.length>2.8f&&r.length<110.f)||!(r.beam>1.f&&r.beam<27.f)||
               ((r.flags&water::Closed)&&r.idle!=0.f))return false;
            const auto* a=points+r.first;
            if(a[0].arc!=0.f||a[r.count-1].arc<90.f||a[r.count-1].arc>75000.f)return false;
            for(uint32_t j=0;j<r.count;++j){
                const auto& p=a[j];
                if(!std::isfinite(p.x)||!std::isfinite(p.y)||!gb::contains(p.x,p.y)||
                   !(p.z> -9.f&&p.z<640.f))return false;
                double unit=double(p.east)*p.east+double(p.north)*p.north;
                if(!(unit>.92&&unit<1.08))return false;
                if(j&&!(p.arc>a[j-1].arc&&p.arc-a[j-1].arc<29.f))return false;
            }
            if(r.flags&water::Closed){
                const auto& b=a[r.count-1];
                if(a[0].x!=b.x||a[0].y!=b.y||a[0].z!=b.z||
                   a[0].east!=b.east||a[0].north!=b.north)return false;
            }
            start+=r.count;
        }
        if(start!=header.nodes)return false;
        // Publish all pointers only after every record has been validated.
        offsets=index;links=refs;routes=records;nodes=points;routeCount=header.routes;file=std::move(map);
        loadFleet(root);
        return true;
    }

    size_t size()const{return routeCount;}
    size_t fleetSize()const{return configured;}
    const poolbirds::Layer& poolBirds()const{return swimmers;}

    template<class Visit>
    void nearby(double x,double y,Visit&& visit)const{
        constexpr double range=5280.;
        if(!file||!std::isfinite(x)||!std::isfinite(y)||
           x<gb::west-range||x>gb::east+range||y<gb::south-range||y>gb::north+range)return;
        std::vector<uint32_t> keys;
        int first=col(x-range),last=col(x+range);
        for(int j=row(y-range);j<=row(y+range);++j){
            int a=j*columns+first,b=j*columns+last+1;
            if(offsets[a]!=offsets[b])keys.insert(keys.end(),links+offsets[a],links+offsets[b]);
        }
        if(keys.empty())return;
        std::sort(keys.begin(),keys.end());
        keys.erase(std::unique(keys.begin(),keys.end()),keys.end());
        for(auto k:keys)visit(routes[k],nodes+routes[k].first);
    }

    void draw(Scene& scene,double seconds)const{
        double clock=seconds+scene.atmosphere.epoch;
        if(!std::isfinite(clock))return;
        scene.waveFirst=scene.nearbyGlass.size();
        nearby(scene.cam.eye.x,scene.cam.eye.y,[&](const auto& route,const auto* points){
            const auto* choice=fleet.empty()?nullptr:&fleet[&route-routes];
            water::drawReach(scene,route,points,clock,choice);
        });
        swimmers.draw(scene,clock);
        scene.waveEnd=scene.nearbyGlass.size();
    }
};
} // namespace activity
