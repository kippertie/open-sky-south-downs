#pragma once
#include "PlacesFairground.hpp"
#include <cstring>
#include <fstream>

namespace activity::places {
enum FairEvent:uint8_t { HighlandGames=1, LakelandSports, VillageFete, FoodFestival, MorrisDancing };
struct GatheringSite {
    float x,y,bearing,width,length,opens,closes;
    uint32_t seed;
    uint16_t day;
    uint8_t kind,flags;
};
static_assert(sizeof(GatheringSite)==36);

namespace fair {
struct Field {
    const GatheringSite& site;
    V p,r,f;
    double w,l;
    explicit Field(const GatheringSite& r):site(r),p{r.x,r.y,0.},r(rightward(r.bearing)),
        f(horizontal(r.bearing)),w(r.width),l(r.length){}
    V point(double x,double y)const{return p+r*x+f*y;}
    V norm(double x,double y)const{return point(w*x,l*y);}
};
inline int fabricLOD(double apparent){return apparent<90.?2:apparent<285.?1:0;}
inline double personRange(const Scene& s,V p,double zoom){
    return (onGround(s,p,1.)-vector(s.cam.eye)).length()*zoom;
}
inline void participant(Scene& s,V p,double bearing,const Kit& k,Gesture g,double seconds,uint32_t seed,
                        double zoom,bool crowd=false){
    const auto distance=personRange(s,p,zoom);
    if(distance>735.)return;

    const int detail=crowd?(distance<12.?2:distance<31.?1:distance<66.?0:-1):
                     distance<25.?2:distance<62.?1:distance<131.?0:-1;
    person(s,p,bearing,k,g,seconds,seed,distance,true,detail);
}
inline V ellipse(const Field& f,V centre,double w,double l,double phase){
    return centre+f.r*(w*std::cos(phase))+f.f*(l*std::sin(phase));
}
inline void tether(Scene& s,V a0,V b0,double height,double dip,double width,Colour dye,int steps){
    const V a=onGround(s,a0,height),b=onGround(s,b0,height);
    Shape m{s.moving,Frame{{}},light(s)};
    auto q=[&](int i){
        const double u=double(i)/steps;
        return a+(b-a)*u-vertical*(4.*u*(1.-u)*dip);
    };
    for(int i=0;i<steps;++i)m.beam(q(i),q(i+1),width,width,dye,4);
}
inline void arenaRope(Scene& s,const Field& f,V centre,double w,double l,double apparent){
    constexpr Colour post{211,205,173},rope{165,151,121};
    const int n=apparent<225.?30:20;
    for(int i=0;i<n;++i){
        const double angle=i*2.*pi/n,to=(i+1.)*2.*pi/n;
        const V p=ellipse(f,centre,w,l,angle),q=ellipse(f,centre,w,l,to);
        if(!openGround(s,p,true)||!sphere(s,onGround(s,p,.61),1.2))continue;
        const V floorAt=onGround(s,p,.016);
        Shape a{s.moving,Frame{floorAt},light(s)};
        a.beam({0,0,0},{0,0,.96},.044,.035,post,apparent<155?7:5,true);
        if(i%15!=0&&apparent<390.)tether(s,p,q,.785,.098,.014,rope,3);
    }
}
inline void bunting(Scene& s,V pend,V tail,double seconds,double wind,double apparent,uint32_t seed){
    if(apparent>485.)return;
    const V a=onGround(s,pend,.013),b=onGround(s,tail,.013);
    const double length=(a-b).length();
    if(length<2.||length>26.)return;
    Shape m{s.moving,Frame{{}},light(s)};
    for(auto o:{a,b})m.beam(o,o+vertical*2.92,.041,.033,{158,141,112},6,true);
    const int n=std::clamp(int(length/.72),5,23);
    const V x=(b-a).unit(),w=horizontal(s.atmosphere.from+pi);
    auto curve=[&](double u){
        return a+(b-a)*u+vertical*(2.91-1.63*u*(1.-u));
    };
    for(int i=0;i<n;++i){
        const auto u=double(i)/n,v=double(i+1)/n;
        const auto p=curve(u),q=curve(v);
        m.beam(p,q,.011,.011,{165,150,129},4);
        const auto root=p+(q-p)*.17,edge=p+(q-p)*.63;
        const double rise=.23+.036*std::sin(seconds*4.21+i);
        const V tip=(root+edge)*.5-vertical*rise+x*(.022*std::sin(seconds*5.+i))+
                    w*(.023+.038*wind)*(.86+.13*std::sin(seconds*4.7+i*.79));
        const auto colour=i%3==0?tone(canvas,.94):canopyColours[(seed+uint32_t(i)*717u)%std::size(canopyColours)];
        m.tri(root,edge,tip,colour);
        m.tri(edge,root,tip,tone(colour,.91));
    }
}
inline void tableAround(Scene& s,V centre,double face,uint32_t seed,double seconds,double zoom,bool food){
    if(!openGround(s,centre,true)||!sphere(s,onGround(s,centre,.61),1.9))return;
    const V where=onGround(s,centre,.011);
    const double apparent=personRange(s,centre,zoom);
    Shape a{s.moving,Frame{where,face},light(s)};
    picnicTable(a,1.,tone(timber,.86+.17*unit(seed+817u)),fabricLOD(apparent));
    if(apparent<420.){
        const int guests=1+int(seed%3u);
        for(int i=0;i<guests;++i){
            const bool seated=(i%2==0);
            const auto key=seed+uint32_t(i)*1777u;
            const double sign=i&1?1.:-1.;
            const V at=centre+rightward(face)*(sign*(seated?.95:1.32))+horizontal(face)*(.51*std::sin(i*1.19+unit(seed)*pi));
            auto k=spectatorKit(key,false);
            const double f=face-sign*pi*.50;
            if(seated&&apparent<185.){
                Shape seat{s.moving,Frame{onGround(s,at),f,0.,0.,figureScale(k,key)},light(s)};
                foldingSeat(seat,canopyColours[key%std::size(canopyColours)],fabricLOD(apparent));
            }
            participant(s,at,f,k,{seated?Sit:food?Sip:FoldArms,cycle(seconds*.14+unit(key),1.)},seconds,key,zoom,true);
        }
    }
}
inline void trader(Scene& s,V centre,double face,PavilionStyle design,uint32_t seed,const Clock& clock,
                   double zoom,double weather,bool food){
    const auto spec=dimensions(design);
    const auto origin=onGround(s,centre);
    if(!sphere(s,origin+vertical*1.5,.74*std::hypot(spec.width,spec.length)+2.8))return;
    const double apparent=(origin-vector(s.cam.eye)).length()*zoom;
    if(apparent>1770.||!openGround(s,centre,true))return;
    const int lod=apparent<29.?2:apparent<91.?1:0;
    Shape a{s.moving,Frame{origin,face},light(s)};
    canopy(a,design,seed,clock.seconds,s.atmosphere.speed,lod,[&](V point){return floor(s,point.x,point.y)-origin.z;});
    if(apparent>635.)return;
    const V leading=horizontal(face),right=rightward(face);
    if(design==ShowMarquee){
        const V table=centre-leading*.61+right*1.34;
        tableAround(s,table,face,seed+997u,clock.seconds,zoom,food);
    }else{
        Shape counter{s.moving,Frame{onGround(s,centre+leading*.68),face},light(s)};
        salesTable(counter,seed,spec.width*.354,.323,lod,food,seed%5u!=0u);
        if(apparent<455.){
            participant(s,centre-leading*.251+right*.34,face,volunteerKit(seed),
                        {Scorecard,cycle(clock.seconds*.083+unit(seed),1.)},clock.seconds,seed,zoom,true);
            const int customers=1+int(seed%4u==0);
            for(int i=0;i<customers;++i){
                const auto key=seed+uint32_t(i+1)*8917u;
                const V p=centre+leading*(1.74+.47*i)+right*(unit(key+271u)*.87-.39);
                participant(s,p,face+pi+.29*(unit(key+313u)-.5),spectatorKit(key,weather>.06),
                            {(i==0&&food)?Sip:Stand,cycle(clock.seconds*.16+unit(key),1.)},clock.seconds,key,zoom,true);
            }
        }
    }
}
inline void buffet(Scene& s,const Field& f,const Clock& t,double apparent,double zoom,double rain,size_t limit){
    const auto seed=f.site.seed;
    const bool food=f.site.kind==FoodFestival,fete=f.site.kind==VillageFete;
    const int n=food?3:f.w<29.?3:std::clamp(int(f.l/(fete?8.7:11.7)),4,fete?10:9);
    for(int i=0;i<n&&s.moving.size()<limit;++i){
        const double u=(i+.5)*2./n-1.0;
        const uint32_t k=seed+uint32_t(i)*7919u;
        const double fa=f.site.bearing+pi*.5*(((i&1)!=0&&fete&&f.w>35.)?-1.:1.);
        const double side=((i&1)!=0&&fete&&f.w>35.)?1.:-1.;
        const bool marquee=!food&&f.w>=56.&&f.l>=81.&&n>=4&&i==n-1;
        const double edge=marquee?.358:food?.379:.385;
        const V o=f.norm(side*edge,u*(food?.28:.348));
        const bool larger=!marquee&&i%3==1&&f.w>=33.;
        const auto style=marquee?ShowMarquee:larger?DayCanopy:TradeStall;
        trader(s,o,fa,style,k,t,zoom,rain,food||k%5u>=2u);
    }
    if(apparent<470.&&s.moving.size()<limit){
        const V a=f.norm(-.285,-.398),b=f.norm(.237,-.398);
        if(std::hypot(a.x-b.x,a.y-b.y)<25.)
            bunting(s,a,b,t.seconds,s.atmosphere.speed,apparent,seed);
        if(fete||food){
            const int stripes=food?2:f.w<33.?1:2;
            for(int i=0;i<stripes;++i)
                tableAround(s,f.norm(.255,food?-.23+i*.38:.20+i*.182),
                            f.site.bearing+.25*i,seed+uint32_t(i)*3817u,t.seconds,zoom,food);
        }
    }
}
inline void visitors(Scene& s,const Field& f,const Clock& t,double elapsed,double zoom,
                     V centre,double a,double b,double rain,int count,bool ring,size_t limit){
    const bool wet=rain>.057||s.atmosphere.speed>10.3;
    const auto seed=f.site.seed;
    const double pulse=ease((cycle(elapsed,29.)-8.4)*.49)*(1.-ease((cycle(elapsed,29.)-12.)*.57));
    const int clusters=count;
    // Spend any remaining capacity on companions once the full perimeter
    // has occupants. This keeps large events legible in a passing glance.
    const int extras=ring?2:1;
    for(int i=0;i<clusters*(extras+1)&&s.moving.size()<limit;++i){
        const auto key=seed+uint32_t(i+1)*18511u;
        const double phase=unit(key+7u)*2.*pi,shake=unit(key+897u);
        const double seconds=t.seconds+unit(key+991u)*7.3;
        const int group=i%clusters,member=i/clusters;
        const auto parent=seed+uint32_t(group+1)*18511u;
        if(member&&unit(parent+7381u)<(member==1?.208:.59))continue;
        const double side=group&1?1.:-1.;
        const double margin=(unit(parent+71u)>.70?2.47:1.47)+.87*unit(parent+591u);
        double clock=seconds;
        V at=centre;
        double facing=f.site.bearing;
        Gesture pose{Stand};
        if(ring){
            const double arc=cycle(.6180339887498948*group+.009*unit(parent+13u),1.)*2.*pi;
            const double position=member==0?0.:member==1?.793:-.791;
            const double delta=member?unit(key+154u)*.567-.253:0.;
            at=ellipse(f,centre,a+margin+delta,b+margin+delta,arc);
            at=at+(f.f*(b*std::cos(arc))-f.r*(a*std::sin(arc))).unit()*position;
            facing=bearing(centre-at)+.28*std::sin(phase);
            pose=pulse>.32&&shake>.57?Gesture{Clap,pulse}:
                 shake>.88?Gesture{Sip,cycle(seconds*.134,1.)}:shake<.23?Gesture{FoldArms}:Gesture{Stand};
        }else{
            const double reach=f.l*.241;
            bool moving=unit(parent+897u)>.671;
            const double speed=.98+.272*unit(parent+512u);
            const double walk=cycle(t.seconds*speed/(4.*reach)+unit(parent+7u),1.);
            const double drift=moving?1.-4.*std::abs(walk-.50):2.*unit(parent+7u)-1.;
            const double lateral=(moving?.462:.691+.28*unit(parent+67u))*a;
            at=centre+f.r*(side*(lateral+(moving?-.80:.80)*member))+f.f*(reach*drift+.26*member);
            if(moving){
                const double turn=ease((walk-.481)/.038)-ease((walk-.96)/.04);
                facing=f.site.bearing+pi*turn+.027*side;
                pose={Walk};
                clock=seconds*(speed/1.094);
            }else{
                facing=f.site.bearing-side*(member?2.34:1.07)+.14*std::sin(phase);
                pose=shake<.25?Gesture{FoldArms}:shake>.84?Gesture{Sip,cycle(seconds*.134,1.)}:Gesture{Stand};
            }
        }
        auto kit=spectatorKit(key,wet);
        if(member){
            kit.stature*=float(.93+.093*unit(key+121u));
            if(kit.extras&ScoutPack)kit.extras^=ScoutPack;
        }
        participant(s,at,facing,kit,pose,clock,key,zoom,true);
    }
}
inline void tugContest(Scene& s,const Field& f,V centre,double t,double zoom,double stretch=1.){
    const auto seed=f.site.seed;
    const int team=stretch>.88?6:4;
    const double cycleTime=cycle(t,31.)/31.,shift=.97*std::sin(cycleTime*2.*pi)*stretch;
    // Work in metres from the eye. A single centre line passes through
    // every hand, with room on opposite sides for the two teams' hips.
    V eye=vector(s.cam.eye);
    const V ribbon=onGround(s,centre+f.f*shift,ropeHeight)-eye;
    const size_t first=s.moving.size();
    Shape rope{s.moving,Frame{{}},light(s)};
    const V tail=ribbon+V{.11*std::sin(t*4.1),.13*std::cos(t*2.7),-.32};
    rope.tri(ribbon-f.f*.09,ribbon+f.f*.09,tail,{168,60,53});
    struct Member{V q;double face;uint32_t id;Kit kit;Gesture gesture;};
    Member actors[12];
    int count=0;
    for(int k:{-1,1}){
        V last=ribbon;
        for(int i=0;i<team;++i){
            const auto id=seed+uint32_t(k>0)*17101u+uint32_t(i)*62277u;
            const double face=f.site.bearing+(k>0?pi:0.);
            const V q=centre+f.f*(shift+k*(2.18+i*1.05)*stretch)-rightward(face)*ropeSide;
            const Kit kit=tugKit(id,k>0);
            const Gesture g{Tug,cycle(cycleTime+.8*i+.35*(k>0),1.)};
            actors[count++]={q,face,id,kit,g};
            const Frame base{onGround(s,q,0.)-eye,face};
            const Limb m=pose(g,t,id,figureScale(kit,id));
            int detail=(base.o.length()*zoom<19.)?2:0;
            for(int j:{1,0}){
                const V grip=base.at(m.hands[j]);
                towline(rope,last,grip,detail);
                last=grip;
            }
        }
        towline(rope,last,last+f.f*(.71*k)-vertical*.12,0);
    }
    for(size_t j=first;j<s.moving.size();++j)s.moving[j].kind=elements::localActorTag(s.moving[j].kind);
    for(int i=0;i<count;++i){
        const auto& p=actors[i];participant(s,p.q,p.face,p.kit,p.gesture,t,p.id,zoom);
    }
    const V judge=centre+f.r*2.77;
    participant(s,judge,f.site.bearing-pi*.50,refereeKit(seed,false),
                {PointFlag,cycleTime},t,seed+215u,zoom);
}
inline void flingers(Scene& s,const Field& f,V centre,double elapsed,double t,double zoom){
    for(int i=0;i<5;++i){
        const uint32_t seed=f.site.seed+uint32_t(i)*59779u;
        const int row=i/3;
        const V q=centre+f.f*(1.57*row-.61)+f.r*((i%3-1)*1.49+.71*row);
        const double u=cycle(elapsed*.48+row*.07+unit(seed)*.13,1.);
        participant(s,q,f.site.bearing,highlandKit(HighlandDance,seed),
                    {Fling,u},t+row*.21,seed,zoom);
    }
}
inline void highlandPipers(Scene& s,const Field& f,V centre,double elapsed,double t,double zoom){
    for(int i=0;i<4;++i){
        const uint32_t seed=f.site.seed+uint32_t(i)*29117u+161u;
        const double row=i/2;
        const V q=centre+f.f*(1.28*row)+f.r*(i%2?.78:-.78);
        participant(s,q,f.site.bearing+pi*.17,highlandKit(PipingUniform,seed),
                    {Piping,cycle(elapsed*.63+i*.29,1.)},t+i*.173,seed,zoom);
    }
}
inline void caberShow(Scene& s,const Field& layout,V centre,double elapsed,double t,double zoom){
    const auto seed=layout.site.seed+331u;
    const double phase=cycle(elapsed,26.)/26.;
    auto runUp=[](double u){return .83+2.33*ease((u-.15)/(caberRelease-.15));};
    const V at=centre+layout.f*runUp(phase);
    const double look=layout.site.bearing;
    const Kit kit=highlandKit(HeavyKilt,seed);
    participant(s,at,look,kit,{CaberLift,phase},t,seed,zoom);
    if(phase>=caberRelease){
        const auto fit=fitFor(kit,seed);
        const V root=onGround(s,at,0.);
        const Frame field{root,look};
        auto relative=[&](V p){
            V world=field.at(p);return floor(s,world.x,world.y)-root.z;
        };
        auto m=pose({CaberLift,caberRelease},t-elapsed+26.*caberRelease+26.*std::floor(elapsed/26.),seed,fit.size);
        for(auto& ankle:m.ankles)ankle.z+=std::clamp(relative(ankle),-.19,.19);
        articulate(m,{CaberLift,caberRelease},fit);
        const Toss pole=caberFlight((phase-caberRelease)*26.,caberHeel(m,fit.size),fit.size,relative);
        const V anchor=field.at(pole.heel+pole.axis*(.5*caberLength*fit.size));
        const double n=(anchor-vector(s.cam.eye)).length()*zoom;
        if(n<1050.&&sphere(s,anchor,caberLength*fit.size*.59)){
            Shape log{s.moving,Frame{root-vector(s.cam.eye),look},light(s)};
            const size_t first=s.moving.size();
            caber(log,pole.heel,pole.axis,fit.size,n<32.?2:n<171.?1:0,seed);
            for(size_t j=first;j<s.moving.size();++j)s.moving[j].kind=elements::localActorTag(s.moving[j].kind);
        }
    }
    participant(s,centre-layout.r*3.30,look+pi*.50,refereeKit(seed+129u,false),
                {Scorecard,cycle(elapsed*.16,1.)},t,seed+129u,zoom);
}
inline void fellPace(Scene& s,const Field& f,V centre,double ra,double rb,double elapsed,double t,double zoom){
    const int n=8;
    for(int i=0;i<n;++i){
        const auto key=f.site.seed+133u+uint32_t(i)*19813u;
        const double angle=elapsed*.143-i*.088+std::sin(elapsed*.077+i)*.031;
        const V q=ellipse(f,centre,ra-.54*(i%3),rb-.61*(i%3),angle);
        const V target=ellipse(f,centre,ra,rb,angle+.025);
        participant(s,q,bearing(target-q),fellKit(key),{Sprint,cycle(elapsed*.71+i*.11,1.)},
                    t+.21*i,key,zoom);
    }
}
inline void backholdPair(Scene& s,const Field& f,V centre,double elapsed,double t,double zoom){
    const double phase=cycle(elapsed,11.)/11.;
    const double rotation=f.site.bearing+2.*pi*phase;
    // Both halves use the same ground datum and phase. Only the soles
    // respond independently to the small height variations on the grass.
    const V root=onGround(s,centre,0.),eye=vector(s.cam.eye);
    const double d=(root+vertical-eye).length()*zoom;
    if(d<=735.&&sphere(s,root+vertical,1.64)&&openGround(s,centre,true)){
        const size_t first=s.moving.size();
        for(int i=0;i<2;++i){
            const double face=rotation+pi*i;
            const auto key=f.site.seed+7159u+uint32_t(i)*9753u;
            const auto kit=backholdKit(key);
            Frame at{root-eye-horizontal(face)*(holdBehind*figureScale(kit,key)),face};
            Shape player{s.moving,at,light(s)};
            personFigure(player,kit,{Backhold,phase},t,key,d<25.?2:d<62.?1:d<131.?0:-1,
                [&](V p){return std::clamp(floor(s,p.x+eye.x,p.y+eye.y)-root.z,-.149,.149);});
        }
        for(size_t i=first;i<s.moving.size();++i)s.moving[i].kind=elements::localActorTag(s.moving[i].kind);
    }
    participant(s,centre+f.f*2.21,f.site.bearing+pi,refereeKit(f.site.seed,false),
                {Stand},t,f.site.seed+12758u,zoom);
}

inline void morrisShow(Scene& s,const Field& field,const Clock& clock,double elapsed,double zoom){
    const uint32_t seed=field.site.seed;
    const double pulse=elapsed*.607;
    for(int i=0;i<6;++i){
        const auto id=seed+uint32_t(i)*35491u;
        const double side=i%2?1.:-1.,row=i/2-1;
        const double u=cycle(pulse+row*.061,1.);
        const double sway=.17*std::sin(u*2.*pi),step=.17*std::cos(u*2.*pi);
        const V q=field.point(side*(.92+sway),row*1.36+side*step);
        const auto bearing=field.site.bearing+side*(-.50*pi+.19*std::sin(u*2.*pi));
        participant(s,q,bearing,morrisKit(id),{MorrisStep,u},clock.seconds,id,zoom);
    }
    for(int i=0;i<12;++i){
        const auto id=seed+uint32_t(i)*19087u+579u;
        const double side=i%2?1.:-1.,u=(i/2-2.5)*1.19;
        const V q=field.point(side*(field.w*.218+.44*unit(id)),u);
        participant(s,q,field.site.bearing-side*pi*.50,spectatorKit(id,false),
                    {i%5==0?Clap:i%3==0?FoldArms:Stand,cycle(pulse*.63+unit(id),1.)},
                    clock.seconds,id,zoom,true);
    }
}

inline void play(Scene& s,const GatheringSite& site,const Clock& clock,double apparent,double zoom,double rain){
    const Field f{site};
    const bool sporting=site.kind==HighlandGames||site.kind==LakelandSports;
    const double elapsed=3600.*(clock.hour-site.opens);
    if(site.kind==MorrisDancing){
        if(apparent<650.)morrisShow(s,f,clock,elapsed,zoom);
        return;
    }
    const size_t start=s.moving.size();
    const size_t budget=start+83000;
    if(apparent>870.){
        buffet(s,f,clock,apparent,zoom,rain,start+26000);
        return;
    }
    if(sporting){
        const V centre=f.norm(.105,-.007);
        const double a=f.w*.276,b=f.l*.347;
        arenaRope(s,f,centre,a,b,apparent);
        const auto count=std::clamp(int((a+b)*.60),16,33);
        if(site.kind==HighlandGames){
            const bool tugStage=(site.flags&2)&&int(elapsed/106.)%3==2;
            if(tugStage)tugContest(s,f,centre,clock.seconds,zoom);
            else caberShow(s,f,centre-f.f*2.03,elapsed,clock.seconds,zoom);
            flingers(s,f,centre-f.f*(b*.59),elapsed,clock.seconds,zoom);
            highlandPipers(s,f,centre+f.r*(a*.68)+f.f*(b*.57),elapsed,clock.seconds,zoom);
        }else{
            fellPace(s,f,centre,a*.76,b*.79,elapsed,clock.seconds,zoom);
            backholdPair(s,f,centre+f.r*.44-f.f*4.21,elapsed,clock.seconds,zoom);
            if(site.flags&2)tugContest(s,f,centre+f.f*(b*.38)+f.r*1.89,clock.seconds,zoom,.79);
        }
        buffet(s,f,clock,apparent,zoom,rain,budget-16500);
        visitors(s,f,clock,elapsed,zoom,centre,a,b,rain,count,true,budget);
    }else{
        const bool tug=site.flags&2;
        int n=std::clamp(int(f.w*.54),10,28);
        if(tug)n=std::clamp(n-6,7,22);
        const auto ctr=f.norm(.034,.025);
        if(tug)
            tugContest(s,f,f.norm(.058,.062),clock.seconds,zoom,f.l<43.? .74:1.0);
        buffet(s,f,clock,apparent,zoom,rain,budget-17700);
        visitors(s,f,clock,elapsed,zoom,ctr,f.w*(tug?.25:.19),f.l*.29,rain,n,false,budget);
    }
}
} // namespace fair

class Gatherings {
    std::vector<GatheringSite> sites;
    static bool active(const GatheringSite& r,const Clock& t){
        return t.ordinal>=r.day&&t.ordinal<=r.day+(r.flags&1)&&t.hour>=r.opens&&t.hour<r.closes;
    }
public:
    bool load(const std::string& root){
        std::ifstream in(root+"/Activity/PlacesEvents.bin",std::ios::binary|std::ios::ate);
        if(!in)return false;
        const auto bytes=in.tellg();
        in.seekg(0);
        char sig[8];uint32_t n;
        if(!in.read(sig,8)||std::memcmp(sig,"OSEVENT1",8)||
           !in.read(reinterpret_cast<char*>(&n),4)||!n||n>1000||
           bytes!=std::streamoff(12+uint64_t(n)*sizeof(GatheringSite)))return false;
        std::vector<GatheringSite> loaded(n);
        if(!in.read(reinterpret_cast<char*>(loaded.data()),n*sizeof(GatheringSite)))return false;
        for(const auto& r:loaded){
            if(!gb::contains(r.x,r.y)||!std::isfinite(r.x+r.y+r.bearing+r.width+r.length+r.opens+r.closes)||
               r.day<1||r.day+(r.flags&1)>365||r.kind<1||r.kind>5||r.flags>3||
               r.opens<0.||r.closes>24.||r.opens>=r.closes||std::abs(r.bearing)>3.15f||
               r.width<(r.kind==MorrisDancing?8.3f:10.f)||r.width>200.f||
               r.length<(r.kind==MorrisDancing?12.f:15.f)||r.length>210.f)return false;
        }
        sites.swap(loaded);return true;
    }
    bool uses(const Site& pitch,const Clock& time)const{
        for(const auto& r:sites){
            if(!active(r,time)||r.kind>=FoodFestival)continue;
            const V q{pitch.x-r.x,pitch.y-r.y,0.};
            if(std::abs(q.dot(rightward(r.bearing)))<r.width*.50+pitch.width*.25&&
               std::abs(q.dot(horizontal(r.bearing)))<r.length*.50+pitch.length*.25)return true;
        }
        return false;
    }
    void draw(Scene& s,const Clock& time,double seconds,double zoom)const{
        const V eye=vector(s.cam.eye);
        const size_t begin=s.moving.size();
        for(const auto& r:sites){
            if(!active(r,time)||std::hypot(r.x-eye.x,r.y-eye.y)>2500.||!s.land.within(r.x,r.y))continue;
            const V centre=onGround(s,{r.x,r.y,1.});
            const double apparent=(centre-eye).length()*zoom;
            const double extent=.70*std::hypot(r.width,r.length);
            if(apparent>1830.||!sphere(s,centre,extent)||s.moving.size()-begin>65000)continue;
            const double rain=s.atmosphere.rainAt(s.land,r.x,r.y,centre.z,seconds);
            if(s.atmosphere.speed>17.4||rain>(r.kind==VillageFete?.26:.35))continue;
            fair::play(s,r,time,apparent,zoom,rain);
        }
    }
};
} // namespace activity::places
