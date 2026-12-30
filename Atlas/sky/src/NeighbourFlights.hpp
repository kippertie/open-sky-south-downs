#pragma once
#include "LadderRoutes.hpp"
#include "ClubSites.hpp"
#include "XCFlights.hpp"
#include <deque>
#include <tuple>

// Independent, lightweight traffic. One update per aircraft per second,
// staggered across frames. Keep the same flight on either side of a replay
// seek. Rendering (especially turning the head or zooming) never spawns it.
namespace neighbours {
enum Role {Climb,AlongRidge,LowWing,HighWing,Model};
struct Pose {
    V p;
    double h=0.,bank=0.,pitch=0.;
    Pose between(const Pose& b,double k)const{
        return {towards(p,b.p,k),h+angle(b.h-h)*k,ease(bank,b.bank,k),ease(pitch,b.pitch,k)};
    }
};
struct Neighbour {
    Role role=Climb;
    uint32_t id=0;
    double size=1.;
    Pose pose;
    double track=0.,groundspeed=0.;
    bool training=false;
    double power=.64,prop=0.;
};
inline double distinct(uint32_t id,int k,double lo,double hi){return ease(lo,hi,pick(id,k));}
inline double limit(double x,double magnitude){return std::clamp(x,-magnitude,magnitude);}
inline double polarSink(double tas,double z,double bank){
    using namespace instrument::polar;
    double load=1./std::max(.55,std::cos(bank));
    double scale=std::sqrt(load)*std::exp(z/19800.);
    double index=std::clamp(tas/scale-firstEas,0.,double(last));
    return interpolate(index,0).sink*load*scale;
}
inline V breeze(const Weather& w){return ahead(w.from)*(-w.speed);}
inline V flatCentre(V p){return {p.x,p.y,0.};}
inline bool clearStrip(V p){
    // Avoid thermalling on final or where the winch cable could be.
    auto near=[&](airdrome::Strip r,double height){
        return p.z<height&&std::abs(r.across(p.x,p.y))<630.&&std::abs(r.along(p.x,p.y)-r.length()*.5)<r.length()*.5+1100.;
    };
    return !near(airdrome::lasham,785.)&&!near(airdrome::parham,490.)&&!near(airdrome::ringmer,475.)&&
           !near(airdrome::bognor,420.)&&!near(airdrome::odiham,725.)&&
           !near(airdrome::goodwood,480.)&&!near(airdrome::shoreham,455.);
}
inline V returnVector(V p){
    // The two arms join below the shoulder, so a straight flight back to
    // the middle of the long ridge can cut through the missing quadrant.
    return p.y>20500.&&p.x<-13200.?V{-27900.,14300.,0}:V{9350.,6700.,0};
}
inline V club(int n){
    constexpr V points[]={{-34200.,35590.,0.},{5290.,7030.,0.},{46080.,6040.,0.},
                          {10900.,3930.,0.},{-26820.,11660.,0.},
                          {-7412.,-6944.,0.},{-28300.,40735.,0.}};
    return points[n%7];
}
inline V advection(const Weather& w,V p){
    return breeze(w)*(1.+.12*clip(p.z/1500.));
}
inline V projected(Pose a,double speed,double t){
    double half=.5*9.81*std::tan(a.bank)*t/speed;
    double path=t*speed*(std::abs(half)<1.e-5?1.:std::sin(half)/half);
    return a.p+ahead(a.h+half)*path;
}
// A read-only estimate of the pilot's path, including a little extra
// room for the tug and line. No steering or weather data flows back.
struct PilotTrack {
    Pose a{};
    V wind{};
    double speed=0.,time=0.;
    bool towing=false,turning=false;
    explicit PilotTrack(const Flight* own){
        if(!own||own->crashed||own->tas<14.)return;
        const auto& f=*own;
        speed=std::clamp(f.tas,14.,85.);time=f.time;
        a={{f.x,f.y,f.z},f.hdg,limit(f.bank,1.05),f.pitch};
        wind={f.windEast,f.windNorth,limit(f.climb,9.)};
        towing=f.tow.engaged();
        if(towing)a.p=towards(a.p,f.tow.tug,.5);
        turning=!towing&&std::abs(f.bank)>.31;
    }
    V at(double t)const{return projected(a,speed,t-time)+wind*(t-time);}
    V centre()const{
        return a.p+across(ahead(a.h))*(sq(speed)/(9.81*std::tan(a.bank)));
    }
    bool close(V p,double range=1500.)const{
        return speed>0.&&std::abs(a.p.z-p.z)<165.&&
               std::abs(a.p.x-p.x)<range&&std::abs(a.p.y-p.y)<range;
    }
};
// After the release the pilot and the tug can be many kilometres
// apart. Keep the tug and its trailing line visible to other aircraft
// without exposing Flight or the full path planner to the traffic code.
struct Watches {
    PilotTrack glider,tug{nullptr};
    explicit Watches(const Flight* f,const Weather& w):glider(f){
        if(!f)return;
        auto& t=f->tow;
        if(t.destination==towing::None||t.engaged()||t.tugGround)return;
        V wind=breeze(w),air=flatCentre(t.velocity-wind);
        if(flat(air)<14.)return;
        // Centre the protected region behind the aeroplane, where a
        // crossing aircraft would also need to clear the trailing rope.
        tug.a={t.tug-air.unit()*22.,bearing(air),limit(t.bank,.75),t.pitch};
        tug.wind=wind;tug.wind.z=limit(t.velocity.z,9.);
        tug.time=f->time;tug.speed=flat(air);tug.towing=true;
    }
};
struct Glider {
    Neighbour air;
    V goal;
    double tas=30.,transit=36.,circle=27.,radius=113.;
    double top=1110.;
    int localClub=-1;
    Excursion region;
    double nextChoice=0.,leave=0.,nextCheck=0.,averaged=0.;
    int laps=0;
    soaring::ThermalCore marker{};
    bool circling=false;
    double avoidUntil=-1.,escapeHeading=0.;
    // Neighbours have staggered sample times. Read the latest completed
    // interval at this aircraft's instant, never the one-second lead point.
    Pose observe(double time)const{
        if(frames.size()<2||time>=last)return air.pose;
        auto span=std::min(1.,last-start);
        return frames[frames.size()-2].between(frames.back(),clip(1.-(last-time)/span));
    }
    double period()const{return 2.*(right-left+M_PI*radius);}
    double westEntry=820.;
    bool committed=false;
    double approach(const std::vector<Glider>& company,double distance)const{
        // The ridge is on the right of the eastbound aircraft. Project
        // traffic returning from the bend onto the same along-ridge axis.
        // Choose when to ease south before turning out into the wind.
        // Keep the selected curve for the whole approach.
        double chosen=820.,best=-1.;
        for(double width:{820.,1490.,2220.,585.}){
            double worst=180.;
            for(const auto& g:company){
                if(&g==this||g.lane!=lane)continue;
                double u=cycle(g.progress,g.period());
                if(u>g.right-g.left+M_PI*g.radius)u-=g.period();
                double time=(left+distance-g.left-u)/(tas+g.tas);
                if(time<0.||time>distance/tas+3.)continue;
                for(double error:{-2.5,0.,2.5}){
                    double remaining=distance-(time+error)*tas;
                    double away=remaining+left-g.left;
                    if(away<=0.||remaining<=0.)continue;
                    double mine=ease(94.,-radius,fade(1.-remaining/width))+offset;
                    double theirs=ease(g.radius,-43.,fade(away/1170.))+g.offset;
                    worst=std::min(worst,std::abs(mine-theirs));
                }
            }
            if(worst>best){best=worst;chosen=width;}
        }
        return chosen;
    }
    void pace(const std::vector<Glider>& company,double dt){
        // Don't tailgate through a reversal. Measure the gap along the
        // lift band, including the two turns, even over a curved spur.
        double goalSpeed=transit;
        double phase=progress/period();
        for(const auto& g:company)if(&g!=this&&lane==g.lane){
            double gap=cycle(g.progress/g.period()-phase,1.)*period();
            if(gap<1080.)goalSpeed=std::min(goalSpeed,g.tas+(gap-640.)/17.);
        }
        tas+=limit(std::clamp(goalSpeed,25.5,41.)-tas,.45*dt);
        double toTurn=period()-M_PI*radius-cycle(progress,period());
        if(toTurn>2440.)committed=false;
        else if(toTurn>2250.&&!committed){
            westEntry=approach(company,toTurn);committed=true;
        }
    }
    // Predict relative motion, including the arc of an established turn.
    // The common wind cancels. This is a visual lookout model, separate
    // from the pilot's controls and the computer's receiver image.
    V sidestep{},sideVelocity{},sideGoal{};
    double passUntil=-1.e9;
    void watchPilot(const PilotTrack& pilot,const Weather& w,double t){
        const auto& me=air.pose;
        if(!pilot.close(me.p))return;
        if(pilot.turning&&marker.radius>0.&&!circling&&flat(pilot.centre()-V{marker.x,marker.y,0.})<283.)
            hand=pilot.a.bank>0.?1:-1;
        if(lane<0?t<avoidUntil:t<passUntil)return;
        V forward=ahead(me.h);
        double radius=pilot.towing?188.:pilot.turning?150.:113.;
        for(double s=1.;s<=16.;s+=1.){
            V difference=pilot.at(t+s)-(projected(me,tas,s)+breeze(w)*s);
            if(std::abs(difference.z)>85.||flat(difference)>radius)continue;
            if((pilot.at(t)-me.p).dot(forward)<-52.&&flat(difference)>flat(pilot.at(t)-me.p))continue;
            if(lane>=0){
                // Move out towards open ground without chasing the pilot
                // around the ridge. Hold the adjustment through the pass.
                sideGoal=across(forward)*172.;passUntil=t+std::max(s+5.,10.);
            }else{
                bool turnRight=!pilot.turning||across(forward).dot(pilot.centre()-me.p)<0.;
                escapeHeading=angle(me.h+(turnRight?.45:-.45));
                avoidUntil=t+std::max(6.,s+3.);
                circling=false;marker={};nextChoice=avoidUntil+6.;
            }
            break;
        }
    }
    void lookAhead(const std::vector<Glider>& company,double time){
        if(circling||time<avoidUntil)return;
        Pose me=air.pose;
        double urgency=12.,alter=0.;
        V forward=ahead(me.h),rightWing=across(forward);
        for(const auto& g:company){
            if(&g==this)continue;
            V offset=g.air.pose.p-me.p;
            if(std::abs(offset.x)>960.||std::abs(offset.y)>960.||std::abs(offset.z)>84.)continue;
            Pose other=g.observe(time);
            offset=other.p-me.p;
            if(offset.dot(forward)<-30.||std::abs(offset.z)>64.)continue;
            double current=flat(offset);
            for(double s=1.;s<urgency;s+=1.){
                double closest=flat(projected(other,g.tas,s)-projected(me,tas,s));
                if(closest>std::min(110.,current-3.))continue;
                urgency=s;
                double side=g.circling?V{g.marker.x-me.p.x,g.marker.y-me.p.y,0.}.dot(rightWing):offset.dot(rightWing);
                // Restrict mutual right turns to near-reciprocal
                // headings (within 25 degrees). On oblique crossings
                // two simultaneous right turns can erase the offset.
                bool headOn=std::cos(other.h-me.h)<-.91;
                // Go round a circling aircraft. Meet head-on traffic
                // with a right turn. On a crossing prefer passing behind.
                double direction=g.circling?(side>0.?-1.:1.):headOn?1.:
                    (ahead(other.h).dot(rightWing)>0.?-1.:1.);
                alter=direction*(g.circling?.90:.68);
            }
        }
        if(alter!=0.){
            escapeHeading=angle(me.h+alter);avoidUntil=time+std::max(6.,urgency+3.);
            marker={};nextChoice=avoidUntil+6.;
        }
    }
    // A joiner follows the direction of the established turn. Avoid
    // entering the same level and orbit as another pilot. The angular
    // check allows a pair already on opposite sides to keep circling.
    bool sharing(const std::vector<Glider>& company,double time){
        if(!marker.radius)return false;
        double nearest=1.e9;
        int established=hand;
        bool crowded=false;
        for(const auto& g:company){
            if(&g==this||g.lane>=0||!g.marker.radius)continue;
            if(!g.circling&&air.id<g.air.id)continue;
            if(flat(V{g.marker.x-marker.x,g.marker.y-marker.y,0.})>317.)continue;
            Pose other=g.observe(time);
            double dz=std::abs(other.p.z-air.pose.p.z);
            if(!circling&&g.circling&&dz<nearest){established=g.hand;nearest=dz;}
            if(dz>76.)continue;
            double d=flat(other.p-air.pose.p);
            if(!circling){
                if(g.circling||air.id>g.air.id)crowded=true;
            }else if(g.circling&&air.id>g.air.id&&(g.hand!=hand||d<165.))crowded=true;
        }
        hand=established;return crowded;
    }
    int hand=1;
    int lane=-1;
    double progress=0.,left=0.,right=0.,offset=0.,ref=185.;
    std::deque<Pose> frames;
    double start=0.,last=0.;
    uint32_t roll(int stream=0)const{return fronts::key(laps,stream,air.id);}
    // Some pilots stay local. In a short arm of an L-shaped map a
    // uniform long-leg bias otherwise empties the whole area within
    // minutes. Choose short legs from the observed bands near home.
    V localLeg(const Routes& r,const Weather& w,V p)const{
        V home=club(localClub);
        double d=flat(p-home),phase=distinct(roll(78),79,0.,2.*M_PI);
        // A varied turning radius and an upwind bias leave room to
        // drift during the climb. At the edge, fly a shorter leg home.
        double reach=distinct(air.id,77,7800.,12900.);
        V centre=home+ahead(phase)*(d>reach*.9?1920.:reach*.57)-breeze(w)*125.;
        double best=1.e30;V picked=centre;
        int i=0;
        for(auto& c:r.cruise){
            ++i;
            V q=c.point();
            double radius=flat(q-home),leg=flat(q-p);
            if(radius<1860.||radius>reach*1.28||leg<4000.||!RangeGrid::inside(q.x,q.y,1790.))continue;
            if(d>reach*.94&&radius>reach*.61)continue;
            V trail=(q-p).unit();
            double weight=(.021+pick(roll(81),i))*(1.+sq(flat(q-centre)/3220.))*
                          (1.+sq((leg-reach*.88)/5850.))*(1.4-.64*std::abs(c.course().dot(trail)))/
                          std::sqrt(std::min(32,c.count));
            if(weight<best){best=weight;picked=q;}
        }
        return best<1.e29?picked:home;
    }
    // From the aggregate straight sections, choose a plausible destination,
    // then prefer a climb along that line. No knowledge of future air.
    void route(const Routes& r,const Weather& w,double time){
        auto& a=air.pose;
        ++laps;
        V c=flatCentre(a.p);
        if(region.active){
            if(flat(goal-c)<1530.||laps==1)goal=region.next(c,breeze(w),roll(101));
            transit=distinct(air.id,5,34.,40.)+(w.pattern==fronts::Strong?2.:0.);
            marker={};circling=false;averaged=0.;
            nextChoice=time+distinct(roll(),2,14.,43.);
            return;
        }
        V favour=c+ahead(a.h)*8100.;
        if(!RangeGrid::inside(favour.x,favour.y,1100.))favour=returnVector(c);
        auto& field=r.pickCell(r.cruise,roll(),favour,11800.);
        goal=field.point();
        V along=field.course();
        if(along.dot(goal-c)<0.)along=along*(-1.);
        if(flat(goal-c)<4200.)goal=goal+along*6000.;
        if(!RangeGrid::inside(goal.x,goal.y,1500.)||
           !RangeGrid::inside(.5*(c.x+goal.x),.5*(c.y+goal.y),500.))goal=returnVector(c);
        if(localClub>=0)goal=localLeg(r,w,c);
        else if(w.pattern==fronts::SeaBreeze&&pick(roll(),62)<.63&&std::abs(c.y)<16300.){
            goal.x=std::clamp(c.x+std::copysign(distinct(roll(),63,6700.,16000.),along.x),-39700.,62700.);
            goal.y=fronts::axisY(fronts::at(w,time),goal.x,a.p.z,a.p.z-90.,time);
        }
        double v=std::clamp(.61*field.speed+.39*37.5,33.5,42.);
        transit=std::clamp(v+distinct(air.id,5,-.8,2.85),30.,43.);
        marker={};circling=false;averaged=0.;
        nextChoice=time+distinct(roll(),2,39.,89.);
    }
    bool choose(const Land& land,const Weather& w,double time,std::vector<soaring::ThermalCore>& query,bool initial){
        V p=air.pose.p;
        double floor=p.z-land.flowHeight(p.x,p.y);
        top=soaring::workingBand(land,w,time);
        if(p.z>top-22.)return false;
        V d=flatCentre(goal-p).unit();
        bool urgent=floor<(region.active?445.:370.);
        V probe=p+d*(initial||urgent?0.:1530.);
        double range=initial?2830.:urgent?2160.:1830.;
        if(region.active)range=initial?3470.:urgent?3250.:2160.;
        soaring::thermalCores(land,w,time,p.z,probe.x,probe.y,range,query);
        double best=-1.e6;
        soaring::ThermalCore chosen{};
        for(auto& q:query){
            V target{q.x,q.y,p.z};
            if(q.lift<(urgent?1.22:1.86)||q.radius<(urgent?93.:125.)||!RangeGrid::inside(q.x,q.y,1330.)||!clearStrip(target))continue;
            if(p.z<land.flowHeight(q.x,q.y)+152.||(q.base>0.&&p.z+76.>q.base))continue;
            if(region.active){
                if(!Excursion::open(target,2020.)||Excursion::water(land,target))continue;
                double clearance=p.z-land.flowHeight(q.x,q.y);
                if(region.local&&flat(target-region.a)<1500.&&clearance<515.)continue;
                if(clearance<470.&&Excursion::obstacle(land,target,270.)>p.z-80.)continue;
            }
            double distance=flat(target-p);
            double arrival=initial?0.:distance/std::max(21.,tas);
            if(q.remaining<arrival+(urgent?23.:55.))continue;
            double offset=(target-p).unit().dot(d);
            double quality=std::min(4.25,q.lift)*std::exp(-.62*sq(116./q.radius))+
                    .24*clip((q.remaining-arrival)/160.)+.23*pick(q.id,int(air.id));
            double score=quality-(urgent?.00067:initial?.00044:.00021)*distance+(urgent||initial?0.:.82)*offset;
            if(localClub>=0&&!urgent&&!initial){
                double fromHome=flat(target-club(localClub));
                score-=.38*sq(std::max(0.,fromHome-7380.)/2830.);
            }
            if(region.active){
                double offset=region.distance(target);
                score-=(urgent?.26:.65)*sq(std::max(0.,offset-(region.local?5800.:4350.))/2570.);
            }
            if(score>best){chosen=q;best=score;}
        }
        if(best<-1.e5)return false;
        double targetRadius=std::clamp(chosen.radius*.59,109.,128.)+distinct(air.id,20,-5.,5.);
        if(region.active&&initial){
            // A narrow hot point may still sink across a full glider turn.
            double bank=atan(sq(circle)/(targetRadius*9.81));
            if(soaring::ringLift(land,w,time,chosen,targetRadius)<polarSink(circle,p.z,bank)+.14)return false;
        }
        marker=chosen;
        hand=marker.id%2?1:-1;
        radius=targetRadius;
        circling=initial;
        averaged=0.;
        leave=time+distinct(roll(),17,115.,250.)+(initial?0.:flat(V{marker.x,marker.y,0.}-p)/tas);
        if(initial){
            double theta=distinct(air.id,13,-M_PI,M_PI);
            V spoke=ahead(theta);
            V centre{chosen.x,chosen.y,p.z};
            air.pose.p=centre+spoke*radius;
            air.pose.h=theta+hand*(M_PI*.5);
            tas=circle;
            air.pose.bank=hand*atan(sq(tas)/(radius*9.81));
        }
        return true;
    }
    bool depart(const Land& land,const Weather& w,const Routes& routes,double time,
                std::vector<soaring::ThermalCore>& query,Excursion area){
        region=area;
        auto id=air.id;
        V p=towards(area.a,area.b,pick(id,8));
        V side=ahead(distinct(id,10,0.,2.*M_PI));
        V q=p+side*(area.local?distinct(id,12,1900.,4430.):distinct(id,12,0.,3950.))-breeze(w)*95.;
        if(Excursion::open(q,1920.)&&!Excursion::water(land,q))p=q;
        double ground=land.flowHeight(p.x,p.y);
        top=soaring::workingBand(land,w,time);
        if(top-ground<370.)return false;
        double height=std::clamp((top-ground)*distinct(id,7,.53,.84),301.,1180.);
        air.pose={{p.x,p.y,ground+height},0.,0.,-.01};
        circle=distinct(id,4,26.,29.);
        route(routes,w,time);
        tas=transit;air.pose.h=bearing(goal-p);
        // Only seed in active, reachable lift. Some pilots are already
        // established, others are still on the way into the climb.
        bool inTurn=pick(id,13)<(area.local?.68:.39);
        for(int k=0;k<3;++k){
            air.pose.p.z=ground+std::max(261.,height-137.*k);
            if(choose(land,w,time,query,inTurn)){
                V pos=air.pose.p;
                return pos.z-land.flowHeight(pos.x,pos.y)>192.&&
                       Excursion::obstacle(land,pos,330.)<pos.z-53.&&w.rainAt(land,pos.x,pos.y,pos.z,time)<.17;
            }
            if(air.pose.p.z<=ground+261.)break;
        }
        return false;
    }
    bool seed(const Land& land,const Weather& w,const Routes& routes,double time,int index,
              std::vector<soaring::ThermalCore>& query){
        double x=distinct(air.id,3,-34700.,55800.);
        V bias=index<10?club(index):V{x,distinct(air.id,8,1300.,16400.),0.};
        double focus=index<5?2940.:index<10?6850.:15300.;
        if(index%13==0||index==1||index==2){
            localClub=index%13;
            bias=club(localClub);focus=index<3?2940.:5180.;
        }
        bool wants=index<4||index%3==0;
        auto& field=routes.pickCell(wants?routes.turns:routes.cruise,air.id,bias,focus);
        V p=field.point()+V{distinct(air.id,10,-420.,420.),distinct(air.id,11,-420.,420.),0.};
        if(!RangeGrid::inside(p.x,p.y,1540.))p=towards(field.point(),returnVector(p),.09);
        if(!RangeGrid::inside(p.x,p.y,1020.))return false;
        V d=field.course()*(pick(air.id,12)<.5?1.:-1.);
        if(wants)d=(returnVector(p)-p).unit();
        double ground=land.flowHeight(p.x,p.y);
        double h=ground+std::clamp(field.height,415.,1100.);
        top=soaring::workingBand(land,w,time);
        if(top<ground+309.)return false;
        h=std::clamp(h+distinct(air.id,7,-74.,90.),ground+265.,std::min(top-39.,w.pattern==fronts::Strong?1100.:982.));
        air.pose={{p.x,p.y,h},bearing(d),0.,-.01};
        circle=distinct(air.id,4,26.67,29.83);
        route(routes,w,time);
        tas=transit;
        // Test actual air in the current column, including weak days.
        // If nothing is working lower down there is no gaggle to seed.
        bool found=false;
        for(int k=0;k<3&&!found;k++){
            if(k)air.pose.p.z=std::max(ground+247.,h-152.*k);
            found=choose(land,w,time,query,wants);
        }
        if(!found)return false;
        if(!wants){marker={};nextChoice=time+distinct(air.id,35,8.,66.);}
        return true;
    }
    void update(const Land& land,const Weather& w,const Routes& routes,double time,double dt,
                std::vector<soaring::ThermalCore>& query,const std::vector<Glider>& company,const Watches& watches){
        Pose& a=air.pose;
        V p=a.p;
        Wind v=w.sample(land,p.x,p.y,p.z,time);
        V drift{v.x,v.y,0.};
        double height=p.z-land.flowHeight(p.x,p.y);
        V course=ahead(a.h);
        auto safe=[](V q){return RangeGrid::inside(q.x,q.y,710.);};
        V ahead23=p+(course*tas+drift)*23.;
        bool edge=!safe(ahead23)||!safe(p);
        if(region.active)edge=!Excursion::open(ahead23,1140.)||!Excursion::open(p,980.)||
                              (Excursion::water(land,ahead23)&&Excursion::water(land,towards(p,ahead23,.53)));
        if(edge){
            goal=region.active?region.inward(p):localClub>=0?club(localClub):returnVector(p);
            circling=false;marker={};
            nextChoice=std::max(nextChoice,time+11.);
        }else{
            if(marker.radius>0.){
                bool present=soaring::thermalColumn(land,w,time,marker,&p.z,1,&marker)>0;
                if(!present||time>leave||marker.lift<.93||marker.remaining<4.||p.z>=top||
                    (marker.base>0.&&p.z+59.>marker.base)||
                    (circling&&averaged<(height<365.?.075:.28)&&time>nextCheck)||v.rain>.24)route(routes,w,time);
            }
            if(marker.radius==0.){
                if(flat(goal-p)<815.)route(routes,w,time);
                if(time>=nextChoice||(height<310.&&time>=nextCheck)){
                    choose(land,w,time,query,false);
                    nextCheck=time+7.;nextChoice=time+distinct(roll(),14,11.,25.);
                }
            }
        }
        if(!edge&&sharing(company,time)){
            route(routes,w,time);
            // Roll out along the tangent rather than cutting the circle.
            escapeHeading=a.h+a.bank*.30;avoidUntil=time+12.;
        }
        if(!edge){
            watchPilot(watches.glider,w,time);
            if(watches.tug.speed)watchPilot(watches.tug,w,time);
            lookAhead(company,time);
        }
        V aim=flatCentre(goal-p).unit();
        double feed=0.;
        if(marker.radius>0.){
            V delta{marker.x-p.x,marker.y-p.y,0.};
            double distance=flat(delta);
            if(!circling&&distance<radius+41.){circling=true;nextCheck=time+29.;averaged=0.;}
            // Track a tangent on entry. Blend radial error into tangent
            // velocity so an off-centre circle tightens instead of drifting.
            V in=delta.unit(),side=across(in)*(-hand);
            if(circling){
                aim=(side+in*limit((distance-radius)/77.,1.65)).unit();
                feed=hand*tas/std::max(radius,distance*.77);
            }else{
                double t=std::min(.96,radius/std::max(1.,distance));
                aim=in*std::sqrt(1.-t*t)+side*t;
            }
        }
        // The climb drifts with the air mass. Only apply the full crab
        // correction when following a fixed ground course.
        V relative=aim*tas-drift*(marker.radius>0?.141:1.);
        if(!edge&&time<avoidUntil)relative=ahead(escapeHeading)*tas;
        double error=angle(bearing(relative)-a.h);
        double gain=time<avoidUntil&&!edge?.29:.49;
        double targetBank=limit(atan((feed+error*gain)*tas/9.81),.81);
        double bank=a.bank+limit(targetBank-a.bank,.39*dt);
        double omega=9.81*tan(.5*(bank+a.bank))/tas;
        double turnRate=omega*dt;
        double slow=circling?1.:marker.radius>0.?fade(1.-(flat(V{marker.x,marker.y,0.}-p)-150.)/620.):0.;
        double accel=limit((ease(std::min(transit,31.+.023*std::max(0.,height-237.)),circle,slow)-tas)*.31,.59);
        double speed=tas+.5*accel*dt;
        double sink=polarSink(speed,p.z,bank);
        double net=v.z-sink;
        averaged=ease(averaged,net,1.-exp(-dt/12.));
        double climb=net-accel*speed/9.81;
        // A visual neighbour is not a second flight model. Blend towards
        // a terrain-clear route envelope only if it gets stranded low.
        V look=p+(course*speed+drift)*14.;
        double buffer=std::max(land.flowHeight(look.x,look.y)+126.,land.flowHeight(p.x,p.y)+117.)-p.z;
        if(region.active){
            // Earlier terrain clearance on the high ground to the west.
            // A distant hill should not produce a sudden pull-up.
            for(double sec:{4.,26.,43.,64.}){
                V q=projected(a,speed,sec)+drift*sec;
                double plateau=land.flowHeight(q.x,q.y);
                double clear=plateau+151.;
                if(p.z-plateau<455.)clear=std::max(clear,Excursion::obstacle(land,q,335.)+58.);
                buffer=std::max(buffer,clear-p.z-sec*1.58);
            }
        }
        if(buffer>-65.)climb=std::max(climb,std::min(3.6,(buffer+32.)/12.));
        V velocity=ahead(a.h+turnRate*.5)*speed+drift;
        a.p=p+V{velocity.x,velocity.y,climb}*dt;
        a.pitch=ease(a.pitch,limit(.016-(sink+accel*speed/9.81)/tas,.135),std::min(.72,dt*.68));
        a.h=angle(a.h+turnRate);a.bank=bank;tas+=accel*dt;
    }
};


inline Pose ridgePose(const Land& land,const Weather& w,const Lane& track,Glider& g,double time,double dt){
    auto line=[&](double d){return track.patrol(d,g.radius,g.left,g.right,g.offset,g.westEntry);};
    auto heading=[&](double d){
        V aim=(line(d+43.)-line(d-43.)).unit();
        double side=breeze(w).dot(across(aim));
        return bearing(aim)-asin(limit(side/g.tas,.77));
    };
    double d=g.progress;
    const V tangent=(line(d+8.)-line(d-8.))*(1./16.);
    double v=std::max(13.,g.tas+breeze(w).dot(tangent.unit()));
    double advance=v/std::clamp(flat(tangent),.70,1.45);
    g.progress+=advance*dt;
    d=g.progress;
    auto p=line(d);
    double h=heading(d);
    double bank=limit(atan(angle(heading(d+47.)-heading(d-47.))*advance*g.tas/(94.*9.81)),.73);
    if(time>g.passUntil)g.sideGoal={};
    if(dt>0.&&(g.sideGoal.dot(g.sideGoal)+g.sidestep.dot(g.sidestep)>1.e-4)){
        V desired=(g.sideGoal-g.sidestep)*.181;
        if(flat(desired)>13.)desired=desired.unit()*13.;
        V accel=(desired-g.sideVelocity)*.51;
        if(flat(accel)>3.5)accel=accel.unit()*3.5;
        g.sidestep=g.sidestep+g.sideVelocity*dt+accel*(.5*dt*dt);
        g.sideVelocity=g.sideVelocity+accel*dt;
        p=p+g.sidestep;
        bank=limit(bank+atan(across(ahead(h)).dot(accel)/9.81),.79);
        h=bearing(ahead(h)*g.tas+g.sideVelocity);
    }
    double floor=land.flowHeight(p.x,p.y);
    auto height=[&](double offset){V a=line(d+offset);return land.flowHeight(a.x,a.y);};
    // Use the ridge crest as a long wavelength datum. Don't trace each
    // concavity down to its floor at constant AGL.
    double mean=.28*floor+.23*(height(-385.)+height(385.))+.13*(height(-920.)+height(920.));
    double target=mean+g.ref;
    if(dt<=0.){p.z=std::max(target,floor+105.);return {p,h,bank,-.01};}
    const auto& a=g.air.pose;
    auto vlocal=w.sample(land,p.x,p.y,a.p.z,time);
    double sink=polarSink(g.tas,a.p.z,bank);
    double net=vlocal.z-sink;
    double climb=limit(net+limit((target-a.p.z)/44.,1.37),3.7);
    double ridgeAhead=std::max({height(174.),height(390.),height(670.),floor});
    climb=std::max(climb,std::min(4.25,(ridgeAhead+136.-a.p.z)/13.));
    p.z=a.p.z+climb*dt;
    return {p,h,ease(a.bank,bank,std::min(1.,dt*.69)),.016-sink/g.tas};
}

// Local light aircraft. Closed routes smooth the bends between airfield
// transits, with measured arc length so a short leg doesn't slow a propeller
// aircraft to a crawl. None uses the gliding club's launch runway.
struct Circuit {
    Lane track;
    Circuit(std::initializer_list<V> controls){
        int n=int(controls.size());
        auto knot=[&](int i){return controls.begin()[(i+n)%n];};
        for(int k=0;k<n;k++){
            V a=knot(k),b=knot(k+1),m=(b-knot(k-1))*.5,r=(knot(k+2)-a)*.5;
            int steps=std::max(24,int(flat(b-a)/70.));
            for(int i=0;i<steps;i++){
                double t=double(i)/steps;
                V point=towards(a,b,t)+(m-(b-a))*(t*(1.-t)*(1.-t))+((b-a)-r)*(t*t*(1.-t));
                if(!track.trace.empty())track.length+=flat(point-track.trace.back());
                point.z=track.length;track.trace.push_back(point);
            }
        }
        track.length+=flat(knot(0)-track.trace.back());
        V last=knot(0);last.z=track.length;
        track.trace.push_back(last);
    }
    V point(double d)const{return track.at(cycle(d,track.length));}
    Pose travel(const Weather& w,double t,uint32_t id,double height,double speed,int sign,double phase)const{
        double d=phase*track.length+speed*t*sign;
        auto course=[&](double offset){
            V velocity=(point(d+offset+63.)-point(d+offset-63.)).unit()*(speed*sign);
            return bearing(velocity-breeze(w));
        };
        V p=point(d);
        p.z=height+15.*std::sin(d*.00048+id*.0006);
        double curvature=angle(course(121.)-course(-121.))*sign/242.;
        return {p,course(0.),limit(atan(curvature*speed*speed/9.81),.51),.028+.007*cos(d*.00048+id*.0006)*sign};
    }
};
#include "ClubCircuits.hpp"
#include "PassingTraffic.hpp"
struct ModelSite {
    V pilot;
    double heading,scale,span,phase;
    uint32_t id;
    V track(double t)const{
        double theta=t*13.9/scale+phase;
        double x=scale*std::sin(theta);
        double y=51.+17.*std::sin(theta*2.)+6.*std::cos(theta);
        V p=pilot+across(ahead(heading))*x+ahead(heading)*y;
        p.z+=23.+6.6*sin(theta*2.+.7)+3.6*cos(theta-.3);
        return p;
    }
    Pose at(double t,const Weather& w)const{
        auto velocity=[&](double s){return (track(s+.06)-track(s-.06))*(1./.12)-breeze(w)*.61;};
        V v=velocity(t);
        double rate=angle(bearing(velocity(t+.2))-bearing(velocity(t-.2)))/.4;
        return {track(t),bearing(v),limit(atan(flat(v)*rate/9.81),1.16),limit(atan2(v.z,flat(v)),.54)};
    }
};
inline void slopeSites(const Land& land,const Weather& w,std::vector<ModelSite>& sites){
    if(w.speed<2.1||w.speed>14.8||fronts::dense(w.pattern)||w.pattern==fronts::Thunder)return;
    struct Location{int x,y;unsigned winds;};
    // Wind sectors clockwise from N. Butser, Caburn, Firle, Bo Peep,
    // Long Man, Butts Lane and Beachy Head. These are simulator sites.
    constexpr Location locations[]={{-30315,12320,0x63},{42422,1008,0x18},{44814,-2149,0x81},
        {47411,-2959,0x03},{51188,-4743,0xe1},{55993,-6284,0x07},{57074,-12046,0x18}};
    unsigned from=1u<<(int(std::round(w.from/(45.*rad)))&7);
    int i=0;
    Weather ridge=w;ridge.thermal=0.;ridge.turbulence=0.;ridge.day=0;ridge.pattern=fronts::Ordinary;
    for(auto site:locations){
        uint32_t id=fronts::key(i++,173,w.seed);
        if(!(site.winds&from))continue;
        double best=-1.e8;V station{};
        for(int dx=-170;dx<=170;dx+=17)for(int dy=-170;dy<=170;dy+=17){
            double x=site.x+dx,y=site.y+dy;
            double z=land.height(x,y);
            if(z<37.||!RangeGrid::inside(x,y,115.))continue;
            V p{x,y,z},over=p+ahead(w.from)*78.;
            double drop=z-land.height(over.x,over.y);
            if(drop<3.)continue;
            double lift=ridge.sample(land,x,y,z+30.,0).ridge;
            double score=lift+.038*std::min(26.,drop)-.005*std::hypot(dx,dy);
            if(score<=best)continue;
            auto cover=land.surface(x,y);
            if(cover==FieldSurface::Wood||cover==FieldSurface::Water||cover==FieldSurface::Built)continue;
            best=score;station=p;
        }
        if(best<-.4)continue;
        station.z=land.contactHeight(station.x,station.y);
        ModelSite candidate{station,w.from,distinct(id,8,52.,76.),distinct(id,2,2.05,3.06),pick(id,4)*2.*M_PI,id};
        double minClear=99.;
        for(int j=0;j<48;j++){
            V p=candidate.track((j/48.)*2.*M_PI*candidate.scale/13.9);
            minClear=std::min(minClear,p.z-land.contactHeight(p.x,p.y));
        }
        if(minClear>6.)sites.push_back(candidate);
    }
}
struct Traffic {
    Routes routes;
    FlightAreas region;
    size_t originalLanes=0;
    std::vector<Glider> fleet;
    std::vector<Circuit> local;
    std::vector<Trainer> school,practice;
    std::vector<Transit> transits;
    double transitTime=0.;
    std::vector<ModelSite> models;
    std::vector<soaring::ThermalCore> query;
    std::vector<Neighbour> view;
    Weather settings;
    double began=0.,through=0.,gaTop=918.;
    int level=-1,ga=0;
    bool load(std::string root,const Land& land){
        if(!routes.load(root,land))return false;
        originalLanes=routes.lanes.size();
        FlightAreas::addSlopes(land,routes);
        region.load(root,land);
        // Goodwood / Shoreham, inland, east Sussex and Hampshire.
        local={
          {{-17300,-1100},{-9200,-6770},{11000,-5280},{16500,-2770},{10700,1300},{-500,-410},{-8900,2330}},
          {{-16800,3400},{-12300,12700},{5050,16800},{15163,19179},{25300,15700},{30700,9900},{9500,10800},{3100,8070}},
          {{20430,-3100},{31600,-4540},{44300,-8030},{53920,-8550},{53310,2100},{47600,2570},{38900,370},{27800,-1620}},
          {{-39320,4300},{-37230,17000},{-38500,28500},{-37900,39300},{-23400,37100},{-19900,21400},{-22800,11900},{-29600,3200}},
          {{-31700,15200},{-23500,20900},{-6100,18600},{5350,12450},{-5500,8420},{-23100,6300}},
          {{28800,9500},{41200,12800},{57200,14300},{62000,6000},{58800,-2400},{44500,850},{35600,5500}}
        };
        return true;
    }
    static auto key(const Weather& w){
        return std::make_tuple(w.seed,w.ordinal,w.epoch,w.day,w.forcingKey(),w.frontKm,
                                w.temperatureBias,w.shearMS,w.sunAnchor,w.cloudBaseMSL,w.mixingDepth,w.heating,w.moisture,w.thermal,w.speed,w.from,w.fieldSources,w.turbulence,w.holdSun);
    }
    void restart(const Land& land,Weather w,double t,int density){
        auto now=fronts::at(w,t);
        w.pattern=now.pattern;w.development=now.development;
        settings=w;level=density;began=through=t;
        fleet.clear();models.clear();school.clear();ga=0;
        transits.clear();practice.clear();transitTime=t;
        if(!density)return;
        auto sun=soaring::sunlight(w.ordinal,w.solarTime(t));
        double scale=density==3?1.76:density==1?.43:1.;
        double day=fade((sun.z+.025)/.27);
        scale*=day;
        if(scale<.025||w.pattern==fronts::Thunder||fronts::dense(w.pattern))return;
        gaTop=std::clamp(soaring::workingBand(land,w,t),625.,1060.);
        ga=int(std::round(scale*(w.pattern==fronts::Showers?3.:6.)));
        slopeSites(land,w,models);
        auto seed=fronts::key(w.ordinal,int(w.epoch/30.),w.seed);
        // Keep two of the existing powered-aircraft slots close to
        // base in fair daytime weather. Otherwise retain the transits.
        if(density>=2&&ga>=5&&day>.65&&w.pattern!=fronts::Showers&&
           w.pattern!=fronts::Overgrowth&&w.pattern!=fronts::SeaBreeze){
            for(bool shore:{true,false}){
                Trainer trainer;
                if(trainer.build(land,w,shore,seed))school.emplace_back(std::move(trainer));
            }
        }
        // Separate repeated transits at different levels. Leave room
        // between the top of a trainer circuit and the first transit.
        ga=std::min(ga,int(school.size())+1+int((gaTop-469.)/62.));
        for(int j=0;j<ga-int(school.size());j++){
            // Spare a transit above the circuit, not one inland.
            int i=school.empty()?j:(j+int(school.size()));
            auto id=fronts::key(i,w.ordinal+1301,w.seed);
            int count=ga-int(school.size());
            int band=(j+int(w.seed%unsigned(count)))%count;
            double height=count==1?distinct(id,40,505.,gaTop):ease(469.,gaTop,double(band)/(count-1));
            transits.push_back({i,id,height});
        }
        // Keep the fixed-light convection benchmark and the one-column
        // lesson local. The simple cyclic exercise works across the map.
        bool regionalDay=!w.day||(w.ordinal&&w.day!=soaring::Single);
        if(regionalDay&&day>.65&&gaTop>=695.&&
           (w.pattern==fronts::Ordinary||w.pattern==fronts::Strong||w.pattern==fronts::HighBases)){
            for(auto& strip:region.strips){
                auto id=fronts::key(int(strip.x),int(strip.y),seed);
                if(pick(id,511)>=.36*scale)continue;
                Trainer trainer;
                if(trainer.build(land,w,pick(id,519)<.5,id,&strip))practice.emplace_back(std::move(trainer));
            }
        }
        auto add=[&](Glider& g){
            g.start=g.last=t;g.frames.push_back(g.air.pose);
            fleet.emplace_back(std::move(g));
        };
        // Ridge pilots appear only if the actual wind and terrain work
        // together. Lower the quota on a mixed day with working cumulus.
        for(int k=0;k<int(routes.lanes.size());k++){
            auto& a=routes.lanes[k];
            bool xcLane=size_t(k)>=originalLanes;
            auto slot=fronts::key(k,6810,seed);
            if(xcLane&&(!regionalDay||!region.supported(land,w,a,slot,scale)))continue;
            double potential=a.lift(land,w);
            if(potential<=.59)continue;
            double support=std::clamp(a.support/345.,.40,1.3);
            double use=std::min(1.,(potential-.55)/.51);
            int count=int(std::round(scale*(w.day?3.3:5.55)*use*support));
            if(xcLane)count=std::min(count,pick(slot,2)<.26*scale?2:1);
            for(int i=0;i<count;i++){
                Glider g;g.lane=k;
                if(xcLane)g.region={a.at(0.),a.at(a.length),true,false};
                g.air.role=AlongRidge;g.air.id=fronts::key(k,i+100,seed);
                auto id=g.air.id;g.air.size=distinct(id,44,.83,1.06);
                g.left=distinct(id,45,485.,579.);g.right=a.length-distinct(id,46,577.,686.);
                g.radius=distinct(id,47,176.,233.);
                g.offset=distinct(id,48,-35.,35.);
                g.ref=a.height*distinct(id,49,.79,1.29);
                g.tas=std::clamp(.55*a.speed+15.8+distinct(id,50,-2.7,3.9),29.,39.);
                g.transit=g.tas;
                g.progress=(i+distinct(id,51,.27,.73))*g.period()/count;
                if(xcLane&&count>1){
                    // Keep two pilots on the same short beat about half
                    // a lap apart, with the same reversal points.
                    g.left=525.;g.right=a.length-612.;g.radius=214.;
                    g.offset=distinct(slot,48,-15.,15.);
                    g.ref=a.height*(i==0?.88:1.24);
                    g.transit=g.tas=distinct(slot,50,30.,35.);
                    g.progress=(i+pick(slot,51))*g.period()/count;
                }
                g.air.pose=ridgePose(land,w,a,g,t,0.);
                add(g);
            }
        }
        for(auto& g:fleet){
            auto& band=routes.lanes[g.lane];
            double toTurn=g.period()-M_PI*g.radius-cycle(g.progress,g.period());
            if(toTurn>0.&&toTurn<=2440.){
                g.westEntry=g.approach(fleet,toTurn);g.committed=true;
                g.frames[0]=g.air.pose=ridgePose(land,w,band,g,t,0.);
            }
        }
        if(!w.day&&w.thermal<=0.)return;
        double densityScale=w.pattern==fronts::Strong?1.35:w.pattern==fronts::Showers?.43:w.pattern==fronts::Overgrowth?.62:1.;
        int count=int(std::round(scale*densityScale*25.));
        for(int i=0;i<count;i++){
            Glider g;
            auto id=fronts::key(i,912,seed);
            g.air.id=id;g.air.size=distinct(id,32,.841,1.09);
            if(!g.seed(land,w,routes,t,i,query))continue;
            bool occupied=false;
            for(auto& other:fleet){
                V d=g.air.pose.p-other.air.pose.p;
                if(flat(d)<365.&&std::abs(d.z)<110.)occupied=true;
            }
            if(!occupied)add(g);
        }
        // On an XC day the extra flights run continuously, independently
        // of head position, streaming tiles and the player's launch site.
        if(!regionalDay)return;
        double outingScale=scale*densityScale*fade((19.-w.speed)/6.);
        for(auto& area:region.sectors){
            auto slot=fronts::key(int(area.a.x),int(area.a.y),seed);
            slot=fronts::key(int(area.b.y),int(area.b.x),slot);
            double attempts=(area.local?1.92:flat(area.b-area.a)/38800.)*outingScale;
            int n=std::min(13,int(attempts+pick(slot,1)));
            for(int j=0;j<n;++j){
                Glider g;
                auto id=fronts::key(j,3895,slot);
                g.air.id=id;g.air.size=distinct(id,32,.841,1.09);
                if(!g.depart(land,w,routes,t,query,area))continue;
                bool occupied=false;
                for(const auto& other:fleet){
                    V d=g.air.pose.p-other.air.pose.p;
                    if(other.air.id==id||(flat(d)<550.&&std::abs(d.z)<145.))occupied=true;
                }
                if(!occupied)add(g);
            }
        }
    }
    // Each glider has its own phase after the first sample. Snapshot m
    // belongs to t0+phase+m-1. No advance into future weather, even when
    // rendering the tail end of the current one-second step.
    const std::vector<Neighbour>& update(const Land& land,const Weather& w,double t,int density,const Flight* own=nullptr){
        Watches watches(own,w);
        if(level!=density||key(w)!=key(settings)||t<began-1.e-5||t<through-124.||t>through+6.)restart(land,w,t,density);
        through=std::max(through,t);
        view.clear();
        // Process decision instants in time order. The result must not
        // depend on whether the last second took 30 frames or a single step.
        for(;;){
            auto i=std::min_element(fleet.begin(),fleet.end(),[](auto& a,auto& b){return a.last<b.last;});
            if(!transits.empty()&&transitTime+1.e-8<t&&(i==fleet.end()||transitTime<=i->last)){
                for(auto& p:transits)p.advance(local[p.route%local.size()],w,transitTime,fleet,watches);
                transitTime+=1.;
                continue;
            }
            if(i==fleet.end()||t<=i->last+1.e-8)break;
            auto& g=*i;
            double dt=g.frames.size()==1?distinct(g.air.id,54,.06,1.):1.;
            if(g.lane<0)g.update(land,w,routes,g.last,dt,query,fleet,watches);
            else {
                g.watchPilot(watches.glider,w,g.last);
                if(watches.tug.speed)g.watchPilot(watches.tug,w,g.last);
                g.pace(fleet,dt);
                g.air.pose=ridgePose(land,w,routes.lanes[g.lane],g,g.last,dt);
            }
            g.last+=dt;g.frames.push_back(g.air.pose);
            if(g.frames.size()>130){g.frames.pop_front();g.start=g.last-double(g.frames.size()-1);}
        }
        for(auto& g:fleet){
            double back=g.last-t;
            int hi=std::clamp(int(g.frames.size())-1-int(std::floor(back)),0,int(g.frames.size())-1);
            auto instance=g.air;
            if(hi==0)instance.pose=g.frames[0];
            else {
                double right=g.last-double(int(g.frames.size())-1-hi);
                double left=hi==1?g.start:right-1.;
                instance.pose=g.frames[hi-1].between(g.frames[hi],clip((t-left)/(right-left)));
            }
            V step=ahead(instance.pose.h)*g.tas+breeze(w);
            if(hi>0){
                // The first staggered interval may be much shorter than
                // one second. Derive ground velocity in the same interval
                // as the visible interpolated position, including on replay.
                double dt=hi==1?g.last-double(int(g.frames.size())-2)-g.start:1.;
                if(dt>.001)step=(g.frames[hi].p-g.frames[hi-1].p)*(1./dt);
            }
            instance.track=bearing(step);instance.groundspeed=flat(step);
            view.push_back(instance);
        }
        for(auto& trainee:school)view.push_back(trainee.sample(t));
        for(auto& p:transits)view.push_back(p.sample(local[p.route%local.size()],w,t,transitTime));
        for(auto& m:models)view.push_back({Model,m.id,m.span/18.,m.at(t,w)});
        for(auto& p:practice)view.push_back(p.sample(t));
        return view;
    }
};
}
