#pragma once
#include "WaterModels.hpp"

namespace activity::water::craft {

// The pelvis follows the seat. Rotation around the spine is independent
// of leg direction. The driving hand always comes from the physical tool.
enum class Wear { Day, FloatVest, Work, Rescue, Racing };
struct Figure {
    Axis hip,leftFoot,rightFoot,leftGrip,rightGrip;
    double yaw=0.,lean=0.;
    Wear wear=Wear::Day;
    double twist=0.,lateral=0.;
    bool active=false,sprayDeck=false;
};
struct Body {
    Axis front,left,ahead,across,chest,neck,head;
    double height,width,arm,fore,thigh,shin;
    Axis shoulder(double side)const{return chest+across*(side*width)+ahead*.007;}
};
inline Body bodyLine(const Figure& p,uint32_t key){
    Axis f{std::cos(p.yaw),std::sin(p.yaw),0},l{-f.y,f.x,0},u{0,0,1};
    double a=p.yaw+p.twist;
    Axis look{std::cos(a),std::sin(a),0},port{-look.y,look.x,0};
    double fit=.965+.079*grain(key+17u);
    double build=.93+.124*grain(key+884u);
    Axis tilt=f*p.lean+l*p.lateral;
    Axis trunk=tilt+u*std::sqrt(std::max(.040,.448*.448*fit*fit-tilt.dot(tilt)));
    Axis chest=p.hip+trunk;
    Axis throat=chest+trunk*.179;
    Axis head=throat+u*(.144*fit)+look*.022;
    double width=.162*build+.005*(p.wear==Wear::Rescue);
    return {f,l,look,port,chest,throat,head,fit,width,.311*fit,.354*fit,.428*fit,.419*fit};
}
inline Axis bend(Axis start,Axis end,double a,double b,Axis away){
    Axis ray=end-start;
    double d=std::clamp(ray.length(),std::abs(a-b)+.0008,a+b-.0008);
    Axis unit=ray.unit();
    Axis edge=away-unit*away.dot(unit);
    if(edge.dot(edge)<1.e-6)edge=unit.cross(std::abs(unit.z)>.75?Axis{1,0,0}:Axis{0,0,1});
    double base=(a*a-b*b+d*d)/(2.*d);
    return start+unit*base+edge.unit()*std::sqrt(std::max(0.,a*a-base*base));
}
#ifdef OPEN_SKY_CREW_CHECK
void crewCheck(const Vessel&,const Figure&,const Body&,unsigned);
#endif
inline void face(Vessel& m,Axis head,Axis f,Axis left,uint32_t seed,Vec3 skin){
    if(!m.close(43.)){
        m.orb(head,{.094,.083,.113},skin,m.close(127.)?7:5);
        if(m.close(137.))m.orb(head+f*.091-Axis{0,0,.017},{.021,.018,.023},skin,4);
        return;
    }
    // The smaller fitted head retains the expression at these distances.
    // Colour the cropped faces and hands from the same palette.
    const auto& part=crewparts::far[seed%5u];
    for(unsigned i=0;i<part.count;++i){
        const auto& q=part.corners[part.index[i]];
        Axis p=head+(f*q.y-left*q.x+Axis{0,0,double(q.z)})*.0001;
        Axis n=m.normal(f*q.ny-left*q.nx+Axis{0,0,double(q.nz)});
        float variation=std::clamp(q.r/188.f,.45f,1.22f);
        Vec3 tint=blend(ridge::scaled(skin,variation),{float(q.r),float(q.g),float(q.b)},.34f);
        m.mesh.push_back(m.point(p,n,tint,1.02734375f));
    }
}
inline void crewTorso(Vessel& m,const Figure& pose,const Body& b,Vec3 vest,Vec3 legs,bool jacket){
    Axis u{0,0,1};
    Axis trunk=b.chest-pose.hip;
    const double width=b.width;
    struct Slice {double t,side,thick,tilt;float light;};
    const Slice rings[]={
        {-.12,width*.81,.087,.00,.69f},
        {.079,width*.938,.109,.12,.84f},
        {.34,width*(jacket?.85:.78),jacket?.116:.101,.38,.93f},
        {.778,width*1.004,jacket?.133:.117,.86,.988f},
        {.967,width*1.101,jacket?.118:.102,1.,1.f},
        {1.113,.074,.071,1.,1.f}};
    int around=m.close(85.)?10:6;
    auto at=[&](const Slice& r,double a){
        Axis axis=(b.front*(1.-r.tilt)+b.ahead*r.tilt).unit(),left{-axis.y,axis.x,0};
        double c=std::cos(a),s=std::sin(a);
        Axis p=pose.hip+trunk*r.t+axis*(r.thick*c)+left*(r.side*s);
        Axis n=m.normal(axis*(r.side*c)+left*(r.thick*s)+u*(r.t>1.?.27:r.t<0.?-.145:0.));
        return m.point(p,n,ridge::scaled(r.t<.06?legs:vest,r.light),1.03125f);
    };
    std::array<Vertex,10> prev;
    for(int i=0;i<6;++i){
        if(!m.close(79.)&&(i==1||i==3))continue;
        std::array<Vertex,10> row;
        for(int k=0;k<around;k++)row[k]=at(rings[i],k*2.*M_PI/around);
        if(i)for(int k=0;k<around;k++){
            int j=(k+1)%around;
            m.patch(prev[k],prev[j],row[j],row[k]);
        }
        for(int k=0;k<around;++k)prev[k]=row[k];
    }
    if(jacket&&m.close(99.)){
        auto seam=[&](double s,double t,double depth){return pose.hip+trunk*t+b.ahead*depth+b.across*s;};
        Vec3 tape=blend(vest,white,.69f);
        for(double s:{-1.,1.}){
            m.spar(seam(s*.072,.50,.112),seam(s*.065,.965,.114),.013,tape);
            m.spar(seam(s*.10,.776,.112),seam(s*.049,.772,.13),.015,ivory);
        }
        m.spar(seam(0,.30,.119),seam(0,.95,.133),.009,navy);
        m.spar(seam(-.115,.331,.102),seam(.115,.331,.102),.019,black);
    }
}
inline void figure(Vessel& m,const Figure& pose,unsigned ordinal){
    if(!m.crew||(!pose.active&&!m.near(690.)))return;
    uint32_t seed=m.key+58979u*ordinal+313u;
    Body b=bodyLine(pose,seed);
#ifdef OPEN_SKY_CREW_CHECK
    crewCheck(m,pose,b,ordinal);
#endif
    Axis up{0,0,1};
    Vec3 skin=faces[(seed>>6)&3u],legs=trousers[(seed>>15)&3u];
    constexpr Vec3 day[]={{124,127,135},{53,93,119},{165,66,50},{197,192,167},{61,102,89},{169,132,77}};
    Vec3 sleeve=day[(seed>>9)%std::size(day)],vest=sleeve;
    bool racing=pose.wear==Wear::Racing;
    bool jacket=pose.wear!=Wear::Day&&!racing;
    if(pose.wear==Wear::FloatVest)vest=lifejackets[(seed>>21)&3u];
    if(pose.wear==Wear::Work){sleeve=navy;vest=blend(orange,ivory,.14f);}
    if(pose.wear==Wear::Rescue){sleeve={223,162,52};vest={195,62,45};legs=navy;}
    if(racing){sleeve=skin;vest=day[(seed>>17)%std::size(day)];legs=navy;}
    if(!m.close(177.)){
        // A closed shoulder line and collar still read at a few pixels.
        // Open strips stop at the chest and can leave a detached head.
        Axis low=pose.hip-up*.052,tip=b.head-up*.038;
        Axis base[]={low+b.front*.097,low+b.left*.153,low-b.front*.094,low-b.left*.153};
        Axis high[]={b.chest+b.ahead*.114,b.shoulder(1.),b.chest-b.ahead*.111,b.shoulder(-1.)};
        for(int i=0;i<4;++i){
            int j=(i+1)%4;
            m.quad(base[i],base[j],high[j],high[i],vest);
            m.tri(high[i],high[j],tip,vest);
        }
        m.orb(b.head,{.103,.095,.128},racing?ivory:blend(skin,black,.21f),4);
        bool tiny=!m.near(548.);
        for(double s:{-1.,1.}){
            Axis hand=s>0.?pose.leftGrip:pose.rightGrip;
            Axis foot=(s>0.?pose.leftFoot:pose.rightFoot)+up*.048;
            if(!pose.sprayDeck){
                Axis thigh=pose.hip+b.left*(s*.085);
                if(racing||(!tiny&&thigh.z-foot.z<.56)){
                    Axis knee=bend(thigh,foot,b.thigh,b.shin,b.front+b.left*(s*.12));
                    m.taper(thigh,knee,.083,.059,legs,3);
                    m.taper(knee,foot,.063,.04,racing?skin:legs,3);
                }else m.taper(thigh,foot,.084,.044,legs,3);
            }
            if(!tiny||pose.active){
                // Keep the line from shoulder to handle even on the most
                // distant shell, where thin spars are normally culled.
                Axis arm=b.shoulder(s),edge=(hand-arm).cross(b.across).unit()*.058;
                if(tiny)m.quad(arm-edge,hand-edge*.55,hand+edge*.55,arm+edge,sleeve);
                else m.taper(arm,hand,.058,.034,sleeve,3);
            }
        }
        return;
    }
    crewTorso(m,pose,b,vest,legs,jacket);
    m.orb(pose.hip,{.11,.141,.088},legs,7);
    m.taper(b.chest,b.head-up*.039,.063,.048,skin,6);
    for(double s:{-1.,1.}){
        Axis foot=(s>0.?pose.leftFoot:pose.rightFoot)+up*.061;
        Axis thigh=pose.hip+b.left*(s*.092);
        Axis knee=bend(thigh,foot,b.thigh,b.shin,b.front+b.left*(s*.12));
        if(!pose.sprayDeck){
            m.taper(thigh,knee,.085,.055,legs,6);
            m.taper(knee,foot,.058,.037,racing?skin:legs,6);
            m.orb(foot+b.front*.06-up*.016,{.119,.052,.046},black,6);
        }
        Axis arm=b.shoulder(s),hand=s>0.?pose.leftGrip:pose.rightGrip;
        Axis elbow=bend(arm,hand,b.arm,b.fore,b.across*(s*.48)-up*.90-b.ahead*.27);
        double upper=racing?.047:pose.wear==Wear::Rescue?.063:.055;
        m.taper(arm,elbow,upper,.042,sleeve,6);
        m.taper(elbow,hand,.043,.026,(racing||pose.wear==Wear::Day)?skin:sleeve,6);
        m.orb(arm,{upper,upper,upper},sleeve,6);
        if(m.close(85.)){
            m.orb(elbow,{.044,.043,.045},sleeve,6);
            if(!pose.sprayDeck)m.orb(knee,{.056,.059,.057},racing?skin:legs,6);
            m.orb(hand,{.043,.035,.036},skin,7);
            m.orb(hand+b.ahead*.016+b.across*(s*-.029),{.018,.014,.017},skin,5);
        }
    }
    const double look=pose.yaw+.61*pose.twist+.155*std::sin(m.time*.56+double(seed&63u));
    Axis eye{std::cos(look),std::sin(look),0},ear{-eye.y,eye.x,0};
    face(m,b.head,eye,ear,seed,skin);
    if(pose.wear==Wear::Rescue){
        m.orb(b.head+up*.061,{.133,.114,.098},ivory,9);
        m.spar(b.head+eye*.079-ear*.073+up*.049,b.head+eye*.079+ear*.073+up*.049,.016,steel,5);
    }else if(racing||(seed&16u)){
        Vec3 hat=racing?white:blend(sleeve,navy,.51f);
        m.orb(b.head+up*.082,{.125,.094,.078},hat,10);
        Axis bill=b.head+eye*.076+up*.049;
        m.quad(bill-ear*.071,bill+eye*.088-ear*.048,bill+eye*.088+ear*.048,bill+ear*.071,hat);
    }else if(!m.close(43.))m.orb(b.head-eye*.019+up*.061,{.098,.085,.068},blend(legs,teak,.41f),8);
}
inline Figure sitting(Axis seat,double yaw,Wear wear=Wear::Day){
    Axis f{std::cos(yaw),std::sin(yaw),0},left{-f.y,f.x,0};
    return {seat,seat+f*.369+left*.102-Axis{0,0,.328},seat+f*.36-left*.104-Axis{0,0,.325},
            seat+f*.294+left*.112+Axis{0,0,.124},seat+f*.286-left*.113+Axis{0,0,.119},yaw,.067,wear};
}
inline Figure standing(Axis feet,double yaw,Wear wear=Wear::Work){
    Axis f{std::cos(yaw),std::sin(yaw),0},left{-f.y,f.x,0};
    Axis hip=feet+Axis{0,0,.846};
    return {hip,feet+left*.122,feet-left*.116,hip+f*.334+left*.132+Axis{0,0,.258},
            hip+f*.347-left*.138+Axis{0,0,.263},yaw,.045,wear};
}
// The hub and both grips are shared by the wheel rim and the pilot.
inline void wheel(Vessel& m,Figure& person,Axis hub,double radius,double reach){
    Axis vertical{.335,0,.9422},side{0,1,0};
    auto rim=[&](double angle){return hub+(side*std::cos(angle)+vertical*std::sin(angle))*radius;};
    person.leftGrip=rim(.305);
    person.rightGrip=rim(M_PI-.305);
    if(!m.close(214.))return;
    m.spar(hub,hub+Axis{reach,0,-reach*.33},.031,steel,6);
    Axis prev=rim(0.);
    for(int j=1;j<=12;++j){
        Axis next=rim(j*M_PI/6.);
        m.spar(prev,next,.015,black,5);
        if(j%4==1)m.spar(hub,next,.015,steel,5);
        prev=next;
    }
    m.orb(hub,{.036,.062,.062},navy);
}
} // namespace activity::water::craft

namespace activity::water {
inline void Vessel::helm(Axis feet,bool seated,double lean,unsigned salt){
    if(!crew||!near(415.))return;
    using namespace craft;
    double wave=.023*std::sin(1.53*time+double((key+salt)&21u));
    Axis centre=feet+Axis{-.227,0,.378};
    Figure p=seated?sitting(centre,.03,Wear::FloatVest):standing(feet,.06,salt>=5?Wear::Day:Wear::FloatVest);
    p.lateral=lean+wave;
    if(salt==0){
        // Work the tiller from beside the sweep of its handle.
        p=standing(feet,-.07,Wear::Day);
        p.rightGrip={-.349*length,.17+.11*std::sin(.73*time+key%9),feet.z+.949};
        p.leftGrip=p.hip+Axis{.18,.155,.113};
        p.lean=.102;
    }
    if(salt==3||salt==4){
        p.twist=-.31;
        p.leftGrip=p.hip+Axis{.358,-.027,.226};
        p.rightGrip=p.hip+Axis{.261,-.201,.24};
        p.active=salt==3;
    }
    figure(*this,p,200+salt);
}
} // namespace activity::water

