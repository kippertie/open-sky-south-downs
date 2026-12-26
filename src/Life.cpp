#include "Life.hpp"
#include "Solar.hpp"
#include "FieldSurvey.hpp"
#include "AirModels.hpp"
#include "Scene.hpp"
#include "ClubDetail.hpp"
#include "PathTrot.hpp"

namespace {
using P=Vec3;
constexpr P up{0,0,1}, dark{.056f,.068f,.092f};
P operator+(P a,P b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
P operator-(P a,P b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
P operator*(P a,float s){return {a.x*s,a.y*s,a.z*s};}
P cross(P a,P b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
P norm(P a){return a*(1/std::sqrt(std::max(.00000001f,a.x*a.x+a.y*a.y+a.z*a.z)));}
constexpr double tau=6.28318530718;

// Footpaths also run far below the cockpit and behind the camera.
// Only skin a walker for a close view that can actually resolve them.
bool resolves(const Scene* view,Axis feet,double range){
    const auto& cam=view->cam;
    Axis offset=feet+Axis{0.,0.,.9}-airside::xyz(cam.eye);
    const double d=offset.dot(offset);
    double zoom=std::clamp(double(cam.tanH)/.84,.27,1.085);
    if(d*zoom*zoom>range*range)return false;
    double front=offset.dot(airside::xyz(cam.front)),span=std::max(0.,front)*cam.tanH;
    if(front< -1.5||std::abs(offset.dot(airside::xyz(cam.right)))>span+1.4||
       std::abs(offset.dot(airside::xyz(cam.up)))>span/std::max(.5,view->rig.aspect)+1.4)return false;
    return true;
}
const launchview::Wardrobe* nearby(const Scene* view,Axis feet){
    if(!view||!view->detailedTraffic||!view->clubs||!resolves(view,feet,30.))return nullptr;
    return &view->clubs->people;
}

// Local geometry is transformed once at emission to minimise positional error.
struct Body {
    Mesh& m;
    P origin,right,fore,top;
    P lightDir{.7874f,-.4843f,.3817f};
    P rotate(P p){return right*p.x+fore*p.y+top*p.z;}
    void v(P a,P n,P c){
        // Match the warm sun and cool skylight used on the built landscape.
        // Shade at vertices so shoulders, muzzles and the curved wings have
        // volume in both the software and Metal paths.
        P q=norm(rotate(n));
        float light=std::max(0.f,lightDir.x*q.x+lightDir.y*q.y+lightDir.z*q.z);
        float fill=.78f+.14f*q.z;
        P lit{c.x*(fill+.45f*light),c.y*(fill+.41f*light),c.z*(fill+.041f+.33f*light)};
        m.push_back({origin+rotate(a),q,lit,1});
    }
    void sheet(P a,P b,P c,P d,P col,P underside) {
        // Left and right feathers have opposite winding. Each must show
        // from either side as the bird rolls and the observer banks.
        auto face=[&](P x,P y,P z){
            P n=norm(cross(y-x,z-x));
            if(n.z<0){n=n*(-1);std::swap(y,z);}
            v(x,n,col);v(y,n,col);v(z,n,col);
            n=n*(-1);
            P lower=underside;
            v(x,n,lower);v(z,n,lower);v(y,n,lower);
        };
        face(a,b,c);face(a,c,d);
    }
    // Tapered sections meeting at shoulder, wrist, head and limb joints.
    void rod(P a,P b,float r,float s,P col,int sides=5) {
        P axis=norm(b-a);
        P l=norm(cross(axis,std::abs(axis.x)>.8f?up:P{1,0,0})),h=cross(axis,l),n=l;
        for(int i=1;i<=sides;i++){
            P u=l*std::cos(i*tau/sides)+h*std::sin(i*tau/sides);
            P x=a+n*r,y=a+u*r,z=b+n*s,w=b+u*s;
            if(r>0){v(x,n,col);v(y,u,col);v(z,n,col);}
            if(s>0){v(z,n,col);v(y,u,col);v(w,u,col);}
            n=u;
        }
    }
    // Small convex forms close the ends of the limb tubes, round the
    // shoulders and give the heads a recognisable profile at low height.
    void oval(P mid,P size,P colour,int n=7){
        struct Tip {P p,normal;};
        auto at=[&](int i,int j){
            float a=i*(float(tau)/n),b=(j-2)*float(tau*.125);
            P q{std::cos(a)*std::cos(b),std::sin(a)*std::cos(b),std::sin(b)};
            return Tip{mid+P{size.x*q.x,size.y*q.y,size.z*q.z},norm({q.x/size.x,q.y/size.y,q.z/size.z})};
        };
        auto emit=[&](Tip k){v(k.p,k.normal,colour);};
        for(int i=0;i<n;i++){
            Tip a=at(i,0),b=at(i+1,0);
            for(int j=1;j<=4;++j){
                Tip c=at(i,j),d=at(i+1,j);
                if(j>1){emit(a);emit(b);emit(c);}
                if(j<4){emit(c);emit(b);emit(d);}
                a=c;b=d;
            }
        }
    }
    // The supporting foot moves back at walking speed. Smooth the return
    // and keep one foot loaded through each brief period of double support.
    static float gait(float phase,float stance,float reach,float& rise){
        float k=phase/float(tau);k-=std::floor(k);
        if(k<stance){rise=0;return reach*(1.f-2.f*k/stance);}
        float s=(k-stance)/(1.f-stance);
        rise=4.f*s*(1.f-s);
        return reach*(2.f*s*s*(3.f-2.f*s)-1.f);
    }
    #include "BirdShape.hpp"
    #include "FootpathDog.hpp"
    void cow(float t,int id,bool close){
        P coat=id%4==1?P{.57f,.32f,.181f}:id%4==2?P{.3f,.239f,.202f}:P{.186f,.177f,.166f};
        P white{.846f,.79f,.689f}, face=id%4==1?white:coat*.84f;
        float alert=std::clamp(2.9f*std::sin(.253f*t+1.61f*id)-1.84f,0.f,1.f);
        float turn=.126f*std::sin(.49f*t+.7f*id);
        rod({0,-.88f,1.05f},{0,-.57f,1.02f},.197f,.42f,coat,7);
        rod({0,-.57f,1.02f},{0,.12f,1.01f},.42f,.473f,id%4==0?white:coat,8);
        rod({0,.12f,1.01f},{0,.737f,1.052f},.473f,.36f,coat,8);
        P poll{turn,1.095f+.184f*alert,.53f+alert*.77f};
        rod({0,.579f,1.10f},poll,.313f,.191f,coat,6);
        P muzzle=poll+P{turn*.56f,.22f+.165f*alert,-.382f+.216f*alert};
        rod(poll,muzzle,.201f,.129f,face,6);
        rod(muzzle,muzzle+P{0,.08f,-.023f},.134f,.105f,{.56f,.412f,.344f});
        for(float side:{-1.f,1.f}){
            for(float y:{-.596f,.612f}){
                P knee{side*.221f,y+.049f,.445f};
                rod({side*.247f,y,.99f},knee,.159f,.079f,coat,5);
                rod(knee,{side*.228f,y,-.05f},.071f,.049f,id%4==0?white:coat*.8f,4);
            }
            if(close)rod(poll+P{side*.134f,.032f,.104f},poll+P{side*.32f,-.031f,.161f},.078f,.017f,face);
        }
        if(close)rod({0,-.81f,1.18f},{.115f*std::sin(1.38f*t+id),-.919f,.286f},.034f,.022f,coat);
    }
    launchview::Crew character(int id,bool close){
        airside::Frame frame{airside::xyz(origin)};
        frame.r=airside::xyz(right);frame.f=airside::xyz(fore);frame.u=airside::xyz(top);
        airside::Shape shape{m,frame,airside::xyz(lightDir)};shape.enamel=true;
        return {shape,id%20,close};
    }
    void boot(P ankle,double toeAngle){
        constexpr int count=int(std::size(pathmotion::outline));
        const float c=std::cos(toeAngle),s=std::sin(toeAngle);
        constexpr P right{1,0,0},left{-1,0,0};
        P a[count],b[count];
        for(int i=0;i<count;++i){
            auto p=pathmotion::outline[i];float y=p.y,z=p.z;
            float width=i==4||i==5?.041f:.056f;
            P pos=ankle+P{0,y*c+z*s,z*c-y*s};
            a[i]=pos+left*width;b[i]=pos+right*width;
        }
        for(int i=0;i<count;++i){
            int j=i+1==count?0:i+1;
            P d=a[j]-a[i],n=norm({0,d.z,-d.y}),col=i<4?dark*.63f:dark;
            v(a[i],n,col);v(a[j],n,col);v(b[i],n,col);
            v(b[i],n,col);v(a[j],n,col);v(b[j],n,col);
            if(i&&j){
                v(a[0],left,col);v(a[j],left,col);v(a[i],left,col);
                v(b[0],right,col);v(b[i],right,col);v(b[j],right,col);
            }
        }
    }
    void walker(pathmotion::Pace pace,int id,float look,float chin,float yaw,double range,
                pathmotion::Slope grade,const launchview::Wardrobe* people,Scene* view=nullptr) {
        constexpr P coats[]={{.51f,.25f,.19f},{.13f,.27f,.38f},{.44f,.48f,.33f},{.44f,.36f,.28f},
            {.36f,.16f,.25f},{.35f,.38f,.37f},{.66f,.63f,.58f},{.09f,.38f,.36f},{.22f,.25f,.36f}};
        constexpr P tones[]={{.73f,.5f,.36f},{.56f,.34f,.23f},{.78f,.56f,.46f},{.41f,.265f,.193f}};
        P skin=tones[(id/7)%4],coat=coats[id%9];
        P jean=id%5==0?P{.336f,.32f,.28f}:id%5==1?P{.24f,.286f,.344f}:P{.15f,.174f,.205f};
        const bool pack=id%7!=1&&id%7!=3,brimmed=id%5<2;
        const bool detail=range<105.,portrait=range<42.,scan=people&&people->ready;
        auto body=character(id,portrait||scan);
        launchview::Clothes kit{body.style,coat*255.f,jean*255.f};
        auto& shoes=pathmotion::soles(people,scan?people->modelIndex(kit):0);
        auto cycle=pathmotion::walk(pace,chin,yaw,grade,shoes);
        auto& pose=cycle.pose;
        // A passing glider can still catch a walker's attention without
        // interrupting the arm swing of anyone else in the party.
        if(look>0.f){
            auto& a=pose.arm[1];
            double u=look,wave=.08*std::sin(tau*pace.phase);
            Axis end{.286+wave,.173,pose.neck.z+.12};
            Axis elbow=launchview::joint(a.root,end,.311,.262,{1.45,-.78,-.62});
            a.joint=launchview::mix(a.joint,elbow,u)+Axis{.09,.09,0}*(4.*u*(1.-u));
            a.joint=a.root+(a.joint-a.root).unit()*.311;
            Axis hand=launchview::mix(a.end,end,u)+Axis{.132,.132,0}*(4.*u*(1.-u));
            a.end=a.joint+(hand-a.joint).unit()*.262;
            a.along=launchview::mix((a.end-a.joint).unit(),{wave*3.,.04,.95},u).unit();
            a.palm=launchview::mix(a.palm,{-.23,1.,.05},u);
        }
        auto pt=[](Axis a){return airside::point(a);};
        P hip=pt(pose.hip),chest=pt(pose.chest),neck=pt(pose.neck),head=pt(pose.head);
        if(scan){
            // Short contact shadows follow the support point from heel to toe.
            if(view){
                const Land& land=view->land;
                const Axis eye=airside::xyz(view->cam.eye);
                const Axis o=airside::xyz(origin),r=airside::xyz(right),f=airside::xyz(fore);
                for(int i=0;i<2;++i){
                    auto& leg=pose.leg[i];
                    Axis sole=o+r*leg.end.x+f*(leg.end.y+cycle.contact[i]);
                    float alpha=.409f*float(std::exp(-37.*cycle.clearance[i]-2.35*std::abs(cycle.ankleRoll[i])));
                    auto corner=[&](float x,float y){
                        Axis p=sole+r*(x*.137)+f*(y*.241);
                        p.z=land.meshHeight(p.x,p.y)+.015;
                        return Vertex{pt(p-eye),{0,0,1},{x,y,alpha},5.8125f};
                    };
                    auto a=corner(-1,-1),b=corner(1,-1),c=corner(1,1),d=corner(-1,1);
                    auto& glass=view->nearbyGlass;
                    glass.insert(glass.end(),{a,b,c,a,c,d});
                }
            }
            people->portrait(body,pose,kit);
            oval(neck+P{0,-.093f,-.073f},{.135f,.102f,.09f},coat*.81f,12);
            rod(neck+P{-.112f,-.049f,-.05f},neck+P{.112f,-.049f,-.05f},.061f,.058f,coat*1.08f,9);
            if(pack){
                const P bag{.189f,.22f,.231f};
                oval(hip+P{0,-.161f,.277f},{.151f,.115f,.222f},bag,13);
                oval(hip+P{0,-.236f,.223f},{.121f,.06f,.124f},bag*1.23f,10);
                oval(hip+P{0,-.176f,.43f},{.147f,.117f,.082f},bag*.91f,10);
                rod(hip+P{-.054f,-.268f,.404f},hip+P{.054f,-.268f,.404f},.009f,.009f,{.72f,.51f,.28f},7);
                oval(hip+P{.147f,-.157f,.176f},{.039f,.048f,.093f},{.39f,.496f,.533f},9);
            }
        }else{
            // Even the most distant silhouette uses the same joint samples.
            // Drop facets and small accessories, never change step frequency.
            bool tiny=range>245.;
            int sides=tiny?3:detail?6:4;
            rod(hip-up*.064f,chest-up*.044f,.155f,.197f,coat,sides);
            if(pack&&!tiny)rod(hip+P{0,-.155f,.064f},chest+P{0,-.176f,-.060f},.114f,.126f,dark*2.f);
            if(detail){
                body.head(pose.chest,pose.neck,pose.head,pose.turn,pose.tilt);
                skin=body.complexion()*(1.f/255.f);
                oval(chest-up*.059f,{.226f,.144f,.119f},coat);
                oval(hip-up*.026f,{.172f,.127f,.105f},jean);
                if(pack)oval(hip+P{0,-.189f,.242f},{.14f,.125f,.187f},dark*2.f);
            }else{
                P hair=brimmed?dark*1.51f:id%3==0?P{.52f,.41f,.27f}:P{.163f,.12f,.08f};
                rod(chest-up*.044f,neck,.192f,.073f,coat,sides);
                rod(neck,head+up*.049f,.076f,.105f,skin,sides);
                rod(head+up*.048f,head+up*.139f,.109f,.035f,hair,sides);
            }
            for(int i=0;i<2;++i){
                auto& leg=pose.leg[i];auto& arm=pose.arm[i];
                P knee=pt(leg.joint),ankle=pt(leg.end),shoulder=pt(arm.root),elbow=pt(arm.joint),hand=pt(arm.end);
                rod(pt(leg.root),knee,.093f,.068f,jean,sides);
                rod(knee,ankle,.069f,.048f,jean,sides);
                if(!tiny)boot(ankle,leg.toe);
                if(detail)oval(knee,{.069f,.073f,.074f},jean);
                rod(shoulder,elbow,.088f,.061f,coat,sides);
                rod(elbow,hand,.062f,.041f,coat,sides);
                if(portrait)body.fingers(arm.end,arm.along,arm.palm,i?1.:-1.,.91);
                else if(!tiny)rod(hand,hand+pt(arm.along)*.115f,.045f,.022f,skin);
                if(detail){
                    oval(shoulder,{.086f,.092f,.092f},coat,6);
                    oval(elbow,{.065f,.067f,.063f},coat,6);
                }
            }
        }
        if(detail&&pack)for(float d:{-1.f,1.f}){
            P anchor=chest+P{d*.116f,-.016f,-.012f};
            rod(anchor-P{0,.175f,.115f},anchor,.023f,.021f,dark*2.f,5);
            rod(anchor,anchor+P{0,.144f,-.134f},.021f,.019f,dark*2.f,5);
            rod(anchor+P{0,.144f,-.134f},hip+P{d*.103f,.124f,.115f},.019f,.016f,dark*2.f,5);
        }
        if(detail&&id%8==2)for(int i=0;i<2;i++){
            auto& arm=pose.arm[i];
            P grip=pt(arm.end+arm.along*.079);
            auto& foot=pose.leg[1-i];
            float x=i?.301f:-.301f,y=float(foot.end.y-.315);
            P tip{x,y,float(grade.level(x,y)+.017+cycle.clearance[1-i])};
            rod(grip+up*.048f,tip,.01f,.006f,jean,5);
        }
    }
};
}

#include "TrailUsers.hpp"
#include "Flock.hpp"
#include "Tractor.hpp"

// Step each bird on a fixed clock. Retain both ends of every interpolation
// interval for a complete replay. Never reset a flock just because the pilot
// paused, rewound or selected an inspection camera.
Life::Flock Life::advance(const Flock* prev,const Land& land,const Weather& wind,double t) {
    if(!prev)placeFlocks(land,wind);
    Flock next{};
    double dt=prev?.125:0.;
    for(int i=0;i<original;i++){
        auto &b=next[i];
        constexpr double release[][4]={
            {10479,4331,283,1.30},{10551,4341,281,.97},{10650,4290,274,.75},
            {10870,4200,258,5.14},{11150,4190,248,.73},{11300,4220,265,5.4},
            {11640,4240,267,1.03},{11990,4210,269,5.1},{12160,4060,261,4.9},{12570,3970,243,1.25}};
        constexpr double groups[][2]={{10440,4394},{11030,4270},{11637,4249},{12125,4064},
            {12615,3990},{13190,3824},{13700,3640},{10140,4327},{9655,4160},
            {15221,3585},{17945,3142},{20557,3407}};
        const auto& g=groups[std::max(0,i-10)/3];
        double x=g[0]+64.*std::sin(2.4*i),y=g[1]+32.*std::cos(.96*i);
        double homeZ=i<10?release[i][2]:land.height(x,y)+42.+22.*std::sin(4.1*i);
        double a[]={i<10?release[i][0]:x,i<10?release[i][1]:y,homeZ,i<10?release[i][3]:1.79*i};
        if(prev)b=(*prev)[i];else b={a[0],a[1],a[2],a[3],i==0?.39:-.2,0,0,0};
        auto w=wind.sample(land,b.x,b.y,b.z,t-dt);
        double h=land.height(b.x,b.y);
        double speed=13.2+1.44*std::cos(.48*t+3.3*i);
        double dx=a[0]-b.x,dy=a[1]-b.y;
        double target=std::atan2(dx-w.x*7,dy-w.y*7);
        double home=std::clamp((std::hypot(dx,dy)-40)/70.,0.,1.);
        double turn=.45*std::sin(.65*t+3.7*i+.42)+.16*std::sin(t*1.46+4.3*i);
        turn+=.42*std::sin(1.1*t+i)*std::clamp(w.z*.47,0.,1.);
        b.bank+=dt*3*(turn*(1-home)+home*.86*std::tanh(2*std::remainder(target-b.heading,tau))-b.bank);
        b.heading+=dt*9.81*std::tan(b.bank)/speed;
        // Look along the ground track before crossing a wooded shoulder.
        double vx=w.x+speed*std::sin(b.heading),vy=w.y+speed*std::cos(b.heading);
        double targetZ=std::max(h+25,a[2]-15);
        for(double ahead:{.55,1.25,2.}){
            double x=b.x+ahead*vx,y=b.y+ahead*vy;
            targetZ=std::max(targetZ,land.height(x,y)+land.cover(x,y,0)+6);
        }
        double flap=std::clamp((targetZ-b.z)*.18+.42-w.z*.77,0.,1.);
        b.power+=dt*3*(flap-b.power);
        double climb=w.z-1.03-.42*b.bank*b.bank+3.5*b.power-std::max(0.,b.z-a[2]-19)*.15;
        b.climb+=dt*3*(climb-b.climb);
        b.x+=dt*vx;
        b.y+=dt*vy;
        double floor=land.height(b.x,b.y)+std::max(4.,land.cover(b.x,b.y,0)+1.25);
        b.z=std::max(floor,b.z+b.climb*dt);
        b.vertical=w.z;
    }
    advanceFlocks(next,prev,land,wind,t,dt);
    return next;
}
namespace {
// Optional day parameters exist on W1. Compare them whenever they are present.
template<class T> auto sameDay(const T& a,const T& b,int)
    ->decltype(a.day==b.day){return a.day==b.day&&a.seed==b.seed&&a.epoch==b.epoch&&
        a.ordinal==b.ordinal&&a.forcingKey()==b.forcingKey()&&a.temperatureBias==b.temperatureBias&&a.mixingDepth==b.mixingDepth&&a.frontKm==b.frontKm&&a.shearMS==b.shearMS&&a.sunAnchor==b.sunAnchor&&a.cloudBaseMSL==b.cloudBaseMSL&&a.heating==b.heating&&a.moisture==b.moisture&&a.fieldSources==b.fieldSources;}
template<class T> bool sameDay(const T&,const T&,...){return true;}
}
void Life::update(Mesh& out,const Land& land,const Weather& wind,const Flight& pilot,double,Scene* view) {
    const double t=std::max(0.,pilot.time);
    const int tick=int(t*8);const double f=t*8-tick;
    if(memory.empty()||tick<first||terrain!=land.z.data()||conditions.speed!=wind.speed||
        conditions.from!=wind.from||conditions.thermal!=wind.thermal||
        conditions.turbulence!=wind.turbulence||!sameDay(conditions,wind,0)){
        first=0;memory.clear();conditions=wind;terrain=land.z.data();
        memory.push_back(advance(nullptr,land,wind,0));
    }
    while(first+int(memory.size())<=tick+1){
        memory.push_back(advance(&memory.back(),land,wind,.125*(first+memory.size())));
        if(memory.size()>1000){memory.pop_front();first++;}
    }
    auto mix=[&](double a,double b){return a+f*(b-a);};
    for(int i=0;i<birds;i++){
        const auto& a=memory[tick-first][i]; const auto& b=memory[tick-first+1][i];
        double x=mix(a.x,b.x),y=mix(a.y,b.y),z=mix(a.z,b.z);
        double dx=pilot.x-x,dy=pilot.y-y,dz=pilot.z-z;
        double distance2=dx*dx+dy*dy+dz*dz;
        if(distance2>1120.*1120.)continue;
        double heading=mix(a.heading,b.heading),bank=mix(a.bank,b.bank);
        float sx=std::sin(heading),cy=std::cos(heading);
        P fore=norm({sx,cy,float(mix(a.climb-a.vertical,b.climb-b.vertical)/13.2+.05)});
        P right=norm(P{cy,-sx,0}*std::cos(bank)-cross(P{cy,-sx,0},fore)*std::sin(bank));
        int species=i<original?0:homes[i-original].species;
        // Nominal wingspans in metres. Species order is crow, buzzard,
        // large gull, red kite, raven and jackdaw.
        constexpr float spans[]={.988f,1.203f,1.405f,1.85f,1.35f,.70f};
        constexpr float scatter[]={.051f,.072f,.086f,.096f,.131f,.028f};
        float size=(spans[species]+scatter[species]*std::sin(1.68f*i))/.975f;
        Body shape{out,{float(x),float(y),float(z)},right*size,fore*size,cross(right,fore)*size};
        constexpr float rates[]={4.2f,3.1f,3.2f,2.51f,3.55f,5.07f};
        float phase=std::fmod(t*(rates[species]+.18*std::cos(3.*i))*tau+i*.88,tau);
        float power=mix(a.power,b.power);
        // Short bouts separated by glides. Preserve a small wrist motion
        // even in soaring flight. Roll drives asymmetric wing incidence.
        float pause=.5f+.45f*std::sin(2.11*t+.93*i)+.17f*std::sin(1.89*t+1.2*i);
        float active=std::clamp((power-.45f*pause)*2.75f,0.f,1.f);
        float effort=.014f+std::sqrt(power)*(.10f+.87f*active*active*(3.f-2.f*active));
        float roll=std::clamp(float((b.bank-a.bank)*5.),-1.f,1.f);
        shape.bird(phase,effort,bank,species,float(std::sqrt(distance2)),roll);
    }
    groundStart=out.size();
    drawGround(out,land,{pilot.x,pilot.y,pilot.z},t,view);
}
void Life::drawGround(Mesh& out,const Land& land,Axis pilot,double t,Scene* view)const{
    workFields(work,land,pilot,t,out);
    for(size_t j=0;j<grazing.size();j++){
        P a=grazing[j];double d=std::hypot(pilot.x-a.x,pilot.y-a.y);
        if(d>830||land.cover(a.x,a.y,0)>.46)continue;
        float sx=std::sin(a.z),cy=std::cos(a.z);
        a.z=land.meshHeight(a.x,a.y);
        float ex=.5f*(land.meshHeight(a.x+1,a.y)-land.meshHeight(a.x-1,a.y));
        float ey=.5f*(land.meshHeight(a.x,a.y+1)-land.meshHeight(a.x,a.y-1));
        if(ex*ex+ey*ey>.245*.245)continue;
        float size=.92f+.14f*std::cos(2.31f*j);
        P fore=norm({sx,cy,sx*ex+cy*ey}),right=norm({cy,-sx,cy*ex-sx*ey});
        Body animal{out,a,right*size,fore*size,cross(right,fore)*size};
        if(d<350)animal.cow(t,int(j),d<145);
        else animal.rod({0,-.91f,1.01f},{0,1.01f,.902f},.403f,.344f,j%4==1?P{.57f,.32f,.181f}:P{.24f,.2f,.17f},5);
    }
    // Three original pairs plus walkers on distinct, tagged rights of way.
    // Different parties and both members of a pair can cross a bend at
    // different times. The dog samples its own point ahead on the same path.
    for(int i=0;i<6+int(2*paths.size());i++){
        int j=i/2;
        const Path* route=j<3?nullptr:&paths[j-3];
        if(route&&j%3==1&&i%2)continue;
        const auto& path=route?route->points:walks[j];
        if(path.size()<2||path.back().z<2.)continue;
        constexpr double start[]={.91,.55,.965};
        double len=path.back().z;
        double speed=route?1.14+.18*std::sin(j*2.65)+(route->surface==4?.14:0.):1.02+.14*j;
        double offset=route?.11+.78*std::fmod(j*.618034,1.)+(j%2):start[j];
        double distance=t*speed;
        double step=offset*len+distance+(i%2)*(2.1+.15*(j%10));
        double where=pathmotion::along(step,len);
        auto centre=pathmotion::pointOn(path,where);
        double d=std::hypot(centre.x-pilot.x,centre.y-pilot.y);
        if(d>720.)continue;
        auto walk=pathmotion::onTrail(path,step);
        auto feet=walk.point;
        feet.z=land.meshHeight(feet.x,feet.y);
        auto slope=[&](Axis p,Axis dir){
            Axis a=p-dir*.39,b=p+dir*.39;
            return std::clamp((land.meshHeight(b.x,b.y)-land.meshHeight(a.x,a.y))/.78,-.39,.39);
        };
        Axis sun=view?Axis{view->cam.sun.x,view->cam.sun.y,view->cam.sun.z}:Axis{.7874,-.4843,.3817};
        if(!(i%2)&&j%3==0&&d<350.){
            // The pace change is the derivative of this same lead distance.
            // Keep phase continuous on both legs of the out-and-back walk.
            double lead=1.076+std::min(.26,.139+.016*(j%10))*std::sin(.73*t+j)+.067*(j%10);
            auto pet=pathmotion::onTrail(path,step+lead);
            auto lateral=route&&route->kind==1?.214:.365;
            Axis right{pet.dir.y,-pet.dir.x,0};
            auto dog=pet.point+right*(lateral*pet.clear);
            dog.z=land.meshHeight(dog.x,dog.y);
            pet.dir.z=slope(dog,pet.dir);
            Life::companion(out,dog,pet.dir,distance+lead,t,j/3,1.,slope(dog,right),sun,view);
        }
        Axis fore=walk.dir,right{fore.y,-fore.x,0};
        // The gaze follows a low glider. Keep the gait aligned with the
        // path and let the walker lose interest once it passes behind.
        double look=!(i%2)&&j%2==0?std::clamp((215.-d)/45.,0.,1.):0.;
        Axis to=Axis{pilot.x-feet.x,pilot.y-feet.y,0.}.unit();
        double along=to.dot(fore);
        look*=std::clamp((along+.85)*2.,0.,1.)*std::clamp((290.-(pilot.z-feet.z))/110.,0.,1.);
        double yaw=look*std::clamp(std::atan2(to.dot(right),along),-1.27,1.27);
        double chin=look*std::clamp(std::atan2(pilot.z-feet.z,d),.04,.85);
        double scale=1.+.034*std::sin(2.19*i);
        double range=std::hypot(d,pilot.z-feet.z);
        auto gait=pathmotion::pace(distance,speed,scale,i);
        pathmotion::Slope grade{slope(feet,fore),slope(feet,right)};
        Body actor{out,airside::point(feet),airside::point(right*scale),
                   airside::point(fore*scale),up*float(scale),airside::point(sun)};
        actor.walker(gait,i,look,chin,yaw,range,grade,nearby(view,feet),view);
    }
}
