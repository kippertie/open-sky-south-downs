#pragma once
#include "Scene.hpp"
namespace treelab {
// A grid is rendered by instancing one of twelve small index buffers.
// Source grids never grow with zoom. At higher densities only the visible
// subdomains get instances. There is no model-wide maximum-detail mesh.
struct Block {
    simd_uint4 id;  // surface, placement, depth, start of the base vertices
    F tile;         // u origin, v origin, domain width, refinement range
    F mask;         // complementary interval in the screen coverage sequence
};
struct Spray {
    simd_uint4 id; // site, start of local coverage table or sentinel, wood, count
    F lod;         // coverage, start and end of taper, blade scale
};
struct Patch {simd_uint4 id; F mask;};
constexpr int maxDepth=14;
inline float opening(float error,float pixelsPerMetre){
    return smooth((error*pixelsPerMetre-1.f)/.62f);
}
struct Cut {
    const Template* model=nullptr;
    Frame f{};
    Counts stats;
    std::vector<Block> batch[grids][3];
    std::vector<Patch> cards,tiny;
    std::vector<Spray> sprays;
    std::vector<Patch> trunks;
    struct Cover {V delta; float radius,range,weight;};
    std::vector<Cover> foreground;
    std::vector<float> resolved;
    std::vector<Instance> placements;
    std::vector<F> faint;
    Aim aim;
    float focal=0;
    struct Space {V eye,right,up,front;float base,nearZ;F gust;float farZ=1e8f;};
    bool occlusion=true,reference=false; // full-member validation pass
    // An opaque surface can itself be the back wall of the camera's
    // frustum. Look for a projected loop enclosing all four image corners,
    // with no boundary crossing the image or sampled interior near clipping.
    // Bound the far plane by the whole member, never just the sampled loop.
    float visibilityLimit(const Map& map,const Recipe& r,const View& v)const{
        if(!occlusion||v.aim.member<0||v.distance>.085f||simd_length_squared(v.offset)>0||v.effort<.47f)return 1e8f;
        auto inst=plant(map.sites[v.aim.site],v.aim.site,xyz(f.terrain),r,v.time);
        auto& o=model->organs[v.aim.member];auto& box=model->bounds[v.aim.member];
        bool leaf=o.shape.x==0;
        float width=leaf?o.shape.z:tau*(o.origin.w*(1-v.aim.v)+o.end.w*v.aim.v);
        float height=leaf?2*simd_length(xyz(o.north)):o.east.w;
        auto point=[&](float u,float b){
            auto p=evaluate(o,leaf?u:u-floorf(u),b);
            V pos=turn(moving(o,p,f.wind,inst.data),inst.turn.x,inst.turn.y)*inst.root.w-xyz(f.eye);
            return V{simd_dot(pos,xyz(f.right)),simd_dot(pos,xyz(f.upward)),simd_dot(pos,xyz(f.front))};
        };
        for(float multiple:{1.45f,2.45f,4.f,7.f}){
            float du=multiple*v.distance/(width*inst.root.w),dv=multiple*v.distance/(height*inst.root.w);
            if((leaf&&(du>min(v.aim.u,1-v.aim.u)))||(!leaf&&du>.24f)||dv>min(v.aim.v,1-v.aim.v))break;
            int winding=0,last=0;V prev={};bool safe=true;
            for(int j=0;j<=64&&safe;j++){
                int side=(j/16)%4;float t=(j%16)*.125f-1;
                float x=side==0?t:side==1?1:side==2?-t:-1;
                float y=side==0?-1:side==1?t:side==2?1:-t;
                V p=point(v.aim.u+x*du,v.aim.v+y*dv);
                float w=p.z*f.right.w*1.14f,h=p.z*f.upward.w*1.14f;
                int mask=(p.x< -w)|((p.x>w)<<1)|((p.y< -h)<<2)|((p.y>h)<<3);
                if(p.z<f.eye.w+.1f*v.distance||!mask||(j&&!(last&mask)))safe=false;
                if(j&&((p.y>0)!=(prev.y>0))){
                    float at=(p.x*prev.y-prev.x*p.y)/(prev.y-p.y);
                    if(at>0)winding+=p.y>0?1:-1;
                }
                prev=p;last=mask;
            }
            if(!safe||!winding)continue;
            for(int i=-4;i<=4&&safe;i++)for(int j=-4;j<=4;j++)
                if(point(v.aim.u+i*du*.2f,v.aim.v+j*dv*.2f).z<f.eye.w+.13f*v.distance)safe=false;
            if(safe)return v.distance+box.radius*3.3f*inst.root.w+.12f;
        }
        return 1e8f;
    }
    Space space;
    uint32_t site=0;
    std::vector<Block> overlay[3];
    bool focus=false;
    float rootAlpha=1;
    bool visible(V p,float radius)const{
        V v=p-space.eye;
        float z=simd_dot(v,space.front);
        return z+radius>space.nearZ&&z-radius<space.farZ&&
            fabsf(simd_dot(v,space.right))<z*f.right.w+radius*sqrtf(1+f.right.w*f.right.w)&&
            fabsf(simd_dot(v,space.up))<z*f.upward.w+radius*sqrtf(1+f.upward.w*f.upward.w);
    }
    V bent(V p,float flex=1)const{
        return motion(p,flex,0,0,f.wind,space.gust);
    }
    void emit(uint32_t id,int k,int depth,float u,float v,float size,float range,F mask){
        int type=min(depth,2);
        batch[k][type].push_back({{id,site,uint32_t(depth),model->begin[id]},{u,v,size,range},mask});
        size_t n=(2*columns[k]*rows[k])<<(2*type);
        stats.geometry+=n;
        if(focus&&int(id)==aim.member){
            stats.focusFaces+=n;stats.focusDepth=max(stats.focusDepth,depth);
            if(f.light.z)overlay[type].push_back(batch[k][type].back());
        }
        stats.depth=max(stats.depth,depth);stats.blocks++;
    }
    void divide(uint32_t id,int k,int depth,float u,float v,float width,float range,F mask){
        auto& o=model->organs[id];
        float half=width*.5f,a=u+half,b=v+half;
        Point p=evaluate(o,a,b);
        V centre=moving(o,p,f.wind,space.gust);
        float r;
        if(!k){
            // Bound both sides of the curved leaf, including the pointed ends.
            float end=max(.012f,min(a,1-a));
            r=o.shape.z*half*(2.4f+.24f/powf(end,.25f));
        }else{
            float radius=(1-b)*o.origin.w+b*o.end.w;
            float span=o.east.w+fabsf(o.end.w-o.origin.w);
            r=half*(1.28f*span+radius*9.6f)+radius*min(.095f,width*13.f);
        }
        if(!visible(centre,r))return;
        float closest=max(space.nearZ,simd_length(centre-space.eye)-r);
        // On a smooth blade the interpolation residual is proportional
        // to the square of the step. Match the vertex morph at every level.
        int order=!k&&o.lastEast.w>0?2:1;
        if(depth<maxDepth&&range>closest*(1u<<(order*depth))){
            for(int i=0;i<4;i++)divide(id,k,depth+1,u+(i%2)*half,v+(i/2)*half,half,range,mask);
        }else emit(id,k,depth,u,v,width,range,mask);
    }
    void member(uint32_t id,F mask){
        auto& o=model->organs[id];auto& b=model->bounds[id];
        int k=o.shape.x;
        V c=bent(b.c,k?max(0.f,1-o.origin.w*18):1);
        float r=b.radius*1.24f+(!k?f.wind.w*min(10.f,f.wind.x)*.005f:0.f);
        if(!visible(c,r))return;
        float d=max(space.nearZ,simd_length(c-space.eye)-r);
        float range=space.base*o.shape.y;
        stats.parts++;
        if(range<=d){emit(id,k,0,0,0,1,range,mask);return;}
        stats.refined++;
        float falloff=!k&&o.lastEast.w>0?4.f:2.f;
        if(range<=falloff*d)emit(id,k,1,0,0,1,range,mask);
        else if(range<=falloff*falloff*d)emit(id,k,2,0,0,1,range,mask);
        else divide(id,k,2,0,0,1,range,mask);
    }
    static constexpr uint noTable=~0u;
    // The 3D scaffold occupies [local grid coverage, scaffold coverage).
    // The filtered root gets the complementary interval at distance.
    bool visit(int id,int level,uint table,float coverage){
        auto& node=model->tree[id];
        if(!node.count)return false;
        V p=bent(node.box.c);
        float radius=node.box.radius;
        if(level&&!visible(p,radius*1.25f+.09f))return false;
        if(level+1<levels){
            bool partial=false;
            for(int i=0;i<8;i++)partial|=visit(id*8+i+1,level+1,table,coverage);
            return partial;
        }
        float d=simd_length(p-space.eye);
        float projected=space.base/max(space.nearZ,d-radius*.43f);
        float split=reference?1:max(opening(node.tile.w,projected),smooth((2.9f-d/radius)/1.28f));
        if(table!=noTable)resolved[table+id-firstLeaf]=split*coverage;
        if(split>0){
            F mask={0,split*coverage,0,0};
            for(uint i=node.first;i<node.first+node.count;i++){
                uint organ=model->order[i];
                if(reference||!model->structural[organ])member(organ,mask);
            }
        }
        return split<1;
    }
    // Estimate overlap of projected crown areas. This only reduces the
    // high-frequency budget for foliage seen through nearer crowns. Never
    // cull a tree or alter the primary branch mesh on this estimate.
    float transmission(V delta,float radius)const{
        float d=simd_length(delta);
        if(d<=2*radius)return 1;
        V ray=delta/d;
        float layers=0;
        for(const auto& b:foreground){
            float z=simd_dot(ray,b.delta);
            if(z<=0||b.range>=d)continue;
            float r=radius*z/d;
            float gap2=simd_length_squared(b.delta-z*ray);
            float reach=b.radius+r;
            if(gap2>=reach*reach)continue;
            float overlap=smooth(1-gap2/(reach*reach))*smooth((d-b.range)/reach)*smooth(z/b.radius)*b.weight;
            layers+=overlap*b.radius*b.radius/(r*r+b.radius*b.radius);
        }
        return 1-.55f*smooth((layers-.24f)/1.48f)*smooth((d/radius-2)*.5f);
    }
    void crown(float lightThrough,float ready=1,float growth=1,float structure=0,float open=0){
        if(reference){visit(0,0,noTable,1);return;}
        auto& root=model->tree[0].box;
        float d=simd_length(bent(root.c)-space.eye);
        float density=space.base/max(space.nearZ,d);
        // Use a wider interval for the whole-crown transition. Begin
        // rolling off 3D detail gently before large projection differences
        // would otherwise be visible in the centre of the blend.
        float coverage=ready*growth*max(structure,max(smooth((model->crownError*density-1)/.88f),smooth((3.f-d/root.radius)/1.3f)));
        if(coverage<ready){
            auto& images=root.radius*focal/max(d,.01f)<3.2f?tiny:cards;
            images.push_back({{0,site,0,0},{coverage,ready,rootAlpha,0}});
        }
        if(!coverage)return;
        // Keep fully joined rings along the trunk, buttresses and leaders.
        if(!model->primaryIndices.empty()&&d>root.radius+space.base*model->primaryError+3&&!f.light.z){
            trunks.push_back({{0,site,0,0},{0,coverage,0,0}});
            stats.geometry+=model->primaryIndices.size()/3;
            stats.parts+=model->primary.size();
            if(focus&&aim.member>=0&&model->structural[aim.member])
                stats.focusFaces=2*columns[int(model->organs[aim.member].shape.x)];
        }else{
            for(uint id:model->primary)member(id,{0,coverage,0,0});
        }
        uint table=noTable;
        // Only allocate a 512-entry table for trees in range of a local
        // grid. Omit the entire scaffold when the grids take over.
        if(d<root.radius+max(2.9f*model->maxRadius,space.base*model->maxError)+3){
            table=uint(resolved.size());
            resolved.resize(table+cells-firstLeaf,1);
            if(!visit(0,0,table,coverage)){resolved.resize(table);return;}
        }
        // Fit blade count to projected occupied area, not nominal height.
        // At sparse sites each leaf keeps its own geometry for longer.
        density*=lightThrough;
        // For low passes a crown can almost touch the eye although its
        // centre is far enough away to merge leaves. Estimate the density
        // at its nearer surface, retaining the same calibrated width law.
        float leafDensity=density;
        if(f.anim.y==4){
            float support=root.radius/max(d,.01f);
            float front=1/max(.33f,1-.80f*support);
            leafDensity*=1+1.83f*(front-.48f)*smooth((support-.042f)/.34f);
            // Prevent an early scaffold from turning into a few oversized
            // leaves. Spend the extra blades on exposed, resolved crowns.
            // A fixed subset over the broadside pass keeps individual
            // branches from growing and shedding leaves on every metre.
            float minimum=min(52.f,.044f*focal)*(.38f+.62f*open);
            leafDensity=max(leafDensity,minimum*smooth(structure*1.7f)*(.55f+.45f*lightThrough));
        }
        float q=model->fraction(leafDensity);
        for(bool wood:{false,true}){
            Spray sample=makeSpray(*model,wood,q,density,site,table,coverage);
            if(!sample.id.w)continue;
            sprays.push_back(sample);stats.geometry+=sample.id.w*2;
        }
    }
    // The smooth taper integrates to q. Use the same geometry, including
    // the fade and real stem diameters, in the calibration and live passes.
    static Spray makeSpray(const Template& t,bool wood,float q,float density,uint site=0,
                           uint table=noTable,float coverage=1){
        if(wood){
            float threshold=t.twigThreshold/max(density,.001f);
            auto end=std::lower_bound(t.radii.begin(),t.radii.end(),threshold,
                [](float r,float threshold){return r>threshold;});
            return {{site,table,1,uint(end-t.radii.begin())},{coverage,threshold,threshold*1.65f,1}};
        }
        float feather=.32f*min(q,1-q);
        auto end=std::lower_bound(t.ranks.begin(),t.ranks.end(),q+feather);
        return {{site,table,0,uint(end-t.ranks.begin())},{coverage,q-feather,q+feather,t.bladeWidth(q)}};
    }
    using Groups=std::vector<Cut*>;
    Recipe shape;
    float projectedRadius=0,overlapRange=0;
    void prepare(const Template& t,const Recipe& recipe,Frame cameraFrame,Aim target){
        model=&t;stats={};aim=target;shape=recipe;
        f=cameraFrame;f.wind=weather(recipe);f.light.x=recipe.autumn;f.light.y=recipe.habit;
        focal=f.anim.x;
        projectedRadius=sqrtf(t.projectedArea/pi);
        overlapRange=focal*f.terrain.w*t.crownError+2*t.tree[0].box.radius+8;
        for(auto& band:batch)for(auto& b:band)b.clear();
        for(auto& b:overlay)b.clear();
        cards.clear();tiny.clear();placements.clear();faint.clear();sprays.clear();resolved.clear();trunks.clear();
    }
    // All templates share one frustum, one near-to-far overlap pass and
    // one subpixel list. Only the emitted draw batches are per template.
    void collect(const Template& t,const Map& map,const View& v,const Recipe& recipe,int w,int h,bool picking=false,
                 const Groups* groups=nullptr){
        prepare(t,recipe,camera(t,map,recipe,v,w,h),v.aim);
        float maxHeight=recipe.height;
        if(groups)for(auto c:*groups)if(c!=this){
            Recipe other=c->shape;other.wind=recipe.wind;
            c->prepare(*c->model,other,f,v.aim);
            maxHeight=max(maxHeight,other.height);
        }
        auto group=[&](int index)->Cut&{
            return groups?*(*groups)[map.slot(v,index)]:*this;
        };
        Space world={xyz(f.eye),xyz(f.right),xyz(f.upward),xyz(f.front),focal*f.terrain.w,f.eye.w,{}};
        V origin=xyz(f.terrain);
        world.farZ=visibilityLimit(map,recipe,v);
        stats.occluded=world.farZ<1e7f;
        foreground.clear();
        auto place=[&](int index){
            auto& s=map.sites[index];
            Cut& out=group(index);
            const auto& tree=*out.model;
            float scale=s.size*out.shape.height/12;
            V root=s.p-origin;
            space=world;
            if(!visible(root+up*(6*scale),scale*(tree.tree[0].box.radius+3)))return;
            out.stats.trees++;
            out.focus=index==aim.site;
            V delta=root+up*(6*scale)-world.eye;
            float z=simd_dot(delta,world.front);
            float height=12*scale*focal/max(.0001f,z);
            if(out.focus)out.stats.pixels=12*scale*focal/max(.0001f,simd_length(delta));
            out.rootAlpha=1;
            if(!picking&&v.groups()>treeTypes&&floorCover(s.specimen,out.shape)){
                float footprint=simd_length((s.p-origin)-world.eye)/(focal*v.effort);
                out.rootAlpha=1-smooth((footprint-.041f)/.046f);
                if(out.rootAlpha<=0){stats.grounded++;return;}
            }
            if(!picking&&height<2.45f){
                float cover=out.rootAlpha;
                out.rootAlpha*=smooth((height-1.4f)/1.05f);
                float x=.5f*w+focal*simd_dot(delta,world.right)/z;
                float y=.5f*h-focal*simd_dot(delta,world.up)/z;
                faint.push_back(F{x,y,height*height*tree.integral.w*(cover-out.rootAlpha),float(groups?map.slot(v,index):0)});
                if(!out.rootAlpha)return;
            }
            Instance instance=plant(s,index,origin,out.shape,v.time);
            out.site=uint32_t(out.placements.size());out.placements.push_back(instance);
            auto local=[&](V p){return turn(p,instance.turn.x,-instance.turn.y);};
            // Distance already includes the inverse placement scale here.
            // Keeping focal length in pixels makes equal angular sizes agree.
            out.space={local(world.eye-root)/scale,local(world.right),local(world.up),local(world.front),
                    world.base,world.nearZ/scale,instance.data,world.farZ/scale};
            float lightThrough=1;
            float radius=out.projectedRadius,range=out.overlapRange;
            if(v.forest&&simd_length_squared(delta)<scale*scale*range*range){
                V centre=delta+up*(scale*1.15f);
                if(!out.focus)lightThrough=transmission(centre,radius*scale);
                float weight=smooth((range-simd_length(delta)/scale)/8);
                foreground.push_back({centre,radius*scale,simd_length(centre),weight});
            }
            out.crown(lightThrough);
        };
        place(aim.site);
        if(v.forest){
            // Submit the nearer tiles first. Only sites capable of 3D
            // detail participate in the small front-to-back overlap pass.
            std::vector<std::pair<float,int>> nearSites;
            std::vector<const Tile*> tiles;
            space=world;
            for(auto& tile:map.tiles)
                if(visible(tile.centre-origin,tile.radius+maxHeight*1.55f))tiles.push_back(&tile);
            V camera=origin+world.eye;
            std::sort(tiles.begin(),tiles.end(),[&](auto a,auto b){
                return simd_length_squared(a->centre-camera)<simd_length_squared(b->centre-camera);
            });
            auto submit=[&](int index){
                if(index==aim.site||(size_t(index)>=map.canopySites&&v.groups()<=treeTypes))return;
                auto& s=map.sites[index];
                auto& out=group(index);
                float scale=s.size*out.shape.height/12;
                V delta=(s.p-origin)-world.eye+up*(6*scale);
                float extent=scale*out.overlapRange;
                if(simd_length_squared(delta)<extent*extent)
                    nearSites.emplace_back(simd_length_squared(delta+up*(1.15f*scale)),index);
                else place(index);
            };
            for(auto tile:tiles)for(int index:tile->sites)submit(index);
            submit(0);
            std::sort(nearSites.begin(),nearSites.end());
            for(auto s:nearSites)place(s.second);
        }
        stats.integrated=int(faint.size());
        auto finish=[&](Cut& c){
            auto& s=c.stats;
            s.patches=int(c.cards.size()+c.tiny.size());
            s.triangles=s.geometry+s.focusFaces*int(v.wire)+2*s.patches;
        };
        if(groups){for(auto c:*groups)finish(*c);}
        else finish(*this);
    }
    Counts total(const Groups* groups)const{
        Counts s=stats;
        if(groups)for(auto c:*groups)if(c!=this){
            auto& other=c->stats;
            s.trees+=other.trees;s.patches+=other.patches;s.parts+=other.parts;
            s.refined+=other.refined;s.blocks+=other.blocks;
            s.depth=max(s.depth,other.depth);s.draws+=other.draws;
            s.geometry+=other.geometry;s.triangles+=other.triangles;
        }
        return s;
    }
};
inline std::vector<uint16_t> gridIndex(int kind,int band){
    std::vector<uint16_t> idx;
    int n=columns[kind]<<band,m=rows[kind]<<band;
    for(int y=0;y<m;y++)for(int x=0;x<n;x++){
        int i=y*(n+1)+x;
        for(int j:{i,i+1,i+n+2,i,i+n+2,i+n+1})idx.push_back(uint16_t(j));
    }
    return idx;
}
} // namespace treelab
