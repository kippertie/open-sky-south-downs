#pragma once
// Local coordinates in metres. A club member, the launch marshal and
// the wing runner share this skeleton, including the simplified models.
namespace launchview {
using namespace airside;
inline double ease(double start,double end,double v){
    double t=std::clamp((v-start)/(end-start),0.,1.);
    return t*t*(3.-2.*t);
}
inline double mix(double a,double b,double k){return a+(b-a)*k;}
inline V mix(V a,V b,double k){return a+(b-a)*k;}
inline V joint(V a,V b,double upper,double lower,V guide){
    V ab=b-a,axis=ab.unit();
    double d=std::max(.04,ab.length());
    double p=(upper*upper-lower*lower+d*d)*.5/d;
    V side=(guide-axis*axis.dot(guide)).unit();
    return a+axis*p+side*std::sqrt(std::max(.00025,upper*upper-p*p));
}
struct Limb {
    V root,joint,end;
    V along,palm;
    double toe=0.;
};
struct Pose {
    V hip,chest,neck,head;
    Limb leg[2],arm[2];   // left then right, in the wearer's frame
    double turn=0.,tilt=0.;
    bool radio=false;
    double transmitting=0.,curl=0.;
};
struct Clothes {
    int style;
    Paint fleece,jeans;
    bool fitted()const{return style%5==2;}
    bool zip()const{return style%3!=0||style==0;}
    // Ease over the upper arm in each of the six launch outfits.
    // Use this for the lower detail versions too. The portrait is
    // already dressed and the hands must keep their control contacts.
    double capRadius()const{
        if(style==2)return .048;
        if(style==7)return .071;
        if(style==0||style==16)return .060;
        if(style==5||style==11)return .058;
        if(style==4||style==6||style==8||style==15)return .067;
        return .066;
    }
};
inline Clothes clubKit(int id){
    constexpr Paint blue{50,69,92},navy{43,58,73},washed{82,101,112},
                    stone{157,144,119},forest{62,86,75},slate{62,69,77};
    // The women by the vehicle and near the office have separate face,
    // hair, clothing and pose sets. Neither appears in the queues.
    switch(id){
        case 0: return {0,{47,71,96},slate};             // wing runner
        case 2: return {2,{54,110,112},{27,51,74}};
        case 4: return {4,blue,stone};
        case 5: return {5,{154,160,152},slate};
        case 6: return {6,navy,washed};
        case 8: return {8,{99,115,133},navy};
        case 9: return {9,forest,washed};
        case 10:return {10,{97,106,111},stone};
        case 11:return {11,{147,74,54},stone};          // launch marshal
        case 12:return {14,navy,washed};
        case 13:return {7,{123,59,73},{31,50,69}};      // watching the launch
        case 15:return {15,{136,135,112},blue};
        case 16:return {16,blue,slate};
        default:return {3,{101,86,83},washed};
    }
}
// Sporadic calls, each with a smooth pick-up, a short hold and a slower
// return. Use absolute simulation time so pausing/scrubbing is repeatable.
inline double call(double time){
    double t=time-71.*std::floor(time/71.);
    auto talk=[&](double start,double seconds){
        double x=t-start;
        return ease(0.,.84,x)*(1.-ease(seconds,seconds+1.09,x));
    };
    return talk(1.47,3.75)+talk(18.89,2.48)+talk(28.85,3.18)+talk(57.13,4.92);
}
inline Frame transmitter(const Pose& p){
    double k=p.transmitting;
    // Pitch the entire handset towards the mouth. The thumb stays on
    // the key while the elbow comes forward underneath the wrist.
    V at=mix({.278,.258,1.159},{.089,.249,1.524},k)+V{.026,.053,0.}*(4*k*(1.-k));
    return Frame{at,mix(.25,-.20,k),mix(-.29,.46,k)};
}
inline void operate(Pose& p,double time){
    p.transmitting=call(time);
    double read=1.-ease(-.38,.41,sin(time*.58));
    p.turn=mix(-.14+.16*sin(.35*time),.258+.026*sin(time*1.91),p.transmitting);
    p.tilt=mix(-.035-.536*read,-.212+.019*cos(3.08*time),p.transmitting);
    Limb& a=p.arm[1];
    Frame radio=transmitter(p);
    a.end=radio.at(.044,-.043,-.055);
    a.joint=joint(a.root,a.end,.311,.271,{.31+.08*p.transmitting,.16,-1.});
    a.along=(radio.f*.7445+radio.u*.6676).unit();a.palm=radio.r*(-1.);
}
inline Pose waiting(int id,double left=0.,double right=0.){
    Pose p;
    bool marshal=id==11,woman=clubKit(id).fitted();
    bool folded=id==13||id==9;
    p.curl=folded?.36:id==2?.21:.12;
    double shift=marshal?.009:.038*std::sin(id*1.1);
    double lean=marshal?.053:.019+.022*std::cos(id*2.17);
    p.hip={shift,-.012,.939};
    p.chest={shift*.36,lean,1.465};
    p.neck=p.chest+V{0.,.009,.063};p.head=p.neck+V{0.,.031,.101};
    p.turn=.193*std::sin(id*1.35);
    p.tilt=-.041+.063*std::cos(id*2.45);
    p.radio=marshal;
    for(int j=0;j<2;j++){
        const double k=j?1.:-1.;
        Limb& l=p.leg[j];
        l.root=p.hip+V{.086*k,0.,-.008};
        l.end={k*(.12+.027*std::cos(1.47*id)),k*(.09*std::sin(id*.77)),.088+(j?right:left)};
        l.joint=joint(l.root,l.end,.432,.421,{k*.19,1.,.02});
        Limb& a=p.arm[j];
        a.root=p.chest+V{k*(woman?.158:.173),-.002,-.044};
        a.end=a.root+V{k*.062,.086+.035*k,-.559};
        V elbowBias{k*.47,-1.,-.7};
        const bool hip=id==2||(id==4&&j==1)||(id==16&&j==0)||(id==8&&j==1);
        if(marshal&&j==0){ // resting flat on the launch log
            a.end={-.114,.226,1.128};
            elbowBias={-.32,-.22,-1.};
        }else if((id==10&&j==1)||(id==5&&j==0)||(id==15&&j==1)){
            // An open palm to the other person.
            a.end=a.root+V{-.081*k,.379,-.295};
            elbowBias={.17*k,-.16,-1.};
        }else if(hip){
            double forward=id==2?.110-.005*k:id==16?.119:.132;
            a.end=p.hip+V{k*.201,forward,.119+.018*k};
            elbowBias={k*.89,-.52,-.14};
        }else if(folded){
            // Rest the lower hand on the front of the opposite elbow.
            // The other arm crosses higher, leaving the thumb clear.
            a.end=p.chest+(j?V{-.056,.176,-.149}:V{.043,.320,-.299});
            elbowBias={.46*k,.86,-1.};
        }
        a.joint=joint(a.root,a.end,.312,.267,elbowBias);
        a.along=(a.end-a.joint).unit();a.palm={-k,-.21,.042};
        if(marshal&&j==0){a.along={.211,.978,-.067};a.palm={0.,.167,-1.};}
        else if(folded){
            a.along={-k,j?-.154:.124,j?.158:.014};a.palm={0.,-1.,.06};
        }else if(hip){
            a.along={-.624*k,.627,-.45};a.palm={-k,-.64,.02};
        }else if(a.end.y>.33){a.along={-.28*k,.96,.18};a.palm={-.21*k,-.07,1.};}
    }
    if(marshal)operate(p,0.);
    return p;
}

// A small breath and a transfer of weight. Both shoes remain planted.
// Only the three people already talking with an open hand gesture.
inline void atRest(Pose& p,int id,double phase){
    if(p.radio||p.hip.z>1.8)return;
    const double t=phase+.87*id;
    const double breath=std::sin(t*1.83),lean=std::sin(t*.63);
    V weight{.014*lean,.004*std::sin(.76*t),-.0016*lean*lean};
    V upper{.009*lean,.004*breath,.0035*breath};
    p.hip=p.hip+weight;p.chest=p.chest+upper;
    p.neck=p.neck+upper;p.head=p.head+upper;
    p.tilt+=.027*std::sin(1.14*t)+.015*breath;
    for(int i=0;i<2;i++){
        double k=i?1.:-1.;
        auto& leg=p.leg[i];
        leg.root=leg.root+weight;
        leg.joint=joint(leg.root,leg.end,.432,.421,{k*.19,1.,.02});
        auto& a=p.arm[i];
        V hint=a.joint-a.root;
        a.root=a.root+upper;
        a.end=a.end+((id==13||id==9)?upper:weight);
        if((i&&(id==10||id==15))||(!i&&id==5)){
            double gesture=ease(.42,.89,std::sin(t*.917));
            double lift=gesture*(.051+.024*std::sin(t*4.112));
            a.end=a.end+V{.046*k*gesture,.016*gesture,lift};
            a.along=a.along+V{.134*k*gesture,0.,1.95*lift};
        }
        a.joint=joint(a.root,a.end,.312,.267,hint);
    }
}

// Path users have a 54.2% support phase in Life. Use the same cadence
// close up, lowering the pelvis slightly at heel strike. The free hand
// still waves to a passing aircraft, independently of leg phase.
inline Pose walking(double phase,double attention,double chin,double yaw){
    Pose p;
    p.hip={-.019*std::sin(phase),0.,.882-.026*std::cos(2.*phase-.12)};
    p.chest=p.hip+V{.012*std::sin(phase),.041,.523};
    p.neck=p.chest+V{0.,.015,.065};
    p.head=p.neck+V{0.,.032,.101};
    p.turn=yaw;p.tilt=chin;
    for(int i=0;i<2;i++){
        const double k=i?1.:-1.;
        double step=phase/(2.*airside::pi)+.5*i;
        step-=std::floor(step);
        const double t=std::max(0.,(step-.542)/.458);
        double swing=t>0.?2.*t*t*(3.-2.*t)-1.:1.-2.*step/.542;
        double lift=4.*t*(1.-t);
        auto& leg=p.leg[i];
        leg.root=p.hip+V{k*.089,.019*swing,-.008};
        leg.toe=.46*lift*(1.-t);
        leg.end={k*.093,.389*swing,.088+.142*lift};
        leg.joint=joint(leg.root,leg.end,.434,.416,{k*.16,1.,.03});
        auto& arm=p.arm[i];double f=i?attention:0.;
        arm.root=p.chest+V{k*.17,-.029*swing,-.052};
        arm.end=arm.root+V{k*.062,.091-.266*swing,-.536+.052*swing*swing};
        arm.end=mix(arm.end,{.286+.074*std::sin(phase*1.25),.173,1.62},f)
                    +V{.132,.132,.0}*(4.*f*(1.-f));
        arm.joint=joint(arm.root,arm.end,.31,.263,{k*(.45+f),-.78,-.62});
        arm.along=mix((arm.end-arm.joint).unit(),{.243*std::sin(phase*1.25),.041,.952},f).unit();
        arm.palm=mix({-k,.24,0.},{-.23,1.,.05},f);
    }
    return p;
}
}
