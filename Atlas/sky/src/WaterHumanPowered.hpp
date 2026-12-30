#pragma once
#include "WaterStrokes.hpp"

namespace activity::water::craft {

inline void spoon(Vessel& m,Axis root,Axis tip,Axis face,double broad,Vec3 colour,bool bladeStripe=true){
    Axis forward=(tip-root).unit(), side=forward.cross(face).unit()*broad;
    Axis skin=side.cross(forward).unit()*.009;
    const Axis a=root-side*.24,b=root+side*.24,c=tip+side*.81,d=tip-side*.81;
    if(!m.close(280.)){m.quad(a,b,c,d,colour);return;}
    const Axis mid=root+(tip-root)*.55;
    for(double i:{-1.,1.}){
        Axis n=skin*i;
        m.quad(a+n,b+n,mid+side+n,mid-side+n,colour);
        m.quad(mid-side+n,mid+side+n,c+n,d+n,bladeStripe?blend(colour,ivory,.26f):colour);
        m.tri(d+n,c+n,tip+forward*(broad*.29)+n,colour);
    }
}

inline void rowingOar(Vessel& m,const Stroke& a,bool race,Vec3 blade){
    Axis shaft=(a.tip-a.farGrip).unit();
    m.spar(a.farGrip,a.tip,.018,race?charred:cedar,race?6:5);
    if(m.close(239.)){
        m.spar(a.farGrip,a.farGrip+shaft*.124,.024,rubber,6);
        m.spar(a.collar-shaft*.074,a.collar+shaft*.082,.035,blend(orange,cream,.31f),7);
        m.orb(a.collar,{.045,.045,.041},cream,6);
    }
    // Turn the blade about its shaft during the recovery. No jump in the
    // pin, the grip or the submerged part of the stroke at the catch.
    Axis bladeFace=Axis{shaft.y,-shaft.x,0.}.unit();
    Axis lift=bladeFace.cross(shaft);
    Axis face=bladeFace*std::cos(a.twist*1.41)+lift*std::sin(a.twist*1.41);
    spoon(m,a.tip-shaft*(race?.415:.348),a.tip,face,race?.116:.104,blade);
}

inline void rowing(Vessel& m,bool race){
    constexpr Station skiff[]={{-.50,.12,.070},{-.461,.27,.036},{-.35,.423,-.016},
        {-.16,.485,-.037},{.10,.495,-.040},{.29,.40,.001},{.426,.212,.099},{.5,.023,.222}};
    constexpr Station shellLine[]={{-.50,.012,.034},{-.43,.174,.016},{-.293,.374,0.},
        {-.12,.483,0.},{.11,.49,-.005},{.31,.368,.006},{.45,.159,.027},{.50,.018,.047}};
    double L=m.length,B=m.beam;
    double deck=race?.166:.339;
    Vec3 body=race?blend(m.colour,white,.55f):blend(mahogany,m.colour,.26f);
    Vec3 blade=lifejackets[(m.key>>4)&3u];
    if(race){
        shell(m,shellLine,{L,B,0,deck,.105,body,navy,ivory,charred,.77,false,true});
        if(m.fine&&m.range<350.*m.farDetail){
            sheerBead(m,shellLine,L,B,deck+.006,0,.010,black);
            m.box(-.166*L,.17*L,.327*B,deck+.004,deck+.022,black,charred,0,.052);
            for(double k:{-1.,1.}){
                m.spar({-.18*L,k*.123*B,deck+.021},{.16*L,k*.123*B,deck+.021},.012,zinc,5);
            }
        }
    }else{
        shell(m,skiff,{L,B,0,deck,.24,body,blend(body,ivory,.48f),cedar,mahogany,.84,true,true});
        sheerBead(m,skiff,L,B,deck-.066,0,.020,mahogany);
        sheerBead(m,skiff,L,B,deck+.006,0,.020,cream);
        m.box(.235*L,.304*L,.336*B,.246,.300,mahogany,cedar,0,.013);
        m.box(-.27*L,-.19*L,.405*B,.205,.248,mahogany,cedar,0,.014);
        m.box(.065,.275,.425*B,.219,.282,mahogany,cedar,0,.013);
        m.boards(-.343*L,.283*L,.28*B,.081,blend(mahogany,black,.42f));
        m.coil({.256*L,0,.324},.14,rope);
        if(m.close(209.)){
            for(double s:{-1.,1.}){
                for(int i=0;i<6;++i){
                    double x=L*(-.268+i*.101);
                    m.spar({x,s*.304*B,.083},{x,s*.426*B,.286},.018,cedar,5);
                }
                m.spar({-.049,s*.431*B,.30},{-.049,s*.487*B,.396},.021,brass);
            }
        }
    }
    Variant model=race?Variant::SingleScull:Variant::RowingSkiff;
    double phase=strokePhase(model,m.key,m.time);
    auto left=scull(race,B,1.,phase),right=scull(race,B,-1.,phase);
    rowingOar(m,left,race,blade);rowingOar(m,right,race,blade);
    for(Axis pin:{left.collar,right.collar}){
        Axis mount=pin-Axis{0,0,race?.059:.092};
        if(race){
            m.spar({-.098*L,pin.y*.169,deck+.008},mount,.024,zinc,6);
            m.spar({.063*L,pin.y*.192,deck+.006},mount,.021,black,6);
        }
        if(m.close(379.))m.spar(mount,pin+Axis{0,0,.043},.022,zinc,6);
    }
    double drive=race?.424:.462;
    double t=M_PI*(phase<drive?phase/drive:1.+(phase-drive)/(1.-drive));
    double travel=(1.-std::cos(t))*.5;
    // Put the shoulders above the leading leg at the catch. The seat
    // returns only after the hands have begun to move away from the chest.
    double slide=travel+.045*std::sin(t)*std::sin(t);
    double x=left.collar.x+(race?.057+.472*slide:.213+.033*slide);
    Axis hip{x,0,race?deck+.103:.362};
    if(race&&m.close(392.))m.box(hip.x-.108,hip.x+.108,.111,deck+.022,deck+.079,charred,rubber,0,.02);
    Axis foot{left.collar.x-(race?.244:.204),0,race?deck+.037:.107};
    Figure athlete{hip,foot+Axis{0,-.074,0},foot+Axis{0,.074,0},right.nearGrip,left.nearGrip,M_PI,
                  race?.242-.37*travel:.154-.29*travel,race?Wear::Racing:Wear::FloatVest};
    athlete.active=true;
    figure(m,athlete,3);
    if(!race&&(m.key&4u))figure(m,sitting({-.236*L,0.,.317},0.,Wear::FloatVest),7);
}

inline void cockpitRim(Vessel& m,double x,double y,double a,double b,double z,Vec3 tint){
    if(m.range>730.*m.farDetail)return;
    constexpr int cuts=16;
    for(int j=0;j<cuts;++j){
        auto at=[&](int n,double k,double h){
            double q=tau*n/cuts;
            return Axis{x+a*k*std::cos(q),y+b*k*std::sin(q),z+h};
        };
        m.quad(at(j,1.,0.),at(j+1,1.,0.),at(j+1,.82,.038),at(j,.82,.038),tint);
        m.quad(at(j,.82,.038),at(j+1,.82,.038),at(j+1,.77,-.014),at(j,.77,-.014),rubber);
        m.tri({x,y,z-.012},at(j,.77,-.014),at(j+1,.77,-.014),charred);
    }
}

inline void kayakHatch(Vessel& m,double x,double z,double a,double width){
    if(m.range>425.*m.farDetail)return;
    double y=width*.55;
    m.orb({x,0,z+.002},{a,y,.032},navy,9);
    m.orb({x,0,z+.023},{a*.94,y*.89,.027},rubber,9);
    for(double i:{-1.,1.}){
        Axis u{x-a*1.1,i*width*.71,z+.066},v{x+a*1.1,-i*width*.71,z+.066};
        m.spar(u,v,.012,cream,4);
    }
}

inline void kayak(Vessel& m){
    constexpr Station form[]={{-.5,.031,.060},{-.448,.157,.026},{-.31,.325,.000},
        {-.13,.480,-.008},{.10,.490,-.006},{.29,.373,.023},{.437,.159,.089},{.5,.022,.13}};
    double L=m.length,B=m.beam,deck=.275;
    Vec3 hullPaint=blend(m.colour,orange,.52f);
    if(m.key&8u)hullPaint=blend(m.colour,cream,.44f);
    shell(m,form,{L,B,0.,deck,.132,hullPaint,blend(hullPaint,black,.45f),hullPaint,black,.83,false,true});
    sheerBead(m,form,L,B,deck-.029,0,.010,charred);
    cockpitRim(m,-.051*L,0,.367,.322*B,deck+.018,hullPaint);
    kayakHatch(m,-.252*L,deck+.018,.194,.52*B);
    kayakHatch(m,.226*L,deck+.018,.199,.58*B);
    double phase=strokePhase(Variant::TouringKayak,m.key,m.time);
    auto paddle=stroke(Variant::TouringKayak,L,B,1.,phase);
    Axis axis=(paddle.tip-paddle.otherTip).unit();
    m.spar(paddle.tip,paddle.otherTip,.018,charred,6);
    auto tint=blend(lifejackets[m.key%std::size(lifejackets)],white,.23f);
    spoon(m,paddle.tip-axis*.326,paddle.tip,{.93,.03,.34},.097,tint);
    spoon(m,paddle.otherTip+axis*.326,paddle.otherTip,{.67,.20,-.71},.097,tint);
    Axis hip{-.087*L,0,deck+.033};
    Figure pilot{hip,hip+Axis{.736,.064,-.052},hip+Axis{.736,-.066,-.052},paddle.nearGrip,paddle.farGrip,
                 .0,.119,Wear::FloatVest,paddle.twist,.028*std::sin(tau*phase),true,true};
    figure(m,pilot,4);
    if(!m.close(358.))return;
    for(double s:{-1.,1.}){
        m.orb({.433*L,s*.018*B,deck+.115},{.066,.032,.028},charred);
        m.spar({-.481*L,s*.042*B,deck+.033},{-.422*L,s*.122*B,deck+.052},.014,rubber);
    }
    m.orb({-.033*L,0,deck+.055},{.252,.306*B,.039},rubber,10);
    if(m.range<178.*m.farDetail){
        for(double s:{-1.,1.}){
            m.spar({-.414*L,s*.08*B,deck+.091},{-.18*L,s*.416*B,deck+.024},.011,rubber,4);
            m.spar({.391*L,s*.083*B,deck+.103},{.128*L,s*.438*B,deck+.026},.011,rubber,4);
        }
    }
}

inline void canoe(Vessel& m){
    constexpr Station shape[]={{-.5,.016,.265},{-.461,.185,.154},{-.335,.388,.047},{-.145,.483,.008},
        {.11,.493,.003},{.30,.39,.062},{.447,.193,.150},{.5,.014,.291}};
    double L=m.length,B=m.beam,deck=.362;
    Vec3 paint=blend(m.colour,mahogany,.29f);
    shell(m,shape,{L,B,0,deck,.207,paint,ivory,cedar,blend(cream,cedar,.49f),.80,true,true});
    sheerBead(m,shape,L,B,deck,0,.030,cedar);
    for(double spot:{-.267,.01,.233}){
        double x=spot*L,span=std::abs(spot)>.1?.365*B:.453*B;
        m.box(x-.058,x+.058,span,deck-.110,deck-.079,mahogany,cream,0,.018);
        if(m.fine&&m.range<315.*m.farDetail){
            for(int i=0;i<7;++i){
                double y=span*(-.77+i*.256);
                m.spar({x-.05,y,deck-.073},{x+.05,y,deck-.073},.009,rope,4);
            }
        }
    }
    if(m.close(211.)){
        for(double s:{-1.,1.}){
            m.quad({s*.378*L,-.213*B,deck+.094},{s*.378*L,.213*B,deck+.094},
                   {s*.494*L,.017*B,deck+.256},{s*.494*L,-.017*B,deck+.256},cedar);
            m.spar({s*.428*L,0,deck+.169},{s*.474*L,0,deck+.25},.024,rope);
        }
        m.boards(-.279*L,.288*L,.213*B,.091,cedar);
    }
    double p=strokePhase(Variant::OpenCanoe,m.key,m.time);
    for(int i=0;i<2;++i){
        double x=L*(i==0?-.257:.236),side=i==0?-1.:1.;
        double phase=p+(i?.057:0.);
        auto grip=stroke(Variant::OpenCanoe,L,B,side,phase);
        Axis shaft=(grip.farGrip-grip.tip).unit();
        m.spar(grip.farGrip,grip.tip,.018,cedar,6);
        spoon(m,grip.tip+shaft*.366,grip.tip,{.87,.26*side,.16},.109,cream);
        if(m.close(143.))m.spar(grip.farGrip-Axis{.049,0,0},grip.farGrip+Axis{.049,0,0},.019,mahogany);
        Axis hip{x,0,deck+.008};
        auto canoeist=sitting(hip,0.,Wear::FloatVest);
        canoeist.leftGrip=side>0.?grip.nearGrip:grip.farGrip;
        canoeist.rightGrip=side>0.?grip.farGrip:grip.nearGrip;
        canoeist.lean=.112+.095*std::cos(tau*phase);
        canoeist.twist=grip.twist;
        canoeist.lateral=side*.061;
        canoeist.active=true;
        figure(m,canoeist,7u+unsigned(i));
    }
    if(m.fine&&m.range<205.*m.farDetail){
        m.orb({.03*L,.06*B,deck-.139},{.239,.133,.135},blend(orange,teak,.4f),8);
        m.orb({-.084*L,-.10*B,deck-.138},{.142,.134,.129},navy,8);
    }
}

inline void punt(Vessel& m){
    constexpr Station form[]={{-.50,.28,.08},{-.449,.449,.038},{-.352,.492,0},{.227,.5,-.009},
        {.423,.439,.023},{.5,.295,.096}};
    double L=m.length,B=m.beam,D=.367;
    Vec3 tint=blend(m.colour,mahogany,.29f);
    shell(m,form,{L,B,0,D,.187,tint,cream,cedar,mahogany,.95,true,true});
    sheerBead(m,form,L,B,D,0,.021,cedar);
    m.box(-.467*L,-.287*L,.394*B,.213,D+.026,mahogany,cedar,0,.061);
    m.box(.337*L,.471*L,.336*B,.224,D+.057,mahogany,cedar,0,.053);
    for(double i:{-.156,.151}){
        double x=i*L;
        m.box(x-.09,x+.12,.353*B,.239,.279,mahogany,blend(m.colour,ivory,.38f),0,.041);
    }
    m.boards(-.286*L,.336*L,.303*B,.089,mahogany);
    m.boards(-.444*L,-.304*L,.309*B,D+.029,mahogany);
    m.coil({.384*L,.061,D+.074},.133,rope);
    if(m.close(218.))for(double s:{-1.,1.}){
        for(double x:{-.156*L,.151*L}){
            m.box(x-.093,x+.116,.333*B,.278,.309,canvas,blend(m.colour,white,.46f),0,.018);
            m.spar({x,s*.363*B,.113},{x,s*.458*B,D},.018,cedar,6);
        }
    }
    double phase=strokePhase(Variant::Punt,m.key,m.time),s=(m.key&4u)?-1.:1.;
    auto push=stroke(Variant::Punt,L,B,s,phase);
    Axis shaft=(push.otherTip-push.tip).unit();
    m.spar(push.tip,push.otherTip,.026,cedar,7);
    if(m.close(198.))m.spar(push.tip,push.tip+shaft*.231,.035,steel,6);
    auto pole=standing({-.376*L,s*.223*B,D+.028},s*.748,Wear::Day);
    pole.leftGrip=s>0.?push.nearGrip:push.farGrip;
    pole.rightGrip=s>0.?push.farGrip:push.nearGrip;
    pole.twist=push.twist;
    pole.leftFoot=pole.leftFoot+Axis{.145*s,0,0};
    pole.rightFoot=pole.rightFoot-Axis{.154*s,0,0};
    pole.lean=.136+.066*std::cos(tau*phase);
    pole.lateral=.076*s;
    pole.active=true;
    figure(m,pole,1);
    figure(m,sitting({.158*L,.08*B,.366},M_PI-.13),3);
    if(m.key&32u)figure(m,sitting({-.158*L,-.07*B,.362},.13),5);
}

} // namespace activity::water::craft
