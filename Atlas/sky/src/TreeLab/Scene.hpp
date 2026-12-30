#pragma once
#include "Botany.hpp"
namespace treelab {
constexpr float pi=tau*.5f;
constexpr float closest=.001f, farthest=300000;
struct Basis {V right,upward,front;};
inline Basis basis(float yaw,float elevation){
    V right=polar(yaw), front=polar(yaw+pi*.5f,cosf(elevation),-sinf(elevation));
    return {right,simd_cross(right,front),front};
}
inline Basis sliceBasis(int i){
    if(i==directions-1)return basis(0,pi*.5f);
    return basis((i%headingCount)*tau/headingCount,i>=headingCount?.77f:.02f);
}
inline V turn(V p,float c,float s){return {p.x*c-p.y*s,p.y*c+p.x*s,p.z};}
struct Aim {int site=0,member=-1;float u=.5f,v=.5f;};
struct View {
    float distance=23.5f,yaw=.08f,pitch=-.12f,effort=1,time=0;
    bool forest=false,wire=false,framed=false;
    int palette=1; // Prefix of the loaded recipes in use when the forest is visible.
    int groups()const{return forest?palette:1;}
    int specimen=0; // Follows the selected site even while its neighbours are hidden.
    bool manualAngle=false,holdCentre=false;
    int path=-1; // auto, single or survey framing independent of planted sites
    Aim aim;
    V offset={}; // local metres for dolly easing and free pan
};
struct Frame {
    F eye,right,upward,front;
    F light,wind,anim,terrain;
    F residual={};
};
struct Instance {
    F root,turn,data;
};
struct Counts {
    size_t triangles=0,geometry=0,focusFaces=0;
    int integrated=0,grounded=0,focusDepth=0;
    bool occluded=false;
    int trees=0,patches=0,parts=0,refined=0,blocks=0,depth=0,draws=0;
    float pixels=0;
};
inline float ground(float,float){return 0;}
// Two independently grown forms per habit. Every slot uses the same
// recipe interface as the editor, including its own mechanical response.
constexpr int treeTypes=32, varieties=treeTypes+16;
inline Recipe woodland(int slot){
    Recipe r=preset(slot%4+(slot>=treeTypes?4:0));
    if(slot>=8){
        Random rng{hash(uint32_t(slot)+891)};
        r.seed=int(hash(199u+slot)%999900)+100;
        r.height*=rng(.62f,1.13f);
        r.angle=rng(.59f,1.58f);r.girth=rng(.46f,1.58f);
        r.taper=rng(.64f,1.86f);r.twist=rng(.17f,1.29f);
        r.spread*=rng(.78f,1.23f);r.spawn=rng(.61f,1);
        r.leafSize=rng(.78f,1.42f);r.density=rng(.68f,1.24f);
        r.ramification=rng(.54f,.98f);
        r.autumn=rng(.06f,r.habit==3?.76f:.45f);
        return r;
    }
    switch(slot){
        case 1:r.autumn=.32f;break;
        case 2:r.autumn=.08f;break;
        case 3:r.autumn=.44f;break;
        case 4:r.seed=2761;r.height=17;r.spread=1.32f;r.twist=.91f;r.girth=1.32f;
               r.ramification=.86f;r.angle=1.14f;r.autumn=.29f;break;
        case 5:r.seed=835;r.height=12;r.spread=.82f;r.density=.74f;
               r.twist=.48f;r.angle=1.16f;r.spawn=.84f;r.autumn=.43f;break;
        case 6:r.seed=1961;r.height=8;r.spread=1.34f;r.girth=1.22f;
               r.droop=.79f;r.ramification=.78f;r.autumn=.13f;break;
        case 7:r.seed=60;r.height=16;r.spread=.38f;r.density=.82f;
               r.angle=.74f;r.spawn=.89f;r.twist=.32f;r.autumn=.61f;break;
    }
    return r;
}
// Broad patches with some interleaving. Independent hashes keep the
// existing planting, sizes, rotations, tints and wind phases identical.
inline int variety(uint32_t key,float x,float y){
    float local=sinf(.031f*x+.027f*y)+.71f*cosf(.053f*y-.017f*x);
    float band=cosf(.043f*x-.037f*y)+.55f*sinf(.019f*x+.014f*y);
    uint32_t bits=hash(key^0x2e1c351du);
    int habit=local<-.56f?2:band>.97f?3:band<-.32f?1:0;
    if((bits&255u)<102)habit=(bits>>10)&3;
    return habit+4*int((bits>>20)%(treeTypes/4));
}
struct Site { V p; float size,angle,tint,phase; int specimen=0; };
inline bool floorCover(int id,const Recipe& recipe){
    return id>=treeTypes&&recipe.height<1.f;
}
struct Tile { V centre; float radius; std::vector<int> sites; };
struct Map {
    std::vector<Tile> tiles;
    std::vector<Site> sites={{{0,0,0},1,0,1,0}};
    size_t canopySites=0;
    Map(){
        // Stable 120 m patches. Change the order or residency of tiles freely.
        for(int j=-18;j<=18;j++)for(int i=-18;i<=18;i++){
            float cx=i*120,cy=j*120;
            Tile tile{{cx,cy,ground(cx,cy)+7},112,{}};
            for(int y=-6;y<6;y++)for(int x=-6;x<6;x++){
                uint32_t key=hash(uint32_t(12*i+x)*0x8da6b343u+uint32_t(12*j+y)*0xd8163841u);
                Random rng{key};
                float u=cx+x*10+rng(.45f,9.55f),v=cy+y*10+rng(.45f,9.55f);
                float d=sqrtf(u*u+v*v);
                if(d<17)continue;
                float forest=sinf(.019f*u+.011f*v)+cosf(.025f*v-.01f*u)+
                    .8f*sinf(.042f*u+.035f*v)+.38f*sinf(.083f*v);
                float chance=forest>.28f?.91f:forest>0?.35f:.014f;
                if(fabsf(sinf(.022f*v+.006f*u+.31f*sinf(.02f*u)))<.086f)chance=.81f;
                if(rng()>chance)continue;
                tile.sites.push_back(int(sites.size()));
                sites.push_back({{u,v,ground(u,v)},rng(.47f,1.09f),
                                      rng(-pi,pi),rng(.77f,1.1f),rng(0,tau),variety(key,u,v)});
            }
            if(!tile.sites.empty())tiles.push_back(std::move(tile));
        }
        canopySites=sites.size();
    }
    // One study plot with a feathered margin. No per-blade world sites.
    void plantFloor(){
        if(sites.size()!=canopySites)return;
        for(int j=-6;j<6;j++)for(int i=-6;i<6;i++){
            float cx=16*i+8,cy=16*j+8;
            Tile tile{{cx,cy,1},13,{}};
            for(int y=0;y<24;y++)for(int x=0;x<24;x++){
                uint32_t key=hash(uint32_t(24*i+x)*0x4ad7645du+uint32_t(24*j+y)*0xc8f79669u);
                Random rng{key};
                float u=cx-8+(x+rng())*(2.f/3),v=cy-8+(y+rng())*(2.f/3);
                float d=hypotf(u,v);
                float w=sinf(u*.23f+v*.07f)+cosf(v*.31f-u*.17f)+.48f*sinf((u+v)*.83f);
                float patch=.41f+.39f*sinf(.17f*v-.12f*u)+.16f*w;
                if(d<1.8f||rng()>patch*smooth((96-d)/23))continue;
                int habit=w>1.28f?2:w<-.52f?3:0;
                if(rng()<.025f+.067f*smooth(w))habit=1;
                int slot=treeTypes+habit+4*int(hash(key)%4);
                tile.sites.push_back(int(sites.size()));
                sites.push_back({{u,v,ground(u,v)},rng(.69f,1.29f),rng(-pi,pi),rng(.81f,1.12f),rng(0,tau),slot});
            }
            if(!tile.sites.empty())tiles.push_back(std::move(tile));
        }
    }
    int slot(const View& v,int id)const{
        if(v.groups()==1)return v.specimen;
        int k=sites[id].specimen;
        return k<treeTypes?k%std::min(treeTypes,v.groups()):k;
    }
};

// Static deflection plus the steady-state response of a damped oscillator
// to two travelling wind components. Units here are metres per 12 m tree.
inline float sway(const Recipe& r,float time){
    float w0=1.55f+3.55f*r.stiffness;
    auto response=[&](float w){
        float q=w/w0,a=1-q*q,b=2*r.damping*q;
        return (a*sinf(w*time)-b*cosf(w*time))/max(.09f,a*a+b*b);
    };
    float load=r.wind*r.wind*.0045f/(.32f+1.45f*r.stiffness);
    return 1.8f*tanhf(load*(1+.35f*response(1.67f)+.18f*response(2.94f))/1.8f);
}

// Each frame is relative to the chosen tree's root. World positions a
// kilometre from the map origin never subtract at leaf scale on the GPU.
inline F weather(const Recipe& r){return {r.wind,r.stiffness,r.damping,r.flutter};}
inline Instance plant(const Site& s,int id,V origin,const Recipe& r,float time){
    float phase=s.phase*.39f-s.p.x*.058f;
    return {vec(s.p-origin,s.size*r.height/12),{cosf(s.angle),sinf(s.angle),s.tint,float(id)},
            {time,sway(r,time+phase),s.phase,s.angle}};
}
inline V moving(const Organ& o,Point p,F wind,F gust){
    return motion(p.p,p.flex,o.shape.x==0?p.uv.x:0,o.light.w,wind,gust);
}
inline V locate(const Template& t,const Map& map,const Recipe& r,const View& v){
    auto s=plant(map.sites[v.aim.site],v.aim.site,map.sites[v.aim.site].p,r,v.time);
    V point=up*6;
    if(v.aim.member>=0&&!v.holdCentre){
        auto& o=t.organs[v.aim.member];
        point=moving(o,evaluate(o,v.aim.u,v.aim.v),weather(r),s.data);
    }
    if(v.framed)point=lerp(point,up*6,smooth((v.distance/s.root.w-1.7f)/18.f));
    return turn(point,s.turn.x,s.turn.y)*s.root.w+v.offset;
}
inline Frame camera(const Template& t,const Map& map,const Recipe& r,const View& v,int w,int h){
    V target=locate(t,map,r,v),origin=map.sites[v.aim.site].p;
    float pitch=v.pitch;
    if(v.framed&&!v.manualAngle){
        float span=v.distance/(r.height*map.sites[v.aim.site].size);
        bool survey=v.path<0?v.forest:bool(v.path);
        float distant=survey?.64f:(-.115f+.20f*smooth((span-2)/4));
        pitch+=(distant-pitch)*smooth((span-.42f)/1.25f);
    }
    if(target.z>0)pitch=max(pitch,asinf(clamp((min(.21f,.8f*target.z)-target.z)/v.distance,-1.f,1.f)));
    auto b=basis(v.yaw,pitch);
    V eye=target-b.front*v.distance;
    float tanV=max(.4142f,.54f*h/w);
    return {vec(eye,clamp(v.distance*.035f,.00005f,.12f)),vec(b.right,tanV*w/h),vec(b.upward,tanV),vec(b.front),
        {r.autumn,float(r.habit),float(v.wire),v.time},weather(r),
        {h*.5f/tanV,float(v.forest),v.distance,float(h)},vec(origin,v.effort/tolerance)};
}
// Convenient starting targets. Manual picking can bind any member and UV.
inline Aim exemplar(const Template& t,int kind,int site=0){
    if(!kind&&!t.leaves)kind=1;
    auto eye=-basis(kind==2?.08f:.48f,kind==2?.03f:.46f).front;
    float best=-1e6;Aim a;a.site=site;
    std::vector<std::pair<float,int>> candidates;
    for(size_t i=0;i<t.organs.size();i++){
        const auto& o=t.organs[i];
        if((kind==0&&o.shape.x!=0)||(kind==1&&o.shape.x!=1)||(kind==2&&o.shape.x!=3))continue;
        V c=t.bounds[i].c;
        if(kind==2&&c.z<0)continue;
        float q=simd_dot(c,eye);
        if(!kind)q+=1.85f*fabsf(simd_dot(xyz(o.end),eye))+.85f*o.shape.z-.34f*fabsf(unit(xyz(o.east)).z);
        if(kind==1){
            q-=fabsf(o.origin.w-.013f)*67.f+1.32f*fabsf(simd_dot(eye,unit(xyz(o.end)-xyz(o.origin))));
            if(o.origin.w>.008f)candidates.emplace_back(-q,int(i));
        }
        if(kind==2)q-=1.75f*fabsf(c.z-1.34f);
        if(q>best){best=q;a.member=int(i);}
    }
    if(kind==1){
        std::sort(candidates.begin(),candidates.end());
        float score=-1e6;
        // Prefer a stretch clear of nearby foliage and intervening forks.
        for(size_t j=0;j<min(candidates.size(),size_t(36));j++){
            int index=candidates[j].second;auto& o=t.organs[index];
            for(float v:{.33f,.5f,.67f}){
                V point=lerp(xyz(o.origin),xyz(o.end),v);
                float clearance=.17f;
                for(size_t k=0;k<t.bounds.size();k++){
                    if(int(k)==index)continue;
                    V delta=t.bounds[k].c-point;
                    float along=max(0.f,simd_dot(delta,eye));
                    if(along>2.5f||simd_dot(delta,eye)<-.23f)continue;
                    float gap=simd_length(delta-eye*along)-.68f*t.bounds[k].radius;
                    clearance=min(gap,clearance);
                    if(clearance<-.2f)break;
                }
                float value=10.f*clearance-candidates[j].first;
                if(value>score){score=value;a.member=index;a.v=v;}
            }
        }
    }
    if(kind&&a.member>=0){
        auto& o=t.organs[a.member];
        best=-2;
        for(int j=0;j<120;j++){
            float u=j/120.f;
            float q=simd_dot(evaluate(o,u,a.v).n,eye);
            if(q>best){best=q;a.u=u;}
        }
    }
    return a;
}
} // namespace treelab
