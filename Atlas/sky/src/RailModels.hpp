#pragma once
#include "RailSteam.hpp"
#include "NarrowGauge.hpp"
#include "TrafficPlayback.hpp"
#include "PlacesVapour.hpp"
namespace groundfleet::trains {
using namespace county::flow;
inline Finish trainPaint(Model m,uint32_t key,int part,int style){
    constexpr Finish locals[]={
        {{229,228,219},{54,133,149},{25,53,82}},
        {{223,224,220},{179,47,31},{35,51,67}},
        {{205,212,212},{28,69,106},{65,115,135}},
        {{235,234,222},{117,173,88},{37,83,69}},
        {{49,69,96},{217,128,75},{177,198,209}},
        {{31,63,63},{199,211,199},{85,142,110}},
        {{73,89,107},{157,185,205},{201,51,46}},
        {{161,181,190},{31,97,111},{35,61,94}},
        {{56,76,125},{202,202,202},{210,63,67}}};
    constexpr Finish trunk[]={
        {{24,75,69},{189,204,180},{62,124,99}},
        {{192,200,203},{202,69,43},{93,62,93}},
        {{232,231,225},{154,46,56},{185,56,46}},
        {{234,233,223},{48,77,98},{206,69,31}},
        {{197,202,201},{51,64,84},{218,126,43}}};
    constexpr P goods[]={{129,45,39},{194,112,40},{228,222,205},{43,88,93},{117,122,128},{40,69,106},
        {148,98,68},{137,145,117},{70,71,78},{123,120,89},{48,103,121},{151,47,39}};
    if(m==Freight){
        unsigned n=toss(key+17);
        if(!part)return {goods[n%12],sunflower,goods[(n+1)%12]};
        // Mixed boxes, uniform hopper or petroleum train.
        unsigned j=toss(n+(style==0?57*part:0));
        return {goods[j%12],goods[(j>>16)%12],goods[(j>>8)%12]};
    }
    if(m==Tram){
        constexpr Finish city[]={
            {{219,223,222},{43,85,122},{56,95,123}},
            {{221,221,218},{99,174,119},{28,90,92}},
            {{42,112,159},{192,215,222},{56,82,126}},
            {{226,203,94},{181,186,181},{102,108,115}}};
        return city[toss(key+311)%std::size(city)];
    }
    if(m==Heritage)return {(key&3)?P{40,76,58}:P{53,51,51},(key&1)?falun:reed,(key&1)?ivory:reed};
    if(m==Express)return trunk[toss(key+103)%std::size(trunk)];
    return locals[toss(key+131)%std::size(locals)];
}
inline int design(Model type,uint32_t id,int j,uint8_t flags){
    if(type==Freight)return j?consist::cargo(id):0;
    if(type==Heritage)return 0;
    if(type==Tram)return j?0:1;
    // Keep pantographs on routes with an overhead conductor, never on
    // third-rail lines. Match the power car at both levels of detail.
    if(type==EMU||type==Express)return ((flags&8)&&j==1)?1:0;
    return 0;
}
using Car=Steam;
inline int variant(Model m,uint32_t key,int j,bool last,uint8_t flags){
    if(m==Heritage)return j?1:0;
    int style=design(m,key,j,flags);
    if(m==Tram&&j==2)return (flags&8)?3:4;
    if(m==Freight)return !j?0:1+style*3+int(toss(key+j*1087u)%3);
    return !j?0:last?1:style?3:2;
}
struct Depot{
    Mesh forms[int(Heritage)-int(Diesel)+1][10][4];
    Depot(){
        for(int m=Diesel;m<=Heritage;m++)for(int i=0;i<(m==Freight?10:m==Heritage?2:m==Tram?5:4);i++)for(int l=0;l<4;l++){
            Car x(l);
            if(m==Heritage){if(i)x.coach();else x.heritageEngine();}
            else if(m==Freight){if(i)x.freightWagon((i-1)/3,(i-1)%3);else x.freightEngine();}
            else x.passenger(Model(m),i==0,i==1,i==3,i==4);
            x.parts.shrink_to_fit();
            forms[m-Diesel][i][l]=std::move(x.parts);
        }
    }
};
inline const Depot& depot(){static const Depot all;return all;}
inline void steam(Scene& scene,const Placement& a,uint32_t id,double t,double speed,double range,V stack=southern::outlet,double size=1.){
    if(range>2300.||a.opacity<.42||scene.cam.sun.z<-.12f)return;
    const auto& w=scene.atmosphere;
    V axis{-std::sin(w.from),-std::cos(w.from),0.};
    auto outlet=a.point(stack);
    constexpr double lifetime=5.73;
    double visibility=blend((2300.-range)/760.)*a.opacity*std::sqrt(size);
    activity::places::Puffs plumes;
    // Parcel intervals grow along with their radii. Near a moving engine
    // uniform time steps otherwise leave dots of clear air at the chimney.
    // Birth time drives both the colour and the curl, so the same burst
    // of exhaust travels up the trail even though samples are nonuniform.
    double root=std::sqrt(size);
    double dose=.387*root;
    double growth=std::log1p(lifetime/dose);
    constexpr int count=48;
    double coarse=blend((range-801.)/720.);
    double drift=(axis*(.353*w.speed)-a.f*speed).length();
    double chuffs=std::clamp(std::abs(speed)*.701,.82,9.82);
    for(int i=count-1;i>=0;--i){
        double age=dose*std::expm1((i+.267)*growth/count),u=age/lifetime;
        double birth=t-age,phase=birth*.91+id%47;
        double pulse=.812+.188*std::sin(chuffs*2.*M_PI*birth+double(id%19));
        V p=outlet-a.f*(speed*age*.971)+axis*(w.speed*age*(.18+.59*u));
        p=p+a.l*((.014+.97*u)*std::sin(age+.79*phase));
        p.z+=.171*size+age*(2.74-.958*u)+.28*u*std::sin(age*3.762+phase);
        float k=float(.595+.176*std::sin(2.26*phase)+.114*u);
        double radius=.447*size+root*age*(1.054+.207*u);
        double density=std::clamp((drift+1.458)*growth*(age+dose)/(count*radius),.245,.933);
        double alpha=visibility*density*pulse*blend((1.-u)*1.55);
        if(i&1)alpha*=1.-coarse;
        else alpha*=1.+coarse*(1.-alpha);
        plumes.push(scene,p,radius,1.29-.29*u,{k,k+.021f,k+.031f},alpha,phase+u*.32);
    }
    plumes.finish(scene);
}
inline void carriage(Mesh& out,Placement base,const Actor& actor,uint32_t id,int j,int count,double distance){
    auto m=actor.model;
    int i=variant(m,id,j,j==count-1,actor.flags);
    int level=distance<135.?3:distance<479.?2:distance<1175.?1:0;
    auto col=trainPaint(m,id,j,design(m,id,j,actor.flags));
    base.add(out,depot().forms[int(m)-int(Diesel)][i][level],col);
    if(!j&&m==Heritage&&level>=2)drivingGear(out,base,actor.progress,col,level==3);
}
template<class Deck>
inline void draw(Mesh& out,const Land& land,const Deck& deck,V p,V dir,const Actor& actor,
                 uint32_t id,int j,int count,double time,double range,double fade,bool fine,double zoom,Scene* scene){
    Model m=actor.model;
    if(m<Diesel||m>Heritage)return;
    bool last=j==count-1;
    bool reverse=last&&(m!=Freight&&m!=Heritage);
    double distance=range*zoom*(fine?1.:1.39);
    int level=distance<135.?3:distance<479.?2:distance<1175.?1:0;
    if(m==Heritage&&(actor.flags&32)){
        const bool rack=(actor.flags&128)!=0;
        const bool engine=actor.push?j==1:j==0;
        bool diesel=rack&&(toss(id+183)%5)<3;
        bool back=rack&&!actor.push;
        int index=rack?(engine?2:4)+int(diesel):(engine?0:1);
        double size=stockScale(actor.flags);
        auto a=mount(land,deck,p,back?dir*(-1.):dir,size*(engine?1.445:rack?5.38:3.84),rack?.4:.324*size,range,fade,0.,true);
        auto coat=rack?narrow::coat(diesel,id):trainPaint(m,id,j,0);
        if(scene)a.viewer=&scene->cam.eye;
        a.add(out,narrow::stock().forms[index][level],coat,size);
        if(engine&&!diesel){
            double sign=back?-1.:1.;
            if(level>=2)narrow::motion(out,a,id,sign*actor.progress/size,rack,coat,size,level==3);
            V stack=narrow::outlet(rack);
            if(scene)steam(*scene,a,id,time,actor.speed*sign,range,stack*size,.602*size);
        }
        return;
    }
    double pivot=railAxle(actor,id,j);
    // Pitch, bank and wheel contact follow this vehicle's own bogies, not
    // the bearing or grade at the front of the train.
    auto base=mount(land,deck,p,reverse?dir*(-1.):dir,pivot,.714,range,fade,0.,true);
    if(scene)base.viewer=&scene->cam.eye;
    carriage(out,base,actor,id,j,count,distance);
    if(!j&&m==Heritage&&scene)steam(*scene,base,id,time,actor.speed,range);
}
} // namespace groundfleet::trains
