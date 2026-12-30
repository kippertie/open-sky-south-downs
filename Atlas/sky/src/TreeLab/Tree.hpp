#pragma once
#include <simd/simd.h>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <vector>
#include <array>

// Local coordinates in metres, Z up. The recipe creates one branching graph.
// No Metal objects here. One generator can serve many thousands of placements.
namespace treelab {
using V=simd_float3;
using F=simd_float4;
using std::max;
using std::min;
using std::clamp;
constexpr float tau=6.28318531f;
inline V xyz(F a){ return {a.x,a.y,a.z}; }
inline F vec(V a,float w=0){ return {a.x,a.y,a.z,w}; }
inline V polar(float a,float r=1,float z=0){return {r*cosf(a),r*sinf(a),z};}
inline V unit(V a){return a/sqrtf(max(1e-12f,simd_dot(a,a)));}
inline V lerp(V a,V b,float s){return a+(b-a)*s;}
inline float sat(float a){return clamp(a,0.f,1.f);}
inline float smooth(float x){ x=sat(x);return x*x*(3-2*x); }
constexpr V up={0,0,1},sun={-.8f,0,.6f};
inline uint32_t hash(uint32_t v){
    v^=v>>16; v*=0x7feb352d; v^=v>>15; v*=0x846ca68b; return v^(v>>16);
}
struct Random {
    uint32_t state;
    float operator()(float a=0,float b=1){
        state+=0x9e3779b9; return a+(b-a)*float(hash(state)>>8)*(1.f/16777216.f);
    }
    V scatter(){return polar((*this)(0,tau),(*this)(.15f,1.f),(*this)(-1,1));}
};
struct Recipe {
    int seed=413;
    float height=14, spread=1.13f, density=1, leafSize=1, droop=.16f, twist=.65f, girth=1;
    float autumn=.18f, wind=4.5f, stiffness=.6f, damping=.32f, flutter=.6f;
    int habit=0;
    float ramification=1,angle=1,taper=1,spawn=1;
};
inline Recipe preset(int i){
    Recipe r;
    r.habit=i;
    switch(i){
        case 1: r.seed=103; r.height=18; r.spread=.64f; r.density=.78f; r.leafSize=.8f;
            r.droop=.65f; r.twist=.3f; r.girth=.55f; r.stiffness=.28f; break;
        case 2: r.seed=759; r.height=11; r.spread=1.04f; r.droop=1; r.girth=1.2f;
            r.density=1.18f; r.stiffness=.23f; r.flutter=.87f; break;
        case 4: r.height=.42f;r.spread=1.12f;r.droop=.35f;r.stiffness=.14f;r.flutter=.9f;break;
        case 5: r.height=1.86f;r.spread=.94f;r.stiffness=.56f;break;
        case 6: r.height=.67f;r.spread=.81f;r.stiffness=.39f;break;
        case 7: r.height=.29f;r.spread=1.13f;r.stiffness=.23f;break;
        case 3: r.seed=282; r.height=21; r.spread=.48f; r.density=1.12f; r.girth=.73f;
            r.droop=.07f; r.twist=.2f; r.autumn=.85f; r.stiffness=.48f; break;
    }
    return r;
}
struct Node { V p; float r; };
struct Limb {
    std::vector<Node> nodes;
    int order;
    float tone,phase;
    V at(float t) const {
        float f=t*(nodes.size()-1);
        int k=clamp(int(f),0,int(nodes.size())-2);
        return lerp(nodes[k].p,nodes[k+1].p,f-k);
    }
    V tangent(float t) const {return unit(at(t+.03f)-at(t-.03f));}
};
struct Leaf { V root,axis,side; float tone,phase; };

// Estimate transmission by two sweeps through a coarse leaf-area grid.
// Sample half a cell upstream to avoid counting the surface's own leaf.
struct Light {
    static constexpr int n=112, h=68, layer=n*n;
    std::vector<float> area,sky,ray;
    Light():area(layer*h),sky(layer*h),ray(layer*h){}
    V cell(V p) const { return p*5.f+V{n*.5f,n*.5f,2}; }
    void add(V p,float a){
        V v=cell(p);
        int x=int(v.x),y=int(v.y),z=int(v.z);
        if(x>=0&&y>=0&&z>=0&&x<n&&y<n&&z<h)area[x+y*n+z*layer]+=a*25;
    }
    void solve(){
        for(int z=h-2;z>=0;z--)for(int y=1;y<n-1;y++)for(int x=2;x<n-1;x++){
            int k=x+y*n+z*layer,t=k+layer;
            sky[k]=area[k]*.46f+sky[t]*.44f+.14f*(sky[t+1]+sky[t-1]+sky[t+n]+sky[t-n]);
            ray[k]=area[k]*.68f+ray[t-1]*.66667f+ray[t-2]*.33333f;
        }
    }
    float sample(const std::vector<float>& field,V p) const {
        V v=simd_clamp(cell(p)-.5f,V{0,0,0},V{n-1.01f,n-1.01f,h-1.01f});
        int x=int(v.x),y=int(v.y),z=int(v.z),k=x+y*n+z*layer;
        auto row=[&](int j){return field[j]+(field[j+1]-field[j])*(v.x-x);};
        auto plane=[&](int j){return row(j)+(row(j+n)-row(j))*(v.y-y);};
        return plane(k)+(plane(k+layer)-plane(k))*(v.z-z);
    }
    F illumination(V p,float pigment,float phase)const{
        return {expf(-sample(ray,p+sun*.155f)),expf(-.68f*sample(sky,p+up*.17f)),pigment,phase};
    }
};
struct Model {
    Recipe r;
    std::vector<Limb> limbs;
    std::vector<Leaf> leaves;
    Light light;
    Random rng,foliage;
    float radius=0;
    explicit Model(Recipe recipe):r(recipe),rng{uint32_t(r.seed)},foliage{hash(uint32_t(r.seed))}{
        if(r.habit<4)grow();else lowGrowth();
        finish();
    }
private:
    // Keep the growth and foliage random streams separate. Defoliating a
    // branch should not move its neighbours or change the shape of the bole.
    Limb shoot(V base,V delta,float radius,float endRadius,int order,int steps,float arch,float crooked){
        Limb b{{},order,rng(),rng()};
        V w=rng.scatter()*crooked;
        for(int i=0;i<=steps;i++){
            float t=float(i)/steps;
            V p=base+delta*t+(up*arch+w)*sinf(t*tau*.5f);
            if(i&&i<steps)p+=rng.scatter()*crooked*.48f;
            float rad=endRadius+(radius-endRadius)*powf(1-t,.85f*r.taper);
            if(order==0)rad*=1+.61f*expf(-t*30);
            b.nodes.push_back({p,rad});
        }
        return b;
    }
    void dress(const Limb& twig,float tint){
        auto& rand=foliage;
        float phi=rand(0,tau),phase=rand();
        int count=int(rand(12,19)*r.density);
        for(int j=0;j<count;j++){
            float u=.08f+.92f*(j+rand())/count;
            V d=twig.tangent(u);
            V side=unit(simd_cross(d,V{0.013f,.994f,.111f})),other=simd_cross(d,side);
            float a=phi+j*2.55f+rand(-.45f,.45f);
            V out=side*cosf(a)+other*sinf(a);
            V dir=unit(out*rand(.54f,1.f)+d*rand(.27f,1.2f)+up*rand(-.52f,.42f)-up*r.droop*.39f);
            float len=r.leafSize*rand(.129f,.245f);
            V lateral=unit(simd_cross(dir,up+rand.scatter()*.7f))*len*rand(.235f,.39f);
            if(r.habit==2)lateral*=.56f;
            if(float(hash(uint32_t(j)+uint32_t(phase*4294967040.f))>>8)*(1.f/16777216.f)>=r.spawn)continue;
            leaves.push_back({twig.at(u),dir*len,lateral,sat(tint+rand(-.21f,.21f)),phase});
        }
    }
    void branch(const Limb& b){
        int level=b.order;
        if(level==5){dress(b,foliage(.12f,.88f));return;}
        int count=level==1?int(rng(5,8)):level==2?int(rng(3,6)):level==3?int(rng(3,5)):int(rng(4,7));
        if(level<=2)count=max(2,int(roundf(r.ramification*count)));
        float az=rng(0,tau);
        for(int i=0;i<count;i++){
            bool last=i==count-1;
            float start=level==1?.31f:.14f;
            float u=last?1.f:start+(1-start)*(i+rng(.05f,.86f))/(count-1);
            V root=b.at(u),d=b.tangent(u);
            float a=az+i*2.4f+rng(-.51f,.51f);
            V side=unit(simd_cross(d,V{.157f,.979f,.123f}));
            V lateral=side*cosf(a)+simd_cross(side,d)*sinf(a);
            V dir=d*rng(.55f,1.05f)+lateral*r.angle*(last?.32f:rng(.64f,1.3f));
            float pull=r.droop*(level>2?1.07f:.55f);
            dir.z+=.36f-pull+(r.habit==3?.54f:0);
            if(root.z<3.5f)dir.z+=.6f;
            if(level>=3&&r.habit==2)dir.z-=.85f;
            float length=(level==1?1.97f:level==2?1.14f:level==3?.82f:.61f)*rng(.63f,1.37f);
            V delta=unit(dir)*length;
            delta.x*=.64f+.36f*r.spread;delta.y*=.64f+.36f*r.spread;
            float rad=level==1?.076f:level==2?.033f:level==3?.015f:.0064f;
            rad*=rng(.74f,1.19f)*(1.14f-.44f*u)*sqrtf(r.girth);
            Limb child=shoot(root,delta,rad,rad*.25f,level+1,level==1?6:level==2?4:3,
                              length*(.08f+r.droop*.11f),length*(.045f+.09f*r.twist));
            branch(child);
            limbs.push_back(std::move(child));
        }
    }
    // A clump is one template, in the same normalised 12-unit space as
    // a tree. Its individual leaves and shoots remain addressable.
    void lowGrowth(){
        bool grass=r.habit==4,shrub=r.habit==5,heath=r.habit==6;
        int shoots=int((grass?17:shrub?12:heath?29:19)*r.ramification)+3;
        for(int j=0;j<shoots;j++){
            float az=j*2.4f+rng(-.36f,.36f);
            float extent=sqrtf((j+.4f)/shoots);
            float reach=extent*r.spread*(grass?8:shrub?6:heath?7:10);
            float rise=rng(6.f,10.f)*(1-.36f*extent);
            V root=polar(az,reach*(grass?1.f:heath?.5f:.13f),-.06f);
            V tip=polar(az,reach*(grass?.04f:.84f),grass?.62f:shrub||heath?rise:rise*.37f);
            Limb stem=shoot(root,tip,r.girth*(shrub?.18f:.064f),.023f,j?2:0,5,
                            grass?.08f:.51f,r.twist*(grass?.05f:.38f));
            int laterals=grass?1:shrub?9:heath?4:3;
            for(int k=0;k<laterals;k++){
                float a=az+k*2.4f;
                float t=(k+.35f)/laterals;
                V end=polar(a,(shrub?3.f:1.31f)*r.angle,rng(.7f,2.65f));
                Limb lateral=shoot(stem.at(t),end,shrub?.072f:.031f,.012f,3,3,.16f,.12f);
                int n=int((grass?26:shrub?18:heath?13:8)*r.density);
                for(int m=0;m<n;m++){
                    if(foliage()>r.spawn)continue;
                    float u=(m+foliage())/n;
                    float angle=a+2.4f*m+(grass?foliage(-.39f,.39f):0.f);
                    float len=r.leafSize*(grass?rise:shrub?1.1f:heath?.92f:3.1f)*foliage(.64f,1.14f);
                    V dir=unit(polar(angle,r.angle*foliage(.36f,1.f),grass?foliage(.91f,2.25f)-r.droop:heath?1.13f:.73f-r.droop));
                    V side=polar(angle+tau*.25f,len*(grass?.016f:shrub?.28f:heath?.14f:.42f));
                    V origin=grass?stem.at(u):lateral.at(u);
                    float tone=heath&&t>.53f&&u>.3f?.96f:foliage(.16f,.68f);
                    leaves.push_back({origin,dir*len,side,tone,foliage()});
                }
                if(!grass)limbs.push_back(std::move(lateral));
            }
            limbs.push_back(std::move(stem));
        }
    }
    void grow(){
        float az=rng(0,tau);
        V lean=polar(az,rng(.42f,1.29f)*r.twist,9.6f);
        Limb trunk=shoot(up*-.15f,lean,.48f*r.girth,.07f*r.girth,0,18,.03f,.52f*r.twist);
        for(int i=0;i<9;i++){
            float a=az+i*tau/9+rng(-.21f,.21f);
            limbs.push_back(shoot(trunk.at(.035f),polar(a,rng(1.f,1.9f)*sqrtf(r.girth),-.35f),
                                  .29f*r.girth,.012f,1,7,-.115f,.091f));
        }
        int leaders=r.habit==1?12:r.habit==3?18:14;
        for(int i=0;i<leaders;i++){
            float t=(i+rng(.1f,.9f))/leaders;
            float a=az+i*2.4f+rng(-.46f,.46f);
            float u=(r.habit==3?.12f:.205f)+t*(r.habit==3?.88f:.795f);
            V root=trunk.at(i==leaders-1?1:u);
            float w=r.spread*(r.habit==3?3.f:4.45f)*sqrtf(1-t*t)*rng(.68f,1.26f);
            float rise=(r.habit==3?3.4f:2.3f)+rng(-1.28f,1.25f);
            float rad=(.245f-.147f*t)*r.girth*rng(.79f,1.23f);
            Limb leader=shoot(root,polar(a,w,rise),rad,.037f,1,10,rng(-.62f,.52f)+r.droop*.56f,r.twist*.61f);
            branch(leader);
            limbs.push_back(std::move(leader));
        }
        limbs.push_back(std::move(trunk));
    }
    void finish(){
        float top=0;
        for(auto& l:leaves)top=max(top,l.root.z+l.axis.z);
        for(auto& b:limbs)for(auto p:b.nodes)top=max(top,p.p.z);
        float scale=12.f/top;
        for(auto& l:leaves){
            l.root*=scale;l.axis*=scale;l.side*=scale;
            light.add(l.root+l.axis*.5f,simd_length(simd_cross(l.axis,l.side))*1.23f);
            radius=max(radius,simd_length(l.root-up*6)+simd_length(l.axis));
        }
        for(auto& b:limbs)for(auto& p:b.nodes){
            p.p*=scale;p.r*=scale;
            light.add(p.p,min(.08f,p.r*p.r*3.14f));
            radius=max(radius,simd_length(p.p-up*6)+p.r);
        }
        light.solve();
    }
};
} // namespace treelab
