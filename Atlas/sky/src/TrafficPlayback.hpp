#pragma once
#include "TrafficFlow.hpp"
#include "LaneTraffic.hpp"
#include "RouteFairing.hpp"
#include "RailDimensions.hpp"
#include "TrailAppearance.hpp"
namespace county::flow {
// Keep the mix constant for the whole journey. Draw the same individual
// after a seek. Goods traffic and coaches favour the inside lane while
// the outside lane carries the faster part of a multilane stream.
inline Model vehicle(const Line& r,const Signal& g,const Hour& h,uint32_t key,int lane,int kind){
    if(g.flags&8)return (r.flags&4)?DoubleDecker:ServiceBus;
    const bool narrow=kind>=6||r.metres<130;
    const double u=uniform(key+21);
    if(!narrow&&kind<=5&&u<(kind<=2?.00081:.00114)){
        double v=uniform(key+23);
        return v<.56?ResponseCar:v<.91?Ambulance:Pump;
    }
    double w=1.;
    if(r.lanes>=2)w=lane==0?(r.lanes==2?1.77:2.34):(lane==1&&r.lanes>2?.43:.035);
    double van=g.van*h.van,bike=g.bike*h.bike;
    double rigid=g.rigid*h.rigid*w,artic=g.artic*h.artic*w;
    double bus=g.bus*h.bus*std::min(w,1.84);
    double car=std::max(0.,65535.-g.van-g.rigid-g.artic-g.bus-g.bike)*h.car;
    double draw=uniform(key+59)*(car+van+rigid+artic+bus+bike);
    if((draw-=artic)<0)return narrow||r.metres<290||r.flags&32?Delivery:Semi;
    if((draw-=rigid)<0)return narrow?Van:u<.72?Rigid:Delivery;
    if((draw-=bus)<0){
        if(narrow&&!(g.flags&4))return Van;
        if(kind<=1||!(g.flags&4)||(kind<=3&&u<.26))return Coach;
        return u<((r.flags&4)?.46:.17)?DoubleDecker:ServiceBus;
    }
    if((draw-=bike)<0)return Motorcycle;
    // Pickups are light goods vehicles. Preserve the measured stream
    // and inside-lane bias. Model-family stock guides body style only.
    double pick=(r.flags&4)?.056:kind<=1?.087:kind<=4?.134:.182;
    if(draw<van){
        double goods=uniform(key+2492);
        if(goods<pick)return Pickup;
        if(!narrow&&goods<pick+.087)return Delivery;
        return Van;
    }
    // The Hatch class also supplies saloons, fastbacks and coupes.
    // Estates include people carriers. Small and large crossovers are
    // deliberately more common than hard-core four-wheel drives.
    double style=uniform(key+2493);
    return style<.118?Estate:style<((r.flags&4)?.414:.449)?SUV:Hatch;
}
inline Model service(const Line& l,uint32_t id){
    if(l.stock==6)return Heritage;
    if(l.stock==5)return Tram;
    if(l.stock==4)return Freight;
    if(uniform(id+22)<((l.flags&16)?.139:.038))return Freight;
    if(l.stock==3&&uniform(id+67)<.71)return Express;
    if(l.flags&4)return EMU;
    return Diesel;
}
inline double laneFraction(int lanes,int lane){
    constexpr double ratio[4][4]={{1,0,0,0},{.54,.46,0,0},{.377,.352,.271,0},{.291,.274,.241,.194}};
    return ratio[lanes-1][lane];
}
// Reserve the closest part of the interval on busy lanes. Reuse the
// identical limit for roadside counters, including when seeking backwards.
inline double roadJitter(unsigned kind,double seconds){
    return std::clamp(.5*(1.-(kind==1?1.34:kind==2?1.54:1.69)/seconds),.026,.312);
}
inline double blend(double z){z=std::clamp(z,0.,1.);return z*z*(3.-2.*z);}
struct Diary {
    const Schedule& data;
    double t;
    const Clock clock;
    const Vec3 eye;
    Diary(const Schedule& d,Vec3 e,double when,int day):data(d),t(when),clock(d.pattern,when,day),eye(e){}
    template<class R,class Point,class Visit>
    void route(const R& r,const Point* b,int part,uint32_t lineID,Visit& emit) const {
        bool train=r.kind==16,path=r.kind>8&&!train,road=r.kind<=8;
        // Reject the bounding square before reading the clock or polyline.
        const double limit=train?2600.:path?(r.kind==14||r.kind==11?745.:572.):2070.;
        double radius=limit+(train?260.:road&&!r.one?141.:12.);
        if(eye.x<r.minX-radius||eye.x>r.maxX+radius||eye.y<r.minY-radius||eye.y>r.maxY+radius)return;
        auto& section=data.parts[part];
        const auto& l=section.lines[lineID];
        const auto plan=data.lanes.plan(part,lineID);
        if(!l.peak||l.key!=r.key||l.group!=(r.kind==1?0:r.kind<=3?1:r.kind==4?2:road?3:train?5:4))return;
        const Signal* signals=section.signals+l.first;
        const float* seconds=section.seconds+r.first;
        const int end=int(r.number)-1;
        const double nominal=l.metres/std::max(.1f,l.seconds);
        const double bend=train?std::clamp(.34*nominal,3.4,15.):road?
                          std::clamp(.365*nominal,2.95,8.35):0.;
        if(seconds[end]!=l.seconds||seconds[0]!=0||std::abs(b[end].arc-l.metres)>1.8)return;
        double hours=road?clock.fraction[l.group]:train?clock.rail:clock.light;
        if(train&&l.stock==6)hours=std::min(1.,std::max(0.,std::min(clock.hour-8.75,17.5-clock.hour)));
        if(train&&l.stock==6&&(l.flags&128)&&clock.day&&(clock.day<73||clock.day>310))return;
        if(!hours)return;
        // Some motorway polylines span hundreds of kilometres. Arc
        // length bounds how fast the line can approach the camera, so
        // skip provably distant prefixes and suffixes BEFORE scheduling
        // departures. Include the adjacent vertex and all trailer lengths.
        int left=0,right=end;
        if(l.metres>radius*1.72&&l.peak*l.seconds>52000.){
            auto skip=[&](int k){
                double d=std::hypot(double(b[k].x-eye.x),double(b[k].y-eye.y));
                return d-(radius+4.+.00011*l.metres);
            };
            for(int j=0;j<48&&left<end;j++){
                double by=skip(left);
                if(by<.2)break;
                if(by>l.metres-b[left].arc)return;
                int next=int(std::lower_bound(b+left+1,b+end,double(b[left].arc)+by,
                    [](const auto& a,double u){return a.arc<u;})-b);
                if(next<=left+1)break;
                left=next-1;
            }
            for(int j=0;j<48&&right>left;j++){
                double by=skip(right);
                if(by<.2)break;
                if(by>b[right].arc-b[left].arc)return;
                int next=int(std::upper_bound(b+left,b+right,double(b[right].arc)-by,
                    [](double u,const auto& a){return u<a.arc;})-b);
                if(next>=right)break;
                right=next;
            }
        }
        const bool dual=(l.flags&1)!=0;
        const bool shared=road&&!r.one&&l.lanes==1;
        std::vector<Meeting> passing;
        size_t half=0;
        int directions=road&&!r.one?2:1;
        for(int d=0;d<directions;d++)for(int lane=0;lane<l.lanes;lane++){
            const uint32_t seed=toss(r.key+uint32_t(88339*d+17863*lane));
            const double gapTime=3600./(l.peak*laneFraction(l.lanes,lane));
            const double start=uniform(seed+251)*gapTime;
            // One pace per lane eliminates overtaking within that lane.
            // The slower inside lane has space for goods and bus traffic.
            double pace=road?(l.lanes>1?.897+.135*lane/(l.lanes-1):1.):1.;
            const double window=(t-start)/gapTime;
            // Include the off-centre departures at both ends of the interval.
            // Ordinary streets usually have zero candidates, not a parked
            // copy of a car repeating at every short-road endpoint.
            const double jitter=train?(dual?.225:.014):path?.405:roadJitter(r.kind,gapTime);
            const double slow=path?.77:train?.73:pace;
            double earliest=0.,latest=l.seconds;
            if(train){
                // A route ends when the whole train has left, not when its
                // nose is past the last vertex. Include the slowest tail in
                // both directions. A short working car still has zero cost
                // if the computed window misses the next departure.
                double rate0=(seconds[1]-seconds[0])/std::max(.001f,b[1].arc-b[0].arc);
                double rate1=(seconds[end]-seconds[end-1])/std::max(.001f,b[end].arc-b[end-1].arc);
                latest+=276.*std::max(rate0,rate1);
            }
            const bool busy=road&&gapTime<=6.;
            Following following;
            if(road){
                earliest=d?l.seconds-seconds[right]:seconds[left];
                latest=(d?l.seconds-seconds[left]:seconds[right])+(busy?7.2:0.);
            }
            int64_t first=int64_t(std::ceil(window-latest/(gapTime*slow)-jitter));
            int64_t last=int64_t(std::floor(window-earliest/(gapTime*pace)+jitter));
            for(int64_t slot=first;slot<=last;slot++){
                uint32_t id=toss(seed+uint32_t(slot)*0x9e3779b9u);
                double threshold=uniform(id+38);
                if(threshold>hours+.025&&!busy)continue;
                const auto& g=signals[toss(id+9)%l.number];
                Actor actor;
                actor.variant=uint8_t(toss(id+89)>>24);
                actor.lane=uint8_t(lane);
                actor.flags=l.flags;
                double departure=start+(double(slot)+(2.*uniform(id+191)-1.)*jitter)*gapTime;
                int dir=d?-1:1;
                double u=t-departure;
                if(u<0.)continue;
                bool running=false;
                if(train){
                    actor.model=service(l,id);
                    dir=dual?((l.flags&2)?-1:1):((uint32_t(slot)+seed)&1?-1:1);
                    // A rack engine is always at the downhill end, even
                    // while it is pushing its single carriage uphill.
                    actor.push=(l.flags&128)&&((dir>0)==bool(l.flags&256));
                    pace=(actor.model==Freight?.76:actor.model==Express?.97:.89)+.061*uniform(id+29);
                }else if(path){
                    dir=(r.one||uniform(id+2)<.5)?1:-1;
                    bool bridle=r.kind==14;
                    bool cycle=r.kind==11||(bridle&&uniform(id+17)<.178);
                    bool horse=bridle&&!cycle&&uniform(id+91)<((g.flags&128)?.73:.29);
                    bool backpack=!(g.flags&48)&&(g.flags&78)&&uniform(id+67)<.78;
                    actor.model=cycle?Cycle:horse?Horse:backpack?Hiker:Walker;
                    pace=.808+.337*uniform(id+123);
                    if(cycle&&bridle)pace*=2.61;
                    if(horse)pace*=1.21;
                    actor.flags=g.flags;
                    constexpr unsigned rough=2,activeTrail=1|4|8|64;
                    if(r.outer&&actor.model==Walker&&!bridle&&l.metres>=145.f&&
                       !(g.flags&rough)&&(g.flags&activeTrail)&&uniform(id+851)<.106){
                        running=true;
                        const double desired=2.30+.63*uniform(id+1931);
                        pace=std::clamp(desired*l.seconds/l.metres,1.48,2.56);
                        actor.flags|=trailfit::runnerFlag;
                    }
                }else{
                    // Class shares are sampled at departure, so a van never
                    // turns into another model on an hourly boundary.
                    int hr=int(std::floor(clock.hour-(t-departure)/3600.));
                    auto& slotMix=data.pattern.hour[l.group][(hr%24+24)%24];
                    actor.model=vehicle(l,g,slotMix,id,lane,r.kind);
                    // Keep rear loaders on ordinary local collections.
                    // A motorway and a fast through route favour box bodies.
                    if(actor.model==Rigid&&(r.kind<=2||l.mph>40)&&actor.variant%57==26)
                        ++actor.variant;
                }
                u*=pace;
                if(!train&&!busy&&u>=l.seconds)continue;
                double tau=std::clamp(dir>0?u:l.seconds-u,0.,double(l.seconds));
                auto timeHi=std::lower_bound(seconds+1,seconds+end,tau);
                int i=int(timeHi-seconds);
                const double dt=seconds[i]-seconds[i-1];
                if(!(dt>0.&&b[i].arc>b[i-1].arc))continue;
                double interp=std::clamp((tau-seconds[i-1])/dt,0.,1.);
                double s=b[i-1].arc+(b[i].arc-b[i-1].arc)*interp;
                actor.speed=(b[i].arc-b[i-1].arc)*pace/dt;
                if(!path)runningTime(b,seconds,i,end,tau,train?1.61:r.kind<=2?.98:.65,pace,s,interp,actor.speed);
                if(busy){
                    double metres=dir>0?s:l.metres-s;
                    if(u>l.seconds)metres+=(u-l.seconds)*actor.speed/pace;
                    bool waiting=following.advance(actor.model,metres,actor.speed);
                    if(threshold>hours+.025||metres<=0.||metres>=l.metres)continue;
                    if(waiting){
                        s=dir>0?metres:l.metres-metres;
                        while(i>1&&b[i-1].arc>s)--i;
                        while(i<end&&b[i].arc<s)++i;
                        interp=std::clamp((s-b[i-1].arc)/std::max(.001f,b[i].arc-b[i-1].arc),0.,1.);
                    }
                }
                if(train&&u>l.seconds){
                    double beyond=(u-l.seconds)*(b[i].arc-b[i-1].arc)/dt;
                    if(beyond>=gap(actor.model,cars(actor.model,id,actor.flags)-1,actor.flags,id))continue;
                    s+=dir*beyond;
                }
                double spatialFade=1.;
                if(road&&(s-b[i-1].arc<15.||b[i].arc-s<15.)){
                    // The undirected scenery graph occasionally joins two
                    // exits of the same roundabout, or two sliproads at
                    // their noses. They do not imply permission for a
                    // vehicle to reverse into a facing lane. Treat a cusp
                    // as a pair of terminals with clearance either side.
                    double clear=1.;
                    int a=i-1;
                    while(a>1&&b[a-1].arc>s-15.)--a;
                    for(int j=std::max(1,a);j<end&&b[j].arc<s+15.;++j){
                        double x=b[j].x-b[j-1].x,y=b[j].y-b[j-1].y;
                        double x1=b[j+1].x-b[j].x,y1=b[j+1].y-b[j].y;
                        // A short near-right-angle kink has a tighter
                        // inner radius than a full adjacent passing lane.
                        double radius=std::min(b[j].arc-b[j-1].arc,b[j+1].arc-b[j].arc);
                        double cosine=l.lanes>1&&radius<7.?.278:.03;
                        if(x*x1+y*y1<cosine*(b[j].arc-b[j-1].arc)*(b[j+1].arc-b[j].arc))
                            clear=std::min(clear,blend((std::abs(b[j].arc-s)-5.5)/9.));
                    }
                    if(clear==0.)continue;
                    // Keep weight separate from time so the two adjacent
                    // schedules retain their original measured speeds.
                    spatialFade=clear;
                }
                const Mix mix(signals,l,s);
                double rate=hours*(train?1.:mix.weight());
                if(road&&lane>0){
                    // Narrowing carriageways close just the affected lane.
                    // The departure schedule and the speed of the others
                    // stay fixed, including immediately after a seek.
                    double start=mix.a.lanes>lane?1.:0.,end=mix.b.lanes>lane?1.:0.;
                    rate*=start+(end-start)*blend(mix.u);
                }
                auto present=[&](double v){
                    double ratio=std::min({.032,.48*v,.48*(1.-v)});
                    return ratio>1.e-6?blend(.5+.5*(v-threshold)/ratio):(threshold<v?1.:0.);
                };
                double opacity=present(rate);
                if(opacity<=0.)continue;
                if(!train){
                    double visible=(b[i-1].visibility+(int(b[i].visibility)-b[i-1].visibility)*interp)/255.;
                    opacity*=visible*spatialFade;
                }
                if(opacity<.004)continue;
                // Coarse rejection uses the raw centreline. Fair the visible
                // path before measuring bogie, axle and trailer chords.
                double px=b[i-1].x+(b[i].x-b[i-1].x)*interp,py=b[i-1].y+(b[i].y-b[i-1].y)*interp;
                if(std::abs(px-eye.x)>radius||std::abs(py-eye.y)>radius)continue;
                auto index=[&](double arc){
                    int j=i;
                    while(j>1&&arc<b[j-1].arc)--j;
                    while(j<end&&arc>b[j].arc)++j;
                    return j;
                };
                auto pick=[&](double arc){
                    arc=std::clamp(arc,0.,double(b[end].arc));
                    return steering(b,index(arc),end,arc,bend);
                };
                bool horse=actor.model==Horse,cycle=actor.model==Cycle;
                int count=train?cars(actor.model,id,actor.flags):horse?1+int(id%2):path&&!cycle&&!running?
                        (actor.flags&32?1+int(id%2):1+int(id%4)):1;
                bool together=path&&count>1&&!horse&&r.kind!=12&&uniform(id+28)<.43;
                double axle=train?0.:
                            path?.62:actor.model==Semi?3.42:longBody(actor.model)?4.7:3.68;
                double offset=0.;
                if(road){
                    auto centre=[&](const Signal& section){
                        double pitch=.001*section.interval;
                        // At a taper the last vehicles keep the width of
                        // their own lane until clear of the closing stream.
                        int n=section.lanes;
                        if(!r.one){
                            double left=n==1?std::min(pitch,l.spacing<1.f?double(l.spacing):2.1):pitch*(n-.5);
                            return left-lane*(n==1?double(l.spacing):pitch);
                        }
                        if(n==1&&!lane)return 0.;
                        if(pitch<2.55)pitch=std::max(2.83f,l.spacing);
                        return ((n-1)*.5-lane)*pitch;
                    };
                    double pre=centre(mix.a),post=centre(mix.b);
                    offset=pre+(post-pre)*blend(mix.u);
                    if(r.aligned&&!r.individual&&l.lanes==1){
                        double measured=(b[i-1].lane+(int(b[i].lane)-b[i-1].lane)*interp)/64.;
                        double weight=blend((24100.-py)/155.);
                        offset+=(measured-offset)*weight;
                    }
                }
                if(road&&plan.count){
                    plan.apply(s,lane,offset,opacity);
                    if(opacity<.004)continue;
                }
                // On the inside of a tight bend a long lateral offset
                // requires a longer steering chord than the axle spacing.
                if(road)axle=std::max(axle,1.49*std::abs(offset));
                for(int j=0;j<count;j++){
                    double back=0.;
                    if(train){
                        back=gap(actor.model,j,actor.flags,id);
                        axle=railAxle(actor,id,j);
                    }
                    else if(path&&j){
                        double sep=horse?3.84+uniform(id+196):1.16+.67*uniform(id+706);
                        back=together?(j/2)*sep+.43*(j%2):j*sep;
                        if(!horse)back+=.17*uniform(id+143*j);
                    }
                    double centre=s-dir*back;
                    if(centre<0.||centre>l.metres)continue;
                    Axis a=pick(centre-dir*axle),z=pick(centre+dir*axle),f=(z-a).unit();
                    if(f.dot(f)<.95)continue;
                    double lateral=offset;
                    if(path)lateral=together?(j%2?-.43:.43)+.063*std::sin(id%83+centre*.57+j*.76):
                                .16*std::sin(j*2.71+id%5+centre*.19);
                    Axis position=train&&std::min(centre,l.metres-centre)>=axle?(a+z)*.5:
                                        pick(centre)*.68+(a+z)*.16+Axis{-f.y,f.x,0}*lateral;
                    double dx=position.x-eye.x,dy=position.y-eye.y;
                    double interest=limit+(shared?135.:6.);
                    if(dx*dx+dy*dy>interest*interest)continue;
                    double edge=std::min(centre,l.metres-centre);
                    double weight=opacity;
                    if(train){
                        // Track apertures, tunnel mouths and the last
                        // metres of route are local to each carriage.
                        int k=index(centre);
                        auto& l0=b[k-1];auto& l1=b[k];
                        double t=std::clamp((centre-l0.arc)/std::max(.001f,l1.arc-l0.arc),0.,1.);
                        double visible=(l0.visibility+(int(l1.visibility)-l0.visibility)*t)/255.;
                        weight=present(hours*Mix(signals,l,centre).weight())*visible;
                    }
                    double fade=weight*blend(edge/(train?std::min(34.,.13*l.metres):path?7.:std::min(21.,.095*l.metres)));
                    if(fade<=0)continue;
                    actor.progress=dir>0?centre:l.metres-centre;
                    if(actor.model==Motorcycle||cycle){
                        actor.bank=riderBank(actor.speed,cycle,[&](double h){
                            return pick(centre+dir*h);
                        });
                    }
                    if(actor.model==Semi){
                        // The tractor turns first. Track a rear bogie
                        // approximately eight metres back from the kingpin,
                        // with the normal at the bogie, not at the cab.
                        double rear=centre-dir*10.89;
                        Axis d=(pick(rear+dir*2.3)-pick(rear-dir*2.3)).unit();
                        Axis target=pick(rear)+Axis{-d.y,d.x,0}*lateral;
                        auto tow=(position-f*1.81-target).unit();
                        actor.trailer=f.dot(tow)>.54?tow:f;
                    }
                    if(shared){
                        passing.push_back({position,f,centre,offset,fade,id,actor});
                        if(!d)half=passing.size();
                    }else emit(r,id,j,count,position,f,limit,fade,horse,cycle,actor);
                }
            }
        }
        // Each direction is already ordered by departure. Walk the
        // two sorted lists together instead of comparing every pair.
        size_t lo=half;
        for(size_t k=half;k-->0&&half<passing.size();){
            auto& a=passing[k];
            while(lo<passing.size()&&passing[lo].distance<a.distance-224.)++lo;
            for(size_t j=lo;j<passing.size()&&passing[j].distance<=a.distance+224.;++j)
                a.offer(passing[j]);
        }
        for(auto& a:passing){
            Axis p=a.p+Axis{-a.f.y,a.f.x,0}*a.give;
            double dx=p.x-eye.x,dy=p.y-eye.y;
            if(dx*dx+dy*dy>(limit+6.)*(limit+6.))continue;
            emit(r,a.id,0,1,p,a.f,limit,a.fade,false,false,a.actor);
        }
    }
};
} // namespace county::flow
