#pragma once
#include "WaterCraftParts.hpp"

namespace activity::water::craft {

struct Gaff {
    double mast,head,boom,peak,club,flap,camber;
    Vec3 cloth;
};

inline void standingRig(Vessel& m,Axis base,Axis top,Axis fore,double beam,double radius,bool spreaders){
    if(!m.fine||m.range>760.*m.farDetail)return;
    m.spar(fore,top,.012,rope,4);
    for(double s:{-1.,1.}){
        Axis chain{base.x-.043*m.length,s*beam,base.z-.019};
        if(spreaders){
            Axis spread=base+(top-base)*.545+Axis{0,s*beam*.50,0};
            m.spar(spread-Axis{0,s*beam*.50,0},spread,radius*.72,zinc,5);
            m.spar(chain,spread,.012,rope,4);
            m.spar(spread,top,.011,rope,4);
        }else m.spar(chain,top,.014,rope,4);
        m.spar(chain,chain+Axis{0,0,.136},.018,steel,4);
    }
}

inline void gaffMainsail(Vessel& m,const Gaff& plan,double deck,bool jib,bool topsail,bool sprit){
    double reach=m.length*(sprit?.414:.487),angle=plan.flap;
    Axis base{plan.mast,0,deck},top{plan.mast-.109,0,plan.head};
    double radius=m.length>10.?.076:m.length>7.?.055:.034;
    Axis tack{plan.mast,0,plan.boom},throat{plan.mast-.088,0,plan.peak};
    Axis clew{plan.mast-reach*std::cos(angle),reach*std::sin(angle),plan.boom+.051};
    double gaff=reach*(sprit?.955:.745);
    Axis peak{plan.mast-gaff*std::cos(angle*.91),gaff*std::sin(angle*.91),plan.peak+plan.club};
    m.spar(base,top,radius,cedar,m.length>8.?8:6);
    m.spar(tack,clew,radius*.73,cedar,5);
    m.spar(sprit?base+Axis{-.034,0,(plan.peak-deck)*.15}:throat,peak,radius*.69,cedar,5);
    canvasShape(m,tack,throat,peak,clew,plan.camber,plan.cloth,Cut::Gaff);
    if(topsail||sprit){
        Axis head=top+Axis{0,0,-.086};
        m.cloth(throat,head,peak,plan.camber*.63,blend(plan.cloth,cream,sprit?.073f:.205f),Cut::Topsail);
    }
    Axis bow{.464*m.length,0,deck+.261};
    if(jib){
        const double L=m.length;
        // Cutters set two tacks and two sheets. The forward jib flies to
        // leeward of the staysail instead of cutting back through the main.
        Axis outer=topsail?bow+Axis{.129*L,0,.221}:bow;
        Axis foot{plan.mast+(topsail?.112:sprit?.016:.004)*L,
                  clew.y*(topsail?1.061:.755)+.08*std::tanh(m.crosswind),
                  std::max(deck+.54,plan.boom-.157)};
        Axis high=top-Axis{0,0,.26};
        m.cloth(outer,high,foot,plan.camber*.56,blend(plan.cloth,canvas,.47f));
        if(m.close(440.)){
            m.spar(outer,high,.012,rope);
            m.spar(foot,{plan.mast-.081*L,clew.y*.71,deck+.228},.012,rope);
        }
        if(topsail){
            Axis stayFoot{plan.mast+.014*L,clew.y*.297,plan.boom-.22};
            Axis innerHead=throat+Axis{0,0,.123};
            m.cloth(bow,innerHead,stayFoot,plan.camber*.26,cream);
            m.spar(bow-Axis{.14*L,0,.206},outer,radius*.94,cedar,7);
            if(m.close(470.)){
                m.spar(outer,bow-Axis{.021*L,0,.358},.013,rope);
                m.spar(stayFoot,{plan.mast-.111*L,clew.y*.48,deck+.16},.013,rope);
            }
        }
    }
    standingRig(m,base,top,bow,.433*m.beam,radius,false);
    if(m.fine&&m.range<455.*m.farDetail){
        m.spar(top,peak,.015,rope,4);
        m.spar(clew,{-.32*m.length,clew.y*.21,deck+.10},.014,rope,4);
        m.spar({base.x,0,deck+.255},top+Axis{0,0,-.13},.011,cream,4);
    }
}

inline void gaffCraft(Vessel& m,Variant type){
    const bool ding=type==Variant::GaffDinghy;
    const bool broads=type==Variant::BroadsGaffYacht;
    const bool barge=type==Variant::SailingBarge;
    constexpr Station openBoat[]={{-.50,.242,.052},{-.464,.336,.024},{-.329,.453,0},
        {-.099,.493,.008},{.169,.411,.043},{.384,.223,.142},{.474,.103,.215},{.50,.014,.248}};
    constexpr Station fleetCutter[]={{-.5,.225,.105},{-.448,.340,.051},{-.313,.446,.015},{-.109,.495,.024},
        {.133,.483,.076},{.312,.371,.186},{.426,.202,.331},{.489,.075,.412},{.5,.009,.452}};
    constexpr Station flat[]={{-.5,.30,.06},{-.462,.441,.022},{-.309,.498,.002},
        {.13,.499,.008},{.327,.460,.057},{.462,.294,.183},{.50,.151,.249}};
    double L=m.length,B=m.beam,D=ding?.382:broads?.594:barge?1.052:.752;
    Vec3 hull=ding?blend(cedar,m.colour,.24f):broads?blend(black,mahogany,.18f):
              barge?blend(charred,m.colour,.24f):blend(m.colour,black,.31f);
    Shell shape{L,B,0,D,ding?.19:barge?.71:.46,hull,broads?blend(cream,ivory,.20f):ivory,
        ding?cedar:blend(teak,ivory,.55f),mahogany,barge?.96:.85,ding,true};
    if(ding){
        shell(m,openBoat,shape);
        sheerBead(m,openBoat,L,B,D-.051,0,.014,cedar);
        sheerBead(m,openBoat,L,B,D+.008,0,.017,cream);
        for(double i:{-.257,-.077,.168})m.box(i*L-.062,i*L+.063,.398*B,.226,.281,mahogany,cedar,0,.014);
    }else if(barge){
        shell(m,flat,shape);
        for(double j:{-.23,-.04,.16}){
            m.box((j-.087)*L,(j+.087)*L,.384*B,D+.041,D+.435,mahogany,blend(canvas,mahogany,.35f),0,.07);
            m.box((j-.068)*L,(j+.068)*L,.337*B,D+.398,D+.566,mahogany,canvas,0,.061);
        }
        if(m.close(417.))for(double x:{-.23,-.04,.16}){
            m.boards((x-.061)*L,(x+.061)*L,.312*B,D+.569,blend(canvas,mahogany,.46f));
            for(double s:{-1.,1.})m.spar({(x+s*.052)*L,-.35*B,D+.571},{(x+s*.052)*L,.35*B,D+.571},.023,rope,5);
        }
        double x=.081*L;
        for(double s:{-1.,1.}){
            double y=s*.485*B;
            m.quad({x-.088*L,y,D+.223},{x+.091*L,y,D+.258},{x+.179*L,y+s*.026,D-1.098},
                {x+.023*L,y+s*.082,D-1.527},mahogany);
            m.spar({x+.035*L,y,D+.338},{x+.033*L,y,D-1.12},.062,cedar,6);
        }
        m.box(-.438*L,-.296*L,.312*B,D+.068,D+.538,mahogany,cedar,0,.042);
    }else{
        shell(m,fleetCutter,shape);
        sheerBead(m,fleetCutter,L,B,D+.008,0,.032,cedar);
        double cabinA=broads?-.301*L:-.238*L,cabinB=broads?.340*L:.221*L;
        m.cabin(cabinA,cabinB,.343*B,D+.022,D+.372,D+(broads?.695:.803),.185*B,broads?cedar:ivory,broads?6:4);
        m.box(cabinA-.029,cabinB+.046,.353*B,D+(broads?.68:.794),D+(broads?.781:.91),
              blend(mahogany,hull,.14f),broads?cream:ivory,0,.071);
        if(m.close(455.)){
            m.hatch(cabinA+.39,0,D+(broads?.84:.954),.259,.232,teak);
            m.hatch(cabinB-.72,0,D+(broads?.84:.956),.241,.198,cedar);
            for(double side:{-1.,1.}){
                m.traveller(cabinA+.265,cabinB-.335,side*.237*B,D+(broads?.826:.946),.022,teak);
                m.cleat(.40*L,side*.131*B,D+.239,.089);
                m.cleat(-.424*L,side*.177*B,D+.093,.079);
                m.spar({-.401*L,side*.289*B,D+.069},{.227*L,side*.393*B,D+.102},.018,cedar);
            }
            m.vent(-.114*L,.11*B,D+(broads?.846:.956),.098);
            m.boards(-.389*L,-.305*L,.243*B,D+.243,mahogany);
        }
        m.box(-.411*L,(broads?-.302:-.252)*L,.307*B,D+.096,D+.239,mahogany,cedar,0,.048);
        if(!broads){
            for(double s:{-1.,1.})m.rail(.247*L,.420*L,s*.349*B,D+.107,.388);
        }
    }
    const double wind=std::tanh(m.crosswind*.149),gust=std::sin(1.28*m.time+grain(m.key+14u)*tau);
    double swing=wind*(barge?.57:.66)+gust*(.052+.077*m.luff);
    double boom=D+(ding?.570:barge?1.08:broads?1.41:1.22);
    double mast=ding?1.025*L:broads?.925*L:barge?.912*L:1.122*L;
    double peak=boom+(mast-boom)*(ding?.56:broads?.75:barge?.68:.59);
    Vec3 tint=broads?(m.key&8u?canvas:sailTan):barge?blend(sailTan,mahogany,.26f):
              ding?blend(canvas,sails[(m.key>>8)&7u],.36f):blend(sailTan,canvas,.37f);
    Gaff plan{L*(broads?.219:barge?.217:.091),mast,boom,peak,(mast-boom)*.293,
              swing,L*(.035*wind+.005*gust)*(1.-.54*m.luff),tint};
    gaffMainsail(m,plan,D,!ding||(m.key&64u),!ding&&!broads&&!barge,barge);
    if(barge){
        const double x=-.322*L,z=D+3.44;
        m.spar({x,0,D},{x,0,z},.068,cedar,6);
        Axis clew{x-.166*L,.821*std::sin(swing),D+.801};
        m.cloth({x,0,D+.724},{x,0,z-.13},clew,.26*wind,sailTan);
    }
    double seatX=(ding?-.257:barge?-.374:-.351)*L;
    Axis seat{seatX,.212*B,D+(ding?-.023:barge?.63:.327)};
    auto helm=sitting(seat,-.41,Wear::FloatVest);
    helm.lateral=wind*.114;
    // The tiller length and the sheet lead depend on the boat, the
    // grip distance depends on the sailor. Join at the extension joint.
    helm.leftGrip=seat+Axis{.328,-.069,.26};
    helm.rightGrip=seat+Axis{-.074,-.294,.267};
    figure(m,helm,8);
    if(!ding&&m.near(299.)&&(m.key&64u)){
        figure(m,sitting({(barge?-.382:-.351)*L,-.216*B,seat.z},.183,Wear::Day),12);
    }
    if(m.close(360.)){
        Axis post{-.489*L,0,D+.25},extension{seatX-.191,wind*.208,seat.z+.166};
        m.spar(post,{-.490*L,0,D-.311},.065,mahogany,6);
        m.spar(post,extension,.037,cedar,6);
        m.spar(extension,helm.rightGrip,.017,zinc,5);
        m.spar(helm.leftGrip,seat+Axis{.59,-.13,-.02},.012,cream);
        m.spar(helm.leftGrip,{seatX+.047,0,D+.214},.011,rope);
    }
}

inline void sailCat(Vessel& m,bool cabin){
    constexpr Station hull[]={{-.5,.201,.029},{-.452,.383,0},{-.337,.468,.006},{-.104,.49,.019},
        {.159,.439,.060},{.322,.313,.151},{.432,.183,.243},{.5,.018,.317}};
    double L=m.length,B=m.beam,D=cabin?.925:.363;
    double gap=cabin?.369*B:.418*B,width=cabin?.256*B:.16*B;
    Vec3 body=blend(m.colour,ivory,cabin?.69f:.50f);
    for(double s:{-1.,1.}){
        shell(m,hull,{L,width,s*gap,D,cabin?.479:.245,body,m.colour,cream,cream,.78,false,true});
        m.spar({-.464*L,gap*s,D+.164},{-.484*L,gap*s,D-(cabin?.781:.443)},
            cabin?.074:.039,navy,5);
        if(m.fine&&m.range<475.*m.farDetail){
            sheerBead(m,hull,L,width,D-.041,s*gap,cabin?.023:.013,m.colour);
            m.cleat(.397*L,s*gap,D+.254,.086);
        }
    }
    double panel=.324*B;
    if(cabin){
        m.box(-.372*L,.301*L,.368*B,D-.204,D+.078,cream,blend(teak,cream,.44f),0,.22);
        m.cabin(-.232*L,.217*L,.346*B,D+.186,D+.718,D+1.809,.297*B,ivory,7);
        m.box(-.272*L,.216*L,.363*B,D+1.78,D+1.868,ivory,white,0,.105);
        for(double s:{-1.,1.}){
            m.box(-.171*L,.031*L,.111*B,D+1.864,D+1.944,ivory,blend(glass,steel,.40f),s*.126*B,.075);
            m.traveller(-.216*L,.144*L,s*.319*B,D+1.946,.021,steel);
            m.hatch(.147*L,.183*B*s,D+1.906,.209,.251);
            m.transomLadder(-.50*L,s*gap,D+.039);
        }
        if(m.close(412.)){
            m.box(.266*L,.399*L,gap*.894,D+.141,D+.183,ivory,blend(cream,nonslip,.31f),0,.039);
            for(int j=-6;j<7;++j)
                m.spar({.268*L,gap*j*.133,D+.192},{.399*L,gap*j*.133,D+.192},.012,ivory);
        }
        for(double s:{-1.,1.}){
            m.rail(.215*L,.419*L,s*.365*B,D+.191,.603);
            m.rail(-.406*L,-.239*L,s*.382*B,D+.114,.571);
            m.hoop({-.273*L,s*.382*B,D+.774},.263,orange);
            m.box(-.383*L,-.326*L,.138*B,D+.068,D+.366,cream,teak,s*.155*B,.085);
        }
    }else{
        for(double x:{-.229*L,.163*L})m.spar({x,-gap,D+.119},{x,gap,D+.119},.056,zinc,7);
        m.box(-.211*L,.149*L,panel,D+.061,D+.093,blend(navy,black,.49f),charred,0,.052);
        if(m.fine&&m.range<273.*m.farDetail){
            for(int j=0;j<7;++j){
                double x=L*(-.190+j*.049);
                m.spar({x,-gap,D+.129},{x,panel-.011,D+.096},.011,zinc,4);
            }
        }
    }
    double x=cabin?.124*L:.137*L, mast=D+(cabin?1.16:1.39)*L;
    double boom=D+(cabin?2.339:.631),wind=std::tanh(m.crosswind*.113);
    double swing=wind*.52+(.050+.092*m.luff)*std::sin(m.time*1.85);
    Axis base{x,0,D+.094},top{x-.021*L,0,mast};
    Axis tack{x,0,boom},clew{x-.521*L*std::cos(swing),.521*L*std::sin(swing),boom+.176};
    m.spar(base,top,cabin?.096:.042,steel,7);
    m.spar(tack,clew,cabin?.073:.028,zinc,6);
    Vec3 mainsail=cabin?ivory:blend(sails[(m.key>>7)&7u],orange,.29f);
    const double camber=L*(.033*wind+.006*std::cos(m.time*1.42));
    Axis head=top-Axis{0,0,.143};
    m.cloth(tack,head,clew,camber,mainsail,Cut::Cat);
    Axis bridle{.395*L,0,D+.372};
    Axis high=top-Axis{0,0,L*(cabin?.182:.259)};
    Axis jibClew{.047*L,.823*clew.y,boom+.041};
    m.cloth(bridle,high,jibClew,camber*.75,blend(white,mainsail,.34f));
    if(m.close(341.))m.spar(jibClew,{-.152*L,clew.y*.504,D+.11},.011,rope);
    standingRig(m,base,top,bridle,gap*.92,cabin?.065:.032,cabin);
    if(m.fine&&m.range<350.*m.farDetail){
        m.spar({.404*L,-gap,D+.188},bridle,.016,cream,4);
        m.spar({.404*L,gap,D+.188},bridle,.016,cream,4);
        m.spar(clew,{-.231*L,.449*clew.y,D+.089},.018,rope,4);
    }
    double h=cabin?.402:.129;
    auto captain=sitting({(cabin?-.349:-.209)*L,gap*(cabin?.448:.71),D+h+(cabin?.067:.056)},.08,Wear::FloatVest);
    captain.lean=.14*wind;
    figure(m,captain,13);
    if(cabin||m.key&32u)figure(m,sitting({(cabin?-.349:-.155)*L,-gap*(cabin?.433:.61),D+h+(cabin?.067:.056)},-.22,Wear::FloatVest),17);
}

} // namespace activity::water::craft
