#pragma once
#include "WaterCraftParts.hpp"

namespace activity::water::craft {

constexpr Station narrowBeam[]={{-.50,.301,.008},{-.461,.433,0},{-.348,.496,0},{.146,.496,.008},
    {.323,.460,.039},{.416,.368,.089},{.475,.204,.154},{.5,.021,.17}};
constexpr Station launchBeam[]={{-.50,.175,-.035},{-.463,.318,-.025},{-.357,.438,-.016},
    {-.159,.490,0},{.108,.48,.012},{.286,.375,.087},{.421,.225,.186},{.481,.098,.224},{.5,.013,.267}};

inline void canalTill(Vessel& m,double x,double deck,Wear wear,unsigned ordinal){
    double s=std::sin(.82*m.time+grain(m.key+91u)*tau);
    Axis pivot{x,0,deck+.809},grip=pivot+Axis{.785,.142*s,.117};
    if(m.close(405.)){
        m.spar({x-.044,0,deck-.179},pivot,.036,charred,5);
        m.spar(pivot,grip,.035,brass,7);
        m.spar(grip-Axis{.146,.026*s,.022},grip+Axis{.057,.01*s,.01},.038,cedar,8);
        m.orb({.482*m.length,0,deck-.115},{.127,.106,.209},rubber,8);
    }
    Axis feet{x+.467,.296,deck+.011};
    auto helmsman=standing(feet,-.225,wear);
    helmsman.rightGrip=grip;
    helmsman.leftGrip=helmsman.hip+Axis{.132,.153,.035};
    helmsman.lean=.108;
    helmsman.lateral=.038*s;
    figure(m,helmsman,ordinal);
}

inline void canalCarrier(Vessel& m){
    double L=m.length,B=m.beam,D=.468;
    Vec3 paint=blend(m.colour,navy,.51f);
    shell(m,narrowBeam,{L,B,0,D,.359,paint,blend(signalRed,mahogany,.36f),cedar,mahogany,.91,true,false});
    double a=-.352*L,b=-.188*L,w=.423*B,roof=1.616;
    m.box(a,b,w,D+.012,roof-.074,paint,paint,0,.035);
    m.box(a-.035,b+.041,w+.032,roof-.084,roof+.002,cream,blend(cream,paint,.35f),0,.045);
    Vec3 cabinDoor=blend(paint,signalRed,.52f);
    for(double s:{-1.,1.}){
        double y=s*(w+.012);
        m.side(a+.09,b-.080,y,D+.153,D+.189,brass);
        m.side(a+.09,b-.080,y,roof-.201,roof-.177,cream);
        m.pane(a+.219,a+.650,y,D+.52,D+.999);
        m.side(b-.513,b-.115,y,D+.435,D+.976,cabinDoor);
        m.side(b-.519,b-.091,y,D+.411,D+.452,cream);
    }
    if(m.close(283.)){
        m.hatch((a+b)*.5,0,roof+.031,.186,.178,teak);
        m.coil({.39*L,0,D+.171},.157,rope);
        for(double side:{-1.,1.}){
            m.traveller(a+.149,b-.141,side*w*.816,roof+.094,.021,cream);
            m.spar({a+.04,side*.71,D+.214},{a+.04,side*.71,roof-.081},.022,brass);
            m.portlight({a+.929,side*(w+.005),D+.754},.123,side,brass);
        }
    }
    double start=-.172*L,last=.349*L,y=.427*B,top=D+.68;
    Vec3 cloth=blend(navy,black,.53f),lash=blend(cloth,rope,.46f);
    int spans=L>14.?7:6;
    bool uncovered=(m.key&31u)==6u;
    for(int j=0;j<spans;++j){
        double x=start+(last-start)*j/spans,end=start+(last-start)*(j+1)/spans;
        double z=top-.035*(j==0),next=top-.035*(j==spans-1);
        if(!uncovered||j<spans-2){
            for(double s:{-1.,1.}){
                Axis u{x,y*s,D+.030},v{end,y*s,D+.033};
                Axis p{x,0,z},q{end,0,next};
                Vec3 shade=blend(cloth,ivory,.057f+.018f*float(j&1));
                if(m.close(186.)){
                    Axis mid=(p+u)*.5+Axis{0.,0.,-.076},side=(q+v)*.5+Axis{0.,0.,-.076};
                    Axis ridge=(p+q)*.5-Axis{0,0,.034},low=(u+v)*.5,fall=(side+mid)*.5-Axis{0,0,.053};
                    m.quad(u,low,fall,mid,shade);
                    m.quad(low,v,side,fall,shade);
                    m.quad(p,mid,fall,ridge,shade);
                    m.quad(ridge,fall,side,q,shade);
                    m.spar(u,fall,.012,lash);
                    m.spar(fall,q,.012,lash);
                }else m.quad(u,v,q,p,shade);
                if(m.fine&&m.range<410.*m.farDetail){
                    m.spar(v,q,.021,lash,5);
                    m.spar({end+.01,s*y,D+.044},{end-.24,s*y,D-.042},.012,rope,4);
                }
            }
        }else if(m.fine&&m.range<420.*m.farDetail){
            for(double s:{-1.,1.})for(int k=0;k<3;++k){
                double xx=x+.18+double(k)*std::min(.385,(end-x)*.28);
                m.box(xx-.14,xx+.15,.16,D-.074,D+.10,teak,cedar,s*y*.49,.012);
            }
        }
    }
    for(double s:{-1.,1.}){
        m.box(.358*L,.415*L,.141*B,D-.021,D+.129,paint,cream,s*.155*B,.022);
        if(m.range<430.*m.farDetail)m.cleat(.423*L,s*.200*B,D+.101,.089);
    }
    tube(m,{a+.26,-.152,roof},{a+.26,-.152,roof+.377},.069,.096,charred,8);
    m.spar({a+.26,-.152,roof+.381},{a+.26,-.152,roof+.404},.108,steel,8);
    if(m.fine&&m.range<270.*m.farDetail){
        m.spar({b-.48,.078,roof+.029},{b-.96,.080,roof+.029},.045,cream,6);
        fenders(m,a-.16,.457*B,D+.093,.069);
    }
    m.box(-.459*L,-.353*L,.33*B,D-.081,D+.009,mahogany,nonslip,0,.053);
    canalTill(m,-.468*L,D,Wear::Work,1);
}

inline void awning(Vessel& m,double a,double b,double width,double deck,double roof,Vec3 cloth,int posts){
    for(double s:{-1.,1.}){
        Axis e{a,s*width,roof-.105},f{b,s*width,roof-.105};
        m.quad(e,f,{b,0,roof+.072},{a,0,roof+.072},cloth);
        m.side(a,b,s*width,roof-.152,roof-.101,blend(cloth,m.colour,.43f));
        for(int i=0;i<posts;++i){
            double t=(i+.10)/(posts-.75),x=a+(b-a)*t;
            if(i==0||i==posts-1||m.range<670.*m.farDetail)
                m.spar({x,s*width,deck+.052},{x,s*width,roof-.087},m.length>11.?.029:.022,cream,5);
        }
    }
    for(double x:{a,b})m.tri({x,-width,roof-.102},{x,width,roof-.102},{x,0,roof+.072},cloth);
}

inline void canalDayboat(Vessel& m){
    double L=m.length,B=m.beam,D=.442;
    Vec3 tint=blend(m.colour,ivory,.14f);
    shell(m,narrowBeam,{L,B,0,D,.27,tint,cream,cream,teak,.92,true,true});
    m.box(-.415*L,-.288*L,.372*B,.161,.277,cream,teak,0,.048);
    m.box(.329*L,.435*L,.327*B,.192,.391,cream,blend(cream,tint,.20f),0,.043);
    m.boards(-.266*L,.272*L,.277*B,.105,blend(teak,navy,.41f));
    m.coil({.362*L,-.054,.416},.181,rope);
    if(m.close(186.)){
        m.hatch(-.339*L,.112,.316,.17,.18);
        m.box(-.169*L,-.107*L,.088*B,.175,.381,mahogany,cream,-.221*B,.032);
    }
    if(m.key&32u){
        awning(m,-.234*L,.289*L,.383*B,D,1.745,blend(cream,tint,.47f),4);
    }else{
        double end=-.182*L;
        m.box(end,.043*L,.366*B,D-.041,1.073,tint,cream,0,.065);
        m.cabin(end,.047*L,.365*B,1.05,1.183,1.626,.141,cream,3);
        m.vent(.002*L,0,1.685,.081);
        m.hatch(end+.517,0,1.719,.223,.177,steel);
    }
    if(m.near(564.))for(double x:{-.158*L,.19*L,.304*L}){
        m.box(x-.106,x+.124,.357*B,.179,.247,mahogany,cream,0,.023);
    }
    if(m.near(373.)){
        fenders(m,-.226*L,.475*B,D,.075);
        fenders(m,.206*L,.474*B,D,.071);
        m.cleat(.407*L,0,D+.091,.119);
        figure(m,sitting({.19*L,-.192*B,.311},.11,Wear::Day),4);
        figure(m,sitting({.19*L,.199*B,.311},-.19,Wear::FloatVest),7);
    }
    m.box(-.462*L,-.351*L,.336*B,D-.071,D+.01,mahogany,teak,0,.043);
    canalTill(m,-.473*L,D,Wear::Day,11);
}

inline void broadsCruiser(Vessel& m){
    constexpr Station form[]={{-.50,.28,0.},{-.46,.386,0.},{-.311,.476,-.028},{-.103,.496,-.035},
        {.15,.487,.014},{.35,.375,.18},{.459,.167,.252},{.50,.03,.284}};
    double L=m.length,B=m.beam,D=.541,A=-.354*L,Z=.276*L,wide=.423*B;
    Vec3 trim=blend(m.colour,ivory,.50f);
    shell(m,form,{L,B,0,D,.38,white,blend(m.colour,charred,.15f),ivory,ivory,.86,false,true});
    m.cabin(A,Z,wide,D+.021,D+.524,D+1.444,.231*B,trim,L>8.5?7:6);
    m.box(A+.149,.137*L,.349*B,D+1.404,D+1.556,trim,blend(ivory,steel,.27f),0,.106);
    m.box(-.171*L,.051*L,.251*B,D+1.552,D+1.602,zinc,glass,0,.041);
    m.vent(-.264*L,.081,D+1.571,.117);
    m.hatch(.335*L,0,D+.221,.292,.234);
    m.coil({-.40*L,.11*B,D+.269},.188,rope);
    m.transomLadder(-.50*L,-.132*B,D+.053);
    if(m.close(274.))for(double side:{-1.,1.})
        m.traveller(A+.283,.109*L,.239*B*side,D+1.659,.019,zinc);
    if(m.fine&&m.range<395.*m.farDetail){
        for(double y:{-wide,wide}){
            m.traveller(A+.311,Z-.397*B,y*.756,D+1.636,.022,cream);
            m.side(A+.36,Z-.385,y*.984,D+.241,D+.300,m.colour);
        }
        for(double k:{-1.,1.}){
            m.cleat(.383*L,k*.156*B,D+.301,.082);
            m.rail(.311*L,.409*L,k*.234*B,D+.183,.379);
        }
        fenders(m,A+.38,.476*B,D,.096);
        fenders(m,Z-.49,.457*B,D,.077);
        m.box(-.446*L,A-.035,.268*B,D+.047,D+.244,cream,teak,0,.027);
    }
    pairLights(m,Z-.32*B,.405*B,D+.62,.061);
    if(m.key&32u)figure(m,standing({-.41*L,-.126*B,D+.256},.15,Wear::Day),14);
}

inline void slipperLaunch(Vessel& m){
    constexpr Station slipper[]={{-.50,.023,-.143},{-.469,.24,-.112},{-.35,.405,-.050},
        {-.107,.49,-.019},{.136,.472,-.001},{.32,.344,.062},{.447,.161,.181},{.50,.019,.213}};
    double L=m.length,B=m.beam,D=.496;
    Vec3 reserve=blend(m.colour,mahogany,.69f);
    shell(m,slipper,{L,B,0,D,.24,mahogany,cream,reserve,cedar,.84,true,true});
    sheerBead(m,slipper,L,B,D,0,.027,cedar);
    m.box(.217*L,.418*L,.255*B,D-.035,D+.101,mahogany,blend(cedar,brass,.22f),0,.089);
    m.box(-.404*L,-.25*L,.303*B,D-.096,D+.012,mahogany,cedar,0,.085);
    m.boards(.228*L,.391*L,.205*B,D+.105,mahogany);
    m.boards(-.393*L,-.267*L,.248*B,D+.016,mahogany);
    m.boards(-.261*L,.104*L,.304*B,D*.22+.008,mahogany);
    m.coil({.331*L,.071,D+.132},.141,rope);
    for(double s:{-1.,1.})m.cleat(-.321*L,s*.302*B,D+.023,.068);
    double x=.153*L,w=.322*B;
    for(double pos:{-.177*L,x-.847})bench(m,pos,0,.688*B,.366,cream);
    m.box(x-.039,x+.051,w,.381,D+.253,mahogany,blend(mahogany,teak,.34f),0,.024);
    if(m.fine&&m.range<940.*m.farDetail){
        double hi=D+.558,lo=D+.222;
        for(double s:{-1.,1.}){
            Axis a{x-.041,s*w,lo},b{x-.025,0,lo},c{x-.137,0,hi},d{x-.147,s*w*.87,hi-.047};
            m.material(a,b,c,d,blend(glass,steel,.43f),1.0546875f);
            m.spar(a,d,.016,brass,5);
            m.spar(d,c,.016,brass,5);
        }
        m.spar({x-.025,0,lo},{x-.137,0,hi},.018,brass,5);
        m.cleat(.395*L,0,D+.195,.086);
        fenders(m,x-.72,.477*B,D+.016,.071);
    }
    auto helmsman=sitting({x-.817,-.155*B,.455},.02,Wear::Day);
    wheel(m,helmsman,{x-.293,-.155*B,D+.202},.182,.277);
    figure(m,helmsman,2);
    if(m.key&8u)figure(m,sitting({-.177*L,.152*B,.452},.16,Wear::Day),11);
}

inline void riverTrip(Vessel& m){
    double L=m.length,B=m.beam,D=.570;
    Vec3 livery=blend(m.colour,navy,.09f),roof=blend(cream,livery,.18f);
    shell(m,launchBeam,{L,B,0,D,.356,livery,ivory,teak,blend(teak,ivory,.24f),.86,true,true});
    m.box(.275*L,.389*L,.233*B,D-.042,D+.122,teak,cedar,0,.092);
    m.box(.152*L,.285*L,.313*B,.353,D+.334,cream,ivory,0,.052);
    m.cabin(.153*L,.285*L,.311*B,D+.311,D+.554,D+1.043,.147,cream,2);
    awning(m,-.391*L,.154*L,.428*B,D,D+1.867,roof,5);
    for(unsigned row=0;row<4;++row){
        const double station[]={-.317,-.19,-.061,.082};
        double x=station[row]*L;
        m.box(x-.123,x+.169,.338*B,D-.013,D+.287,mahogany,blend(teak,cream,.43f),0,.024);
        if(m.near(337.)){
            if(row!=1)figure(m,sitting({x,.183*B,D+.373},row==0?.079:.39),30u+row);
            if((m.key&64u)&&row%2==1)figure(m,sitting({x+.006,-.179*B,D+.372},row==1?-.39:.057),42u+row);
        }
    }
    m.box(-.434*L,-.376*L,.279*B,.282,D+.302,livery,cream,0,.057);
    for(double s:{-1.,1.}){
        m.rail(-.371*L,.151*L,s*.438*B,D,.364);
        m.spar({-.354*L,s*.438*B,D+.165},{-.354*L,s*.44*B,D+.661},.021,steel);
        m.hoop({-.354*L,s*.443*B,D+.516},.149,orange);
        m.cleat(.386*L,s*.199*B,D+.113,.084);
    }
    pairLights(m,.206*L,.31*B,D+.612,.065);
    m.coil({-.413*L,0,D+.324},.197,rope);
    m.vent(.236*L,0,D+1.103,.107);
    fenders(m,-.309*L,.469*B,D,.084);
    fenders(m,.228*L,.439*B,D,.091);
}

} // namespace activity::water::craft
