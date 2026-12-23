#pragma once
#include "CrewModels.hpp"
#include "CMUWalk.hpp"
// Local and county path users share a distance clock. Y points along the path.
// Phase is the displacement along the path in strides, heel strike at zero.
namespace pathmotion {
using airside::V;
using airside::pi;
using launchview::mix;
using launchview::ease;
inline double cycle(double a){return a-std::floor(a);}
// The two recorded walks took 130 and 121 samples at 120 Hz. Vary the
// stride as well as the starting foot. People walking together keep the
// same speed yet fall in and out of step. Never use a camera fade as scale.
struct Pace {
    double phase,length;
    bool second;
};
inline Pace pace(double travelled,double speed,double stature,int id){
    bool second=(id&1)!=0;
    double length=std::clamp((second?1.215:1.307)+.49*(speed/stature-1.2)
                             +.038*std::sin(2.67*id),1.058,1.45);
    return {cycle(travelled/(length*stature)+.397*id+.17*std::sin(id*1.37)),length,second};
}
// Surveyed paths store horizontal distance in z. Leave the centreline by
// less than half a metre to turn back smoothly without teleporting a party.
inline double along(double step,double length){
    double q=std::fmod(step,2.*length);
    if(q<0.)q+=2.*length;
    return std::min(q,2.*length-q);
}
inline V pointOn(const std::vector<Vec3>& path,double at){
    auto end=std::lower_bound(path.begin()+1,path.end(),at,[](Vec3 p,double v){return p.z<v;});
    if(end==path.end())end=path.end()-1;
    auto a=end[-1],b=*end;
    double u=std::clamp((at-a.z)/std::max(.00001,double(b.z-a.z)),0.,1.);
    return {a.x+u*(b.x-a.x),a.y+u*(b.y-a.y),0.};
}
struct Location {V point,dir;double clear;};
inline Location onTrail(const std::vector<Vec3>& path,double step){
    double length=path.back().z;
    double u=std::fmod(step,2.*length);
    if(u<0.)u+=2.*length;
    double s=std::min(u,2.*length-u);
    double arc=std::min(.67,.22*length),r=2.*arc/pi;
    double centre=std::clamp(s,arc,length-arc);
    double span=std::min(.42,.19*length);
    V p=pointOn(path,centre),a=pointOn(path,centre-span),b=pointOn(path,centre+span);
    V dir=(b-a).unit();
    if(dir.dot(dir)<.99)dir=(p-a).unit();
    if(dir.dot(dir)<.99)dir={0,1,0};
    p=p*.68+(a+b)*.16;
    V right{dir.y,-dir.x,0.};
    if(s<arc||s>length-arc){
        double sign=s<arc?-1.:1.;
        double theta=(s<arc?(u>length?u-2.*length:u):u-length)/r+pi*.5;
        double co=cos(theta),si=sin(theta);
        return {p+(dir*si+right*co)*(sign*r),(dir*co-right*si)*sign,0.};
    }
    double clear=ease(arc,arc+3.,std::min(s,length-s));
    double sign=u>length?-1.:1.;
    return {p+right*(r*(1.-clear)*sign),dir*sign,clear};
}

struct Knot { double x,y,d; };
template<std::size_t N> inline double curve(double u,const Knot (&k)[N]){
    size_t j=1;
    while(j<N-1&&k[j].x<u)++j;
    auto a=k[j-1],b=k[j];
    double h=b.x-a.x,t=std::clamp((u-a.x)/h,0.,1.),r=1.-t;
    return a.y*r*r*(1.+2.*t)+b.y*t*t*(1.+2.*r)+h*t*r*(a.d*r-b.d*t);
}
inline double softMin(double a,double b,double width){
    return std::min(a,b)-std::pow(std::max(0.,width-std::abs(a-b)),2)/(4.*width);
}
struct Slope {
    double fore,across;
    double level(double x,double y) const{return fore*y+across*x;}
};
// Ground support envelope of each boot from the actual crew mesh. Integrate
// its support radius to keep the instantaneous heel/forefoot contact fixed.
struct Shoe {
    static constexpr int N=340;
    double support[N+1]{},roll[N+1]{},touch[N+1]{};
    static constexpr double dq=.004;
    static constexpr int zero=70;
    struct Point { double y,z; };
    void measure(const Point* v,size_t count){
        for(int i=0;i<=N;i++){
            double a=(i-zero)*dq,co=cos(a),si=sin(a);
            for(size_t k=0;k<count;k++){
                double y=v[k].y,z=v[k].z,h=-z*co+y*si;
                if(h>support[i]){
                    support[i]=h;
                    touch[i]=y*co+z*si;
                }
            }
        }
        for(int i=1;i<=N;i++)roll[i]=roll[i-1]+dq*.5*(support[i]+support[i-1]);
        double off=roll[zero];
        for(double& p:roll)p-=off;
    }
    void build(const launchview::rig::Map& m,int j){
        // Only the lower convex hull contributes to the contact envelope.
        // This reduces a thousand vertices to a few dozen per shoe.
        std::vector<Point> points;
        points.reserve(1024);
        for(auto& v:m.nodes){
            double s=j?1.:-1.;
            if(v.x*s<=0||v.z>1430)continue;
            double y=v.y*.0001-m.bind[8].y,z=v.z*.0001-m.bind[8].z;
            points.push_back({y,z});
        }
        std::sort(points.begin(),points.end(),[](Point a,Point b){
            return a.y==b.y?a.z<b.z:a.y<b.y;
        });
        size_t n=0;
        for(auto c:points){
            while(n>=2){
                auto a=points[n-2],b=points[n-1];
                if((b.y-a.y)*(c.z-a.z)>(b.z-a.z)*(c.y-a.y))break;
                --n;
            }
            points[n++]=c;
        }
        measure(points.data(),n);
    }
    double at(const double* table,double q)const{
        double x=std::clamp(q/dq+zero,0.,double(N));
        int j=std::min(N-1,int(x));return mix(table[j],table[j+1],x-j);
    }
};
// A simple boot for lower geometry settings and an exact support envelope
// for each of the six textured outfits, including the two different shoes.
using Pair=std::array<Shoe,2>;
// Convex heel, outsole, turned-up toe, vamp and cuff, in metres.
// The renderer takes its sidewalls from the same measured outline.
inline constexpr Shoe::Point outline[]={{-.076,-.064},{-.058,-.089},{.117,-.089},
                                       {.164,-.081},{.188,-.058},{.192,-.043},
                                       {.157,-.016},{.028,.037},{-.048,.033},{-.076,.009}};
inline const Pair& soles(const launchview::Wardrobe* wardrobe,int model){
    if(wardrobe&&wardrobe->ready){
        struct Bank {
            Pair models[6];
            explicit Bank(const launchview::Wardrobe& w){
                for(int i=0;i<w.rows*3;++i)for(int j=0;j<2;++j)
                    models[i][j].build(w.models[i],j);
            }
        };
        static const Bank atlas(*wardrobe);
        return atlas.models[model];
    }
    static const Pair plain=[](){
        Pair p{};
        for(auto& side:p)side.measure(outline,std::size(outline));
        return p;
    }();
    return plain;
}
struct Hiker {
    launchview::Pose pose;
    double u[2],contact[2],clearance[2],ankleRoll[2];
};
inline constexpr double stance=.606;
inline Hiker walk(Pace pace,double chin,double yaw,Slope grade,const Pair& soles){
    double phase=pace.phase,length=pace.length;
    bool pack=pace.second;
    Hiker h{};
    auto& p=h.pose;
    const double a=phase*2.*pi,lead=cos(a-.16),load=sin(a-.24);
    // The heel rises before the toe breaks contact. The boot hangs
    // briefly in early swing, then levels as it passes the stance foot.
    constexpr Knot pitch[]={{0,-.211,.58},{.052,-.083,3.35},{.106,0.,0.},
        {.38,0.,0.},{.454,.063,1.8},{.50,.195,4.35},{.551,.489,7.1},
        {stance,.867,4.2},{.642,.939,0.},{.70,.712,-6.9},{.762,.269,-5.6},
        {.823,.016,-2.65},{.887,-.118,-1.83},{.96,-.222,0.},{1.,-.211,.58}};
    constexpr Knot travel[]={{0,0,0},{stance,0,0},{.66,.032,1.35},{.705,.135,3.13},
        {.758,.337,4.36},{.81,.567,4.4},{.86,.767,3.49},{.915,.922,2.02},{.967,.991,.61},{1.,1.,0}};
    constexpr Knot air[]={{0,0,0},{stance,0,0},{.676,.033,0.},{.759,.027,-.17},
        {.825,.012,0.},{.907,.017,0.},{.949,.012,-.26},{1.,0.,0.}};
    // Rise over the loaded leg rather than sitting between two bent knees.
    constexpr Knot vault[]={{0,.919,-.14},{.048,.915,0},{.158,.931,.21},{.281,.950,0},
                            {.365,.943,-.135},{.50,.919,-.14}};
    double stride=cycle(phase);
    const auto motion=capture(pack,stride);
    // Balance the recorded vault against the clearance required by this hill.
    double z=mix(curve(std::fmod(stride,.5),vault),.933+.019*motion.value[2],.58);
    p.hip={-.011*load+.017*motion.value[0],.007*motion.value[1],0.};
    const double norm=std::hypot(1.,grade.fore),cosine=1./norm,sine=grade.fore/norm;
    const double angle=std::atan(grade.fore);
    for(int j=0;j<2;j++){
        const double s=j?1.:-1.,u=h.u[j]=cycle(stride+.5*j);
        const auto& sh=soles[j];
        double freeSwing=ease(stance,.706,u)*(1.-ease(.902,1.,u));
        double pitchDown=h.ankleRoll[j]=mix(curve(u,pitch),motion.limb(j,6),
                                               .55*freeSwing+.31*ease(.44,.57,u)*(1.-ease(.60,.7,u)));
        // The captured free foot can move at a different speed to the
        // body. The weight-bearing shoe stays still in world space.
        double lift=h.clearance[j]=curve(u,air);
        const double radius=sh.at(sh.support,pitchDown);
        // Project the sole's rolling arc onto the horizontal route length.
        // Merely multiplying by a changing slope would jump the gait phase.
        double y=length*(.249-u+curve(u,travel))+cosine*sh.at(sh.roll,pitchDown)
                 -sine*(radius-sh.support[Shoe::zero]);
        y=mix(y,motion.limb(j,5)*length*.505,.62*freeSwing);
        // Lead with the heel while the knee unbends, decelerating into contact.
        y+=.021*ease(.812,.918,u)*(1.-ease(.919,.994,u));
        double x=s*((pack?.059:.066)+.014*lift/.033);
        auto& leg=p.leg[j];
        leg.end={x,y,grade.level(x,y)+radius*norm+lift-.002};
        leg.toe=pitchDown-angle;
        h.contact[j]=cosine*mix(.052,sh.at(sh.touch,pitchDown),ease(.012,.115,std::abs(pitchDown)))+sine*radius;
        leg.root=p.hip+V{s*.092,-s*.008*lead+.46*motion.limb(j,3),-.011-s*.0055*load};
        V delta=leg.end-leg.root;
        auto limit=delta.z+std::sqrt(std::max(.01,.8546*.8546-delta.x*delta.x-delta.y*delta.y));
        z=softMin(z,limit,.012);
    }
    p.hip.z=z;
    p.chest=p.hip+V{.016*load,(pack?.077:.058)+.005*sin(2.*a-.8),.518};
    p.neck=p.chest+V{.001*load,.016,.066-.005*sin(2.*a-1.8)};
    p.head=p.neck+V{0.,.033,.100};
    p.turn=yaw+.022*lead;p.tilt=chin-.024+.011*sin(2.*a+.44);p.curl=.42;
    for(int j=0;j<2;j++){
        auto& leg=p.leg[j];
        double s=j?1.:-1.;
        leg.root.z+=z;
        leg.joint=launchview::joint(leg.root,leg.end,.436,.420,{s*.09,1.,.023});
        auto& arm=p.arm[j];
        // Follow the opposite leg with a small elbow bend on the backswing
        // and a softer, delayed forearm as the wrist swings through.
        double drive=s*cos(a-.22);
        arm.root=p.chest+V{s*(pack?.164:.177),.013*drive+.56*motion.limb(j,2),-.048+s*.0055*load};
        double b=-.139+(pack?.51:.694)*motion.limb(j,0);
        double e=.246+(pack?.408:.536)*motion.limb(j,1);
        arm.joint=arm.root+V{s*.105+.69*motion.limb(j,7),sin(b),-cos(b)}.unit()*.311;
        arm.end=arm.joint+V{-s*.025+.72*motion.limb(j,8),sin(e),-cos(e)}.unit()*.262;
        arm.along=(arm.end-arm.joint).unit();
        arm.palm={-s,.145,.039};
    }
    return h;
}
}
