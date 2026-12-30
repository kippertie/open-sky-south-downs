#include "Life.hpp"
#include "Solar.hpp"
#include "FieldSurvey.hpp"
#include "AirModels.hpp"
#include "Scene.hpp"
#include "ClubDetail.hpp"
#include "PathTrot.hpp"
#include "TrailAppearance.hpp"
#include "TrailMotion.hpp"
#include "TrailHorse.hpp"
#include "TrailDog.hpp"
#include "TrailExhibit.hpp"
#include "Elements.hpp"
#include "FieldSurface.hpp"
namespace reach {
#include "XCPageHeight.hpp"
}
#include "HerdActivity.hpp"
#include "BirdShape.hpp"
bool Scene::loadPastures(const std::string& root){
    pastures.reset();
    std::string path=root+"/Activity/Herds.bin";
    if(::access(path.c_str(),F_OK)<0)return errno==ENOENT;
    auto index=std::make_shared<grazing::Farm>();
    if(!index->open(path))return false;
    std::fprintf(stderr,"Pastures: %u outdoor animal positions\n",index->count);
    pastures=std::move(index);
    return true;
}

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
bool relativeTrail(const Scene* view,Axis feet){
    return view&&!RangeGrid::original(feet.x,feet.y)&&std::max(std::abs(feet.x),std::abs(feet.y))>32000.&&
           resolves(view,feet,182.);
}

// Local geometry is transformed once at emission to minimise positional error.
struct Body {
    Mesh& m;
    P origin,right,fore,top;
    P lightDir{.7874f,-.4843f,.3817f};
    float material=1.f;
    Life::Support* support=nullptr;
    P rotate(P p){return right*p.x+fore*p.y+top*p.z;}
    P prelight(P c,P q)const{
        // Match the warm sun and cool skylight used on the built landscape.
        // Shade at vertices so shoulders, muzzles and the curved wings have
        // volume in both the software and Metal paths.
        float light=std::max(0.f,lightDir.x*q.x+lightDir.y*q.y+lightDir.z*q.z);
        float fill=.78f+.14f*q.z;
        return {c.x*(fill+.45f*light),c.y*(fill+.41f*light),c.z*(fill+.041f+.33f*light)};
    }
    void v(P a,P n,P c){
        P q=norm(rotate(n));
        m.push_back({origin+rotate(a),q,material==elements::closeFleeceTag()?c:prelight(c,q),material});
    }
    void finishTrail(size_t start){
        if(material!=elements::closeWingTag())return;
        // Crew heads and garments emit their own materials. Keep the
        // cloth BRDF and bake the near skin and eyewear in the same light
        // as the prelit gear. The legacy textured crew use absolute space.
        for(size_t k=start;k<m.size();++k){
            auto& v=m[k];
            if(v.kind==elements::closeWingTag()||v.kind==elements::closeFleeceTag())continue;
            if(v.kind==launchview::Crew::cloth)v.kind=elements::closeFleeceTag();
            else{v.c=prelight(v.c,v.n);v.kind=elements::closeWingTag();}
        }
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
    #include "FootpathDog.hpp"
    launchview::Crew character(int id,bool close){
        airside::Frame frame{airside::xyz(origin)};
        frame.r=airside::xyz(right);frame.f=airside::xyz(fore);frame.u=airside::xyz(top);
        airside::Shape shape{m,frame,airside::xyz(lightDir)};shape.enamel=true;
        return {shape,id%20,close};
    }
    #include "TrailWardrobe.hpp"
    #include "TrailLimbs.hpp"
    // The lowest and foremost points follow pathmotion::outline, so
    // heel strike and the roll onto the toe agree with the motion solve.
    void boot(P ankle,double toeAngle,const trailfit::Outfit& kit,double across,int detail){
        const float c=std::cos(toeAngle),s=std::sin(toeAngle);
        const bool run=kit.role==trailfit::Runner;
        const bool walking=kit.role==trailfit::Summer||kit.role==trailfit::Junior||run;
        const float breadth=run?.898f:kit.role==trailfit::Junior?.916f:1.f;
        auto shoe=[&](float x,float y,float z){
            const auto dx=x*breadth;
            return ankle+P{dx,y*c+z*s,z*c-y*s+dx*float(across)};
        };
        const auto rubber=kit.boots*.514f;
        const auto pad=run?trailfit::mix(kit.trim,{.79f,.808f,.798f},.791):kit.boots*1.27f;
        const auto fabric=run?trailfit::mix(kit.trim,kit.jacket,.371):kit.boots;
        if(!detail){
            auto side=[&](float k){
                const auto a=shoe(k*.041f,-.058f,-.089f),b=shoe(k*.051f,.117f,-.089f);
                const auto d=shoe(k*.042f,.184f,-.051f),e=shoe(k*.039f,-.049f,.018f);
                trailPatch(a,b,d,e,fabric,{k,0,0});
            };
            for(float k:{-1.f,1.f})side(k);
            auto span=[&](float y,float z,float y2,float z2,float h,float b,P normal,P dye){
                trailPatch(shoe(-h,y,z),shoe(h,y,z),shoe(b,y2,z2),shoe(-b,y2,z2),dye,normal);
            };
            span(-.049f,.018f,.184f,-.051f,.039f,.042f,{0,s,c},fabric);
            span(-.058f,-.089f,-.049f,.018f,.041f,.039f,{0,-c,s},rubber);
            span(.117f,-.089f,-.058f,-.089f,.051f,.041f,{0,-s,-c},rubber);
            span(.184f,-.051f,.117f,-.089f,.042f,.051f,{0,c,-s},rubber);
            return;
        }
        struct Cross {float y,width,bottom,peak;};
        const Cross cut[]={{-.076f,.021f,-.064f,-.004f},
                           {-.058f,.041f,-.089f,walking?.003f:.043f},
                           {-.013f,.049f,-.089f,walking?.017f:.047f},
                           {.034f,.047f,-.089f,walking?.012f:.039f},
                           {.082f,.053f,-.089f,run?-.022f:-.007f},
                           {.117f,.055f,-.089f,-.031f},
                           {.164f,.044f,-.081f,-.036f},
                           {.188f,.02f,-.058f,-.041f}};
        auto section=[&](int i,int j){
            auto [y,w,b,t]=cut[i];
            const float half=w*(j<=2?1.f:.894f),h=std::min(b+(run?.027f:.022f),t-.005f);
            switch(j){
                case 0:return shoe(-half*.944f,y,b);
                case 1:return shoe(half*.944f,y,b);
                case 2:return shoe(half,y,h);
                case 3:return shoe(half*.91f,y,h+(t-h)*.78f);
                case 4:return shoe(0,y,t);
                case 5:return shoe(-half*.91f,y,h+(t-h)*.78f);
                default:return shoe(-w,y,h);
            }
        };
        constexpr int count=int(std::size(cut));
        int last=0;
        for(int i=1;i<count;++i){
            if(detail<2&&(i==2||i==4||i==6))continue;
            for(int j=0;j<7;++j){
                int k=(j+1)%7;
                const float a=j==0?-1.f:j==1||j==5?0.f:j==2||j==4?.41f:1.f;
                const auto face=P{j<1?0.f:j<4?1.f:-1.f,a*s,a*c};
                const auto dye=j==0?rubber:j==1||j==6?pad:
                               i==1||i==7?rubber:j==3||j==4?fabric:fabric*.814f;
                trailPatch(section(last,j),section(last,k),section(i,k),section(i,j),dye,face);
            }
            last=i;
        }
        for(int i:{0,count-1})for(int j=1;j<6;j++){
            const auto face=P{0,c,-s}*(i?1.f:-1.f);
            trailTri(section(i,0),section(i,j),section(i,j+1),rubber,face);
        }
        if(detail==2){
            const auto lace=run?pad:trailfit::mix(kit.trim,pad,.74f);
            for(int i=0;i<4;++i){
                float y=.034f+.016f*i,t=(walking?.011f:.034f)-(walking?.011f:.014f)*i;
                for(float k:{-1.f,1.f})rod(shoe(-.024f*k,y,t-.004f),shoe(.024f*k,y+.014f,t-.013f),
                                          .0026f,.0022f,lace,4);
            }
            for(float k:{-1.f,1.f})
                rod(shoe(k*.044f,-.036f,-.031f),shoe(k*.05f,.004f,-.011f),
                    .005f,.007f,run?kit.jacket:pad,4);
        }
    }
    void walker(pathmotion::Pace pace,int id,float look,float chin,float yaw,double range,
                pathmotion::Slope grade,const launchview::Wardrobe* people,Scene* view=nullptr,
                const trailfit::Outfit* planned=nullptr,P* rightHand=nullptr,bool running=false) {
        using namespace trailfit;
        const auto seed=seedOf(id);
        const auto outfit=planned?*planned:wardrobe(seed,chooseRole(seed,1.26,
            view?view->atmosphere.ordinal:172,view?view->atmosphere.moisture:0.));
        const int level=range<43.?2:range<111.?1:0;
        const bool closeFace=range<15.;
        const bool scan=people&&people->ready&&!outfit.shorts&&!outfit.shortSleeve&&
                        !outfit.waxed&&!outfit.hood&&outfit.role!=Runner&&outfit.role!=Junior;
        auto body=character(int(seed%192331u),closeFace||scan);
        const auto skin=body.complexion()*(1.f/255.f);
        launchview::Clothes clothing{body.style,outfit.jacket*255.f,outfit.trousers*255.f};
        const auto& shoes=pathmotion::soles(scan?people:nullptr,scan?people->modelIndex(clothing):0);
        auto cycle=running?jog(pace,chin,yaw,grade,shoes):pathmotion::walk(pace,chin,yaw,grade,shoes);
        auto& pose=cycle.pose;
        const auto fit=proportions(outfit,seed);
        if(!scan)fitArms(pose,fit,running);
        if(look>0.f&&!outfit.poles&&outfit.role!=Runner){
            auto& arm=pose.arm[1];
            // Sweep across the shoulder with a half-beat of wrist lag.
            // The existing two-bone solve preserves both segment lengths.
            const double u=look,wave=.112*std::sin(2.*tau*pace.phase+.47);
            const Axis end{.32+wave,.154,pose.neck.z+.217-.23*std::abs(wave)};
            const Axis elbow=launchview::joint(arm.root,end,.311,.262,{1.45,-.78,-.62});
            arm.joint=launchview::mix(arm.joint,elbow,u)+Axis{.09,.09,0}*(4.*u*(1.-u));
            arm.joint=arm.root+(arm.joint-arm.root).unit()*.311;
            const Axis hand=launchview::mix(arm.end,end,u)+Axis{.132,.132,0}*(4.*u*(1.-u));
            arm.end=arm.joint+(hand-arm.joint).unit()*.262;
            arm.along=launchview::mix((arm.end-arm.joint).unit(),{.40*std::sin(2.*tau*pace.phase+.13),.065,.94},u).unit();
            arm.palm=launchview::mix(arm.palm,{-.23,1.,.05},u);
        }
        Pole poles[2]{};
        if(outfit.poles)for(int i=0;i<2;++i)poles[i]=pole(cycle,pace,grade,i);
        auto pt=[](Axis x){return airside::point(x);};
        if(rightHand){
            holdLine(pose,pace.phase);
            *rightHand=rotate(pt(pose.arm[1].end+pose.arm[1].along*.055));
        }
        const P hip=pt(pose.hip),chest=pt(pose.chest),neck=pt(pose.neck),head=pt(pose.head);
        P hatCentre=head;
        if(support){
            for(int i=0;i<2;i++){
                const auto& leg=pose.leg[i];
                const auto gain=.54*std::exp(-32.*cycle.clearance[i]-1.93*std::abs(cycle.ankleRoll[i]));
                support->add(leg.end.x,leg.end.y+cycle.contact[i],.105,.231,gain,top.z);
            }
            support->add(hip.x,hip.y,.292,.371,.079,top.z);
        }else if(view&&range<72.){
                const Land& land=view->land;
                const Axis eye=airside::xyz(view->cam.eye);
                Axis o=airside::xyz(origin);
                const Axis r=airside::xyz(right),f=airside::xyz(fore);
                if(material==elements::closeWingTag())o=o+eye;
                for(int i=0;i<2;++i){
                    const auto& leg=pose.leg[i];
                    const Axis sole=o+r*leg.end.x+f*(leg.end.y+cycle.contact[i]);
                    const float alpha=.409f*float(std::exp(-37.*cycle.clearance[i]-2.35*std::abs(cycle.ankleRoll[i])));
                    const auto corner=[&](float x,float y){
                        Axis p=sole+r*(x*.137)+f*(y*.241);
                        p.z=land.meshHeight(p.x,p.y)+.015;
                        return Vertex{pt(p-eye),{0,0,1},{x,y,alpha},5.8125f};
                    };
                    const auto a=corner(-1,-1),b=corner(1,-1),c=corner(1,1),d=corner(-1,1);
                    auto& glass=view->nearbyGlass;
                    glass.insert(glass.end(),{a,b,c,a,c,d});
                }
        }
        if(scan){
            people->portrait(body,pose,clothing);
        }else{
            const auto baseMaterial=material;
            if(baseMaterial==elements::closeWingTag())material=elements::closeFleeceTag();
            trailTorso(hip,chest,neck,outfit,seed,level);
            material=baseMaterial;
            if(level==2){
                rod(neck-up*.051f,head+up*.013f,.055f,.053f,skin,8);
                hatCentre=trailFace(body,pose,outfit,seed);
            }else{
                constexpr P hair[]={{.249f,.185f,.155f},{.497f,.456f,.431f},{.31f,.189f,.125f},
                                    {.149f,.138f,.119f},{.174f,.143f,.137f}};
                int style=body.style%5;
                auto cap=hair[outfit.role==Junior&&style==1?2:style];
                const bool hat=outfit.hat!=Uncovered;
                const float k=fit.head;
                if(level){
                    P f{float(std::sin(pose.turn)),float(std::cos(pose.turn)),0};
                    rod(neck-up*.054f,head,.052f,.051f,skin,5);
                    oval(head+f*.007f,{.076f*k,.091f,.106f},skin,7);
                    oval(head+up*.052f-f*.014f,{.083f*k,.102f,.078f},cap,6);
                    if(style==2&&outfit.hat!=ShellHood)
                        rod(head-f*.094f+up*.028f,head-f*.145f-up*.142f,.029f,.016f,cap,5);
                }else{
                    const auto top=hat?trailfit::mix(outfit.trim,outfit.jacket,.563):cap;
                    rod(neck-up*.044f,head+up*.034f,.058f,.087f*k,skin,4);
                    rod(head+up*.029f,head+up*.127f,(hat?.112f:.093f)*k,hat?.083f:.055f,top,5);
                    if(outfit.hat==WalkingCap||outfit.hat==BucketHat)
                        trailPanel(head+P{0,.106f,.04f},{.091f,0,0},{0,.071f,-.012f},top);
                }
            }
            if(level){
                oval(hip-up*.029f,{fit.pelvis,.121f*fit.leg,.102f},outfit.trousers,level>1?10:6);
                if(outfit.hood&&outfit.hat!=ShellHood)
                    oval(neck+P{0,-.089f,-.061f},{.124f,.097f,.084f},outfit.jacket*.84f,level>1?10:7);
            }
            for(int i=0;i<2;++i){
                const auto& leg=pose.leg[i];
                const auto& arm=pose.arm[i];
                const P knee=pt(leg.joint),ankle=pt(leg.end),shoulder=pt(arm.root),elbow=pt(arm.joint),hand=pt(arm.end);
                const P upper=pt(leg.root);
                const float s=i?1.f:-1.f;
                trailLeg(upper,knee,ankle,s,fit,outfit,skin,level);
                trailArm(shoulder,elbow,hand,s,fit,outfit,skin,level);
                boot(ankle,leg.toe,outfit,grade.across,level);
                const bool gripping=outfit.poles||running||(rightHand&&i==1);
                if(closeFace&&!outfit.gloves){
                    // Under a palm's width on screen the small hand mesh
                    // keeps the thumb and curled fingertips at a lower cost.
                    body.close=range<6.5;
                    const auto axis=(arm.end-arm.joint).unit();
                    const auto hold=outfit.poles?launchview::Crew::Hold::Radio:gripping?launchview::Crew::Hold::Support:launchview::Crew::Hold::Rest;
                    const double size=outfit.role==Junior?.839:outfit.poles?.926:.908;
                    body.fingers(arm.end,arm.along,arm.palm,s,size,hold,axis,gripping?1.22:.379);
                }else{
                    auto palm=outfit.gloves?outfit.buckle:skin;
                    P direction=pt(arm.along);
                    if(outfit.poles)direction=norm(pt(poles[i].grip-arm.end));
                    const P knuckle=hand+direction*(gripping?.079f:.105f);
                    rod(hand,knuckle,.031f,.037f,palm,level?5:3);
                    if(level&&outfit.poles){
                        oval(knuckle,{.042f,.041f,.043f},palm,6);
                    }else if(level)rod(knuckle,knuckle+direction*(gripping?.018f:.036f)+pt(arm.palm)*.026f,
                                 .037f,.021f,palm,5);
                }
            }
        }
        {
            const auto baseMaterial=material;
            if(baseMaterial==elements::closeWingTag())material=elements::closeFleeceTag();
            if(level)trailHat(hatCentre,pose.turn,pose.tilt,outfit,seed,level);
            trailBackpack(hip,chest,outfit,seed,level);
            material=baseMaterial;
        }
        if(outfit.poles)for(int i=0;i<2;++i){
            if(level)trailStock(poles[i],outfit,level);
            else rod(pt(poles[i].tip),pt(poles[i].grip),.01f,.013f,outfit.buckle,3);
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
        if(view&&!resolves(view,{x,y,z-.9},1310.))continue;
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

        constexpr float rates[]={4.2f,3.1f,3.2f,2.51f,3.55f,5.07f};
        float phase=std::fmod(t*(rates[species]+.18*std::cos(3.*i))*tau+i*.88,tau);
        float power=mix(a.power,b.power);
        // Short bouts separated by glides. Preserve a small wrist motion
        // even in soaring flight. Roll drives asymmetric wing incidence.
        float pause=.5f+.45f*std::sin(2.11*t+.93*i)+.17f*std::sin(1.89*t+1.2*i);
        float active=std::clamp((power-.45f*pause)*2.75f,0.f,1.f);
        float effort=.014f+std::sqrt(power)*(.10f+.87f*active*active*(3.f-2.f*active));
        float roll=std::clamp(float((b.bank-a.bank)*5.),-1.f,1.f);
        activity::birds::resident(out,view,{x,y,z},airside::xyz(fore),airside::xyz(right),
            size,std::sqrt(distance2),species,i,wind.ordinal,phase,effort,roll,bank);
    }
    groundStart=out.size();
    drawGround(out,land,{pilot.x,pilot.y,pilot.z},t,view);
}
void Life::drawGround(Mesh& out,const Land& land,Axis pilot,double t,Scene* view)const{
    workFields(work,land,pilot,t,out);
    if(view&&view->pastures)view->pastures->draw(*view,out,t,grazing);
    const ::grazing::Date day(t+(view?view->atmosphere.epoch:0.),view?view->atmosphere.ordinal:172,
                              view?view->cam.sun.z:1.);
    // Preserve the hand-selected positions in the Downs, using the same
    // breeds and anatomy as the country dataset. Also covers older scenery
    // packs without the national pasture file.
    auto localCow=[&](P position,P fore,P right,int style,double d){
        using namespace ::grazing;
        constexpr uint8_t coat[]={Galloway,Hereford,RedPoll,Angus,Angus,Hereford,Angus,Charolais};
        int index=style&7;
        Head h{0,0,0,coat[index],0,uint8_t(style)};
        ::grazing::Life cow(h,scramble(uint32_t(style)+133705u),day,1.,position.x,position.y,d);
        V up=axis(cross(right,fore)).unit();
        V f=axis(fore).unit();
        V p=axis(position)-up*(.011*cow.size);
        double range=d*(view?std::clamp(double(view->cam.tanH)/.81,.32,1.347):1.);
        int detail=range<24.?4:range<54.?3:range<158.?2:range<471.?1:0;
        if(view)drawAnimal(out,cow,{p-axis(view->cam.eye),f,up.cross(f).unit(),up,elements::closeFleeceTag()},detail);
        else drawAnimal(out,cow,{p,f,up.cross(f).unit(),up},detail);
    };
    for(size_t j=0;j<grazing.size();j++){
        P a=grazing[j];double d=std::hypot(pilot.x-a.x,pilot.y-a.y);
        if(d>830||land.cover(a.x,a.y,0)>.46)continue;
        float sx=std::sin(a.z),cy=std::cos(a.z);
        a.z=land.meshHeight(a.x,a.y);
        float ex=.5f*(land.meshHeight(a.x+1,a.y)-land.meshHeight(a.x-1,a.y));
        float ey=.5f*(land.meshHeight(a.x,a.y+1)-land.meshHeight(a.x,a.y-1));
        if(ex*ex+ey*ey>.245*.245)continue;
        d=std::hypot(d,pilot.z-a.z);
        P fore=norm({sx,cy,sx*ex+cy*ey}),right=norm({cy,-sx,cy*ex-sx*ey});
        localCow(a,fore,right,int(j),d);
    }
    if(view)for(const auto& it:view->district.cache){
        if(!it||it->core)continue;
        const auto& tile=*it;
        double dx=std::max(0.,std::abs(pilot.x-(tile.x+300)) - 300.);
        double dy=std::max(0.,std::abs(pilot.y-(tile.y+300)) - 300.);
        double r2=dx*dx+dy*dy;
        if(r2>2030.*2030.)continue;
        if(!tile.work.empty())workFields(tile.work,land,pilot,t,out,&tile);
        if(r2>830.*830.)continue;
        auto floor=[&](double x,double y){return fieldroll::floorAt(tile,x,y,land);};
        if(!view->pastures)for(size_t j=0;j<tile.grazing.size();++j){
            P a=tile.grazing[j];
            float sx=std::sin(a.z),cy=std::cos(a.z);
            a.z=floor(a.x,a.y);
            double d=std::hypot(std::hypot(pilot.x-a.x,pilot.y-a.y),pilot.z-a.z);
            if(d>830)continue;
            float ex=.5f*(floor(a.x+1,a.y)-floor(a.x-1,a.y));
            float ey=.5f*(floor(a.x,a.y+1)-floor(a.x,a.y-1));
            if(ex*ex+ey*ey>.245f*.245f)continue;
            P fore=norm({sx,cy,sx*ex+cy*ey}),right=norm({cy,-sx,cy*ex-sx*ey});
            localCow(a,fore,right,int(j)+tile.id%1000,d);
        }
        if(tile.walk.size()<2||r2>565.*565.)continue;
        auto& path=tile.walk;
        double speed=1.26+.18*std::sin(tile.id*2.65);
        double phase=fieldwork::fraction(tile.id+9)*path.back().z*2;
        Axis sun{view->cam.sun.x,view->cam.sun.y,view->cam.sun.z};
        auto grade=[&](Axis p,Axis d){
            Axis a=p-d*.39,b=p+d*.39;
            return std::clamp((floor(b.x,b.y)-floor(a.x,a.y))/.78,-.39,.39);
        };
        for(int i=0;i<1+(tile.id%3==0);++i){
            double dist=speed*t+2.39*i;
            auto actor=pathmotion::onTrail(path,phase+dist);
            Axis feet=actor.point,fore=actor.dir,right{fore.y,-fore.x,0};
            feet.z=floor(feet.x,feet.y)+.043;
            double d=(feet-pilot).length();
            if(d>565.)continue;
            int style=(tile.id%49)*2+i;
            double scale=.98+.041*std::sin(2.19*style);
            auto gait=pathmotion::pace(dist,speed,scale,style);
            pathmotion::Slope slope{grade(feet,fore),grade(feet,right)};
            const bool relative=relativeTrail(view,feet);
            const Axis anchor=relative?feet-airside::xyz(view->cam.eye):feet;
            const auto before=out.size();
            Body person{out,airside::point(anchor),airside::point(right*scale),
                airside::point(fore*scale),up*float(scale),airside::point(sun),
                relative?elements::closeWingTag():1.f};
            person.walker(gait,style,0.,0.,0.,d,slope,relative?nullptr:nearby(view,feet),view);
            person.finishTrail(before);
            if(i||tile.id%5)continue;
            const auto breed=trailfit::dogBreed(style);
            const double lead=1.10+trailfit::breeds[breed].back*.49+.161*std::sin(.73*t+style);
            auto pet=pathmotion::onTrail(path,phase+dist+lead);
            Axis side{pet.dir.y,-pet.dir.x,0},dog=pet.point+side*(.24*pet.clear);
            dog.z=floor(dog.x,dog.y)+.04;pet.dir.z=grade(dog,pet.dir);
            Life::companion(out,dog,pet.dir,dist+lead,t,style,1.,grade(dog,side),sun,view);
        }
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
            const auto breed=trailfit::dogBreed(j/3);
            double lead=.961+trailfit::breeds[breed].back*.47+
                        std::min(.26,.139+.016*(j%10))*std::sin(.73*t+j)+.067*(j%10);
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
        const bool relative=relativeTrail(view,feet);
        const Axis anchor=relative?feet-airside::xyz(view->cam.eye):feet;
        const auto before=out.size();
        Body actor{out,airside::point(anchor),airside::point(right*scale),
                   airside::point(fore*scale),up*float(scale),airside::point(sun),
                   relative?elements::closeWingTag():1.f};
        actor.walker(gait,i,look,chin,yaw,range,grade,relative?nullptr:nearby(view,feet),view);
        actor.finishTrail(before);
    }
}
