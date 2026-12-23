#pragma once
// Included after the map reader and lit triangle helpers in Ridge.hpp.
// Indexes address the 2026-12-12 Ridge.bin extract, not OSM identifiers.
// Negative numbers traverse a two-way road in reverse. Roundabouts and
// separate carriageways follow the original one-way data.
#include <initializer_list>
#include "LocalJourneys.hpp"
#include "Coachwork.hpp"
inline void RoadTraffic::plan(const ridge::Map& map,const std::string& root){
    routes.clear();cars.clear();grade.reset();railDeck.reset();journeys.clear();
    auto make=[&](const char* name,const std::vector<int>& ways,double cruise,
                  double x,double y,std::initializer_list<double> phases,int seed,bool single=false){
        std::vector<Axis> path;
        std::vector<double> limits,offsets;
        for(int code:ways){
            int id=std::abs(code);
            if(id>=int(map.ways.size()))return;
            auto& w=map.ways[id];
            if(w.kind<ridge::Lane||w.kind>ridge::Dual)return;
            bool circle=(id==10279||id==10320||id==10316||id==10317||id==10311||
                         id==10312||id==10343||id==10344||id==10288||id==10322||
                         id==10323||id==10324||id==10345||id==10348||id==10349||id==10356);
            double pace=circle?7.5:cruise;
            if((id>=10169&&id<=10176&&id!=10173)||id==10200||id==10199||
               id==10183||id==10189||id==10252||id==10253||id==10266)pace=11.6;
            if(id==10196||id==10306||id==10347||id==10336||id==10290||id==10339)
                pace=std::min(pace,16.8);
            if(id==10319||id==10346||id==10300||id==10362)pace=15.2;
            for(size_t j=0;j<w.end-w.first;j++){
                auto& v=map.points[code>0?w.first+j:w.end-1-j];
                Axis centre{v.x,v.y,0};
                if(path.empty()){
                    if((centre-Axis{x,y,0}).length()>2)return;
                }else{
                    double gap=(centre-path.back()).length();
                    if(!j&&gap>.06)return; // refuse a changed database, never jump a junction
                    if(!j||gap<.15){
                        limits.back()=std::min(limits.back(),pace);continue;
                    }
                }
                path.push_back(centre);
                limits.push_back(pace);
                offsets.push_back((single?.038:circle?.12:.218)*w.width);
            }
        }
        if(path.size()<3)return;
        Route route{name,{}};
        auto& a=route.nodes;
        // Miter lane offsets. An acceleration envelope extends slow bends
        // backwards and accelerates out of them, in both directions.
        for(size_t i=0;i<path.size();i++){
            Axis u=i?(path[i]-path[i-1]).unit():(path[1]-path[0]).unit();
            Axis v=i+1<path.size()?(path[i+1]-path[i]).unit():u;
            Axis d=(u+v)*(offsets[i]/std::max(1.35,1.+u.dot(v)));
            Axis p=path[i]+Axis{-d.y,d.x,0};
            double distance=i?(p-a.back().p).length():0;
            if(i&&distance<.1)continue;
            double limit=limits[i];
            if(i&&i+1<path.size()){
                double radius=.5*((path[i]-path[i-1]).length()+(path[i+1]-path[i]).length())/
                              std::max((u-v).length(),.0001);
                limit=std::clamp(std::sqrt(2.25*radius),5.,limit);
            }
            a.push_back({p,i?a.back().metres+distance:0,0,limit});
        }
        if(a.size()<2)return;
        for(size_t i=a.size()-1;i>0;i--)
            a[i-1].speed=std::min(a[i-1].speed,std::sqrt(a[i].speed*a[i].speed+4.*(a[i].metres-a[i-1].metres)));
        for(size_t i=1;i<a.size();i++){
            double ds=a[i].metres-a[i-1].metres;
            a[i].speed=std::min(a[i].speed,std::sqrt(a[i-1].speed*a[i-1].speed+2.8*ds));
            a[i].seconds=a[i-1].seconds+2.*ds/(a[i].speed+a[i-1].speed);
        }
        route.left=route.right=a.front().p.x;
        route.bottom=route.top=a.front().p.y;
        for(const auto& node:a){
            route.left=std::min(route.left,node.p.x);route.right=std::max(route.right,node.p.x);
            route.bottom=std::min(route.bottom,node.p.y);route.top=std::max(route.top,node.p.y);
        }
        for(double phase:phases){
            int id=seed++;
            cars.push_back({routes.size(),phase,id%5==0?2:id%2,id%8});
        }
        routes.push_back(std::move(route));
    };
    // Findon to Ashington via the clockwise arcs of both roundabouts.
    make("A24 north",{-10363,10300,10362,10350,10365,10339,10320,
        10336,10360,10277,10335,10354,10331,10307,10314,10315,10349,10348,10345,
        10358,10364,10276,10326,10325,10328,10370,10297,10369,10329,10296},
        25.,10455,0,{.093,.297,.478,.77},2);
    make("A24 south",{10305,10330,10368,10295,10371,10327,10298,10359,10324,10323,10356,
        10352,10278,10353,10351,10318,10338,10337,10355,10306,10347,10317,
        10290,10361,10346,10319,10363},23.,11795,9000,{.14,.36,.55,.86},5);
    // From Storrington to the Steyning roundabout, returning along the
    // opposite side of the same road. No direction changes in view.
    make("A283",{-10166,-10188,-10199,-10200,-10170,-10169,-10176,-10252,-10175,
        -10266,-10253,-10196,-10147,10162,10345,10322,10324,10289,
        10321,10299,10332,10301,10308,10313,10340,10357,10304,10333,
        10311,10343,10344,10288,10312,
        -10333,-10304,-10357,-10340,-10313,-10308,-10301,-10332,-10299,-10321,
        10293,10356,10279,10349,10163,10147,10196,10253,10266,10175,10252,10176,
        10169,10170,10200,10199,10188,10166},20.,4443,9000,
        {.048,.177,.292,.358,.431,.55,.69105,.753,.86,.942},8);
    make("B2139",{10183,10271,10172,10203,10212,10213,10202,10190,10201,10195,10191,10173,10260,10189},
         16.,0,3602,{.17,.628},3);
    make("B2135",{10192,10272,10226,10233,10273,10234,10228,10263,10227},17.,15048,4434,{.213},12);
    make("Edburton Road",{10084},12.,22446,3384,{.39},13);
    make("A2037",{-10208,-10251,-10207,-10179,-10238,-10255,-10214,-10236,-10237,
         -10274,-10198,-10216,-10197,-10248,-10171},13.,17661,2344,{.31,.865},1);

    // Keep all 24 original, timed sightings (including the film's A283 van).
    if(routes.size()!=7)return;
    std::vector<size_t> target={143,138,212,50,35,9,50};
    // Additional corridors derived from the same Ridge extract, including
    // road restrictions. An incomplete or stale file retains the seven
    // original routes. Open and verify once during scene assembly.
    auto districts=[&]{
        std::ifstream input(root+"/TrafficRoutes.txt");
        std::string magic;
        size_t count,segments;
        if(!(input>>magic>>segments>>count)||magic!="SDTR6"||segments!=map.ways.size()||count>2000)return false;
        constexpr const char *names[]={"Single-track","Residential","Tertiary","Arterial"};
        constexpr double spacing[]={730.,500.,278.,156.};
        for(size_t i=0;i<count;i++){
            int family,n;
            double limit,x,y;
            if(!(input>>family>>limit>>x>>y>>n)||family<0||family>3||!(limit>=5&&limit<=25)||
                !(x>=0&&x<=2400000&&y>=0&&y<=900000)||n<1||n>256)return false;
            std::vector<int> ways(n);
            for(auto& id:ways)if(!(input>>id)||id==0||id<=-int(segments)||id>=int(segments))return false;
            make(names[family],ways,limit,x*.01,y*.01,{},0,family==0);
            if(routes.size()!=i+8)return false;
            double length=routes.back().nodes.back().metres;
            // Headways vary by district and by direction along a road.
            unsigned key=unsigned(i+712)*239u;
            double intensity=(.53+.96*ridge::grain(key))*length/spacing[family];
            target.push_back(std::max(1,int(intensity+ridge::grain(key+1))));
        }
        input>>std::ws;return input.eof();
    };
    if(!districts()){routes.resize(7);target.resize(7);}
    for(size_t j=0;j<routes.size();++j){
        std::vector<double> times;
        for(const auto& c:cars)if(c.route==j)times.push_back(c.phase);
        std::sort(times.begin(),times.end());
        // Split weighted gaps off-centre. Short groups can alternate with
        // open road, without allowing rear-end overlap on a slow bend.
        uint32_t seq=(uint32_t(j)+2771u)*17207u;
        const double minimum=1.87/routes[j].period();
        while(times.size()<target[j]){
            unsigned id=seq+=7717u;
            double phase=ridge::grain(id+4);
            if(!times.empty()){
                double best=0,gap=0,a=0;
                for(size_t k=0;k<times.size();++k){
                    double span=(k+1==times.size()?times[0]+1:times[k+1])-times[k];
                    if(span<2*minimum)continue;
                    double score=span*(.05+ridge::grain(id+83*uint32_t(k)));
                    if(score>best){best=score;gap=span;a=times[k];}
                }
                if(!best)break;
                double u=ridge::grain(id);
                double sub=u<.38?(.02+u*.287):(.137+(u-.38)*1.33);
                phase=std::fmod(a+minimum+(gap-2*minimum)*sub,1.);
            }
            int model=ridge::grain(id+1)<.147f?2:ridge::grain(id+2)<.413f?1:0;
            cars.push_back({j,phase,model,int(8*ridge::grain(id+3))});
            times.insert(std::lower_bound(times.begin(),times.end(),phase),phase);
        }
    }
    schedule(map);
}

inline double RoadTraffic::Route::location(double seconds)const{
    size_t segment;
    return locate(seconds,segment);
}
inline double RoadTraffic::Route::locate(double seconds,size_t& segment)const{
    if(seconds<=0){segment=1;return 0;}
    if(seconds>=period()){segment=nodes.size()-1;return nodes.back().metres;}
    auto b=std::upper_bound(nodes.begin(),nodes.end(),seconds,[](double x,const Node& n){return x<n.seconds;});
    segment=size_t(b-nodes.begin());
    auto& a=b[-1];double t=seconds-a.seconds;
    return a.metres+t*(a.speed+.5*(b->speed-a.speed)*t/(b->seconds-a.seconds));
}
// The centre and the two heading samples lie within 2.15 m of the same
// section. Find it once using the travel time, then walk adjacent nodes.
inline Axis RoadTraffic::Route::nearby(double distance,size_t i)const{
    if(distance<=0)return nodes.front().p;
    if(distance>=nodes.back().metres)return nodes.back().p;
    while(distance<nodes[i-1].metres)--i;
    while(distance>=nodes[i].metres)++i;
    auto& a=nodes[i-1];auto& b=nodes[i];
    return a.p+(b.p-a.p)*((distance-a.metres)/(b.metres-a.metres));
}
inline RoadTraffic::Pose RoadTraffic::position(const Vehicle& c,double time)const{
    const Route& route=routes[c.route];
    double t=std::fmod(time+c.phase*route.period(),route.period());
    if(t<0)t+=route.period();
    size_t segment;
    double s=route.locate(t,segment);
    Axis a=route.nearby(s-2.15,segment),b=route.nearby(s+2.15,segment);
    return {route.nearby(s,segment)*.66+(a+b)*.17,(b-a).unit(),
            std::clamp(std::min(s,route.nodes.back().metres-s)/50.,0.,1.)};
}

inline void RoadTraffic::draw(Mesh& m,const Land& terrain,Vec3 eye,Vec3 forward,double time,const reach::Window* district,bool fine)const{
    for(const Vehicle& car:cars){
        if(routes[car.route].distant(eye))continue;
        auto pose=position(car,time);
        Axis p=pose.p,delta=p-Axis{eye.x,eye.y,eye.z};
        if(delta.x*delta.x+delta.y*delta.y>2650.*2650.||pose.opacity<=0)continue;
        p.z=grade.height(terrain,p.x,p.y);
        delta.z+=p.z;
        if(delta.dot({forward.x,forward.y,forward.z})< -6.)continue;
        double range=delta.length();
        double fade=pose.opacity*std::clamp((2650.-range)/950.,0.,1.);
        if(fade<=0)continue;
        if(car.model==Bus||car.model==Motorbike)
            travel::onRoad(m,terrain,grade,p,pose.heading,car.model,car.colour,range,fade,time);
        else body(m,terrain,p,pose.heading,car.model,car.colour,range,fade,&grade,fine);
    }
    travel::nearby(*this,m,terrain,eye,forward,time,district,fine);
}
template<class Surface>
inline void roadVehicle(Mesh& m,Axis p,Axis heading,int model,int colourId,double range,double fade,Surface surface,bool fine=false){
        bool van=model==2,estate=model==1,near=range<290;
        double L=van?2.61:estate?2.32:2.09,W=van?1.:.89,H=van?2.28:estate?1.59:1.47;
        Axis F=heading,B={-F.y,F.x,0};
        auto floor=[&](double x,double y){
            Axis q=p+F*x+B*y;return surface(q.x,q.y);
        };
        // Fit pitch and roll to four wheel contacts, not the DTM gradient.
        double wb=L*.626,axle=W*.866;
        double fl=floor(wb,axle),fr=floor(wb,-axle),rl=floor(-wb,axle),rr=floor(-wb,-axle);
        p.z=(fl+fr+rl+rr)*.25+.018;
        F.z=(fl+fr-rl-rr)/(4*wb);B.z=(fl+rl-fr-rr)/(4*axle);
        F=F.unit();Axis U=F.cross(B).unit();B=U.cross(F);
        auto at=[&](double x,double y,double z){
            Axis q=p+F*(x*L)+B*(y*W)+U*(z*H*fade);
            return Vec3{float(q.x),float(q.y),float(q.z)};
        };
        auto begin=m.size();
        static constexpr Vec3 paint[]={{198,202,202},{50,73,98},{155,39,29},{50,52,54},
            {126,137,146},{237,236,221},{76,93,88},{166,171,179}};
        Vec3 colour=van?Vec3{231,229,217}:paint[colourId];
        if(fine&&model>=0&&model<3&&range<238.&&fade>=.999){
            coachwork::place(m,p-U*.018,F,B,U,model,colour);
            return;
        }
        Vec3 rubber{24,25,27},glass{44,64,78},sky{91,114,131};
        auto ring=[&](double rear,double nose,double w,double z){
            return std::array<Vec3,4>{at(rear,-w,z),at(nose,-w,z),at(nose,w,z),at(rear,w,z)};
        };
        if(range>890){
            // Retain roof, sides and glass as a small silhouette at long range.
            auto lo=ring(-1,1,1,.09),mid=ring(-.94,.93,.97,.51);
            auto roof=ring(van?-.91:estate?-.8:-.68,van?.42:.15,.75,.99);
            for(int i=0;i<4;i++){
                int j=(i+1)%4;
                ridge::quad(m,lo[i],lo[j],mid[j],mid[i],colour);
                ridge::quad(m,mid[i],mid[j],roof[j],roof[i],van&&i!=1?colour:glass);
            }
            ridge::quad(m,roof[0],roof[1],roof[2],roof[3],colour);
        }else{
        auto a=ring(-.98,.97,.94,.132),b=ring(-1,1,1,.366),c=ring(-.95,.93,.97,van?.49:.578);
        auto d=ring(van?-.98:-.91,van?.69:.47,.912,van?.53:.617);
        auto e=ring(van?-.927:estate?-.804:-.66,van?.452:.174,van?.857:.745,.944);
        auto roof=ring(van?-.89:estate?-.765:-.62,van?.406:.133,van?.77:.655,.997);
        for(int i=0;i<4;i++){
            int j=(i+1)%4;
            ridge::quad(m,a[i],a[j],b[j],b[i],ridge::scaled(colour,.78f),.49f);
            ridge::quad(m,b[i],b[j],c[j],c[i],colour);
            ridge::quad(m,c[i],c[j],d[j],d[i],colour);
            ridge::quad(m,d[i],d[j],e[j],e[i],van&&i!=1?colour:i==1?sky:glass,van&&i!=1?.88f:.62f);
            ridge::quad(m,e[i],e[j],roof[j],roof[i],colour);
        }
        ridge::quad(m,roof[0],roof[1],roof[2],roof[3],colour);
        if(near){
            for(float sign:{-1.f,1.f}){
                auto panel=[&](double x0,double x1,double y0,double y1,double bottom,double top,Vec3 colour){
                    ridge::quad(m,at(x0*sign,y0*sign,bottom),at(x1*sign,y0*sign,bottom),
                                 at(x1*sign,y1*sign,top),at(x0*sign,y1*sign,top),colour);
                };
                if(van){
                    // The cab's side glass is separate from the load box.

                    double s=sign;
                    ridge::quad(m,at(s>0?.108:.629,-.937*s,.561),at(s>0?.629:.108,-.937*s,.561),
                                at(s>0?.446:.108,-.891*s,.898),at(s>0?.108:.446,-.891*s,.898),glass,.71f);
                    panel(-.86,.86,-.949,-.947,.405,.45,{56,56,58});
                    panel(s>0?.047:-.072,s>0?.072:-.047,-.933,-.885,.568,.892,{157,156,148});
                    panel(s>0?-.76:.64,s>0?-.64:.76,-.922,-.918,.689,.724,{118,120,120});
                }else panel((-.17*sign)-.046,(-.17*sign)+.046,-.935,-.759,.612,.973,rubber);
                auto end=[&](float y,float w,float z,float h,Vec3 c){
                    float x=sign*1.004f;float b=sign*w;
                    ridge::quad(m,at(x,y-b,z),at(x,y+b,z),at(x,y+b,z+h),at(x,y-b,z+h),c);
                };
                if(sign>0){
                    end(0,.56,.287,.109,{33,37,40});
                    end(0,.55,.31,.015,{124,125,124});
                }else if(van){
                    ridge::quad(m,at(-1.004,.009,.396),at(-1.004,-.009,.396),
                                at(-.936,-.009,.928),at(-.936,.009,.928),{128,130,129});
                }
                end(0,.294,.22,.075,sign>0?Vec3{211,213,213}:Vec3{226,168,39});
                for(float yp:{-.744f,.744f})end(yp,.183,.34,.11,sign>0?Vec3{250,241,204}:Vec3{190,33,19});
                for(double centre:{-.626,.626}){
                    auto wheel=[&](int side,int k,double r){
                        double a=double(k)*.785398163;
                        return at(centre+r*std::cos(a)/L,sign*(.84+.182*side),(.327+r*std::sin(a))/H);
                    };
                    for(int k=0;k<8;k++){
                        int i=sign>0?k+1:k,j=sign>0?k:k+1;
                        ridge::triangle(m,wheel(1,0,0),wheel(1,i,.326),wheel(1,j,.326),rubber);
                        ridge::quad(m,wheel(1,j,.326),wheel(1,i,.326),wheel(0,i,.326),wheel(0,j,.326),rubber);
                    }
                    if(range<155)for(int k=0;k<8;k++){
                        int i=sign>0?k+1:k,j=sign>0?k:k+1;
                        auto rim=[&](int id,double r){
                            double a=double(id)*.785398163;
                            return at(centre+r*std::cos(a)/L,sign*1.033,(.327+r*std::sin(a))/H);
                        };
                        ridge::triangle(m,rim(0,0),rim(i,.188),rim(j,.188),{143,142,135});
                    }
                }
            }
        }
        }
        if(fade<1)for(size_t i=begin;i<m.size();i++){
            auto& c=m[i].c;
            c={float(.34+fade*(c.x-.34)),float(.34+fade*(c.y-.34)),float(.33+fade*(c.z-.33))};
        }
}

inline void RoadTraffic::body(Mesh& m,const Land& terrain,Axis p,Axis heading,int model,int colourId,double range,double fade,const RoadGrade* deck,bool fine){
    roadVehicle(m,p,heading,model,colourId,range,fade,[&](double x,double y){
        return deck?deck->height(terrain,x,y):terrain.meshHeight(x,y);
    },fine);
}
