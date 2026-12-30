#pragma once
#include "PlacesMachineParts.hpp"

namespace activity::places::equipment {

inline double keypose(double phase,const std::array<double,8>& values){
    const double p=cycle(phase,1.)*8.;
    const auto i=unsigned(p);
    return tween(ease(p-i),values[i],values[(i+1)&7u]);
}

inline void outriggers(Shape& a,double x,double y,double z,double radius,double extent,
                       double width,const Finish& f,int lod,bool down){
    for(double side:{-1.,1.}){
        const auto u=V{side*x,y,z};
        const auto v=u+V{side*extent,0.,0.};
        const auto foot=V{v.x,v.y,down?.13:z-.13};
        arm(a,u,v,width*.52,width*.45,radius*1.16,f.frame,lod);
        a.beam(v+vertical*.15,foot,radius,radius,f.steel,lod>1?8:5,true);
        a.beam(foot-vertical*.078,foot-vertical*.038,radius*2.3,radius*2.2,f.frame,8,true);
    }
}

inline void powerDeck(Shape& a,double half,double y0,double y1,double z0,double z1,
                      uint32_t key,const Finish& f,int lod){
    double h=z1-z0,length=y1-y0;
    bool nose=y1>1.;
    double q0=nose?.99:.862,q1=nose?.867:1.;
    Hood outline[]={{y0,half*q0,z0,z0+h*(nose?.95:.818)},
        {y0+.181*length,half,z0,z0+h*(nose?1.:.916)},{y0+.663*length,half,z0,z0+h*(nose?.941:1.)},
        {y0+.928*length,half*.983,z0,z0+h*(nose?.792:.993)},{y1,half*q1,z0,z0+h*(nose?.713:.947)}};
    bonnet(a,outline,f,lod,!nose);
    if(!lod)return;
    V side{1,0,0},along{0,1,0};
    bool small=h<.65;
    auto stack=V{half*.60,y0+length*(nose?.166:.587),z1-.079};
    if(h>.49)exhaust(a,stack,small?.39:.557,small?.037:.053,f,lod);
    if(lod==2){
        auto lid=V{-.357*half,y0+.486*length,z1-.022};
        auto mesh=V{.471*half,0.,0.};
        a.beam(lid,lid+vertical*.046,half*.207,half*.207,f.frame,12,true);
        for(int i=0;i<5;++i)plate(a,lid+vertical*.048+along*(half*.071*(i-2)),mesh*.232,along*.008,f.steel);
        for(double s:{-1.,1.}){
            V latch{(half+.018)*s,y0+.763*length,z0+.477*h};
            plate(a,latch,along*(.043*length),vertical*.042,f.soot);
            plate(a,latch+side*(s*.011),along*(.031*length),vertical*.015,f.steel);
            wearPanel(a,{s*half,y0+.451*length,z0+.089*h},along,vertical,side*s,f,key,lod,.79*length,.131*h);
        }
    }
}

inline void bucket(Shape& a,V pivot,double tilt,double width,double length,double depth,
                   double load,uint32_t seed,const Finish& f,int lod,int teeth=6){
    Shape b=at(a,pivot,0.,tilt);
    const V profile[]={{0,-length*.50,depth*.19},{0,-length*.59,-depth*.24},
                       {0,-length*.34,-depth*.57},{0,length*.19,-depth*.61},
                       {0,length*.62,-depth*.52},{0,length*.49,-depth*.23}};
    auto v=[&](int i,double side,bool skin){
        const double s=i<2?.85:i==2?.90:1.;
        return profile[i]+V{side*width*s*.5*(skin?.96:1.),0,skin?.041:0};
    };
    for(int i=0;i<4;++i){
        const auto p=v(i,-1.,false),q=v(i,1.,false),r=v(i+1,1.,false),s=v(i+1,-1.,false);
        b.face(p,q,r,s,blend(f.guard,f.steel,.30+i*.075),{-0.,i<2?-1.:0.,-.67});
        b.face(p+vertical*.059,q+vertical*.059,r+vertical*.059,s+vertical*.059,
               blend(f.steel,f.dust,.38+f.wear*.13),vertical);
    }
    for(double side:{-1.,1.}){
        const V out{side,0,0},cheek{side*width*.462,-length*.071,-depth*.29};
        for(int i=0;i<6;++i){
            auto p=v(i,side,false),q=v((i+1)%6,side,false);
            b.tri(p,q,cheek,blend(f.body,f.steel,.43+.061*(i%3)),out);
            b.tri(v(i,side,true),v((i+1)%6,side,true),cheek-out*.021+vertical*.049,
                  tone(f.steel,.78),out*(-1.));
            if(lod&&i<5)b.beam(p,q,.025,.025,tone(f.steel,.81),5);
        }
    }
    for(double s:{-.277,.277}){
        V seam{width*s,-length*.529,-depth*.139};
        V lip{width*s,-length*.124,-depth*.485};
        b.tri(seam,lip,{width*s,0.,0.},f.guard,{s,0,0});
        b.beam({width*s,0.,0.},seam,.059*depth,.046*depth,f.frame,lod?6:4);
    }
    pin(b,V{},std::min(.12,width*.20),width*.82,f,lod);
    if(lod){
        const V edge{0,length*.60,-depth*.49};
        b.beam(edge+V{-width*.50,0,0},edge+V{width*.50,0,0},.039,.039,f.steel,lod>1?8:5);
        for(int j=0;j<teeth;++j){
            const double x=width*((j+.5)/teeth-.5);
            V p{x,length*.61,-depth*.48};
            b.beam(p,p+V{0,.123+length*.045,-.043},.043,.025,f.steel,lod>1?6:4,true);
        }
        if(lod>1)for(double side:{-.29,.29})for(int i=0;i<3;++i)
            b.beam(v(i,side,false)+V{0.0,0,-.060},v(i+1,side,false)+V{0.0,0,-.055},.041,.036,
                   tone(f.steel,.89),5);
    }
    if(load>.045)
        loadRubble(b,{0,-length*.07,-depth*.327},width*.42,length*.448,depth*.56*load,f,seed,lod);
}

inline void peelGrab(Shape& a,V p,double spread,double load,double width,Stock stock,
                     const Finish& f,uint32_t seed,int lod){
    const V hub=p-vertical*(width*.30);
    a.beam(p,hub,.076,.133,f.steel,lod?10:6,true);
    a.beam(hub,hub-vertical*.145,width*.16,width*.10,f.body,lod?10:6,true);
    for(int j=0;j<5;++j){
        const auto u=j*2.*pi/5.;
        Shape jaw=at(a,hub,u);
        const V k0{0,.14,-.049},k1{0,width*(.35+.33*spread),-width*.31};
        const V k2{0,width*(.29+.50*spread),-width*.69},
                k3{0,width*(.055+.55*spread),-width*.80};
        arm(jaw,k0,k1,width*.105,width*.118,width*.082,f.body,lod);
        arm(jaw,k1,k2,width*.118,width*.095,width*.067,f.body,lod);
        arm(jaw,k2,k3,width*.093,width*.045,width*.045,f.steel,lod);
        cylinder(jaw,{0,.083,.052},k1+V{0,.022,.101},.053*width,f,lod);
        pin(jaw,k1,.086*width,width*.23,f,lod);
    }
    if(load>.13)loadRubble(a,hub+V{0,0,-width*.75},width*.32,width*.32,width*.348*load,f,seed,lod);
    if(stock==Scrap&&load>.40&&lod){
        constexpr Colour worn[]={{150,136,109},{123,129,122},{152,107,72},{105,106,95}};
        for(int i=0;i<4;++i){
            const auto key=seed+uint32_t(i)*2891u;
            const auto q=hub+V{width*(unit(key+521u)-.5)*.34,width*(unit(key)-.5)*.35,-width*.56};
            Shape metal=at(a,q,unit(key+691u)*2.*pi,.31+unit(key+115u)*.8);
            const double w=.137+unit(key+771u)*.14;
            metal.box({-w,-w*.79,-.042},{w,w*.77,.058},worn[key%std::size(worn)]);
        }
    }
}

struct DiggerSpec {
    double track,length,radius,deck,base,cab,boom,stick,bucket,height;
    bool wheels,shovel,grab;
};
#include "Excavation.hpp"
inline DiggerSpec diggerSpec(Model m){
    switch(m){
        case MiniExcavator:return {.528,1.594,.209,.591,.782,1.709,1.774,1.138,.491,.517,false,false,false};
        case LongReach:return {1.408,4.96,.483,1.23,1.78,1.93,6.32,4.588,1.01,.945,false,false,false};
        case LoadingShovel:return {1.75,5.92,.621,1.62,2.56,2.06,3.98,2.83,2.73,1.64,false,true,false};
        case WheeledExcavator:return {1.01,3.95,.626,1.51,1.83,1.86,3.59,2.53,1.13,.978,true,false,false};
        case ScrapHandler:return {1.18,4.03,.684,1.60,2.01,1.69,3.91,3.03,1.53,.93,true,false,true};
        default:return {1.19,4.45,.432,1.063,1.501,1.897,4.29,2.854,1.388,1.102,false,false,false};
    }
}
inline V excavator(Shape& a,Model model,uint32_t seed,Motion m,Stock stock,const Finish& f,int lod){
    const auto d=diggerSpec(model);
    const double roof=d.deck+d.cab+(d.grab?1.11:d.shovel?.71:0.);
    const bool mini=model==MiniExcavator;
    const double width=d.track+(mini?.188:d.wheels?.274:.339);
    if(d.wheels){
        roundBox(a,{-d.track*.77,-d.length*.51,d.radius*.94},{d.track*.77,d.length*.51,d.deck-.09},
                 .15,f.frame,lod);
        for(double y:{-1.,1.})for(double x:{-1.,1.}){
            Shape axle=at(a,{x*d.track,y*d.length*.35,d.radius+.009},y>0.?m.steering*.53:0.);
            double w=.459+d.grab*.11;
            tyres(axle,{},d.radius,w,m.travel/d.radius,f,lod,0,x);
            wheelGuard(axle,{},d.radius,w,x,f,lod,1.06,1.06);
            V mount{x*d.track,y*d.length*.35,d.radius};
            a.beam(mount,V{0.,mount.y,mount.z},.169,.149,f.frame,lod?7:4);
            if(lod)lamps(a,{x*d.track*.783,y*(.512*d.length),d.deck-.32},{1,0,0},vertical,{0,y,0},.157,.102,lod,y<0);
        }
        const bool spread=std::abs(m.travel)<.001;
        outriggers(a,d.track*.82,-d.length*.46,d.radius*.81,.104,spread?.64:.185,.196,f,lod,spread);
        if(d.grab)
            outriggers(a,d.track*.82,d.length*.46,d.radius*.81,.104,spread?.64:.185,.196,f,lod,spread);
        else
            roundBox(a,{-width,d.length*.48,spread?.14:.53},{width,d.length*.58,spread?.58:.95},.096,f.guard,lod);
    }else{
        const double tw=mini?.236:d.length*.13+.038;
        tracks(a,d.track,d.length,tw,d.radius,m.travel,f,lod,model==MiniExcavator?4:7);
        roundBox(a,{-d.track*.80,-d.length*.31,d.radius*.81},{d.track*.80,d.length*.32,d.deck-.14},
                 .10,f.frame,lod,false);
    }
    a.beam({0,0,d.deck-.21},{0,0,d.deck+.02},width*.62,width*.69,f.frame,lod>1?16:lod?12:8,true);
    const double swing=keypose(m.phase,{-.39,-.39,-.27,.12,.79,.88,.39,-.12})*(d.grab?1.24:1.);
    Shape top=at(a,{0,0,d.deck},swing);
    const double yRear=mini?-.987:-std::min(d.length*.641,d.shovel?2.91:2.792);
    const double cabWidth=mini?.714:std::clamp(width*.693,.996,1.292);
    roundBox(top,{-width*.903,yRear+.354*width,-.025},{width*.903,d.length*.282,mini?.161:.279},.123*width,f.guard,lod);
    turntable(top,d,width,yRear,mini,f,lod,seed);
    const double platform=d.grab?1.12:d.shovel?.74:mini?.09:.15;
    if(mini){
        // A folding dozer blade sits below the house on the compact machine.
        V blade{0,.911,.136+.024*std::sin(m.phase*2.*pi)};
        for(double s:{-1.,1.})arm(a,{s*.287,.31,.219},blade+V{s*.286,0,0},.039,.047,.036,f.guard,lod);
        a.box(blade-V{.643,.04,.122},blade+V{.643,.059,.125},f.body);
        a.box(blade-V{.647,.037,.129},blade+V{.647,.077,-.097},f.steel,false);
    }
    if(d.grab||d.shovel){
        roundBox(top,{-width*.89,-d.length*.10,.22},{-.16,d.length*.16,platform+.07},.12,f.guard,lod);
        if(lod){
            rails(top,{-width*.91,-d.length*.31,platform},{-width*.91,d.length*.18,platform},.66,f.stripe,lod);
            const V u{-width*.94-.03,d.length*.02,.17},v=u+V{-.07,0,platform+.25};
            top.beam(u,v,.03,.03,f.steel,5);
            top.beam(u+V{0,.32,0},v+V{0,.32,0},.03,.03,f.steel,5);
            for(int i=0;i<5;++i)top.beam(u+(v-u)*((i+.2)/5.),u+(v-u)*((i+.2)/5.)+V{0,.32,0},.022,.022,f.steel,5);
        }
    }
    if(mini&&seed%3u==2){
        const double x0=-width*.83,x1=x0+cabWidth,cx=(x0+x1)*.5;
        roundBox(top,{x0,-.27,.12},{x1,.49,.29},.061,f.body,lod);
        for(double x:{x0,x1}){
            top.beam({x,-.24,.28},{x,-.23,1.44},.034,.035,f.frame,lod?6:4,true);
            if(lod)top.beam({x,.47,.23},{x,.39,1.43},.030,.029,f.frame,5);
        }
        roundBox(top,{x0-.05,-.30,1.40},{x1+.05,.46,1.52},.088,f.body,lod,false);
        roundBox(top,{cx-.161,-.19,.40},{cx+.143,.049,.49},.03,f.rubber,lod,false);
        roundBox(top,{cx-.147,-.21,.49},{cx+.135,-.092,.72},.032,f.rubber,lod,false);
        machineDriver(top,{cx,-.103,.45},seed,m,lod);
        beacon(top,{x1-.09,-.17,1.52},m,lod);
    }else{
        cabin(top,{{-width*.887,-d.length*(mini?.184:.139),platform},
                   {-width*.887+cabWidth,mini?.595:d.length*.247,roof-d.deck},mini?.092:.207,false,Digging},
              f,m,lod,seed);
    }
    const V root{d.track*(mini?.511:.242),d.length*.129,d.base-d.deck};
    double reach=keypose(m.phase,{.942,.983,.751,.661,.75,.873,.828,.88});
    double height=keypose(m.phase,{.126,.004,.073,.661,.941,.876,.708,.374});
    double scope=model==LongReach?7.271:d.grab?4.304:d.wheels?4.27:mini?2.338:d.shovel?5.468:4.924;
    double target=d.grab?d.bucket*1.178+height*2.962:d.shovel?1.63+height*2.481:
        1.13*d.height+height*(model==LongReach?4.912:mini?1.213:2.671);
    // Keep the two arm lengths fixed, including at the bottom of the dig.
    // Choose the upper of the two possible elbows in the plane of the boom.
    V delta{0.,scope*reach,target-d.base};
    double r=std::clamp(delta.length(),std::abs(d.boom-d.stick)+.078,d.boom+d.stick-.016);
    V unit=delta.unit();
    double x=(r*r+d.boom*d.boom-d.stick*d.stick)/(2.*r);
    double z=std::sqrt(std::max(0.,d.boom*d.boom-x*x));
    V t=root+unit*r;
    const V e=root+unit*x+V{0.,-unit.z,unit.y}*z;
    const V bend=(e-root).unit();
    const V knee=root+(e-root)*.484+V{0,-bend.z,bend.y}*(.114*d.boom);
    const double scale=mini?.453:d.grab?.946:model==LongReach?1.086:std::clamp(d.boom/3.91,.67,1.38);
    const double half=scale*.193;
    pin(top,knee,scale*.131,half*2.042,f,lod);
    if(lod){
        V head{0,0,.14*scale};
        arm(top,root+V{0,-.053,-.159},root+V{0,-.213,-.159}*.841+head,.109*scale,.105*scale,.145*scale,f.guard,lod);
        a.beam({0.,0.,d.deck-.27},{0.,0.,d.deck-.14},width*.722,width*.706,tone(f.frame,.717),9,true);
    }
    arm(top,root,knee,half*.91,half*1.09,scale*.289,f.body,lod);
    arm(top,knee,e,half*1.09,half*.80,scale*.278,f.body,lod);
    arm(top,e,t,half*.74,half*.51,scale*.171,f.body,lod);
    pin(top,root,scale*.179,half*2.2,f,lod);
    pin(top,e,scale*.137,half*1.72,f,lod);
    for(double side:{-1.,1.}){
        const V from=root+V{half*side*.62,-scale*.49,-scale*.19},to=knee+V{half*side*1.04,scale*.28,-scale*.13};
        cylinder(top,from,to,scale*.093,f,lod);
        if(lod){
            const V flow[]={from+V{side*.085,-.21,.22},from+V{side*.14,-.15,.523},
                            knee+V{side*half,-.19,.24},e+V{side*half*.55,-.19,.167},
                            e+(t-e)*.57+V{side*half*.58,.16,.12}};
            hose(top,flow,scale*.026,f.soot,lod);
        }
    }
    cylinder(top,knee+V{0,.027,.20*scale},e+(t-e)*.33+vertical*(scale*.18),scale*.105,f,lod);
    cylinder(top,e+(t-e)*.31+V{half*.21,.18,.11},t+V{half*.22,.058,scale*.29},scale*.070,f,lod);
    const double load=m.load*keypose(m.phase,{.12,.12,.74,1.,1.,.25,.04,.12});
    const double scoop=keypose(m.phase,{.114,.036,-.54,-.61,-.513,.747,.692,.381});
    if(d.grab)peelGrab(top,t,1.-.90*keypose(m.phase,{.05,.14,.92,1.,1.,.08,.04,.06}),load,d.bucket,stock,f,seed,lod);
    else if(d.shovel)bucket(top,t,-.113-scoop*.53,d.bucket,2.839,d.height,load,seed,f,lod,8);
    else{
        dipperBucket(top,t,scoop,d.bucket,d.height,load,seed,f,lod);
        V b=t+V{0.,-.164*std::cos(scoop),-.164*std::sin(scoop)}*d.height;
        V knuckle=t+V{0.,-.237,.247}*d.height;
        arm(top,knuckle,b,half*.42,half*.29,scale*.073,f.guard,lod);
        arm(top,knuckle,t+(e-t)*.126,half*.51,half*.44,scale*.062,f.body,lod);
        if(lod)pin(top,knuckle,scale*.067,half*.994,f,lod);
    }
    return top.at(t+V{0,d.bucket*(d.grab?0.:d.shovel?.29:-.394),-d.height*.651});
}

inline V bullDozer(Shape& a,uint32_t seed,Motion m,const Finish& f,int lod){
    tracks(a,1.209,4.014,.743,.494,m.travel,f,lod,7);
    roundBox(a,{-.906,-2.03,.544},{.906,2.18,1.329},.143,f.body,lod);
    roundBox(a,{-1.106,-2.001,1.208},{1.106,1.79,1.496},.096,f.guard,lod);
    powerDeck(a,.74,-.17,2.31,1.39,2.34,seed,f,lod);
    cabin(a,{{-.81,-2.02,1.42},{.81,-.22,3.23},.084,false,LoaderCab},f,m,lod,seed);
    grille(a,{0.,2.339,1.72},1.014,.446,f,lod);
    const double lift=.107+.51*keypose(m.phase,{.02,.02,.19,.28,.62,.85,.34,.18});
    const V b{0,2.64,lift};
    const double sweep=.095*std::sin(m.phase*2.*pi);
    Shape plate=at(a,b,sweep);
    constexpr int slats=7;
    for(int j=0;j<slats;++j){
        auto mould=[&](int i,double side,double skin){
            const double u=double(i)/slats;
            return V{side*(1.754-.107*u),.37*std::cos(u*pi)+skin,u*1.32};
        };
        const auto l=mould(j,-1.,0.),r=mould(j,1.,0.),u=mould(j+1,1.,0.),v=mould(j+1,-1.,0.);
        plate.face(l,r,u,v,blend(f.guard,f.steel,.41+.17*std::cos(j*.38)),{0,1,0});
        plate.face(l-V{0,.085,0},r-V{0,.085,0},u-V{0,.085,0},v-V{0,.085,0},f.body,{0,-1,0});
        if (lod)for(double side:{-1.,1.}){
            auto y=mould(j,side,.081),z=mould(j+1,side,.081);
            plate.face(mould(j,side,-.098),y,z,mould(j+1,side,-.098),f.steel,{side,0,0});
        }
    }
    plate.beam({-1.759,.369,.016},{1.759,.369,.016},.059,.057,f.steel,8);
    for(double side:{-1.,1.}){
        const V root{side*1.641,-.891,.537};
        auto contact=[&](double x,double y,double z){
            return b+V{side*x*std::cos(sweep)+y*std::sin(sweep),
                         -side*x*std::sin(sweep)+y*std::cos(sweep),z};
        };
        auto join=contact(1.517,.126,.385);
        arm(a,root,join,.111,.124,.157,f.body,lod);
        pin(a,join,.104,.193,f,lod);
        V link=contact(1.35,-.231,.968);
        cylinder(a,root+V{0.,1.826,.105},link,.085,f,lod);
        V ram{side*.863,1.809,2.048};
        a.beam(ram,ram+V{-side*.368,-.386,-.159},.117,.122,f.body,6);
        a.beam(ram,ram-V{0.,.112,.621},.104,.131,f.guard,5);
        cylinder(a,ram,contact(.966,-.251,.766),.099,f,lod);
        pin(a,ram,.109,.291,f,lod);
        if(lod)for(int k=0;k<7;++k){
            V c{side*(.141+.241*k),.379,.081};
            plate.beam(c,c+V{0.,.014,0.},.024,.021,f.frame,5,true);
        }
        pin(a,root,.087,.41,f,lod);
        rails(a,{side*1.016,-1.93,1.49},{side*1.016,-.46,1.49},.64,f.stripe,lod);
    }
    serviceLadder(a,{1.308,-2.032,.306},{.993,-1.912,1.496},{.167,0,0},4,f,lod);
    const double rip=.14+.72*keypose(m.phase,{0.,.45,.84,.62,.2,.17,.07,0.});
    const V hinge{0,-2.24,rip+.61},hook{0,-2.81,rip+.19},tip{0,-2.76,rip-.075};
    for(double sign:{-1.,1.}){
        arm(a,{sign*.62,-1.85,1.21},hinge+V{sign*.39,0,0},.102,.109,.112,f.body,lod);
        cylinder(a,{sign*.63,-1.82,1.76},hinge+V{sign*.39,.018,.09},.087,f,lod);
    }
    pin(a,hinge,.101,.92,f,lod);
    arm(a,hinge,hook,.126,.107,.15,f.guard,lod);
    arm(a,hook,tip,.108,.056,.071,f.steel,lod);
    return a.at(b+V{0,.42,0});
}
} // namespace activity::places::equipment
