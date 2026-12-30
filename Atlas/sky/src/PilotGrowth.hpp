#pragma once
#include "TreeLab/Hawthorn.hpp"
#include "TreeLab/Hedgerow.hpp"
#include "TreeLab/AirRun.hpp"
#include "CrownLight.hpp"
#ifdef RENDER_LAB
extern int labFrame;
#endif

// The pilot supplies surveyed roots, terrain and a camera. It does not
// construct a second flight scene or submit an independent flight buffer.
namespace pilotveg {
using treelab::V;
using treelab::F;
inline V position(Vec3 p){return {p.x,p.y,p.z};}

struct Growth {
    CrownLight groundLight;
    struct Look {float tint,angle,phase;};
    static Look turn(const pilotveg::Site& t){
        treelab::Random rng{treelab::hash(t.key+971u)};
        return {rng(.74f,.97f),rng(-treelab::pi,treelab::pi),rng(0,treelab::tau)};
    }
    treelab::Renderer gpu;
    treelab::AirRun run;
    treelab::Hedgerow hedge;
    id<MTLTexture> shrub=nil;
    V lastEye={},velocity={},plannedFront={};
    float plannedFocal=0;
    float clock=-1,next=-1;
    bool ready=false;
    struct Root {treelab::Site plant;float cover;int id;float open;};
    std::vector<Root> roots;
    std::array<std::array<int,4>,64> bySpan{};
    bool report=std::getenv("FLORA_LOG")!=nullptr;
    explicit Growth(id<MTLDevice> d,NSString* shader):gpu(d,shader),run(gpu){
        using namespace treelab;
        if(!gpu.lib||!gpu.queue||!gpu.depth||!gpu.readOnly||!gpu.grow||!gpu.trunk||!gpu.scaffold||!gpu.canopy||!gpu.speck||!gpu.grain)return;
        for(auto& group:gpu.indices)for(auto& grid:group)if(!grid)return;
        if(!run.map.loadAtlas(gpu)||!groundLight.prepare(d,gpu.lib))return;
        // Rank each local mixture by the union of all measured views.
        // Use the site's original breadth to bias the seed selection.
        auto span=[&](int i){
            auto e=run.map.extent[i];
            return float(int((e>>16)&255)-int(e&255))*run.map.bank.info[i].box.radius;
        };
        for(int i=0;i<64;++i){
            auto& a=bySpan[i];
            a={4*i,4*i+1,4*i+2,4*i+3};
            std::stable_sort(a.begin(),a.end(),[&](int l,int r){return span(l)<span(r);});
        }
        run.external=true;
        // Reserve the new shared buffers within the original pilot allowance.
        size_t fixed=gpu.diamonds.allocatedSize+run.map.coverageMap.allocatedSize+run.map.guide.planes.allocatedSize;
        if(fixed>=(480ULL<<20))return;
        run.cache.capacity=(480ULL<<20)-fixed;
        hedge.hedgerow(gpu);
        Image scan=hawthorn();
        if(scan.pixels.empty()||!hedge.briar||!hedge.twigs)return;
        shrub=texture(d,gpu.queue,scan,4);
        if(!shrub)return;
        // Finish the once-only grain and shrub mip uploads on TreeLab's
        // private queue before the flight queue can sample them.
        auto barrier=[gpu.queue commandBuffer];[barrier commit];[barrier waitUntilCompleted];
        if(!barrier||barrier.error)return;
        ready=true;
        fprintf(stderr,"Pilot vegetation: %d measured forms, %.3fs loading coarse crowns\n",formCount,run.map.startup);
    }
    // Each neighbourhood holds a correlated mixture. The hash is anchored
    // in world metres, so all revisits and both sides of a page agree.
    int form(const pilotveg::Site& s)const{
        uint32_t x=uint32_t(int(floorf((s.x+42000.f+float(s.key%37))/386.f)));
        uint32_t y=uint32_t(int(floorf((s.y+16200.f+float((s.key>>8)%37))/386.f)));
        uint32_t patch=treelab::hash(1511*x+765623*y);
        if(s.type>=12){
            // Mix related thorns within each stand instead of repeating
            // one measured profile through an entire 386 metre district.
            unsigned draw=treelab::hash(s.key+41u*s.type)&15u;
            unsigned mix=draw<8u?0u:draw<13u?5u:11u;
            return treelab::highForms+((patch+mix)%16)*4+1;
        }
        float breadth=s.width/std::max(s.h,.01f);
        float variation=float(treelab::hash(s.key+41u*s.type)>>8)*(1.f/16777216.f)-.5f;
        int rank=std::clamp(int(2.f+3.4f*(breadth-.86f)+2.55f*variation),0,3);
        return bySpan[patch%64][rank];
    }
    bool settling() const {
        if(run.cache.pending)return true;
        for(auto& e:run.cache.entries)if(e.page&&e.ready<1.f)return true;
        return false;
    }
    void update(const Scene& s,int w,int h){
        using namespace treelab;
        auto& v=s.cam;
        V eye=position(v.eye),front=position(v.front);
        float time=float(s.airTime),dt=time-clock;
        float focal=.5f*w/v.tanH;
        float effort=.52f;
        bool jump=clock<0||dt<0||dt>.4f||simd_length(eye-lastEye)>48;
        if(jump)velocity=front*60;
        else if(dt>.0002f){
            V motion=(eye-lastEye)/dt;
            if(simd_length(motion)>130)motion=unit(motion)*130;
            velocity=lerp(velocity,motion,1-expf(-12*dt));
        }
        // Even a long frame should not jump through most of a handover.
        float step=dt>0&&dt<.25f?std::min(.05f,dt):1.f/60;
        clock=time;lastEye=eye;
        // A stationary flight clock still allows lens, pose and view changes.
        bool turnOrZoom=simd_dot(front,plannedFront)<.993f||fabsf(focal-plannedFocal)>.04f*focal;
        bool plan=jump||turnOrZoom||time>=next||run.cache.frame%12==0||(dt==0.f&&!settling());
        run.route.time=time;run.route.effort=effort;
        run.windSpeed=std::clamp(float(s.atmosphere.speed),0.f,12.f);
        run.downwind={s.breeze.east,s.breeze.north};
        run.f={vec(eye,.045f),vec(position(v.right),v.tanH),vec(position(v.up),v.tanH*h/w),
            vec(front,2200),{0,0,0,time},weather(Recipe{}),{focal,4,0,float(h)},
            {0,0,0,effort/tolerance}};
        run.f.residual=vec(position(v.residual),0.f);
        run.f.wind.x=run.windSpeed;
        Priorities want;want.fill(1e9f);
        roots.clear();
        float speed=simd_length(velocity),motion2=simd_length_squared(velocity);
        V right=position(v.right),upward=position(v.up);
        float th=v.tanH,tv=run.f.upward.w;
        auto inView=[&](V p,float r){
            float z=simd_dot(p,front);
            return z+r>0&&fabsf(simd_dot(p,right))<=z*th+r*(1+th)&&
                           fabsf(simd_dot(p,upward))<=z*tv+r*(1+tv);
        };
        // TreeLab always draws the root. These bands are the original
        // simulator's final visibility limits, never a handover to cards.
        auto consider=[&](const pilotveg::Site& t,int band){
            if(!(t.h>.015f))return;
            bool bush=t.type>=12;
            V p={t.x,t.y,t.z},offset=p+up*(.5f*t.h)-eye;
            float d2=simd_length_squared(offset);
            float alpha=elements::arrival(band,d2,s.quality.range);
            if(alpha<=0)return;
            float rad=t.h*1.48f;
            bool visible=inView(offset,rad);
            if(!visible&&(!plan||d2>600.f*600.f))return;
            float d=sqrtf(d2);
            int k=form(t);
            const auto& a=run.map.bank.info[k];
            float scale=t.h/12.f;
            if(plan&&d<600.f+scale*focal){
                // A card projects by forward depth, not Euclidean range.
                // Convert the projected-radius handover to radial metres for
                // the existing lead predictor. Guard the crown/stem offset.
                float high=scale*a.box.radius*focal/25.f;
                if(visible){
                    float z=simd_dot(offset,front);
                    float shift=scale*simd_length(a.box.c-up*6.f);
                    high=(high+shift)*d/std::max(z,.5f*d+.001f);
                }
                float local=scale*std::max(3.f*a.box.radius,a.crownError*focal*effort/tolerance);
                // Outside three sphere radii, the angular budget never
                // exceeds 71% of the near-field budget for full trees.
                if(!bush)local=std::max(3.f*scale*a.box.radius,.71f*local);
                // Predict the earlier scaffold handover as well, including
                // the displacement between the stem and the measured crown.
                local=std::max(local,scale*(AirRun::branchReach(t.open/255.f)*a.box.radius+
                    simd_length(a.box.c-up*6.f)));
                float lead=motion2>.25f?std::clamp(simd_dot(offset,velocity)/motion2,0.f,2.6f):0;
                float closest=simd_length(offset-lead*velocity);
                float pad=std::min(32.f,3.f+.18f*speed)+2*scale;
                auto priority=[&](float range){
                    if(d<=range)return .20f*d/std::max(.01f,range);
                    return .21f+std::min(lead,(d-range)/std::max(1.f,speed))+.08f*closest/(range+pad);
                };
                bool ahead=simd_dot(offset,front)>-rad-pad||simd_dot(velocity,offset)>0;
                // A small preference for a visible resident breaks near ties
                // without holding it over a much nearer incoming form.
                auto retain=[&](int id){return visible&&run.cache.entries[id].page?.94f:1.f;};
                if(ahead&&closest<std::max(high,local)+pad)
                    want[k]=std::min(want[k],priority(std::max(high,local))*retain(k));
                if(ahead&&closest<local+pad)
                    want[k+formCount]=std::min(want[k+formCount],(priority(local)+.081f)*retain(k+formCount));
            }
            if(!visible)return;
            auto look=turn(t);
            treelab::Site item{p,t.h/a.recipe.height,look.angle,look.tint,look.phase,k};
            roots.push_back({item,alpha,int(t.key&0xffffffu),t.open/255.f});
        };
        for(auto& stand:s.woody.stands){
            V p=position(stand.centre)-eye;
            float reach=stand.limit*elements::reachScale(stand.band,s.quality.range)+stand.radius;
            if(simd_length_squared(p)>reach*reach||!inView(p,stand.radius+(plan?185.f:0.f)))continue;
            for(auto i=stand.begin;i<stand.end;i++)consider(s.woody.sites[i],stand.band);
        }
        for(auto& page:s.district.cache)if(page){
            if(page->life.draw)for(const auto& t:page->life.woody)consider(t,1);
            if(page->facade.draw)for(const auto& t:page->facade.woody)consider(t,2);
        }
        if(plan){
            plannedFront=front;plannedFocal=focal;
            run.cache.schedule(want);next=time+.105f;
#ifdef RENDER_LAB
            if(jump&&getenv("FLORA_STILL"))run.cache.settle();
#endif
        }
        run.cache.service(step);
        hedge.thorns.clear();
        run.collectPlants(w,h,[&](auto&& place){
            for(const auto& q:roots){
                const auto& item=q.plant;
                place(item,item.specimen,item.p,q.cover,q.id,q.open);
                if(item.specimen<highForms||q.id<0)continue;
                float height=item.size*run.map.bank.info[item.specimen].recipe.height;
                float px=focal*effort*height/std::max(1.f,simd_length(item.p-eye));
                // Fine briar sprays have 2–5 cm leaves. The measured
                // shrub already provides the contour below this scale.
                float a=smooth((px-68.f)/75.f)*q.cover;
                if(a>0)hedge.thorns.push_back({vec(item.p,height),{cosf(item.angle),sinf(item.angle),item.tint,a}});
            }
        });
    }
    template<class Resolve> void draw(id<MTLRenderCommandEncoder> e,Resolve resolve){
        hedge.submitted=hedge.batches=0;
        gpu.uniforms(e,run.f);
        [e setDepthStencilState:gpu.depth];
        [e setFragmentTexture:shrub atIndex:15];
        hedge.drawPlants(gpu,e);
        run.drawPlants(e,resolve);
        if(report)fprintf(stderr,"F %d %.4f %d %d %d %zu %zu %d %d %d %d %d %zu %d\n",
#ifdef RENDER_LAB
            ::labFrame,
#else
            run.cache.frame,
#endif
            clock,run.stats.trees,run.stats.floor,run.stats.forms,hedge.thorns.size(),
            run.stats.faces+hedge.submitted,run.stats.late,
            run.cache.pending,run.cache.built,run.cache.evicted,run.cache.errors,
            run.cache.bytes>>20,run.stats.draws+int(hedge.batches));
    }
};
}
