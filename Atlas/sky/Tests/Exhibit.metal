#include <metal_stdlib>
using namespace metal;

// Deliberately separate from the real-time pipeline. Trace the simulator's
// own triangles with a large north light and a neutral sweep. The portable
// gallery stores only the resulting pictures.
struct Node{packed_float3 lo;uint skip;packed_float3 hi;uint leaf;};
struct HitShape{float4 a,b,c;};
struct Colour{float4 n[3],c[3];};
struct Camera{
    float4 eye,right,up,forward,light,base;
    uint width,height,count,samples;
};
struct Hit{
    float d,u,v;
    int idx;
};
constant float tau=6.28318530718f;
inline float sat(float t){return clamp(t,0.f,1.f);}
inline float3 unit3(float3 x){return x*rsqrt(max(dot(x,x),1e-28f));}
inline float cycle(float x){return x-floor(x);}
inline float random1(uint x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
    return (x>>8)*(1.f/16777216.f);
}
inline float2 disc(float r,float theta){
    float t=tau*theta;return sqrt(r)*float2(cos(t),sin(t));
}
inline float3 direction(float3 base,float2 sample,float high){
    float3 x=unit3(cross(abs(base.z)<.851f?float3(0,0,1):float3(0,1,0),base));
    return x*sample.x+cross(base,x)*sample.y+base*high;
}

struct Lens{
    device const Node* tree;
    device const HitShape* triangles;
    device const Colour* colour;
    constant Camera& cam;
    Hit trace(float3 p,float3 d,float maxDistance,bool block)const{
        float3 inv=copysign(1.f/max(abs(d),1.e-14f),d);
        Hit hit{maxDistance,0.f,0.f,-1};
        uint i=0;
        while(i<cam.count){
            const device Node& n=tree[i];
            float3 a=(float3(n.lo)-p)*inv,b=(float3(n.hi)-p)*inv;
            float3 l=min(a,b),h=max(a,b);
            if(max(max(l.x,l.y),max(l.z,0.f))>min(min(h.x,h.y),min(h.z,hit.d))){i=n.skip;continue;}
            uint code=n.leaf;
            if(code){
                uint j=code&0xffffffu;
                uint end=j+(code>>24);
                for(;j<end;j++){
                    const device HitShape& f=triangles[j];
                    float3 ray=cross(d,f.c.xyz);
                    float weight=dot(f.b.xyz,ray);
                    if(abs(weight)<1.e-15f)continue;
                    float3 delta=p-f.a.xyz;
                    float u=dot(delta,ray)/weight;
                    if(u<-.000003f||u>1.000003f)continue;
                    float3 side=cross(delta,f.b.xyz);
                    float v=dot(d,side)/weight;
                    if(v<-.000003f||u+v>1.000003f)continue;
                    float s=dot(f.c.xyz,side)/weight;
                    if(s>1.e-6f&&s<hit.d){
                        hit={s,u,v,int(j)};
                        if(block)return hit;
                    }
                }
            }
            i++;
        }
        return hit;
    }
    struct Skin{float3 n,c;float kind;};
    Skin sample(Hit h,float3 d)const{
        const device Colour& surface=colour[h.idx];
        float u=h.u,v=h.v,w=1.f-u-v;
        float3 n=unit3(w*surface.n[0].xyz+u*surface.n[1].xyz+v*surface.n[2].xyz);
        if(dot(n,d)>0.f)n=-n;
        float3 c=w*surface.c[0].xyz+u*surface.c[1].xyz+v*surface.c[2].xyz;
        float kind=surface.n[0].w;
        if(elements::carGlass(kind)){
            float3 uv=c;
            c=elements::carInterior(uv,kind,n,-d,7.f);
            n=elements::paneNormal(uv,kind,n);
            kind=1.0546875f;
        }
        return Skin{n,c,kind};
    }
    float ao(float3 p,float3 n,float2 q,float reach)const{
        float2 s=disc(q.x,q.y);
        float3 ray=direction(n,s,sqrt(max(0.f,1.f-q.x)));
        Hit h=trace(p,ray,reach,false);
        if(h.idx<0)return 0.f;
        float d=h.d/reach;
        return (1.f-d)*(1.f-d);
    }
    float occluded(float3 p,float2 q,float angle,float reach)const{
        float3 ray=direction(cam.light.xyz,angle*disc(q.x,q.y),1.f);
        return trace(p,ray,reach,true).idx>=0?1.f:0.f;
    }
    float3 body(Hit h,float3 p,float3 d,float2 q,float2 t)const{
        Skin a=sample(h,d);
        float3 n=a.n;
        float3 base=clamp(a.c,0.f,1.1f);
        float3 lamp=cam.light.xyz;
        float ndl=dot(n,lamp);
        float fresnel=powr(1.f-sat(-dot(n,d)),4.7f);
        float farCorner=sat(dot(n,unit3(cam.right.xyz*.68f+float3(.05f,-.04f,.97f)+cam.forward.xyz*.77f)));
        float direct=sat((ndl+.102f)*.908f);
        float3 surface=p+n*.000134f;
        float occ=ao(surface,n,q,.213f);
        float light=ndl<0.f?.7f:1.f-.88f*occluded(surface,t,.187f,1.7f);
        bool bird=cam.base.w>.5f;
        bool matte=bird||a.kind==1.03125f||a.kind==1.02734375f;
        bool pane=a.kind==1.0546875f||a.kind==1.0234375f;
        bool gloss=a.kind==1.03515625f||a.kind==1.05078125f||a.kind==1.0390625f;
        float3 fill=mix(float3(.242,.236,.229),float3(.557,.634,.718),.5f+.5f*n.z);
        float3 lit=fill*(1.f-.73f*occ)+float3(.786f,.716f,.589f)*(direct*light);
        lit+=float3(.174f,.188f,.221f)*farCorner*(1.f-occ);
        if(bird)lit+=float3(.102,.094,.079)*sat(-ndl)*smoothstep(.33f,.86f,base.r);
        float3 rgb=base*sqrt(max(lit,.028f));
        float3 reflectDir=reflect(d,n);
        float glint=sat(dot(unit3(lamp-d),n));
        float weight=matte?.009f:gloss?.41f:.073f;
        float spec=(.39f*powr(glint,18.f)+2.42f*powr(glint,180.f))*weight*light;
        rgb+=float3(.92f,.93f,.894f)*spec;
        float3 outdoors=mix(float3(.245,.258,.207),float3(.862,.902,.906),smoothstep(-.12f,.10f,reflectDir.z));
        outdoors=mix(outdoors,float3(.434,.551,.647),smoothstep(.08f,.83f,reflectDir.z));
        if(pane||gloss){
            float amount=pane?.231f+.57f*fresnel:.044f+.249f*fresnel;
            rgb=mix(rgb,outdoors*(1.f-.45f*occ),amount);
        }
        float rim=(.012f+.072f*farCorner)*(matte?.7f:1.f)*fresnel;
        rgb+=float3(.897f,.948f,.98f)*rim;
        return rgb;
    }
    float3 water(float3 p,float3 d,float2 uv,float2 q,float2 t,bool pool)const{
        float x=dot(p,cam.right.xyz),y=dot(p,float3(-cam.right.y,cam.right.x,0));
        float scale=clamp(sqrt(cam.light.w*.24f),.74f,2.3f);
        x*=scale;y*=scale;
        float r0=sin(13.1f*x+139.7f*y+1.63f*sin(x*28.8f+16.2f*y));
        float r1=sin(-25.7f*x+272.8f*y+cos(x*76.84f-y*9.67f));
        float r2=sin(13.4f*x-43.81f*y+cos(5.38f*x-21.f*y));
        float r3=sin(x*37.41f+y*682.f+2.55f*sin(x*29.63f+y*31.f));
        float ripples=(.378f*r0+.256f*r1+.221f*r2+.139f*r3);
        float3 zenith=pool?float3(.554,.681,.688):float3(.526,.693,.744);
        float3 deep=pool?float3(.254,.423,.413):float3(.217,.456,.519);
        float3 sea=mix(zenith,deep,.53f-.338f*uv.y+.133f*ripples);
        float3 normal=unit3(float3(.026f*r1+.012f*r2,.049f*ripples+.013f*r0,1.f));
        float3 dir=reflect(d,normal);
        float3 delta=p+float3(0.f,0.f,.00024f);
        Hit refl=trace(delta,dir,2.29f,false);
        float mask=occluded(delta,t,.113f,1.8f);
        sea*=1.f-.233f*mask;
        if(refl.idx>=0){
            Skin s=sample(refl,dir);
            float3 pigment=s.c*(.638f+.321f*sat(dot(s.n,cam.light.xyz)));
            sea=mix(sea,pigment,.486f*exp(-3.2f*refl.d));
        }
        float near=ao(delta,float3(0,0,1),q,.079f);
        sea*=1.f-.339f*near;
        sea+=float3(.191f,.194f,.187f)*smoothstep(.697f,1.f,ripples)*(1.f-mask);
        return sea;
    }
    float3 take(float2 uv,float2 q,float2 t)const{
        float3 d=unit3(cam.forward.xyz+cam.right.xyz*(uv.x*cam.right.w)+cam.up.xyz*(uv.y*cam.up.w));
        float3 eye=cam.eye.xyz;
        int mode=int(cam.forward.w);
        bool sky=mode==1;
        bool afloat=mode==2||mode==5;
        float plane=sky||d.z>=-.00001f?1.e6f:(cam.eye.w-eye.z)/d.z;
        Hit h=trace(eye,d,plane,false);
        if(h.idx>=0)return body(h,eye+d*h.d,d,q,t);
        if(sky){
            float3 hi=float3(.563,.671,.732),lo=float3(.847,.878,.869);
            return mix(lo,hi,.529f+.412f*uv.y-.055f*uv.x);
        }
        float3 p=eye+d*plane;
        float3 paper=cam.base.xyz;
        if(plane>40.f)return paper*(.997f-.034f*uv.y-.013f*uv.x);
        if(afloat)return water(p,d,uv,q,t,mode==5);
        float3 floorPixel=p+float3(0,0,.00011f);
        float3 diff=paper*(.997f-.034f*uv.y-.013f*uv.x);
        float local=ao(floorPixel,float3(0,0,1),q,.402f);
        float cast=occluded(floorPixel,t,.247f,2.01f);
        return diff*(1.f-.489f*local)*mix(float3(1),float3(.738f,.758f,.786f),cast);
    }
};
kernel void portrait(device uchar4* out [[buffer(0)]],device const Node* tree [[buffer(1)]],
                   device const HitShape* triangles [[buffer(2)]],device const Colour* colour [[buffer(3)]],
                   constant Camera& c [[buffer(4)]],uint2 pixel [[thread_position_in_grid]]){
    if(pixel.x>=c.width||pixel.y>=c.height)return;
    Lens camera{tree,triangles,colour,c};
    uint index=pixel.x+pixel.y*c.width;
    float2 scale=2.f/float2(c.width,c.height);
    float2 uv=(float2(pixel)+.5f)*scale-1.f;
    float2 sumOffset=float2(random1(index+9303761u),random1(index+23819u));
    float2 rot=float2(random1(index+21211u),random1(index+4357u));
    float2 other=float2(random1(index+2398910u),random1(index+1992u));
    float3 sum=0.f;
    for(uint k=0;k<c.samples;++k){
        float2 off=fract(sumOffset+float2(.75487767f,.56984029f)*k)-.5f;
        float2 q=fract(rot+float2(1.f/float(c.samples),.61803399f)*k);
        float2 t=fract(other+float2(.41421356f,.7320508f)*k);
        float2 coord=uv+off*scale;coord.y=-coord.y;
        float3 value=camera.take(coord,q,t);
        sum+=value*value;
    }
    float3 result=sqrt(max(sum/float(c.samples),0.f));
    // Gentle shoulder, retaining detail on white feathers and sails.
    float top=max(max(result.r,result.g),result.b);
    if(top>.845f)result*=((.845f+.145f*(1.f-exp(-6.89f*(top-.845f))))/top);
    result*=1.012f-.036f*dot(uv,uv);
    result+=(random1(index+927u)-.5f)*.0043f;
    out[index]=uchar4(uchar3(clamp(result*255.f+.5f,0.f,255.f)),uchar(255));
}
