#pragma once
#include "FlightMap.hpp"
namespace treelab {
struct Pilot {
    V eye;
    float yaw,pitch;
    V velocity;
};
struct Route {float effort=1,time=0;};
struct AirStats {
    int trees=0,floor=0,misses=0,late=0,forms=0,draws=0;
    size_t faces=0;
    float closestMiss=1e9f;
};
struct AirRun {
    Renderer& gpu;
    FlightMap map;
    CanopyCache cache;
    Route route;
    Frame f{};
    AirStats stats;
    Cut far;
    struct Near {float distance;int k;Instance t;float cover,structure,open;};
    std::vector<Near> near;
    std::array<bool,formCount> used{};
    std::array<int,formCount> visible{};
    bool external=false,farMayTrace=false;
    float windSpeed=0;
    simd_float2 downwind={1,0};
    explicit AirRun(Renderer& device):gpu(device),cache(gpu,map.bank){}
    // The local map and a pilot camera supply their own visible sites.
    // Both pass through the same projection, cache and local cut.
    static float closeCrown(float radius,float distance){
        return smooth((radius/max(.01f,distance)-.10f)/.48f);
    }
    // Keep the actual branch and leaf scaffold over a wider solid
    // angle, regardless of head pose or graphics resolution. The seed
    // spreads the handover across individuals on the same field boundary.
    static constexpr float reach=10.f;
    static float branchReach(float open){return 5.65f+(reach-5.65f)*open;}
    static float branchRange(float radius,float distance,uint32_t seed,float open){
        float end=branchReach(open)*(.88f+.12f*float(hash(seed+931u)>>8)*(1.f/16777216.f));
        return smooth((end-distance/radius)/(end*.34f));
    }
    template<class Enumerate> void collectPlants(int w,int h,Enumerate enumerate){
        stats={};farMayTrace=false;near.clear();used.fill(false);visible.fill(0);
        struct Axes {V front,right,upward;};
        Axes b{xyz(f.front),xyz(f.right),xyz(f.upward)};
        Pilot p{};p.eye=xyz(f.eye);
        float focal=f.anim.x;
        far.f=f;far.focal=focal;
        far.cards.clear();far.tiny.clear();far.placements.clear();far.faint.clear();far.foreground.clear();
        far.space={p.eye,b.right,b.upward,b.front,focal*f.terrain.w,f.eye.w,{}};
        auto card=[&](int k,Instance t,float lo,float cover,bool tiny){
            uint site=uint(far.placements.size());far.placements.push_back(t);
            (tiny?far.tiny:far.cards).push_back({{uint(k),site,map.extent[k],0},{lo,1,cover,map.bank.info[k].recipe.stiffness}});
        };
        auto place=[&](const Site& site,int k,V root,float cover,int index,float open=1.f){
            auto& a=map.bank.info[k];auto& r=a.recipe;
            float scale=site.size*r.height/12;
            V centre=root+up*(6*scale);
            if(!far.visible(centre,scale*(a.box.radius+3)))return;
            if(index>=0)stats.trees++;else stats.floor++;
            visible[k]++;
            V delta=centre-p.eye;float z=simd_dot(delta,b.front);
            float height=12*scale*focal/max(.001f,z);
            if(height<2.45f){
                float keep=smooth((height-1.4f)/1.05f);
                if(!keep)return;
                cover*=keep;
            }
            // Only the pilot wind is active here. Evaluate sway once per root.
            Recipe windy=r;windy.wind=windSpeed;
            float gust=sway(windy,route.time+site.phase*.39f-.058f*simd_dot(root.xy,downwind));
            Instance t{vec(root,scale),{cosf(site.angle),sinf(site.angle),site.tint,float(max(0,index))},
                       {route.time,gust,site.phase,site.angle}};
            // Select high mips before the footprint can sample them. The
            // same data is present on both sides of mip 2.
            V c=rotateCentre(t,a)-p.eye;
            float px=scale*a.box.radius*focal/max(.001f,simd_dot(c,b.front));
            float dist=simd_length(c);
            float demand=scale*a.crownError*far.space.base/max(dist,.001f);
            if(external&&k<highForms)
                demand*=.43f+.57f*closeCrown(scale*a.box.radius,dist);
            float structure=external?branchRange(scale*a.box.radius,dist,uint32_t(max(index,0)),open):0;
            if(!structure&&px<=26.f&&demand<=1&&dist>scale*a.box.radius*3){
                card(k,t,0,cover,scale*a.box.radius*focal<3.2f*dist);
                return;
            }
            auto& e=cache.entries[k];
            float readiness=e.page?smooth(e.ready):0;
            if(readiness<1){
                // A cold cache may temporarily put a close tree in the
                // shared atlas. Keep its ray trace and the draw order.
                // Regular shared cards above are at most 26 px in radius.
                if(scale*a.box.radius*focal>32.f*(dist-.25f))farMayTrace=true;
                card(k,t,readiness,cover,false);
            }
            bool detail=structure>0||demand>1||dist<=scale*a.box.radius*3;
            if(readiness<1||(detail&&cache.entries[k+formCount].ready<1)){
                stats.misses++;
                stats.late++;
                stats.closestMiss=min(stats.closestMiss,dist);
            }
            if(!e.page||!readiness)return;
            if(!used[k]){
                used[k]=true;
                auto& spec=cache.active(k);
                spec.cut.prepare(spec.model,r,f,Aim{});
                spec.cut.focus=false;
                if(windSpeed>=0)spec.cut.f.wind.x=windSpeed;
                if(external)spec.cut.f.terrain.z=float(k);
            }
            near.push_back({simd_length(delta),k,t,cover,structure,open});
        };
        enumerate(place);
        std::sort(near.begin(),near.end(),[](const Near& a,const Near& b){return a.distance<b.distance;});
        for(const auto& q:near){
            auto& e=cache.entries[q.k];Cut& cut=cache.active(q.k).cut;auto t=q.t;
            cut.site=uint(cut.placements.size());cut.placements.push_back(t);
            auto local=[&](V v){return turn(v,t.turn.x,-t.turn.y);};
            V root=xyz(t.root);float scale=t.root.w;
            cut.space={local(p.eye-root)/scale,local(b.right),local(b.upward),local(b.front),
                       far.space.base,f.eye.w/scale,t.data};
            cut.rootAlpha=q.cover;
            float light=1;
            if(q.k<highForms&&q.distance<cut.overlapRange*scale){
                V centre=root+up*(scale*7.15f)-p.eye;
                float radius=cut.projectedRadius*scale;
                light=far.transmission(centre,radius);
                far.foreground.push_back({centre,radius,simd_length(centre),
                                          smooth((cut.overlapRange-q.distance/scale)/8)});
            }
            if(external&&q.k<highForms){
                // Budget by apparent crown radius. Keep full definition
                // inside the canopy. Distant rows retain the measured atlas.
                float r=scale*cut.model->tree[0].box.radius;
                float relief=closeCrown(r,q.distance);
                cut.space.base*=.43f+.57f*relief;
                cut.space.base*=light+(1-light)*relief;
            }
            auto before=cut.cards.size();
            cut.crown(light,smooth(e.ready),smooth(cache.entries[q.k+formCount].ready),q.structure,q.open);
            if(cut.cards.size()!=before)cut.cards.back().id.z=map.extent[q.k];
        }
        for(auto n:visible)stats.forms+=n>0;
    }
    V rotateCentre(const Instance& t,const Profile& a)const{
        F wind=weather(a.recipe);
        if(windSpeed>=0)wind.x=windSpeed;
        V c=motion(a.box.c,1,0,0,wind,t.data);
        return xyz(t.root)+turn(c,t.turn.x,t.turn.y)*t.root.w;
    }
    void drawPlants(id<MTLRenderCommandEncoder> e){
        Renderer::Slice instances[formCount]={};
        for(int k=0;k<formCount;k++)if(used[k]){
            auto& spec=cache.active(k);auto& cut=spec.cut;
            instances[k]=gpu.stream(cut.placements);
            gpu.uniforms(e,cut.f);gpu.drawGeometry(e,false,spec,instances[k]);
            stats.faces+=cut.stats.geometry;stats.draws+=cut.stats.draws;
        }
        auto cards=[&](Cut& cut,const Renderer::Slice& sites,Buffer reg,int index,Texture atlas,Texture depth,Buffer coverage,bool tiny){
            auto& list=tiny?cut.tiny:cut.cards;if(list.empty())return;
            gpu.uniforms(e,cut.f);
            [e setDepthStencilState:tiny?gpu.readOnly:gpu.depth];
            bool distant=&cut==&far&&!farMayTrace;
            [e setRenderPipelineState:tiny?gpu.speck:distant?gpu.distantCanopy:gpu.canopy];
            if(!tiny)[e setFragmentBuffer:coverage offset:0 atIndex:8];
            sites.bind(e,4);
            [e setVertexBuffer:reg offset:index*sizeof(F)*2 atIndex:1];
            [e setFragmentTexture:atlas atIndex:1];[e setFragmentTexture:depth atIndex:3];
            gpu.stream(list).bind(e,2);
            [e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:list.size()];
            stats.faces+=2*list.size();stats.draws++;
        };
        [e setFragmentTexture:map.guide.planes atIndex:4];
        auto distant=gpu.stream(far.placements);
        for(int j=0;j<2;j++){
            for(int k=0;k<formCount;k++)if(used[k]){
                auto& s=*cache.entries[k].page;
                cards(cache.active(k).cut,instances[k],map.fullRegion,k,s.atlas,s.relief,s.coverageMap,j);
            }
            cards(far,distant,map.regions,0,map.colour,map.relief,map.coverageMap,j);
        }
    }
};
}
