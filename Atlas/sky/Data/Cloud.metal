#include <metal_stdlib>
using namespace metal;
#ifndef SOUTH_DOWNS_CLOUD_FLOW
#include "CloudFlow.h"
#endif

// The CPU classifies and sorts cells and provides all weather inputs.
// This kernel only integrates the view along a ray. A new frame or a
// replay seek therefore has no temporal reprojection dependency.
struct Cell {
    float4 origin;
    float4 invRange;
    float4 slope;
    float4 optics;
    uint4 bounds;
    cloudflow::Motion flow;
    cloudflow::Shower shower;
};
struct Lens {
    float4 front,right,up,sun,atlas;
    uint4 layout;
    float4 pulse;
};
constexpr sampler densitySampler(coord::normalized, address::clamp_to_edge, filter::linear);

// CloudFlow.h is shared with the portable marcher. It is supplied by
// MetalCloud before compiling this file, including when running from the bundle.
inline float volumeMass(texture3d<float,access::sample> atlas,cloudflow::Motion flow,float3 p,float3 size,float detail=0.f){
    if(!cloudflow::inside(p.x,p.y,p.z))return 0.f;
    // Avoid the atlas where the multiplicative envelope in cloudflow::mass
    // is exactly zero. Upper banks and passive tracers use the raw radius.
    if(flow.kind>.5f){
        float z=p.z-.49f;
        if(z*z>=.28f||dot(p.xy,p.xy)>=1.32f)return 0.f;
    }else if(flow.kind<-.5f&&dot(p.xy,p.xy)>=1.23f)return 0.f;
    auto f=cloudflow::transport(flow,p.x,p.y,p.z);
    // A cumulus uses the advected radius, not the envelope radius.
    if(flow.kind==0.f&&(f.r2>=1.33f||p.z>=1.088f))return 0.f;
    float3 uvw=(float3(f.feed.x,f.feed.y,f.feed.z)+.5f)*size;
    float2 a=atlas.sample(densitySampler,uvw,level(0.f)).rg;
    float2 b=a;
    if(f.blend>.003f||flow.kind>.5f){
        float3 xyz=(float3(f.turn.x,f.turn.y,f.turn.z)+.5f)*size;
        b=atlas.sample(densitySampler,xyz,level(0.f)).rg;
    }
    float2 group=a;
    if(flow.kind==0.f){
        auto broad=cloudflow::towers(flow,p.x,p.y,p.z);
        float3 xyz=(float3(broad.x,broad.y,broad.z)+.5f)*size;
        group=atlas.sample(densitySampler,xyz,level(0.f)).rg;
        if(detail>0.f){
            // The same eddies travel with the feeding column and with
            // the toroidal cap. Integer winding across the duplicated
            // atlas edges prevents a seam as either phase crosses 96.
            float3 F=float3(f.feed.x,f.feed.y,f.feed.z);
            float3 T=float3(f.turn.x,f.turn.y,f.turn.z);
            float3 uv=2.f*F.zyx+T.yzx+float3(11.f,29.f,51.f);
            uv-=96.f*floor(uv*(1.f/96.f));
            float2 small=atlas.sample(densitySampler,(uv+.5f)*size,level(0.f)).rg;
            // Break up the exposed shoulders, leaving a common shelf at
            // condensation level. One more octave in the cooling exhaust.
            float edge=smoothstep(.12f,.67f,f.r2)+.55f*smoothstep(.29f,.92f,p.z);
            float k=detail*min(1.f,.33f+edge+.33f*flow.dissolve);
            float w=k*(.274f*small.x+.151f*small.y-.039f);
            a.x+=w;b.x+=w;
            group.xy*=1.f+.31f*k;
        }
    }
    return cloudflow::mass(flow,f,{a.x,a.y},{b.x,b.y},{group.x,group.y});
}
inline float volumeOpacity(float t){
    float u=t*(1.f+t*(.5f+t*(.16666667f+t*.04166667f)));
    return u/(1.f+u);
}

// The usual flight path is always HDR and never uses the extra High
// octave. Let the compiler eliminate those branches and their live values
// from the inner loop. The general entry point still handles every mode.
template<bool standardHDR>
inline void integrateVolume(constant Lens& lens,device const Cell* cells,
                            device const uint* lists,texture3d<float,access::sample> atlas,
                            texture2d<float,access::write> colour,
                            texture2d<float,access::write> distanceMap,uint2 pixel) {
    const bool detailed=!standardHDR&&lens.front.w>1.5f;
    const bool hdr=standardHDR||lens.front.w>0.f;
    uint width=colour.get_width(),height=colour.get_height();
    if(pixel.x>=width||pixel.y>=height)return;
    uint tile=(pixel.y/lens.layout.z)*lens.layout.w+pixel.x/lens.layout.z;
    uint last=lists[tile+1u],firstIndex=lists[tile];
    float3 rgb=float3(0.f);
    uint depth=0u;
    float alpha=0.f,rain=0.f,moment=0.f;
    if(firstIndex<last){
        float az=((float(pixel.x)+.5f)*2.f/float(width)-1.f)*lens.right.w;
        float el=(1.f-(float(pixel.y)+.5f)*2.f/float(height))*lens.up.w;
        float3 ray=normalize(lens.front.xyz+lens.up.xyz*el+lens.right.xyz*az);
        float phaseSun=saturate(dot(ray,lens.sun.xyz));
        float forward=phaseSun*phaseSun;
        forward*=forward;
        forward*=forward;
        float fwd=.33f*forward+.52f*forward*forward*forward*forward;
        float3 low=float3(-1.22f,-1.22f,-.16f),high=float3(1.22f,1.22f,1.16f);
        for(uint i=firstIndex;i<last&&alpha<.988f;i++){
            const Cell q=cells[lists[i]];
            if(pixel.x<q.bounds.x||pixel.x>=q.bounds.y||pixel.y<q.bounds.z||pixel.y>=q.bounds.w)continue;
            float ownTau=0.f,ownMoment=0.f;
            if(q.shower.rate>0.f){
                auto span=cloudflow::rainChord(q.shower,q.flow,ray.x,ray.y,ray.z);
                if(span.water>0.f){
                    float3 broad=float3(span.broad.x,span.broad.y,span.broad.z);
                    float3 fine=float3(span.fine.x,span.fine.y,span.fine.z);
                    float x=atlas.sample(densitySampler,(broad+.5f)*lens.atlas.xyz,level(0.f)).y;
                    float y=atlas.sample(densitySampler,(fine+.5f)*lens.atlas.xyz,level(0.f)).y;
                    float tau=cloudflow::showerOptics(span,x,y)*q.optics.w*(1.f-alpha);
                    rain+=tau;
                    ownTau=tau;ownMoment=tau/(span.range+180.f);
                    moment+=ownMoment;
                }
            }
            float3 v=float3(ray.xy-ray.z*q.slope.xy,ray.z)*q.invRange.xyz;
            float3 recip=1.f/select(v,float3(1.e-10f),abs(v)<1.e-10f);
            float3 nearT=(low-q.origin.xyz)*recip;
            float3 farT=(high-q.origin.xyz)*recip;
            float3 enter=min(nearT,farT),leave=max(nearT,farT);
            float a=max(0.f,max(enter.z,max(enter.x,enter.y)));
            float b=min(32000.f,min(leave.z,min(leave.x,leave.y)));
            if(a>=b)continue;
            // Rain has already been integrated, independently of the parent
            // cloud. Reject box corners whose entire segment misses the
            // circular support (r² < 1.36). Keep a guard for cancellation in
            // distant cells. In particular do NOT shift the first sample.
            float2 start=q.origin.xy+v.xy*a;
            float along=clamp(-dot(start,v.xy)/max(dot(v.xy,v.xy),1.e-30f),0.f,b-a);
            float2 closest=start+v.xy*along;
            float guard=1.18f+2.e-5f*max(abs(q.origin.x),abs(q.origin.y));
            if(dot(closest,closest)>guard*guard)continue;
            float3 dir=normalize(float3(lens.sun.xy-lens.sun.z*q.slope.xy,lens.sun.z)*q.invRange.xyz);
            float inc=max(abs(v.z),max(abs(v.x)*.58f,abs(v.y)*.58f));
            float stride=(.065f+saturate((q.invRange.w-2200.f)/6600.f)*.056f)/inc;
            if(q.flow.kind<.5f)stride=min(stride,37.f+q.invRange.w*.005f);
            else stride=min(stride,q.flow.kind<1.5f?58.f:92.f);
            if(detailed&&q.flow.kind<.5f){
                // Fine coverage prevents combs on the illuminated edges.
                // Preserve the same optical depth, even for a short final step.
                stride*=mix(.43f,.70f,smoothstep(2700.f,10600.f,q.invRange.w));
            }
            bool fine=detailed&&q.flow.kind==0.f;
            float detail=fine?(1.f-.71f*smoothstep(3900.f,13700.f,q.invRange.w)):0.f;
            float t=1.f,light=0.f,first=0.f,litDepth=0.f;
            for(float d=a;d<b;d+=stride){
                float ds=min(b-d,stride);
                float3 p=q.origin.xyz+v*(d+.5f*ds);
                float mass=volumeMass(atlas,q.flow,p,lens.atlas.xyz,detail);
                if(mass<=.0001f)continue;
                // Retain a dense optical core and carve translucent edges.
                float densityGain=fine?mix(.71f,1.38f,smoothstep(.043f,.41f,mass)):1.f;
                float absorb=volumeOpacity(q.optics.x*ds*mass*densityGain);
                float optical=0.f;
                if(fine){
                    // Resolve local self-shade in the first few tens of
                    // metres. Coarsen in the interior, then integrate the
                    // long tail analytically in desheared space.
                    optical=.037f*volumeMass(atlas,q.flow,p+dir*.0185f,lens.atlas.xyz,detail)
                           +.090f*volumeMass(atlas,q.flow,p+dir*.082f,lens.atlas.xyz)
                           +.143f*volumeMass(atlas,q.flow,p+dir*.1985f,lens.atlas.xyz)
                           +.182f*volumeMass(atlas,q.flow,p+dir*.361f,lens.atlas.xyz);
                    float3 sp=p+dir*.452f;
                    optical+=cloudflow::sunTail(sp.x,sp.y,sp.z,dir.x,dir.y,dir.z);
                }else if(q.flow.kind==0.f){
                    optical=.080f*volumeMass(atlas,q.flow,p+dir*.040f,lens.atlas.xyz)
                           +.220f*volumeMass(atlas,q.flow,p+dir*.190f,lens.atlas.xyz);
                    float3 sp=p+dir*.30f;
                    optical+=cloudflow::sunTail(sp.x,sp.y,sp.z,dir.x,dir.y,dir.z);
                }else if(q.flow.kind>.5f&&q.flow.kind<1.5f){
                    optical=cloudflow::sunTail(p.x,p.y,p.z,dir.x,dir.y,dir.z);
                }
                float transmitted=1.f/(1.f+1.22f*optical*q.optics.y);
                if(fine){
                    float tau=optical*q.optics.y;
                    // Keep the soft multiple-scattering floor but give
                    // unoccluded turrets a warmer, more directional key.
                    transmitted=mix(transmitted,exp2(-1.66f*tau),.52f);
                }
                float source=cloudflow::sourceLight(q.flow,p.z,transmitted,fwd)*cloudflow::showerShade(q.shower.rate,p.z);
                if(fine){
                    float rim=smoothstep(.44f,.94f,transmitted);
                    float soft=1.f-smoothstep(.036f,.241f,mass);
                    source+=q.flow.beam*rim*(.080f+.19f*forward*soft)
                        +.021f*(1.f-transmitted)*smoothstep(.05f,.76f,p.z);
                }
                // Path of the light reaching this pixel. Use the first
                // moment for detail so faint strands cannot switch layers.
                if(fine)litDepth+=t*absorb*(d+.5f*ds);
                light+=t*absorb*source;
                t*=1.f-absorb;
                if(first==0.f&&t<.97f)first=d+.5f*ds;
                if(t<.022f)break;
            }
            float coverage=(1.f-t)*q.optics.w;
            if(coverage<.0005f)continue;
            // Flight keeps the brightly illuminated cloud edges. Only the
            // compact CPU-comparison target needs the old highlight curve.
            float l=light/(1.f-t);
            if(fine){
                // A small warm/cool division across the direct-light edge.
                // Do not stretch the dark centres of precipitating cells.
                float neutral=saturate(1.1f-q.shower.rate);
                l+=(.11f*neutral+.037f)*clamp(l-.81f,-.23f,.34f);
                // Very close to a cloud top, the projected size of the
                // transport lattice can exceed the size of the glider.
                // Resolve smaller eddies on the illuminated material once
                // per ray. Density, depth and the eclipse stay unchanged.
                float range=litDepth/max(.0005f,1.f-t);
                float nearFace=1.f-smoothstep(260.f,740.f,range);
                float key=smoothstep(.23f,.78f,-dot(ray,lens.sun.xyz));
                if(nearFace*key>.001f){
                    float3 pos=q.origin.xyz+v*range;
                    auto f=cloudflow::transport(q.flow,pos.x,pos.y,pos.z);
                    float3 uv=float3(f.feed.x,f.feed.y,f.feed.z);
                    // Integer combinations of the wrapped coordinates for
                    // continuity across both the periodic atlas edges.
                    float3 wide=9.f*uv.zxy-4.f*uv.yzx+float3(59.f,13.f,7.f);
                    float3 thin=24.f*uv.xyz+11.f*uv.yzx-float3(14.f,9.f,75.f);
                    wide-=floor(wide/96.f)*96.f;
                    float2 a=atlas.sample(densitySampler,(wide+.5f)*lens.atlas.xyz,level(0.f)).rg;
                    thin+=float3(a.x,a.y,-a.x)*3.2f;
                    thin-=floor(thin/96.f)*96.f;
                    float2 b=atlas.sample(densitySampler,(thin+.5f)*lens.atlas.xyz,level(0.f)).rg;
                    float structure=dot(a,float2(.22f,.127f))+dot(b,float2(.117f,.087f));
                    l+=clamp(structure,-.27f,.21f)*key*nearFace*neutral*q.flow.beam;
                }
            }
            if(!hdr)l=cloudflow::radiance(l);
            float3 tone=float3(.775f,.827f,.862f)+float3(1.03f*l-.815f,l-.818f,.78f*l-.643f)*q.optics.z;
            if(fine){
                float key=clamp(l-.81f,-.35f,.53f);
                tone+=float3(.068f,.041f,-.041f)*key*sqrt(q.optics.z);
            }
            if(!hdr)tone=saturate(tone);
            if(lens.sun.w>0.f){
                float day=q.slope.z,warm=q.slope.w;
                tone*=float3(.045f+.955f*day+.33f*l*warm,.065f+.935f*day+.035f*l*warm,.14f+.86f*day-.26f*warm);
                if(!hdr)tone=saturate(tone);
            }
            if(hdr){
                // Approximate the palette's 2.2 transfer before opacity
                // weighting so overlapping cloud is composited linearly.
                tone=max(tone,float3(0.f));
                tone=tone*tone*(.80f+.20f*tone)*1.42f;
            }
            // From above base the parent cloud is in front of its own
            // rain. From below, the shaft is in front of the parent.
            if(q.shower.z>0.f&&ownTau>0.f){
                rain=max(0.f,rain-ownTau*coverage);
                moment=max(0.f,moment-ownMoment*coverage);
            }
            // Scatter within the emitting volume before compositing any
            // overlapping foreground cloud. A wisp cannot switch the
            // entire glow on or off by changing the first-hit distance.
            if(lens.pulse.w>.001f&&hdr&&q.flow.kind>=0.f){
                float d=dot(lens.pulse.xyz,ray);
                float3 sep=lens.pulse.xyz-ray*clamp(d,a,b);
                float3 q0=q.origin.xyz+float3(lens.pulse.xy-lens.pulse.z*q.slope.xy,lens.pulse.z)*q.invRange.xyz;
                float inside=(1.f-smoothstep(.58f,1.27f,dot(q0.xy,q0.xy)))*
                             smoothstep(-.22f,.11f,q0.z)*(1.f-smoothstep(.84f,1.23f,q0.z));
                float depth=smoothstep(-300.f,310.f,d-first)*(1.f-smoothstep(2100.f,4550.f,d-first));
                float halo=exp(-dot(sep,sep)*.00000084f);
                tone+=float3(.52f,.61f,.81f)*(depth*inside*halo*lens.pulse.w*(1.f-smoothstep(6900.f,21900.f,d)));
            }
            float weight=coverage*(1.f-alpha);
            rgb+=tone*weight;alpha+=weight;
            if(!depth&&alpha>.002f)depth=max(1u,uint(first>0.f?first:(a+b)*.5f));
        }
    }
    colour.write(float4(rgb,alpha),pixel);
    float rainRange=cloudflow::showerRange(rain,moment);
    distanceMap.write(float4(float(depth&255u)/255.f,float(depth>>8)/255.f,
                             volumeOpacity(rain),rainRange),pixel);
}

kernel void soaringVolume(constant Lens& lens [[buffer(0)]],
                          device const Cell* cells [[buffer(1)]],
                          device const uint* lists [[buffer(2)]],
                          texture3d<float,access::sample> atlas [[texture(0)]],
                          texture2d<float,access::write> colour [[texture(1)]],
                          texture2d<float,access::write> distanceMap [[texture(2)]],
                          uint2 pixel [[thread_position_in_grid]]) {
    integrateVolume<false>(lens,cells,lists,atlas,colour,distanceMap,pixel);
}

kernel void soaringStandard(constant Lens& lens [[buffer(0)]],
                            device const Cell* cells [[buffer(1)]],
                            device const uint* lists [[buffer(2)]],
                            texture3d<float,access::sample> atlas [[texture(0)]],
                            texture2d<float,access::write> colour [[texture(1)]],
                            texture2d<float,access::write> distanceMap [[texture(2)]],
                            uint2 pixel [[thread_position_in_grid]]) {
    integrateVolume<true>(lens,cells,lists,atlas,colour,distanceMap,pixel);
}
