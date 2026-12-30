#include "TrailExhibit.hpp"
#include "TrailMotion.hpp"
#include "TrailHorse.hpp"
#include "TrailDog.hpp"
#include "Life.hpp"
#include "Scene.hpp"
#include "Elements.hpp"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace {
void expect(bool good,const char* reason){
    if(!good)throw std::runtime_error(reason);
}
bool same(const Mesh& a,const Mesh& b){
    return a.size()==b.size()&&(a.empty()||!std::memcmp(a.data(),b.data(),a.size()*sizeof(Vertex)));
}
void geometry(const Mesh& a){
    expect(!a.empty()&&a.size()%3==0,"triangle-list topology");
    for(const auto& v:a){
        expect(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z+v.c.x+v.c.y+v.c.z+v.kind),
               "finite coordinates, normals and colour");
        const auto n=v.n.x*v.n.x+v.n.y*v.n.y+v.n.z*v.n.z;
        expect(n>.915f&&n<1.045f,"unit surface normals");
    }
}
void exhibits(){
    constexpr int count=int(std::size(trailshow::walks)),offset=trailshow::canineOffset,
                  stop=offset+int(std::size(trailshow::dogs));
    constexpr uint32_t seeds[]={217u,5411u,51573u};
    Mesh first,next;
    size_t tested=0,total=0,peakHuman=0,peakDog=0;
    const auto t0=std::chrono::steady_clock::now();
    for(int i=0;i<stop;++i){
        if(i>=count&&i<offset)continue;
        const bool canine=i>=offset;
        const auto name=(canine?trailshow::dogs[i-offset]:trailshow::walks[i]).id;
        const size_t budget=i==10?86000:i==9?47000:canine?19500:35000;
        size_t peak=0;
        float low=10.f,high=-10.f;
        bool moves=false;
        for(const auto seed:seeds){
            first.clear();
            expect(trailshow::draw(first,i,seed,.25),"registered gallery variant");
            expect(first.size()>400,"gallery tessellation floor");
            for(int step=0;step<29;++step){
                next.clear();
                expect(trailshow::draw(next,i,seed,step/29.),"exhibit pose");
                geometry(next);
                for(const auto& v:next){
                    low=std::min(low,v.p.z);
                    high=std::max(high,v.p.z);
                }
                peak=std::max(peak,next.size());
                total+=next.size();
                moves|=!same(first,next);
            }
            next.clear();
            expect(trailshow::draw(next,i,seed,1.25)&&same(first,next),"phase repeats exactly");
            next.clear();
            expect(trailshow::draw(next,i,seed,.25)&&same(first,next),"seek is deterministic");
        }
        std::printf("%2d %-19s max %5zu z=[% .4f, %.3f]\n",i,name,peak,low,high);
        expect(low>-.115f&&high<(canine?1.12f:3.21f),"ground contact and vertical envelope");
        expect(moves,"visible motion in the sample");
        expect(peak<budget,"gallery tessellation budget through the stride");
        next.clear();first.clear();
        expect(trailshow::draw(first,i,seeds[0],.25)&&trailshow::draw(next,i,seeds[1],.25)&&!same(first,next),
               "seed changes appearance");
        if(canine)peakDog=std::max(peakDog,peak);else peakHuman=std::max(peakHuman,peak);
        ++tested;
    }
    const auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
    expect(!trailshow::draw(next,-1,1,.1)&&!trailshow::draw(next,count,1,.1)&&!trailshow::draw(next,stop,1,.1)&&
           !trailshow::draw(next,1,1,std::numeric_limits<double>::quiet_NaN()),"invalid pose and ID");
    std::printf("%zu exhibits, %zu inspected vertices, thorough gallery sampling %.2f s, maxima %zu and %zu\n",
                tested,total,seconds,peakHuman,peakDog);
}

void feetAndPoles(){
    using namespace pathmotion;
    constexpr Slope slopes[]={{},{.14,.075},{-.24,-.11},{.39,.27},{-.39,-.33}};
    const auto& shoes=soles(nullptr,0);
    double shoeError=0.,poleMin=2.,poleMax=0.,stanceSlip=0.;
    for(auto slope:slopes)for(int i=0;i<200;++i){
        const double phase=i*.005;
        for(bool run:{false,true}){
            const Pace pace{phase,run?1.91:1.23,false};
            auto h=run?trailfit::jog(pace,0.,0.,slope,shoes):walk(pace,0.,0.,slope,shoes);
            const auto profile=trailfit::wardrobe(i,run?trailfit::Runner:trailfit::Poles);
            const auto fit=trailfit::proportions(profile,i);
            trailfit::fitArms(h.pose,fit,run);
            for(int j=0;j<2;++j){
                const auto f=h.pose.leg[j];
                double depth=5.;
                for(const auto v:outline){
                    const double y=f.end.y+v.y*cos(f.toe)+v.z*sin(f.toe);
                    const double z=f.end.z+v.z*cos(f.toe)-v.y*sin(f.toe);
                    depth=std::min(depth,z-slope.level(f.end.x,y));
                }
                if(h.u[j]<(run?.397:stance))
                    shoeError=std::max(shoeError,std::abs(depth));
                else expect(depth>-.018,"swing sole clears actual grade");
                auto pole=trailfit::pole(h,pace,slope,j);
                const auto& arm=h.pose.arm[j];
                expect(std::abs((arm.joint-arm.root).length()-.311)<.00001,"upper arm length");
                expect(std::abs((arm.end-arm.joint).length()-.262)<.00001,"forearm length");
                expect((pole.grip-arm.end).length()<.084,"handle inside palm");
                const double length=(pole.grip-pole.tip).length();
                poleMin=std::min(length,poleMin);poleMax=std::max(length,poleMax);
                if(pole.planted){
                    const auto dt=.0001;
                    auto pose=run?trailfit::jog({phase+dt,pace.length,false},0.,0.,slope,shoes):
                                   walk({phase+dt,pace.length,false},0.,0.,slope,shoes);
                    trailfit::fitArms(pose.pose,fit,run);
                    const auto q=trailfit::pole(pose,{phase+dt,pace.length,false},slope,j);
                    if(q.planted&&std::abs(q.tip.y-pole.tip.y)<.9)
                        stanceSlip=std::max(stanceSlip,std::abs(q.tip.y-pole.tip.y+dt*pace.length));
                    expect(std::abs(pole.tip.z-slope.level(pole.tip.x,pole.tip.y)-.011)<.00001,
                           "planted poles share the path grade");
                }
            }
        }
    }
    std::printf("Sole contact %.1f mm, pole lengths %.3f–%.3f m, planted tip drift %.5f mm\n",
                shoeError*1000.,poleMin,poleMax,stanceSlip*1000.);
    expect(shoeError<.019,"support envelope on grades up to 39%");
    expect(poleMin>.94&&poleMax<1.27,"ergonomic pole reach");
    expect(stanceSlip<.00001,"stationary pole plant");
}

void bridleway(){
    size_t contact=0;
    double drift=0.,poseSpan=0.,clearance=9.,sink=0.,slip=0.;
    int minFeet=4,maxFeet=0;
    using namespace bridle;
    constexpr Slope slopes[]={{},{.08,-.09},{-.26,.13},{.39,.27},{-.39,-.33}};
    for(int key:{1,139,7134,6741,8138,10312})for(auto slope:slopes)for(int i=0;i<400;++i){
        const double dt=.0002,x=length(key)*stature(key)*i*.0025;
        auto a=walk(phase(x,key),key,slope),b=walk(phase(x+dt,key),key,slope);
        int feet=0;
        for(int j=0;j<4;j++){
            const auto& p=a.legs[j];const auto& q=b.legs[j];
            if(p.stance){
                feet++;
                const auto z=p.sole.z-slope.level(p.sole.x,p.sole.y);
                sink=std::max(sink,std::abs(z-.002));
                if(q.stance){
                    const V world=(q.sole-p.sole)*stature(key)+V{0,dt,slope.fore*dt};
                    slip=std::max(slip,world.length());
                    contact++;
                }
            }else{
                const double z=p.sole.z-slope.level(p.sole.x,p.sole.y)-.088*std::abs(p.roll);
                clearance=std::min(clearance,z);
            }
            double reach=(p.upper-p.knee).length()+(p.knee-p.fetlock).length();
            drift=std::max(drift,std::abs(reach-(j&1?.820:.865)));
            poseSpan=std::max(poseSpan,(q.knee-p.knee).length());
        }
        minFeet=std::min(minFeet,feet);maxFeet=std::max(maxFeet,feet);
    }
    std::printf("%zu hoof contacts, %d–%d loaded at a time, drift %.5f mm, sliding %.5f mm, swing %.2f mm, bone error %.5f mm, knee step %.3f mm\n",
        contact,minFeet,maxFeet,sink*1000.,slip*1000.,clearance*1000.,drift*1000.,poseSpan*1000.);
    expect(minFeet==2&&maxFeet==3,"walk coordination");
    expect(sink<.0001&&slip<.0001&&clearance>=-.001,"hoof plant, swing or slide");
    expect(drift<.001&&poseSpan<.01,"limb discontinuity");
}

void canineContacts(){
    using namespace trailfit;
    constexpr uint32_t keys[]={120u,301u,2074u,482u,517u,145u,1097u,751u};
    Mesh gallery;
    double contact=0.,motion=0.;
    size_t plants=0;
    for(int kind=0;kind<int(BreedCount);++kind){
        const auto breed=Breed(kind);
        const auto key=keys[kind];
        const auto scale=dogStature(key);
        const airside::Frame frame{{},trailshow::Style{}.bearing,0.,0.,scale};
        for(int i=0;i<32;++i){
            const double phase=i/32.,t=phase*3.694;
            const auto current=caninePose(breed,key,phase,t);
            const double step=.0001;
            const auto next=caninePose(breed,key,phase+step,t);
            gallery.clear();
            expect(trailshow::draw(gallery,trailshow::canineOffset+kind,key,phase),"canine test pose");
            for(int side=0;side<2;++side)for(int pair=0;pair<2;++pair){
                const auto& foot=current.joints.leg[side][pair];
                if(foot.phase>=pathmotion::plant)continue;
                const auto local=frame.at(foot.pad);
                const double paw=breeds[kind].paw*scale;
                double sole=.5;
                for(const auto& v:gallery)
                    if(std::abs(v.p.x-local.x)<paw*.81&&std::abs(v.p.y-local.y)<paw*.94)
                        sole=std::min(sole,double(v.p.z));
                contact=std::max(contact,std::abs(sole));
                const auto following=next.joints.leg[side][pair];
                if(following.phase>=foot.phase&&following.phase<pathmotion::plant)
                    motion=std::max(motion,std::abs(following.pad.y-foot.pad.y+
                        step*pathmotion::canineStride*dogStep(breed)));
                ++plants;
            }
        }
    }
    std::printf("%zu canine contacts, paw sole plane %.2f mm, stance drift %.5f mm\n",
                plants,contact*1000.,motion*1000.);
    expect(plants>460&&contact<.009,"canine paw soles meet the tread");
    expect(motion<.00001,"unchanged bilateral distance-driven trot");
}

void canineLod(){
    Mesh dog;
    const Axis pad{-100871.371,735281.763,709.114},sun{.71,-.43,.556};
    Scene s;
    s.detailedTraffic=true;
    s.cam.front={1,0,0};s.cam.right={0,-1,0};s.cam.up={0,0,1};
    s.cam.tanH=.84f;
    size_t peak[3]{},count=0;
    const auto t0=std::chrono::steady_clock::now();
    for(int key=1;key<=160;++key)for(int lod=0;lod<3;++lod){
        const double range=lod==0?280.:lod==1?95.:20.;
        s.cam.eye=airside::point(pad-Axis{range,0.,-.76});
        dog.clear();
        Life::companion(dog,pad,{1,0,0},key*.23,key*.031,key,1.,0.,sun,&s);
        peak[lod]=std::max(peak[lod],dog.size());
        geometry(dog);
        count++;
    }
    const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
    std::printf("%zu field canine draws %.3f s, cruise/mid/close peaks %zu/%zu/%zu vertices\n",
                count,elapsed,peak[0],peak[1],peak[2]);
    expect(peak[0]<640&&peak[1]<2800&&peak[2]<12500,"canine field LOD budgets");
    expect(peak[0]<peak[1]&&peak[1]<peak[2],"LOD separation");
}

void kitMix(){
    using namespace trailfit;
    int same=0,before=0,passes=0;
    for(uint32_t id=1;id<=50000;id++){
        uint32_t party=scramble(id*7639u);
        expect(partyCostume(party,0)==scramble(party)%32767u,"preserve leader, lead, dog and gait");
        for(int i=1;i<=3;i++)for(int j=0;j<i;j++){
            before+=coatId(scramble(party+0x95e31u*i)%32767u)==coatId(scramble(party+0x95e31u*j)%32767u);
            same+=coatId(partyCostume(party,i))==coatId(partyCostume(party,j));
            passes++;
        }
    }
    std::printf("%d walking pairs: same base jacket %d before, %d after\n",passes,before,same);
    expect(same*1000<passes,"avoid identical walking kit within a party");
}

void companions(){
    using namespace trailfit;
    Mesh walker,offLead,onLead;
    const Axis feet{-100871.371,735281.763,709.114},sun{.71,-.43,.556};
    Scene s;
    s.detailedTraffic=true;
    s.cam.front={1,0,0};s.cam.right={0,-1,0};s.cam.up={0,0,1};
    s.cam.tanH=.84f;s.rig.aspect=1.777;
    double reach=0.,minReach=4.,gap=0.,joint=0.,step=0.;
    size_t samples=0,held=0;
    for(int k=0;k<BreedCount;k++){
        const auto breed=Breed(k);
        const double z=breeds[k].withers/.433;
        uint32_t key=1;
        while(dogBreed(key)!=breed&&key<65535u)key++;
        expect(key<65535u,"find a representative coat");
        for(int n=0;n<256;++n){
            const double phase=n/256.;
            const auto pose=caninePose(breed,key,phase,.72);
            const auto next=caninePose(breed,key,phase+1./256.,.72);
            for(int i=0;i<2;i++)for(int fore=0;fore<2;fore++){
                const auto& leg=pose.joints.leg[i][fore];
                joint=std::max({joint,
                    std::abs((leg.root-leg.joint).length()-z*(fore?.139:.158)),
                    std::abs((leg.joint-leg.ankle).length()-z*(fore?.182:.171)),
                    std::abs((leg.ankle-leg.pad).length()-z*(fore?.078:.114))});
                step=std::max(step,(leg.joint-next.joints.leg[i][fore].joint).length());
                samples++;
            }
        }
        for(int i=0;i<20;++i)for(double dist:{18.,81.}){
            const double t=i*.153,angle=.317*std::sin(i*.93),
                         h=.29*std::cos(i*.71),slope=.13*std::sin(i*.669);
            const Axis course{1.,0.,h},f{std::cos(angle),std::sin(angle),h},
                       r{f.y,-f.x,slope},q=feet+Axis{1.10+.17*std::sin(.73*t),-.38,h*1.1+.38*slope};
            const auto camera=feet-Axis{dist,0.,-.912};
            s.cam.eye=airside::point(camera);
            Life::Lead line;
            const auto variant=withRole(key,DogWalk);
            walker.clear();offLead.clear();onLead.clear();
            Life::trail(walker,feet,course,t*1.27,variant,false,dist,1.,slope,sun,&s,1.27,nullptr,&line);
            expect(line.held,"ordinary dog walking gait holds lead");
            const double advance=t*1.27+1.1;
            Life::companion(offLead,q,f,advance,t,variant,1.,slope,sun,&s);
            Life::companion(onLead,q,f,advance,t,variant,1.,slope,sun,&s,nullptr,&line);
            geometry(onLead);
            expect(onLead.size()>offLead.size(),"lead follows hand and collar");
            const auto scale=dogStature(key),u=caninePhase(breed,key,advance,scale);
            const auto neck=dogNeck(breed,caninePose(breed,key,u,t+key%53u)).lead;
            const auto ring=q+(r*neck.x+f*neck.y+Axis{0.,0.,neck.z})*scale;
            const auto length=(line.grip-ring).length();
            reach=std::max(reach,length);minReach=std::min(minReach,length);
            double hand=10.,metal=10.;
            for(size_t p=offLead.size();p<onLead.size();p++){
                const auto position=airside::xyz(onLead[p].p)+airside::xyz(s.cam.eye);
                hand=std::min(hand,(position-line.grip).length());
                metal=std::min(metal,(position-ring).length());
            }
            gap=std::max({gap,hand,metal});
            held++;
            Life::trail(walker,feet,course,t*1.27,withRole(key,Poles),false,dist,1.,slope,sun,&s,1.27,nullptr,&line);
            expect(!line.held,"hands already gripping poles stay free of a lead");
        }
    }
    std::printf("%zu canine joint checks, drift %.5f mm, peak step %.2f mm. %zu lead checks, %.2f–%.2f m span, %.1f mm to edge\n",
        samples,1000.*joint,1000.*step,held,minReach,reach,1000.*gap);
    expect(joint<.0001&&step<.009,"breed-aware dog leg and wrist lengths");
    expect(gap<.009&&reach<2.05&&minReach>.52,"moving endpoints remain inside strap");
}

void relativeMeshes(){
    const Axis feet{-100871.371,735281.763,709.114},eye{feet.x-16.,feet.y+11.,feet.z+3.};
    Scene s;
    s.atmosphere.ordinal=191;
    s.detailedTraffic=true;
    const auto facing=(feet-eye).unit(),across=facing.cross({0.,0.,1.}).unit(),up=across.cross(facing);
    s.cam.eye=airside::point(eye);
    s.cam.front=airside::point(facing);
    s.cam.right=airside::point(across);
    s.cam.up=airside::point(up);
    s.cam.tanH=.60f;
    s.rig.aspect=1.77;
    const Axis heading{.60,.80,.093},sun{.71,-.43,.556};
    Mesh relative,absolute,repeat,dog;
    const int variant=trailfit::withRole(1127,trailfit::Poles);
    Life::trail(relative,feet,heading,57.21,variant,false,19.,1.,-.1,sun,&s,1.22);
    Life::trail(absolute,feet,heading,57.21,variant,false,19.*double(s.cam.tanH)/.84,1.,-.1,sun,nullptr,1.22);
    Life::trail(repeat,feet,heading,57.21,variant,false,19.,1.,-.1,sun,&s,1.22);
    expect(same(relative,repeat),"close northern walker seek is exact");
    expect(relative.size()==absolute.size(),"moving the numerical origin keeps the mesh");
    geometry(relative);geometry(absolute);
    const auto camera=airside::xyz(s.cam.eye);
    double delta=0.;
    for(size_t i=0;i<relative.size();++i){
        const auto v=relative[i],w=absolute[i];
        expect(elements::localCreature(v.kind)&&std::abs(v.p.y)<40.f&&w.p.y>700000.f,
               "true camera-relative location and compatible materials");
        delta=std::max(delta,(airside::xyz(v.p)+camera-airside::xyz(w.p)).length());
    }
    const double maxDifference=delta;
    expect(maxDifference<.082,"translation and original world anchors agree at large northings");
    Life::companion(dog,feet,heading,71.16,567.21,51,1.,-.1,sun,&s);
    geometry(dog);
    for(const auto& v:dog)expect(v.kind==elements::closeFleeceTag()&&std::abs(v.p.y)<41.f,"close dog coat precision");

    Mesh far,fast;
    Life::trail(far,feet,heading,57.21,variant,false,330.,1.,-.1,sun,nullptr,1.22);
    Life::trail(fast,feet,heading,57.21,trailfit::withRole(1127,trailfit::Runner),
                false,19.,1.,-.1,sun,&s,2.71);
    expect(far.size()*2<relative.size()&&far.size()<5200,"cruise trail LOD budget");
    expect(fast.size()>=2500,"runner uses full route silhouette");
    geometry(fast);
    std::printf("Northern origin at y %.0f, world rounding %.1f mm, near %zu far %zu runner %zu dog %zu vertices\n",
                feet.y,maxDifference*1000.,relative.size(),far.size(),fast.size(),dog.size());
}
}

int main(){
    try{
        exhibits();
        feetAndPoles();
        bridleway();
        canineContacts();
        canineLod();
        companions();
        kitMix();
        relativeMeshes();
        return 0;
    }catch(const std::exception& e){
        std::fprintf(stderr,"Trail verification: %s\n",e.what());
        return 1;
    }
}
