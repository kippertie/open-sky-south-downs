#pragma once
#include "Reach.hpp"
#include "CrewParts.hpp"
#include "RoadRiders.hpp"
#include "RailModels.hpp"
#include "WaterInlandCraft.hpp"
#include "WaterTrail.hpp"

// The routes are synthetic services on the same surveyed lines as the
// ground imagery. They can be sampled at any replay time, in either direction.
inline void RoadTraffic::schedule(const ridge::Map& map){
    std::vector<bool> scheduled(map.ways.size());
    unscheduledRail.clear();
    int buses=0,motorbikes=0,cycles=0,boats=0,trains=0;
    // Retain the original lane, time and gap for each vehicle. Protect
    // the first 24 recorded sightings. Buses need more turning room.
    std::vector<int> coaches(routes.size());
    for(size_t i=24;i<cars.size();++i){
        auto& v=cars[i];
        auto& route=routes[v.route];
        unsigned key=uint32_t(i)*3733u;
        bool through=v.route==2||v.route==3||v.route==4||v.route==6||
                     std::string(route.name)=="Arterial";
        if(through&&route.nodes.back().metres>1400&&coaches[v.route]<(v.route==2?3:1)
            &&ridge::grain(key)<.185f){
            double gap=route.period();
            for(auto& c:cars)if(&c!=&v&&c.route==v.route){
                double delta=std::abs(c.phase-v.phase);
                gap=std::min(gap,route.period()*std::min(delta,1.-delta));
            }
            if(gap>2.6){v.model=Bus;++coaches[v.route];++buses;continue;}
        }
        if(ridge::grain(key+1)<.047f){v.model=Motorbike;++motorbikes;}
    }
    auto line=[&](int kind,int tag,const std::vector<int>& ids,double speed,double phase){
        Route r{kind==Train?"Arun Valley":kind==Launch?"River":"Bridleway",{}};
        for(int id:ids){
            if(id<0||size_t(id)>=map.ways.size())return;
            auto& w=map.ways[id];
            if(w.kind!=tag)return;
            for(size_t i=w.first;i<w.end;++i){
                Axis p{map.points[i].x,map.points[i].y,0};
                if(r.nodes.empty()){r.left=r.right=p.x;r.top=r.bottom=p.y;}
                double gap=r.nodes.empty()?0.:(p-r.nodes.back().p).length();
                if(i==w.first&&gap>.06)return;
                if(!r.nodes.empty()&&gap<.05)continue;
                double run=r.nodes.empty()?0:r.nodes.back().metres+gap;
                r.nodes.push_back({p,run,run/speed,speed});
                r.left=std::min(r.left,p.x);r.right=std::max(r.right,p.x);
                r.top=std::max(r.top,p.y);r.bottom=std::min(r.bottom,p.y);
            }
        }
        if(r.nodes.size()<2)return;
        double length=r.nodes.back().metres;
        if(kind==Cycle){if(length<540)return;++cycles;}
        if(kind==Train){if(length<1200)return;++trains;for(int id:ids)scheduled[id]=true;}
        if(kind==Launch){if(length<1200)return;++boats;}
        journeys.push_back({std::move(r),kind,phase*length,speed});
    };
    // These two sections each have continuous mapped track. Never invent
    // a link through the missing section or across the survey boundary.
    line(Train,ridge::Rail,{3274,3305,3276,3308,3277,3306,3279,3309,3286,
        3287,3285,3313,3281,3315,3283,3312,3280},21.4,.316);
    line(Train,ridge::Rail,{3295,3319,3293,3297,3294,3321,3296,3320,3262},23.7,.571);
    // The other line is often separately surveyed. Keep it even when
    // no service happens to be operating in that direction. Never infer
    // a parallel line through an unmapped gap.
    for(size_t k=0;k<map.ways.size();++k){
        const auto& w=map.ways[k];
        if(w.kind!=ridge::Rail||scheduled[k])continue;
        Route route{"Railway",{}};
        for(size_t j=w.first;j<w.end;++j){
            Axis v{map.points[j].x,map.points[j].y,0};
            if(route.nodes.empty()){route.left=route.right=v.x;route.bottom=route.top=v.y;}
            double metres=0.;
            if(!route.nodes.empty()){
                auto& last=route.nodes.back();
                double gap=(last.p-v).length();
                if(gap<.06)continue;
                metres=last.metres+gap;
            }
            route.nodes.push_back({v,metres,0.,0.});
            route.left=std::min(route.left,v.x);route.right=std::max(route.right,v.x);
            route.bottom=std::min(route.bottom,v.y);route.top=std::max(route.top,v.y);
        }
        if(route.nodes.size()>1)unscheduledRail.push_back(std::move(route));
    }
    // OSM river centre lines, joining only coincident ends. The narrow
    // tributaries are excluded. Retain the low hull for road bridges.
    line(Launch,ridge::River,{31,30,29,28},2.8,.39);
    line(Launch,ridge::River,{27,26,25,23},2.1,.235);
    line(Launch,ridge::River,{24,22,21},2.4,.57);
    line(Launch,ridge::River,{12,11,10,20,9,8,19,1,18,17,16,15,14,0},2.6,.41);
    line(Launch,ridge::River,{14,0},1.9,.685);
    for(size_t i=0;i<map.ways.size();i++){
        auto& w=map.ways[i];
        if(w.kind!=ridge::Bridle||ridge::grain(uint32_t(i)+1459)>.57f)continue;
        line(Cycle,w.kind,{int(i)},3.3+2.1*ridge::grain(i+1),ridge::grain(i+2));
    }
    fprintf(stderr,"Moving scenery: %d buses, %d motorcycles, %d cycles, %d launches, %d trains\n",
            buses,motorbikes,cycles,boats,trains);
}

namespace travel {
using P=Vec3;
using V=Axis;
// Low river launches on the original Arun centre lines. Keep the
// district water test and bridge clearance, but share hulls, helmsmen
// and apparent-size detail with the national waterways.
inline void river(Mesh& mesh,V position,V f,V camera,uint32_t id,double time,double range,double fade,bool fine,
                  Scene* scene=nullptr,const RoadTraffic::Route* path=nullptr,double arc=0.,double speed=0.){
    namespace water=activity::water;
    uint32_t key=county::flow::toss(id+35008u);
    double t=water::cycle(time,10800.),roll=.017*std::sin(1.722*t+id);
    V left{-f.y,f.x,0},port=left*std::cos(roll)+V{0,0,std::sin(roll)};
    bool open=(key%5)<3;
    const double length=open?6.64:6.89,width=open?1.914:2.319;
    size_t start=mesh.size();
    water::Vessel launch{mesh,position-camera,f,port,f.cross(port),length,width,range,t,1.,.15,.69,
                          key,fine,water::livery[(key>>14)%std::size(water::livery)],1.};
    if(open)water::craft::slipperLaunch(launch);
    else launch.motor(false);
    if(scene&&path){
        struct Station {V p,f;};
        water::trail(*scene,{length,width,speed,key,water::Drive::Single,false,false,false},
             t,range,arc,path->nodes.back().metres-arc,fade,[&](double aft){
                double s=arc-aft;
                auto p=path->at(s),dir=path->at(s+2.3)-path->at(s-2.3);
                p.z=.76;dir.z=0.;
                return Station{p,dir.unit()};
             });
    }else if(fine&&range<493.){
        // Two short, broken ripples stay level as the launch rocks.
        launch.port=left;launch.up=V{0,0,1};
        launch.position.z=.748-camera.z;
        for(double s:{-1.,1.}){
            auto v=[&](double u,double d){return V{-(.31*length+u*5.8),s*(.366*width+u*1.34+d),0.};};
            for(int j=0;j<6;j++){
                double a=j/6.,b=a+.153,w=.133*(1.-a)+.026;
                launch.tri(v(a,0),v(b,0),v(a,.63*w),{147,166,157});
                launch.tri(v(b,0),v(b,w),v(a,.63*w),{133,155,148});
            }
        }
    }
    unsigned coverage=unsigned(std::clamp(255.*fade+.5,1.,255.));
    for(size_t i=start;i<mesh.size();++i){
        auto& kind=mesh[i].kind;
        kind=coverage<255?elements::fadeActor(kind,true,coverage):elements::localActorTag(kind);
    }
}

inline void rails(const RoadTraffic::Route& path,Mesh& m,const Land& land,const RoadGrade& deck,V eye,bool fine=true){
    // Use stations measured from the start of each way. Both rails and
    // the wooden sleepers keep their phase as the glider crosses the line.
    const auto firstTrack=m.size();
    auto& nodes=path.nodes;
    for(size_t k=1;k<nodes.size();k++){
        V p=nodes[k-1].p,q=nodes[k].p;
        if(eye.x<std::min(p.x,q.x)-490||eye.x>std::max(p.x,q.x)+490||
           eye.y<std::min(p.y,q.y)-490||eye.y>std::max(p.y,q.y)+490)continue;
        V f=(q-p).unit(),l{-f.y,f.x,0};
        int n=int(std::ceil((q-p).length()/(fine?2.55:4.4)));
        auto at=[&](V a,double z){
            return P{float(a.x),float(a.y),float(deck.height(land,a.x,a.y)+z)};
        };
        for(int j=0;j<n;j++){
            V a=p+(q-p)*(double(j)/n),b=p+(q-p)*(double(j+1)/n);
            V d=a-eye;
            d.z+=land.height(a.x,a.y);
            if(d.dot(d)>480*480)continue;
            if(fine&&d.dot(d)<305.*305.){
                // Shoulder, weathered ballast, chairs and outside conductor
                // rail. Follow each surveyed line, including parallel tracks.
                float value=ridge::grain(uint32_t(std::lround((nodes[k-1].metres+(a-p).length())*.2)));
                float edge=.92f+.107f*value;
                P ash{111.f*edge,103.f*edge,96.f*edge};
                P rust{101.f*edge,84.f*edge,74.f*edge};
                double width=1.795*std::clamp((305.-d.length())*.025,0.,1.);
                ridge::quad(m,at(a-l*width,.063),at(b-l*width,.063),at(b+l*width,.063),at(a+l*width,.063),ash);
                if(d.dot(d)<227.*227.){
                    auto edgeAt=[&](V x,double side){
                        uint32_t id=uint32_t(std::lround((nodes[k-1].metres+(x-p).length())*1.11));
                        double skirt=.165+.29*ridge::grain(id+(side>0.?7001:3907));
                        return at(x+l*((width+skirt)*side),.013);
                    };
                    P bevel{.79f*ash.x,.82f*ash.y,.76f*ash.z};
                    ridge::quad(m,edgeAt(a,-1),edgeAt(b,-1),at(b-l*width,.063),at(a-l*width,.063),bevel);
                    ridge::quad(m,at(a+l*width,.063),at(b+l*width,.063),edgeAt(b,1),edgeAt(a,1),bevel);
                }
                if(d.dot(d)<184.*184.){
                    for(double side:{-1.,1.}){
                        V c=l*(side*1.53);
                        ridge::quad(m,at(a+c-l*.086,.073),at(b+c-l*.086,.073),
                            at(b+c+l*.086,.073),at(a+c+l*.086,.073),rust);
                    }
                    ridge::quad(m,at(a+l*1.028,.185),at(b+l*1.028,.185),at(b+l*1.12,.185),at(a+l*1.12,.185),
                                {113,107,102});
                }
            }
            for(double y:{-.7175,.7175}){
                double width=.061*std::clamp((480.-d.length())/120.,0.,1.);
                ridge::quad(m,at(a+l*(y-width),fine?.148:.109),at(b+l*(y-width),fine?.148:.109),
                    at(b+l*(y+width),fine?.148:.109),at(a+l*(y+width),fine?.148:.109),{157,145,123});
            }
            if(d.dot(d)>148*148)continue;
            double start=nodes[k-1].metres+(a-p).length();
            for(double t=std::ceil(start/.74)*.74-start;t<(b-a).length();t+=.74){
                V x=a+f*t,y=x+f*.193;
                ridge::quad(m,at(x-l*1.17,fine?.096:.056),at(y-l*1.17,fine?.096:.056),at(y+l*1.17,fine?.096:.056),at(x+l*1.17,fine?.096:.056),{84,73,63});
            }
        }
    }
    if(fine)for(size_t i=firstTrack;i<m.size();++i)m[i].kind=elements::trackTag();
}

inline void nearby(const RoadTraffic& traffic,Mesh& m,const Land& terrain,P eye,P forward,
                   double time,const reach::Window* district,bool fine=true,Mesh* prints=nullptr,Scene* scene=nullptr){
    V camera{eye.x,eye.y,eye.z},sight{forward.x,forward.y,forward.z};
    if(fine)for(auto& path:traffic.unscheduledRail){
        if(eye.x<path.left-482.||eye.x>path.right+482.||
           eye.y<path.bottom-482.||eye.y>path.top+482.)continue;
        rails(path,m,terrain,traffic.railDeck,camera,true);
    }
    int id=0;
    for(auto& trip:traffic.journeys){
        ++id;
        auto& path=trip.path;
        if(path.distant(eye))continue;
        bool train=trip.kind==RoadTraffic::Train,boat=trip.kind==RoadTraffic::Launch;
        if(train)rails(path,m,terrain,traffic.railDeck,camera,fine);
        double length=path.nodes.back().metres,run=std::fmod(trip.offset+time*trip.speed,length);
        if(run<0.)run+=length;
        int count=train?4:1;
        double limit=train?2480.:boat?1000.:460.;
        for(int j=0;j<count;++j){
            double s=run-j*county::flow::consist::electric;
            if(s<0)s+=length;
            double fade=std::clamp(std::min(s,length-s)/(train?64.:boat?25.:12.),0.,1.);
            if(fade<=0)continue;
            double axle=train?7.03:boat?2.3:.54;
            V p=path.at(s);
            p.z=terrain.meshHeight(p.x,p.y);
            V d=p-camera;
            if(d.dot(sight)<-(train?12.:3.)||d.dot(d)>=limit*limit)continue;
            V a=path.at(s-axle),b=path.at(s+axle);
            V heading=(b-a).unit();
            double range=d.length();
            fade*=std::clamp((limit-range)/(.26*limit),0.,1.);
            if(train){
                // The Arun Valley service uses the national electric set,
                // with a continuous finish and power from the third rail.
                county::flow::Actor unit;
                unit.model=county::flow::EMU;
                unit.progress=s;
                unit.flags=4;
                auto loc=groundfleet::mount(terrain,traffic.railDeck,(a+b)*.5,j==count-1?heading*(-1.):heading,
                                             axle,.7175,range,fade,0.,true);
                loc.p.z+=fine?.136:.097;
                loc.viewer=&eye;
                groundfleet::trains::carriage(m,loc,unit,0x156ca761u+uint32_t(id)*617u,j,count,range*(fine?1.:1.39));
            }else if(boat){
                if(!district)continue;
                const auto* tile=district->find(float(p.x),float(p.y));
                if(!tile||!tile->river||!tile->relief.draw)continue;
                uint32_t water=tile->at(float(p.x),float(p.y));
                if(((water>>29)&3)!=1||(water&255)>118)continue;
                p.z=.76+.018*std::sin(time*2.55+id);
                river(m,p,heading,camera,uint32_t(id),time,range,fade,fine,scene,&path,s,trip.speed);
            }else{
                double bank=county::flow::riderBank(trip.speed,true,[&](double h){return path.at(s+h);});
                groundfleet::riders::draw(m,terrain,traffic.grade,p,heading,true,uint32_t(id),
                    range,fade,time+trip.offset,fine?1.:1.55,&eye,bank,prints);
            }
        }
    }
}
}
