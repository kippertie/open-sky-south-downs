#pragma once
#include "PlacesExcavators.hpp"

namespace activity::places::equipment {
inline void axle(Shape& a,double y,double c,double r,double w,const Motion& m,const Finish& f,int lod,
                 double steer=0.,int style=0,bool twin=false){
    a.beam({-c,y,r},{c,y,r},std::min(.19,r*.28),std::min(.19,r*.28),f.frame,lod?8:6,true);
    for(double side:{-1.,1.}){
        Shape turn=at(a,{side*c,y,r+.004},steer);
        tyres(turn,{},r,w,m.travel/r,f,lod,style,twin?0.:side);
        if(twin)tyres(turn,{side*w*1.06,0,0},r,w,m.travel/r,f,lod,style,side);
    }
}

inline void pallets(Shape& a,V p,double w,double l,double h,const Finish& f,uint32_t seed,int lod,bool contents){
    const Colour deck=tone({166,136,96},.83+.24*unit(seed+389u));
    for(double x:{-.78,0.,.78})
        a.box(p+V{w*x-w*.071,-l,.01},p+V{w*x+w*.071,l,.072},deck,false);
    const int boards=lod>1?7:lod?5:3;
    for(int i=0;i<boards;++i){
        const auto y=-l+i*(2.*l/boards);
        a.box(p+V{-w,y,.066},p+V{w,y+l*1.73/boards,.119},tone(deck,.92+.15*unit(seed+unsigned(i))),false);
    }
    if(!contents)return;
    const int levels=std::clamp(int(std::ceil(h/.32)),1,5),rows=lod>0?3:2;
    constexpr Colour boardsRgb[]={{163,134,101},{181,149,109},{198,178,145},{118,132,138},{150,150,123}};
    for(int j=0;j<levels;++j)for(int i=0;i<rows;++i){
        const auto k=seed+uint32_t(i)*133u+uint32_t(j)*1171u;
        const double x=.98*w-.049*unit(k),y=-l+i*(1.94*l/rows)+.022;
        const double z=.119+j*h/levels;
        const auto lo=p+V{-x,y,z},hi=p+V{x,y+1.88*l/rows,z+.992*h/levels};
        roundBox(a,lo,hi,.024,tone(boardsRgb[seed%std::size(boardsRgb)],.91+.18*unit(k+39u)),lod,false);
        if(lod>1){
            const V A{lo.x+.106,hi.y+.003,lo.z+.106},U{.071,0,0},T{0,0,.042};
            plate(a,A,U,T,{211,205,178});
            plate(a,{hi.x-.041,(lo.y+hi.y)*.5,hi.z+.005},{.031,0,0},{0,(hi.y-lo.y)*.447,0},{153,138,115});
        }
    }
    for(double x:{-.72,.73}){
        const V K=p+V{x*w,0.,h+.126};
        plate(a,K,{w*.038,0,0},{0,l*.98,0},f.guard);
        for(double y:{-.983,.983})plate(a,K+V{0,y*l,-h*.5},{w*.038,0,0},{0,0,h*.494},f.guard);
    }
}
inline void brownCargo(Shape& a,V p,double w,double l,double h,uint32_t seed,Stock stock,const Finish& f,int lod){
    if(stock==Pallets){
        pallets(a,p,w*.91,l*.92,h,f,seed,lod,true);
        return;
    }
    if(stock==Timber){
        const int n=lod>1?16:lod?12:8;
        for(int i=0;i<n;++i){
            const uint32_t key=seed+uint32_t(i)*289u;
            const int row=i%5;
            const double r=w*(.15+.066*unit(key+191u)),z=p.z+r+h*.415*(i/5);
            const double edge=.91+.11*unit(key+591u);
            const V q{p.x+w*(.317*row-.636),p.y-l*edge,z};
            const V end=q+V{.041*(unit(key+31u)-.5),2.*l*edge,0.};
            a.beam(q,end,r,r*(.92+.138*unit(key+627u)),tone({106,88,68},.84+.32*unit(key+392u)),
                   lod>1?10:lod?7:5,true);
            if(lod)for(double y:{-1.,1.}){
                const V u=(y<0?q:end)+V{0,y*.010,0};
                a.beam(u,u+V{0,y*.016,0},r*.87,r*.86,tone({183,149,105},.87+.19*unit(key+131u)),
                       lod>1?10:6,true);
                if(lod>1)
                    a.beam(u+V{0,y*.019,0},u+V{0,y*.021,0},r*.47,r*.46,{172,135,96},7,true);
            }
        }
        return;
    }
    loadRubble(a,p,w,l,h,f,seed,lod);
    if(stock==Scrap&&lod){
        constexpr Colour metal[]={{112,103,88},{101,94,92},{129,95,71},{111,122,116}};
        for(int i=0;i<(lod>1?8:4);++i){
            const uint32_t key=seed+uint32_t(i)*379u;
            Shape turn=at(a,p+V{w*.71*(2.*unit(key+89u)-1.),l*.61*(2.*unit(key+18u)-1.),h*.52},
                          2.*pi*unit(key+198u),.17+.66*unit(key+615u),.57*unit(key));
            const double t=.10+.36*unit(key+461u);
            turn.box({-.36,-t,0.},{.36,t,.062},metal[key%std::size(metal)],false);
        }
    }
}

inline V wheelLoader(Shape& a,uint32_t seed,Motion m,Stock stock,const Finish& f,int lod){
    const double steer=std::clamp(m.steering,-.44,.44);
    Shape front=at(a,{0,.12,.0},steer);
    double R=.842;
    roundBox(a,{-.781,-3.471,.763},{.781,-.128,1.829},.154,f.body,lod);
    roundBox(a,{-1.179,-3.761,.892},{1.179,-3.161,1.621},.245,f.guard,lod);
    powerDeck(a,.935,-3.502,-1.34,1.702,2.599,seed,f,lod);
    roundBox(a,{-1.013,-1.529,1.316},{1.013,-.126,1.685},.114,f.body,lod);
    cabin(a,{{-.743,-1.403,1.537},{.743,.0,3.446},.144,false,LoaderCab},f,m,lod,seed);
    axle(a,-2.154,1.102,R,.613,m,f,lod);
    roundBox(front,{-.703,.06,.799},{.703,2.433,1.344},.177,f.guard,lod);
    axle(front,1.648,1.143,R,.613,m,f,lod);
    V hinge{0,.12,1.183};
    a.beam(hinge-vertical*.41,hinge+vertical*.443,.281,.246,f.steel,lod?10:6,true);
    const double lift=keypose(m.phase,{.119,.035,.262,.53,.939,.96,.596,.231});
    const double angle=keypose(m.phase,{-.174,-.138,.192,.29,.27,-.874,-.499,-.311});
    V base{0.,.491,1.973};
    double alpha=-.417+1.132*lift;
    V unit{0.,std::cos(alpha),std::sin(alpha)},rise{0.,-unit.z,unit.y};
    V tip=base+unit*3.094;
    V joint=base+unit*1.754+rise*.229;
    V link=joint+vertical*.021,rocker=V{0.,-.226*std::cos(angle),.603+.207*std::sin(angle)};
    V lower=link-rocker*.48,upper=link+rocker;
    V curl=tip+V{0.,-.42*std::cos(angle)-.113*std::sin(angle),
                           -.42*std::sin(angle)+.113*std::cos(angle)};
    for(double s:{-1.,1.}){
        V right{s,0,0};
        wheelGuard(a,{s*1.102,-2.154,R},R,.663,s,f,lod,1.237,1.245);
        wheelGuard(front,{s*1.143,1.648,R},R,.67,s,f,lod,.795,1.173);
        auto p=V{s*.548,.829,1.159};
        V to{p.x*std::cos(steer)+p.y*std::sin(steer),p.y*std::cos(steer)-p.x*std::sin(steer)+.12,p.z};
        cylinder(a,{s*.665,-.63,1.194},to,.083,f,lod);
        V root=base+right*.548,e=joint+right*.516,wrist=tip+right*.572;
        arm(front,root,e,.159,.127,.218,f.body,lod);
        arm(front,e,wrist,.152,.112,.166,f.body,lod);
        arm(front,root,root+V{0.,.262,-.899},.211,.28,.19,f.guard,lod);
        pin(front,root,.128,.378,f,lod);
        pin(front,wrist,.107,.251,f,lod);
        cylinder(front,{s*.671,.962,.931},e+right*.103-rise*.084,.113,f,lod);
        if(lod){
            V lamp{s*.844,1.367,1.884};
            front.box(lamp-V{.138,.124,.094},lamp+V{.138,.014,.097},f.frame);
            front.beam(lamp,V{s*.623,.822,1.332},.047,.046,f.guard,5);
            lamps(front,lamp+V{0,.025,0},{1,0,0},vertical,{0,1,0},.205,.124,lod);
            V foot{s*1.106,-.806,.262},top{s*.996,-.821,1.579};
            serviceLadder(a,foot,top,{0.,.259,0.},5,f,lod);
            rails(a,{s*.971,-1.229,1.671},{s*.971,-.267,1.671},.694,f.stripe,lod);
            lamps(a,{s*.914,-3.779,1.369},{1,0,0},vertical,{0,-1,0},.224,.162,lod,true);
            V steps[]={root+right*.121,e+right*.055+rise*.179,wrist+right*.053+rise*.133};
            hose(front,steps,.019,f.soot,lod);
        }
    }
    arm(front,lower,upper,.126,.102,.102,f.guard,lod);
    pin(front,link,.109,1.339,f,lod);
    pin(front,lower,.103,.478,f,lod);
    cylinder(front,{0.,.507,1.875},upper,.109,f,lod);
    arm(front,lower,curl,.088,.076,.08,f.steel,lod);
    pin(front,curl,.088,.473,f,lod);
    const double fill=m.load*keypose(m.phase,{.04,.18,.96,1.,1.,.38,.03,.04});
    bucket(front,tip,angle,2.91,1.65,1.04,stock==Timber?0.:fill,seed,f,lod,8);
    if(stock==Timber&&fill>.2){
        Shape loaded=at(front,tip,0.,angle);
        brownCargo(loaded,{0,-.08,-.31},1.14,.37,.43,seed,stock,f,lod);
    }
    return front.at(tip+V{0,.83,-.33});
}

inline V loadBed(Shape& a,V pivot,double angle,double w,double run,double h,double load,uint32_t seed,
                 Stock stock,const Finish& f,int lod,bool canopy){
    Shape b=at(a,pivot,0.,angle);
    auto edge=[&](double side,int index,double y){
        constexpr double widths[]={.77,.94,1.,1.03};
        constexpr double elev[]={0.,.27,.83,1.};
        return V{side*w*widths[index],y-elev[index]*.26,h*elev[index]};
    };
    b.face(edge(-1,0,0),edge(1,0,0),edge(1,0,run),edge(-1,0,run),f.steel,vertical);
    for(double side:{-1.,1.}){
        const V outward{side,0,0};
        for(int i=0;i<3;++i){
            const V v=edge(side,i,0),p=edge(side,i+1,0),
                    q=edge(side,i+1,run),s=edge(side,i,run);
            b.face(v,p,q,s,tone(f.body,.91+.06*i),outward);
            b.face(v-outward*.057,p-outward*.057,q-outward*.057,s-outward*.057,tone(f.steel,.81+.055*i),outward*(-1));
            if(lod)b.face(v-outward*.057,v,p,p-outward*.057,f.steel,{0,-1,0});
        }
        if(lod){
            b.beam(edge(side,3,0),edge(side,3,run),.045,.043,tone(f.steel,.89),6);
            for(int j=0;j<5;++j){
                const double y=run*(j+.34)/5.;
                const V p=edge(side,0,y)+outward*.065,
                        q=edge(side,2,y)+outward*.069;
                b.beam(p,q,.052,.059,f.guard,lod>1?6:4);
            }
        }
    }
    for(int i=0;i<3;++i)
        b.face(edge(-1,i,run),edge(1,i,run),edge(1,i+1,run),edge(-1,i+1,run),
               i==2?f.guard:f.body,{0,1,0});
    if(canopy)
        roundBox(b,{-w*.989,run-.073,h*.94},{w*.989,run+1.62,h*1.06},.11,f.body,lod);
    else {
        Shape gate=at(b,{0,-.23,h*.954},0.,std::min(.91,angle*1.43));
        gate.box({-w*.975,-.098,-h*.73},{w*.975,.04,0.},f.body);
        if(lod)for(double x:{-.72,.72}){
            const V p{x*w,-.113,-h*.58};
            gate.beam(p,p+vertical*(h*.55),.052,.048,f.guard,6);
        }
    }
    const V rails{w*.69,run*.37,-.17};
    for(double side:{-1.,1.}){
        const V p{side*rails.x,0.,rails.z},q{side*rails.x,run,rails.z};
        arm(b,p+vertical*.10,q+vertical*.10,.114,.116,.149,f.frame,lod);
    }
    if(load>.05)brownCargo(b,{0,run*.51,.10},w*.918,run*.413,h*.84*load,seed,stock,f,lod);
    return b.at({0,-.48,h*.13});
}

#include "QuarryTrucks.hpp"

inline void rollerShell(Shape& a,V centre,double width,double r,const Motion& m,const Finish& f,int lod){
    const auto left=centre+V{-width*.5,0,0},right=centre+V{width*.5,0,0};
    const int n=lod>1?32:lod?16:10;
    double turn=m.travel/r;
    Colour wornSteel=blend(f.steel,f.dust,.23+f.wear*.09);
    for(int j=0;j<n;++j){
        double u=j*2.*pi/n,t=(j+1)*2.*pi/n;
        V p{0,r*std::sin(u),r*std::cos(u)},q{0,r*std::sin(t),r*std::cos(t)};
        Colour c=tone(wornSteel,.944+.048*std::cos(6.*(u-turn)));
        a.face(left+p,right+p,right+q,left+q,c,p+q);
        a.tri(left+p,left+q,left,tone(wornSteel,.811),{-1,0,0});
        a.tri(right+p,right+q,right,tone(wornSteel,.811),{1,0,0});
        if(lod==2)for(double s:{-1.,1.}){
            V centre=s<0?left:right;
            V end=centre+V{s*.069,0.,0.};
            a.face(centre+p,centre+q,end+q*.956,end+p*.956,tone(wornSteel,1.044),p+q);
            a.face(end+p*.956,end+q*.956,end+q*.867,end+p*.867,tone(f.steel,.69),{s,0,0});
            a.face(end+p*.867,end+q*.867,centre+q*.81,centre+p*.81,f.frame,(p+q)*(-1.));
        }
    }
    for(double s:{-1.,1.}){
        V p=centre+V{s*width*.50,0,0};
        a.beam(p,p+V{s*.094,0,0},r*.549,r*.481,f.guard,lod?14:6,true);
        if(lod){
            a.beam(p+V{s*.087,0,0},p+V{s*.158,0,0},r*.365,r*.337,f.body,10,true);
            if(lod==2){
                for(int j=0;j<8;j++){
                    double t=turn+2.*pi*j/8.;
                    V bolt=p+V{s*.081,r*.411*std::cos(t),r*.411*std::sin(t)};
                    a.beam(bolt,bolt+V{s*.044,0.,0.},r*.034,r*.034,f.steel,5,true);
                }
            }
        }
    }
}
inline V compactor(Shape& a,Model model,uint32_t seed,Motion m,const Finish& f,int lod){
    bool twin=model==TandemRoller;
    double r=twin?.364:.769,w=twin?1.169:2.026,mid=twin?.816:1.463;
    Shape front=at(a,{},std::clamp(m.steering,-.40,.40));
    auto fork=[&](Shape& q,double s){
        V axle{0.,s*mid,r};
        rollerShell(q,axle,w,r,m,f,lod);
        V y{0.,s,0.},edge=axle+y*(r*1.146);
        double outer=w*.5+(twin?.121:.16),frame=r*(twin?.171:.127);
        for(double k:{-1.,1.}){
            V shift{k*outer,0.,0.};
            V u=axle+shift;
            V p=u-y*(.779*mid)+vertical*(r*.307);
            arm(q,p,u,frame,frame,frame*1.57,f.body,lod);
            arm(q,u,edge+shift,frame,frame,frame*1.16,f.body,lod);
            q.beam(u-shift*.131,u+shift*.073,r*.295,r*.222,f.body,lod?12:6,true);
            if(lod){
                V join=V{k*(outer-.077),s*(mid-.752*r),1.893*r};
                arm(q,p,join,frame*.866,frame*.97,frame,f.guard,lod);
                lamps(q,edge+shift*.771+y*frame,{1,0,0},vertical,y,.128,.064,lod,s<0);
                if(lod==2){
                    V lines[]={p+vertical*frame,p+vertical*.216*mid-y*.035,u+vertical*.233,u+V{k*.078,0.,.021}};
                    hose(q,lines,.019,f.soot,lod);
                }
            }
        }
        // Scraper blade and water bar follow the steering half.
        q.box(edge-V{outer,.057,frame*.631},edge+V{outer,.059,frame*.89},f.body);
        if(lod){
            edge=edge-y*.037;
            V dx{w*.498,0.,0.};
            q.beam(edge-dx+vertical*(r*.211),edge+dx+vertical*(r*.211),.029,.029,f.steel,6);
            V b=edge-vertical*(r*.239)+y*.007;
            q.face(edge-dx,edge+dx,b+dx,b-dx,tone(f.frame,.671),y);
        }
    };
    fork(front,1.);
    if(twin){
        fork(a,-1.);
        roundBox(a,{-.586,-1.123,.731},{.586,.273,.971},.111,f.body,lod);
        roundBox(front,{-.566,.295,.737},{.566,1.068,.953},.131,f.body,lod);
        roundBox(a,{-.474,-1.009,.916},{.474,-.445,1.307},.123,tone(f.body,.915),lod,false);
        V seat{0.,-.33,1.053};
        roundBox(a,{-.268,-.624,.921},{.268,-.122,1.092},.039,f.guard,lod);
        roundBox(a,seat+V{-.214,-.231,.014},seat+V{.214,.203,.112},.04,f.soot,lod);
        roundBox(a,seat+V{-.221,-.226,.084},seat+V{.221,-.125,.515},.042,f.rubber,lod);
        machineDriver(a,seat+V{0.,0.,.092},seed,m,lod);
        for(double k:{-1.,1.}){
            V start{k*.474,-.704,1.043},end{k*.429,-.617,2.543};
            a.beam(start,end,.052,.047,f.soot,lod?6:4);
            if(lod){
                rails(a,{k*.503,-.491,.96},{k*.503,.086,.96},.383,f.guard,lod);
                V lever{k*.301,-.194,.986};
                a.beam(lever,lever+V{0.,.106,.34},.019,.021,f.frame,5);
                V foot{k*.665,-.169,.264};
                serviceLadder(a,foot,foot+V{-k*.125,0.,.668},{0,.139,0},2,f,lod);
            }
        }
        a.beam({-.426,-.617,2.543},{.426,-.617,2.543},.051,.05,f.soot,lod?6:4,true);
        if(seed&1)roundBox(a,{-.58,-.762,2.503},{.58,.413,2.575},.097,blend(f.body,f.stripe,.443),lod);
        beacon(a,{-.384,-.643,2.568},m,lod);
        a.beam({0.,.269,.895},{0.,.19,1.392},.121,.064,f.frame,6,true);
        a.beam({0.,.19,1.392},{0.,.176,1.429},.154,.154,f.soot,12,true);
        a.beam({0.,-.109,.327},{0.,.11,.751},.198,.214,f.guard,6);
    }else{
        axle(a,-mid,.827,.726,.594,m,f,lod);
        roundBox(a,{-.691,-2.471,.671},{.691,.142,1.481},.14,f.body,lod);
        powerDeck(a,.873,-2.364,-.819,1.39,2.048,seed,f,lod);
        for(double k:{-1.,1.}){
            wheelGuard(a,{k*.827,-mid,.731},.726,.624,k,f,lod,1.074,1.29);
            V top{k*.891,-.364,1.367};
            serviceLadder(a,top+V{k*.138,0.,-.993},top,{0,.18,0},4,f,lod);
        }
        cabin(a,{{-.753,-1.019,1.286},{.753,.307,3.003},.105,false,OpenView},f,m,lod,seed);
        roundBox(a,{-.928,-.981,1.236},{.928,.283,1.483},.087,f.guard,lod);
        grille(a,{0.,-2.386,1.083},1.21,.358,f,lod);
        roundBox(front,{-.656,.055,.687},{.656,.784,1.176},.11,f.frame,lod);
    }
    return front.at({0,mid,0});
}

inline V motorGrader(Shape& a,uint32_t seed,Motion m,const Finish& f,int lod){
    const auto sway=.24*std::sin(m.phase*2.*pi)+m.steering*.35;
    Shape front=at(a,{0,.36,0.},sway);
    axle(a,-2.15,1.04,.625,.42,m,f,lod);
    axle(a,-3.59,1.04,.625,.42,m,f,lod);
    axle(front,3.56,1.08,.593,.35,m,f,lod,std::clamp(m.steering,-.44,.44),1);
    roundBox(a,{-.768,-4.104,.671},{.768,.283,1.482},.14,f.guard,lod);
    roundBox(a,{-.835,-1.56,1.352},{.853,.221,1.644},.098,f.body,lod);
    powerDeck(a,.863,-4.04,-1.546,1.312,2.328,seed,f,lod);
    roundBox(a,{-.986,-4.298,.831},{.986,-3.813,1.463},.113,f.body,lod);
    for(double s:{-1.,1.}){
        V c{s*.886,-2.851,.631};
        a.beam(c-V{0,.823,0},c+V{0,.827,0},.197,.191,f.frame,6);
        roundBox(a,{s*1.023-.261,-4.153,1.339},{s*1.023+.259,-1.678,1.436},.048,f.body,lod);
        rails(a,{s*.886,-3.971,1.448},{s*.886,-1.711,1.448},.38,tone(f.soot,.736),lod);
        lamps(a,{s*.688,-4.304,1.246},{1,0,0},vertical,{0,-1,0},.238,.111,lod,true);
    }
    cabin(a,{{-.63,-1.54,1.58},{.76,.09,3.39},.23,true,LoaderCab},f,m,lod,seed);
    const V a0{0,-.367,1.473},elbow{0,1.387,1.982},nose{0,3.572,1.403};
    a.beam({0,.356,.832},{0,.356,1.692},.274,.226,f.frame,8,true);
    arm(front,nose,{0.,3.567,.594},.167,.288,.165,f.body,lod);
    pin(front,{0,3.566,.699},.169,1.651,f,lod);
    roundBox(front,{-.309,3.51,.746},{.306,4.011,1.509},.061,f.body,lod);
    if(lod){
        front.beam({-.711,3.605,1.271},{.711,3.605,1.271},.051,.051,f.guard,5);
        for(double s:{-1.,1.}){
            V here{s*.675,3.605,1.271};
            front.box(here-V{.138,.076,.081},here+V{.138,.057,.084},f.frame);
            lamps(front,here+V{0,.068,0},{1,0,0},vertical,{0,1,0},.184,.121,lod);
            cylinder(front,{s*.15,3.351,.871},{s*.906,3.332,.701},.056,f,lod);
        }
    }
    arm(front,a0,elbow,.277,.222,.145,f.body,lod);
    arm(front,elbow,nose,.222,.145,.132,f.body,lod);
    const double yaw=.46+std::sin(m.phase*2.*pi)*.25;
    const double drop=.162+.314*keypose(m.phase,{.18,.25,.59,.84,1.,.77,.7,.40});
    const V plateAt{0,1.23,drop};
    Shape blade=at(front,plateAt,yaw,.03,.059*std::sin(4.*pi*m.phase));
    const int n=lod?7:4;
    for(int j=0;j<n;++j){
        auto p=[&](double x,double k,double skin){
            return V{x,.43*std::cos(k*pi/n)+skin,.66*k/n};
        };
        const auto l=p(-2.104,j,.0),r=p(2.104,j,.0),u=p(2.104,j+1,.0),v=p(-2.104,j+1,.0);
        blade.face(l,r,u,v,blend(f.steel,f.dust,.41+j*.032),{0,1,0});
        blade.face(p(-2.104,j,-.083),p(2.104,j,-.083),p(2.104,j+1,-.083),p(-2.104,j+1,-.083),f.body,{0,-1,0});
    }
    blade.beam({-2.117,.434,.052},{2.117,.434,.052},.056,.042,f.steel,lod?8:6,true);
    blade.beam({0,.02,.46},{0,.02,.75},.52,.52,f.frame,lod?15:8,true);
    for(double sign:{-1.,1.}){
        arm(front,{sign*.35,3.07,1.27},plateAt+V{sign*.29,.047,.68},.091,.083,.088,f.guard,lod);
        const V rel=blade.at({sign*.50,.018,.54})-front.basis.o;
        const V local{rel.dot(front.basis.r)/front.basis.r.dot(front.basis.r),
                      rel.dot(front.basis.f)/front.basis.f.dot(front.basis.f),
                      rel.dot(front.basis.u)/front.basis.u.dot(front.basis.u)};
        V root{sign*.549,1.677,1.972};
        arm(front,elbow,root,.147,.111,.129,f.body,lod);
        pin(front,root,.111,.311,f,lod);
        cylinder(front,root,local,.101,f,lod);
        if(lod)for(double v:{-.862,-.354,.368,.878}){
            V p{sign*1.047+v,.442,.065};
            blade.beam(p,p+V{0.,.064,0},.027,.025,f.frame,4,true);
        }
    }
    return blade.at({0,.41,.058});
}
} // namespace activity::places::equipment
