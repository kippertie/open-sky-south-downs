#pragma once
#include "SculptedForm.hpp"
#include "RoadContact.hpp"
#include "CrewParts.hpp"
namespace groundfleet::riders {
using county::flow::toss;
enum Type {Roadster,Sports,Tourer,Adventure,Commuter,Scooter,Classic,Courier,
           RoadCycle,Hybrid,Mountain,TouringCycle,ElectricCycle,Messenger,Count};
constexpr int pedalFirst=RoadCycle;
struct Fit {
    const char* key;
    const char* name;
    double base,front,rear,saddleX,saddleZ,gripX,gripY,gripZ,lean;
    unsigned weight;
};
// Wheelbase, front and rear rolling radii, saddle, bar centre and torso
// pitch. Dimensions in metres. The same contacts drive the road placement.
constexpr Fit catalogue[]={
    {"road","Middleweight roadster",1.45,.300,.315,-.151,.81,.337,.335,1.035,.294,22},
    {"sports","Faired sports bike",1.415,.302,.314,-.136,.824,.381,.301,.913,.662,13},
    {"tourer","Long-distance tourer",1.505,.301,.318,-.178,.831,.317,.361,1.082,.206,10},
    {"adventure","Adventure bike",1.595,.348,.334,-.168,.875,.339,.393,1.131,.208,15},
    {"commuter","Lightweight commuter",1.342,.294,.295,-.141,.792,.307,.326,1.032,.211,13},
    {"scooter","Step-through scooter",1.315,.255,.256,-.164,.763,.319,.306,1.057,.153,10},
    {"classic","Classic twin",1.445,.326,.32,-.189,.782,.331,.359,1.019,.234,11},
    {"courier","Delivery scooter",1.351,.266,.258,-.174,.772,.322,.309,1.064,.157,6},
    {"road-cycle","Road cyclist",1.018,.34,.34,-.291,.905,.463,.201,.899,.77,32},
    {"hybrid","Town bicycle",1.061,.351,.351,-.274,.918,.362,.281,1.041,.477,25},
    {"mountain","Trail bike",1.133,.367,.367,-.271,.941,.416,.353,.996,.662,18},
    {"touring-cycle","Touring bicycle",1.092,.353,.353,-.282,.912,.442,.223,.934,.695,11},
    {"electric-cycle","Step-through e-bike",1.127,.349,.349,-.258,.904,.323,.314,1.109,.337,9},
    {"messenger","City courier",1.048,.345,.345,-.277,.913,.388,.285,1.034,.541,5},
};
static_assert(std::size(catalogue)==Count);
inline int choose(bool cycle,unsigned id){
    unsigned r=toss(id+12035u)%100;
    for(int i=cycle?pedalFirst:0;i<(cycle?Count:pedalFirst);i++){
        if(r<catalogue[i].weight)return i;
        r-=catalogue[i].weight;
    }
    return cycle?RoadCycle:Roadster;
}
inline Finish colours(int type,unsigned id){
    constexpr P tanks[]={{57,61,66},{27,37,42},{138,146,151},{200,46,28},{39,73,122},
       {206,207,199},{51,94,77},{39,45,56},{166,37,33},{209,125,36},{156,163,167},{43,63,84}};
    constexpr P gear[]={{37,42,45},{67,76,82},{27,33,41},{74,63,53},{30,35,41},
        {105,109,113},{48,60,78},{45,49,55},{109,53,42},{181,191,52},{38,42,49},{54,56,50}};
    constexpr P jerseys[]={{42,98,163},{181,46,44},{51,117,91},{220,129,35},{55,173,183},
        {193,205,52},{47,64,71},{187,77,83},{92,78,139},{227,220,194}};
    constexpr P helmets[]={{219,223,218},{53,61,70},{28,32,37},{182,43,29},{90,91,100},
        {239,238,233},{215,189,40},{44,59,72},{56,69,80}};
    auto bike=tanks[toss(id+93)%std::size(tanks)];
    auto top=type>=pedalFirst?jerseys[toss(id+7)%std::size(jerseys)]:gear[toss(id+813)%std::size(gear)];
    P head=helmets[toss(id+22)%std::size(helmets)];
    return {bike,top,head};
}
struct Pair:SculptedForm {
    int type;
    const Fit& a;
    bool cycle,scoot,bagged,drop;
    double ax;
    static constexpr int builds=3;
    static int profile(unsigned id){
        const auto u=toss(id+39123u)%100;
        return u<51u?0:u<79u?1:2;
    }
    int shape,faceId;
    double scale,frame,lean;
    V hip,shoulder,head,crank;
    const P textile{42,49,56},sole{28,30,32},lining{23,28,33},rim{144,157,163},hub{80,88,94};
    const P skin[5]={{178,127,94},{165,118,85},{127,82,56},{202,149,111},{187,141,104}};
    Pair(int t,int level,int profile=0):SculptedForm(level),type(t),a(catalogue[t]),cycle(t>=pedalFirst),
        scoot(t==Scooter||t==Courier),bagged(t==Tourer||t==Adventure||t==TouringCycle),
        drop(t==RoadCycle||t==TouringCycle),ax(a.base*.5),shape(profile),faceId((type+profile*2)%5){
        // The bike keeps its measured wheelbase, frame, grips and saddle.
        // Shorter torsos incline further to reach the same fixed hoods.
        const int k=shape==1?-1:shape==2?1:0;
        scale=1.+k*.025;
        frame=1.+k*.058;
        lean=a.lean-k*.026;
        hip={a.saddleX+.01,0.,a.saddleZ+.085};
        shoulder=hip+V{.504*std::sin(lean),0,.504*std::cos(lean)}*scale;
        head=shoulder+V{.046+.126*std::sin(lean),0,.181-.056*std::sin(lean)}*scale;
        // Each frame has its own chainstay and bottom bracket drop.
        constexpr V spindles[]={{-.096,0.,.262},{-.085,0.,.285},{-.124,0.,.317},
                                {-.089,0.,.279},{-.071,0.,.286},{-.085,0.,.281}};
        static_assert(std::size(spindles)==Count-RoadCycle);
        crank=cycle?spindles[type-RoadCycle]:V{};
    }
    struct Arm {V shoulder,elbow,wrist,hand;};
    Arm arm(double s)const;
    void sleeve(double side,const Arm& arm);
    void trunk();
    static V axisMix(V p,V q,double t){return p+(q-p)*t;}
    V wheel(int s)const{return {s*ax,0,s>0?a.front:a.rear};}
    V grip(double s)const{return {a.gripX,s*a.gripY,a.gripZ};}
    V peg(double s)const{
        return {scoot?.119:type==Sports?-.206:type==Classic?.003:-.096,
                s*(scoot?.166:type==Adventure?.235:.209),scoot?.299:type==Sports?.405:.367};
    }
    void link(V p,V q,double r,P c,float material=steel,int n=0){
        if((p-q).dot(p-q)<1.e-11)return;
        rod(p,q,r,c,material,n?n:quality(3,3,3,5),false);
    }
    void wheels(int sign);
    void motorcycle();
    void pedalFrame();
    void helmet();
    void rider();
    struct Leg {V hip,knee,ankle,contact,fore,up;};
    Leg leg(double angle,double s)const;
    void legs(double angle);
    void driveCase(double width,V pivot,V neck);
    void bodykit(double width,double base,double tip);
    void outline();
    void distant();
    void bicycleOrMotor(){
        wheels(-1);wheels(1);
        if(!lod)distantFrame();
        else if(lod==1)outline();
        else if(cycle)pedalFrame();
        else motorcycle();
    }
    void distantFrame();
    void fixedRider(){
        if(lod)rider();
        else distant();
        if(!cycle)legs(0.);
    }
    void build(){bicycleOrMotor();fixedRider();}
};
#include "RiderWheels.hpp"
#include "MotorDrive.hpp"
#include "Motorbike.hpp"
#include "Bicycle.hpp"
#include "RoadGear.hpp"
#include "RiderOutline.hpp"
#include "RiderStock.hpp"
} // namespace groundfleet::riders
