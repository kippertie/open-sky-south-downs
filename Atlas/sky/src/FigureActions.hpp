#pragma once
#include "PlacesGeometry.hpp"
#include "FigureParts.hpp"

namespace activity::places {
enum Uniform:uint8_t {
    ClubKit, CricketWhite, CricketHelmet, CricketKeeper, RugbyHoops, BowlsKnit, TennisKit,
    Raincoat, HighlandDance, HeavyKilt, RaceVest, VillageApron, MorrisWhite, PipingUniform,
    LakelandBackhold, MatchOfficial, CasualLayer
};
enum Extra:uint8_t { Eyewear=1, SoftHat=2, ScoutPack=4, Collar=8, FixedSize=16 };
struct Kit {
    Colour top,trim,shorts,sock;
    bool longLeg=false,cap=false,pads=false,keeper=false;
    Uniform cut=ClubKit;
    uint8_t extras=0;
    float stature=1.f;
    float build=1.f;
};
inline constexpr Kit homeKits[]={
    {{191,57,46},{235,224,205},{60,64,66},{180,48,43}},
    {{49,91,150},{209,219,217},{37,46,68},{200,216,223}},
    {{194,148,42},{39,61,83},{51,60,69},{223,180,64}},
    {{57,114,83},{224,226,201},{48,62,53},{53,107,73}},
    {{122,55,78},{184,207,219},{65,53,68},{140,67,91}},
    {{192,105,40},{235,216,160},{61,61,62},{190,102,47}},
    {{128,56,124},{224,214,232},{52,55,60},{130,68,131}},
};
inline constexpr Kit awayKits[]={
    {{230,221,200},{49,75,109},{69,84,107},{209,207,201}},
    {{50,145,131},{207,222,209},{58,75,71},{49,131,117}},
    {{218,184,71},{47,71,113},{46,67,96},{212,181,75}},
    {{92,130,166},{61,65,96},{45,58,85},{95,133,167}},
    {{226,216,195},{148,66,60},{149,53,50},{230,221,204}},
};
inline constexpr Colour complexion[]={ {227,171,132},{208,151,112},{182,120,82},
    {145,92,64},{120,76,55},{197,139,100},{239,193,153} };
inline constexpr Colour hair[]={ {53,42,35},{74,56,38},{102,74,49},
    {45,41,40},{139,118,85},{85,63,52},{156,145,125} };
inline constexpr Colour leisureCoats[]={ {56,78,101},{160,77,72},{68,102,100},
    {159,142,117},{107,129,100},{42,56,69},{147,114,52},{91,81,99},
    {115,120,124},{136,80,93} };

enum Action { Stand, Walk, Jog, Sprint, Kick, Bowl, Bat, Catch, Clap, Umpire, Deliver, Serve, Swing, Sit, Tug, Fling, CaberLift, Carry, PointFlag, MorrisStep,
    Piping, Backhold, Sip, FoldArms, Scorecard, CabDrive };
struct Gesture {Action action=Stand;double u=0.,strength=1.;bool showBall=false;};
inline constexpr bool skirt(Uniform k){return k==HighlandDance||k==HeavyKilt||k==PipingUniform;}
inline constexpr bool layered(Uniform k){return k==Raincoat||k==PipingUniform||k==CasualLayer;}
inline double figureScale(const Kit& kit,uint32_t seed){
    return kit.stature*((kit.extras&FixedSize)?1.:.936+.132*unit(seed+79u));
}

// Dimensions are in metres at a reference height of 1.74 m. Stature,
// pelvis, ribcage, articulations and the extra cloth over them are separate.
struct Fit {
    double size,chest,depth,shoulder,seat,thigh,sleeve;
};
inline Fit fitFor(const Kit& kit,uint32_t seed){
    const double s=figureScale(kit,seed);
    const bool coat=layered(kit.cut)||kit.cut==MatchOfficial||kit.cut==VillageApron;
    const double bulk=kit.build-1.;
    const double frame=(unit(seed+198u)+unit(seed+285u)-1.);
    const double layers=coat?.010:kit.cut==RaceVest?-.004:0.;
    return {s,s*(.156+.074*bulk+.010*frame+layers*.64),
            s*(.104+.073*bulk+.016*(unit(seed+211u)-.43)+layers),
            s*(.159+.074*bulk+.012*frame),
            s*(.160+.044*bulk+.022*(unit(seed+49u)-.5)),
            s*(.079+.028*bulk+.008*(unit(seed+518u)-.51)),
            s*(.057+.041*bulk+.005*frame+layers)};
}
struct Limb {
    V chest{},hip{},face{},hands[2]{},ankles[2]{};
    V pelvis[2]{},knee[2]{},shoulder[2]{},elbow[2]{};
    double toe[2]{},bend=0.,twist=0.;
};
inline double sweep(Gesture g){
    return ease(g.u/.45)*(1.-ease((g.u-.49)/.51))*g.strength;
}
inline V batAxis(double stroke){
    // The face sweeps past the front pad and rolls towards cover.
    double angle=-1.273+1.985*stroke;
    return V{-.28+.62*stroke,std::cos(angle),std::sin(angle)}.unit();
}
inline V racketAxis(Gesture g){
    if(g.action==Swing)return V{.85-1.56*sweep(g),.45,.2+.43*sweep(g)}.unit();
    const double u=ease((g.u-.16)/.41),v=ease((g.u-.59)/.362);
    return V{.81-.78*u-.59*v,-.36+.66*u+.25*v,.28+.72*u-1.32*v}.unit();
}
inline constexpr double bowlRelease=.58, cricketRelease=(13.8-12.96)/1.36;
inline constexpr double batStrike=.10;
inline V racketCentre(const Limb& m,Gesture g,double size){
    return m.hands[1]+racketAxis(g)*(.446*size);
}
inline constexpr double caberRelease=.62, caberLength=4.63;
inline constexpr double ropeSide=.198, ropeHeight=.985;
inline constexpr double holdBehind=.316;
inline double caberLaunch(double u){return ease((u-.522)/.098);}
inline V caberAxis(double u){
    const double angle=-.168+.031*std::sin(4.*pi*u)+.353*caberLaunch(u);
    return {0.,std::sin(angle),std::cos(angle)};
}
inline V caberHeel(const Limb& o,double size){
    return (o.hands[0]+o.hands[1])*.5+vertical*(.023*size);
}
struct Toss {
    V heel,axis;
};
// Release with the narrow end still at the hands. The centre follows a
// parabola until the thick end strikes, then the pole turns about that end.
template<class Ground>
inline Toss caberFlight(double t,V heel,double size,Ground ground){
    const double run=caberLength*size,radius=.114*size;
    const double start=std::asin(caberAxis(caberRelease).y),strike=pi-.309;
    auto axis=[](double a){return V{0.,std::sin(a),std::cos(a)};};
    const double duration=1.066*std::sqrt(size);
    const V centre=heel+axis(start)*(.50*run);
    V tip=centre+V{0.,2.615*size,0.}+axis(strike)*(.50*run);
    tip.z=ground(tip)+radius;
    const V impact=tip-axis(strike)*(.50*run);
    if(t<duration){
        double u=std::clamp(t/duration,0.,1.);
        V q=centre+(impact-centre)*u+vertical*(.5*9.81*duration*duration*u*(1.-u));
        const V dir=axis(tween(u,start,strike));
        return {q-dir*(.50*run),dir};
    }
    // Match an inclined patch of turf across the full length.
    V rest=tip+V{0.,run,0.};
    double stop=1.5*pi;
    for(int i=0;i<3;i++){
        const double rise=ground(rest)+.061*size-tip.z;
        stop=1.5*pi-std::asin(std::clamp(rise/run,-.35,.35));
        rest=tip-axis(stop)*run;
    }
    double u=std::clamp((t-duration)/1.134,0.,1.);
    double angle=tween(u*(.71+u*.29),strike,stop);
    const V dir=axis(angle);
    return {tip-dir*run,dir};
}
inline V cricketBall(const Limb& o,double size){
    return o.hands[1]+(o.hands[1]-o.elbow[1]).unit()*(.038*size);
}
inline V greenBowl(const Limb& o,double size){
    V q=o.hands[1]+V{0.,.025,-.068}*size;
    q.z=std::max(q.z,.069*size);
    return q;
}
inline Limb pose(Gesture g,double t,uint32_t seed,double size){
    const double r=unit(seed+313u),a=2.*pi*unit(seed+515u);
    const bool walking=g.action==Walk,running=g.action==Sprint||g.action==Jog||g.action==Carry;
    const bool fast=g.action==Sprint;
    const double cadence=walking?1.78:fast?3.46:g.action==Carry?9.1/pi:2.72;
    const double rhythm=t*cadence*pi+a,swing=std::sin(rhythm);
    Limb o;
    const double idle=std::sin(t*1.15+a);
    o.hip={.012*idle,.016,.948+.004*r};
    o.bend=.033+.017*idle;
    const double stroke=sweep(g);
    for(int i=0;i<2;++i){
        const double side=i?1.:-1.;
        o.ankles[i]={side*(.089+.020*r),side*(.033+.051*unit(seed+375u)),.069};
        o.hands[i]={side*.214,.064+side*.033*idle,.788+.019*r+.012*idle};
    }
    if(walking||running){
        const double flight=std::abs(swing);
        o.hip={.015*std::cos(rhythm),0.,walking?.939-.047*flight:.881+(fast?.090:.057)*flight*flight};
        o.bend=walking?.059:fast?.241:.16;
        o.twist=-swing*(walking?.114:fast?.25:.188);
        for(int i=0;i<2;++i){
            const double side=i?1.:-1.,p=-side*swing,c=-side*std::cos(rhythm);
            // A fast step has a flight phase. Lift the trailing heel early,
            // return it under the pelvis then extend the knee for contact.
            double lift=walking?std::max(0.,(c-.12)/.88):std::max(0.,(c+.58)/1.58);
            double tuck=running?lift*std::max(0.,-p):0.;
            o.ankles[i]={side*(walking?.081:.056),p*(walking?.297:fast?.401:.322)-.224*tuck,
                .069+(walking?.073:fast?.249:.157)*lift+.226*tuck};
            o.toe[i]=lift*(walking?.34:.56)+1.05*tuck;
            if(walking)o.hands[i]={side*.213,.104-.245*p,.838-.078*p+.039*std::abs(p)};
            else o.hands[i]={side*(.186+.045*p),.242-.25*p,1.062-.229*p+.065*p*p};
        }
    }
    switch(g.action){
        case Kick:{
            const double take=ease(g.u/.29),through=ease((g.u-.26)/.36),settle=ease((g.u-.635)/.365);
            const double lift=take*(1.-settle);
            o.bend=.091+.068*stroke;o.twist=.31*take-.57*through+.26*settle;
            o.hip.x-=.082*lift;o.hip.z-=.039*stroke;
            o.ankles[0].y=.098;
            o.ankles[1]={.114,.02-.372*take+.914*through-.542*settle,
                .069+.211*take-.235*through+.21*through*through-.186*settle};
            o.toe[1]=lift*(.79-.81*through);
            o.hands[0]=o.hands[0]+V{-.396,-.222,.381}*lift;
            o.hands[1]=o.hands[1]+V{.213,.342,.344}*lift;
            break;
        }
        case Bowl:{
            double rise=ease(g.u/.21),deliver=ease((g.u-.29)/.53),finish=ease((g.u-.76)/.24);
            const double turn=pi*(.5+1.11*(g.u-cricketRelease)/.39);
            const double over=rise*(1.-finish);
            o.bend=.046+.228*deliver-.228*finish;
            o.twist=-.38*rise+.63*deliver-.25*finish;
            o.hip.y=.096*over;o.hip.z-=.076*over;
            o.ankles[0].y=.334*over;o.ankles[1].y=-.296*over;o.ankles[1].z+=.20*deliver*(1.-finish);
            V arc{.23+.064*std::cos(turn),.09-.614*std::cos(turn),1.342+.632*std::sin(turn)};
            o.hands[1]=o.hands[1]+(arc-o.hands[1])*over;
            double down=rise-deliver,high=std::sin(pi*down);
            o.hands[0]={-.204-.062*high,.105+.298*high+.164*down+.151*deliver*(1.-finish),
                        .801+1.112*down+.183*deliver*(1.-finish)};
            break;
        }
        case Bat:{
            o.hip.z-=.062+.021*stroke;
            o.bend=.185+.081*stroke;o.twist=.16-.46*stroke;
            o.ankles[0].y=.154+.136*stroke;o.ankles[1].y=-.13;
            o.hands[1]={.215-.297*stroke,.408+.076*stroke,.918+.465*stroke};
            o.hands[0]=o.hands[1]-batAxis(stroke)*.099;
            break;
        }
        case Catch:{
            o.hip.z-=.274-.105*stroke;o.bend=.518-.219*stroke;
            o.ankles[0].x=-.242;o.ankles[1].x=.25;
            o.hip.y=-.095;
            const double open=.085+.049*(1.-stroke);
            o.hands[0]={-open,.493,.755+.696*stroke};o.hands[1]={open,.494,.731+.696*stroke};
            break;
        }
        case Clap:{
            const double p=.5+.5*std::sin(t*18.);
            const double h=1.155+.261*stroke;
            o.hands[0]={-.158+p*.126,.327+p*.083,h};
            o.hands[1]={.158-p*.126,.352+p*.083,h+.018};
            break;
        }
        case Umpire:
            o.hands[1]={.287,.113,1.035+.926*stroke};
            break;
        case Deliver:{
            // A low hand at the instep, then a free follow-through. Lift
            // the rear heel as weight transfers over the planted front foot.
            double crouch=ease((g.u-.12)/.44)*(1.-ease((g.u-.63)/.37));
            double forward=ease((g.u-.33)/.25),finish=ease((g.u-.58)/.22),recover=ease((g.u-.8)/.2);
            o.hip.z-=.39*crouch;o.bend=.083+1.104*crouch;
            o.hip.y=.017+.044*crouch;o.twist=-.06-.266*crouch;
            o.ankles[0].y=.415*crouch;o.ankles[1].y=-.477*crouch;
            o.ankles[1].z+=.054*crouch;o.toe[1]=.523*crouch;
            o.hands[1]={.269,.219-.294*crouch+.646*forward+.186*finish-.832*recover,
                    .975-.413*crouch-.453*forward+.423*finish+.03*recover};
            o.hands[0]={-.209,.16+.20*crouch,.878-.372*crouch};
            break;
        }
        case Serve:{
            double reach=ease((g.u-.2)/.37),fall=ease((g.u-.593)/.407),toss=ease(g.u/.32);
            o.bend=-.128*stroke+.321*reach*(1.-fall);o.twist=.252*stroke-.491*reach*(1.-fall);
            o.hip.z-=.084*(toss-reach);
            o.hands[0]={-.182,.294-.236*reach,1.061+.837*toss-1.024*reach};
            o.hands[1]={.361-.126*reach-.39*fall,.141-.267*toss+.463*reach+.039*fall,
                        1.129+.271*toss+.579*reach-.908*fall};
            o.ankles[0].y=.159*stroke;
            break;
        }
        case Swing:
            o.twist=.276-.627*stroke;
            o.hands[1]={.408-.648*stroke,.366+.136*stroke,1.071+.379*stroke};
            o.hands[0]={-.301-.114*stroke,.227,1.094+.181*stroke};
            o.bend=.15*stroke;
            break;
        case Sit:
            o.hip={0.,-.062,.537};o.bend=-.061;
            o.ankles[0].y=.448;o.ankles[1].y=.385;
            o.hands[0]={-.15,.315,.698};o.hands[1]={.174,.243,.717};
            break;
        case Tug:{
            const double pull=.50+.5*std::cos(g.u*2.*pi);
            o.hip={-.018,-.035-.062*pull,.753+.052*(1.-pull)};
            o.bend=-.352-.117*pull;o.twist=.185;
            o.ankles[0]={-.147,.326,.069};o.ankles[1]={.145,-.137,.069};
            o.hands[0]={ropeSide,.089-.061*pull,ropeHeight};
            o.hands[1]={ropeSide,.269-.061*pull,ropeHeight};
            break;
        }
        case Fling:{
            const double stride=std::sin(g.u*2.*pi),bop=std::abs(stride);
            o.hip.z=.939+.052*bop;
            for(int i=0;i<2;i++){
                double d=i?1.:-1.,raise=std::max(0.,-d*stride);
                o.ankles[i]={d*(.088-.131*raise),.038-.172*raise,.069+.05*bop+.337*raise};
                o.toe[i]=1.134*raise;
                o.hands[i]={d*(.252+.133*bop),.128+.039*d*stride,1.832+.067*bop};
            }
            break;
        }
        case CaberLift:{
            double crouch=ease(g.u/.12)*(1.-ease((g.u-.14)/.133))+ease((g.u-.45)/.078)*(1.-caberLaunch(g.u));
            const double heave=caberLaunch(g.u);
            o.hip.z=.912-.204*crouch;o.bend=-.074+.169*crouch+.123*heave;
            double step=std::sin(t*5.6)*ease((g.u-.22)/.16)*(1.-ease((g.u-.49)/.124));
            for(int i=0;i<2;++i){
                double d=i?1.:-1.;
                o.hands[i]={.151+d*.044,.236+.099*heave-.062*crouch,.841-.305*crouch+.579*heave};
                o.ankles[i].y=d*(-.141+.154*step);o.ankles[i].z+=.089*std::max(0.,d*step);
            }
            double relax=ease((g.u-caberRelease)/.113);
            for(int i=0;i<2;++i){
                const double d=i?1.:-1.;
                const V target{d*.211,.101,.799};
                o.hands[i]=o.hands[i]+(target-o.hands[i])*relax;
            }
            break;
        }
        case Carry:
            o.twist*=.39;
            o.hands[0]={-.09,.337,1.159};
            o.hands[1]={.152,.33,1.095};
            break;
        case PointFlag:
            o.hands[0]={-.196,.228,1.068};
            o.hands[1]={.36+.172*stroke,.19,1.064+.626*stroke};
            break;
        case MorrisStep:{
            const double k=std::sin(4.*pi*g.u),q=std::cos(4.*pi*g.u),r=std::abs(k);
            o.hip.z=.917+.057*r;
            o.ankles[0].z+=.161*std::max(0.,k);o.ankles[1].z+=.161*std::max(0.,-k);
            o.ankles[0].y=.166*q;o.ankles[1].y=-.166*q;
            o.hands[0]={-.29-.163*r,.12+.19*q,1.34+.49*r};
            o.hands[1]={.31+.115*r,.12-.19*q,1.27+.54*r};
            break;
        }
        case Piping:{
            const double beat=.009*std::sin(t*6.);
            o.hands[0]={-.033,.247+beat,1.237};
            o.hands[1]={.041,.292+beat,1.091};
            o.ankles[0].y=.091;o.ankles[1].y=-.102;
            break;
        }
        case Backhold:{
            const double step=std::sin(g.u*2.*pi);
            o.hip={0.,-.046,.781-.043*step};o.bend=.569;
            o.ankles[0]={-.172,.122,.069};
            o.ankles[1]={.202,-.201,.069};
            // Left over the opponent's right, right under their left, hands
            // linked at the centre of their back. Both opponents use this pose.
            o.hands[0]={-.019,.587,1.082-.043*step};
            o.hands[1]={.019,.587,1.058-.043*step};
            break;
        }
        case Sip:
            o.hands[1]={.166-.176*stroke,.248-.082*stroke,1.10+.378*stroke};
            break;
        case FoldArms:
            o.hands[0]={.138,.195,1.103};
            o.hands[1]={-.143,.211,1.187};
            break;
        case Scorecard:
            o.hands[0]={-.109,.297,1.158};
            o.hands[1]={.072,.359,1.194+.019*std::sin(t*3.7)};
            o.bend=.173;
            break;
        case CabDrive:
            o.hip.z=.55;o.bend=.095;
            o.ankles[0].y=.44;o.ankles[1].y=.47;
            o.hands[0]={-.164,.468,.912+.031*std::sin(g.u*2.*pi)};
            o.hands[1]={.167,.485,.911-.033*std::sin(g.u*2.*pi)};
            break;
        default: break;
    }
    for(int i=0;i<2;++i)if(o.toe[i]>0.){
        double a=o.toe[i];
        o.ankles[i].z=std::max(o.ankles[i].z,std::max(.166*std::sin(a)+.061*std::cos(a),
                                                        .193*std::sin(a)+.048*std::cos(a)));
    }
    o.chest=o.hip+V{.004*idle,.482*std::sin(o.bend),.482*std::cos(o.bend)};
    const double neckAngle=.179+.69*o.bend;
    o.face=o.chest+V{g.action==Backhold?.093:0.,.197*std::sin(neckAngle),.197*std::cos(neckAngle)};
    if(g.action==Backhold)o.face.z-=.022;
    for(auto p:{&o.hip,&o.chest,&o.face,&o.ankles[0],&o.ankles[1],&o.hands[0],&o.hands[1]})*p=*p*size;
    return o;
}

// Two rigid segments in a chosen bending plane. The contact (ankle or
// closed palm) is settled before solving so it cannot stretch a limb.
inline V hinge(V start,V end,double upper,double lower,V guide){
    const auto delta=end-start;
    const double d=std::max(.001,delta.length());
    const V axis=delta*(1./d);
    V v=guide-axis*axis.dot(guide);
    if(v.dot(v)<1.e-7)v=axis.cross(std::abs(axis.z)>.6?V{0,1,0}:vertical);
    const double a=.5*(d+(upper*upper-lower*lower)/d);
    return start+axis*a+v.unit()*std::sqrt(std::max(0.,upper*upper-a*a));
}
inline V bodyPoint(V hip,V chest,double frac,double twist,double width,double depth){
    const double c=std::cos(frac*twist),s=std::sin(frac*twist);
    const V forward=V{1.,0.,0.}.cross(hip-chest).unit();
    return hip+(chest-hip)*frac+V{width*c-depth*s,0.,0.}+forward*(width*s+depth*c);
}
inline V elbowGuide(Action act,double side,V ray){
    switch(act){
        case FoldArms:return {side*.54,.056,-1.};
        case Backhold:return {side*1.38,.43,side>0.?-.635:.621};
        case Tug:return {side*.71,-.12,-1.};
        case Sit:case CabDrive:return {side*.25,-.48,-1.};
        case Piping:return side<0.?V{-.42,-.55,-1.}:V{.20,-.34,-1.};
        case Clap:case Carry:case Catch:case Scorecard:return {side*.344,-.16,-1.};
        case Sip:return {side*.135,.182,-1.};
        case Bowl:return side>0.?V{.86,-.09,-.45}:V{-.66,-.38,-1.};
        case CaberLift:return {side*.61,-.67,-.73};
        case MorrisStep:return {side*.07,-.33,-1.};
        case Serve:return side>0.?V{.7,-1.12,-1.23}:V{-.689,-.224,-1.};
        case Umpire:case Fling:
            return {side*.86,-.61,-.27};
        case Deliver:return {side*.44,-.89,-.13};
        case Sprint:case Jog:case Walk:return {side*.119,-.88,-.44};
        default:break;
    }
    return {side*(.151+.515*ease((ray.z+.041)/.282)),-.82,-.54};
}
inline void articulate(Limb& o,Gesture g,const Fit& fit){
    const double s=fit.size;
    const double femur=.434*s,shin=.436*s;
    // Keep feet fixed on the sampled terrain. Settle the pelvis when the
    // unloaded end of the stride or the downslope foot would overreach.
    double settle=0.;
    for(int i=0;i<2;++i){
        o.pelvis[i]=o.hip+V{i?fit.thigh:-fit.thigh,0.,-.019*s};
        const V d=o.pelvis[i]-o.ankles[i];
        const double reach=femur+shin-.0025*s;
        settle=std::min(settle,std::sqrt(std::max(0.,reach*reach-d.x*d.x-d.y*d.y))-d.z);
    }
    for(auto p:{&o.hip,&o.chest,&o.face,&o.pelvis[0],&o.pelvis[1]})p->z+=settle;
    for(int i=0;i<2;++i){
        const double side=i?1.:-1.;
        const bool outside=g.action==Fling&&o.ankles[i].z>.119*s;
        const double turn=outside?.84:g.action==Catch?.275:g.action==Backhold?.286:.062;
        o.knee[i]=hinge(o.pelvis[i],o.ankles[i],femur,shin,{side*turn,1.,.033});
        V& hand=o.hands[i];
        if(g.action!=Tug&&g.action!=Deliver)hand.z+=settle;
        // Raise and rotate the shoulder girdle for high reaches. A slight
        // forward roll allows two-handed gestures without widening the shirt.
        double raised=ease(((hand.z-o.chest.z)/s+.03)/.54);
        double cross=ease((-side*hand.x/s+.17)/.341);
        double protract=ease(((hand.y-o.chest.y)/s-.215)/.35);
        double shrug=.045*raised;
        const double in=1.-.126*cross-.06*raised;
        o.shoulder[i]=bodyPoint(o.hip,o.chest,.896+shrug/.482,o.twist,fit.shoulder*side*in,
                         (.007+.056*cross+.031*protract)*s);
        const double upper=.312*s,lower=.332*s;
        V ray=hand-o.shoulder[i];
        const double d=ray.length();
        double reach=std::clamp(d,.112*s,upper+lower-.002*s);
        if(d!=reach)hand=o.shoulder[i]+ray.unit()*reach;
        V hint=elbowGuide(g.action,side,ray*(1./s));
        o.elbow[i]=hinge(o.shoulder[i],hand,upper,lower,hint);
    }
}
inline Limb fittedPose(Gesture g,double t,uint32_t seed,const Fit& fit){
    auto o=pose(g,t,seed,fit.size);
    articulate(o,g,fit);
    return o;
}
} // namespace activity::places
