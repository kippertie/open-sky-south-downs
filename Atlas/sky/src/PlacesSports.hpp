#pragma once
#include "PlacesLineup.hpp"
#include "PlacesSurface.hpp"

namespace activity::places {
struct Event {
    bool playing=false,match=false;
    double audience=0.;
};
inline Event event(const Site& r,const Clock& t,double rain,double wind){
    const bool school=(r.flags&1)!=0,club=(r.flags&2)!=0,rural=(r.flags&8)!=0;
    const double seed=unit(r.seed+19u);
    const uint32_t date=uint32_t(t.serial+1000000);
    const double chance=unit(r.seed+33865u*date),kickoff=unit(r.seed+311u+date*617u);
    const auto during=[&](double start,double duration){
        return t.hour>=start&&t.hour<start+duration;
    };
    if(t.hour<8.30||t.hour>20.55)return {};
    switch(r.kind){
        case Cricket:{
            if(t.ordinal<105||t.ordinal>263||rain>.065||wind>13.5)return {};
            const double start=12.63+1.52*kickoff;
            if(t.weekend&&!school&&chance<(club?.61:rural?.37:.27)&&during(start,3.75))
                return {true,true,club?.85:.61};
            if(!t.weekend&&chance<(club?.26:.14)&&during(16.70+1.36*kickoff,1.8))
                return {true,false,.22};
            return {};
        }
        case Football:case Rugby:{
            if(rain>.39||wind>17.5)return {};
            const bool off=t.ordinal>=150&&t.ordinal<=215;
            if(school){
                return {!t.weekend&&chance<.29&&during(12.6+2.1*seed,.87),false,.0};
            }
            const double chanceLimit=(off?.63:1.)*(club?.74:rural?.54:.39);
            const double start=10.12+4.75*kickoff;
            if(t.weekend&&chance<chanceLimit&&during(start,r.kind==Rugby?1.53:1.82))
                return {true,true,club?.76:.53};
            if(!t.weekend&&chance<(club?.39:.24)&&during(16.05+1.96*kickoff,1.48))
                return {true,false,rural?.21:.12};
            return {};
        }
        case Bowls:{
            if(t.ordinal<96||t.ordinal>281||rain>.075||wind>12.7)return {};
            const bool match=!school&&t.weekend&&chance<(club?.72:.56)&&during(12.54+2.06*kickoff,2.65);
            const bool practice=!t.weekend&&chance<.46&&during(13.25+3.1*kickoff,1.42);
            return {match||practice,match,match?.51:.11};
        }
        case Tennis:{
            if(!(r.flags&16)&&rain>.10)return {};
            if(rain>.19||wind>10.9||(school&&t.weekend))return {};
            const bool summer=t.ordinal>=91&&t.ordinal<290;
            const bool play=chance<(summer?.63:.33)&&during(t.weekend?9.22+6.5*kickoff:14.68+3.3*kickoff,
                                                         t.weekend?1.9:1.3);
            return {play,play&&!school&&seed<.39,school?.0:.18};
        }
        default:return {};
    }
}
struct Pitch {
    const Site& site;
    V centre,right,forward;
    double w,d;
    Pitch(const Site& r):site(r),centre{r.x,r.y,0.},right(rightward(r.bearing)),forward(horizontal(r.bearing)),
        w(r.width),d(r.length){}
    V point(double x,double y,double z=0.)const{return centre+right*x+forward*y+vertical*z;}
    V norm(double x,double y,double z=0.)const{return point(.5*w*x,.5*d*y,z);}
    double turnTo(V from,V to)const{return (to-from).length()>.12?bearing(to-from):site.bearing;}
};
inline constexpr Colour chalk{202,203,182},goalWhite{224,228,215};
inline void perimeter(Scene& s,const Pitch& p,double left,double right,double bottom,double top,Colour c,double line){
    strip(s,p.point(left,bottom),p.point(right,bottom),line,c);
    strip(s,p.point(right,bottom),p.point(right,top),line,c);
    strip(s,p.point(right,top),p.point(left,top),line,c);
    strip(s,p.point(left,top),p.point(left,bottom),line,c);
}
inline void circle(Scene& s,const Pitch& p,V centre,double a,double b,double line,Colour c,int n=26){
    const auto q=[&](int i){
        const double spin=i*2.*pi/n;
        return centre+p.right*(a*std::cos(spin))+p.forward*(b*std::sin(spin));
    };
    for(int i=0;i<n;++i)strip(s,q(i),q(i+1),line,c);
}
inline void goal(Scene& s,const Pitch& p,double end,bool rugby,double apparent){
    V centre=p.norm(0.,end);
    const double width=rugby?5.6:std::clamp(p.w*.107,3.6,7.32);
    const double post=rugby?7.5:std::clamp(p.d*.028,1.72,2.44);
    const double crossbar=rugby?3.:post;
    const auto a=onGround(s,centre-p.right*(width*.5)),b=onGround(s,centre+p.right*(width*.5));
    const double r=rugby?.064:.051,depth=1.63;
    const V rear=p.forward*(std::copysign(depth,end));
    Shape shape{s.moving,Frame{{}},light(s)};
    for(auto base:{a,b}){
        shape.beam(base,base+vertical*post,r,r,goalWhite,apparent<190.?8:5,true);
        if(rugby)
            shape.beam(base,base+vertical*1.62,.168,.168,end>0.?Colour{69,101,154}:Colour{143,63,57},8,true);
    }
    shape.beam(a+vertical*crossbar,b+vertical*crossbar,r,r,goalWhite,apparent<190.?8:5,true);
    if(rugby||apparent>385.)return;
    const V aBack=onGround(s,a+V{rear.x,rear.y,-a.z}),bBack=onGround(s,b+V{rear.x,rear.y,-b.z});
    shape.beam(aBack,bBack,.032,.032,goalWhite,4);
    shape.beam(a+vertical*post,aBack+vertical*(post*.68),.031,.032,goalWhite,4);
    shape.beam(b+vertical*post,bBack+vertical*(post*.68),.031,.032,goalWhite,4);
    shape.beam(aBack,aBack+vertical*(post*.68),.028,.028,goalWhite,4);
    shape.beam(bBack,bBack+vertical*(post*.68),.028,.028,goalWhite,4);
    const int threads=apparent<115.?22:10;
    const double gauge=apparent<115.?.008:.012;
    const Colour nylon{191,193,177};
    for(int i=0;i<=threads;++i){
        double u=double(i)/threads;
        V f=a+(b-a)*u,g=aBack+(bBack-aBack)*u;
        auto cap=f+vertical*post,hook=g+vertical*(post*.68);
        shape.beam(cap,hook,gauge,gauge,nylon,3);
        shape.beam(hook,g,gauge,gauge,nylon,3);
    }
    for(int i=1;i<=5;++i){
        const double z=post*.68*i/6.;
        shape.beam(aBack+vertical*z,bBack+vertical*z,gauge,gauge,nylon,3);
    }
}
inline void cornerFlags(Scene& s,const Pitch& p,double apparent){
    if(apparent>730.)return;
    for(double x:{-.985,.985})for(double y:{-.985,.985}){
        V q=onGround(s,p.norm(x,y));
        Shape a{s.moving,Frame{q,p.site.bearing},light(s)};
        a.beam({0,0,0},{0,0,1.45},.018,.015,goalWhite,5);
        V direction=horizontal(s.atmosphere.from+pi-p.site.bearing);
        V hz=direction*.34+vertical*(.039*std::sin(s.airTime*4.+x+y));
        a.tri({0,0,1.45},{0,0,1.16},vertical*1.31+hz,{213,144,42});
    }
}
inline void sightScreen(Scene& s,const Pitch& p,double end,double apparent){
    if(apparent>1500.||p.d<59.||p.w<50.||!(p.site.flags&2)||(p.site.flags&1))return;
    V at=p.norm(0.,end*.950);
    if(!openGround(s,at))return;
    const double heading=p.site.bearing+(end>0.?pi:0.);
    const double wide=std::clamp(p.w*.045,3.85,5.38);
    const double h=std::clamp(wide*.771,2.9,3.99);
    Shape a{s.moving,grounded(s,at,heading,.91,wide),light(s)};
    const Colour slat{222,225,213},post{173,184,177};
    for(double x:{-.51*wide,.51*wide}){
        a.beam({x,0,.12},{x,0,h+.48},.058,.055,post,5);
        a.beam({x,-1.22,.27},{x,-.16,h*.58},.045,.047,metal,5);
        a.beam({x,-1.26,.29},{x,.34,.29},.051,.051,post,5);
        a.beam({x-.06,-.83,.241},{x+.06,-.83,.241},.230,.23,{58,62,56},8,true);
    }
    const int boards=apparent<470.?12:5;
    for(int i=0;i<boards;++i){
        const double x=-wide*.5+wide*i/boards,s=wide/boards;
        a.box({x,-.076,.51},{x+s-.023,.058,h+.48},tone(slat,.94+.09*unit(p.site.seed+uint32_t(i)*181u)),false);
    }
    for(double z:{.50,h+.48})a.beam({-.53*wide,-.026,z},{.53*wide,-.026,z},.040,.040,post,5);
}
// The underlying land cover is often a mixture of lawn and a fraction
// of a neighbouring car park. Give a fitted court a continuous surface,
// within its own surveyed bounds and under the actual lines. Keep the
// projected wear pattern stable as the tessellation changes.
inline void tennisGround(Scene& s,const Pitch& p,double half,double baseline){
    const bool hard=(p.site.flags&16)!=0;
    const double edge=std::min(p.w*.496,half+3.39);
    const double end=std::min(p.d*.496,baseline+5.64);
    const V eye=vector(s.cam.eye);
    uint32_t site=uint32_t(int(std::floor(p.centre.x/165.)))*1733u+uint32_t(int(std::floor(p.centre.y/165.)));
    const auto paint=hard?(unit(site)<.35?Colour{68,110,129}:Colour{67,114,99}):Colour{113,135,86};
    const auto col=tone(paint,.932+.13*unit(p.site.seed+61u));
    const auto offset=p.centre-eye+vertical*.015;
    againstTerrain(s,p.centre,p.right,p.forward,edge,end,[&](V q){
        Vec3 uv{float(q.dot(p.right)/half),float(q.dot(p.forward)/baseline),hard?3.f:2.f};
        s.moving.push_back({position(offset+q),uv,tone(col,1.f/255.f),elements::localActorTag(elements::pitchTag())});
    });
}
inline void marks(Scene& s,const Pitch& p,double apparent){
    const Site& r=p.site;
    const double hx=p.w*.485,hy=p.d*.485;
    if(r.kind==Football||r.kind==Rugby){
        const bool rugby=r.kind==Rugby;
        for(double end:{-.973,.973})goal(s,p,end,rugby,apparent);
        cornerFlags(s,p,apparent);
        if(apparent>1030.)return;
        perimeter(s,p,-hx,hx,-hy,hy,chalk,.104);
        strip(s,p.point(-hx,0),p.point(hx,0),.105,chalk);
        if(rugby){
            for(double end:{-1.,1.}){
                const double y=end*(hy-std::min(22.,hy*.49));
                strip(s,p.point(-hx,y),p.point(hx,y),.106,chalk);
            }
            if(apparent<360.)for(double end:{-1.,1.}){
                for(int i=-5;i<=5;++i){
                    double x=p.w*i*.083,y=end*std::min(10.,hy*.32);
                    strip(s,p.point(x-.61,y),p.point(x+.61,y),.095,chalk);
                }
            }
        }else{
            const double radius=std::clamp(p.w/7.7,3.2,9.15);
            circle(s,p,p.centre,radius,radius,.095,chalk);
            for(double end:{-1.,1.}){
                for(double k:{0.,1.}){
                    const double box=(k*.18+.21)*p.w,y=end*(hy-(k*.141+.067)*p.d);
                    strip(s,p.point(-box,end*hy),p.point(-box,y),.096,chalk);
                    strip(s,p.point(-box,y),p.point(box,y),.096,chalk);
                    strip(s,p.point(box,y),p.point(box,end*hy),.096,chalk);
                }
                if(apparent<275.)
                    strip(s,p.point(-.11,end*(hy-p.d*.105)),p.point(.11,end*(hy-p.d*.105)),.20,chalk);
            }
        }
    }else if(r.kind==Cricket){
        if(apparent>1350.)return;
        const bool club=(r.flags&2)!=0&&(r.flags&1)==0;
        const Colour square{139,138,99};
        const auto eye=vector(s.cam.eye);
        const auto first=s.moving.size();
        const int wide=apparent<88.?5:apparent<182.?3:1;
        const int bands=apparent<88.?31:13;
        Shape turf{s.moving,Frame{{}},light(s)};
        for(int track=club?-1:0;track<=(club?1:0);++track){
            auto point=[&](int i,int j){
                double y=(2.*j/bands-1.)*10.34;
                double x=track*3.19+1.511*(2.*i/wide-1.);
                return onGround(s,p.point(x,y),.017)-eye;
            };
            V prev[6];
            for(int i=0;i<=wide;i++)prev[i]=point(i,0);
            for(int j=1;j<=bands;j++){
                V left=point(0,j);
                for(int i=0;i<wide;i++){
                    V right=point(i+1,j);
                    auto freshlyCut=track<0?Colour{123,138,88}:Colour{109,132,85};
                    Colour dye=track?freshlyCut:square;
                    double wear=std::abs((j-.5)*2./bands-1.);
                    if(!track&&wear>.71)
                        dye=combine(dye,{162,137,98},.48+.323*unit(r.seed+uint32_t(87*i+j)));
                    turf.face(prev[i],prev[i+1],right,left,tone(dye,.971+.048*unit(r.seed+uint32_t(j/3)*391u)),vertical);
                    prev[i]=left;left=right;
                }
                prev[wide]=left;
            }
        }
        for(size_t j=first;j<s.moving.size();++j)s.moving[j].kind=elements::localActorTag(elements::pitchTag());
        for(double end:{-1.,1.}){
            const double y=10.058*end;
            strip(s,p.point(-1.36,y-1.22*end),p.point(1.36,y-1.22*end),.047,chalk);
            strip(s,p.point(-1.36,y),p.point(1.36,y),.045,chalk);
            if(apparent<500.){
                V q=onGround(s,p.point(0,y));
                Shape a{s.moving,Frame{q,r.bearing},light(s)};
                for(double x:{-.112,0.,.112})a.beam({x,0,0},{x,0,.711},.017,.015,{216,204,169},6,true);
                a.beam({-.135,0,.719},{.135,0,.719},.012,.012,{221,206,166},5);
            }
            sightScreen(s,p,end,apparent);
        }
        if(apparent<720.){
            const double radius=club?.904:.94;
            if(club)circle(s,p,p.centre,p.w*.5*radius,p.d*.5*radius,.084,{191,190,151},52);
            Shape a{s.moving,Frame{{}},light(s)};
            for(int i=0;i<30;++i){
                const double t=i*(2.*pi/30.);
                const V q=onGround(s,p.norm(radius*std::cos(t),radius*std::sin(t)));
                a.beam(q,q+vertical*.082,.131,.042,white,6,true);
            }
        }
    }else if(r.kind==Tennis){
        if(apparent>720.)return;
        const double half=std::min(hx,5.485),baseline=std::min(hy,11.885);
        tennisGround(s,p,half,baseline);
        perimeter(s,p,-half,half,-baseline,baseline,chalk,.057);
        if(half>4.45){
            strip(s,p.point(-4.117,-baseline),p.point(-4.117,baseline),.05,chalk);
            strip(s,p.point(4.117,-baseline),p.point(4.117,baseline),.05,chalk);
        }
        const double service=std::min(6.40,baseline*.55);
        const double side=half>4.45?4.117:half;
        for(double end:{-1.,1.}){
            strip(s,p.point(-side,end*service),p.point(side,end*service),.052,chalk);
            strip(s,p.point(0.,end*baseline),p.point(0.,end*(baseline-.119)),.05,chalk);
        }
        strip(s,p.point(0.,-service),p.point(0.,service),.052,chalk);
        Shape a{s.moving,Frame{{}},light(s)};
        const double post=half+.914;
        const V l=onGround(s,p.point(-post,0.)),r0=onGround(s,p.point(post,0.));
        const int n=apparent<125.?24:10;
        for(auto at:{l,r0})a.beam(at,at+vertical*1.069,.043,.043,{77,103,90},6,true);
        for(int i=0;i<n;++i){
            const double u=double(i)/n,v=double(i+1)/n;
            const double ha=1.07-.156*std::sin(u*pi),hb=1.07-.156*std::sin(v*pi);
            const V A=l+(r0-l)*u,B=l+(r0-l)*v;
            a.beam(A+vertical*ha,B+vertical*hb,.023,.023,goalWhite,4);
            if(apparent<320.)a.beam(A,A+vertical*ha,.009,.009,{74,81,73},3);
        }
        if(apparent<240.)for(int i=1;i<6;++i)
            a.beam(l+vertical*(.149*i),r0+vertical*(.149*i),.009,.009,{70,79,68},3);
    }else if(r.kind==Bowls&&apparent<590.){
        perimeter(s,p,-hx,hx,-hy,hy,{131,123,98},.157);
        Shape a{s.moving,Frame{{}},light(s)};
        for(int i=-2;i<=2;++i)for(double end:{-.472,.472}){
            const V q=onGround(s,p.point(p.w*.168*i,p.d*end));
            a.beam(q,q+vertical*.21,.079,.042,white,5,true);
        }
    }
}

inline void sportingBall(Scene& s,V p,double radius,Colour dye,double apparent,bool panels=false){
    if(apparent>350.)return;
    const V q=onGround(s,p+vertical*radius,0.);
    if(!sphere(s,q,radius*1.42))return;
    const size_t first=s.moving.size();
    Shape ball{s.moving,Frame{q-vector(s.cam.eye),cycle(s.airTime*8.,2.*pi)},light(s)};
    if(panels&&apparent<63.)stitchedBall(ball,{},radius,dye);
    else sphereMesh(ball,{},radius,dye,apparent<62.?2:0);
    for(size_t i=first;i<s.moving.size();++i)s.moving[i].kind=elements::closeWingTag();
}
inline void spectators(Scene& s,const Pitch& p,const Event& e,double now,double apparent,double cheer){
    if(p.site.auxA<2.f||e.audience<=0.||apparent>650.)return;
    const V centre=p.centre+V{p.site.offsetX,p.site.offsetY,0.};
    const V along=horizontal(p.site.auxB);
    const int max=std::min(18,3+int(p.site.auxA*1.10));
    const int people=std::clamp(int(std::round(e.audience*max)),1,max);
    const double face=p.turnTo(centre,p.centre);
    for(int i=0;i<people;++i){
        const auto key=p.site.seed+24113u+uint32_t(i)*76831u;
        const double u=(i+.50)/people-.5;
        const double spread=(u+.117*(unit(key+31u)-.5))*p.site.auxA*1.85;
        const V shift=rightward(p.site.auxB)*(unit(key+11u)*.82-.37);
        const V where=centre+along*spread+shift;
        const bool seat=p.site.kind==Cricket&&e.match&&unit(key+7u)>.73&&apparent<240.;
        const bool wet=s.atmosphere.speed>9.7||s.atmosphere.moisture>.0011;
        const auto kit=spectatorKit(key,wet);
        const double wave=cheer*(.66+.34*unit(key+976u));
        const Action idle=unit(key+99u)>.72?Sip:unit(key+671u)>.45?FoldArms:Stand;
        Gesture g=seat?Gesture{Sit}:(wave>.21&&unit(key+11u)>.30)?Gesture{Clap,wave}:
            Gesture{idle,cycle(now*.115+unit(key+871u),1.)};
        const double body=face+.37*(unit(key+2u)-.5);
        if(seat&&openGround(s,where)){
            auto front=onGround(s,where);
            Shape a{s.moving,Frame{front,body,0.,0.,figureScale(kit,key)},light(s)};
            foldingSeat(a,tone(kit.top,.81),apparent<63.?2:1);
        }
        person(s,where,body,kit,g,now,key,apparent);
    }
    if(p.site.kind==Cricket&&e.match&&(p.site.flags&2)&&p.site.auxA>5.1&&apparent<550.){
        const V panel=centre+along*(p.site.auxA*.92);
        if(openGround(s,panel)){
            Shape a{s.moving,Frame{onGround(s,panel),face},light(s)};
            constexpr Colour fascia{60,71,56},inner{44,49,40},numeral{219,218,184};
            for(double x:{-.62,.62})a.box({x-.053,-.065,0},{x+.053,.080,1.35},metal,false);
            a.box({-.78,-.16,.78},{.78,.068,1.86},fascia,false);
            a.box({-.72,.068,.83},{.72,.080,1.79},inner,false);
            for(double y:{1.10,1.59}){
                for(int j=0;j<3;++j){
                    const double x=.34*j-.44;
                    a.box({x,.08,y},{x+.075,.084,y+.136},numeral,false);
                    if((p.site.seed+unsigned(j)+unsigned(y*100.))&1u)
                        a.box({x+.082,.08,y+.061},{x+.151,.084,y+.136},numeral,false);
                }
            }
        }
    }
}
struct BallKey {double time,x,y,lob;};
template<size_t N>
inline V relay(const Pitch& p,const BallKey (&keys)[N],double t,double attack,double side){
    const BallKey* lo=keys;
    while(lo<keys+N-2&&t>=lo[1].time)++lo;
    const auto& a=*lo;const auto& b=lo[1];
    const double u=std::clamp((t-a.time)/(b.time-a.time),0.,1.);
    return p.norm(side*tween(u,a.x,b.x),tween(u,a.y,b.y)*attack,b.lob*4.*u*(1.-u));
}
inline void football(Scene& s,const Pitch& p,const Event& e,double now,double apparent,bool rugby){
    const double duration=rugby?58.:66.;
    const double t=cycle(now,duration);
    const auto k=p.site.seed+uint32_t(int64_t(std::floor(now/duration)))*17881u;
    const bool home=(k&1u)==0;
    const double attack=home?1.:-1.,side=unit(k+108u)>.5?1.:-1.;
    constexpr BallKey footballPlay[]={
        {0,0,-.02,0},{8,.24,.08,.02},{12,.45,.15,.10},{14,.73,.21,.35},
        {23,.71,.41,.02},{26,.29,.53,1.15},{34,.16,.68,.02},{35,0,.925,2.05},
        {40,0,.91,.24},{45,-.64,.55,2.42},{55,-.34,.27,.04},{66,0,-.02,.11}
    };
    constexpr BallKey rugbyPlay[]={
        {0,0,-.02,0},{8,.14,.17,.10},{10,.36,.15,.85},{17,.53,.40,.13},
        {19,.73,.37,.81},{25,.77,.66,.12},{27,.48,.62,.88},{34,.46,.82,.10},
        {36,.21,.88,4.6},{42,.16,.75,1.06},{49,-.16,.33,1.17},
        {58,0,-.02,.42}
    };
    const auto ballAt=[&](double u){return rugby?relay(p,rugbyPlay,u,attack,side):relay(p,footballPlay,u,attack,side);};
    const V ball=ballAt(t),target=ballAt(std::min(duration,t+.16)),drift=target-ball;
    const double bx=(ball-p.centre).dot(p.right)/(p.w*.5),by=(ball-p.centre).dot(p.forward)/(p.d*.5);
    const int players=e.match?(rugby?15:11):apparent<320.?5:4;
    struct Possession{int player;double start,end;};
    constexpr Possession footballPossession[]={{10,0.,12.},{6,14.,23.},{9,25.8,34.},{0,35.8,42.},{2,45.,65.}};
    constexpr Possession rugbyPossession[]={{9,0.,8.},{12,10.,17.},{13,19.,25.},{14,27.,34.},{7,38.3,57.}};
    const Possession* phases=rugby?rugbyPossession:footballPossession;
    const int stages=rugby?int(std::size(rugbyPossession)):int(std::size(footballPossession));
    const double dynamics=apparent>840.?.61:1.;
    const Kit homeKit=homeKits[p.site.seed%std::size(homeKits)];
    const Kit awayKit=awayKits[(p.site.seed>>5)%std::size(awayKits)];
    bool inHand=false;
    for(int team=0;team<2;++team){
        const double end=team?1.:-1.;
        const bool onBall=(team==0)==home;
        for(int i=0;i<players;++i){
            auto drawKit=team?awayKit:homeKit;
            const uint32_t id=p.site.seed+uint32_t(team)*83817u+uint32_t(i)*129853u;
            const double a=unit(id+797u)*2.*pi,b=unit(id+578u)*2.*pi;
            double row=0.,col=0.;
            if(rugby){
                drawKit.cut=RugbyHoops;
                drawKit.build=i<8?1.10f:1.f;
                row=i<8?.09+.051*(i/4):.31+.047*(i-8);
                col=i<8?(.28*(i%4)-.46):(.23*(i-8)-.68);
            }else if(i==0){
                row=.883;col=.0;
                drawKit={{80,127,92},{225,203,139},{51,61,64},{89,115,87},false,false,false,true};
                if(team)drawKit.top={216,147,67};
            }else if(i<5){
                row=.57;col=(i-2.5)*.372;
            }else if(i<9){
                row=.20;col=(i-6.5)*.432;
            }else{
                row=-.37;col=(i-9.5)*.71;
            }
            if(!e.match){
                row=.38-(i%3)*.34;col=((i/2)%3-1)*.51;
            }
            double x=col+.30*bx+.17*std::sin(now*.181+a)*dynamics;
            double y=end*row+by*(i==0&&!rugby?.055:.43)+.165*std::cos(now*.163+b)*dynamics;
            Gesture g{(i==0&&!rugby)?Stand:Jog};
            double face=p.turnTo(p.norm(x,y),ball);
            double chase=0.;
            if(onBall)for(int k=0;k<stages;++k){
                const auto& stage=phases[k];
                const int player=e.match?stage.player:stage.player%players;
                if(player==i)
                    chase=std::max(chase,ease((t-stage.start+1.65)/2.1)*ease((stage.end+1.8-t)/1.75));
            }
            chase*=ease(t/2.9)*ease((duration-t)/2.6);
            if(chase>.001){
                const V moving=drift.length()>.08?drift.unit():p.forward*attack;
                const V before=ball-moving*.53;
                x=tween(chase,x,(before-p.centre).dot(p.right)/(p.w*.5));
                y=tween(chase,y,(before-p.centre).dot(p.forward)/(p.d*.5));
                face+=turn(face,bearing(moving))*chase;
                if(rugby){
                    if(chase>.74&&!inHand){
                        g={Carry};inHand=true;
                    }else g={Sprint};
                }
                else{
                    const double shot=std::min({std::abs(t-12.),std::abs(t-23.),std::abs(t-34.),std::abs(t-40.)});
                    g=shot<.94?Gesture{Kick,cycle(t+.22,1.)}:Gesture{Sprint};
                }
            }else if(i==0&&!rugby&&t>34.&&t<39.&&!onBall){
                x=.10*std::sin(t*1.91+team);
                g={Catch,(t-34.)/5.};
            }
            V p0=p.norm(std::clamp(x,-.89,.89),std::clamp(y,-.936,.936));
            person(s,p0,face,drawKit,g,now+unit(id+616u)*13.,id,apparent);
        }
    }
    if(e.match&&apparent<720.){
        const V p0=p.norm(std::clamp(bx-.22,-.80,.80),std::clamp(by*.53-.04,-.82,.82));
        const Kit ref=refereeKit(p.site.seed,false);
        person(s,p0,p.turnTo(p0,ball),ref,{Jog},now*.81,p.site.seed+4137u,apparent);
    }
    if(rugby){
        if(apparent<310.&&!inHand){
            V a=onGround(s,ball+vertical*(t<34.?1.16:.117),0.);
            Shape m{s.moving,Frame{a-vector(s.cam.eye)},light(s)};
            const size_t first=s.moving.size();
            rugbyBall(m,{},drift.length()>.08?drift.unit():p.forward,1.,apparent<54.?2:apparent<105.?1:0,
                      home?homeKit.trim:awayKit.trim);
            for(size_t j=first;j<s.moving.size();++j)s.moving[j].kind=elements::localActorTag(s.moving[j].kind);
        }
    }else sportingBall(s,ball,.106,{225,225,209},apparent,true);
    spectators(s,p,e,now,apparent,ease((t-31.)/5.)*ease((42.-t)/3.));
}
inline void cricket(Scene& s,const Pitch& p,const Event& e,double now,double apparent){
    const double t=cycle(now,40.);
    const uint32_t inning=p.site.seed+uint32_t(int64_t(std::floor(now/40.)))*52183u;
    const double side=(inning&1)?1.:-1.;
    const double strike=13.8,shot=15.15;
    const bool run=e.match&&unit(inning+334u)>.52;
    const double burst=run?ease((t-shot-.49)/3.1)*(1.-ease((t-22.)/3.6)):0.;
    const double east=side*(.27+.40*unit(inning+311u)),north=.26+.50*unit(inning+331u);
    V bat=p.point(-.59+side*.19+1.21*burst,9.12-17.7*burst);
    V nons=p.point(-1.24+2.43*burst,-8.95+18.01*burst);
    const auto batter=cricketKit(CricketHelmet,p.site.seed);
    Gesture batting=(burst>.05&&burst<.95)?Gesture{Sprint}:Gesture{Bat,std::clamp((t-shot)/1.13+batStrike,0.,1.)};
    person(s,bat,p.turnTo(bat,burst>.04?p.point(0.,-10.):p.point(-.42,-10.)),batter,batting,now,p.site.seed+79,apparent);
    person(s,nons,p.turnTo(nons,p.point(-.34,10.)),batter,burst>.05&&burst<.95?Gesture{Sprint}:Gesture{Stand},
           now+1.6,p.site.seed+390,apparent);
    double approach=ease((t-8.)/5.4),out=ease((t-15.85)/6.84);
    V bowl=p.point(.81,-p.d*.35+(p.d*.35-9.15)*approach-8.6*out);
    Gesture b=t>=12.96&&t<=14.32?Gesture{Bowl,(t-12.96)/1.36}:t>8.&&t<13.4?Gesture{Jog}:Gesture{Stand};
    auto bowler=cricketKit(CricketWhite,p.site.seed+4121u);bowler.cap=false;
    b.showBall=t<strike||t>=25.8;
    person(s,bowl,p.site.bearing+.035,bowler,b,now,p.site.seed+4121,apparent);
    const auto keeper=cricketKit(CricketKeeper,p.site.seed+5965u);
    V keep=p.point(.11,12.52+(t<strike?-.41:.2));
    person(s,keep,p.site.bearing+pi,keeper,{Catch,ease((t-12.7)/2.1)*ease((17.3-t)/2.)},
           now,p.site.seed+5965u,apparent);
    if(e.match){
        constexpr double places[9][2]={{-.20,.50},{-.37,.68},{-.76,.59},{-.73,-.29},{.77,-.34},
                                      {.63,.25},{.50,.63},{.07,-.61},{-.42,-.67}};
        for(int i=0;i<9;++i){
            const auto seed=p.site.seed+uint32_t(i+2)*10391u;
            const double fielder=std::abs(places[i][0]-east)+std::abs(places[i][1]-north);
            const double cue=(fielder<.52?.53:.13)*ease((t-15.)/3.2)*(1.-ease((t-22.)/4.8));
            double x=tween(cue,places[i][0],east)+.035*std::sin(t*.72+unit(seed)*pi);
            double y=tween(cue,places[i][1],north)+.033*std::cos(t*.54+unit(seed+99u)*pi);
            V q=p.norm(x,y);
            auto player=cricketKit(CricketWhite,seed);
            if(i%3==0)player.top={220,218,194};
            person(s,q,p.turnTo(q,t>16.&&t<24.?p.norm(east,north):bowl),player,cue>.18?Gesture{Jog}:Gesture{Stand},
                   now+unit(seed+711u)*2.,seed,apparent);
        }
        const auto ump=refereeKit(p.site.seed,true);
        const double call=ease((t-20.7)/1.)*(1.-ease((t-22.4)/1.3));
        person(s,p.point(.14,-12.32),p.site.bearing,ump,{Umpire,call},now,p.site.seed+1221u,apparent);
        V umpire=p.norm(.48,.25);
        person(s,umpire,p.turnTo(umpire,bat),ump,{Stand},now,p.site.seed+8819u,apparent);
    }else{
        const Kit field={{103,134,152},{205,212,194},{86,97,115},{62,75,88},true,true};
        for(double x:{-.39,.46}){
            const V q=p.norm(x,.13);
            person(s,q,p.turnTo(q,bat),field,{Stand},now,p.site.seed+uint32_t(x*10.+81.),apparent);
        }
    }
    if(apparent<350.&&t>=strike&&t<25.8){
        const double radius=.038;
        auto place=[&](V start,double angle,V local){
            return start+rightward(angle)*local.x+horizontal(angle)*local.y+vertical*(local.z-radius);
        };
        const auto seed=p.site.seed+4121u;
        const auto fit=fitFor(bowler,seed);
        auto contact=[&](){
            const auto key=p.site.seed+79;
            auto striker=fitFor(batter,key);
            const Gesture g{Bat,batStrike};
            auto m=fittedPose(g,now-t+shot,key,striker);
            V at=p.point(-.59+side*.19,9.12);
            return place(at,p.turnTo(at,p.point(-.42,-10.)),
                         m.hands[1]+batAxis(sweep(g))*(.667*striker.size)+V{0.,.04,0.});
        };
        V ball;
        if(t<shot){
            const auto m=fittedPose({Bowl,cricketRelease},now-t+strike,seed,fit);
            const V a=place(p.point(.81,-9.15),p.site.bearing+.035,cricketBall(m,fit.size)),b=contact();
            double u=(t-strike)/(shot-strike),bounce=.791;
            ball=a+(b-a)*u;
            if(u<bounce){
                double l=u/bounce;
                ball.z=(1.-l)*(a.z+.534*l);
            }else{
                double l=(u-bounce)/(1.-bounce);
                ball.z=l*(b.z+.103*(1.-l));
            }
        }else if(t<22.6){
            // Depart the actual stroke, then slow as the ball runs out.
            double u=(t-shot)/(22.6-shot);
            const V a0=contact(),a1=p.norm(east,north,.01);
            double progress=u*(1.588-.588*u);
            ball=a0+(a1-a0)*progress;
            ball.z=u<.426?(1.-u/.426)*(a0.z+23.04*u):.513*(1.-u)*std::abs(std::sin(26.*(u-.426)));
        }else{
            const double u=(t-22.6)/3.2;
            auto m=fittedPose({Stand},now-t+25.8,seed,fit);
            const V from=p.norm(east,north,.01);
            const V destination=place(bowl,p.site.bearing+.035,cricketBall(m,fit.size));
            ball=from+(destination-from)*u+vertical*(2.03*std::sin(pi*u));
        }
        sportingBall(s,ball,radius,{157,57,42},apparent);
    }
    spectators(s,p,e,now,apparent,ease((t-16.)/3.8)*ease((27.-t)/6.5));
}

inline void bowls(Scene& s,const Pitch& p,const Event& e,double now,double apparent){
    const int rinks=e.match&&p.w>26.?2:1;
    const double max=std::min(p.d*.379,18.8);
    for(int rink=0;rink<rinks;++rink){
        const double x=(rink-(rinks-1)*.5)*6.30;
        const double time=now+rink*23.1,t=cycle(time,25.);
        const int lane=int64_t(std::floor(time/25.))%4;
        const uint32_t seed=p.site.seed+uint32_t(rink)*48031u;
        const bool forward=(int64_t(std::floor(time/100.))&1)==0;
        const double end=forward?1.:-1.;

        for(int i=0;i<(e.match?6:4);++i){
            const bool bowlsNow=i==(lane+4)%4;
            const double px=x+(bowlsNow?-.269*end:(i%2?.94:-1.28));
            const double y=end*(bowlsNow?-max:(i>3?max-.63:-max-1.26-i*.63));
            V where=p.point(px,y);
            person(s,where,p.site.bearing+(forward?0.:pi)+(bowlsNow?0.:.27*std::sin(i)),
                 bowlsKit(seed+3899u*i,(i%2)!=0),bowlsNow?Gesture{Deliver,std::clamp((t-2.)/5.,0.,1.)}:Gesture{Stand},
                 now,seed+3899u*i,apparent);
        }
        const V jack=p.point(x+.23,end*max);
        sportingBall(s,jack,.041,white,apparent);
        for(int i=0;i<3;++i){
            const auto key=seed+uint32_t(i)*8851u;
            V there=jack+p.right*(unit(key+1u)*1.34-.69)+p.forward*(unit(key+11u)*2.18-1.20);
            sportingBall(s,there,.073,i%2?Colour{133,72,52}:Colour{57,61,57},apparent);
        }
        constexpr double releaseTime=2.+bowlRelease*5.;
        if(t>=releaseTime){
            double elapsed=std::clamp((t-releaseTime)/8.1,0.,1.);
            const double u=elapsed*(2.-elapsed);
            const double bias=std::sin(pi*u)*(1.15+unit(seed+486u));
            const int i=(lane+4)%4;
            const uint32_t actor=seed+3899u*i;
            auto fit=fitFor(bowlsKit(actor,(i%2)!=0),actor);
            auto m=fittedPose({Deliver,bowlRelease},now-t+releaseTime,actor,fit);
            V release=greenBowl(m,fit.size);
            const auto a=p.point(x+end*(release.x-.269),end*(release.y-max));
            const auto b=p.point(x+.19,end*(max-.52));
            sportingBall(s,a+(b-a)*u+p.right*bias,.069*fit.size,{80,71,57},apparent);
        }
    }
    spectators(s,p,e,now,apparent,0.);
}
inline void tennis(Scene& s,const Pitch& p,const Event& e,double now,double apparent){
    const int perSide=e.match?2:1;
    const double length=std::min(p.d*.5-1.04,11.17),width=std::min(p.w*.48,4.96);
    const double t=cycle(now,17.4);
    constexpr double serveHit=1.24,rallyStart=2.70,rallyStep=1.83;
    constexpr double radius=.034;
    const double spin=unit(p.site.seed+99u)*2.*pi;
    auto when=[](int hit){return hit?rallyStart+(hit-1)*rallyStep:serveHit;};
    auto feetX=[&](int hit){return width*(hit==0?-.47:.54*std::sin(hit*1.71+spin));};
    auto seed=[&](int team,int i=0){return p.site.seed+uint32_t(team)*7411u+uint32_t(i)*71993u;};
    auto uniform=[&](int team,int i=0){
        return tennisKit(p.site.seed+uint32_t(team)*1947u+uint32_t(i)*977u,team!=0);
    };
    auto shot=[&](int at,double sec){
        return at?Gesture{Swing,std::clamp(.30+(sec-when(at))/.86,0.,1.)}:
                  Gesture{Serve,std::clamp(sec/(serveHit/.579),0.,1.)};
    };
    auto direction=[&](int side){return p.site.bearing+(side?pi:0.);};
    auto contact=[&](int hit,double sec,bool toss){
        int team=hit&1;
        const auto id=seed(team);
        const auto fit=fitFor(uniform(team),id);
        const auto action=shot(hit,sec);
        auto m=fittedPose(action,now-t+sec+team*.53,id,fit);
        V q=toss?m.hands[0]+vertical*.051:racketCentre(m,action,fit.size);
        return p.point(feetX(hit),(team?1.:-1.)*length*.88)+rightward(direction(team))*q.x+
            horizontal(direction(team))*q.y+vertical*(q.z-radius);
    };
    int rally=t<rallyStart?0:1+int((t-rallyStart)/rallyStep);
    V ball;
    if(t<serveHit){
        constexpr double release=.48;
        if(t<release)ball=contact(0,t,true);
        else{
            double u=(t-release)/(serveHit-release);
            V a=contact(0,release,true),b=contact(0,serveHit,false);
            ball=a+(b-a)*u+vertical*(4.905*(serveHit-release)*(serveHit-release)*u*(1.-u));
        }
    }else{
        const double start=when(rally),end=when(rally+1);
        V a=contact(rally,start,false),b=contact(rally+1,end,false);
        double u=(t-start)/(end-start);
        constexpr double land=.727;
        ball=a+(b-a)*u;
        if(u<land){
            const double v=u/land;
            ball.z=(1.-v)*(a.z+(rally?4.03:3.38)*v);
        }else{
            const double v=(u-land)/(1.-land);
            ball.z=v*(b.z+.69*(1.-v));
        }
    }
    for(int team=0;team<2;++team){
        const double side=team?1.:-1.;
        int last=(rally&1)==team?rally:rally-1;
        int next=last+2;
        const double progress=last<0?0.:ease((t-when(last)-.49)/(when(next)-when(last)-1.23));
        const double courtX=last<0?feetX(team):tween(progress,feetX(last),feetX(next));
        for(int i=0;i<perSide;++i){
            double x=i?width*(team?.55:-.54)+.17*width*std::sin(t*.96+team*1.87):courtX;
            V where=p.point(x,side*length*(i?.39:.88));
            Gesture g{std::abs(progress-.5)<.398&&!i?Jog:Stand};
            if(!i){
                if(team==0&&t<2.15)g=shot(0,t);
                else if(t>when(next)-.258)g=shot(next,t);
                else if(last>=1&&t<when(last)+.602)g=shot(last,t);
            }
            person(s,where,i?p.turnTo(where,ball):direction(team),uniform(team,i),g,now+team*.53+i*.19,
                   seed(team,i),apparent);
        }
    }
    sportingBall(s,ball,radius,{221,218,105},apparent);
    spectators(s,p,e,now,apparent,0.);
}
inline void sports(Scene& s,const Site& r,const Clock& time,double apparent){
    if(!openGround(s,{r.x,r.y,0.})||s.cam.sun.z<.037f)return;
    const Pitch p(r);
    const double seconds=time.seconds-s.atmosphere.epoch;
    const double rain=apparent<1300.?s.atmosphere.rainAt(s.land,r.x,r.y,floor(s,r.x,r.y)+1.,seconds):0.;
    const auto e=event(r,time,rain,s.atmosphere.speed);
    marks(s,p,apparent);
    if(!e.playing||apparent>1120.)return;
    const double movement=time.seconds+unit(r.seed+783u)*182.7;
    switch(r.kind){
        case Football:football(s,p,e,movement,apparent,false);break;
        case Cricket:cricket(s,p,e,movement,apparent);break;
        case Rugby:football(s,p,e,movement,apparent,true);break;
        case Bowls:bowls(s,p,e,movement,apparent);break;
        case Tennis:tennis(s,p,e,movement,apparent);break;
    }
}
} // namespace activity::places
