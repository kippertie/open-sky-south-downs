inline float4 treeClip(float3 ray,constant Camera& cam){
    return float4(dot(ray,cam.right.xyz)/cam.right.w,dot(ray,cam.up.xyz)/cam.up.w,.045f,dot(ray,cam.forward.xyz));
}
template<bool clear>
inline half4 groveColour(half4 tint,float3 ray,constant Camera& cam,texture2d<float> detailMap,
                          texture2d<float> castLight,texture2d<float> water,texture2d<float> depthCloud,
                          texture2d<float> nearHills,texture2d<float> farHills,texture2d<float> projection){
    // Same outdoor grade and aerial perspective as the surface shader.
    float3 p=ray+cam.eye.xyz;
    float d=length(ray);
    float visibility=hillLight(p,cam,nearHills,farHills,true).x;
    auto grade=skylight::summer(tint.r,tint.g,tint.b,d,true);
    float3 rgb=float3(grade.r,grade.g,grade.b);
    if(clear||cam.motion.z>0.f){
        float cloudSun=clear?1.f:beamAt(p,cam,castLight);
        float direct=cloudSun*visibility;
        rgb=groundBackscatter(rgb,p,cam,direct,projection);
        auto k=skylight::outdoor(direct,cam.sun.z);
        // Keep nearby, backlit canopies dark against the brighter air.
        float back=smoothstep(.35f,.96f,dot(ray/d,cam.sun.xyz))*(1.f-smoothstep(.075f,.5f,cam.sun.z));
        rgb*=1.f-float3(.16f,.135f,.086f)*back*direct;
        rgb=linearLight(rgb)*linearLight(float3(k.r,k.g,k.b)*ridgeFill(visibility,cam));
        float glare=dot(ray/d,cam.sun.xyz);
        auto air=skylight::airlight(glare,cam.eye.z,d,cloudSun,cam.sun.z);
        rgb=mix(linearLight(float3(air.r,air.g,air.b))*1.28f,rgb,aerialTransmission(d,p.z,glare,cam));
        float airPath=d;
        float2 uv=0.f;
        if(!clear&&(cam.eye.z>500.f||p.z>500.f||cam.motion.z>=8.f||cam.breeze.extinction>0.f)){
            float4 clip=treeClip(ray,cam);
            uv=.5f+float2(.5f,-.5f)*clip.xy/max(.045f,clip.w);
            float2 rg=depthCloud.sample(firstHit,uv,level(0.f)).rg;
            float front=(rg.x+rg.y*256.f)*255.f;
            if(front>0.f&&d>front){
                rgb=throughCloud(rgb,uv,water,ray/d,front,cam,projection,airPath);
            }
        }
        rgb=scatterPath<clear>(rgb,ray/d,airPath,cam,castLight,nearHills,farHills);
        if(!clear)rgb=scatterRain(rgb,uv,ray/d,d,cam,depthCloud,castLight,nearHills,farHills);
        if(!clear)rgb=fogVolume(rgb,ray/d,airPath,cam);
    }else{
        rgb=groundBackscatter(rgb,p,cam,visibility,projection);
        rgb*=1.f-float3(.46f,.407f,.315f)*(1.f-visibility);
        float cloud=detailMap.sample(tiles,(p.xy-cam.motion.xy*1800.f)*.000119f,level(0.f)).r;
        rgb*=float3(.79f,.816f,.88f)+float3(.27f,.239f,.156f)*smoothstep(.28f,.68f,cloud);
        rgb=mix(linearLight(haze)*1.28f,linearLight(rgb),aerialTransmission(d,p.z,dot(ray/d,cam.sun.xyz),cam));
        rgb=scatterPath(rgb,ray/d,d,cam,castLight,nearHills,farHills);
    }
    return half4(displayColour(rgb,float(tint.a)));
}

// Included in both Objective-C++ and the compiled Metal source. UV maps a
// real leaf or a complete internode. All distances here are model metres.
#ifdef __METAL_VERSION__
#define LOCAL thread
#else
#pragma once
#include "Tree.hpp"
namespace treelab {
using float2=simd_float2;
using float3=V;
using float4=F;
using uint=uint32_t;
using std::sin;using std::cos;using std::exp;using std::round;using std::abs;
using std::sqrt;using std::pow;
inline V cross(V x,V y){return simd_cross(x,y);}
inline float dot(V x,V y){return simd_dot(x,y);}
inline V normalize(V x){return unit(x);}
inline float saturate(float x){return sat(x);}
#define LOCAL
#endif
struct Organ {
    float4 origin,end;         // centreline endpoints + radii
    float4 east,north;         // leaf vectors or transported radii
    float4 lastEast,lastNorth;
    float4 light;              // sun, sky, pigment, wind phase
    float4 shape;              // class, displacement error, length or perimeter, v origin
};
struct Point {float3 p,n;float2 uv; float flex;};
inline float ease(float x){float a=saturate(x);return a*a*(3.f-2.f*a);}
inline float3 vector3(float4 a){return float3{a.x,a.y,a.z};}
inline Point evaluate(LOCAL const Organ& s,float u,float v){
    constexpr float turn=6.28318530718f;
    Point z;
    if(s.shape.x==0){
        float3 axis=vector3(s.east),side=vector3(s.north),n=vector3(s.end);
        float len=s.shape.z;
        if(s.lastEast.w>0){
            float width=(1-u)*(.76f+.92f*u);
            float y=(2*v-1)*width;
            float edge=sqrt(dot(side,side));
            float curl=.23f*u*u;
            float fold=edge*(.18f*abs(y)+.044f*y*y);
            z.p=vector3(s.origin)+axis*u+side*y-curl*len*float3{0,0,1}-n*fold;
            z.n=normalize(n+normalize(side)*(.25f*y)+normalize(axis)*(.46f*u));
            z.uv=float2{u,y};z.flex=1;
            return z;
        }
        float width=pow(max(.0000001f,sin(u*3.14159265f)),.79f);
        if(u==0||u==1)width=0;
        float y=(2*v-1)*width;
        float rib=(u-abs(y)*(.129f+.11f*u)-.024f*y*y)*8+(y<0?.35f:0);
        float tooth=sin(rib*3.14159265f);
        float phase=s.light.w*turn;
        y*=1-.117f*tooth*tooth*tooth*tooth-.019f*sin(214*u+17*y+phase)-.008f*sin(633*u+phase);
        float w=abs(y);
        float main=exp(-w/(.009f+.022f*(1-u)));
        float vein=exp(-22.f*abs(rib-round(rib)))*(1-w);
        float curl=.22f*u*u-.045f*sin(u*3.14159265f);
        float relief=.0075f*main+.0025f*vein+.00075f*sin(92*u+7*y)*sin(y*72)
                    +.00016f*sin(437*u+37*y+phase)*sin(y*177+u*28);
        float fold=.057f*y*y+.022f*w-relief;
        z.p=vector3(s.origin)+axis*u+side*y-len*(float3{0,0,curl}+n*fold);
        z.n=normalize(n+normalize(side)*(.46f*y+.12f*main*(y<0?-1:1))+
                            normalize(axis)*(.44f*u-.14f*cos(u*3.14159f)));
        z.uv=float2{u,y};z.flex=1;
    }else{
        float t=u==1.f?0.f:u*turn;
        float3 x=vector3(s.east)*(1-v)+vector3(s.lastEast)*v;
        float3 y=vector3(s.north)*(1-v)+vector3(s.lastNorth)*v;
        float3 n=normalize(x*cos(t)+y*sin(t));
        float r=s.origin.w*(1-v)+s.end.w*v;
        float h=s.shape.w+v*s.east.w;
        float flow=1.25f*sin(t*6+h*5)+.49f*sin(t*13-h*17);
        float groove=.5f+.5f*cos(t*19+flow);
        float grain=sin(t*47+h*14+flow*2)*sin(t*23+h*32);
        float chip=sin(t*139+h*196+flow)*sin(t*163-h*89+2.f*grain);
        float d=1+.05f*sin(5*t+h*.85f)-.049f*groove*groove*groove*groove
                    +.009f*grain+.0027f*chip+.00042f*sin(t*607+193*h+chip)*sin(843*h+flow);
        z.p=vector3(s.origin)*(1-v)+vector3(s.end)*v+n*r*d;
        z.n=n;
        z.uv=float2{u*s.shape.z,h};
        z.flex=max(0.f,1-r*18);
    }
    return z;
}
inline float3 motion(float3 p,float flex,float leaf,float phase,float4 wind,float4 gust){
    float h=saturate(p.z/12.f);
    float t=gust.x;
    float w=wind.x*(1-.62f*wind.y);
    float wave=sin(t*3.67f+dot(p,float3{.47f,1.32f,-.76f})+gust.z);
    float dx=gust.y*h*h;
    flex+=(.94f-flex)*ease((p.z-.8f)/3.7f);
    p.x+=dx+flex*h*w*.021f*wave;
    p.y+=.23f*dx+flex*h*w*.013f*cos(t*2.78f+p.y+gust.z);
    p.z-=dx*dx*.046f+flex*h*w*.01f*wave;
    if(leaf>0)p.z+=leaf*wind.w*min(wind.x,10.f)*.005f*sin(t*(8+.32f*wind.x)+phase*29+p.x*3+p.y);
    return p;
}
#undef LOCAL
#ifndef __METAL_VERSION__
}
#endif

constant float3 sun=float3(-.8,0,.6);
constant float tau=6.28318531;
constant float3 mist=float3(.825,.853,.798);
constexpr sampler linearMip(address::repeat,filter::linear,mip_filter::linear);
constexpr sampler clamped(address::clamp_to_edge,filter::linear,mip_filter::linear);
struct Frame {
    float4 eye,right,upward,front;
    float4 light,wind,anim,terrain,residual;
};
struct Instance {float4 root,turn,data;};
struct BaseVertex {float4 p,n,st;};
struct Block {uint4 id;float4 tile,mask;};
struct Patch {uint4 id;float4 mask;};
struct Region {float4 sphere,tile;};
float4 project(float3 d,constant Frame& f){
    d-=f.residual.xyz;
    return float4(dot(d,f.right.xyz)/f.right.w,dot(d,f.upward.xyz)/f.upward.w,
                  f.eye.w,dot(d,f.front.xyz));
}
float3 rotate(float3 p,float2 cs){return float3(p.x*cs.x-p.y*cs.y,p.x*cs.y+p.y*cs.x,p.z);}
float2 corner(uint i){return float2((i&1)?1:-1,(i&2)?1:-1);}
float3 aerial(float3 col,float d){return mix(col,mist,.59f*(1-exp(-max(d-32,0.f)*.00042f)));}
// The Downs flight uses the same transfer for a resolved branch and
// its prefiltered crown. The original catalogue remains unmodified.
float3 downsAir(float3 rgb,float d){
    float far=smoothstep(950.f,7600.f,d);
    float3 air=mix(float3(.56f,.655f,.785f),float3(.45f,.60f,.79f),far);
    return mix(rgb,air,1-exp(-max(d-60,0.f)*.000078f));
}
float3 downsWood(float3 rgb,float depth,float elevation){
    float y=dot(rgb,float3(.26f,.64f,.10f));
    // Darken the interiors more than the directly illuminated leaves.
    float light=.645f+.295f*smoothstep(.08f,.77f,y);
    float3 col=rgb*light*float3(.93f,.99f,.83f)+float3(.004f,.004f,.018f);
    // Screened crowns lose chroma as they recede. Keep a little
    // blue skylight in the cavities instead of crushing them to black.
    float stand=smoothstep(12.f,64.f,depth);
    float value=dot(col,float3(.26f,.64f,.10f));
    col=mix(col,float3(value),.073f+.077f*stand);
    col*=float3(1.f,.985f,.934f)*(1-.13f*stand-.073f*smoothstep(88.f,250.f,depth));
    col+=float3(.018f,.014f,.011f)*(1-smoothstep(.09f,.42f,value));
    return mix(col,float3(value),.095f)*elevation;
}
// Give a whole pixel's four samples complementary owners. Dither only
// the fractional sample and rotate the order to avoid subpixel bias.
struct Sampled {
    float4 colour [[color(0)]];
    uint mask [[sample_mask]];
};
uint samplesBelow(float2 p,float weight){
    if(weight<=0)return 0u;
    if(weight>=1)return 15u;
    uint2 pixel=uint2(p);
    uint hash=pixel.x*0x8da6b343u+pixel.y*0xd8163841u;
    hash=(hash^(hash>>16))*0x7feb352du;
    // Triangular dither makes the rounding noise independent of the
    // nearest quarter. Taper the extra half-step at zero and full cover
    // so every threshold is monotone and remains unbiased.
    float wanted=4*weight;
    float spread=min(1.f,2*min(wanted,4-wanted));
    float noise=(float(hash&1023u)/1024.f-.5f)*spread;
    uint n=uint(wanted+float(hash>>16)/65536.f+noise);
    uint bits=(1u<<n)-1u;
    uint k=(hash>>10)&3u;
    return ((bits|(bits<<4))>>k)&15u;
}
uint sampleInterval(float2 p,float2 range){
    return samplesBelow(p,range.y)&~samplesBelow(p,range.x);
}
// The single-sample ID pass follows one of the rendered owners.
void coverage(float2 p,float2 range){
    if((sampleInterval(p,range)&1u)==0u)discard_fragment();
}
struct Plant {
    float4 position [[position]];
    float2 uv;
    float3 normal;
    float4 light;
    float4 meta [[flat]];
    float depth;
    float2 domain;
    uint2 tag [[flat]];
};
constant uint offsets[4]={0,1,9,73};
vertex Plant bake(uint id [[vertex_id]],uint layer [[instance_id]],constant Frame& f [[buffer(0)]],
                 const device BaseVertex* verts [[buffer(1)]],const device uint* owner [[buffer(2)]],
                 const device Region* regions [[buffer(3)]],const device Organ* organs [[buffer(4)]]){
    BaseVertex a=verts[id];uint k=uint(a.st.w);Organ o=organs[k];
    Region reg=regions[offsets[layer]+(owner[k]>>(3*(3-layer)))];
    float3 d=a.p.xyz-reg.sphere.xyz;
    float2 xy=reg.tile.xy+float2(dot(d,f.right.xyz),-dot(d,f.upward.xyz))*reg.tile.z/reg.sphere.w;
    float4 pos=float4((xy-f.anim.x)*float2(1,-1)/f.anim.x,.5-dot(d,f.front.xyz)*.018,1);
    float relief=.5f-.5f*dot(d,f.front.xyz)/reg.sphere.w;
    return {pos,a.st.xy,a.n.xyz,float4(o.light.xyz,1),float4(0,1,float(o.shape.x==0),o.shape.x),relief,float2(0),uint2(0)};
}
constant uint2 gridBase[4]={{4,2},{4,1},{8,1},{16,1}};
vertex Plant grow(uint id [[vertex_id]],uint i [[instance_id]],constant Frame& f [[buffer(0)]],
                  const device BaseVertex* verts [[buffer(1)]],const device Organ* organs [[buffer(2)]],
                  const device Block* blocks [[buffer(3)]],const device Instance* sites [[buffer(4)]]){
    Block b=blocks[i];
    Organ o=organs[b.id.x];
    Instance t=sites[b.id.y];
    uint kind=uint(o.shape.x),depth=b.id.z;
    float2 uv;
    Point p;
    if(depth==0&&b.id.w!=~0u){
        BaseVertex a=verts[b.id.w+id];
        p={a.p.xyz,a.n.xyz,a.st.xy,a.st.z};uv=float2(a.p.w,a.n.w);
    }else{
        uint2 count=gridBase[kind]<<min(2u,depth);
        uint n=count.x+1;
        uv=b.tile.xy+b.tile.z*float2(id%n,id/n)/float2(count);
        // Collapse a dyadic grid onto the exact coarser diagonal. Equal
        // domain points use the same distance on both sides of a tile edge.
        // At zero weight degenerate triangles disappear without a jump.
        uint2 lattice=gridBase[kind]<<depth;
        uint2 j=uint2(round(uv*float2(lattice)));
        for(uint l=depth;l>0;--l){
            if(any((j&1u)!=0u)){
                Point q=evaluate(o,uv.x,uv.y);
                float3 bend=motion(q.p,q.flex,kind==0?q.uv.x:0,o.light.w,f.wind,t.data);
                float3 d=(t.root.xyz-f.eye.xyz)+rotate(bend,t.turn.xy)*t.root.w;
                uint order=kind==0&&o.lastEast.w>0?2u:1u;
                float range=b.tile.w*t.root.w/float(1u<<(order*(l-1)));
                float ratio=range/max(f.eye.w,length(d));
                if(ratio>=1.62f)break;
                float2 parent=float2(j&~1u)/float2(lattice);
                uv=mix(parent,uv,smoothstep(1.f,1.62f,ratio));
                if(ratio>1)break;
            }
            j>>=1;lattice>>=1;
        }
        p=evaluate(o,uv.x,uv.y);
    }
    float3 q=motion(p.p,p.flex,kind==0?p.uv.x:0,o.light.w,f.wind,t.data);
    float4 pos=project((t.root.xyz-f.eye.xyz)+rotate(q,t.turn.xy)*t.root.w,f);
    // A negative leaf profile denotes the actual curved blade. Wood
    // keeps the organ class in this lane, as does the tree inspector.
    float profile=kind==0&&f.anim.y==4&&f.light.y!=4?-1.f:o.shape.x;
    return {pos,p.uv,rotate(p.n,t.turn.xy),float4(o.light.xyz,t.turn.z),
        float4(b.mask.xy,float(kind==0),profile),pos.w,uv,uint2(b.id.x,uint(t.turn.w))};
}
// One instance for the entire connected base mesh of a placement's
// principal branches. Same coordinates, UV and wind as the local pass.
vertex Plant trunk(uint id [[vertex_id]],uint i [[instance_id]],constant Frame& f [[buffer(0)]],
                  const device BaseVertex* verts [[buffer(1)]],const device Organ* organs [[buffer(2)]],
                  const device Patch* patches [[buffer(3)]],const device Instance* sites [[buffer(4)]]){
    Patch b=patches[i];Instance t=sites[b.id.y];
    BaseVertex a=verts[id];uint k=uint(a.st.w);Organ o=organs[k];
    float3 q=motion(a.p.xyz,a.st.z,0,o.light.w,f.wind,t.data);
    float4 pos=project((t.root.xyz-f.eye.xyz)+rotate(q,t.turn.xy)*t.root.w,f);
    return {pos,a.st.xy,rotate(a.n.xyz,t.turn.xy),float4(o.light.xyz,t.turn.z),
        float4(b.mask.xy,0,o.shape.x),pos.w,float2(a.p.w,a.n.w),uint2(k,uint(t.turn.w))};
}
struct Facet {float4 centre,axis,side,light,info;};
struct Spray {uint4 id;float4 lod;};
vertex Plant scaffold(uint id [[vertex_id]],uint i [[instance_id]],constant Frame& f [[buffer(0)]],
                      const device Facet* facets [[buffer(1)]],const device Spray* sprays [[buffer(2)]],
                      const device float* resolved [[buffer(3)]],const device Instance* sites [[buffer(4)]]){
    Spray s=sprays[i];
    Instance t=sites[s.id.x];Facet a=facets[id>>2];
    uint j=id&3;
    float low=s.id.y==~0u?0:resolved[s.id.y+uint(a.info.y)];
    if(low>=s.lod.x)return {float4(2,2,0,1)};
    float3 q,n;
    float2 st,uv;
    bool leaf=s.id.z==0;
    float profile=leaf?0.f:a.info.z;
    if(leaf){
        float fade=s.lod.y==s.lod.z?1:1-smoothstep(s.lod.y,s.lod.z,a.centre.w);
        float qMean=(s.lod.y+s.lod.z)*.5f;
        // Fade the blade's lighting towards that of the leaves it replaces.
        // Use expected area, independent of this sample's entrance fade.
        float scale=s.lod.w*sqrt(qMean+(1-qMean)/a.axis.w);
        float size=scale*sqrt(fade);
        float amount=.33f*smoothstep(1.8f,6.4f,scale);
        float3 mean=float3((uint3(uint(a.info.w))>>uint3(0,8,16))&255u)/255;
        a.light.xyz=mix(a.light.xyz,mean,amount);
        float x=j==0?-1:j==3?1:0;
        float y=j==1?-1:j==2?1:0;
        float3 side=a.side.xyz,axis=a.axis.xyz;
        float3 normal=normalize(cross(side,axis));
        if(normal.z<0)normal=-normal;
        float width=1+.33f*smoothstep(1.f,6.f,size);
        // A resolved, rounded lamina needs room beside the shoulders
        // of its fitted diamond. Keep the midrib endpoints and fold.
        // Every vertex uses the same estimate, including in the ID pass.
        if(f.anim.y==4&&f.light.y!=4){
            float3 delta=(t.root.xyz-f.eye.xyz)+rotate(a.centre.xyz,t.turn.xy)*t.root.w;
            float pixels=2*size*t.root.w*length(axis)*f.anim.x/max(f.eye.w,length(delta));
            profile=smoothstep(6.f,23.f,pixels);
        }
        float3 p=a.centre.xyz+size*(axis*(x/width)+side*(a.side.w*y*width*(1+.37f*profile))+
                                    normal*(a.info.z*abs(y)));
        n=normalize(normal+.46f*y*normalize(side)+(.24f+.32f*x)*normalize(axis));
        st=float2(.5f+.5f*x,y);uv=float2(st.x,.5f+.5f*y);
        q=motion(p,1,st.x,a.light.w,f.wind,t.data);
    }else{
        // Both endpoints lie on the real branch. Only the local diameter
        // turns towards the eye, so perspective, sway and depth are retained.
        float u=float(j>>1),side=float(j&1)*2-1;
        float4 end=mix(a.centre,a.axis,u);
        float3 tangent=a.axis.xyz-a.centre.xyz;
        float3 view=rotate((f.eye.xyz-t.root.xyz)/t.root.w,t.turn.xy*float2(1,-1))-end.xyz;
        float3 lateral=cross(tangent,view);
        lateral=dot(lateral,lateral)<1e-12f?a.side.xyz:normalize(lateral);
        float radius=end.w*smoothstep(s.lod.y,s.lod.z,a.side.w)*(a.info.z==1?.91f:1.f);
        float3 p=end.xyz+side*radius*lateral;
        n=normalize(side*lateral+.53f*normalize(view));
        float angle=atan2(dot(n,cross(normalize(tangent),a.side.xyz)),dot(n,a.side.xyz))/tau;
        uv=float2(fract(angle),u);
        st=float2(uv.x*radius*tau,a.info.w+u*length(tangent));
        q=motion(p,max(0.f,1-18*end.w),0,a.light.w,f.wind,t.data);
    }
    float4 pos=project((t.root.xyz-f.eye.xyz)+rotate(q,t.turn.xy)*t.root.w,f);
    return {pos,st,rotate(n,t.turn.xy),float4(a.light.xyz,t.turn.z),
        float4(low,s.lod.x,float(leaf),profile),pos.w,uv,uint2(uint(a.info.x),uint(t.turn.w))};
}
// The projected blade and the 4 x 2 base mesh share Surface.h's
// alternating ribs. At macro scales the displaced edge takes over.
struct LeafContour {
    float v,rib,resolve,opacity;
};
LeafContour lamina(Plant p){
    float u=p.uv.x,v=p.uv.y;
    float profile=max(0.f,p.meta.w);
    float2 stepUV=fwidth(p.uv);
    float footprint=max(stepUV.x,.23f*stepUV.y);
    float resolve=1-smoothstep(.030f,.132f,footprint);
    float across=abs(v)*(1+.37f*profile);
    float y=across*(1+.25f*profile);
    float rib=(u-y*(.129f+.11f*u)-.024f*y*y)*8+(v<0?.35f:0.f);
    float tooth=sin(3.14159265f*rib);
    float phase=float(p.tag.x%113u)*.61f;
    float nick=.117f*tooth*tooth*tooth*tooth+.025f*sin(39*u+phase+7*v);
    // Integral of the parabolic half-width is 2/3. Scaling by
    // .8 and allowing for the teeth recovers the diamond's 1/2.
    float curve=4*u*(1-u)*(1-nick);
    float width=mix(1-abs(2*u-1),.8f*curve,profile);
    float trim=smoothstep(0.f,.24f,profile);
    if(p.meta.w<0){
        width=curve;
        trim=resolve*smoothstep(.004f,.016f,footprint);
    }
    // The hardware already filters triangle edges. Only soften
    // the additional interior cut, especially on a glancing view.
    float ramp=.68f*(stepUV.y+stepUV.x*(.55f+2.5f*abs(2*u-1)));
    float aa=max(.0002f,min(ramp,p.meta.w<0?.11f:.24f*profile));
    float opacity=1-trim*saturate(.5f+(across-width)/aa);
    return {v<0?-y:y,rib,resolve,opacity};
}
uint marginSamples(float2 pixel,float opacity){
    // Decorrelate the rim from the ownership test. Only remove
    // samples from this representation's complementary interval.
    return samplesBelow(pixel+float2(71,113),opacity);
}
fragment float4 identify(Plant p [[stage_in]]){
    coverage(p.position.xy,p.meta.xy);
    if(p.meta.z>0&&p.meta.w!=0){
        if((marginSamples(p.position.xy,lamina(p).opacity)&1u)==0u)discard_fragment();
    }
    return float4(float2(p.tag)+1,p.domain);
}
fragment Sampled edge(Plant p [[stage_in]]){
    return {p.meta.z==1?float4(.012,.084,.075,.68):float4(.58,.76,.53,.78),sampleInterval(p.position.xy,p.meta.xy)};
}
float2 jitter(float2 cell){
    float3 p=fract(cell.xyx*float3(.1031,.1030,.0973));
    p+=dot(p,p.yzx+33.33);
    return fract((p.xx+p.yz)*p.zy);
}
float3 cells(float2 uv){
    float2 p=floor(uv),q=fract(uv);
    float a=8,b=8,seed=0;
    for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
        float2 o=float2(i,j),id=jitter(p+o);
        float2 d=o+.12+.76*id-q;
        float r=dot(d,d);
        if(r<a){b=a;a=r;seed=id.x;}else b=min(b,r);
    }
    return float3(sqrt(b)-sqrt(a),seed,sqrt(a));
}
float3 inspectSurface(float3 colour,int kind,float2 uv,float3 n,float2 dx,float2 dy,float3 view,
                      float3 across,float3 above,texture2d<float> noise,float birch,float organ,bool grass,float3 sun){
    // Pixels per unit coordinate. The individual features are gated by their
    // shorter dimension, rather than a single camera-distance switch.
    float2 footprint=max(sqrt(dx*dx+dy*dy),float2(.000001));
    float scale=1.f/max(footprint.x,footprint.y*.23);
    float3 outColour=colour;
    if(kind==1){
        float fade=smoothstep(14.f,94.f,scale);
        if(fade==0)return colour;
        float u=uv.x,v=uv.y,y=abs(v);
        float side=v<0?1.f:0.f;
        float2 q=float2(u,v*.24f);
        float2 dqdx=float2(dx.x,dx.y*.24),dqdy=float2(dy.x,dy.y*.24);
        float age=noise.sample(linearMip,q*1.7,gradient2d(dqdx*1.7,dqdy*1.7)).a;
        float envelope=max(.001f,min(min(u*2.78f,(1-u)*2.53f),.97f-.2222f*u));
        float radial=y/envelope;
        float rib=(u-y*(.129+.11*u)-.024*y*y+.011*age)*8+.35*side;
        float notch=pow(abs(sin(rib*3.14159)),3.5f);
        float rim=1-fade*(.041+.13*notch+.016*sin(u*214+v*17));

        float x=abs(fract(rib+.5)-.5);
        float midWidth=.010+.038*(1-u);
        float main=1-smoothstep(.003,midWidth+footprint.y,y);
        float ribWidth=.016+.032*(1-y);
        float vein=(1-smoothstep(.002,ribWidth+3/scale,x))*smoothstep(30.f,148.f,scale);
        float fork=abs(fract(3.7*abs(fract(rib+.5)-.5)+y*6+u*2+.04*sin(47*v))-.5);
        float fine=(1-smoothstep(.001,.051+10/scale,fork))*smoothstep(140.f,620.f,scale);
        if(grass){
            float lines=v*7.f+.07*sin(u*19);
            vein=(1-smoothstep(.018f,.16f+footprint.y*7,abs(fract(lines+.5)-.5)))*smoothstep(34.f,175.f,scale);
            fine=(1-smoothstep(.024f,.14f,abs(fract(lines*4+.5)-.5)))*smoothstep(230.f,590.f,scale);
            radial=y/max(.001f,(1-u)*(.76f+.92f*u));rim=1;
            q.y*=.075f;
        }
        float tertiary=0,variation=.5,pores=0,lips=0,epidermis=0,chlorophyll=.5,wax=0;
        float tissue=1-saturate(main+.86*vein);
        if(scale>240){
            float3 network=cells(q*106+age*1.3);
            tertiary=(1-smoothstep(.01,.103,network.x))*smoothstep(240.f,1110.f,scale);
            variation=mix(.5,network.y,smoothstep(260.f,620.f,scale));
        }
        if(scale>1350){
            float2 grainUV=q*float2(1340,1720);
            float2 drift=float2(sin(grainUV.y*.56+q.x*73),sin(.62*grainUV.x));
            float3 cell=cells(grainUV+.19*drift);
            float blend=smoothstep(1350.f,7800.f,scale);
            float wall=1-smoothstep(.008,.117,cell.x);
            epidermis=blend*(.63*wall+.29*cell.y-.22*cell.z)*(.38+.62*tissue);
            chlorophyll=mix(.5,cell.y,blend);
            // Paired guard cells sit on an irregular grid in leaf space.
            float2 grid=q*float2(867,719);
            float2 site=jitter(floor(grid));
            float2 delta=fract(grid)-(.18+.64*site);
            float angle=site.y*1.6-.68;
            delta=float2(dot(delta,float2(cos(angle),sin(angle))),dot(delta,float2(-sin(angle),cos(angle))));
            float oval=length(delta*float2(1,.54));
            float amount=smoothstep(1700.f,6900.f,scale)*tissue*smoothstep(.26,.55,site.x);
            pores=(1-smoothstep(.008,.052,oval))*amount;
            lips=(1-smoothstep(.012,.059,abs(oval-.071)))*amount;
            if(scale>9500){
                float3 fibre=cells(q*5330+drift*1.4);
                wax=smoothstep(9500.f,26500.f,scale)*(.6*fibre.y-.26+.3*exp(-9*fibre.x));
            }
        }
        float raised=max(main,.58*vein)+.23*fine+.085*tertiary+.026*lips-.045*pores
                         +.011*epidermis+.002*wax;
        float slope=clamp(scale,1.f,2800.f)*.009;
        float3 perturbed=normalize(n-across*clamp(dfdx(raised)*slope,-.42,.42)
                                  +above*clamp(dfdy(raised)*slope,-.42,.42));
        if(dot(perturbed,view)<0)perturbed=-perturbed;
        // Two layers: green mesophyll attenuates transmitted light along
        // an oblique path, with a thicker midrib and a thin translucent rim.
        float thickness=max(.1f,.56f+.35f*age+raised*.56-.31*smoothstep(.78,1.f,radial));
        float path=thickness/max(.25f,abs(dot(perturbed,sun)));
        float3 transmission=exp(-path*float3(1.48,.81,2.9));
        float back=saturate(.18f-dot(perturbed,sun));
        float glint=pow(saturate(dot(perturbed,normalize(view+sun))),22.f);
        float modulate=.62+.45*age+.097*variation+.12*tertiary+.17*fine+.1*lips-.38*pores;
        float3 veins=mix(float3(.56,.85,.34),float3(1.04,.927,.566),main);
        outColour=colour*modulate+(.41*main+.23*vein)*veins*max(.23,colour.g);
        outColour*=1+.082*epidermis+.075*(chlorophyll-.5)+.05*wax;
        if(scale>32000){
            float3 stipple=cells(q*14300+sin(q.y*5270)*.27);
            float glimmer=.27*exp(-14*stipple.x)+.19*stipple.y-.09;
            outColour+=smoothstep(32000.f,102000.f,scale)*glimmer*float3(.096,.127,.048);
        }
        outColour+=float3(.103,.076,.032)*lips+float3(.03,.055,.013)*wax;
        outColour+=transmission*back*float3(.53,.48,.21)+.135*glint+.076*dot(perturbed,sun);
        outColour+=float3(.075,.071,.038)*smoothstep(rim-.047,rim,radial);
        outColour*=float3(.9,.98,.95)/(1+.26*max(0.f,outColour.g-.55));
        return mix(colour,outColour/(1+.37*max(0.f,outColour.g-.69)),fade);
    }
    if(kind==0){
        float s=1/max(footprint.x,footprint.y);
        float fade=smoothstep(78.f,270.f,s);
        if(fade==0)return colour;
        float2 q=uv*float2(26,8);
        float a=noise.sample(linearMip,uv*.59,gradient2d(dx*.59,dy*.59)).a;
        q.x+=.36*sin(q.y*1.12)+6*a;
        float3 plate=cells(q);
        float crack=smoothstep(.011,.15,plate.x);
        float3 chip=cells(q*float2(4,3));
        float grain=noise.sample(linearMip,uv*5,gradient2d(dx*5,dy*5)).g;
        float micro=smoothstep(250.f,900.f,s);
        float texture=grain*.17+crack*(.48+.22*plate.y)+micro*.1*smoothstep(.02,.08,chip.x);
        float strength=clamp(s*.006,1.f,24.f);
        float3 norm=normalize(n-across*clamp(dfdx(texture)*strength,-.7,.7)
                               +above*clamp(dfdy(texture)*strength,-.7,.7));
        float level=.29+.92*texture+.15*plate.y+.71*(dot(norm,sun)-dot(n,sun));
        // Break up long fissures at progressively shorter physical scales.
        // The two sets of cells produce lifted flakes with exposed edges.
        float weathered=0;
        if(s>680.f){
            float2 uvmm=uv*float2(205,145);
            float2 warp=noise.sample(linearMip,uv*6,gradient2d(dx*6,dy*6)).ar;
            uvmm.x+=1.3*warp.x+.51*sin(uvmm.y*.53)+.13*sin(uvmm.y*1.38);
            uvmm.y+=1.7*warp.x;
            float3 flake=cells(uvmm);
            float flakeEdge=smoothstep(.008,.13,flake.x);
            float powder=noise.sample(linearMip,uv*8,gradient2d(dx*8,dy*8)).r;
            float weight=smoothstep(680.f,3400.f,s);
            float shape=(.42+.43*flake.y)*flakeEdge+.24*powder;
            float slope=clamp(s*.001,1.f,15.f);
            float slopeSun=clamp((dfdx(shape)*.75+dfdy(shape)*.34)*slope,-.45,.45);
            level*=1+weight*(shape-.61+slopeSun);
            weathered=weight*(.18+.55*flake.y+.27*powder);
        }
        // Fine fibres and raised, broken cork. Keep them in material
        // coordinates so a slow dolly does not drag the grain over the bark.
        float fine=0,pores=0,moss=0;
        if(s>2100){
            float2 wood=uv*float2(1580,690);
            wood.x+=.49*sin(wood.y*.39)+.78*sin(wood.y*.091+wood.x*.14);
            float3 fibre=cells(wood);
            float weight=smoothstep(2100.f,9500.f,s);
            fine=weight*(.37*(fibre.y-.5)-.38*exp(-18*fibre.x));
            float2 scar=uv*float2(128,182);
            float2 seed=jitter(floor(scar));
            float2 delta=fract(scar)-(.25+.5*seed);
            float ring=length(delta*float2(.58,1.95));
            pores=weight*smoothstep(.65,.86,seed.x)*(.89*exp(-58*abs(ring-.105))-.58*exp(-19*ring));
            if(s>8500){
                float3 flint=cells(uv*float2(5430,4250)+.24*fibre.y);
                fine+=smoothstep(8500.f,39000.f,s)*(.24*(flint.y-.5)+.19*exp(-29*flint.x));
            }
            moss=weight*smoothstep(.63,.85,fibre.y);
        }
        float lichen=smoothstep(.57,.65,a+chip.y*.1+grain*.04)*crack;
        outColour=mix(colour*level,float3(.45,.485,.28)*(.41+.6*texture),lichen*.64);
        if(s>13500){
            // Broken fibre bundles, pores and smaller mineral flecks visible
            // when the field of view is only a few millimetres wide.
            float2 cellsUV=uv*float2(22500,13600);
            cellsUV.x+=.37*sin(cellsUV.y*.72)+1.24*sin(cellsUV.y*.08+grain*4);
            float3 pit=cells(cellsUV);
            float fadeIn=smoothstep(13500.f,66000.f,s);
            float grit=noise.sample(linearMip,uv*119,gradient2d(dx*119,dy*119)).r;
            float wall=exp(-17*pit.x);
            float relief=(pit.y-.41)*.23-.19*wall+.33*(grit-.5);
            float glint=smoothstep(.83,1.f,pit.y)*(.47+.53*grit);
            outColour+=fadeIn*(float3(.17,.142,.107)*relief+float3(.042,.037,.024)*glint);
        }
        outColour+=weathered*float3(.088,.079,.061)*(.35+.8*crack);
        outColour*=1+fine;
        outColour+=pores*float3(.45,.37,.21)*(organ==1?1.35:.42);
        outColour+=moss*lichen*float3(.157,.194,.093);
        if(organ==1){
            float tone=noise.sample(linearMip,uv*11.f,gradient2d(dx*11.f,dy*11.f)).a;
            outColour=mix(outColour,colour*level,.27f)*float3(1.14,1.09,.91)+.026;
            outColour+=float3(.08,.067,.051)*(tone-.38)*micro;
        }
        return mix(colour,outColour,fade*(1-.54*birch));
    }
    return colour;
}

float4 pigmentModel(Plant p,constant Frame& f,texture2d<float> grain,bool nearTree,float3 sun){
    int kind=int(p.meta.z);
    float3 n=normalize(p.normal);
    float brightness=p.light.w;
    float direct=p.light.x,sky=p.light.y,pigment=p.light.z;
    float3 col;
    float alpha=1;
    if(kind==0){
        float4 bark=grain.sample(linearMip,p.uv);
        float chalk=f.light.y==1?smoothstep(.15,.52,bark.g):0;
        float3 albedo=mix(float3(.39,.308,.226),float3(.88,.863,.79),chalk);
        float light=dot(n,sun)+.23f*(bark.b-.5f);
        float sunlight=saturate(light);
        if(f.anim.y==4){
            // Round the terminator across a ring and let the fibres
            // interrupt the hard boundary between lit and shaded faces.
            // Reuse the existing filtered bark lookup at every level.
            float resolved=1-smoothstep(.011f,.071f,fwidth(p.uv.x));
            float bent=light+resolved*(.28f*(bark.g-.5f)+.16f*(bark.a-.5f));
            float wrap=max(0.f,.41f-abs(bent));
            sunlight=mix(sunlight,saturate(max(0.f,bent)+.61f*wrap*wrap),resolved);
        }
        col=albedo*(.57+.73*bark.g+.09*pigment)*(float3(.45,.48,.51)+.19*sky+
                 sunlight*(.21+1.02*direct)*float3(1,.93,.82));
        col+=float3(.028,.03,.027);
    }else{

        float facing=abs(dot(n,sun));
        float hue=saturate(pigment*.92+.18*sky);
        float3 base=mix(float3(.118,.249,.122),float3(.509,.627,.209),hue);
        if(f.light.y==1)base*=float3(1.06,1.08,.97);
        if(f.light.y==2)base=base*float3(.95,1,1.19)+.056;
        if(f.light.y==4)base*=float3(1.22,1.05,.91);
        if(f.light.y==6)base=mix(base*float3(.85,.81,.91),float3(.74,.33,.61),smoothstep(.70,.91,pigment));
        if(f.light.y==7)base*=float3(.81,.95,1.08);
        float autumn=saturate(f.light.x*1.5-.43*(1-hue));
        if(f.anim.y==4)autumn*=.37f;
        base=mix(base,mix(float3(.52,.123,.039),float3(1,.79,.165),hue*hue),autumn);
        float sunlit=sqrt(direct)*(.52+.69*facing);
        float3 bounce=mix(float3(.38,.42,.53),float3(.62,.72,.84),sky);
        col=base*(bounce+sunlit*float3(.99,.89,.48));
        col+=float3(.029,.042,.058)+float3(.12,.11,.064)*direct*pow(facing,8.f);
        if(f.anim.y==4&&f.light.y<4){
            float sunPatch=smoothstep(.15f,.86f,sky);
            float3 summer=mix(float3(.213f,.291f,.126f),float3(.537f,.583f,.216f),hue);
            float3 reflected=summer*(bounce+sunlit*float3(.92f,.94f,.55f));
            col=mix(col,reflected+.032f,.44f);
            float litBack=saturate(-dot(n,sun))*direct;
            col+=litBack*float3(.047f,.044f,.012f);
            col*=.86f+.18f*sunPatch;
        }
        if(kind==1){
            float vein=1-smoothstep(.012,.054+fwidth(p.uv.y),abs(p.uv.y));
            col*=.94+.09*p.uv.x+.095*vein;
        }
    }
    if(nearTree)col=inspectSurface(col,kind,p.uv,n,dfdx(p.uv),dfdy(p.uv),-f.front.xyz,
                                    f.right.xyz,f.upward.xyz,grain,float(f.light.y==1),p.meta.w,f.light.y==4,sun);
    if(f.anim.y==4)return float4(downsWood(col*brightness,p.depth,1),alpha);
    return float4(f.anim.y>0?aerial(col*brightness,p.depth):col*brightness,alpha);
}

fragment float4 paint(Plant p [[stage_in]],constant Frame& f [[buffer(0)]],texture2d<float> grain [[texture(0)]]){
    return pigmentModel(p,f,grain,false,sun);
}
struct BakedCrown {
    float4 colour [[color(0)]];
    float relief [[color(1)]];
};
fragment BakedCrown paintCrown(Plant p [[stage_in]],constant Frame& f [[buffer(0)]],texture2d<float> grain [[texture(0)]]){
    return {pigmentModel(p,f,grain,false,sun),p.depth};
}
// One filtered lookup for both mottling and finer tissue. Match the
// pattern in material space through the scaffold to grid transition.
Sampled livePlant(Plant p,constant Frame& f,texture2d<float> grain,bool grid,float3 sun){
    uint mask=sampleInterval(p.position.xy,p.meta.xy);
    if(!mask)discard_fragment();
    float4 col=pigmentModel(p,f,grain,grid,sun);
    if(p.meta.z>0&&p.meta.w!=0){
        LeafContour leaf=lamina(p);
        mask&=marginSamples(p.position.xy,leaf.opacity);
        float u=p.uv.x,v=leaf.v;
        float2 coord=float2(u,v*.255f);
        float2 offset=float2(.271f,.417f)*float(p.tag.x%29u);
        float4 tissue=grain.sample(linearMip,coord*.077f+offset);
        float veinDistance=abs(fract(leaf.rib+.5f)-.5f);
        float pixels=fwidth(p.uv.x);
        float rib=(1-smoothstep(.006f,.091f+3*pixels,veinDistance))*(1-smoothstep(.014f,.061f,pixels));
        float fold=v*rsqrt(v*v+.027f);
        float ridge=1-smoothstep(.004f,.054f+fwidth(p.uv.y),abs(v));
        float mottling=.36f*(tissue.r-.5f)+.53f*(tissue.a-.5f);
        float relief=.091f*fold+.094f*(.5f-2*veinDistance)+.14f*rib+.10f*ridge;
        // At very close range inspectSurface already resolves the
        // secondary network, stomata and transmission through the blade.
        float blend=leaf.resolve*(grid?smoothstep(.005f,.025f,pixels):smoothstep(0.f,.20f,p.meta.w));
        col.rgb*=1+blend*(mottling+relief-.032f);
    }
    return {col,mask};
}
// pixel.z is 45 mm / camera depth in the pilot. Use the same atmosphere
// above each leaf, hedge and ear as the surrounding hills and buildings.
template<bool clear=false>
inline float4 pilotLit(float4 c,float4 pixel,float depth,constant Camera& cam,
        texture2d<float> noise,texture2d<float> beam,texture2d<float> clouds,texture2d<float> cloudRange,
        texture2d<float> nearHills,texture2d<float> farHills,texture2d<float> projection,
        constant SlopeField& flow){
    float2 q=pixel.xy*cam.forward.w-float2(cam.right.w,cam.up.w);
    float3 ray=depth*(cam.forward.xyz+q.x*cam.right.xyz-q.y*cam.up.xyz);
    float4 out=float4(groveColour<clear>(half4(c),ray,cam,noise,beam,clouds,cloudRange,nearHills,farHills,projection));
    return slopeTint(float4(out.rgb,c.a),ray,cam,flow);
}
fragment Sampled projected(Plant p [[stage_in]],constant Frame& f [[buffer(0)]],texture2d<float> grain [[texture(0)]],constant Camera& flight [[buffer(1)]],texture2d<float> mapNoise [[texture(10)]],constant SlopeField& flow [[buffer(6)]],
        texture2d<float> beam [[texture(9)]],texture2d<float> clouds [[texture(7)]],
        texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]],texture2d<float> projection [[texture(31)]],
        texture2d<float> cloudRange [[texture(12)]],texture2d<float> hawthorn [[texture(15)]]){
    auto out=livePlant(p,f,grain,false,flight.sun.xyz);
    if(!out.mask){discard_fragment();return out;}
    uint form=uint(f.terrain.z);
    if(form>=256u&&form%4u==1u&&p.meta.z>0){
        float2 st=float2(float(p.tag.x%37u)*.2137f,float(p.tag.x%17u)*.3143f);
        out.colour.rgb*=1.f+.23f*(hawthorn.sample(linearMip,st+p.uv*.017f,level(1.f)).r*1.9921875f-1.f);
    }
    out.colour=pilotLit(out.colour,p.position,p.depth,flight,mapNoise,beam,clouds,cloudRange,nearHills,farHills,projection,flow);
    return out;
}
fragment Sampled detail(Plant p [[stage_in]],constant Frame& f [[buffer(0)]],texture2d<float> grain [[texture(0)]],constant Camera& flight [[buffer(1)]],texture2d<float> mapNoise [[texture(10)]],constant SlopeField& flow [[buffer(6)]],
        texture2d<float> beam [[texture(9)]],texture2d<float> clouds [[texture(7)]],
        texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]],texture2d<float> projection [[texture(31)]],
        texture2d<float> cloudRange [[texture(12)]],texture2d<float> hawthorn [[texture(15)]]){
    auto out=livePlant(p,f,grain,true,flight.sun.xyz);
    if(!out.mask){discard_fragment();return out;}
    uint form=uint(f.terrain.z);
    if(form>=256u&&form%4u==1u&&p.meta.z>0){
        float2 st=float2(float(p.tag.x%37u)*.2137f,float(p.tag.x%17u)*.3143f);
        out.colour.rgb*=1.f+.23f*(hawthorn.sample(linearMip,st+p.uv*.017f,level(1.f)).r*1.9921875f-1.f);
    }
    out.colour=pilotLit(out.colour,p.position,p.depth,flight,mapNoise,beam,clouds,cloudRange,nearHills,farHills,projection,flow);
    return out;
}
struct Card {
    float4 position [[position]];
    float2 uv;
    float4 tile [[flat]];
    float4 axes [[flat]];
    float4 mask [[flat]];
    float4 power [[flat]];
    float2 recovery [[flat]];
    float angularRadius [[flat]];
    float3 tilt [[flat]];
    uint2 supportBits [[flat]];
    uint2 tag [[flat]];
};
// Squared blend weights give the surviving variance of independent
// detail. The low-frequency silhouettes are correlated and need no gain.
float retained(float a){return a*a+(1-a)*(1-a);}
// The bit grid and directional insets share a per-form buffer. Insets
// include both sampled mip levels, with a bilinear and rounding guard.
constant uint crownGridWords=7u*256u;
constant uint crownCoverageWords=crownGridWords+7u*21u;
inline uint4 crownInset(uint packed){return (uint4(packed)>>uint4(0,8,16,24))&255u;}
vertex Card crown(uint id [[vertex_id]],uint i [[instance_id]],constant Frame& f [[buffer(0)]],
                  const device Region* reg [[buffer(1)]],const device Patch* patch [[buffer(2)]],
                  const device Instance* sites [[buffer(4)]],const device uint* coverageMap [[buffer(8)]]){
    Patch a=patch[i];Instance t=sites[a.id.y];
    Region r=reg[a.id.x];
    float2 q=corner(id);
    float4 wind=f.wind;
    if(r.tile.w>0)wind.y=a.mask.w;
    float3 p=motion(r.sphere.xyz,1,0,0,wind,t.data);
    float3 d=(t.root.xyz-f.eye.xyz)+rotate(p,t.turn.xy)*t.root.w;
    float radius=r.sphere.w*t.root.w;
    float centreDistance=max(.001f,length(d));
    float3 dir=d/centreDistance;
    float angle=atan2(-dir.x,dir.y);
    float3 x=float3(cos(angle),sin(angle),0),y=cross(x,dir);
    float pitch=asin(clamp(-dir.z,-1.f,1.f));
    float az=angle-t.data.w;
    float yaw=fract(az/tau)*10;
    float depth=dot(d,f.front.xyz);
    float px=radius*f.anim.x/max(.001f,depth);
    float w=max(radius,2.25f*depth/f.anim.x);
    float fullRadius=r.tile.w>0?128.f:r.tile.z;
    float mip=clamp(log2(max(.001f,fullRadius/max(2.25f,px)))-.27f,0.f,log2(fullRadius)-2.f);
    float h=smoothstep(.15f,.85f,fract(yaw));
    float support=smoothstep(9.f,38.f,px);
    uint first=min(9u,uint(yaw));
    uint coverageBase=crownCoverageWords*a.id.x;
    // Angular size is independent of head direction at the same eye.
    float anchor=smoothstep(34.f,55.f,radius*f.anim.x/centreDistance);
    if(anchor>0.f){
        // Rays which hit the front of the crown can extend beyond the
        // old footprint. Neither its crop nor its occupancy bits apply.
        float ratio=min(.46f,radius/centreDistance);
        q*=rsqrt(1.f-ratio*ratio);
    }else if(a.id.z!=0&&pitch<.77f&&px>4.f){
        float4 rect=float4((uint4(a.id.z)>>uint4(0,8,16,24))&255u)/32.f-1.f;
        float pad=.064f+1.4f/px;
        q.x=q.x<0?max(-1.f,rect.x-pad):min(1.f,rect.z+pad);
        q.y=q.y<0?max(-1.f,-rect.w-pad):min(1.f,-rect.y+pad);
        // Tighten the old all-direction rectangle only for the flat,
        // depth-writing cards. A sentinel leaves tiny specks unchanged.
        if(a.id.w!=~0u&&px>7.f){
            uint base=uint(clamp(floor(mip+.06f*support),r.tile.w>0?2.f:0.f,6.f));
            uint at=coverageBase+crownGridWords+base*21u;
            uint next=(first+1u)%10u;
            uint4 inset=min(crownInset(coverageMap[at+first]),crownInset(coverageMap[at+next]));
            if(pitch>.02f){
                inset=min(inset,crownInset(coverageMap[at+first+10u]));
                inset=min(inset,crownInset(coverageMap[at+next+10u]));
            }
            // Allow two extra pixels around the sampled contour so
            // per-sample raster coverage and derivatives remain stable.
            float4 extent=1.f-float4(inset)/128.f+2.f/px;
            if(all(inset<255u)){
                q.x=(id&1u)?min(q.x,extent.z):max(q.x,-extent.x);
                q.y=(id&2u)?min(q.y,extent.y):max(q.y,-extent.w);
            }
        }
    }
    float4 clip=project(d+(x*q.x+y*q.y)*w,f);
    // Put the raster bound at the nearest point of the enclosing sphere.
    // Reversed Z can then reject hidden crowns before sampling either atlas.
    // During a cache miss the camera may be inside the enclosing
    // sphere. Keep the near bound in front of the eye in that case.
    float radial=min(radius/centreDistance,.98f);
    clip.z/=1-radial;
    float elevation=smoothstep(.02f,.77f,pitch),pole=smoothstep(.77f,1.5708f,pitch);
    elevation=mix(elevation,smoothstep(.09f,.72f,pitch),anchor);
    pole=mix(pole,smoothstep(.86f,1.55f,pitch),anchor);
    float energy=retained(h)*retained(elevation)*(1-pole)*(1-pole)+pole*pole;
    float mixed=6.75f*a.mask.x*a.mask.x*(1-a.mask.x);
    // The pole is one rotated projection. Its detail is shared across
    // headings, so avoid counting it as independent texture twice.
    float gain=support*(.46f+1.15f*(rsqrt(energy)-1)+1.22f*mixed)*(1-.76f*pole*(1-pole));
    // Only headings with nonzero weights can contribute. Above .77 the
    // fragment checks the rotated pole separately.
    uint pair=(h<1.f?(1u<<first):0u)|(h>0.f?(1u<<((first+1u)%10u)):0u);
    uint layers=(pitch<.77f?pair:0u)|(pitch>.02f?(pair<<10):0u);
    // Shared sheets start at mip two. Per-form pages start at mip zero.
    uint2 supportBits=uint2(coverageBase,layers);
    return {clip,q*float2(1,-1),r.tile,float4(yaw,pitch,cos(az),sin(az)),a.mask,
            float4(mip,min(1.f,radius*radius/(w*w)),t.turn.z,depth),float2(gain,support),radial,float3(length(dir.xy),-dir.z,anchor),supportBits,uint2(a.id.x,uint(t.turn.w))};
}
float4 fetchTile(texture2d_array<float> img,float2 delta,float4 tile,uint layer,float mip){
    if(tile.w>0){layer+=uint(tile.w)-1;mip=max(0.f,mip-2.f);}
    float bound=tile.z-.5*exp2(ceil(mip));
    float2 uv=(tile.xy+clamp(delta*tile.z,-bound,bound))/float(img.get_width());
    return img.sample(clamped,uv,layer,level(mip));
}
// Colour, relief and contrast use the same adjacent views. Calculate
// one clamped coordinate for each footprint and skip zero-weight slices.
inline float4 headingPair(texture2d_array<float> images,float2 uv,uint i,uint j,float w,float m){
    if(w<=0.f)return images.sample(clamped,uv,i,level(m));
    if(w>=1.f)return images.sample(clamped,uv,j,level(m));
    return mix(images.sample(clamped,uv,i,level(m)),images.sample(clamped,uv,j,level(m)),w);
}
float4 directional(Card a,texture2d_array<float> images,float m){
    float4 az=a.axes;
    uint i=min(9u,uint(az.x)),j=(i+1)%10;
    float w=smoothstep(.15f,.85f,fract(az.x));
    if(a.tile.w>0){
        uint base=uint(a.tile.w)-1u;
        i+=base;j+=base;m=max(0.f,m-2.f);
    }
    float bound=a.tile.z-.5f*exp2(ceil(m));
    float2 uv=(a.tile.xy+clamp(a.uv*a.tile.z,-bound,bound))/float(images.get_width());
    if(az.y<=.02f)return headingPair(images,uv,i,j,w,m);
    float4 b=headingPair(images,uv,i+10u,j+10u,w,m);
    if(az.y<.77f)return mix(headingPair(images,uv,i,j,w,m),b,smoothstep(.02f,.77f,az.y));
    if(az.y>.77f){
        float2 pole=float2(dot(a.uv,az.zw),dot(a.uv,float2(-az.w,az.z)));
        float layerMip=a.tile.w>0?m+2.f:m;
        return mix(b,fetchTile(images,pole,a.tile,20,layerMip),smoothstep(.77f,1.5708f,az.y));
    }
    return b;
}
// Orthographic solar projection into the ground-light tiles. Use the
// permanent 21-view atlas even when a finer tree enters the camera frustum.
struct SolarRoot { float4 root,shape; };
struct GroundProjection {
    float4 position [[position]];
    float2 uv;
    float4 tile [[flat]];
    float4 axes [[flat]];
    float2 filter [[flat]];
    uint channel [[flat]];
};
vertex GroundProjection castCrown(uint id [[vertex_id]],uint i [[instance_id]],
                      constant float4* params [[buffer(0)]],
                      device const Region* reg [[buffer(1)]],
                      device const SolarRoot* sites [[buffer(2)]]){
    SolarRoot t=sites[i>>1];
    bool local=t.shape.y<0.f;
    Region r=reg[uint(local?-1.f-t.shape.y:t.shape.y)];
    uint channel=(local?2u:0u)+(i&1u);
    float4 map=params[0];
    float2 turn=float2(cos(t.shape.x),sin(t.shape.x));
    float2 q=corner(id);
    float radius=r.sphere.w*t.root.w;
    float level=clamp(2.f+log2(max(.01f,32.f*map.w/max(.01f,radius))),2.1f,5.5f);
    if(i&1u){
        // The north-facing pole retains lean, holes and the crown offset
        // from the trunk. Spread a little beyond the measured silhouette.
        q*=1.28f;
        float2 point=t.root.xy+rotate(r.sphere.xyz+float3(q*r.sphere.w,0),turn).xy*t.root.w;
        return {float4(point*(2.f*map.z),0.f,1.f),q*float2(1,-1),r.tile,
                float4(0),float2(level,1.f),channel};
    }
    if(params[1].z<=.005f)return {float4(2,2,0,1),float2(0),r.tile,float4(0),float2(0),channel};
    float3 sun=normalize(params[1].xyz);
    float heading=atan2(sun.x,-sun.y), az=heading-t.shape.x;
    float3 side=float3(cos(heading),sin(heading),0);
    float3 up=cross(side,-sun);
    float3 p=rotate(r.sphere.xyz,turn)*t.root.w+radius*(side*q.x+up*q.y);
    p.z+=t.root.z;
    float incidence=sun.z-dot(t.shape.zw,sun.xy);
    float distance=(p.z-dot(t.shape.zw,p.xy))/max(.16f,incidence);
    float2 point=t.root.xy+p.xy-sun.xy*distance;
    float gain=smoothstep(.01f,.19f,incidence)*smoothstep(.025f,.15f,sun.z);
    return {float4(point*(2.f*map.z),0.f,1.f),q*float2(1,-1),r.tile,
            float4(fract(az/tau)*10.f,asin(saturate(sun.z)),cos(az),sin(az)),float2(level,gain),channel};
}
// Integrate skylight at two scales. A soft shoulder connects neighbouring
// canopies, while the central sample retains asymmetry and larger openings.
// Fade taps outside the measured square instead of repeating its edge texels.
float poleCover(texture2d_array<float> atlas,float2 q,float4 tile,float lod){
    float edge=max(abs(q.x),abs(q.y));
    return fetchTile(atlas,q,tile,20u,lod).a*(1.f-smoothstep(.86f,1.04f,edge));
}
fragment float4 crownShadow(GroundProjection in [[stage_in]],texture2d_array<float> atlas [[texture(0)]]){
    float4 out=0.f;
    if(in.channel&1u){
        float2 u=in.uv;
        float lod=max(4.65f,in.filter.x);
        float2 offset=float2(.205f,.105f);
        float centre=poleCover(atlas,u,in.tile,max(3.45f,in.filter.x));
        float spread=poleCover(atlas,u+offset,in.tile,lod)+poleCover(atlas,u-offset,in.tile,lod)
                    +poleCover(atlas,u+float2(-offset.y,offset.x),in.tile,lod)
                    +poleCover(atlas,u+float2(offset.y,-offset.x),in.tile,lod);
        float a=.38f*centre+.155f*spread;
        out[in.channel]=a*(1.f+.62f*(1.f-a));
    }else{
        Card c={};
        c.uv=in.uv;c.tile=in.tile;c.axes=in.axes;
        float a=directional(c,atlas,in.filter.x).a;
        out[in.channel]=saturate(a*(1.f+.32f*(1.f-a))*in.filter.y);
    }
    return out;
}


float crownMip(Card a){return max(0.f,a.power.x+.06f*a.recovery.y);}
// The quad is a bound for the rays. Each source view remains in the
// original tree's coordinate system, even as the pilot flies past it.
struct CrownRay {
    float3 plane,toward;
    float2 sheet;
    uint first;
    float strength,shrubMip;
};
struct CrownHit {
    float4 colour,band;
    float stipple;
    float surface; // coverage times the distance toward the eye, in radii
};
constant float2 compass[10]={
    {1,0},{.809017f,.5877853f},{.309017f,.9510565f},{-.309017f,.9510565f},{-.809017f,.5877853f},
    {-1,0},{-.809017f,-.5877853f},{-.309017f,-.9510565f},{.309017f,-.9510565f},{.809017f,-.5877853f}
};
inline float guideAt(texture2d_array<float> guide,CrownRay r,float2 at,uint slice){
    // Four forms across, one 32x32 guide per source projection. Clamp
    // before atlas addressing so the two bilinear taps stay on this form.
    float2 uv=r.sheet+clamp(at,-.96875f,.96875f)*.125f;
    return 2.f*guide.sample(clamped,uv,r.first+slice,level(0.f)).r-1.f;
}
inline bool crownOccupied(const device uint* coverageMap,Card a,uint slice,uint cell,float mip){
    uint base=uint(clamp(floor(mip),a.tile.w>0?2.f:0.f,6.f));
    return (coverageMap[a.supportBits.x+base*256u+cell]&(1u<<slice))!=0u;
}
inline void addView(thread CrownHit& out,Card a,CrownRay r,uint slice,float weight,const device uint* coverageMap,
                    texture2d_array<float> images,texture2d_array<float> relief,texture2d_array<float> guide,texture2d<float> hawthorn){
    if(weight<=0.f)return;
    float2 cs=compass[slice%10u];
    // Capture's right, down, toward-observer axes. Same angles as sliceBasis.
    float2 e=slice<10u?float2(.9998000f,.01999867f):
             slice<20u?float2(.71791067f,.69613524f):float2(0,1);
    float3 right=float3(cs,0);
    float3 down=float3(cs.y*e.y,-cs.x*e.y,-e.x);
    float3 eye=float3(cs.y*e.x,-cs.x*e.x,e.y);
    float3 p=float3(dot(r.plane,right),dot(r.plane,down),dot(r.plane,eye));
    float3 v=float3(dot(r.toward,right),dot(r.toward,down),dot(r.toward,eye));
    float inv=1.f/max(v.z,.50f);
    // At zero strength use the exact same pole rotation as directional().
    float2 start=slice==20u?float2(dot(a.uv,a.axes.zw),dot(a.uv,float2(-a.axes.w,a.axes.z))):a.uv;
    // Correct the intersection once using a second depth read. The guide
    // is continuous across holes. Only measured texels can cover a sample.
    float strength=r.strength*smoothstep(.24f,.68f,v.z);
    float z=guideAt(guide,r,start,slice);
    float2 first=p.xy+v.xy*((z-p.z)*inv);
    z=guideAt(guide,r,first,slice);
    float2 st=mix(start,p.xy+v.xy*((z-p.z)*inv),strength);
    if(any(abs(st)>1.f))return;
    float m=crownMip(a),bandMip=min(4.f,a.power.x+2.3f);
    // Reprojection changes the footprint. Test the corrected coordinates
    // for this heading, retaining coarse colour when only that mip hits.
    uint2 bin=uint2(clamp(floor((st+1.f)*8.f),0.f,15.f));
    uint cell=bin.y*16u+bin.x;
    if(!crownOccupied(coverageMap,a,slice,cell,m)){
        if(crownOccupied(coverageMap,a,slice,cell,bandMip))
            if(a.recovery.x>0.f)out.band+=weight*fetchTile(images,st,a.tile,slice,bandMip);
        return;
    }
    float4 c=fetchTile(images,st,a.tile,slice,m);
    // A coarse sample can still contain foliage at an empty fine texel.
    if(a.recovery.x>0.f)out.band+=weight*fetchTile(images,st,a.tile,slice,bandMip);
    if(c.a<=0.f)return;
    float depth=fetchTile(relief,st,a.tile,slice,m).r;
    float signedDepth=2.f*depth-c.a;
    float projected=(signedDepth-p.z*c.a)*inv;
    out.surface+=weight*mix(signedDepth,clamp(projected,-c.a,c.a),strength);
    out.colour+=weight*c;
    if(r.shrubMip>=0.f){
        // Follow the same source as the leaves. Keep the original filter
        // footprint even when two sources lie at quite different depths.
        float noise=hawthorn.sample(linearMip,st*1.41f,level(r.shrubMip)).r*1.9921875f-1.f;
        out.stipple+=weight*c.a*noise;
    }
}
inline CrownHit traceCrown(Card a,uint form,float shrubMip,const device uint* coverageMap,texture2d_array<float> images,
                  texture2d_array<float> relief,texture2d_array<float> guide,texture2d<float> hawthorn){
    float2 cs=a.axes.zw;
    float3 right=float3(cs,0);
    float3 observer=float3(cs.y*a.tilt.x,-cs.x*a.tilt.x,a.tilt.y);
    float3 p=right*a.uv.x+cross(right,observer)*a.uv.y;
    float2 sheet=(float2(form%4u,(form/4u)%4u)+.5f)*.25f;
    CrownRay r={p,observer-min(.46f,a.angularRadius)*p,sheet,(form/16u)*21u,a.tilt.z,shrubMip};
    uint i=min(9u,uint(a.axes.x)),j=(i+1)%10;
    float h=smoothstep(.15f,.85f,fract(a.axes.x));
    float high=smoothstep(.02f,.77f,a.axes.y),top=smoothstep(.77f,1.5708f,a.axes.y);
    high=mix(high,smoothstep(.09f,.72f,a.axes.y),a.tilt.z);
    top=mix(top,smoothstep(.86f,1.55f,a.axes.y),a.tilt.z);
    CrownHit hit={};
    // All fragments of a crown use the same pair of headings. Keep
    // the refracted trace in one loop rather than five copies.
    float ws[5]={(1-h)*(1-high),h*(1-high),(1-h)*(high-top),h*(high-top),top};
    uint ids[5]={i,j,i+10u,j+10u,20u};
    #pragma clang loop unroll(disable)
    for(uint k=0;k<5;k++)
        if(ws[k]>0.f)addView(hit,a,r,ids[k],ws[k],coverageMap,images,relief,guide,hawthorn);
    return hit;
}

float4 shadeCrown(Card a,constant Frame& f,float4 c,float4 low){
    float gain=a.recovery.x;
    float3 rgb=c.rgb/max(.02f,c.a);
    if(gain>0){
        // Reconstruct the missing band in straight colour, with coverage
        // corrected separately to keep the background out of edge pixels.
        float3 band=rgb-low.rgb/max(.02f,low.a);
        rgb=saturate(rgb+gain*smoothstep(.06f,.42f,c.a)*band);
        c.a=saturate(c.a+gain*(c.a-low.a)*.72f);
    }
    rgb*=a.power.z;
    if(f.anim.y==4)rgb=downsWood(rgb,a.power.w,1.f-.19f*a.uv.y);
    else if(f.anim.y>0)rgb=aerial(rgb,a.power.w);
    float alpha=c.a*a.power.y*a.mask.z;
    return float4(rgb,alpha);
}

float4 canopyValue(Card a,constant Frame& f,texture2d_array<float> images,thread float& opacity){
    float4 c=directional(a,images,crownMip(a));
    opacity=c.a;
    if(c.a<.012f)return float4(0);
    float4 low=0;
    if(a.recovery.x>0)low=directional(a,images,min(4.f,a.power.x+2.3f));
    return shadeCrown(a,f,c,low);
}
// Nearby projections can intersect along a straight line, exchanging
// their entire overlap as the wind shifts. Recover the visible surface
// along each ray using exactly the colour sample's direction and footprint.
float crownDepth(Card a,texture2d_array<float> relief,float opacity){
    // Empty samples contribute zero to both textures. Divide by coverage
    // before the contrast correction or sparse leaf edges would move in Z.
    float coveredDepth=directional(a,relief,crownMip(a)).r;
    float offset=2*saturate(coveredDepth/opacity)-1;
    // The quad faces its centre ray. Moving along any eye ray scales its
    // camera-space depth by the same ratio. Metal stores reversed Z.
    return a.position.z*((1-a.angularRadius)/(1-offset*a.angularRadius));
}
struct ColourDepth {
    float4 colour [[color(0)]];
    float z [[depth(less)]];
};
fragment ColourDepth identifyCard(Card a [[stage_in]],constant Frame& f [[buffer(0)]],
                        texture2d_array<float> images [[texture(1)]],texture2d_array<float> relief [[texture(3)]]){
    coverage(a.position.xy,a.mask.xy);
    float opacity;
    float4 c=canopyValue(a,f,images,opacity);
    if(c.a<.16f){discard_fragment();return {float4(0),0.f};}
    return {float4(-float(a.tag.x+1),float(a.tag.y+1),a.uv),crownDepth(a,relief,opacity)};
}
struct SampledCrown {
    float4 colour [[color(0)]];
    uint mask [[sample_mask]];
    float z [[depth(less)]];
};
// The common atlas contains both distant stands and temporary close
// fallbacks. Specialise only when the whole draw is below the existing
// 34-pixel angular threshold. Both paths keep the same directional depth,
// mip recovery, coverage, atmospheric light and wind.
template<bool mayTrace,bool clear>
fragment SampledCrown crownSample(Card a [[stage_in]],constant Frame& f [[buffer(0)]],
                        texture2d_array<float> images [[texture(1)]],texture2d_array<float> relief [[texture(3)]],constant Camera& flight [[buffer(1)]],texture2d<float> mapNoise [[texture(10)]],constant SlopeField& flow [[buffer(6)]],
        texture2d<float> beam [[texture(9)]],texture2d<float> clouds [[texture(7)]],
        texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]],texture2d<float> projection [[texture(31)]],
        texture2d<float> cloudRange [[texture(12)]],texture2d<float> hawthorn [[texture(15)]],
        texture2d_array<float> guide [[texture(4)]],
        const device uint* coverageMap [[buffer(8)]]){
    // Only bypass texels certain to hit the existing transparent discard.
    // The remaining colour, depth, wind and coverage paths are unchanged.
    uint recipe=a.tag.x==0u?uint(f.terrain.z):a.tag.x;
    bool thorn=recipe>=256u&&recipe%4u==1u;
    float shrubMip=-1.f;
    if(thorn){
        float width=max(length(dfdx(a.uv)),length(dfdy(a.uv)));
        shrubMip=log2(max(1.f,width*1.41f*float(hawthorn.get_width())));
    }
    if(a.tilt.z==0.f){
        uint base=uint(clamp(floor(crownMip(a)),a.tile.w>0?2.f:0.f,6.f));
        uint2 cell=uint2(clamp(floor((a.uv+1.f)*8.f),0.f,15.f));
        uint bits=coverageMap[a.supportBits.x+base*256u+cell.y*16u+cell.x];
        bool occupied=(bits&a.supportBits.y)!=0u;
        if(!occupied&&a.axes.y>.77f){
            float2 pole=float2(dot(a.uv,a.axes.zw),dot(a.uv,float2(-a.axes.w,a.axes.z)));
            uint2 polarCell=uint2(clamp(floor((pole+1.f)*8.f),0.f,15.f));
            occupied=(coverageMap[a.supportBits.x+base*256u+polarCell.y*16u+polarCell.x]&(1u<<20u))!=0u;
        }
        if(!occupied){
            discard_fragment();
            return {float4(0),0u,0.f};
        }
    }
    uint mask=a.mask.x==0.f&&a.mask.y==1.f?15u:sampleInterval(a.position.xy,a.mask.xy);
    if(!mask){discard_fragment();return {float4(0),0u,0.f};}
    float stipple=0;
    float4 c;
    float z;
    if(mayTrace&&a.tilt.z>0.f){
        // The measured sphere includes a 12% gutter. Keep a further
        // margin for mip filtering and a perspective enlargement.
        float ratio=min(.46f,a.angularRadius);
        if(dot(a.uv,a.uv)*(1.f-ratio*ratio)>1.07f){
            discard_fragment();
            return {float4(0),0u,0.f};
        }
        CrownHit hit=traceCrown(a,recipe,shrubMip,coverageMap,images,relief,guide,hawthorn);
        if(hit.colour.a<.012f){discard_fragment();return {float4(0),0u,0.f};}
        float offset=clamp(hit.surface/max(.012f,hit.colour.a),-1.f,1.f);
        z=a.position.z*((1-a.angularRadius)/(1-offset*a.angularRadius));
        c=shadeCrown(a,f,hit.colour,hit.band);
        if(c.a<=0.f){discard_fragment();return {float4(0),0u,0.f};}
        if(thorn)stipple=hit.stipple/max(.012f,hit.colour.a);
    }else{
        float opacity;
        c=canopyValue(a,f,images,opacity);
        if(opacity<.012f||c.a<=0.f){discard_fragment();return {float4(0),0u,0.f};}
        z=crownDepth(a,relief,opacity);
    }
    if(thorn){
        if(a.tilt.z<1.f){
            float flat=hawthorn.sample(linearMip,a.uv*1.41f,level(shrubMip)).r*1.9921875f-1;
            stipple=mix(flat,stipple,a.tilt.z);
        }
        c.rgb*=1+.43f*stipple;
    }
    c=pilotLit<clear>(c,a.position,a.power.w,flight,mapNoise,beam,clouds,cloudRange,nearHills,farHills,projection,flow);
    return {c,mask,z};
}
template [[host_name("canopy")]] fragment SampledCrown crownSample<true,false>(
    Card,constant Frame&,texture2d_array<float>,texture2d_array<float>,constant Camera&,
    texture2d<float>,constant SlopeField&,texture2d<float>,texture2d<float>,texture2d<float>,
    texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>,texture2d_array<float>,const device uint*);
template [[host_name("distantCanopy")]] fragment SampledCrown crownSample<false,false>(
    Card,constant Frame&,texture2d_array<float>,texture2d_array<float>,constant Camera&,
    texture2d<float>,constant SlopeField&,texture2d<float>,texture2d<float>,texture2d<float>,
    texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>,texture2d_array<float>,const device uint*);
template [[host_name("clearNear")]] fragment SampledCrown crownSample<true,true>(
    Card,constant Frame&,texture2d_array<float>,texture2d_array<float>,constant Camera&,
    texture2d<float>,constant SlopeField&,texture2d<float>,texture2d<float>,texture2d<float>,
    texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>,texture2d_array<float>,const device uint*);
template [[host_name("clearFar")]] fragment SampledCrown crownSample<false,true>(
    Card,constant Frame&,texture2d_array<float>,texture2d_array<float>,constant Camera&,
    texture2d<float>,constant SlopeField&,texture2d<float>,texture2d<float>,texture2d<float>,
    texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>,texture2d_array<float>,const device uint*);
// Resolve tiny projected footprints by conserving premultiplied colour.
// The root is 256 texels wide, so level 6 contains a 4x4 integral.
template<bool clear>
fragment ColourDepth speckSample(Card a [[stage_in]],constant Frame& f [[buffer(0)]],
                       texture2d_array<float> images [[texture(1)]],constant Camera& flight [[buffer(1)]],texture2d<float> mapNoise [[texture(10)]],constant SlopeField& flow [[buffer(6)]],
        texture2d<float> beam [[texture(9)]],texture2d<float> clouds [[texture(7)]],
        texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]],texture2d<float> projection [[texture(31)]],
        texture2d<float> cloudRange [[texture(12)]],texture2d<float> hawthorn [[texture(15)]]){
    float opacity;
    float4 c=canopyValue(a,f,images,opacity);
    if(opacity<.012f){discard_fragment();return {float4(0),0.f};}
    // This blend only reads depth. Undo the near bound without a relief lookup.
    c=pilotLit<clear>(c,a.position,a.power.w,flight,mapNoise,beam,clouds,cloudRange,nearHills,farHills,projection,flow);
    return {float4(c.rgb*c.a,c.a),a.position.z*(1-a.angularRadius)};
}
template [[host_name("speck")]] fragment ColourDepth speckSample<false>(
    Card,constant Frame&,texture2d_array<float>,constant Camera&,texture2d<float>,constant SlopeField&,
    texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>);
template [[host_name("blueSpeck")]] fragment ColourDepth speckSample<true>(
    Card,constant Frame&,texture2d_array<float>,constant Camera&,texture2d<float>,constant SlopeField&,
    texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>,texture2d<float>);
float ripple(float2 p,float t){
    return sin(dot(p,float2(.73f,.43f))-2.2f*t+.52f*sin(p.y*.67f-.76f*t));
}
struct Tuft {float4 root,info;};
struct Blade {float4 position [[position]];half4 colour;float2 bladeUV;};
fragment half4 fieldTip(Blade a [[stage_in]],constant Camera& flight [[buffer(1)]],texture2d<float> mapNoise [[texture(10)]],constant SlopeField& flow [[buffer(6)]],
        texture2d<float> beam [[texture(9)]],texture2d<float> clouds [[texture(7)]],
        texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]],texture2d<float> projection [[texture(31)]],
        texture2d<float> cloudRange [[texture(12)]],texture2d<float> hawthorn [[texture(15)]]){
    float u=a.bladeUV.x,v=a.bladeUV.y;
    float sampling=1-smoothstep(.014f,.065f,fwidth(v));
    float head=smoothstep(.75f,.84f,v);
    // Alternate the two rows of spikelets, preserving the centre rib.
    float grain=sin((v-.775f)*tau*34.f-2.7f*abs(u)+1.55f*u);
    float glint=.145f*grain+.132f*cos(4.8f*u)-.07f*abs(u);
    half4 c=a.colour;
    c.rgb*=half(1+head*sampling*glint);
    if(v<-.5f)c.rgb*=half(1+.32f*(hawthorn.sample(linearMip,a.bladeUV,level(1.f)).r*1.9921875f-1));
    c.a*=half(1-head*sampling*smoothstep(.60f,1.f,abs(u))*(.44f-.44f*grain));
    return half4(pilotLit(float4(c),a.position,.045f/a.position.z,flight,mapNoise,beam,clouds,cloudRange,nearHills,farHills,projection,flow));
}
vertex Blade hedgeLeaf(uint id [[vertex_id]],uint index [[instance_id]],constant Frame& f [[buffer(0)]],
                       const device float4* leaves [[buffer(1)]],const device Tuft* shrubs [[buffer(2)]]){
    Tuft shrub=shrubs[index];
    float4 leaf=leaves[id];
    float3 delta=rotate(leaf.xyz,shrub.info.xy);
    float3 p=shrub.root.xyz+delta*shrub.root.w;
    float gust=ripple(p.xy,f.light.w);
    p.x+=.068f*gust*delta.z*delta.z;
    float exposure=saturate(.14f+.82f*delta.z-.6f*delta.x);
    float3 hue=mix(float3(.128,.184,.07),float3(.739,.773,.328),exposure);
    if(leaf.w<0)hue=mix(float3(.138,.162,.073),float3(.759,.685,.433),-leaf.w)*(.83f+.3f*exposure);
    float3 col=leaf.w>2.f?float3(1,.943,.79)*(.68f+.39f*exposure):hue*(leaf.w<0?1.f:leaf.w);
    col*=(shrub.info.z+.082f+.07f*gust)*(.99f+.22f*sin(14.f*delta.y+11.f*delta.z+shrub.info.y));
    col+=float3(.02,.018,.024);
    return {project(p-f.eye.xyz,f),half4(half3(col),half(shrub.info.w)),float2(.4f*delta.x+.3f*delta.y,-1.6f+.4f*delta.z)};
}
