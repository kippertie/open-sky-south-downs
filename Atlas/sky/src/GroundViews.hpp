#pragma once
#include "Session.hpp"
#include "RoadGrade.hpp"

// A pair of ground cameras for recorded flights. All decisions use the tape
// clock. Scrubbing, single steps and slow motion all give the same framing.
namespace groundviews {
struct Survey {
    const Scene& scene;
    std::vector<std::unique_ptr<reach::Page>> extra;
    const reach::Page* lookup(Axis p){
        using namespace reach;
        auto& sky=scene.district;
        if(!sky.data||!reach::contains(p.x,p.y))return nullptr;
        if(auto a=sky.find(p.x,p.y))return a;
        int id=int((p.x-west)/600)+columns*int((p.y-south)/600);
        for(auto& a:extra)if(a->id==id)return a.get();
        auto q=std::make_unique<Page>();
        if(!q->load(*sky.data,id))return nullptr;
        extra.emplace_back(std::move(q));
        return extra.back().get();
    }
    // Use the same triangle diagonal as the display at the observer's feet.
    double floor(Axis p,const reach::Page* tile){
        if(!tile||(tile->core&&!tile->river))return scene.land.meshHeight(p.x,p.y);
        float k=tile->pitch();
        float x=k*std::floor(p.x/k),y=k*std::floor(p.y/k);
        double u=(p.x-x)/k,v=(p.y-y)/k;
        auto h=[&](int i,int j){return tile->nodeHeight(x+i*k,y+j*k,scene.land);};
        return (u+v<1)?h(0,0)*(1-u-v)+h(1,0)*u+h(0,1)*v:
                        h(1,1)*(u+v-1)+h(1,0)*(1-v)+h(0,1)*(1-u);
    }
    double obstacle(Axis p,const reach::Page* tile){
        double z=tile?((tile->at(p.x,p.y)>>16)&255)*.125:0.;
        if(!tile||tile->core)z=std::max(z,scene.cover.height(scene.land,p));
        return z;
    }
    double score(Axis foot,Axis q){
        Axis ray=q-foot;
        int n=1+int(std::hypot(ray.x,ray.y)/5.);
        double worst=0.;
        for(int i=1;i<n;i++){
            Axis p=foot+ray*(double(i)/n);
            auto tile=lookup(p);
            double z=floor(p,tile);
            if(p.z>z+38.)continue;
            worst=std::max(worst,z+obstacle(p,tile)+.52-p.z);
            if(worst>5.)break;
        }
        return std::min(1.,worst*.49);
    }
};
inline Axis centre(const Flight& f){return Axis{f.x,f.y,f.z}+f.forward*f.cgShift;}
inline void compose(Scene& scene,const Session& tape){
    auto& rig=scene.rig;
    auto& shot=rig.stand;
    if(shot.held&&shot.cut>=0)return;
    bool fixed=rig.mode==ViewMode::Tripod;
    double duration=tape.replayDuration(),now=tape.replayPosition();
    int count=std::max(1,int(std::round(duration/(fixed?6.2:9.2))));
    double span=std::max(duration,ReplayTape::step)/count;
    int cut=std::min(count-1,int(now/span));
    double first=span*cut;
    auto pos=[&](double t){
        double i=std::clamp(t,0.,duration)*ReplayTape::hz;
        size_t k=size_t(i);
        Axis a=centre(tape.recorded(k)),b=centre(tape.recorded(k+1));
        return a+(b-a)*(i-k);
    };
    if(shot.cut!=cut||shot.duration!=duration||shot.fixed!=fixed||shot.shape!=rig.aspect){
        const double aspect=std::clamp(rig.aspect,.6,3.);
        shot.cut=cut;shot.count=count;shot.duration=duration;shot.fixed=fixed;shot.shape=rig.aspect;
        shot.yaw=shot.pitch=0.;
        Axis path[17];
        for(int j=0;j<=16;j++)path[j]=pos(first+j*span/16.);
        Axis middle=path[8],course=path[10]-path[6];course.z=0;
        if(course.length()<.5)course={1,0,0};
        course=course.unit();
        Axis across={course.y,-course.x,0};
        double half=std::max(24.,.5*(path[16]-path[0]).length());
        double high=std::max(0.,middle.z-scene.land.height(middle.x,middle.y));
        // Pick a prime for this shot only. High passes can use a longer lens.
        shot.lens=fixed?std::clamp(55.-high*.067,25.,53.):std::clamp(47.-high*.071,21.,46.);
        double tanH=std::tan(shot.lens*ship::rad*.5),tanV=tanH/aspect;
        double want=fixed?std::max(56.,half/(tanH*.78)):std::clamp(.31*half+11.,44.,86.);
        if(high>140.)want=std::max(want,std::min(410.,high*.66));
        Survey survey{scene,{}};
        double best=1e12;
        // Try both verges, off-axis sites, and further clearings if the
        // near sites have trees between the observer and the flight path.
        for(double factor:{1.,.85,1.16,1.42,.68,1.82,2.36,3.1,.46,.32,.19,.12})
        for(double side:{1.,-1.})for(double lead:{0.,-.32,.28,-.61,.62,-.9,.96,1.33,-1.41,1.58,-1.76,2.1}){
            if(!fixed&&(std::abs(lead)>1.||factor<.6))continue;
            Axis foot=middle+across*(want*factor*side*(cut%2?1.:-1.))+course*(half*lead);
            auto tile=survey.lookup(foot);
            if(scene.district.data&&!tile)continue;
            double object=survey.obstacle(foot,tile);
            auto mask=tile?tile->at(foot.x,foot.y):255u;
            double cost=(object>1.3?110.+object:object)+((mask&255)<139?200.:0.)+
                (((mask>>8)&255)>75?28.:0.)+(side<0?.7:0.);
            if(cost>=best)continue;
            foot.z=survey.floor(foot,tile)+1.73;
            Axis aim=(middle-foot).unit();
            if(fixed){
                // Bisect extreme rays in camera space. Include the centre
                // of a curved track in the final aim, even for a full loop.
                for(int pass=0;pass<2;pass++){
                    Axis right=aim.cross({0,0,1}).unit(),up=right.cross(aim);
                    double l=0,r=0,b=0,t=0;
                    for(auto a:path){
                        Axis ray=a-foot;double d=std::max(.1,aim.dot(ray));
                        l=std::min(l,right.dot(ray)/d);r=std::max(r,right.dot(ray)/d);
                        b=std::min(b,up.dot(ray)/d);t=std::max(t,up.dot(ray)/d);
                    }
                    aim=(aim+right*((l+r)*.5)+up*((b+t)*.5)).unit();
                }
                aim=(aim-aim.cross({0,0,1}).unit().cross(aim)*(.115*tanV)).unit();
            }
            Axis right=aim.cross({0,0,1}).unit(),up=right.cross(aim);
            double width=0.,height=0.,near=1.e10,flat=1.e10;
            for(auto a:path){
                Axis ray=a-foot;
                near=std::min(near,ray.length());flat=std::min(flat,std::hypot(ray.x,ray.y));
                if(fixed){
                    double depth=std::max(.1,aim.dot(ray));
                    width=std::max(width,(std::abs(ray.dot(right))+9.)/(depth*tanH));
                    height=std::max(height,(std::abs(ray.dot(up))+6.)/(depth*tanV));
                }
            }
            if(fixed){
                double edge=std::max(width,height);
                cost+=std::max(0.,edge-.93)*260.+std::abs(edge-.8)*12.;
                // End-on compositions put JM much closer to the camera.
                // Alternate with wider broadside shots to show the terrain.
                bool approach=cut%3!=2;
                if(approach){
                    cost+=.083*near+4.*std::abs(lead-(cut%3? -1.51:1.5));
                    cost+=std::max(0.,48.-near)*.57;
                }else cost+=std::abs(lead)*6.;
            }
            else cost+=std::max(0.,35.-flat)*1.5+std::max(0.,22.-near*tanH)*2.;
            cost+=(fixed?.42:3.)*std::abs(std::log(factor))+(fixed?.17:2.6)*std::abs(lead-(cut%3-1)*.26)+
                .004*near+std::max(0.,.19-9./std::max(1.,near*tanH))*15.;
            if(cost>=best)continue;
            for(int j:{8,0,16,4,12,2,6,10,14}){
                cost+=survey.score(foot,path[j])*16.;
                if(cost>=best)break;
            }
            if(cost<best){best=cost;shot.foot=foot;shot.aim=aim;
                if(fixed){
                    // One prime per cut. Across a deep valley spend some
                    // spare margin on resolving the sailplane against sky.
                    double use=std::clamp(std::max(width,height)/.84,.54,1.);
                    shot.lens=std::max(22.,2.*std::atan(tanH*use)/ship::rad);
                }
            }
        }
        if(best>=1e12){
            shot.foot=middle+across*want;
            shot.foot.z=scene.land.height(shot.foot.x,shot.foot.y)+1.73;
            shot.aim=(middle-shot.foot).unit();
        }
    }
    shot.sight=shot.aim;
    if(!fixed){
        // A delayed start and an early settle let JM move across the frame.
        // Average on the tape, never chase the current rendered frame.
        double phase=std::clamp((now-first)/span,0.,1.);
        double cue=first+span*(.11+.78*phase)+.19;
        Axis focus=(pos(cue-.53)+pos(cue)*2.+pos(cue+.53))*.25;
        Axis line=pos(now)-shot.foot;
        Axis f=line.unit(),r=f.cross({0,0,1}).unit(),u=r.cross(f);
        double w=std::tan(shot.lens*.5*ship::rad),h=w/std::max(.6,rig.aspect);
        Axis turn=(focus-shot.foot).unit();
        double correction=.21*std::sin(2.*M_PI*phase);
        double lead=std::clamp(turn.dot(r),-.43*w,.43*w);
        double tilt=std::clamp(turn.dot(u)-h*(.12+correction*.38),-.37*h,.31*h);
        shot.sight=(f+r*lead+u*tilt).unit();
    }
}
}
