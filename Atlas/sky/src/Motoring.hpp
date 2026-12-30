#pragma once
// Included after the map reader and lit triangle helpers in Ridge.hpp.
// Indexes address the 2026-12-12 Ridge.bin extract, not OSM identifiers.
// Negative numbers traverse a two-way road in reverse. Roundabouts and
// separate carriageways follow the original one-way data.
#include <initializer_list>
#include "LocalJourneys.hpp"
#include "Coachwork.hpp"
#include "RoadModels.hpp"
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
    const auto& lo=route.nodes[segment-1];const auto& hi=route.nodes[segment];
    double speed=lo.speed+(hi.speed-lo.speed)*(t-lo.seconds)/(hi.seconds-lo.seconds);
    return {route.nearby(s,segment)*.66+(a+b)*.17,(b-a).unit(),
            std::clamp(std::min(s,route.nodes.back().metres-s)/50.,0.,1.),s,speed};
}

inline void RoadTraffic::draw(Mesh& m,const Land& terrain,Vec3 eye,Vec3 forward,double time,const reach::Window* district,bool fine,Mesh* prints,Scene* scene)const{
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
        // The twenty-four recorded cars keep the timing, body class and
        // paint of the pilot area. Additional traffic uses the national
        // pool without re-scheduling the local route a second time.
        namespace flow=county::flow;
        namespace road=groundfleet::road;
        size_t order=&car-cars.data();
        uint32_t id=flow::toss(uint32_t(order)*5377u+0x14b9u);
        if(car.model==Motorbike){
            if(range>=590.)continue;
            auto sample=[&](double t){return position(car,time+t).p;};
            double speed=(sample(.15)-sample(-.15)).length()/.3;
            double bank=flow::riderBank(speed,false,[&](double h){return sample(h/std::max(speed,.35));});
            groundfleet::riders::draw(m,terrain,grade,p,pose.heading,false,id,range,
                fade*std::clamp((590.-range)/120.,0.,1.),time,fine?1.:1.55,&eye,bank,prints);
            continue;
        }
        auto kind=car.model==Bus?flow::ServiceBus:car.model==2?flow::Van:car.model==1?flow::Estate:flow::Hatch;
        int style=road::trim(kind,flow::toss(id+89)>>24);
        auto palette=road::colours(kind,id,time,style);
        if(order<24){
            static constexpr Vec3 paint[]={{198,202,202},{50,73,98},{155,39,29},{50,52,54},
                {126,137,146},{237,236,221},{76,93,88},{166,171,179}};
            palette.coat=car.model==2?Vec3{231,229,217}:paint[car.colour%8];
            palette.detail=groundfleet::tint(palette.coat,.712);
            style=car.model==0?4:0;
        }
        auto level=road::grade(kind,range*(fine?1.:1.55),fine);
        road::cab(m,terrain,grade,p,pose.heading,kind,style,level,palette,range,fade,&eye,prints,pose.travel,pose.speed);
    }
    travel::nearby(*this,m,terrain,eye,forward,time,district,fine,prints,scene);
}
template<class Surface>
inline void roadVehicle(Mesh& m,Axis p,Axis heading,int model,int colourId,double range,double fade,Surface surface,bool fine=false){
    auto bay=coachwork::choose(p,model,colourId);
    int level=fine?2:range<476.?1:0;
    coachwork::park(m,p,heading,bay,fade,surface,level);
}

inline void RoadTraffic::body(Mesh& m,const Land& terrain,Axis p,Axis heading,int model,int colourId,double range,double fade,const RoadGrade* deck,bool fine){
    roadVehicle(m,p,heading,model,colourId,range,fade,[&](double x,double y){
        return deck?deck->height(terrain,x,y):terrain.meshHeight(x,y);
    },fine);
}
