#include <metal_stdlib>
using namespace metal;
// Source palettes, diffuse atlases and material detail are authored with
// the original 2.2 transfer. Illumination, atmospheric compositing, glass,
// coverage resolve and metering share linear light until CameraPass.
inline float3 linearLight(float3 authored){
    return powr(max(authored,0.f),float3(2.2f));
}
inline float4 displayColour(float3 c,float alpha){
    return float4(clamp(c,0.f,65504.f),alpha);
}
struct Vertex { packed_float3 p; packed_float3 n; packed_float3 c; float kind; };
struct StaticVertex { packed_float3 position; ushort2 uv; uchar4 rgba; uint packedNormal; };
struct Camera { float4 eye, right, up, forward, motion, centre, part[5], sun; elements::Breeze breeze; elements::Airways trafficSky; float4 render,airOrigin,tug,cloudLight,hillCentres,residual; };
struct Vary {
    // The depth prepass and the visible terrain use different pipelines.
    float4 clip [[position, invariant]];
    float3 ray;
    // A thin wing can cover one sample with its centre outside the
    // triangle. Evaluate its colour on the covered part of the pixel.
    float3 c [[centroid_perspective]];
    float3 normal;
    float kind [[flat]];
    float arrival;
    float3 pilotN [[centroid_perspective]];
};
// The general normal slot doubles as UVs for textured ground and walls.
// Keep those at pixel centres for derivatives. Glass uses the real normal.
struct GlassVary {
    float3 local [[centroid_perspective]];
    float4 clip [[position]];
    float3 ray [[centroid_perspective]];
    float3 c [[centroid_perspective]];
    float3 normal [[centroid_perspective]];
    float kind [[flat]];
};
constant float3 haze=float3(.775,.827,.862);
constexpr sampler terrainSampler(coord::normalized, address::mirrored_repeat, filter::linear, mip_filter::linear, max_anisotropy(4));
constexpr sampler parcels(coord::normalized, address::clamp_to_edge, filter::nearest);
constexpr sampler leaves(coord::normalized, address::clamp_to_edge, filter::linear, mip_filter::linear);
constexpr sampler skies(coord::normalized, address::repeat, filter::linear);
constexpr sampler tiles(coord::normalized, address::repeat, filter::linear, mip_filter::linear);
// Weather mode. motion.xy anchors the cast-shadow atlas in world metres,
// z selects the day (+8 with active showers), w the beam at the aircraft.
constexpr sampler skyLayer(coord::normalized,address::clamp_to_edge,filter::linear);
constexpr sampler firstHit(coord::normalized,address::clamp_to_edge,filter::nearest);
inline float2 onscreen(float2 p,constant Camera& cam){
    return p*(.5f*cam.forward.w)/float2(cam.right.w,cam.up.w);
}
// The pilot view often contains just the wings, sometimes no aircraft.
// Project the same closed exterior loft from every camera and average
// its covered area under a finite solar disc, preserving taper and holes.
inline float3 castU(float3 light){
    float3 u=float3(-light.y,light.x,0);
    return dot(u,u)<1.e-8f?float3(1,0,0):normalize(u);
}
vertex float4 sailplaneSun(uint i [[vertex_id]],device const packed_float3* shell [[buffer(0)]],
                            constant Camera& cam [[buffer(1)]]){
    float3 p=shell[i],u=castU(cam.sun.xyz),v=cross(cam.sun.xyz,u);
    return float4(dot(p,u)/12.f,dot(p,v)/12.f,.5f+dot(p,cam.sun.xyz)/22.f,1.f);
}
fragment float2 sailplaneInk(float4 pos [[position]]){
    return float2(1.f,pos.z);
}
inline float castAircraft(float3 delta,constant Camera& cam,texture2d<float> projection,float slot){
    float along=-dot(delta,cam.sun.xyz);
    if(along< -10.f||along>=880.f)return 0.f;
    float3 u=castU(cam.sun.xyz),v=cross(cam.sun.xyz,u);
    float2 q=float2(dot(delta,u),-dot(delta,v));
    float disc=.00465f*max(0.f,along);
    if(dot(q,q)>(10.f+disc)*(10.f+disc))return 0.f;
    float2 scale=float2(cam.tug.w>0.f?.5f:1.f,1.f);
    float2 uv=(.5f+q/24.f+float2(slot,0))*scale;
    constexpr sampler area(coord::normalized,address::clamp_to_zero,filter::linear,mip_filter::linear);
    float mip=log2(max(1.f,.74f*disc*float(projection.get_height())/24.f));
    float2 centre=projection.sample(area,uv,level(mip)).rg;
    float2 filtered=centre;
    if(disc>.006f){
        float r=.69f*disc/24.f;
        float2 a=float2(r*scale.x,0),b=float2(0,r),c=(a+b)*.707107f,e=(a-b)*.707107f;
        float2 perimeter=projection.sample(area,uv+a,level(mip)).rg+projection.sample(area,uv-a,level(mip)).rg+
                        projection.sample(area,uv+b,level(mip)).rg+projection.sample(area,uv-b,level(mip)).rg+
                        projection.sample(area,uv+c,level(mip)).rg+projection.sample(area,uv-c,level(mip)).rg+
                        projection.sample(area,uv+e,level(mip)).rg+projection.sample(area,uv-e,level(mip)).rg;
        filtered=mix(filtered,.125f*perimeter,.82f*smoothstep(.006f,.025f,disc));
    }
    // A wing can be lower than the fuselage, or a nearby obstacle can
    // be on the sunlit side of the aircraft. Use the caster range itself.
    float coverage=filtered.x;
    if(along<10.f){
        if(coverage<.001f)return 0.f;
        float separation=along+(filtered.y/coverage-.5f)*22.f;
        // A near tug or a launch crew member can receive its own shadow.
        // Reject coplanar coverage on sloping panels across a depth texel.
        coverage*=cam.tug.w>0.f?smoothstep(.022f,.100f,separation):smoothstep(-.08f,.025f,separation);
    }
    return coverage*(1.f-smoothstep(580.f,880.f,along));
}

inline float gliderMask(float3 p,constant Camera& cam,texture2d<float> projection){
    if(cam.part[0].w==0.f||cam.sun.z<=.015f)return 0.f;
    float m=castAircraft(p-cam.centre.xyz,cam,projection,0.f);
    if(cam.tug.w>0.f)m=max(m,castAircraft(p-cam.tug.xyz,cam,projection,1.f));
    return m;
}

// Buildings are projected from real ridges, hips and walls. Depth is
// monotone towards the sun. A receiver can sit uphill of its caster.
inline float4 houseClip(float3 p,constant float4* basis,uint i){
    float4 frame=basis[3+i];
    float2 st=float2(dot(p,basis[0].xyz),dot(p,basis[1].xyz));
    return float4(2.f*(st-frame.xy)*frame.zw,.5f+dot(p,basis[2].xyz)/9000.f,1.f);
}
vertex float4 buildingSun(uint i [[vertex_id]],device const StaticVertex* v [[buffer(0)]],
                           constant float4* basis [[buffer(1)]],constant uint& band [[buffer(2)]],
                           constant float4& origin [[buffer(3)]]){
    return houseClip(float3(v[i].position)-origin.xyz,basis,band);
}
vertex float4 regionalSun(uint i [[vertex_id]],device const packed_float3* v [[buffer(0)]],
                           constant float4* basis [[buffer(1)]],constant uint& band [[buffer(2)]],
                           constant float4& origin [[buffer(3)]]){
    return houseClip(float3(v[i])-origin.xyz,basis,band);
}
// Moving silhouettes use their actual meshes, sun direction and depth.
// World-space UVs stay fixed when a head movement recentres either band.
inline float4 actorClip(float3 p,constant Camera& cam,float4 grid,bool relative=false){
    float3 origin=float3(512.f*floor(cam.eye.xy*(1.f/512.f)+.5f),145.f);
    float3 q=relative?p+(cam.eye.xyz-origin):p-origin;
    float2 uv=float2(dot(q,cam.part[0].xyz),dot(q,cam.part[1].xyz));
    return float4(2.f*grid.z*(uv-grid.xy),.5f+dot(q,cam.part[2].xyz)/3300.f,1.f);
}
struct ActorShadow { float4 clip [[position]]; float opacity [[flat]]; };
vertex ActorShadow actorSun(uint i [[vertex_id]],device const Vertex* v [[buffer(0)]],
                       constant Camera& cam [[buffer(1)]],constant float4& grid [[buffer(2)]]){
    // Work crews can be accompanied by marks on the ground. These do
    // not obscure the sun. The body meshes use flat colour or metal.
    float kind=elements::actorMaterial(v[i].kind);
    if(kind<.5f||kind==1.06640625f||kind==elements::pitchTag()||kind==elements::trackTag()||kind==elements::stalkTag())
        return {float4(2.f,2.f,0.f,1.f),0.f};
    return {actorClip(float3(v[i].p),cam,grid,elements::localActor(v[i].kind)),elements::actorCoverage(v[i].kind)};
}
fragment void actorShadowCoverage(ActorShadow in [[stage_in]],constant uint2& phase [[buffer(0)]]){
    // One threshold for all surfaces on the same light ray. Independent
    // tests per triangle would combine into an opaque vehicle shadow.
    if(in.opacity<1.f){
        uint2 texel=uint2(in.clip.xy)+phase;
        uint code=texel.x*0x9e3779b9u^texel.y*0x85ebca6bu;
        code=(code^(code>>16))*0x7feb352du;
        code=(code^(code>>15))*0x846ca68bu;
        float rank=float((code^(code>>16))&65535u)*(1.f/65536.f);
        if(in.opacity<rank)discard_fragment();
    }
}
inline float3 shadowGradient(float3 world,float2 scale,float depth,constant Camera& cam){
    return float3(float2(dot(world,cam.part[0].xyz),-dot(world,cam.part[1].xyz))*scale,
                  dot(world,cam.part[2].xyz)*depth);
}

// Integrate the receiver pixel in light space. The tap depth follows the
// local receiver plane, preserving a contact edge on sloping ground.
inline float filteredCaster(depth2d<float> atlas,float3 sample,float2 offset,float side,
                           float3 dx,float3 dy,bool fine){
    constexpr sampler pcf(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::less);
    const float2 step=1.f/float2(atlas.get_width(),atlas.get_height());
    const float2 lo=offset+.5f,hi=offset+side-.5f;
    const float footprint=max(length(dx.xy),length(dy.xy));
    const float area=smoothstep(.70f,1.90f,footprint);
    if(!fine&&area<=0.f)return atlas.sample_compare(pcf,clamp(sample.xy,lo,hi)*step,sample.z);
    const float amount=.29f/max(1.f,footprint*.15f);
    const float3 a=mix(fine?float3(.68f,.28f,0.f):float3(0.f),amount*(dx+dy),area);
    const float3 b=mix(fine?float3(-.28f,.68f,0.f):float3(0.f),amount*(dx-dy),area);
    auto compare=[&](float3 delta){
        return atlas.sample_compare(pcf,clamp(sample.xy+delta.xy,lo,hi)*step,sample.z+delta.z);
    };
    return .25f*(compare(a)+compare(-a)+compare(b)+compare(-b));
}

inline float movingShade(float3 ray,float3 dxRay,float3 dyRay,float d,constant Camera& cam,
                         depth2d<float> atlas,constant float4* grids,float incidence=1.f){
    if(d>=850.f||grids[1].w==0.f||cam.sun.z<=.027f)return 0.f;
    // Caster meshes are relative to the rounded eye. Rendering removes its
    // residual from the visible rays, so restore it before shadow lookup.
    const float3 p=ray+cam.residual.xyz;
    float remaining=1.f,shade=0.f;
    float2 size=float2(atlas.get_width(),atlas.get_height());
    for(uint i=0;i<2;i++){
        float4 grid=grids[i];
        if(grid.w==0.f)continue;
        float4 c=actorClip(p,cam,grid,true);
        float edge=max(abs(c.x),abs(c.y));
        if(edge>=.996f||c.z<=0.f||c.z>=1.f)continue;
        const float side=i?size.x-size.y:size.y;
        const float2 offset=float2(i?size.y:0.f,0.f);
        const float2 texel=offset+(.5f+c.xy*float2(.5f,-.5f))*side;
        float cover=grid.w*(1.f-smoothstep(.76f,.994f,edge));
        // Near grazes need a little depth tolerance on sloping bodywork.
        // A level ground receiver has no self caster in this projection.
        float slope=1.f-saturate(incidence);
        float bias=(i?.064f:(.20f+1.65f*slope*slope)/(side*grid.z))/3300.f;
        const float2 scale=float2(side*grid.z);
        const float3 dx=shadowGradient(dxRay,scale,1.f/3300.f,cam),dy=shadowGradient(dyRay,scale,1.f/3300.f,cam);
        const float k=filteredCaster(atlas,float3(texel,c.z+bias),offset,side,dx,dy,!i&&side>1500.f);
        shade+=k*cover*remaining;
        remaining*=1.f-cover;
        if(remaining<.001f)break;
    }
    return shade*(1.f-smoothstep(585.f,850.f,d))*smoothstep(.027f,.08f,cam.sun.z);
}
inline float houseTap(float4 c,float3 dxRay,float3 dyRay,float incidence,uint band,
                      constant Camera& cam,depth2d<float> roofs){
    if(any(abs(c.xy)>.996f)||c.z<=0.f||c.z>=1.f)return 0.f;
    const float side=float(roofs.get_height());
    const float2 offset=float2(float(band)*side,0.f);
    const float2 texel=offset+(.5f+c.xy*float2(.5f,-.5f))*side;
    // Only walls/roofs can self-shadow. The terrain was deliberately not
    // rasterised here, avoiding both slope acne and ground detachment.
    float bias=.045f;
    if(incidence>=0.f){
        float texel=1.f/(float(roofs.get_height())*min(cam.part[3+band].z,cam.part[3+band].w));
        bias+=min(4.f,1.65f*texel*sqrt(saturate(1.f-incidence*incidence))/max(.15f,incidence));
    }
    const float2 scale=side*cam.part[3+band].zw;
    const float3 dx=shadowGradient(dxRay,scale,1.f/9000.f,cam),dy=shadowGradient(dyRay,scale,1.f/9000.f,cam);
    return filteredCaster(roofs,float3(texel,c.z+bias/9000.f),offset,side,dx,dy,false);
}
inline float houseMask(float3 ray,float3 dxRay,float3 dyRay,float d,float incidence,
                       constant Camera& cam,depth2d<float> roofs,constant float4* grids){
    if(cam.part[2].w==0.f||d>=1910.f)return 0.f;
    const float3 p=ray+cam.residual.xyz+(cam.eye.xyz-grids[2].xyz);
    const float4 close=houseClip(p,cam.part,0);
    const float edge=max(abs(close.x),abs(close.y));
    const float transition=max(smoothstep(210.f,320.f,d),smoothstep(.81f,.98f,edge));
    const float a=transition<1.f?houseTap(close,dxRay,dyRay,incidence,0,cam,roofs):0.f;
    const float b=transition>0.f?houseTap(houseClip(p,cam.part,1),dxRay,dyRay,incidence,1,cam,roofs):0.f;
    return mix(a,b,transition);
}
inline float3 groundBackscatter(float3 rgb,float3 p,constant Camera& cam,float sunlit,texture2d<float> projection){
    if(sunlit<.001f||cam.centre.z< -500.f||cam.sun.z<=.022f)return rgb;
    float3 ray=p-cam.eye.xyz;
    float d=length(ray);
    float cosine=-dot(ray,cam.sun.xyz)/max(.01f,d);
    float strength=sunlit*smoothstep(.022f,.13f,cam.sun.z);
    // Diffuse opposition brightening on vegetation, without spectral rings.
    if(cosine>.975f){
        float a=max(0.f,1.f-cosine);
        float back=(.16f/(1.f+a*2200.f)+.062f/(1.f+a*240.f))*smoothstep(.975f,.993f,cosine);
        rgb+=rgb*(1.f-saturate(rgb))*back*strength*smoothstep(5.f,25.f,d);
    }
    return rgb*(1.f-float3(.59f,.53f,.43f)*gliderMask(p,cam,projection)*strength);
}
inline float4 cloudReceiver(float4 fog,float3 dir,float front,constant Camera& cam,texture2d<float> projection){
    // The flight map is premultiplied linear light. The portable fallback
    // uses palette bytes, so decode its straight colours before weighting.
    if(fog.a<=0.f)return 0.f;
    if(cam.render.z<.5f)fog.rgb=linearLight(min(fog.rgb/max(fog.a,1.f/255.f),1.f))*(fog.a*1.42f);
    if(cam.render.z<.5f&&cam.breeze.lightPulse>.001f&&front>0.f){
        float3 v=float3(cam.breeze.lightX,cam.breeze.lightY,cam.breeze.lightZ)-cam.eye.xyz;
        float d=dot(v,dir);
        float3 edge=v-dir*d;
        float through=smoothstep(-940.f,200.f,d-front)*(1.f-smoothstep(1800.f,4200.f,d-front));
        float near=1.f-smoothstep(7600.f,22300.f,d);
        float halo=exp(-dot(edge,edge)*.00000082f);
        fog.rgb+=float3(.52f,.61f,.81f)*(through*near*fog.a*halo*cam.breeze.lightPulse);
    }
    if(fog.a<.015f||front<=0.f||cam.sun.z<=.02f||cam.motion.w<=.01f)return fog;
    float facing=-dot(dir,cam.sun.xyz);
    float beam=cam.motion.w*smoothstep(.025f,.12f,cam.sun.z);
    float cover=smoothstep(.015f,.55f,fog.a)*beam;
    if(facing>.978f){
        float theta=sqrt(max(0.f,2.f-2.f*facing));
        // First two droplet rings. Angular size is independent of the
        // receiver distance, blue inside, red outside. Only illuminated
        // cloud contributes. The centre follows the observer's antisolar ray.
        float3 radius=float3(.061f,.053f,.046f);
        float3 a=(theta-radius)/.0082f,b=(theta-radius*1.84f)/.012f;
        float3 rings=.143f*exp(-a*a)+.046f*exp(-b*b);
        float core=.105f*exp(-theta*theta*510.f);
        float3 lift=core+rings-.030f*exp(-((theta-.075f)*(theta-.075f)/.001024f));
        // HDR crowns can be several times brighter than diffuse white.
        // Keep spectral contrast in sunlight without boosting dim vapour.
        float energy=1.f;
        if(cam.cloudLight.x>0.f)
            energy=clamp(.14f+1.13f*fog.g/max(.55f,fog.a),1.f,3.25f);
        fog.rgb+=cover*fog.a*(1.f-smoothstep(.136f,.188f,theta))*lift*(2.f*energy);
    }
    // A sunlit cloud face can receive the aircraft silhouette. Looking
    // through vapour towards the sun, the first scattering distance is
    // not a solid screen. Projecting the whole shadow there gives a
    // second, sharp glider floating between the camera and the aircraft.
    if(cam.centre.z> -500.f&&facing>-.34f){
        float plane=cam.part[0].w;
        float blend=plane>1.f?smoothstep(.947f,.978f,facing):0.f;
        float depth=mix(front,plane/max(.94f,facing),blend);
        float receiver=smoothstep(-.34f,.43f,facing)*smoothstep(3.f,27.f,depth);
        fog.rgb*=1.f-float3(.73f,.69f,.60f)*(cover*receiver)*gliderMask(cam.eye.xyz+depth*dir,cam,projection);
    }
    return fog;
}
inline float3 throughCloud(float3 rgb,float2 uv,texture2d<float> water,float3 dir,float front,constant Camera& cam,texture2d<float> projection,thread float& path){
    float4 fog=cloudReceiver(water.sample(skyLayer,uv,level(0.f)),dir,front,cam,projection);
    // Ease through the first few metres instead of popping the complete
    // projected column into a roof, aircraft or hillside at the cloud edge.
    fog*=smoothstep(0.f,clamp(.034f*front,8.f,165.f),path-front);
    path=mix(path,front,fog.a);
    return rgb*(1.f-fog.a)+fog.rgb;
}
inline float3 clearDay(float3 dir,constant Camera& cam){
    skylight::RGB sky=skylight::dome(dir.x,dir.y,dir.z,cam.eye.z,cam.sun.x,cam.sun.y,cam.sun.z,false);
    float3 base=linearLight(float3(sky.r,sky.g,sky.b))*1.28f;
    // The forward lobe extends far beyond the disc. This is illumination
    // of the sky itself, so its radiance falls behind intervening clouds.
    float d2=max(0.f,2.f-2.f*dot(dir,cam.sun.xyz));
    if(d2<.30f){
        float halo=(.049f/(.012f+d2)+.0046f/(.00028f+d2))*exp(-22.f*d2);
        float above=smoothstep(-.007f,.055f,dir.z)*smoothstep(-.014f,.058f,cam.sun.z);
        float3 tint=mix(float3(1.f,.60f,.28f),float3(1.f,.93f,.81f),smoothstep(.03f,.48f,cam.sun.z));
        base+=tint*halo*above*(1.f-smoothstep(.19f,.30f,d2));
    }
    return base;
}
inline float3 solarDisc(float3 dir,constant Camera& cam,float transmission){
    // Relative to a unit Lambertian white normal to the beam, a uniform
    // disc has radiance 1/sin(radius)^2. The limb term averages to one
    // over its projected area. Peak before extinction is below 55,500.
    constexpr float radius=.00465f;
    float3 delta=dir-cam.sun.xyz;
    float d2=dot(delta,delta);
    if(d2>.0004f||dir.z<-.005f||transmission<=0.f)return 0.f;
    float pixel=clamp(cam.forward.w*max(.4f,dot(dir,cam.forward.xyz)),.00001f,.015f);
    float area=saturate(.5f+(radius-sqrt(d2))/pixel)*smoothstep(-.002f,.002f,dir.z);
    float limb=.60f+.60f*sqrt(saturate(1.f-d2/(radius*radius)));
    float airMass=max(0.f,1.f/max(.019f,cam.sun.z+.028f)-1.f)*exp(-max(0.f,cam.eye.z)/7900.f);
    float3 extinction=exp(-float3(.093f,.143f,.234f)*airMass);
    return extinction*(area*limb*transmission/(radius*radius));
}
inline float3 airDay(float3 dir,constant Camera& cam,float2 uv,float cover,
                     texture2d<float> water,texture2d<float> depthCloud,texture2d<float> projection,bool primary=false){
    float3 base=clearDay(dir,cam);
    auto mark=elements::track(cam.trafficSky,dir.x,dir.y,dir.z,cam.forward.w);
    float opacity=cam.sun.z>0.f?mark.opacity:0.f;
    float3 colour=linearLight(float3(.99f,1.f,1.025f)*mark.light);
    // Reflection rays outside the volume's projection have no reliable
    // cloud depth. Do not reflect an unoccluded trail into the canopy.
    if(mark.trail)opacity*=cover;
    if(cover<=0.f)return mix(base,colour,opacity);
    float4 fog=water.sample(skyLayer,uv,level(0.f))*cover;
    float2 rg=depthCloud.sample(firstHit,uv,level(0.f)).rg;
    float front=(rg.x+rg.y*256.f)*255.f;
    fog=cloudReceiver(fog,dir,front,cam,projection);
    float3 sky=base*(1.f-fog.a)+fog.rgb;
    if(primary){
        // The short cloud integration terminates at 2.2% transmission.
        // Suppress the direct sun behind opaque cloud, retaining its
        // scattered light. A passing aircraft can cover the disc too.
        float clear=saturate(1.f-fog.a);
        float direct=min(clear*clear*clear*clear,cam.motion.w)*(1.f-opacity);
        sky+=solarDisc(dir,cam,direct);
    }
    if(opacity<=0.f)return sky;
    if(front>0.f&&mark.range<front)return mix(sky,colour,opacity);
    if(mark.trail)opacity*=elements::wakeTransmission(fog.a);
    return sky+(colour-base)*(opacity*(1.f-fog.a));
}
inline float beamAt(float3 p,constant Camera& cam,texture2d<float> shadows){
    if(cam.render.z<0.f||cam.render.z>1.f)return 1.f;
    float2 uv=(p.xy-(cam.sun.xy*cam.sun.w)*p.z-cam.motion.xy)*(1.f/16384.f);
    float feather=saturate((.5f-max(abs(uv.x-.5f),abs(uv.y-.5f)))*12.f);
    if(feather<=0.f)return 1.f;
    return 1.f-feather*(1.f-shadows.sample(skyLayer,uv,level(0.f)).r);
}
// The same map reaches turf, roads, buildings and the TreeLab shader.
// R = horizon tangent, G = N.L, B = maximum height reached by shadow,
// A = survey height. Height channels let treetops emerge into the sun.
inline float2 hillSample(float4 light,float slope,float altitude,bool elevated,float grazing){
    float visible=grazing>0.f?elements::pastureBeam(grazing,light.y,slope-light.x)
                            :smoothstep(-.014f,.014f,slope-light.x);
    if(elevated){
        float high=smoothstep(-1.6f,1.6f,altitude-light.z);
        visible=mix(visible,high,smoothstep(.5f,3.f,altitude-light.w));
    }
    return float2(visible,light.y);
}
inline float2 hillLight(float3 p,constant Camera& cam,texture2d<float> nearHills,
                        texture2d<float> farHills,bool elevated,bool grass=false){
    // Resolve visibility on each grid first. Interpolating two horizons
    // before the threshold can drag a shadow across a hillside as the
    // viewer moves, especially where the 20 m grid straddles a crest.
    float span=length(p.xy-cam.eye.xy);
    if(span>=9650.f||cam.sun.z<=0.f)return float2(1,0);
    float grazing=grass?cam.sun.z:0.f;
    float slope=cam.sun.z/max(.01f,length(cam.sun.xy));
    float blend=smoothstep(1250.f,1780.f,span);
    float2 light=0.f;
    if(blend<1.f){
        float2 centre=cam.hillCentres.xy;
        float2 uv=(p.xy-centre)/3840.f+.5f;
        light=hillSample(nearHills.sample(skyLayer,uv,level(0.f)),slope,p.z,elevated,grazing);
    }
    if(blend>0.f){
        float2 centre=cam.hillCentres.zw;
        float2 uv=(p.xy-centre)/20480.f+.5f;
        float2 wide=hillSample(farHills.sample(skyLayer,uv,level(0.f)),slope,p.z,elevated,grazing);
        light=mix(light,wide,blend);
    }
    float range=1.f-smoothstep(8100.f,9650.f,span);
    return float2(1.f-range*(1.f-light.x),range*(light.y-cam.sun.z));
}
// A short quadrature through the aerosol layer between the camera and
// first receiver. The sampled direct beam includes intervening cloud
// and the height of the ridge shadow at each point above the surface.
inline float3 ridgeFill(float visibility,constant Camera& cam){
    float low=1.f-smoothstep(.11f,.56f,cam.sun.z);
    return 1.f-float3(.20f,.163f,.101f)*(1.f-visibility)*(.5f+.5f*low)*smoothstep(.005f,.084f,cam.sun.z);
}
template<bool clear=false>
inline float3 scatterPath(float3 rgb,float3 dir,float metres,constant Camera& cam,
                          texture2d<float> castLight,texture2d<float> nearHills,texture2d<float> farHills){
    float c=dot(dir,cam.sun.xyz);
    float humid=2.f*fract(cam.motion.z);
    float edge=.78f-.155f*humid;
    if(cam.render.y<=0.f||c<edge||metres<12.f||cam.sun.z<=0.f)return rgb;
    float range=min(metres,6300.f),sum=0.f;
    float3 step=dir*(range*(1.f/8.f));
    float3 x=cam.eye.xyz+step*.5f;
    // At most 15/16 of the range. Even a horizontal ray of
    // 1300 m never samples the 1250 m cross-fade. Hoist the common
    // horizon lookup without moving a tap or dropping a shadow.
    if(clear||cam.render.z<0.f||cam.render.z>1.f){
        float slope=cam.sun.z/max(.01f,length(cam.sun.xy));
        float2 centre=cam.hillCentres.xy;
        if(range<1300.f){
            // Issue independent bilinear lookups in two groups. The near
            // grid covers all eight taps. Accumulate in the original order.
            float4 h0,h1,h2,h3;
            float3 along=x;
            #pragma clang loop unroll(full)
            for(int block=0;block<2;++block){
                float3 p0=along;along+=step;
                float3 p1=along;along+=step;
                float3 p2=along;along+=step;
                float3 p3=along;along+=step;
                h0=nearHills.sample(skyLayer,(p0.xy-centre)/3840.f+.5f,level(0.f));
                h1=nearHills.sample(skyLayer,(p1.xy-centre)/3840.f+.5f,level(0.f));
                h2=nearHills.sample(skyLayer,(p2.xy-centre)/3840.f+.5f,level(0.f));
                h3=nearHills.sample(skyLayer,(p3.xy-centre)/3840.f+.5f,level(0.f));
                float4 alt=float4(p0.z,p1.z,p2.z,p3.z);
                float4 horizon=float4(h0.x,h1.x,h2.x,h3.x);
                float4 shade=float4(h0.z,h1.z,h2.z,h3.z);
                float4 ground=float4(h0.w,h1.w,h2.w,h3.w);
                float4 open=mix(smoothstep(-.014f,.014f,slope-horizon),
                                smoothstep(-1.6f,1.6f,alt-shade),smoothstep(.5f,3.f,alt-ground));
                open=select(1.f-(1.f-open),float4(1.f),alt>=568.f);
                float4 w=open*exp(-max(0.f,alt)*.00076f-(float4(0,1,2,3)+float(block*4))*range*.000023f);
                sum+=w.x;sum+=w.y;sum+=w.z;sum+=w.w;
            }
        }else{
            // A normalised 6300 m ray never reaches the distant fade
            // at 8100 m. Preserve both grid samples through the join.
            float2 outer=cam.hillCentres.zw;
            for(int i=0;i<8;i++,x+=step){
                float open=1.f;
                if(x.z<1480.f){
                    float blend=smoothstep(1250.f,1780.f,length(x.xy-cam.eye.xy));
                    float a=0.f;
                    if(blend<1.f){
                        float4 h=nearHills.sample(skyLayer,(x.xy-centre)/3840.f+.5f,level(0.f));
                        a=hillSample(h,slope,x.z,true,0.f).x;
                    }
                    if(blend>0.f){
                        float4 h=farHills.sample(skyLayer,(x.xy-outer)/20480.f+.5f,level(0.f));
                        a=mix(a,hillSample(h,slope,x.z,true,0.f).x,blend);
                    }
                    open=1.f-(1.f-a);
                }
                sum+=open*exp(-max(0.f,x.z)*.00076f-float(i)*range*.000023f);
            }
        }
    }else for(int i=0;i<8;i++,x+=step){
        float beam=!clear&&cam.motion.z>0.f?beamAt(x,cam,castLight):1.f;
        if(beam<=0.f)continue;
        // The 555.35 m DEM ceiling plus the cached sun tolerance
        // (0.0008 over 8500 m), 3 m elevation blend and rounding.
        float open=x.z>=1480.f?1.f:hillLight(x,cam,nearHills,farHills,true).x;
        sum+=beam*open*exp(-max(0.f,x.z)*.00076f-float(i)*range*.000023f);
    }
    float angle=max(0.f,1.f-c);
    float forward=((.52f+.18f*humid)/(1.f+angle*16.f)+.97f/(1.f+angle*151.f))*smoothstep(edge,.951f,c);
    float amount=forward*(1.f-exp(-range*.00041f*cam.render.y))*(sum*.125f)*smoothstep(0.f,.055f,cam.sun.z);
    // Single scattering is additive in scene-linear light. The aerial
    // perspective and cloud receivers have already attenuated the scene.
    float3 solar=mix(float3(1.f,.52f,.205f),float3(1.f,.94f,.84f),smoothstep(.03f,.42f,cam.sun.z));
    return rgb+solar*amount;
}
inline float3 scatterRain(float3 rgb,float2 uv,float3 dir,float metres,constant Camera& cam,
                          texture2d<float> depthCloud,texture2d<float> castLight,
                          texture2d<float> nearHills,texture2d<float> farHills){
    if(cam.motion.z<8.f||metres<2.f)return rgb;
    float2 wet=depthCloud.sample(skyLayer,uv,level(0.f)).ba;
    if(wet.x<=0.f)return rgb;
    float depth=20000.f*wet.y*wet.y;
    float opacity=skylight::rainPath(wet.x,depth,metres);
    if(opacity<=0.f)return rgb;
    // Integrate the direct beam across a short segment of water. The near
    // edge of a shower can still be lit beneath an otherwise dark cloud.
    float3 p=cam.eye.xyz+dir*min(depth,metres);
    float3 span=dir*min(.38f*min(depth,metres),35.f+380.f*wet.x);
    float beam=.5f*beamAt(p,cam,castLight)+.25f*(beamAt(p-span,cam,castLight)+beamAt(p+span,cam,castLight));
    if(beam>0.f&&p.z<1480.f)beam*=hillLight(p,cam,nearHills,farHills,true).x;
    auto rain=skylight::rainLight(dot(dir,cam.sun.xyz),cam.sun.z,beam);
    return mix(rgb,float3(rain.r,rain.g,rain.b),opacity);
}
inline float aerialTransmission(float d,float z,float cosine,constant Camera& cam){
    // Zero is reserved for the weather preview. Fog and precipitation
    // are separate optical paths and remain visible in this mode.
    if(cam.render.y<=0.f)return 1.f;
    float air=skylight::visibility(d,cam.eye.z,z,cosine);
    // Gliding visibility includes cross-country sight lines. Retain
    // the heavier aerosol setting and the independent fog and rain volume.
    float opacity=mix(.43f,.68f,smoothstep(.74f,1.02f,cam.render.y));
    opacity=mix(opacity,1.31f,smoothstep(1.02f,1.36f,cam.render.y));
    float strength=cam.render.y*(opacity+.18f*(1.f-cam.render.x));
    float t=pow(max(air,.00001f),mix(1.f,strength,smoothstep(70.f,650.f,d)));
    // The visibility tables were fit to encoded colours. A linear mix
    // with the bright horizon needs less airlight at short distances.
    return t*(1.f+.60f*(1.f-t));
}
// Integral of a smoothstep. Two soft transitions give a bank bounded
// by altitude. Exact optical distance keeps shallow views free of steps.
inline float bankArea(float h,float width){
    float v=saturate(h/width);
    return width*v*v*v*(1.f-.5f*v)+max(0.f,h-width);
}
inline float bankSpan(float h,float low,float high,float width){
    return bankArea(h-low,width)-bankArea(h-high+width,width);
}
inline float bankMean(float z0,float z1,float lo,float hi,float w){
    if(min(z0,z1)>=hi||max(z0,z1)<=lo)return 0.f;
    float mid=.5f*(z0+z1);
    return abs(z0-z1)<.8f?smoothstep(lo,lo+w,mid)*(1.f-smoothstep(hi-w,hi,mid)):
        saturate((bankSpan(z1,lo,hi,w)-bankSpan(z0,lo,hi,w))/(z1-z0));
}
inline float3 fogVolume(float3 rgb,float3 dir,float path,constant Camera& cam){
    if(cam.breeze.extinction<=0.f||path<=.4f)return rgb;
    float lo=cam.breeze.bottom,hi=cam.breeze.top,w=cam.breeze.falloff;
    float z0=cam.eye.z,z1=z0+dir.z*path;
    float optical=0.f,shade=1.f,distance=0.f;
    if(w<60.f){
        // The shallow inversion and the deeper, suspended hill bank move
        // with the air mass. Integrate only the intersected interval.
        // Three smooth analytic spans keep low grazing rays continuous.
        float dev=min(1.65f*w,.37f*(hi-lo));
        float a=0.f,b=path;
        if(min(z0,z1)>=hi+dev||max(z0,z1)<=lo-.36f*dev)return rgb;
        if(abs(dir.z)>.000001f){
            float x=(lo-.36f*dev-z0)/dir.z,y=(hi+dev-z0)/dir.z;
            a=max(0.f,min(x,y));b=min(b,max(x,y));
        }
        if(b<=a)return rgb;
        // An immersed eye sees the nearest few optical depths. Sampling
        // the full 32 km behind them would pull remote banks into view
        // as horizontal bands on nearly level rays.
        float submerged=smoothstep(lo,lo+.83f*w,z0)*(1.f-smoothstep(hi-w,hi,z0));
        float reach=max(1800.f,10.f/cam.breeze.extinction);
        b=mix(b,min(b,a+reach),submerged);
        float3 axis=float3(cam.breeze.east,cam.breeze.north,0.f);
        float2 flow=cam.eye.xy-axis.xy*(cam.breeze.travel*(lo<0.f?.43f:.84f));
        float span=(b-a)/3.f,lighting=0.f,centre=0.f;
        for(int i=0;i<3;i++){
            float at=a+(float(i)+.5f)*span;
            float2 p=flow+dir.xy*at;
            float2 q=float2(.88f*p.x+.47f*p.y,.88f*p.y-.47f*p.x);
            float pool=elements::turfPatch(q.x*.00051f,q.y*.00069f);
            float folds=elements::turfPatch(p.x*.00241f,p.y*.00276f)-.5f;
            float fine=elements::turfPatch(q.x*.0075f,q.y*.0059f)-.5f;
            float soft=1.f-smoothstep(280.f,2550.f,span);
            float broad=1.f-smoothstep(1000.f,4900.f,span);
            float n=((pool-.5f)*1.43f+folds*(.39f+.42f*soft)+.36f*soft*fine)*broad;
            float h=dev*clamp(n,-1.f,1.f);
            float zl=z0+dir.z*(at-.5f*span),zh=zl+dir.z*span;
            float thick=bankMean(zl,zh,lo-.36f*h,hi+h,min(w,.46f*(hi-lo+1.36f*h)));
            float part=span*thick*(.17f+1.23f*smoothstep(-.52f,.40f,n));
            float weight=part/(1.f+optical*cam.breeze.extinction);
            distance+=weight*at;centre+=weight;
            lighting+=weight*(.93f+.14f*n+.068f*folds*broad+.038f*fine*soft);
            optical+=part;
        }
        if(optical<=.01f)return rgb;
        shade=lighting/centre;distance/=centre;
    }else optical=path*bankMean(z0,z1,lo,hi,w);
    float tau=optical*cam.breeze.extinction;
    float cosSun=dot(dir,cam.sun.xyz);
    float sun=saturate(cam.motion.w)*smoothstep(-.035f,.19f,cam.sun.z);
    float behind=saturate(.3f+.7f*cosSun);
    float3 white=skylight::daylight(cam.sun.z)*float3(.505f,.566f,.61f);
    white+=sun*float3(.48f,.424f,.327f)*(.28f+behind*behind);
    if(w<60.f){
        auto air=skylight::horizon(cosSun,cam.eye.z,cam.sun.z);
        float3 horizon=linearLight(float3(air.r,air.g,air.b))*1.28f;
        white=mix(white*shade,horizon,smoothstep(550.f,13400.f,distance));
    }
    return mix(white,rgb,exp(-tau));
}
// The pilot guide is a small, immutable ENU grid. Tint only visible
// surfaces. The depth buffer hides the wind overlay behind the ridge.
struct SlopeField {float4 frame;char rates[63*63];};
inline float4 slopeTint(float4 lit,float3 ray,constant Camera& cam,constant SlopeField& flow){
    if(flow.frame.w==0.f)return lit;
    float2 q=(cam.eye.xy+ray.xy-flow.frame.xy)*flow.frame.z;
    float r=length(q-31.f);
    if(r>30.9f)return lit;
    uint2 ix=uint2(q);
    uint i=ix.y*63u+ix.x;
    float2 t=fract(q);
    float k=mix(mix(float(flow.rates[i]),float(flow.rates[i+1]),t.x),
                mix(float(flow.rates[i+63]),float(flow.rates[i+64]),t.x),t.y)*.025f;
    float weight=(1.f-smoothstep(24.f,30.9f,r))*smoothstep(.16f,1.6f,abs(k));
    float3 dye=k<0.f?float3(.05f,.41f,1.05f):float3(1.18f,.46f,.019f);
    // Scale with the original scene radiance so that slopes retain detail.
    float grey=dot(lit.rgb,float3(.21f,.72f,.07f));
    lit.rgb=mix(lit.rgb,dye*(.38f+.95f*grey),weight*.60f);
    return lit;
}
vertex Vary canopySky(uint i [[vertex_id]],constant Camera& cam [[buffer(1)]]) {
    float2 p= i==0?float2(-1,-1):(i==1?float2(3,-1):float2(-1,3));
    Vary out;out.arrival=1.f;out.pilotN=0.f;
    out.clip=float4(p,0.f,1.f);
    out.ray=cam.forward.xyz+cam.right.xyz*(p.x*cam.right.w)+cam.up.xyz*(p.y*cam.up.w);
    out.c=float3(1);out.normal=float3(0);out.kind=0;
    return out;
}
inline float3 highSky(float3 rgb,float3 r,constant Camera& cam){
    auto mark=elements::track(cam.trafficSky,r.x,r.y,r.z,cam.forward.w);
    float clear=elements::skyOpening(rgb.r,rgb.g,rgb.b);
    return mix(rgb,float3(.99f,1.f,1.025f)*mark.light,clear*mark.opacity);
}
fragment float4 skyColour(Vary in [[stage_in]],texture2d<float> sky [[texture(1)]],texture2d<float> water [[texture(7)]],texture2d<float> depthCloud [[texture(8)]],texture2d<float> projection [[texture(31)]],constant Camera& cam [[buffer(1)]],
        texture2d<float> castLight [[texture(9)]],texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]]) {
    float3 dir=normalize(in.ray);
    bool day=cam.motion.z>0.f;
    if(day){
        float2 uv=onscreen(in.clip.xy,cam);
        float2 rg=depthCloud.sample(firstHit,uv,level(0.f)).rg;
        float front=255.f*(rg.x+rg.y*256.f);
        float3 base=airDay(dir,cam,uv,1.f,water,depthCloud,projection,true);
        float path=front>0.f?mix(32000.f,front,water.sample(skyLayer,uv,level(0.f)).a):32000.f;
        base=scatterPath(base,dir,path,cam,castLight,nearHills,farHills);
        // Rain is already attenuated by cloud transmission in the volume
        // pass. Clip the residual water against solid surfaces only.
        base=scatterRain(base,uv,dir,32000.f,cam,depthCloud,castLight,nearHills,farHills);
        return displayColour(fogVolume(base,dir,path,cam),1.f);
    }
    float3 r=normalize(dir-dir.z*cam.motion.xyz);
    float2 uv=float2(.5+atan2(r.x,r.y)*.159154943,.5-asin(clamp(r.z,-1.0f,1.0f))*.318309886);
    float3 c=highSky(sky.sample(skies,uv).rgb,dir,cam);
    float fade=saturate(dir.z*6);
    float3 base=linearLight(mix(haze,c,fade*(2-fade)))*1.28f;
    base+=solarDisc(dir,cam,elements::skyOpening(c.r,c.g,c.b));
    return displayColour(scatterPath(base,dir,6300.f,cam,castLight,nearHills,farHills),1);
}
// The empty day volume contains zero colour, opacity, rain and
// first-hit distance. Keep both the solar disc and the traffic overlay.
fragment float4 blueSky(Vary in [[stage_in]],constant Camera& cam [[buffer(1)]],
        texture2d<float> castLight [[texture(9)]],texture2d<float> nearHills [[texture(14)]],
        texture2d<float> farHills [[texture(16)]]){
    float3 dir=normalize(in.ray);
    float3 base=clearDay(dir,cam);
    auto mark=elements::track(cam.trafficSky,dir.x,dir.y,dir.z,cam.forward.w);
    float opacity=cam.sun.z>0.f?mark.opacity:0.f;
    float3 sky=base+solarDisc(dir,cam,min(1.f,cam.motion.w)*(1.f-opacity));
    if(opacity>0.f){
        float3 colour=linearLight(float3(.99f,1.f,1.025f)*mark.light);
        if(mark.trail)opacity*=elements::wakeTransmission(0.f);
        sky+=(colour-base)*opacity;
    }
    return displayColour(scatterPath<true>(sky,dir,32000.f,cam,castLight,nearHills,farHills),1.f);
}
// The volume hints are translucent and test against the existing
// landscape, glider and cockpit depth. They never write to that depth.
struct Puff {
    float x,y,z,r,red,green,blue,opacity,phase,stretch;
};
// Uniformly spaced survey nodes over the full regional DEM, the home
// district and the ridge crest. Positive Y is north in the height maps.
inline float hillHeight(float2 p,texture2d<float> region,texture2d<float> home,texture2d<float> crest){
    float h;
    if(all(p>=float2(10200,3300))&&all(p<=float2(12600,4800)))
        h=crest.sample(skyLayer,((p-float2(10200,3300))*.4f+.5f)/float2(961,601),level(0.f)).r;
    else if(all(p>=0.f)&&all(p<=float2(24000,9000)))
        h=home.sample(skyLayer,(p*.1f+.5f)/float2(2401,901),level(0.f)).r;
    else {
        constexpr sampler slopeRepeat(coord::normalized,address::repeat,filter::linear);
        return region.sample(slopeRepeat,(p*.1f+.5f)/4480.f,level(0.f)).r*1638.375f-100.f;
    }
    return h*655.35f-100.f;
}
inline float hillStep(float t){
    return t<80.f?5.f:t<160.f?10.f:t<320.f?20.f:t<640.f?40.f:80.f;
}
kernel void terrainSunSweep(uint2 id [[thread_position_in_grid]],
       constant float4* args [[buffer(0)]],texture2d<float> region [[texture(0)]],
       texture2d<float> home [[texture(1)]],texture2d<float> crest [[texture(2)]],
       texture2d<float,access::write> outLight [[texture(3)]]){
    float pitch=args[0].z;
    float2 p=args[0].xy+(float2(id)+.5f-.5f*float(outLight.get_width()))*pitch;
    float3 sun=args[1].xyz;
    float z=hillHeight(p,region,home,crest);
    float e=pitch<10.f?9.f:22.f;
    float dx=hillHeight(p-float2(e,0),region,home,crest)-hillHeight(p+float2(e,0),region,home,crest);
    float dy=hillHeight(p-float2(0,e),region,home,crest)-hillHeight(p+float2(0,e),region,home,crest);
    float incidence=dot(sun,normalize(float3(dx,dy,2.f*e)));
    float xy=max(.01f,length(sun.xy));
    float2 direction=sun.xy/xy;
    float slope=sun.z/xy;
    float horizon=-1.f,ceiling=z-50.f;
    // Resolve both the angular horizon and the shadow height. They
    // need not be on the same ridge. The survey maximum gives an upper
    // bound once even the lower edge of the sun clears the terrain.
    float limit=min(8500.f,(args[0].w-z)/max(.001f,slope-.015f));
    float tSky=5.f,tCast=5.f;
    // Keep 5 m steps close by. Capping the remote interval prevents
    // detached bright bands when the sun grazes a distant narrow scarp.
    for(float t=5.f;t<limit;t+=hillStep(t)){
        float top=hillHeight(p+t*direction,region,home,crest)-.22f;
        float tangent=(top-z)/t, height=top-slope*t;
        if(tangent>horizon){horizon=tangent;tSky=t;}
        if(height>ceiling){ceiling=height;tCast=t;}
    }
    // Revisit each distinct peak at successively finer spacing.
    for(int which=0;which<2;++which){
        float t=which?tCast:tSky;
        if(which&&tCast==tSky)continue;
        for(float step=.5f*hillStep(t);step>=5.f;step*=.5f){
            float centre=t;
            for(int side=-1;side<=1;side+=2){
                float range=centre+step*side;
                if(range>=8500.f)continue;
                float top=hillHeight(p+range*direction,region,home,crest)-.22f;
                float tangent=(top-z)/range, height=top-slope*range;
                if(which?height>ceiling:tangent>horizon)t=range;
                horizon=max(horizon,tangent);
                ceiling=max(ceiling,height);
            }
        }
    }
    outLight.write(float4(horizon,incidence,ceiling,z),id);
}

struct Wisp {
    float4 clip [[position]];
    float2 uv;
    float4 colour [[flat]];
    float phase [[flat]];
    float distanceM [[flat]];
};
vertex Wisp driftVertex(uint i [[vertex_id]],uint id [[instance_id]],
                        constant Puff* items [[buffer(0)]],constant Camera& cam [[buffer(1)]]){
    Puff p=items[id];
    float2 uv=float2((i&1u)?1.f:-1.f,(i&2u)?1.f:-1.f);
    Wisp o;
    o.clip=float4((p.x+uv.x*p.r)/cam.right.w,(p.y+uv.y*p.r*p.stretch)/cam.up.w,.045f,p.z);
    o.uv=uv;o.phase=p.phase;
    o.colour=float4(p.red,p.green,p.blue,p.opacity);
    o.distanceM=length(float3(p.x,p.y,p.z));
    return o;
}
fragment float4 driftColour(Wisp in [[stage_in]],constant Camera& cam [[buffer(1)]],
                            texture2d<float> water [[texture(7)]],texture2d<float> depthCloud [[texture(8)]]){
    float a=in.colour.a*elements::billow(in.uv.x,in.uv.y,in.phase);
    if(cam.motion.z>0.f && cam.eye.z>500.f){
        float2 uv=onscreen(in.clip.xy,cam);
        float2 rg=depthCloud.sample(firstHit,uv,level(0.f)).rg;
        float front=(rg.x+rg.y*256.f)*255.f;
        if(front>0.f&&front<in.distanceM)a*=1.f-water.sample(skyLayer,uv,level(0.f)).a;
    }
    return displayColour(linearLight(in.colour.rgb),a);
}
// Cockpit skin and denim keep the dial sheet UV in xy. A 24-bit RGB
// normal in z is unpacked BEFORE interpolation, even in the reflected view.
inline float3 pilotNormal(float code){
    uint q=uint(code);
    return float3(q&255u,(q>>8)&255u,(q>>16)&255u)*(2.f/255.f)-1.f;
}
// SurfaceWear.hpp packs a rigid local position and the world normal in
// the normal slot. Keep glazing, lenses and crew on their original paths.
// Dynamic solids have no tile fade, so arrival can carry a constant code.
inline void launchVary(thread Vary& out,float3 words){
    uint xy=uint(words.x);
    float code=floor((words.y+2.f)*.125f);
    out.pilotN=float3((float2(xy&4095u,xy>>12)-2048.f)*.0025f,words.y-8.f*code);
    out.arrival=code+1.f;
    out.normal=pilotNormal(words.z);
}
// The hand's atlas coordinates stay in its undeformed millimetre frame.
// Decode the integer channels at vertices so folds move with the skin.
inline void skinVary(thread Vary& out,float2 words){
    uint x=uint(words.x),y=uint(words.y);
    float z=float(y&255u)/3.f-48.f;
    float2 bind=float2(float(x&4095u)/24.f-64.f,float(x>>12)/11.f-192.f);
    float palm=smoothstep(3.f,14.f,-z)*(1.f-smoothstep(93.f,108.f,bind.y))*
               (1.f-smoothstep(24.f,39.f,bind.x))*smoothstep(4.f,16.f,bind.y);
    // Continue the pore chart around the radial side of the thumb.
    // Projecting this near-vertical strip in XY turned pores into streaks.
    float outer=smoothstep(-6.f,8.f,bind.y)*smoothstep(12.f,29.f,bind.x)*(1.f-smoothstep(60.f,82.f,bind.y));
    float2 mm=bind+float2(.24f,.14f)*z;
    // Unroll around the first metacarpal in the open hand. The angle
    // is bounded on the palm side, away from the visible thumb ridge.
    float2 radial=float2(bind.x,z)-float2(10.f+.40f*bind.y,-8.5f-.16f*bind.y);
    float angle=atan2(radial.y,max(5.f,radial.x));
    mm.x=mix(mm.x,35.f+.28f*bind.y+angle*19.f+min(radial.x-5.f,0.f),outer);
    mm.y+=outer*(1.5f+.06f*min(bind.y,45.f));
    out.normal=float3(mm,float((y>>8)&127u)/127.f-palm);
    // Scenery coverage is unused in the cockpit and cabin passes.
    float compressed=float(y>>22)/3.f;
    out.arrival=(float((y>>15)&127u)/127.f)*(.68f+.87f*compressed)+.19f*compressed;
    // The pad swells smoothly. Concentrate fine skin folds at joints.
    float pad=smoothstep(5.f,15.f,bind.y)*(1.f-smoothstep(31.f,46.f,bind.y));
    out.arrival*=1.f-.80f*pad*smoothstep(3.f,23.f,bind.x);
}
inline float3 pilotMaterial(float3 local,float kind,float2 uv,float nail,float fold,float3 n,float3 ray,
                            float3 sun,float direct,float visible,texture2d<float> detailMap){
    const bool cloth=kind==3.25f,digit=kind==3.125f;
    float3 eye=-normalize(ray);
    float face=saturate(dot(eye,n));
    float rim=(1.f-face)*(1.f-face);
    float ndl=dot(n,sun),day=smoothstep(.0f,.11f,sun.z);
    float key=visible*direct*day;
    float3 h=eye+sun;
    h*=rsqrt(max(dot(h,h),1.e-6f));
    float spec=saturate(dot(n,h));
    // UVs in approximate millimetres. Both detail layers follow the limbs
    // rather than the camera. Hardware mipmaps suppress subpixel sparkle.
    float2 swatch=uv*float2(1024,-1024)+float2(-562,473);
    float2 mm=cloth?uv*float2(1050,1030):
              digit?uv:swatch*float2(4.48f,3.51f);
    float3 grain=detailMap.sample(terrainSampler,mm*.0045f).rgb-.5f;
    float3 dye=detailMap.sample(terrainSampler,mm*.00057f).rgb-.5f;
    // The two skin UV charts meet at the cut. Let their independent
    // pore fields fade into the shared vertex tint at the wrist.
    if(!cloth){
        float u=digit?smoothstep(-181.f,-167.f,mm.y):smoothstep(2.f,2.95f,swatch.x);
        grain*=u;dye*=u;
        fold*=u;
    }
    auto fill=skylight::inside(.15f+.11f*saturate(n.z),sun.z);
    float3 sky=linearLight(float3(fill.r,fill.g,fill.b)*(.87f+.19f*n.z));
    float3 beam=linearLight(mix(float3(1.12f,.82f,.53f),float3(1.06f,1.01f,.94f),smoothstep(.01f,.56f,sun.z)));
    if(cloth){
        // Blue warp, pale weft and a grazing fibre sheen. The seam and
        // transverse compression folds are also present in the silhouette.
        float yarn=dot(mm,float2(2.48f,4.96f))+.74f*dye.g;
        float twill=sin(yarn)*(1.f-smoothstep(1.1f,3.4f,fwidth(yarn)));
        local*=1.f+.235f*grain.r+.137f*dye.b+.103f*twill;
        float exposed=saturate(dot(local,float3(.85f,1.32f,1.25f)));
        float sheen=rim*(.42f+.58f*saturate(n.z))*(.093f+.045f*grain.g);
        return linearLight(local)*(sky+beam*(.96f*key*saturate(ndl)))+
               float3(.50f,.65f,1.f)*exposed*sheen*(sky+key*.44f)*.4f;
    }
    if(digit){
        float palm=max(-nail,0.f);
        nail=max(nail,0.f);
        if(palm>.001f){
            // Thenar arc and the two transverse palmar flexion creases.
            // Use the undeformed frame, so they also survive a partly
            // closed hand, with a lighter ridge beside each narrow fold.
            float x=mm.x+4.f,y=mm.y+2.4f;
            float z=.18f*sin(.48f*x+.32f*y)+.76f*grain.g+.42f*dye.b;
            float3 d=float3(x+4.3f-.021f*(y-31.f)*(y-31.f),
                            y-57.f-.41f*x+.0046f*x*x,
                            y-75.8f-.126f*x-.0056f*x*x)+z;
            float3 mask=float3(1.f-smoothstep(61.f,72.f,y),smoothstep(-36.f,-15.f,x),
                               1.f-smoothstep(1.f,22.f,x));
            float3 w=.69f+.42f*min(fwidth(d),3.f);
            float3 q=d/w,r=(d-.97f)/w;
            float strength=.8f+.16f*sin(.21f*x+.17f*y)+.24f*grain.r;
            float ridges=strength*dot(mask,(.106f*exp(-q*q*1.75f)-.042f*exp(-r*r))/w);
            local*=1.f+palm*(.07f-ridges+.065f*dye.g);
            local+=float3(.008f,.013f,.014f)*palm;
        }
        // Two broken, curved ridges at the joint. Filter the fine pair
        // over the pixel footprint to keep folds stable as the hand turns.
        float t=mm.y+.51f*sin(.46f*mm.x+.16f*mm.y)+.28f*sin(.22f*mm.y+mm.x*.73f)+.55f*dye.r;
        float a=t*3.14f+4.2f*grain.r+1.43f*sin(mm.y*.29f+mm.x*.21f);
        float b=t*6.89f-.46f*mm.x+1.7f;
        float ridge=pow(.5f+.5f*sin(a),3.f)*(1.f-smoothstep(1.55f,4.2f,fwidth(a)));
        ridge+=.56f*pow(.5f+.5f*sin(b),3.f)*(1.f-smoothstep(1.15f,3.7f,fwidth(b)));
        float broken=.73f+.27f*sin(.79f*mm.x+.63f*mm.y+4.f*grain.g);
        float crease=min(.90f,fold)*broken*(1.f-nail);
        local*=1.f-crease*(.062f+.237f*ridge);
        local+=float3(.024f,.019f,.016f)*crease*max(0.f,cos(a))*(1.f-smoothstep(1.f,3.f,fwidth(a)));
        local*=1.f-.27f*nail*(1.f-nail);
    }else nail=0.f;
    // The small changes in hue belong to the skin. Keep the glossy
    // dielectric return separate so it tracks head movement and lighting.
    float pore=grain.r*(.154f-.125f*nail)+dye.g*.069f;
    local*=float3(1.f+pore+.033f*dye.r,1.f+pore-.04f*dye.r,1.f+pore-.044f*dye.r);
    float grazing=1.f-saturate(ndl);
    float3 scatter=float3(.15f,.054f,.029f)*grazing*grazing;
    float3 body=linearLight(local)*(sky*float3(1.06f,.89f,.79f)+beam*key*(.93f*saturate(ndl)+scatter));
    float shine=.072f*pow(spec,24.f)+nail*.24f*pow(spec,76.f);
    float3 gloss=beam*shine*key*(1.f+.52f*grain.g)+sky*(.022f+.080f*nail)*saturate(n.z)*saturate(n.z);
    return body+gloss+sky*rim*(.015f+.031f*nail);
}

vertex Vary landscape(uint i [[vertex_id]],device const Vertex* all [[buffer(0)]],constant Camera& cam [[buffer(1)]]) {
    Vertex v=all[i];
    float3 ray=(v.kind>=2||elements::localActor(v.kind))?float3(v.p):float3(v.p)-cam.eye.xyz;
    // Subtract the small part after the large coordinates have cancelled.
    // The aircraft and pilot were built relative to the exact eye.
    if(v.kind<2.f)ray-=cam.residual.xyz;
    float visibility=elements::actorCoverage(v.kind);
    v.kind=elements::actorMaterial(v.kind);
    float z=dot(ray,cam.forward.xyz);
    Vary out;out.arrival=visibility;out.pilotN=0.f;
    out.clip=float4(dot(ray,cam.right.xyz)/cam.right.w,dot(ray,cam.up.xyz)/cam.up.w,.045f,z);
    out.ray=ray;out.c=v.c;out.normal=v.n;out.kind=v.kind;
    out.pilotN=(v.kind>=3.0625f&&v.kind<=3.25f)?pilotNormal(v.n.z):float3(0.f);
    if(v.kind==3.125f)skinVary(out,v.n.xy);
    if(v.kind==2.0625f){out.arrival=v.c.z<0.f?1.f:0.f;out.c.z=abs(v.c.z);}
    if(v.kind>=1.03515625f&&v.kind<=1.05859375f&&v.n.y>2.f)launchVary(out,v.n);
    if(v.kind>=1.0703125f&&v.kind<=1.078125f){
        // CrewModels stores two atlas coordinates and 24 bits of cloth
        // dye and crevice shading. Unpack before interpolation at seams.
        uint tint=uint(v.c.z*16777216.f);
        out.pilotN=float3(tint&255u,(tint>>8)&255u,tint>>16)*(1.f/64.f);
    }
    return out;
}
vertex Vary staticScene(uint i [[vertex_id]],device const StaticVertex* vertices [[buffer(0)]],constant Camera& cam [[buffer(1)]],
                         constant float& facadeInv2 [[buffer(4)]]) {
    StaticVertex v=vertices[i];
    float3 ray=float3(v.position)-cam.eye.xyz;
    ray-=cam.residual.xyz;
    float3 still=ray;
    int band=int(v.rgba.w)>>4;
    v.rgba.w=v.rgba.w&15u;
    float shift=0.f;
    float collapse=0.f;
    if(v.rgba.w==0&&band==0&&(v.packedNormal>>16)!=0u){
        // Every moving vertex is interior. Perimeters and protected routes
        // have no code. Use one weight throughout each 150 m patch.
        float2 centre=floor(float2(v.position.x,v.position.y)/150.f)*150.f+75.f;
        float3 delta=float3(centre-cam.eye.xy,max(0.f,cam.eye.z-300.f));
        float reach=length(delta)*min(cam.right.w,1.f);
        collapse=smoothstep(245.f,378.f,reach);
        float2 offset=float2(uint(v.rgba.x)&15u,uint(v.rgba.x)>>4)-8.f;
        float dz=(float(v.packedNormal>>16)-32768.f)*(1.f/512.f);
        ray+=collapse*float3(offset*2.5f,dz);
        v.packedNormal&=65535u;
    }
    if(band==15){
        shift=elements::promotion(dot(ray.xy,ray.xy));
        ray.z+=shift*elements::riseToFar(v.packedNormal);
    }
    if(v.rgba.w==8){
        uint q=v.packedNormal;
        float3 t=float3(q&255u,(q>>8)&255u,(q>>16)&255u)*(2.f/255.f)-1.f;
        float3 axis=cross(t,ray);
        float pixel=cam.forward.w*max(.045f,dot(ray,cam.forward.xyz));
        float radius=float(v.uv.y)*(1.f/65535.f);
        ray+=axis*((v.uv.x>0?1.f:-1.f)*(radius+.5f*pixel)/max(.00001f,length(axis)));
    }
    float tint=1.f;
    if(v.rgba.w==5){
        auto bend=elements::bend(cam.breeze,v.position.x,v.position.y,
            .125f*float(v.packedNormal>>24),dot(ray,ray));
        ray.xy+=float2(bend.x,bend.y);
        tint=bend.shade;
    }
    float z=dot(ray,cam.forward.xyz);
    Vary out;out.arrival=1.f;out.pilotN=0.f;
    out.clip=float4(dot(ray,cam.right.xyz)/cam.right.w,dot(ray,cam.up.xyz)/cam.up.w,.045f,z);
    out.ray=ray;
    out.c=float3(v.rgba.xyz)*(tint/127.5f);
    // Extend the existing window and roof meshes only. Trees, terrain
    // and street markings have their own independent ranges.
    bool facade=(band==2||band==8)&&(v.rgba.w==6||v.rgba.w==4);
    out.arrival=elements::arrival(band,dot(ray,ray)*(facade?facadeInv2:1.f),cam.render.x);
    out.normal=float3(float2(v.uv)*(1.f/65535.f),0.f);
    out.kind=float(v.rgba.w)*.25f;
    // The surface shader now uses survey gradients. Remove the legacy
    // fixed-sun tint only, preserving the original cloud and tree variation.
    if(v.rgba.w==0){
        float2 xy=out.normal.xy*2.f-1.f;
        float nz=band==15?sqrt(saturate(1.f-dot(xy,xy))):float(v.packedNormal)*(1.f/65535.f);
        float3 fixedSun=float3(.7874f,-.4843f,.3817f);
        float light=out.c.g-.65f*dot(float3(xy,nz-1.f),fixedSun);
        if(shift>0.f){
            float k=elements::farLight(v.packedNormal,0.f,0.f,0.f,false);
            k-=elements::farLight(v.packedNormal,fixedSun.x,fixedSun.y,fixedSun.z,true)-1.07f;
            light=mix(light,k,shift);
        }
        if(collapse>0.f)light=mix(light,float(v.rgba.z)/127.5f,collapse);
        if(cam.motion.z>0.f)light=1.07f;
        out.c=float3(light*1.055f,light,light*.917f+.045f);
    }
    if(v.rgba.w==5){
        uint q=v.packedNormal;
        float3 n=float3(q&255u,(q>>8)&255u,(q>>16)&255u)*(2.f/255.f)-1.f;
        float projection=dot(still,n);
        uint layer=(uint(v.uv.x)>>13)&3u;
        if(layer==3u&&band==3)out.arrival*=elements::arrival(7,dot(still,still),cam.render.x);
        out.normal.z=out.arrival*elements::crownView(projection,dot(still,still),layer==2u,layer==3u);
        out.arrival=1.f;
    }else if(v.rgba.w==9){
        // Unpack the same fleet material used on the moving vehicle.
        out.kind=float(v.packedNormal>>16)*(1.f/256.f);
        out.normal=float3(float2(v.uv),float(v.packedNormal&65535u))*(2.f/65535.f)-1.f;
    }else if(v.rgba.w==8){
        out.kind=elements::lineTag();
    }else if(v.rgba.w>=6){
        uint q=v.packedNormal;
        out.normal=float3((float2(v.uv)-32768.f)*(1.f/256.f),float(q));
        if(v.rgba.w==6&&q>=4096u){
            auto k=skylight::masonryLight(q,cam.sun.x,cam.sun.y,cam.sun.z);
            out.c*=float3(k.r,k.g,k.b);
            // Keep the varying inside this tile even at the highest vertex.
            out.normal.z=float(q&15u)+float((q>>4)&255u)*(1.f/512.f);
        }
    }
    return out;
}
// A repeated 4.69 m square is particularly conspicuous looking straight
// down from the circuit. Phase three overlapping patches independently.
// Each support is smaller than a source period. Offsets are tied to a
// continuous triangular lattice in map space, never to camera or page.
// Use the original gradients across cell boundaries and preserve variance.
inline float2 clubTap(texture2d<float> tex,int2 cell,float2 q,float2 gx,float2 gy){
    uint k=uint(cell.x)*0x9e3779b9u ^ uint(cell.y)*0xafd35149u;
    k^=k>>16;k*=0x7feb352du;k^=k>>15;k*=0x846ca68bu;k^=k>>16;
    float2 shift=float2(k&65535u,k>>16)*(1.f/65536.f);
    return tex.sample(tiles,q+shift,gradient2d(gx,gy)).rg-.5f;
}
inline float2 clubGrain(texture2d<float> tex,float2 q,float2 gx,float2 gy){
    float2 grid=1.94f*float2(q.x-.57735027f*q.y,1.15470054f*q.y);
    int2 base=int2(floor(grid));
    float2 f=fract(grid);
    bool flipped=f.x+f.y>1.f;
    float3 b=flipped?float3(f.x+f.y-1.f,1.f-f.y,1.f-f.x):float3(1.f-f.x-f.y,f);
    b=b*b*(3.f-2.f*b);
    b*=rsqrt(max(1.e-6f,dot(b,b)));
    float2 uv=fract(q);
    return b.x*clubTap(tex,base+int2(flipped?1:0),uv,gx,gy)
          +b.y*clubTap(tex,base+int2(1,0),uv,gx,gy)
          +b.z*clubTap(tex,base+int2(0,1),uv,gx,gy);
}

// A grazed, mown airfield has scattered plantain and daisy heads. The
// spacing is in metres. Hash a single jittered flower within a generous
// guard band and preserve its integrated area as the footprint grows.
inline float fieldFlowers(float2 p,float foot,float growth){
    if(foot>.085f||growth<.08f)return 0.f;
    float2 q=float2(.966f*p.x-.258f*p.y,.258f*p.x+.966f*p.y)*4.71f;
    int2 ij=int2(floor(q));
    float k=elements::turfKey(ij.x,ij.y);
    if(k>.59f*growth)return 0.f;
    float2 centre=.195f+.61f*float2(elements::turfKey(ij.y+891,ij.x),
                                    elements::turfKey(ij.x-22,ij.y+950));
    float2 v=(fract(q)-centre)*.212314f;
    float size=.009f+.014f*elements::turfKey(ij.x+317,ij.y);
    float aa=clamp(foot*.66f,.0028f,.044f);
    float distance=length(v);
    float disc=1.f-smoothstep(max(0.f,size-aa),size+aa,distance);
    return disc*(size*size/(size*size+.43f*aa*aa))*(1.f-smoothstep(.037f,.085f,foot));
}
inline float3 airfieldSward(float3 rgb,float2 site,float foot,float green,float grain,
                            float spring,float dormant,float damp,bool relief){
    if(green<.012f||foot>3.9f)return rgb;
    float s=dot(site,float2(.99567133f,.09294413f));
    float r=dot(site,float2(.09294413f,-.99567133f));
    float u=min(s,1710.7051f-s);
    float edge=abs(r)-22.9f;
    float fade=green*(1.f-smoothstep(1.4f,3.9f,foot))*smoothstep(-42.f,9.f,u)
                *(1.f-smoothstep(92.f,156.f,edge))*smoothstep(-.33f,.24f,edge);
    if(fade<.002f)return rgb;
    float tuft=elements::turfPatch(.154f*s-.061f*r,.298f*r+.029f*s);
    float drift=elements::turfPatch(.0361f*s,.059f*r);
    float vigour=elements::turfPatch(.0127f*s-.032f*r,.0305f*r+.0119f*s);
    // Weathered parallel tow paths, a second, curving pair where the
    // retrieve vehicle turns onto the strip and a feathered mower return.
    float activeSide=s<855.f?-r:r;
    float busy=smoothstep(68.f,168.f,u)*(1.f-smoothstep(364.f,629.f,u));
    float track=edge-3.32f-.76f*sin(.021f*s)-.45f*drift;
    float turn=activeSide-36.85f+clamp(313.f-u,0.f,86.f)*.0091f*max(0.f,313.f-u);
    float blend=smoothstep(200.f,299.f,u)*(1.f-smoothstep(375.f,465.f,u));
    float mark=min(abs(abs(track)-.772f),abs(abs(turn)-.769f)+2.f*(1.f-blend));
    float width=.114f+foot*.55f;
    float tyre=(1.f-smoothstep(.07f,width+.14f,mark))*(.62f+.52f*tuft)*min(1.f,.219f/width);
    float bed=(1.f-smoothstep(.32f,1.48f,min(abs(track),abs(turn)+3.f*(1.f-blend))));
    float use=busy*(.76f*tyre+.21f*bed)*(.36f+.64f*drift);
    float cut=sin(1.029f*r+.064f*sin(.013f*s)+1.75f*vigour+.61f*drift);
    float nap=(.022f*cut+.021f*(drift-.5f))*(1.f-dormant*.57f);
    float flowers=fieldFlowers(site,foot,smoothstep(.24f,.83f,tuft+.23f*grain)*
                               (.22f+.78f*spring)*(1.f-dormant)*(1.f-use));
    float3 colour=rgb*(1.f+nap)+float3(.037f,.029f,.008f)*(vigour-.5f);
    colour=mix(colour,float3(.431f,.36f,.225f)+grain*.157f-.086f*damp,.59f*use);
    // Low broad sweeps of mower, dry windrows and narrow tyre paths at
    // the northern landing strip. Ecotones interrupt the mower pattern.
    if(relief&&foot<1.85f){
        float near=.72f*(1.f-smoothstep(.31f,1.85f,foot));
        float crossed=elements::turfPatch(.056f*s+.13f*r,.222f*r-.034f*s);
        float cuttings=elements::turfPatch(.28f*s+.315f*r,.887f*r-.063f*s);
        float bedding=sin(.86f*r+.13f*sin(s*.027f)+.52f*crossed);
        float blade=1.f-smoothstep(.12f,.53f,foot);
        float dry=smoothstep(.36f,.85f,.48f*vigour+.21f*drift+.31f*crossed-.06f*tuft+.12f*grain);
        float swathe=sin(.795f*s+.153f*r+4.1f*drift);
        float mulch=.027f*bedding+.032f*(swathe*crossed)+.16f*(cuttings-.5f)*blade;
        float pass=r+95.3f-1.55f*sin(s*.026f)-.22f*tuft;
        float polish=1.f-smoothstep(.045f,.192f+foot,abs(pass));
        float late=1.f-spring*.47f;
        colour=colour*(1.f+mulch*near-.076f*late*near*(1.f-dry));
        colour+=near*late*(dry+.25f*polish)*(float3(.113f,.045f,.012f)+cuttings*float3(.014f,.023f,.041f));
        if(blade>.005f){
            float crumb=elements::turfPatch(3.2f*s+2.34f*r,7.35f*r-.68f*s);
            float fleck=smoothstep(.58f,.98f,crumb*.43f+.34f*cuttings+.54f*tuft+grain*.58f);
            colour+=blade*near*(float3(.112f,.088f,.041f)*(crumb-.516f)+float3(.083f,.061f,.027f)*fleck);
        }
    }
    float straw=(1.f-smoothstep(.23f,1.13f,edge+.32f*tuft+.25f*grain));
    colour=mix(colour,float3(.37f,.352f,.227f)+grain*.145f,.52f*straw);
    colour=mix(colour,float3(.837f,.808f,.623f),.68f*flowers);
    return mix(rgb,colour,fade);
}

// Only on the close, dry aerodrome surface. At a low grazing angle a
// square metre of stones can collapse to a sliver. Integrate narrow
// marks across the strip separately from variation along the roller.
// Keep the sky lobe on the paving and leave chalk lines diffuse.
inline float3 stripLight(float3 rgb,float2 local,float2 vx,float2 vy,float fw,float fh,
                         float mask,float marks,float scuff,float grain,float track,float patch,
                         float3 ray,float3 sun,float direct,float wet,texture2d<float> detail){
    float r=local.x,s=local.y;
    float grazing=1.f-smoothstep(.012f,.805f,abs(ray.z));
    float2 aim=ray.xy*rsqrt(max(.0001f,dot(ray.xy,ray.xy)));
    float2 az=sun.xy*rsqrt(max(.0001f,dot(sun.xy,sun.xy)));
    float forward=saturate(.5f+.5f*dot(az,aim));
    float sunward=forward*forward*forward*direct*smoothstep(.032f,.21f,sun.z);
    float lane=floor((r+.12f)*.26219f+.5f);
    float seed=elements::turfKey(int(lane),-9);
    float roll=(elements::turfPatch(.307f*r+.0019f*s,.033f*s+.92f*seed)-.5f);
    float age=elements::turfPatch(.0401f*s-.039f*r,.255f*r+.028f*s);
    float scale=1.f-smoothstep(.19f,1.27f,fw);
    // Warm patches in the aggregate, cool-grey streaks of tar, and
    // several overlapping runs of a roller across each paver width.
    float ochre=scale*(roll*.024f+.042f*(age-.46f)+.006f*(seed-.5f));
    float changes=ochre+scale*(.0165f*(patch-.5f)-.049f*scuff);
    float grit=0.f;
    if(fw<.34f&&fh<1.19f){
        float2 stretch=float2(.843f,.233f);
        float2 gritField=clubGrain(detail,local*stretch,vx*stretch,vy*stretch);
        float fine=1.f-smoothstep(.04f,.31f,fw);
        float line=r+.032f*roll+.012f*track+.12f;
        // Thin repair edges next to one course in three. They vanish
        // into the grit when their angular width falls below a pixel.
        float shift=(lane+.23f+.21f*seed)*3.814f;
        float repair=elements::stripPaint(line-shift,.018f,fw+.009f);
        changes+=fine*(.094f*gritField.x+.032f*gritField.y-.057f*repair*smoothstep(.4f,.78f,seed+roll));
        grit=(gritField.x+gritField.y)*fine;
    }
    float polish=saturate(.62f-.37f*roll+.24f*age+.62f*scuff+track*.47f);
    float bloom=grazing*(.057f+.087f*sunward+.069f*wet)*
                (.67f+.56f*polish+.18f*grain+.68f*grit);
    float3 sky=mix(float3(.61f,.661f,.728f),float3(.857f,.819f,.742f),sunward);
    float3 base=rgb+changes+ochre*float3(.27f,-.066f,-.514f);
    float3 surface=mix(base,sky,bloom);
    return mix(rgb,surface,mask*(1.f-.84f*marks));
}


// Lasham's strip in local metric coordinates. Paver joints, weathered
// edges and black tyre deposits stay fixed to the surface when pitching
// up on tow. Filter paint in the direction normal to each line.
inline float3 lashamStrip(float3 rgb,float2 p,float2 dx,float2 dy,float footprint,
                         float grain,float noise,float wet,texture2d<float> detail,
                         float3 ray,float3 sun,float direct,bool relief){
    const float2 axis=float2(.99567133f,.09294413f),crossway=float2(.09294413f,-.99567133f);
    float2 rel=p-float2(-35073.9f,35501.5f);
    float s=dot(rel,axis),r=dot(rel,crossway),u=min(s,1710.7051f-s);
    float a=abs(r);
    if(u< -1.f||a>25.2f)return rgb;
    float fw=abs(dot(dx,crossway))+abs(dot(dy,crossway))+.006f;
    float fh=abs(dot(dx,axis))+abs(dot(dy,axis))+.006f;
    float mask=smoothstep(-.63f,.09f,u)*(1.f-smoothstep(22.48f,23.25f,a));
    float marks=elements::runwayWhite(p.x,p.y,fh,fw);
    float scuff=0.f,loss=0.f;
    if(footprint<6.f&&a<23.5f){
        float close=1.f-smoothstep(.45f,6.f,footprint);
        float2 local=float2(r,s);
        float2 vx=float2(dot(dx,crossway),dot(dx,axis)),vy=float2(dot(dy,crossway),dot(dy,axis));
        float2 texel=float2(.228f,.014f);
        float track=clubGrain(detail,local*texel,vx*texel,vy*texel).x;
        float wander=.035f*sin(.31f*s)+.07f*track;
        float joint=r+.12f+wander;
        joint-=floor(joint/3.814f+.5f)*3.814f;
        float seam=elements::stripPaint(joint,.033f,fw+.012f);
        float patch=elements::turfPatch(.79f*r,.081f*s);
        float tar=track*(.043f+.023f*patch)-seam*(.041f+.046f*patch);
        tar+=.019f*elements::stripPaint(joint+.121f,.048f,fw+.03f);
        float batch=floor(s/31.83f);
        float splice=31.83f*(batch+.18f+.61f*elements::turfKey(int(batch),3));
        tar-=.031f*elements::stripPaint(s-splice+track*.17f,.047f,fh+.017f);
        // Discontinuous rubber on touchdown, with lighter, narrow
        // traces from launch along each edge. No lines down the grass.
        float tread=smoothstep(79.f,185.f,u)*(1.f-smoothstep(329.f,554.f,u));
        float wheel=abs(a-1.44f+track*.27f);
        float path=max(1.f-smoothstep(.13f,1.51f,wheel),.25f*(1.f-smoothstep(.4f,3.11f,wheel)));
        float haul=1.f-smoothstep(.08f,1.09f,min(abs(a-15.95f),abs(a-19.65f)));
        float load=tread*(.92f*path+.34f*haul);
        scuff=load*(.068f+.23f*max(0.f,-track)+.064f*patch);
        tar-=scuff*.32f;
        if(footprint<.7f){
            float near=1.f-smoothstep(.09f,.7f,footprint);
            float2 t=float2(.78f,.94f);
            float2 bits=clubGrain(detail,rel*t,dx*t,dy*t);
            float grit=clubGrain(detail,rel*3.351f,dx*3.351f,dy*3.351f).x;
            float crack=s-5.16f*r+2.3f*track+.33f*bits.x;
            float slot=floor(crack/29.6f);
            float pitch=29.6f*(slot+.18f+.66f*elements::turfKey(int(slot),5));
            float hair=elements::stripPaint(crack-pitch,.04f,fh+5.16f*fw+.02f);
            tar+=near*(.075f*bits.x+.176f*grit-.096f*hair*smoothstep(.23f,.67f,patch));
            loss=near*(smoothstep(.25f,.41f,abs(grit+.6f*bits.x))*.56f+.23f*hair);
        }
        // A narrow strip of grass and gravel across the asphalt lip.
        float verge=smoothstep(22.51f,22.97f,a+.13f*track+.28f*grain);
        rgb=mix(rgb,float3(.38f,.378f,.259f)+grain*.138f,close*.45f*verge*mask);
        rgb+=close*mask*tar;
        loss+=.12f*patch*close;
        if(relief)rgb=stripLight(rgb,local,vx,vy,fw,fh,mask*close,marks,scuff,grain,track,patch,ray,sun,direct,wet,detail);
    }
    rgb*=1.f-.105f*mask*wet;
    float3 paint=float3(.818f,.806f,.762f)+.144f*grain+.036f*(noise-.5f);
    return mix(rgb,paint,saturate(marks*(.896f-loss-scuff)));
}
inline bool onSurvey(float2 p){
    float2 uv=(p-gbSW)/12000.f;
    if(any(uv<0.f)||uv.x>=54.f||uv.y>=85.f)return false;
    uint2 cell=uint2(uv);
    return (detailedRows[cell.y][cell.x>>5u]&(1u<<(cell.x&31u)))!=0u;
}
inline float2 atlasUV(float2 p){
    float2 q=clamp((p+float2(42000.f,-24000.f))*float2(.1f,-.1f),float2(.5f),float2(10799.5f,3999.5f));
    if(p.y>=24000.f&&p.x< -13200.f){
        float v=clamp((44400.f-p.y)*.1f,.5f,2039.5f);
        float strip=floor(v/680.f);
        q=float2(20.f+2920.f*strip+min(q.x,2879.5f),4020.f+v-strip*680.f);
    }
    return q/float2(10800.f,4720.f);
}
// The regional map is RGB. Its alpha plane holds the rotated landscape
// beyond the scenery and an independent distance-to-shore raster. The
// sampler footprints are in metres, so the band boundaries never smear.
inline float rimWeight(float2 p){
    float a=max(max(-42000.f-p.x,p.x-66000.f),max(-16000.f-p.y,p.y-44400.f));
    float border=max(a,min(p.x+13200.f,p.y-24000.f));
    return smoothstep(-405.f,-23.f,border);
}
inline float2 rimTexel(float2 p){
    return float2(32.f,56.f)+float2(62400.f-p.y,p.x+60000.f)*.032f;
}
inline float3 rimColour(texture2d<float> chart,float2 p,float foot){
    float2 q=rimTexel(p);
    float2 scale=1.f/float2(10800.f,4720.f);
    float lod=clamp(log2(max(1.f,foot*.028f)),0.f,4.f);
    return float3(chart.sample(leaves,q*scale,level(lod)).a,
                  chart.sample(leaves,(q+float2(3136.f,0))*scale,level(lod)).a,
                  chart.sample(leaves,(q+float2(6272.f,0))*scale,level(lod)).a);
}
inline float saltWeight(texture2d<float> chart,float2 p,float foot){
    float2 uv=(rimTexel(p)+float2(7488.f,0))/float2(10800.f,4720.f);
    float sea=chart.sample(leaves,uv,level(clamp(log2(max(1.f,foot*.032f)),0.f,3.f))).a;
    return smoothstep(.105f,.465f,sea);
}
// The dominant waves, gusts and fine wind ripples have different speeds.
// Warp the smaller scales with the broader ones. A repeated square of
// static grain is very conspicuous from a low banked glider.
struct WaterLight {
    float2 slope;
    float rough,cap,patch;
};
inline WaterLight waterLight(float2 p,float foot,constant Camera& cam,texture2d<float> noise,bool sea){
    const auto w=cam.breeze;
    float2 along=float2(w.east,w.north);
    if(dot(along,along)<.5f)along=float2(.7f,-.7141f);
    float2 across=float2(along.y,-along.x);
    float2 q=float2(dot(p,along),dot(p,across));
    float speed=saturate(w.load),time=.14f*cam.eye.w+.86f*w.travel;
    float2 longWave=q-float2(.48f,.023f)*time;
    float2 shift=float2(dot(longWave,float2(.819f,.574f)),dot(longWave,float2(-.574f,.819f)));
    float2 pool=noise.sample(tiles,shift*float2(.000585f,.000818f),
                level(clamp(log2(max(1.f,foot*.371f)),0.f,7.f))).rg-.5f;
    float2 gyre=noise.sample(tiles,(longWave+pool*12.f)*float2(.00119f,.00361f),
                level(clamp(log2(max(1.f,foot*1.49f)),0.f,7.f))).rg-.5f;
    float2 drift=q-float2(.268f,-.012f)*time;
    float2 wave=float2(drift.x+.182f*drift.y,drift.y-.182f*drift.x);
    float2 chop=noise.sample(tiles,(wave+gyre*3.21f+pool*5.07f)*float2(.01721f,.00403f),
                level(clamp(log2(max(1.f,foot*7.83f)),0.f,7.f))).rg-.5f;
    float fine=1.f-smoothstep(.28f,1.3f,foot);
    float2 lace=0.f;
    if(fine>.001f){
        float2 salt=float2(q.x-.261f*q.y,.261f*q.x+q.y)-float2(.102f,.021f)*time;
        lace=noise.sample(tiles,(salt+.764f*chop+1.81f*gyre)*float2(.0583f,.01983f),
            level(clamp(log2(max(1.f,foot*26.1f)),0.f,6.f))).rg-.5f;
    }
    float squall=smoothstep(-.31f,.309f,.74f*gyre.y+.63f*pool.x+.28f*pool.y);
    float rough=(.23f+.77f*speed)*(.54f+.74f*squall+.182f*w.turbulence);
    float front=.62f*sin(.336f*longWave.x+.093f*longWave.y+9.41f*gyre.x+10.1f*pool.y)
               +.38f*sin(.584f*longWave.x-.133f*longWave.y+7.81f*gyre.y+9.13f*pool.x);
    float a=(sea?.026f:.010f)*front*(1.f-smoothstep(2.f,13.f,foot));
    float x=.18f*chop.x+.109f*gyre.y+.231f*lace.x*fine+a;
    float y=.10f*chop.y-.084f*gyre.x+.114f*lace.y*fine;
    float2 slope=rough*(sea?1.f:.671f)*(along*x+across*y);
    float cap=rough*(.103f*chop.y+.141f*lace.x*fine+.016f*front+.039f*gyre.y);
    return {slope,rough,cap,pool.x+.51f*gyre.x};
}
// The long reflection uses the actual relief as its horizon. Probe from
// the water, not the eye. Spread the transition to cover the angular
// width of a ripple and the sampling interval between ridges.
inline float waterHorizon(float3 p,float3 ray,float2 ripple,constant Camera& cam,
                          texture2d<float> nearHills,texture2d<float> farHills){
    if(ray.z<-.56f||cam.sun.z<=0.f)return 0.f;
    float2 axis=normalize(ray.xy+1.31f*ripple);
    float skyline=0.f;
    for(int i=0;i<8;++i){
        float distance=i<4?(i<2?(i?174.f:72.f):(i==2?420.f:855.f)):
                           (i==4?1420.f:i==5?2610.f:i==6?3980.f:6040.f);
        float2 station=p.xy+axis*distance;
        float2 uv=.5f+(station-(i<4?cam.hillCentres.xy:cam.hillCentres.zw))/(i<4?3840.f:20480.f);
        float bound=max(abs(uv.x-.5f),abs(uv.y-.5f));
        if(bound>=.499f)continue;
        float z=i<4?nearHills.sample(skyLayer,uv,level(0.f)).w:farHills.sample(skyLayer,uv,level(0.f)).w;
        float h=(z-p.z)/distance;
        skyline=max(skyline,h*(1.f-smoothstep(.42f,.5f,bound)));
    }
    float tang=-ray.z+1.48f*dot(axis,ripple);
    return smoothstep(.016f,.101f,skyline)*smoothstep(-.067f,.058f,skyline-tang)*
           (1.f-smoothstep(.36f,.56f,-ray.z));
}
inline float3 shelteredWater(float3 surface,float3 p,float3 dir,float d,float foot,float reflection,
                            float bank,constant Camera& cam,texture2d<float> noise,
                            texture2d<float> nearHills,texture2d<float> farHills){
    WaterLight waves=waterLight(p.xy,foot,cam,noise,false);
    float2 slope=waves.slope;
    float3 n=normalize(float3(slope,1.f));
    float light=dot(slope,dir.xy);
    float grazing=saturate(1.f+dot(dir,n));
    float rim=grazing*grazing;
    float fresnel=.164f+.76f*rim*rim*grazing;
    float shore=saturate(reflection*(.92f+.65f*light));
    float ridges=waterHorizon(p,dir,slope,cam,nearHills,farHills);
    float cover=max(ridges,.91f*shore);
    float3 sky=mix(float3(.648f,.747f,.828f),float3(.245f,.334f,.351f),cover);
    float3 reflected=mix(surface,sky,.42f*fresnel);
    reflected*=1.f-.317f*ridges;
    float wave=.78f*waves.cap+.029f*waves.patch+
               (.42f+.84f*rim)*(light+.68f*light*light);
    reflected+=wave*(1.f-.43f*shore);
    float3 h=normalize(cam.sun.xyz-dir);
    float cosine=saturate(dot(h,n));
    float sparkle=exp((cosine*cosine-1.f)/(.0018f+.0066f*waves.rough));
    reflected+=float3(.396f,.355f,.287f)*sparkle*(1.f-cover)*smoothstep(.0f,.19f,cam.sun.z);
    float fade=(1.f-smoothstep(1860.f,2640.f,d))*(1.f-smoothstep(-.91f,.27f,bank));
    return mix(surface,max(float3(.012f),reflected),fade);
}
inline float3 channelSurface(float2 p,float3 dir,float foot,constant Camera& cam,
                           texture2d<float> noise,thread float& glitter){
    WaterLight waves=waterLight(p,foot,cam,noise,true);
    float3 n=normalize(float3(waves.slope,1.f));
    float a=saturate(1.f+dot(dir,n));
    float f=.049f+.82f*a*a*a*a*a;
    float3 reflectance=mix(float3(.158f,.287f,.316f)+float3(.059f,.122f,.119f)*waves.patch,
                           float3(.584f,.706f,.793f),f);
    float3 h=normalize(cam.sun.xyz-dir);
    float variance=.0015f+.0092f*waves.rough;
    float glint=saturate(dot(n,h));
    float light=exp((glint*glint-1.f)/variance)*smoothstep(-.015f,.145f,cam.sun.z);
    glitter=light*(.42f+.58f*f)*.0062f/variance;
    float foam=smoothstep(.099f,.176f,dot(waves.slope,float2(cam.breeze.east,cam.breeze.north)))*.235f*waves.rough;
    return max(float3(.015f),reflectance+waves.cap+foam);
}
// Approximate the bright reflection of each headland in rough water.
// Crest heights sampled from the same regional relief as the coast
// stations. This is a blurred, single-bounce reflection. No extra pass.
constant short chalkHeight[53]={
    64,59,50,42,35,27,27,30,27,25,15,4,5,5,4,5,6,6,45,70,81,70,56,68,
    54,41,53,68,58,58,61,48,36,26,36,47,36,39,41,36,54,63,51,37,26,49,
    50,42,31,22,13,31,46};
inline float cliffBounce(float3 p,float inland,float2 ripples,float patch,float grain,constant Camera& cam){
    float3 ray=p-cam.eye.xyz;
    float slope=ray.y+ray.x*(p.x>50000.f?.461f:-.34f);
    if(slope<=1.f||ray.z>=0.f||inland>2.f)return 0.f;
    float t=clamp(-inland/slope,0.f,4.f);
    float2 contact=p.xy+t*ray.xy;
    t=max(0.f,t-elements::coastOffset(contact.x,contact.y)/slope);
    float x=p.x+ray.x*t+29.f*ripples.x;
    if(x<48400.f||x>53600.f)return 0.f;
    float u=(x-48400.f)*.01f;
    int i=min(int(u),51);
    float high=mix(float(chalkHeight[i]),float(chalkHeight[i+1]),u-float(i));
    float z=t*(-ray.z)+49.f*ripples.y+6.f*grain;
    float range=length(ray.xy)*t;
    float b=elements::turfPatch(x*.044f+patch*.165f,ripples.x*.38f);
    float r=(1.f-smoothstep(-14.f,15.f,z-high))*(1.f-smoothstep(138.f,298.f,range));
    return r*smoothstep(6.f,36.f,high)*saturate(.08f+.44f*b+.58f*ripples.x+.22f*grain);
}
// Fractures at different scales interrupt individual ledges. Keep each
// face in the rock's local frame rather than projecting farm detail over it.
inline float3 chalkFace(float along,float z,float2 wall,float pixel,float3 sun,float3 chips,
                        float grit,float exposure,bool fine){
    float x=along;
    float a=elements::turfPatch(.0093f*x,.016f*z);
    float b=elements::turfPatch(.0431f*x+.0043f*z,.029f*z);
    float c=elements::turfPatch(.153f*x-.017f*z,.126f*z);
    float drift=x+z*(.032f+.26f*(a-.5f))+.88f*(b-.5f)+.263f*c;
    float ledge=elements::turfPatch(.096f*drift+.045f*z,.063f*z+.016f*x);
    float mound=elements::turfPatch(.26f*drift-.083f*z,.32f*z+.015f*x);
    float seam=elements::turfPatch(.021f*drift+.27f*b+.136f*ledge,z*.004f-.0011f*x);
    float cut=elements::turfPatch(.068f*drift,.0216f*z);
    float fault=elements::turfPatch(.297f*drift+.216f*b+.25f*c,z*.157f-.0243f*drift);
    float small=elements::turfPatch(.735f*x-.071f*z,z*.452f);
    float chip=.62f*(c-.5f)+.43f*(small-.5f)+.29f*chips.x+.42f*(mound-.5f);
    float derivative=seam+.12f*(cut-.47f)+.082f*(b-.5f)+.046f*chip;
    // Broad, sunlit flanks beside much cooler recesses. The narrower
    // wedges use independent thresholds to break up the wall silhouette.
    float2 n=normalize(wall+float2(.0001f));
    float2 tangent=float2(-n.y,n.x);
    float h=dot(n,sun.xy),side=dot(tangent,sun.xy);
    float block=2.f*smoothstep(.456f,.501f,derivative)-1.f;
    float facet=2.f*smoothstep(.473f,.547f,cut+.231f*chip+.096f*fault+.135f*(ledge-.5f))-1.f;
    float yaw=side*(block*.613f+facet*.236f+.252f*(fault-.5f))+.182f*chip;
    float sunward=saturate(.957f*h+.171f*sun.z+yaw);
    float shadow=1.f-smoothstep(-.128f,.203f,h+.161f*sun.z+yaw);
    float3 sky=float3(.664f,.747f,.798f);
    float3 day=float3(1.107f,1.066f,.997f);
    float direct=.82f*exposure+.18f;
    float3 rock=mix(sky,day,direct*(.28f+.72f*sqrt(sunward))*(1.f-.82f*shadow));
    float toe=1.f-smoothstep(2.8f,14.f+4.1f*cut,z);
    float bleached=smoothstep(.69f,.849f,b*.36f+seam*.64f-.155f*chip);
    float stain=(.52f+.48f*toe)*smoothstep(.54f,.844f,.362f*fault+.633f*cut+.154f*chip);
    float fade=1.f-smoothstep(1.f,3.8f,pixel);
    rock*=.994f-.137f*stain+.039f*bleached+.094f*chip+.084f*(fault-.5f)*fade;
    rock*=1.f-.091f*toe*(.36f+1.07f*b);
    // Hardened foreshore benches are cool and darkest immediately
    // under projecting headlands. The joint pattern varies with height.
    float erosion=elements::turfPatch(x*.133f-.043f*z,z*.243f);
    float depth=(1.f-smoothstep(3.8f,8.2f,z-3.8f*erosion-2.27f*chip-1.64f*b));
    rock=mix(rock,rock*float3(.639f,.668f,.701f),depth*smoothstep(.415f,.773f,cut+.157f*chip+.113f*b));
    if(fine&&fade>.001f){
        // Thin flint bands persist across adjacent buttresses. The
        // chipped and recessed chalk beneath a band casts a short line.
        float level=z+.022f*x+3.96f*a+1.83f*b+.278f*c+.054f*small+.102f*mound;
        float broken=elements::turfPatch(.083f*drift,.54f*level);
        float cracks=abs(fault+.082f*chip-.481f);
        float joint=(1.f-smoothstep(0.f,.072f,cracks))*smoothstep(.25f,.63f,broken);
        float seam1=abs(fract(level*.199f)-.5f);
        float seam2=abs(fract(level*.0789f+1.011f)-.5f);
        float vein=min(seam1,seam2*1.6f);
        float thickness=.038f+.048f*pixel;
        float bed=(1.f-smoothstep(.009f,thickness,vein))*.052f/thickness;
        float flint=(.023f+.045f*smoothstep(.21f,.78f,broken))*smoothstep(.46f,.66f,ledge+.24f*(a-.5f)+.136f*mound);
        float gouge=smoothstep(.69f,.854f,.24f*small+.63f*c+.21f*broken);
        float shelf=(1.f-smoothstep(.026f,.263f,abs(level-9.01f-.0245f*x+chip*.85f)));
        float patch=.153f*chips.r+.073f*grit+.078f*(small-.5f)-.17f*gouge;
        rock+=fade*(patch-.091f*joint-flint*bed-.079f*shelf);
    }
    return rock;
}
// Keep the cliff material in a vertical frame. A horizontal map alone
// stretches a few metres of grass and wet shingle over a 60 metre face.
// Only Cuckmere and the adjoining chalk coast enter this branch.
inline float3 haven(float3 rgb,float3 p,float2 normalXY,float d,float pixel,
                    float bank,float salt,float path,float exposure,
                    constant Camera& cam,texture2d<float> detailMap,bool relief){
    float reach=elements::coastWeight(p.x,p.y)*(1.f-smoothstep(3550.f,5110.f,d));
    if(reach<.001f)return rgb;
    float inland=elements::coastOffset(p.x,p.y);
    float2 q=float2(p.x-49900.f,p.y+10450.f);
    float f=saturate((3.7f-pixel)*.34f);
    float grit=detailMap.sample(tiles,q*.053f,level(clamp(log2(max(1.f,27.2f*pixel)),0.f,6.f))).r-.5f;
    float broad=elements::turfPatch(q.x*.031f,q.y*.062f);
    float wash=elements::turfPatch(q.x*.0087f,q.y*.012f);
    float seaFoam=0.f;
    float edge=mix(inland,bank,1.f-smoothstep(1990.f,2560.f,d));
    if(p.z<2.6f){
        float open=smoothstep(-88.f,5.f,-inland);
        float wet=saturate(max(salt,(1.f-smoothstep(-.47f,.85f,edge))*open));
        // Suspended chalk and river sediment form a broad, shifting
        // shallow-water band. Let the existing sky and glint come through.
        float depth=max(0.f,-inland+(wash-.5f)*104.f+(broad-.5f)*24.f);
        float shelf=(1.f-smoothstep(0.f,313.f,depth));
        float lagoon=1.f-smoothstep(14.f,248.f,abs(q.x+275.f+.15f*q.y));
        float3 haze=float3(-.017f,.08f,.043f)+shelf*float3(-.025f,.08f,.034f);
        float3 sea=rgb+haze*(.55f+.45f*exposure)*(1.f-smoothstep(151.f,710.f,depth));
        sea+=shelf*(float3(.036f,.015f,-.024f)*lagoon+(wash-.5f)*.071f);
        if(relief&&inland<2.f&&inland> -332.f){
            float2 wave=q-float2(cam.breeze.east,cam.breeze.north)*cam.breeze.travel*.196f;
            float2 ripples=detailMap.sample(tiles,wave*float2(.0103f,.0313f),
                      level(clamp(log2(max(1.f,15.7f*pixel)),0.f,7.f))).rg-.5f;
            float ray=cliffBounce(p,inland,ripples,broad,grit,cam);
            float streaks=elements::turfPatch(.012f*q.x+.011f*q.y,.004f*q.y-.0012f*q.x);
            float banks=elements::turfPatch(.027f*q.x+.009f*q.y,.018f*q.y+.032f*q.x);
            sea+=shelf*(float3(.121f,.18f,.166f)*(streaks-.51f)+.083f*(banks-.5f));
            float lines=elements::turfPatch(.077f*q.x-.016f*q.y+.697f*wash+.23f*grit,.017f*q.y+.37f*streaks);
            float ribs=smoothstep(.447f,.691f,.42f*streaks+.36f*lines+.22f*banks+.32f*ripples.x);
            sea*=1.f-.297f*ribs*(1.f-smoothstep(28.f,116.f+89.f*wash,-inland));
            sea+=.15f*ripples.y+.031f*grit;
            sea=mix(sea,float3(.756f,.819f,.818f),ray*(.73f+.39f*exposure));
        }
        if(relief&&edge<3.f&&inland> -146.f&&open>.002f){
            float range=mix(edge,inland,smoothstep(14.f,55.f,-inland));
            float sweep=cam.breeze.travel*.273f;
            float pulse=sin(range*.294f-.294f*sweep+q.x*.022f+wash*2.46f+.69f*broad);
            float spindrift=detailMap.sample(tiles,float2(.0108f*q.x,.059f*range-.037f*sweep),
                       level(clamp(log2(max(1.f,9.f*pixel)),0.f,7.f))).g;
            float rim=1.f-smoothstep(0.f,4.25f+2.f*broad,abs(edge-.65f*pulse));
            float crest=smoothstep(.889f,.994f,pulse)*(1.f-smoothstep(6.f,57.f,-range));
            float spread=1.f-smoothstep(3.f,20.f,pixel);
            // The coarse wave platform extends the swash beyond the
            // clipped, 30 metre bank field. Keep breaking waves separate.
            float sand=elements::turfPatch(q.x*.057f,q.y*.11f);
            float next=.24f*(range-.76f*sweep)+q.x*.009f+wash*3.4f+.88f*sand;
            float rush=smoothstep(.869f,1.f,sin(next)+.096f*grit)*
                (1.f-smoothstep(15.f,103.f+34.f*wash,-inland));
            float sheet=1.f-smoothstep(4.f,20.f,-edge);
            float broken=elements::turfPatch(.087f*q.x+.013f*range,.143f*range-.051f*sweep);
            float small=elements::turfPatch(.235f*q.x-.041f*range,.32f*range-.13f*sweep);
            float spray=smoothstep(.158f,.844f,.65f*broken+.71f*small-.192f+grit);
            float stacks=smoothstep(.213f,.821f,sand+.171f*(broad-.5f));
            float foam=spread*(.54f*rim+.12f*sheet+
                (.67f*crest+.85f*rush*(1.f-.72f*sheet))*mix(.15f,.96f,stacks))*(.26f+.75f*spray);
            // A narrow wash at the wet/dry interface. The coverage
            // widens and loses contrast with increasing footprint.
            float width=min(7.f,1.31f+.81f*pixel);
            float froth=abs(edge+2.6f-1.42f*pulse-1.88f*(sand-.5f));
            seaFoam=(1.f-smoothstep(.19f,width+2.4f*sand,froth))*
                (.4f+.52f*spindrift+grit*.41f)*saturate(4.6f/width)*spread*open*(.61f+.39f*spray);
            sea=mix(sea,float3(.904f,.931f,.927f),saturate(foam*(.58f+.96f*spindrift+1.12f*grit))*
                    (.34f+.66f*saturate(cam.breeze.load)));
        }
        rgb=mix(rgb,sea,wet*reach*open);
    }
    float along=q.x-.386f*q.y;
    float cliff=saturate(smoothstep(178.f,276.f,q.x)+1.f-smoothstep(-695.f,-478.f,q.x));
    float incline=length(normalXY);
    float steep=smoothstep(.407f,.735f,incline)*cliff*smoothstep(2.54f,4.35f,p.z+.52f*grit)*
        (1.f-smoothstep(81.f,131.f,inland));
    if(inland>16.f&&inland<351.f&&p.z>4.f&&steep<.999f){
        // Short rabbit turf and broken gorse along the brow. Avoid a
        // yellow fringe where the original low-resolution beach meets it.
        float arid=smoothstep(.284f,.478f,rgb.r);
        float tufts=elements::turfPatch(q.x*.311f,q.y*.271f);
        float strokes=detailMap.sample(tiles,q*float2(.0067f,.0182f),
                      level(clamp(log2(max(1.f,6.61f*pixel)),0.f,5.f))).r-.5f;
        float brush=smoothstep(.57f,.77f,broad*.27f+.55f*wash+.18f*tufts+.35f*strokes);
        float3 heath=mix(float3(.416f,.462f,.239f),float3(.237f,.278f,.146f),brush);
        heath+=float3(.129f,.113f,.084f)*(broad-.5f+grit-.47f*strokes);
        float g=smoothstep(18.f,76.f,inland)*(.17f+.62f*arid)*(1.f-smoothstep(0.f,38.f,path));
        g*=smoothstep(4.f,10.f,p.z+(3.f*tufts-1.5f))*(1.f-smoothstep(165.f,348.f,inland));
        rgb=mix(rgb,heath,reach*g);
        steep=saturate(steep+(tufts-.5f+strokes)*1.58f*steep*(1.f-steep));
    }
    if(steep>.001f){
        float z=p.z;
        float scale=clamp(log2(max(1.f,pixel*11.f)),0.f,6.f);
        float3 gritWall=detailMap.sample(tiles,float2(.023f*along,.0102f*z),level(scale)).rgb-.5f;
        float3 rock=chalkFace(along,z,normalXY,pixel,cam.sun.xyz,gritWall,grit,exposure,relief);
        float slope=elements::turfPatch(.043f*along,.065f*z);
        // Fresh, angular fans beneath occasional slips.
        float slip=smoothstep(.565f,.745f,slope+grit*.32f)*(1.f-smoothstep(3.f,9.2f+5.6f*slope,z));
        rock=mix(rock,float3(.829f,.826f,.794f)+grit*.536f,slip);
        rgb=mix(rgb,rock,steep*reach);
    }
    if(p.z<11.f&&salt<.85f&&inland<131.f){
        float bankTop=(1.f-smoothstep(3.46f,6.f,p.z))*(1.f-.944f*steep);
        float walk=1.f-smoothstep(5.f,55.f,path);
        float beach=bankTop*(1.f-smoothstep(48.f,126.f,inland))*walk;
        float wetEdge=1.f-smoothstep(1.f,4.25f+2.37f*broad,edge+.87f*grit);
        float streak=sin(.895f*inland+.01f*q.x+wash*3.12f+1.03f*broad);
        float3 pebbles=mix(float3(.693f,.654f,.576f),float3(.297f,.23f,.196f),saturate(wetEdge*.926f+cliff*.093f));
        float fan=smoothstep(.494f,.814f,grit*.51f+.272f*broad+.49f*wash+.22f*cliff);
        pebbles=mix(pebbles,float3(.813f,.793f,.743f),fan*(1.f-wetEdge));
        pebbles+=.117f*(broad-.5f)+.222f*grit+.143f*(wash-.5f)+.039f*streak*f;
        if(relief)pebbles+=.119f*(elements::turfPatch(.224f*along,.39f*inland)-.5f)*f;
        float rim=smoothstep(-.42f,2.f,edge+.47f*grit);
        rgb=mix(rgb,pebbles,reach*rim*beach*(1.f-salt)*.789f);
    }
    return mix(rgb,float3(.909f,.921f,.917f),reach*saturate(seaFoam));
}
inline float2 nearbyUV(float2 p){
    // The 11x11 ring has no lookup indirection. Its four-pixel gutters
    // are the same world samples as the adjoining page interiors.
    float2 t=(p-gbSW)*(1.f/600.f);
    float2 ij=t-fract(t);
    float2 off=ij-float2(floor(ij.x/11.f),floor(ij.y/11.f))*11.f;
    float2 uv=(off*308.f+fract(t)*300.f+float2(4.f,4.f))*(1.f/3388.f);
    return uv;
}
inline float4 nearbySample(float2 p,texture2d<float> survey){
    return survey.sample(skyLayer,nearbyUV(p),level(0.f));
}
// Call within the local Reach window only (the same 2690 m limit as
// reachLight). The nearest sample protects roads, fields, roofs and water.
// The filtered value softens transitions on the receiving surface only.
inline float3 regionalSurfaces(float2 world,texture2d<float> plots){
    if(plots.get_width()!=3388u||!onSurvey(world.xy))return float3(0.f);
    float2 uv=nearbyUV(world);
    float code=plots.sample(parcels,uv,level(0.f)).a*255.f;
    if(code<.5f||abs(code-128.f)<.5f)return float3(0.f);
    float weight=(plots.sample(skyLayer,uv,level(0.f)).a*255.f-128.f)/127.f;
    float paved=code>2.f&&code<127.f?(code<15.f?1.f:code<37.f?2.f:code<59.f?3.f:4.f):0.f;
    return code>128.f?float3(saturate(weight),0.f,0.f):float3(0.f,saturate(-weight)*(paved>0.f?1.36f:1.f),paved);
}
inline float nearbyHeight(float2 p, texture2d<float> survey){
    if(!onSurvey(p.xy))return 0.f;
    return nearbySample(p,survey).b*31.875f;
}
// A 20 m orthographic footprint keeps the entire sailplane in the map.
// In pilot view the 2.4 m close footprint resolves 1.17 mm per texel.
// The 3.2 m footprint remains for exterior views and the smaller atlas.
// Both stay anchored in the tub, independent of eye motion and zoom.
constant float cabinSpan=2.4f;
inline float3 solarPoint(float3 ray,constant Camera& cam){
    float3 u=castU(cam.sun.xyz);
    float3 v=cross(cam.sun.xyz,u);
    float3 p=ray-cam.airOrigin.xyz;
    return float3(dot(p,u),dot(p,v),dot(p,cam.sun.xyz));
}
vertex float4 airframeSun(uint i [[vertex_id]],device const Vertex* all [[buffer(0)]],constant Camera& cam [[buffer(1)]]){
    float3 p=solarPoint(float3(all[i].p),cam);
    float scale=cam.airOrigin.w>1.f?2.f/cabinSpan:(cam.airOrigin.w>0.f?.625f:.1f);
    return float4(p.xy*scale,.5f+p.z/22.f,1.f);
}
inline float airTap(float3 p,float facing,depth2d<float> map,bool cabin,bool glass){
    constexpr sampler pcf(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::greater_equal);
    float nearSide=float(map.get_height()),wideSide=float(map.get_width())-nearSide;
    float size=cabin?nearSide:wideSide;
    float metre=(cabin?(nearSide>wideSide?cabinSpan:3.2f):20.f)/size;
    float2 texel=p.xy*float2(1,-1)/metre+.5f*size+float2(cabin?wideSide:0.f,0.f);
    // The depth span across the filter grows with receiver slope. Glass
    // is never a caster so it only needs a small anti-contact allowance.
    float slope=sqrt(saturate(1.f-facing*facing))/max(.2f,facing);
    float z=.5f+(p.z+metre*(glass?.15f:.2f+1.79f*slope))/22.f;
    // Cubic B-spline coverage from four hardware bilinear comparisons.
    // A fixed subpixel phase on a moving thin shadow otherwise pulses as
    // the edge crosses texel centres. The weights sum to one throughout.
    float2 base=floor(texel-.5f)+.5f,f=texel-base,g=1.f-f;
    // A broader quadratic kernel for reflections, also continuous at
    // texel boundaries. Both kernels preserve constant and linear light.
    float2 w0=g*g*(glass?float2(.25f):g*(1.f/6.f));
    float2 w3=f*f*(glass?float2(.25f):f*(1.f/6.f));
    float2 w=g-w0+w3;
    float2 a=base-w0/w,b=base+1.f+w3/(1.f-w);
    float2 inverse=1.f/float2(map.get_width(),map.get_height());
    a*=inverse;b*=inverse;
    return mix(mix(map.sample_compare(pcf,b,z),map.sample_compare(pcf,float2(a.x,b.y),z),w.x),
               mix(map.sample_compare(pcf,float2(b.x,a.y),z),map.sample_compare(pcf,a,z),w.x),w.y);
}
// A smooth six-texel kernel. Opposite weights three samples apart add
// to one, so the separable sum is nine for every subtexel phase.
inline float2 cabinWeight(float2 x){
    float2 t=abs(x)*(1.f/3.f);
    return 1.f-t*t*(3.f-2.f*t);
}
inline float cabinVisibility(float3 p,float3 normal,float facing,constant Camera& cam,depth2d<float> map){
    constexpr sampler pcf(coord::normalized,address::clamp_to_edge,filter::linear,compare_func::greater_equal);
    float side=float(map.get_height()),width=float(map.get_width());
    float metre=cabinSpan/side;
    float2 pixel=p.xy*float2(1,-1)/metre+float2(width-.5f*side,.5f*side);
    float2 start=floor(pixel-.5f)-2.f;
    float2 inv=1.f/float2(width,side);
    // Nine bilinear comparisons integrate 36 depths. Predict the near
    // end of each small receiver plane to keep thin contact shadows.
    float3 u=castU(cam.sun.xyz),v=cross(cam.sun.xyz,u);
    float2 slope=float2(-dot(normal,u),dot(normal,v))/max(.10f,facing);
    float allowance=.68f+.29f*length(slope)+.5f*(abs(slope.x)+abs(slope.y));
    float3 x,y,wx,wy;
    for(int i=0;i<3;++i){
        float2 a=start+.5f+float(2*i);
        float2 left=cabinWeight(a-pixel),right=cabinWeight(a+1.f-pixel);
        float2 w=left+right;
        float2 uv=(a+right/w)*inv;
        x[i]=uv.x;y[i]=uv.y;wx[i]=w.x;wy[i]=w.y;
    }
    float z=.5f+(p.z+metre*(allowance+dot(start+1.f-pixel,slope)))/22.f;
    float2 delta=metre*slope/11.f;
    float sum=0.f;
    for(int j=0;j<3;++j)for(int i=0;i<3;++i){
        float ref=z+float(i)*delta.x+float(j)*delta.y;
        sum+=wx[i]*wy[j]*map.sample_compare(pcf,float2(x[i],y[j]),ref);
    }
    return sum*(1.f/9.f);
}
inline float airVisibility(float3 ray,float3 normal,float facing,constant Camera& cam,depth2d<float> map,bool glass){
    if(cam.render.w<=0.f)return 1.f;
    float3 p=solarPoint(ray,cam);
    float span=max(abs(p.x),abs(p.y));
    bool cockpit=map.get_height()*2u>map.get_width();
    float fade=cockpit?smoothstep(.99f,1.16f,span):smoothstep(1.24f,1.54f,span);
    float nearWeight=cam.airOrigin.w*(1.f-fade);
    float fine=1.f;
    if(nearWeight>0.f)fine=cockpit&&!glass?cabinVisibility(p,normal,facing,cam,map):airTap(p,facing,map,true,glass);
    if(nearWeight>=1.f)return fine;
    if(span>=9.75f)return 1.f;
    return mix(airTap(p,facing,map,false,glass),fine,nearWeight);
}
inline float onAirframe(float3 ray,float3 n,constant Camera& cam,depth2d<float> map){
    float facing=dot(n,cam.sun.xyz);
    // Back faces only receive skylight. Never modulate that diffuse fill
    // with the light map of the opposite side of a thin panel.
    if(facing<=0.f)return 0.f;
    return smoothstep(.0f,.27f,facing)*airVisibility(ray,n,facing,cam,map,false);
}
inline float onGlazing(float3 ray,constant Camera& cam,depth2d<float> map){
    return airVisibility(ray,cam.sun.xyz,1.f,cam,map,true);
}
inline float4 instrumentColour(Vary in,constant Camera& cam,texture2d<float> dials,texture2d<float> detailMap,depth2d<float> aircraftDepth,
                               texture2d<float> nearHills,texture2d<float> farHills){
    bool day=cam.motion.z>0.f;
    float3 local=in.c;
    if(in.kind>2.5){
        if(in.kind!=3.125f){
            float3 albedo=dials.sample(skies,in.normal.xy).rgb;
            // The wrist rim shares the scan's colour. Bring the arm atlas
            // in over its first three texels to avoid a hard circumferential line.
            if(in.kind==3.0625f)
                albedo=mix(float3(1.f/1.084f),albedo,smoothstep(564.f,567.f,in.normal.x*1024.f));
            local*=albedo;
        }
    }
    else if(in.kind>2.05f){
        float2 uv=in.normal.xy;
        auto finish=elements::cockpitFinish(in.kind,uv.x,uv.y,detailMap.sample(tiles,uv).r,
                                           detailMap.sample(tiles,uv*.307f).g);
        local=local*finish.gain+float3(1.f,.955f,.872f)*finish.dust;
    }
    // Painted cockpit parts use the normal slot for UVs. Recover the
    // eye-facing surface normal from world-space positions, before any
    // per-pixel atlas classification. A collapsed face has zero key light.
    float3 n=cross(dfdx(in.ray),dfdy(in.ray));
    if((in.kind==2.f||in.kind==2.015625f)&&dot(in.normal,in.normal)>.1f)n=in.normal;
    bool limb=in.kind>=3.0625f&&in.kind<=3.25f;
    if(limb&&dot(in.pilotN,in.pilotN)>.1f)n=in.pilotN;
    n*=rsqrt(max(dot(n,n),1.e-24f));
    if(dot(n,in.ray)>0.f)n=-n;
    float direct=cam.motion.w;
    if(!day){
        // The fixed-sky scenarios have no volumetric shadow atlas. Use
        // the same moving field as the terrain at the aircraft position.
        float2 at=(cam.eye.xy-cam.motion.xy*1800.f)*.000119f;
        float cloud=detailMap.sample(tiles,at,level(0.f)).r;
        direct=.55f+.45f*smoothstep(.28f,.68f,cloud);
    }
    bool screen=in.kind==3.5f||in.kind==3.625f;
    bool dial=in.kind==3.75f;
    bool needle=in.kind==2.03125f;
    float transmission=onAirframe(in.ray,n,cam,aircraftDepth);
    float open=hillLight(cam.eye.xyz+in.ray,cam,nearHills,farHills,true).x;
    // Direct light falls away over a narrow grazing band. Keep a cooler
    // skylight floor on the unlit side, and preserve dial markings.
    float visible=transmission*open;
    if(limb)return displayColour(pilotMaterial(local,in.kind,in.normal.xy,in.normal.z,in.arrival,n,in.ray,cam.sun.xyz,direct,visible,detailMap),1.f);
    float3 view=-normalize(in.ray);
    float incidence=saturate(dot(n,cam.sun.xyz));
    float face=saturate(dot(n,view));
    float elevation=smoothstep(.0f,.105f,cam.sun.z);
    float key=visible*direct*elevation;
    float3 refl=reflect(-view,n);
    float shine=saturate(dot(refl,cam.sun.xyz));
    float3 sunColour=linearLight(mix(float3(1.08f,.86f,.59f),float3(1.f,.986f,.95f),smoothstep(.02f,.46f,cam.sun.z)));
    float3 albedo=linearLight(local);
    if(in.kind==2.015625f){
        // Bare gelcoat colour and a smoothly lofted world normal. The
        // sun and self shadow are applied here once. A broad sky/earth
        // return rolls around the shell as it banks. Keep the key glint
        // in the highlight headroom for the camera shoulder to handle.
        float hemi=saturate(.5f+.5f*n.z);
        float3 ground=float3(.061f,.075f,.083f);
        float3 skylight=float3(.219f,.267f,.351f);
        float3 indirect=mix(ground,skylight,hemi)*(.72f+.28f*elevation)*(.78f+.22f*direct);
        float wrap=smoothstep(-.034f,.075f,dot(n,cam.sun.xyz));
        float3 light=indirect+sunColour*(key*(.026f+1.062f*incidence)*wrap);
        float3 diffuse=albedo*light;
        float3 land=float3(.117f,.136f,.122f);
        float3 horizon=float3(.709f,.793f,.851f);
        float3 dome=mix(horizon,float3(.156f,.289f,.519f),sqrt(saturate(refl.z)));
        float3 reflected=mix(land,dome,smoothstep(-.118f,.071f,refl.z));
        reflected*=mix(float3(.71f,.602f,.496f),float3(1.f),smoothstep(.035f,.46f,cam.sun.z));
        float gloss=smoothstep(.154f,.582f,max(local.r,max(local.g,local.b)));
        float f=(.035f+.472f*powr(1.f-face,5.f))*(.093f+.907f*gloss);
        // Broaden the point glint at distance so that a narrow leading
        // edge cannot flash for a single sample when it crosses the sun.
        float change=max(length(dfdx(n)),length(dfdy(n)));
        float glossWidth=1.f/(1.f+81.f*change*change);
        float glint=(.112f*powr(shine,46.f)+3.86f*glossWidth*powr(shine,41.f+425.f*glossWidth));
        float skyShare=saturate(.33f+.49f*direct+.18f*visible);
        return displayColour(mix(diffuse,reflected*skyShare,f)+gloss*sunColour*glint*key*wrap,1.f);
    }
    if(screen){
        // Only the LCDs produce light. Reflections on their dark cover
        // glass wash out black levels when the panel is facing the sun.
        float nav=in.kind==3.5f?1.f:0.f;
        float gain=(1.24f+.09f*nav)*(.76f+.24f*smoothstep(.15f,.83f,face));
        float3 emitted=albedo*gain*gain*float3(.941f,1.f,1.10f);
        float glare=.008f*(1.f-face)+key*(.026f*incidence+1.80f*pow(shine,185.f));
        return displayColour(emitted+sunColour*glare,1.f);
    }
    // The mechanical scales, placards and real moving hands all receive
    // the same beam and occluders as the tub. Give pale paint a little
    // more diffuse skylight for legibility in deep shade.
    float sky=saturate(.52f+.48f*n.z);
    float ambient=(.34f+.19f*sky+.11f*elevation)*(.92f+.08f*direct);
    float paint=needle?.23f:dial?.179f:.018f;
    float3 diffuse=linearLight(float3(.92f,.975f,1.085f)*(ambient+paint));
    float gloss=in.kind==2.25f?.65f:dial?1.34f:.10f;
    float3 highlight=key*sunColour*gloss*pow(shine,dial?150.f:34.f);
    if(dial)highlight+=float3(.007f,.011f,.019f)*smoothstep(.06f,.63f,refl.z)*(.4f+.6f*elevation);
    float3 lit=albedo*(diffuse+sunColour*key*(.055f+1.04f*incidence));
    return displayColour(lit+highlight,1.f);
}
// Exterior pilot. Mipmapped colour with soft sky occlusion. The hat and
// cockpit rim cast real direct shadows. Reflections follow the observer.
inline float4 faceLight(Vary in,constant Camera& cam,texture2d<float> portrait,
                        depth2d<float> aircraftDepth,texture2d<float> nearHills,texture2d<float> farHills){
    float3 base=portrait.sample(leaves,in.c.xy).rgb;
    float3 n=normalize(in.normal),v=-normalize(in.ray);
    float3 r=reflect(-v,n);
    float occlusion=saturate(in.c.z);
    float sun=cam.motion.w*onAirframe(in.ray,n,cam,aircraftDepth)
             *hillLight(cam.eye.xyz+in.ray,cam,nearHills,farHills,true).x*smoothstep(.012f,.139f,cam.sun.z);
    float ndl=saturate(dot(n,cam.sun.xyz)),sky=.5f+.5f*n.z;
    float3 key=linearLight(mix(float3(1.12f,.79f,.48f),float3(1.f,.968f,.895f),smoothstep(.03f,.59f,cam.sun.z)));
    float3 indirect=mix(float3(.129f,.146f,.118f),float3(.309f,.368f,.465f),sky);
    float warm=smoothstep(.071f,.168f,base.r-base.b);
    float rim=1.f-saturate(dot(n,v));
    float spec=saturate(dot(r,cam.sun.xyz));
    float3 bounce=indirect*(.36f+.64f*occlusion);
    float3 transmittance=warm*float3(.099f,.038f,.017f)*(1.f-ndl);
    float3 pigment=linearLight(base);
    float3 body=pigment*(bounce+sun*key*(.91f*ndl+transmittance));
    float glint=.028f*powr(spec,24.f)*sun;
    float lens=smoothstep(.14f,.87f,in.arrival)*(1.f-smoothstep(.25f,.54f,base.r));
    float3 reflection=mix(float3(.008f,.012f,.009f),float3(.064f,.102f,.153f),smoothstep(-.08f,.32f,r.z));
    body+=lens*(reflection*(.32f+.66f*rim*rim)+1.31f*sun*powr(spec,132.f)*key);
    return displayColour(body+key*glint+bounce*.029f*rim*rim,1.f);
}
// An opaque pilot pass can establish depth before the expensive landscape
// shader. Foliage, wires and arriving scenery keep their coverage masks.
fragment float4 pilotColour(Vary in [[stage_in]],constant Camera& cam [[buffer(1)]],
        texture2d<float> detailMap [[texture(2)]],texture2d<float> dials [[texture(3)]],depth2d<float> aircraftDepth [[texture(15)]],
        texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]],
        texture2d<float> portrait [[texture(36)]]){
    if(in.kind==2.0625f)return faceLight(in,cam,portrait,aircraftDepth,nearHills,farHills);
    return instrumentColour(in,cam,dials,detailMap,aircraftDepth,nearHills,farHills);
}
// These specialisations share the exact shading and sampling equations.
// Piece::terrainFor selects one only for a complete opaque interior batch.
enum TerrainArea { AllTerrain, InlandTerrain, EastTerrain };

// Begin Chanctonbury terrain
// The registered Chanctonbury imagery is anchored to BNG E510000 N110000.
// The pilot origin is E502000 N108000. All ground coordinates remain metres.
namespace chanctonbury {
constexpr sampler groundFilter(coord::normalized, filter::linear, mip_filter::linear, address::clamp_to_edge);
constexpr sampler exactFilter(coord::normalized, filter::linear, address::clamp_to_edge);
constexpr sampler cropFilter(coord::normalized, filter::nearest, address::clamp_to_edge);
constexpr sampler meadowFilter(coord::normalized, filter::linear, mip_filter::linear, address::clamp_to_edge, max_anisotropy(4));
constexpr sampler quiltFilter(coord::normalized, filter::linear, mip_filter::linear, address::clamp_to_edge, max_anisotropy(8));

inline float3 cut(texture2d<float> tex,float2 p,float2 cell,float2 dx,float2 dy) {
    float2 mirrored=abs(fract(p*.5f)*2.f-1.f);
    return tex.sample(meadowFilter,.5f*cell+.016f+mirrored*.468f,gradient2d(dx*.468f,dy*.468f)).rgb;
}
inline float3 materials(texture2d<float> tex,float2 p,float2 idx,float2 dx,float2 dy){
    p+=.071f*sin(p.yx*float2(3.14,2.92)+.84f*sin(p*3.8f));
    float3 q=cut(tex,p,idx,dx,dy);
    float2x2 rot=float2x2(float2(.626f,.780f),float2(-.780f,.626f));
    float2x2 r=rot*2.98f;
    float3 detail=cut(tex,r*p+float2(.76,.21),idx,r*dx,r*dy);
    return .60f*q+.40f*detail;
}
inline float2 approachUV(float2 ringPixel){
    return ((ringPixel-float2(231,567))*(1254.f/456.f)-float2(240,10))/800.f;
}
inline float edgeWeight(float2 p){
    float2 m=min(p,1.f-p);
    return smoothstep(.004f,.062f,min(m.x,m.y));
}
inline float limitContrast(float x){
    return x*rsqrt(1.f+13.f*x*x);
}
// Crop rows stop at a headland. The ground texture continues. Where the
// parcel classification changes, keep the same world-space sward on both
// sides of the boundary, preserving the contrast of independent textures.
inline float3 groundGrain(texture2d<float> tex,float2 xy,float2 cell,float2 dx,float2 dy,
                          float2 p,float2 ex,float2 ey,float scale,float margin) {
    float3 patch=0.f;
    if(margin>0.f){
        float3 selected=materials(tex,xy*scale,cell,dx*scale,dy*scale);
        float3 mean=tex.sample(groundFilter,.5f*cell+.25f,level(7.f)).rgb;
        patch=selected-mean;
    }
    if(margin<.999f){
        float2x2 rot=float2x2(float2(.751f,-.660f),float2(.660f,.751f));
        float2x2 basis=rot*(scale*1.07f);
        float3 verge=materials(tex,basis*p,float2(0),basis*ex,basis*ey);
        verge-=tex.sample(groundFilter,float2(.25f),level(7.f)).rgb;
        float greyscale=dot(verge,float3(.25,.62,.13));
        float3 marginTex=mix(float3(greyscale),verge,.52f);
        float w=1.f-margin;
        patch=(w*marginTex+margin*patch)*rsqrt(w*w+margin*margin);
    }
    return patch;
}

inline float3 aerial(float3 base,float2 ix,float2 iy,float2 image,float weight,
                     texture2d<float> observed,texture2d<float> ai,texture2d<float> ring,
                     texture2d<float> quilt,texture2d<float> summit,texture2d<float> downDetail) {
    if(weight<=0.f)return base;
    float3 raw=observed.sample(groundFilter,(image*1000.f+12.f)/1024.f,
                               gradient2d(ix*(1000.f/1024.f),iy*(1000.f/1024.f))).rgb;
    float3 col;
    float3 high=ai.sample(meadowFilter,image,gradient2d(ix,iy)).rgb;
    float2 pos=(image*1254.f-float2(775,550))/400.f;
    float edge=max(abs(pos.x-.5f),abs(pos.y-.5f));
    float2 inset=(pos*1254.f-231.f)/792.f;
    float2 nearUV=approachUV(pos*1254.f);
    // Propagate image gradients through the affine inset transforms.
    // No derivative here depends on another lane choosing this material.
    float2 rx=ix*(1254.f/400.f),ry=iy*(1254.f/400.f);
    float2 sx=rx*(1254.f/792.f),sy=ry*(1254.f/792.f);
    constexpr float approachScale=1254.f*1254.f/(456.f*800.f);
    float2 nx=rx*approachScale,ny=ry*approachScale;
    float insetWeight=edgeWeight(inset),nearWeight=edgeWeight(nearUV);
    float mismatch=0.f;
    if(edge<.497f||insetWeight>0.f){
        float3 crest=ring.sample(meadowFilter,pos,gradient2d(rx,ry)).rgb;
        float3 soft=ring.sample(groundFilter,pos,level(3.3f)).rgb;
        mismatch=smoothstep(.075f,.21f,crest.b-soft.b)*smoothstep(.03f,.17f,crest.r-raw.r);
        crest=mix(crest,soft,mismatch*.88f);
        high=mix(high,crest,(1.f-smoothstep(.40f,.497f,edge))*.85f);
    }
    // Use the texture's neighbourhood to transfer detail without replacing
    // the observed colour of a parcel. Damp sharp mismatches at boundaries.
    float3 coarse=ai.sample(groundFilter,image,level(2.1f)).rgb;
    float err=length(coarse-raw);
    float3 sharpen=clamp(high-coarse,-.16f,.16f);
    col=mix(raw,high,.70f-.44f*smoothstep(.13f,.4f,err))+sharpen*.23f;
    float luma=dot(col,float3(.265,.60,.135));
    col=mix(float3(luma),col,.81f);
    col=mix(col,min(col,float3(.59f,.595f,.53f)),.8f*smoothstep(.64f,.84f,luma));
    // Each finer octave adds to a continuous ground layer. Fade only
    // the outer extent of an inset. Interior joins have no fade zone.
    {
        float detail=quilt.sample(quiltFilter,image,gradient2d(ix,iy)).r-128.f/255.f;
        float finer=0.f,nearDetail=0.f;
        if(insetWeight>0.f)finer=summit.sample(quiltFilter,inset,gradient2d(sx,sy)).r-128.f/255.f;
        if(nearWeight>0.f)nearDetail=downDetail.sample(quiltFilter,nearUV,gradient2d(nx,ny)).r-128.f/255.f;
        float offsetPath=mismatch*insetWeight;
        float contribution=(limitContrast(detail)*.31f+limitContrast(finer)*.295f*insetWeight)*(1.f-.89f*offsetPath)
                            +limitContrast(nearDetail)*.33f*nearWeight;
        float shadeWeight=clamp(luma*1.9f+.24f,.49f,1.f);
        col+=contribution*shadeWeight*float3(1.03f,1.f,.85f);
    }
    return mix(base,col,weight);
}

// 0 keeps the original fine grain, 1 uses the registered material on a
// flat surface, 2 adds view-ray occlusion, 3 also traces low sunlight.
// The pilot can compare mode 1 with mode 3 in place.
constexpr sampler reliefFilter(coord::normalized,address::repeat,filter::linear,mip_filter::linear);

inline float materialHeight(texture2d_array<float> maps,uint slice,float2 uv,float lod){
    return (maps.sample(reliefFilter,uv,slice,level(lod)).a*255.f-128.f)/128.f;
}

inline float firstFieldSurface(texture2d_array<float> maps,uint slice,float2 uv,
                               float2 along,float lod){
    // The eye is on the positive side. A positive height moves the
    // material coordinate towards it. Preserve furrows below the mean.
    float front=1.f;
    float clear=front-materialHeight(maps,slice,uv+along,lod);
    float span=2.f*length(along)*512.f*exp2(-lod);
    int steps=int(clamp(ceil(span),8.f,32.f));
    for(int i=1;i<=steps;i++){
        float back=1.f-2.f*float(i)/float(steps);
        float gap=back-materialHeight(maps,slice,uv+back*along,lod);
        if(gap<=0.f){
            // Keep the first crossing and refine only its bracket.
            for(int j=0;j<3;j++){
                float z=(front+back)*.5f;
                float test=z-materialHeight(maps,slice,uv+z*along,lod);
                if(test>0.f){front=z;clear=test;}
                else{back=z;gap=test;}
            }
            return mix(front,back,clear/max(.000001f,clear-gap));
        }
        front=back;clear=gap;
    }
    return -1.f;
}

inline float4 fieldSurface(float3 base,texture2d_array<float> maps,
                            uint slice,float2x2 orient,float2 p,float strength,
                            float3 ray,float3 rx,float3 ry,float3 light,float beam,uint fieldReliefMode){
    if(fieldReliefMode==0u||strength<=0.f)return 0.f;
    float3 n=cross(rx,ry);
    n*=(n.z<0.f?-1.f:1.f)*rsqrt(max(dot(n,n),1.e-20f));
    float3 eye=-ray*rsqrt(max(dot(ray,ray),1.e-8f));
    float incidence=dot(n,eye);
    float major=max(length(rx.xy),length(ry.xy));
    float minor=abs(rx.x*ry.y-rx.y*ry.x)/max(major,1.e-6f);
    float footprint=max(minor,.28f*major);
    float visible=strength*(slice==1u?smoothstep(.035f,.134f,incidence):smoothstep(.055f,.16f,incidence))*
                      (1.f-smoothstep(.055f,.22f,footprint));
    if(visible<=0.f||n.z<.02f)return 0.f;

    // The original 512 texels cover four metres. Alpha encodes height
    // in source texels. Slope, relative brightness and height share this
    // exact UV transform, layer, filter and pre-displacement mip level.
    float scale=slice==0u?31.f:slice==1u?11.f:slice==2u?12.f:24.f;
    float pitch=4.f;
    float heightMetres=pitch*.25f/scale;
    float lod=clamp(log2(max(1.f,footprint*512.f/pitch)),0.f,8.f);
    float2 uv=(orient*p)/pitch;
    if(slice==1u&&fieldReliefMode>=2u){
        // Keep the mapped clods from repeating on a four-metre lattice.
        // Warp along the drill and only slightly across it. The view ray
        // and the light ray both start on this same piece of earth.
        float a=elements::turfPatch(uv.x*.93f,uv.y*.26f);
        float b=elements::turfPatch(-uv.x*.47f+uv.y*.82f,uv.y*.36f);
        uv+=float2(.139f*a+.054f*b,.693f*b+.365f*a);
    }
    float2 along=(orient*eye.xy)*(heightMetres*n.z/(pitch*incidence));
    float z=0.f;
    if(fieldReliefMode>=2u){
        z=firstFieldSurface(maps,slice,uv,along,lod);
        uv+=z*along;
    }
    float4 m=maps.sample(reliefFilter,uv,slice,level(lod));
    float tone=(m.b*255.f-128.f)/128.f;
    float2 slope=(m.rg*255.f-128.f)/127.f;
    float elevation=dot(n,light);
    float sun=saturate(beam)*smoothstep(0.f,.12f,elevation);
    float side=-dot(slope,orient*light.xy);
    float shade=0.f;
    if(fieldReliefMode>=3u&&sun>0.f&&elevation<.60f){
        // Check material between this visible point and the sun. Use
        // the same vertical displacement convention as the eye ray.
        float2 dUV=(orient*light.xy)*(heightMetres/pitch);
        float rise=elevation/n.z;
        for(int i=0;i<4;i++){
            float t=.25f*float(1<<i);
            // All later samples lie still higher on the sun ray.
            if(z+t*rise>=1.f||shade>=1.f)break;
            float lip=materialHeight(maps,slice,uv+t*dUV,lod)-z-t*rise;
            shade=max(shade,smoothstep(.035f,.25f,lip));
        }
        shade*=1.f-smoothstep(.35f,.60f,elevation);
    }
    float variation=.52f*clamp(.86f*tone+.50f*side*sun,-.55f,.67f)-.14f*sun*shade;
    return float4(base*variation,visible);
}

// Use exactly one close texture treatment. Keep original terrain lighting,
// mapped ways, settlement imprints and regional rivers over the soil.
template<TerrainArea terrainArea>
inline float3 soil(float3 base,float2 world,float d,float edge,float time,
                   texture2d<float> observed,texture2d<float> ai,texture2d<float> ring,
                   texture2d<float> tex,texture2d<float> quilt,texture2d<float> summit,
                   texture2d<float> downDetail,texture2d<float> paint,
                   texture2d<float> crops,texture2d<float> plots,texture2d<float> survey,
                   texture2d_array<float> fieldMaps,float3 ray,float3 rx,float3 ry,float3 sun,
                   float beam,float property,uint fieldReliefMode,float cover) {
    float2 p=world-float2(8000.f,2000.f);
    float2 image=float2(p.x,5000.f-p.y)*.0002f;
    float2 dx=dfdx(p),dy=dfdy(p);
    float2 ix=dfdx(image),iy=dfdy(image);
    // Fully covered plots take the orthophoto directly. All derivatives
    // used by either side of this blend must be resolved before exit.
    if(cover>=1.f)return base;
    float2 ends=min(p,5000.f-p);
    float nearestEdge=min(ends.x,ends.y);
    float3 col=base;
    float weight=1.f;
    if(terrainArea!=EastTerrain&&nearestEdge>1.f){
        float fade=112.f+27.f*sin((p.x+p.y)*.016f);
        float extent=smoothstep(1.f,fade,nearestEdge);
        float clear=paint.sample(meadowFilter,image,gradient2d(ix,iy)).r;
        weight=mix(1.f,clear,extent);
        col=aerial(base,ix,iy,image,extent*clear,observed,ai,ring,quilt,summit,downDetail);
    }
    if(d>=1850.f||weight<=0.f)return col;
    float width=max(length(dx),length(dy));
    float kind,theta,margin,eligible=0.f;
    bool rough;
    if(terrainArea==InlandTerrain||(terrainArea==AllTerrain&&edge<=0.f)){
        float2 src=float2(world.x,9000.f-world.y)/float2(24000.f,9000.f);
        float4 field=crops.sample(cropFilter,src,level(0));
        kind=field.g*255.f;
        theta=max(0.f,field.r*255.f-1.f)*.01241736f;
        float4 masks=crops.sample(exactFilter,src,level(0.f));
        margin=smoothstep(.08f,.96f,masks.b);
        eligible=field.a>0.f?masks.a:0.f;
        // Natural meadow has no drilled bearing.
        rough=kind>48.f&&kind<100.f&&field.r<.002f;
    }else{
        // The wider original survey uses 32 directions per class, with
        // north-positive angles. Never repeat the Ring imagery outside it.
        if(plots.get_width()!=3388u||survey.get_width()!=3388u||
           !onSurvey(world.xy))return col;
        float2 reg=nearbyUV(world);
        uint tag=uint(plots.sample(cropFilter,reg,level(0)).r*255.f+.5f);
        uint type=tag>>5;
        theta=-float(tag&31u)*.09817477f;
        kind=type==3u?224.f:type==4u?128.f:64.f;
        margin=smoothstep(1.f,10.f,plots.sample(exactFilter,reg,level(0)).g*255.f);
        float4 q=survey.sample(exactFilter,reg,level(0));
        // The wider survey uses transport class, blocker height and
        // shoreline distance, not the core cultivation texture's mask.
        rough=type==2u;
        if(type!=0u&&((d<160.f&&fieldReliefMode>0u)||(type==4u&&d<570.f&&fieldReliefMode>=2u))){
            float4 tagAt=survey.sample(cropFilter,reg,level(0.f))*255.f;
            eligible=(tagAt.g<.5f&&tagAt.b<4.5f&&tagAt.a<31.5f)?
                smoothstep(148.f,162.f,q.r*255.f)*(1.f-smoothstep(.5f,4.f,q.b*255.f)):0.f;
        }
        weight*=smoothstep(134.f,158.f,q.r*255.f)*(1.f-smoothstep(3.f,76.f,q.g*255.f));
    }
    if(weight<=0.f)return col;
    float3 before=col;
    float2 axis=float2(cos(theta),-sin(theta));
    float2x2 row=float2x2(float2(-axis.y,axis.x),float2(axis.x,axis.y));
    bool grain=kind>185.f;
    bool ploughed=kind>102.f&&kind<165.f;
    float2 cell=grain?float2(1,0):ploughed?float2(0,1):float2(0);
    float2x2 orient=(grain||ploughed)?row:float2x2(float2(.936,.352),float2(-.352,.936));
    // Margin blends to a common sward at headlands.
    {
        float scale=1.f/39.f;
        float2 local=orient*p;
        float2 d1=orient*dx,d2=orient*dy;
        float3 variation=groundGrain(tex,local,cell,d1,d2,p,dx,dy,scale,margin);
        float nearMask=1.f-smoothstep(780.f,1850.f,d);
        col+=clamp(variation,-.30f,.30f)*nearMask*.87f;
        if(margin>0.f&&(grain||ploughed)&&edge<=0.f) { // Regional tracks are already in pastureLight.
            float bend=local.x+1.42f*sin(.018f*local.y+theta);
            float track=abs(abs(fract(bend/22.f)*22.f-11.f)-.86f);
            float aa=max(.075f,.42f*width);
            float tram=(1.f-smoothstep(.18f,.26f+aa,track))*min(.95f,.37f/aa);
            float line=cos(bend*17.45f)*.023f*(1.f-smoothstep(.08f,.35f,width));
            float wind=sin(dot(p,float2(.487f,.313f))-time*2.38f+sin(p.x*.15f+time));
            col*=1.f+nearMask*margin*(line-.22f*tram+wind*.016f*float(grain));
        }
    }
    if(d<160.f){
        float nearWeight=1.f-smoothstep(27.f,160.f,d);
        uint slice=grain?2u:ploughed?1u:rough?3u:0u;
        float inside=grain||ploughed?margin:mix(.56f,1.f,margin);
        float strength=(property>.5f?0.f:eligible)*inside*smoothstep(.25f,6.f,abs(edge));
        float4 relief=fieldSurface(col,fieldMaps,slice,orient,p,strength,ray,rx,ry,sun,beam,fieldReliefMode);
        // The registered material fully replaces the fine grain at full
        // strength. Keep both textures throughout the continuous blend.
        float3 fine=0.f;
        if(relief.a<1.f)
            fine=clamp(groundGrain(tex,p,cell,dx,dy,p,dx,dy,1.f/7.34f,margin),-.35f,.32f)*.89f;
        col+=mix(fine,relief.rgb,relief.a)*nearWeight;
    }
    // A plough throw is larger than the clods encoded in the original
    // material. Vary pitch, local soil colour and height continuously
    // along the same parcel bearing as the tyre model. Filter across
    // the mouldboard, so long oblique views retain rows without moire.
    if(ploughed&&eligible>0.f&&fieldReliefMode>=2u&&d<570.f&&margin>.004f&&property<.5f){
        float2 q=orient*world;
        float2 e=orient*dx,g=orient*dy;
        float across=abs(e.x)+abs(g.x);
        float along=abs(e.y)+abs(g.y);
        float limit=1.f-smoothstep(.075f,.284f,across+.047f*along);
        float climate=elements::turfPatch(.036f*q.x,.017f*q.y);
        float band=elements::turfPatch(.29f*q.x+.046f*q.y,.091f*q.y);
        float2 offset=orient*float2(8000.f,2000.f);
        float run=q.x-offset.x+1.42f*sin(.018f*(q.y-offset.y)+theta);
        float apron=eligible*margin*(1.f-smoothstep(190.f,570.f,d))*smoothstep(.25f,6.f,abs(edge));
        float3 exposed=col*float3(.887f,.855f,.873f);
        exposed*=.861f+.139f*climate+.106f*band;
        if(limit>.001f){
            float fracture=elements::turfPatch(q.x*3.5f-1.38f*q.y,.97f*q.x+1.76f*q.y);
            float phase=17.436f*run+.67f*sin(q.y*.087f)+1.97f*band+2.39f*fracture;
            float relief=sin(phase);
            float force=clamp(.36f+.79f*band+.35f*fracture,.32f,1.14f);
            float2 light=orient*sun.xy;
            float incidence=.157f*cos(phase)*light.x*beam;
            float recess=(.12f+.112f*beam)*powr(.5f-.5f*relief,3.2f);
            float lip=.074f*relief+.044f*sin(phase*2.f+.78f);
            float edgeDetail=lip+incidence-recess+.192f*(fracture-.5f);
            float till=elements::turfPatch(.536f*q.x-.17f*q.y,.128f*q.x+.79f*q.y);
            exposed*=1.f+limit*force*(.21f+.67f*till)*edgeDetail;
        }
        col=mix(col,exposed,apron);
    }
    return mix(before,col,weight);
}
} // namespace chanctonbury
// End Chanctonbury terrain
// Keep the orthophoto, plot plans and the low-frequency exposure. The two
// generated images only supply structure inside an eligible receiving cell.
namespace settlement {
inline float4 material(float code){
    return saturate(1.f-abs(float4(2.f,3.f,4.f,5.f)-code));
}
inline float4 weights(texture2d<float> ortho,float2 uv,float home){
    if(home<.5f)return 0.f;
    float2 xy=clamp(uv*float2(12000,4500)-.5f,float2(0),float2(11998,4498));
    uint2 i=uint2(xy);
    float2 f=fract(xy);
    float4 a=material(ortho.read(i).a*255.f);
    float4 b=material(ortho.read(i+uint2(1,0)).a*255.f);
    float4 c=material(ortho.read(i+uint2(0,1)).a*255.f);
    float4 d=material(ortho.read(i+1u).a*255.f);
    return mix(mix(a,b,f.x),mix(c,d,f.x),f.y);
}
// World-metres of offset per metre of relief, on the actual terrain
// triangle. Use the undisplaced footprint for filtering all ray samples.
struct View {
    float2 towardEye,towardSun;
    float rise,gain,foot,beam;
};
inline View reliefView(float3 ray,float3 dx,float3 dy,float3 light,float beam,uint mode){
    float3 n=cross(dx,dy);
    n*=(n.z<0.f?-1.f:1.f)*rsqrt(max(dot(n,n),1.e-20f));
    float3 eye=-ray*rsqrt(max(dot(ray,ray),1.e-8f));
    float facing=dot(n,eye);
    float width=max(length(dx.xy),length(dy.xy));
    float foot=max(.38f*width,abs(dx.x*dy.y-dx.y*dy.x)/max(width,1.e-6f));
    float elevation=dot(n,light);
    float lit=mode>=3u?beam*smoothstep(.02f,.18f,elevation):0.f;
    return {eye.xy*(n.z/max(.09f,facing)),light.xy,elevation/max(.1f,n.z),
            mode>=2u?smoothstep(.045f,.15f,facing):0.f,foot,lit};
}
inline float4 sheetAt(texture2d<float> sheet,float2 cell,float2 p,float span,float mip){
    float inset=(2.f+exp2(ceil(mip)))/627.f;
    float2 f=1.f-abs(fract(p*(.5f/span))*2.f-1.f);
    return sheet.sample(leaves,.5f*(cell+clamp(f,inset,1.f-inset)),level(mip));
}
inline float2 gardenAxes(float2 v){
    return float2(.917814f*v.x-.397012f*v.y,.397012f*v.x+.917814f*v.y);
}
// The same first-intersection search is used for the metre-scale
// property profile and for the fine material. Height is measured from
// ground to the top of a planter, a blade, or a stone. Keep the front
// crossing even when the ray goes through several clumps.
template<bool plot>
inline float4 layerAt(texture2d<float> map,float2 p,float2 cell,float span,float mip){
    if(plot)return map.sample(leaves,p,level(mip));
    return sheetAt(map,cell,p,span,mip);
}
template<bool plot>
inline float firstHitHeight(texture2d<float> map,float2 p,float2 cell,float span,float mip,
                            float2 travel,int steps){
    float hi=1.f,clear=hi-layerAt<plot>(map,p+travel,cell,span,mip).a;
    for(int i=1;i<=steps;i++){
        float lo=1.f-float(i)/float(steps);
        float gap=lo-layerAt<plot>(map,p+lo*travel,cell,span,mip).a;
        if(gap<=0.f){
            for(int j=0;j<3;j++){
                float z=(hi+lo)*.5f;
                float test=z-layerAt<plot>(map,p+z*travel,cell,span,mip).a;
                if(test>0.f){hi=z;clear=test;}else{lo=z;gap=test;}
            }
            return mix(hi,lo,clear/max(1.e-6f,clear-gap));
        }
        hi=lo;clear=gap;
    }
    return 0.f;
}
template<bool plot>
inline float selfShade(texture2d<float> map,float2 p,float2 cell,float span,float mip,
                        float2 advance,float z,float rise){
    float shade=0.f;
    for(int i=0;i<4;i++){
        float t=.135f*float(1<<i);
        if(z+t*rise>=1.f||shade>=1.f)break;
        float lip=layerAt<plot>(map,p+t*advance,cell,span,mip).a-z-t*rise;
        shade=max(shade,smoothstep(.025f,.21f,lip));
    }
    return shade;
}
inline float3 micro(texture2d<float> sheet,float2 cell,float2 p,float span,float depth,View view,float d){
    float mip=clamp(log2(max(1.f,627.f*view.foot/span)),0.f,6.f);
    float gain=view.gain*(1.f-smoothstep(depth*1.1f,depth*3.7f,view.foot))*
                        (1.f-smoothstep(80.f,165.f,d));
    float2 at=p;
    float shade=0.f;
    if(gain>.001f){
        float2 travel=gardenAxes(view.towardEye)*depth*gain;
        int count=int(clamp(ceil(length(travel)*627.f/span*exp2(-mip)),6.f,20.f));
        float z=firstHitHeight<false>(sheet,p,cell,span,mip,travel,count);
        at=p+travel*z;
        if(view.beam>.01f)
            shade=selfShade<false>(sheet,at,cell,span,mip,gardenAxes(view.towardSun)*depth,z,view.rise);
    }
    return sheetAt(sheet,cell,at,span,mip).rgb*(1.f-.13f*view.beam*gain*shade);
}
// Premultiplied baked colour and a separate material/height map. Move
// only receiving texture coordinates, never mapped roads or houses.
inline float3 property(float3 base,float2 p,float d,float foot,View view,float4 area,
        texture2d<float> lots,texture2d<float> profile,thread float4& weights,thread float2& samplePoint){
    float2 xy=float2(1,-1)*area.z;
    float2 local=(p-area.xy)*xy+.5f;
    float mip=clamp(log2(max(1.f,foot/area.w)),0.f,4.f);
    float fade=(1.f-smoothstep(174.f,274.f,d))*saturate(1.6f*dot(weights,float4(1)));
    float gain=view.gain*(1.f-smoothstep(.21f,.58f,view.foot))*(1.f-smoothstep(130.f,235.f,d));
    float shade=0.f;
    if(gain>.001f){
        float2 move=view.towardEye*(.60f*gain);
        int steps=int(clamp(ceil(2.f*length(move)/area.w),6.f,22.f));
        float z=firstHitHeight<true>(profile,local,float2(0),1.f,mip,move*xy,steps);
        local+=z*move*xy;
        samplePoint+=z*move;
        if(view.beam>.01f)
            shade=selfShade<true>(profile,local,float2(0),1.f,mip,view.towardSun*.60f*xy,z,view.rise);
    }
    float4 patch=lots.sample(leaves,local,level(mip));
    float3 kinds=profile.sample(leaves,local,level(mip)).rgb;
    float4 localMaterial=float4(max(0.f,1.f-dot(kinds,float3(1.f))),kinds);
    weights=mix(weights,localMaterial,patch.a*fade);
    float3 colour=base*(1.f-fade*patch.a)+fade*patch.rgb;
    return colour*(1.f-.24f*view.beam*shade*gain*fade);
}

inline float3 sampleGarden(texture2d<float> sheet,float2 cell,float2 p,float span,float footprint){
    float mip=clamp(log2(max(1.f,627.f*footprint/span)),0.f,6.f);
    return sheetAt(sheet,cell,p,span,mip).rgb;
}
inline float3 detail(float3 colour,float4 weights,float2 p,float foot,float d,
                     texture2d<float> sheet,texture2d<float> garden,View view){
    if(d>1450.f||dot(weights,float4(1))<.005f)return colour;
    float scale=(1.f-smoothstep(710.f,1450.f,d))*(1.f-smoothstep(.68f,2.7f,foot));
    if(scale<=0.f)return colour;
    float2 q=gardenAxes(p);
    // The garden boundary shape comes from mapped plans. Vary the lawn
    // texture slowly in metric coordinates to avoid recognisable repeats.
    float2 r=q+float2(2.9f*sin(q.y*.071f)+1.4f*cos(q.x*.12f),3.f*sin(.081f*q.x));
    float3 variation=0.f;
    if(weights.x>.001f){
        // The reference has strong borders. Use its lawn interior on
        // general plots, leaving planting to the property-edge mask.
        float2 lawn=1.f-abs(fract(r/34.f)*2.f-1.f);
        float2 at=float2(.217f+.576f*lawn.x,.046f+.894f*lawn.y);
        float3 large=garden.sample(leaves,at,level(log2(max(1.f,foot*51.f)))).rgb;
        float3 small=micro(sheet,float2(0),r,6.7f,.050f,view,d);
        variation+=weights.x*(.84f*(large-float3(92,122,39)/255.f)
                              +.52f*(small-float3(104,117,45)/255.f));
    }
    if(weights.y>.001f)
        variation+=weights.y*.84f*(micro(sheet,float2(1,0),q,3.6f,.035f,view,d)-float3(150,137,118)/255.f);
    if(weights.z>.001f)
        variation+=weights.z*.78f*(micro(sheet,float2(0,1),r,4.5f,.032f,view,d)-float3(144,126,102)/255.f);
    if(weights.w>.001f)
        variation+=weights.w*.81f*(micro(sheet,float2(1),r,4.1f,.210f,view,d)-float3(103,110,71)/255.f);
    return colour*(1.f+scale*clamp(variation*2.75f,-.55f,.53f));
}
} // namespace settlement

// Local, premultiplied garden albedo. Inputs are footprint-aligned strips
// from the simulator. Aerial references are for visual comparison only.
struct LotVertex {
    float4 clip [[position]];
    float2 uv;
    float4 dimensions [[flat]];
};
vertex LotVertex propertyVertex(uint id [[vertex_id]],uint i [[instance_id]],
                                constant float4& area [[buffer(0)]],device const float4* lots [[buffer(1)]]){
    float4 a=lots[2*i],dims=lots[2*i+1];
    float2 uv=float2(id&1u,id>>1u);
    float2 offset=(uv-.5f)*dims.xy;
    float2 p=(a.xy-area.xy)+offset.x*a.zw+offset.y*float2(-a.w,a.z);
    return {float4(p*(2.f*area.z),0.f,1.f),uv,dims};
}
struct LotResult {
    float4 colour [[color(0)]];
    float4 profile [[color(1)]];
};
fragment LotResult propertyColour(LotVertex in [[stage_in]],texture2d<float> sheet [[texture(0)]],
                               texture2d<float> garden [[texture(1)]]){
    float2 span=in.dimensions.xy,uv=in.uv,xy=uv*span;
    float type=in.dimensions.z,seed=in.dimensions.w;
    float2 gap=min(uv,1.f-uv)*span;
    float edge=min(gap.x,gap.y);
    float a=smoothstep(.015f,.285f,edge);
    float3 rgb;
    float2 local=xy+float2(seed*23.f,seed*11.f);
    float4 profile;
    if(type<.5f){
        float2 at=seed<.5f?uv.yx:1.f-uv.yx;
        float3 source=garden.sample(leaves,at,level(4.65f)).rgb;
        float3 grass=float3(.343f,.428f,.211f)+.79f*(source-float3(93,122,39)/255.f);
        grass*=.82f+.35f*seed+.047f*sin(3.35f*xy.y+seed);
        float3 foliage=settlement::sampleGarden(sheet,float2(1),local,4.3f,.21f);
        float fence=1.f-smoothstep(.07f,.34f,gap.y);
        float bed=1.f-smoothstep(.09f,.51f+.42f*seed,gap.y+.07f*sin(xy.x*2.8f));
        rgb=mix(grass,foliage*float3(.74f,.82f,.75f),bed);
        rgb*=1.f-.46f*fence;
        // The surveyed garden supplies an axis and width. Give the
        // planted margin a raised, broken profile distinct from flat turf.
        float growth=.27f+.15f*seed+.09f*sin(xy.x*3.23f+seed)+.21f*(foliage.g-.4f);
        profile=float4(0,0,bed,mix(.029f,growth,bed)/.60f);
        a*=type<-.5f?.68f:.84f;
    }else{
        bool gravel=(type<1.5f&&seed<.68f)||(type>2.5f&&seed<.24f);
        float3 base=gravel?float3(.56f,.513f,.447f):float3(.62f,.582f,.521f);
        float3 ref=gravel?float3(144,126,102):float3(150,137,118);
        float3 t=settlement::sampleGarden(sheet,gravel?float2(0,1):float2(1,0),local,gravel?4.4f:3.8f,.155f);
        rgb=(base+(t-ref/255.f)*.89f)*(.78f+.37f*seed);
        rgb*=.75f+.25f*smoothstep(.02f,.32f,edge);
        float height=gravel?.028f:type<1.5f?.043f:type<2.5f?.112f:.052f;
        profile=float4(gravel?0.f:1.f,gravel?1.f:0.f,0.f,height/.60f);
        a*=type<1.5f?.79f:.9f;
    }
    float edgeWeight=smoothstep(.0f,.20f,edge);
    return {float4(rgb*a,a),profile*edgeWeight};
}


// A pair contains direct and diffuse coverage. Fade in the receiver's
// world coordinates, never at a tile rebuild or when the head turns.
inline float2 addShelter(float2 base,float2 extra,int band,float d2,float scale){
    return base+(1.f-base)*extra*elements::arrival(band,d2,scale);
}
inline float2 canopyLight(float2 p,float d,float foot,float scale,constant float4* bake,
                          texture2d<float> fine,texture2d<float> broad){
    float farFade=min(1400.f,2740.f*scale);
    if(d>=farFade||bake[0].z==0.f)return 0.f;
    float mixFar=smoothstep(138.f,218.f,d);
    float2 nearA=0.f,farA=0.f;
    if(mixFar<1.f){
        float2 uv=(p-bake[0].xy)*float2(1,-1)*bake[0].z+.5f;
        float mip=clamp(log2(max(1.f,foot/bake[0].w))+.58f,.58f,4.f);
        nearA=fine.sample(leaves,uv,level(mip)).rg;
        // Reuse the same sample if the skylight is already soft enough.
        float soft=log2(1.25f/bake[0].w);
        if(soft>mip)nearA.y=fine.sample(leaves,uv,level(soft)).g;
    }
    if(mixFar>0.f){
        float2 offset=(p-bake[1].xy)*float2(1,-1);
        float2 uv=(offset*bake[1].z+.5f)*float2(1.f,2.f/3.f);
        float mip=clamp(log2(max(1.f,foot/bake[1].w)),0.f,4.f);
        float4 main=broad.sample(leaves,uv,level(mip));
        farA=addShelter(main.rg,main.ba,5,d*d,scale);
        // The two short-range squares are stored side by side at 2 m.
        // Their guard bands include the maximum snap and mip footprint.
        if(d<715.f){
            float2 sub=(offset/2048.f+.5f)*float2(.5f,1.f/3.f)+float2(0,2.f/3.f);
            float lod=clamp(log2(max(1.f,foot*.5f)),0.f,4.f);
            float regionWeight=elements::arrival(2,d*d,scale);
            if(regionWeight>0.f){
                float2 regional=broad.sample(leaves,sub+float2(.5f,0),level(lod)).rg;
                farA+=(1.f-farA)*regional*regionWeight;
            }
            if(d<620.f){
                float a=elements::arrival(6,d*d,scale),b=elements::arrival(7,d*d,scale);
                if(a>0.f||b>0.f){
                    float4 home=broad.sample(leaves,sub,level(lod));
                    farA+=(1.f-farA)*home.rg*a;
                    farA+=(1.f-farA)*home.ba*b;
                }
            }
        }
    }
    return mix(nearA,farA,mixFar)*(1.f-smoothstep(min(840.f,.60f*farFade),farFade,d));
}


// Launch-line finishes. q is measured in metres, right / forward / up
// on the original vehicle. The three taps share the existing tiled noise.
// Use the projected footprint for both the texture levels and the fade of
// small analytic marks. Optical zoom therefore resolves the same marks.
inline float wearBand(float offset,float radius){
    return 1.f-smoothstep(.16f*radius,radius,abs(offset));
}
inline float launchFinish(thread float3& colour,float3 q,uint code,float foot,texture2d<float> detailMap){
    float visible=1.f-smoothstep(.058f,.238f,foot);
    if(visible<=0.f)return 0.f;
    uint use=code&7u;
    float seed=float(code>>3);
    float2 shift=seed*float2(.61803f,.36241f);
    float x=abs(q.x),y=q.y,z=q.z;
    float2 uv=(use==1u?float2(q.x+.67f*z,y-.59f*z):float2(y-.84f*q.x,z+.58f*q.x+.1f*y))+shift;
    float2 wash=use==1u?float2(q.x+.76f*z,.13f*y):float2(y+.77f*q.x,.094f*z);
    float lod=log2(max(.01f,512.f*foot));
    float3 patch=detailMap.sample(tiles,uv*.25f,level(max(0.f,lod-2.f))).rgb-.5f;
    float3 grit=detailMap.sample(tiles,uv*2.f,level(max(0.f,lod+1.f))).rgb-.5f;
    float3 flow=detailMap.sample(tiles,wash+shift,level(max(0.f,lod))).rgb-.5f;
    float close=1.f-smoothstep(.005f,.045f,foot);
    float fleck=smoothstep(.145f,.371f,grit.b+.27f*patch.r)*close;
    float mottling=saturate(.55f+1.78f*patch.r+.63f*grit.r);
    float streak=smoothstep(.041f,.32f,flow.r+.25f*flow.g);
    float soil=0.f,rub=0.f,stain=0.f,scrape=0.f;
    if(use==1u){
        // DR400. Carbon trails run aft from the paired stacks. Boot
        // scuffs stay around the non-slip walks, insect marks on the
        // rounded leading edge, and grease near the hinges and tow eye.
        float aft=1.54f-y;
        float exhaust=wearBand(x-.19f,.08f+.036f*max(0.f,aft))*
            smoothstep(0.f,.42f,aft)*(1.f-smoothstep(.8f,4.4f,aft))*(1.f-smoothstep(-.49f,-.32f,z));
        float span=saturate((x-2.74f)/1.62f),tip=saturate((x-4.266f)/.094f);
        float leading=.817f-.201f*span-.139f*tip*tip;
        float hinge=-.504f+.442f*span+.056f*tip*tip;
        float wing=smoothstep(.49f,.64f,x)*wearBand(y,1.84f);
        float deck=smoothstep(-.426f,-.384f,z)*(1.f-smoothstep(-.252f,-.222f,z));
        float scuff=wearBand(x-.652f,.31f)*wearBand(y+.21f,.74f)*deck;
        float latch=wearBand(y+.273f,.184f)*wearBand(z+.11f,.094f)*smoothstep(.49f,.532f,x);
        float walk=wearBand(abs(x-.657f)-.126f,.021f)*wearBand(y+.12f,.61f);
        float fitting=wearBand(length(float2(x-1.283f,y-.13f))-.054f,.028f)*smoothstep(-.35f,-.30f,z);
        float cowl=wearBand(y-1.236f,.046f)+wearBand(z-.055f,.038f)*smoothstep(1.15f,1.34f,y);
        float rudder=wearBand(y+4.03f+.185f*z,.044f)*smoothstep(-.08f,.07f,z);
        float tab=wearBand(y+4.152f,.058f)*(1.f-smoothstep(.96f,1.04f,x))*wearBand(z-.051f,.19f);
        soil=.39f*scuff+.45f*(1.f-smoothstep(-1.03f,-.69f,z));
        rub=.97f*scuff+.32f*latch+.28f*cowl+.24f*wearBand(y+4.50f,.25f)*wearBand(z+.15f,.135f);
        scrape=.58f*walk*scuff;
        stain=exhaust*(.23f+.23f*streak)+.108f*cowl+.147f*rudder+.109f*tab+.167f*fitting+
            wing*(.135f*wearBand(y-hinge,.065f)+(.055f+.6f*fleck)*wearBand(y-leading,.049f));
    }else{
        // Damp grass and fine soil are thrown onto the sills and aft
        // of the arches. The trailer picks up less spray than the carts.
        bool cart=use==3u,office=use==4u;
        float axle=cart?.955f:office?(y>0.f?2.56f:2.75f):(y>0.f?1.74f:1.345f);
        float behind=(y>0.f?axle:-axle)-y;
        float radius=cart?.315f:office?.34f:.449f;
        float arch=wearBand(length(float2(behind,z-radius))-radius,.116f);
        float fan=wearBand(behind-.67f,.63f)*wearBand(z-.453f,.42f);
        float low=1.f-smoothstep(.14f,cart?.77f:1.04f,z+.26f*patch.r);
        soil=(office?.33f:cart?.63f:.49f)*(low+.61f*fan+.36f*arch);
        if(office){
            // Water tracks from the drip rail and both corners of the
            // rear window. The step nosings carry lighter, worn edges.
            float sill=wearBand(abs(y+1.899f)-.573f,.049f)*(1.f-smoothstep(1.73f,1.81f,z));
            float gutter=wearBand(z-2.713f,.42f)+wearBand(z-3.642f,.24f);
            float jamb=wearBand(abs(y-.018f)-.46f,.064f);
            stain=.115f*sill*wearBand(z-1.706f,.78f)+(.06f+.11f*streak)*gutter+
                  .054f*jamb+.11f*streak*wearBand(z-1.83f,1.23f);
            rub=.82f*smoothstep(1.21f,1.41f,x)*low+.32f*jamb;
        }else if(cart){
            float tray=smoothstep(.32f,.49f,-y);
            rub=tray*(.81f*wearBand(z-.998f,.062f)+.69f*wearBand(z-.76f,.044f))+
                .93f*wearBand(z-.31f,.078f)*wearBand(y-.27f,.46f);
            stain=.092f*tray*streak+.076f*arch;
        }else{
            float bed=smoothstep(.066f,.23f,-y);
            float handle=wearBand(abs(y-.234f)-.09f,.043f)*wearBand(z-1.06f,.32f);
            float rail=wearBand(z-1.29f+.015f*(y+1.21f),.054f)*bed;
            scrape=.54f*wearBand(z-.473f-.017f*y,.009f)*wearBand(y-.41f,.58f)+
                   .63f*wearBand(z-1.272f+.014f*y,.007f)*bed;
            rub=.79f*rail+.64f*wearBand(z-.438f,.054f)+.47f*handle;
            stain=.072f*arch+.136f*handle+.056f*streak*(bed+low)+.078f*rail;
        }
    }
    float dust=saturate(soil*(.29f+.58f*mottling+.33f*fleck));
    float wear=saturate(rub*(.19f*mottling+.48f*fleck+.16f*streak)+scrape*close*mottling);
    float peak=max(colour.r,max(colour.g,colour.b));
    float open=saturate(3.3f*peak);
    float3 used=mix(colour,float3(.384f,.321f,.232f)*open,dust);
    used=mix(used,float3(.62f,.60f,.53f)*open,wear);
    float tooth=(.105f*patch.r+.126f*grit.g+.093f*flow.r)*((use==1u?.49f:.71f)+.37f*dust+.37f*rub);
    colour=mix(colour,used*max(.32f,1.f+tooth-stain*(.49f+.82f*mottling)),visible);
    return visible*saturate(.27f+.36f*mottling+.47f*dust+.31f*wear+.33f*stain);
}
// Rough calcareous grassland. Let short runs of grazed turf follow
// the hillside itself. The surface can turn below the flight path,
// so neither the contour nor the strands have a fixed screen axis.
inline float3 scarpMeadow(float3 colour,float3 p,float d,float foot,float rim,
        float fine,float broad,float direct,constant Camera& cam,texture2d<float> hills){
    float zBand=smoothstep(68.f,146.f,p.z)*(1.f-smoothstep(420.f,860.f,d));
    float scale=zBand*(1.f-smoothstep(.54f,1.06f,foot))*smoothstep(.17f,4.15f,rim);
    if(scale<.005f)return colour;
    // The same 5 m height surface as the local sunlight map. Neighbouring
    // samples avoid abrupt boundaries along individual ground triangles.
    float2 centre=cam.hillCentres.xy;
    float2 st=.5f+(p.xy-centre)/3840.f;
    float2 e=float2(10.f/3840.f,0.f);
    float2 hill=float2(hills.sample(skyLayer,st+e,level(0.f)).w-hills.sample(skyLayer,st-e,level(0.f)).w,
                       hills.sample(skyLayer,st+e.yx,level(0.f)).w-hills.sample(skyLayer,st-e.yx,level(0.f)).w)*.05f;
    float steep=dot(hill,hill);
    scale*=smoothstep(.021f,.10f,steep)*(1.f-smoothstep(.68f,1.20f,steep));
    if(scale<.005f)return colour;
    float cover=elements::turfPatch(.051f*p.x-.018f*p.y,.044f*p.y+.023f*p.x);
    float cut=elements::turfPatch(.13f*p.y+.068f*p.x,.025f*p.x-.076f*p.y);
    // Break and branch the runs. A few narrow hoof marks remain visible
    // across the grass, then recede before the texture can shimmer.
    float z=p.z+.85f*(cover-.5f)+.46f*(cut-.5f);
    float step=elements::turfPatch(z*.79f,.052f*p.x-.063f*p.y+.71f*cover);
    float patches=elements::turfPatch(.16f*p.x+.088f*p.y+.55f*cut,.273f*p.y-.129f*p.x-.38f*cover);
    float dry=smoothstep(.31f,.77f,.49f*cover+.33f*patches+.18f*cut);
    float warm=.42f+.44f*cam.breeze.stubble-.29f*cam.breeze.springCover;
    float age=.09f+.54f*dry+.20f*step+.17f*cut;
    float luma=dot(colour,float3(.267f,.662f,.071f));
    // The aerial base carries parcel-scale colour steps even across
    // continuous rough pasture. Keep its brightness and vary the hue
    // with the state of the grass, season and exposure of this bank.
    float3 rubbed=luma*mix(float3(.835f,1.103f,.726f),float3(1.169f,.998f,.701f),saturate(warm*age));
    float3 grass=mix(colour,rubbed,clamp(.26f+.37f*age,.20f,.63f));
    float relief=.162f*(cut-.5f)+.218f*(patches-.5f)+.133f*(step-.5f);
    float light=1.f+relief+.092f*dry*warm;
    float fall=1.f-smoothstep(.12f,.63f,foot);
    if(fall>.001f){
        // The contour supplies direction, never a row spacing.
        float t=elements::turfPatch(.137f*p.x-.099f*p.y+.95f*cut+.73f*patches,
                          2.635f*z+.45f*patches+.53f*step);
        float tread=smoothstep(.718f,.89f,t)*smoothstep(.307f,.612f,cut+.27f*(patches-.5f))*(1.f-smoothstep(.053f,.26f,foot));
        float tuft=elements::turfPatch(1.063f*p.x-.339f*p.y,.613f*p.y+.457f*p.x);
        float broken=.54f*(tuft-.5f)+.46f*(fine-.5f);
        light+=fall*(.309f*broken+.052f*(broad-.5f)+.056f*tread);
        grass+=float3(.066f,.061f,.044f)*tread*fall;
        float oblique=1.f-saturate(abs(dot(cam.sun.xy,hill)*rsqrt(max(.01f,steep))));
        float shoulder=smoothstep(.57f,.82f,tuft)*(.46f+.54f*dry);
        grass+=float3(1.f,.882f,.531f)*(.071f*direct+.017f)*fall*shoulder*(.57f+.86f*oblique);
    }
    return mix(colour,grass*light,scale);
}
// A road on an XC page must use the same resident pair of seasonal
// observations as the terrain directly under it.
template<TerrainArea terrainArea>
inline float3 surveyColour(float3 p,float2 gradX,float2 gradY,constant Camera& cam,
                           texture2d<float> regional,texture2d_array<float> country,
                           texture2d<float> xcFar,constant int2* cells){
    float2 wideUV=atlasUV(p.xy);
    float2 footprint=float2(1.f/108000.f,-1.f/47200.f);
    float border=terrainArea==EastTerrain?0.f:rimWeight(p.xy);
    float3 base=0.f;
    if(border<1.f)base=regional.sample(terrainSampler,wideUV,gradient2d(gradX*footprint,gradY*footprint)).rgb;
    if(terrainArea==AllTerrain&&cam.breeze.springCover>.001f&&p.x> -41000.f&&p.x< -27400.f&&p.y>30500.f&&p.y<40300.f){
        float2 src=float2(40300.f-p.y,p.x+41000.f)*.1f;
        float stripe=floor(src.y/680.f);
        float2 pos=float2(8780.f+1020.f*stripe,4020.f-680.f*stripe)+src;
        float2 scale=1.f/float2(10800.f,4720.f);
        float2 tx=float2(-gradX.y,gradX.x)*.1f*scale,ty=float2(-gradY.y,gradY.x)*.1f*scale;
        float3 spring=regional.sample(terrainSampler,pos*scale,gradient2d(tx,ty)).rgb;
        // May is the greener observation. Retain some late-season
        // grain and bare soil, particularly in early spring.
        float2 edgeDistance=min(src,float2(980.f,1360.f)-src);
        base=mix(base,spring,.855f*cam.breeze.springCover*smoothstep(0.f,34.f,min(edgeDistance.x,edgeDistance.y)));
    }
    if(border>0.f){
        // The legacy atlas is authoritative in the Downs and Lasham.
        // Outside it, both seasons share the same 4x4 residency map.
        float2 position=(p.xy-xcSW)/12000.f;
        int2 ij=int2(floor(position));
        int layer=(ij.x&3)+4*(ij.y&3);
        float3 extra;
        if(all(cells[layer]==ij)){
            float2 st=(fract(position)*1200.f+4.f)/1208.f;
            st.y=1.f-st.y;
            float2 du=gradX*float2(1,-1)/12080.f,dv=gradY*float2(1,-1)/12080.f;
            extra=country.sample(terrainSampler,st,uint(layer*2),gradient2d(du,dv)).rgb;
            if(cam.breeze.springCover>.001f){
                float3 spring=country.sample(terrainSampler,st,uint(layer*2+1),gradient2d(du,dv)).rgb;
                extra=mix(extra,spring,.855f*cam.breeze.springCover);
            }
        }else{
            float2 sc=float2(1,-1)/float2(648000.f,1020000.f);
            float2 st=(p.xy-float2(-438000.f,907800.f))*sc;
            extra=xcFar.sample(terrainSampler,st,gradient2d(gradX*sc,gradY*sc)).rgb;
        }
        base=mix(base,extra,border);
    }
    return base;
}
// Open Sky ground colour. Texture A holds a ground material code or a
// height, in 20 cm steps above 16. Never interpolate the material code.
namespace vista {
constexpr sampler landscapeFilter(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear);
struct Print{
    float3 colour;
    float confidence;
    float building;
    float shade;
    uint kind;
};
inline Print blank(){return {float3(0.f),0.f,0.f,0.f,0u};}
inline float cast(texture2d_array<float> page,float2 uv,uint slot,float levelHint){
    float channel=page.sample(skyLayer,uv,slot,level(levelHint)).a;
    return max(0.f,channel*51.f-3.2f);
}
template<bool close>
inline Print pane(float2 xy,float2 dx,float2 dy,float d,float span,float beam,
           constant Camera& cam,texture2d_array<float> page,constant int4* panels){
    constexpr int columns=close?3:4;
    constexpr float step=close?3000.f:6000.f;
    constexpr float scale=close?1.f:3.f;
    constexpr float width=close?3072.f:2048.f;
    constexpr float gutter=close?36.f:24.f;
    float2 grid=(xy-gbSW)/step;
    if(any(grid<0.f))return blank();
    int2 ij=int2(floor(grid));
    int k=ij.x%columns+columns*(ij.y%columns);
    int4 info=panels[(close?16:0)+k];
    if(any(info.xy!=ij)||info.w<=0)return blank();
    float2 t=fract(grid);
    float2 st=(t*(width-2*gutter)+gutter)/width;
    st.y=1.f-st.y;
    float border=1.f;
    if((info.z&1)==0)border=min(border,t.x);
    if((info.z&2)==0)border=min(border,1.f-t.x);
    if((info.z&4)==0)border=min(border,t.y);
    if((info.z&8)==0)border=min(border,1.f-t.y);
    float w=smoothstep(.0f,close?.053f:.074f,border)*smoothstep(0.f,1000.f,float(info.w));
    w*=1.f-smoothstep(close?2350.f:7300.f,close?2995.f:8980.f,span);
    if(w<.001f)return blank();
    float2 du=float2(1,-1)/(scale*width);
    float4 src=page.sample(terrainSampler,st,uint(k),gradient2d(.82f*dx*du,.82f*dy*du));
    uint2 coord=uint2(st*width);
    uint tag=uint(round(255.f*page.read(coord,uint(k),0).a));
    // Height is continuous. Use a slightly wider filter than albedo to
    // prevent sub-pixel trees from casting flickering one-pixel shadows.
    float h=max(0.f,src.a*51.f-3.2f);
    float crown=smoothstep(.08f,1.84f,h);
    float shade=0.f;
    if(d>620.f&&beam>.018f&&cam.sun.z>.061f){
        float2 dir=du*cam.sun.xy/max(.22f,cam.sun.z);
        float lod=clamp(log2(max(.75f,min(length(dx),length(dy))/scale))*.59f,0.f,2.4f);
        float shortBank=close?cast(page,st+dir*1.14f,k,lod)-1.14f:-4.f;
        float a=cast(page,st+dir*2.6f,k,lod)-2.6f;
        float b=cast(page,st+dir*5.7f,k,lod)-5.7f;
        float c=cast(page,st+dir*9.2f,k,lod)-9.2f;
        float e=cast(page,st+dir*14.7f,k,lod)-14.7f;
        float diff=max(max(a,b),max(c,e))-h;
        float longShade=smoothstep(-.42f,2.72f,diff)*smoothstep(1080.f,1930.f,d);
        float localShade=.69f*smoothstep(-.19f,1.39f,shortBank-h)*smoothstep(620.f,1260.f,d);
        shade=max(longShade,localShade)*smoothstep(.061f,.21f,cam.sun.z);
    }
    // From cross-country height the ground has two strata of detail.
    // Compare the actual albedo with its own coarser levels. This retains
    // the direction of crop rows and the shape of short hedge shadows,
    // without introducing a repeated noise texture or sharpening the haze.
    float3 albedo=src.rgb;
    if(d>650.f&&span<8100.f){
        float footprint=sqrt(max(.25f,abs(dx.x*dy.y-dx.y*dy.x)))/scale;
        float fall=smoothstep(650.f,1370.f,d)*(1.f-smoothstep(5100.f,8100.f,span));
        float lev=clamp(log2(max(1.f,.78f*footprint)),0.f,2.15f);
        float3 mid=page.sample(landscapeFilter,st,uint(k),level(lev+1.28f)).rgb;
        float3 broad=page.sample(landscapeFilter,st,uint(k),level(lev+2.95f)).rgb;
        constexpr float3 weights=float3(.25f,.64f,.11f);
        float core=dot(src.rgb-mid,weights);
        float local=dot(mid-broad,weights);
        // Limit the light fringe along a white roof or a chalk face.
        float amplitude=.048f+smoothstep(.12f,.42f,dot(albedo,weights))*.051f;
        float relief=(core*.64f+local*.35f);
        float signal=relief*amplitude/(amplitude+abs(relief));
        albedo=clamp(albedo+signal*fall*(close?1.f:.78f),0.f,1.f);
    }
    return {albedo,w,crown,shade,tag};
}
inline Print read(float2 xy,float2 dx,float2 dy,float d,float beam,constant Camera& cam,
             texture2d_array<float> wide,texture2d_array<float> high,constant int4* panels,
             texture2d_array<float> country,constant int2* cells){
    float span=length(xy-cam.eye.xy);
    if(span>8980.f)return blank();
    Print result=blank();
    if(span<2995.f)result=pane<true>(xy,dx,dy,d,span,beam,cam,high,panels);
    if(result.confidence<.999f){
        auto base=pane<false>(xy,dx,dy,d,span,beam,cam,wide,panels);
        float weight=base.confidence*(1.f-result.confidence);
        float total=weight+result.confidence;
        if(total<.001f)return blank();
        if(weight>result.confidence)result.kind=base.kind;
        float b=weight/total;
        result.colour=mix(result.colour,base.colour,b);
        result.building=mix(result.building,base.building,b);
        result.shade=mix(result.shade,base.shade,b);
        result.confidence=total;
    }
    // Carry only the observed change of season onto the new surface.
    // Buildings, hardstanding, gravel, water and permanent tracks keep
    // their own colours. The new crop detail remains anchored in metres.
    if(cam.breeze.springCover>.001f){
        bool harvest=result.kind<=1u||result.kind==13u;
        float3 delta=float3(0.f);
        if(harvest){
            float2 p=(xy-xcSW)/12000.f;
            int2 id=int2(floor(p));
            int k=(id.x&3)+4*(id.y&3);
            if(all(cells[k]==id)){
                float2 t=(fract(p)*1200.f+4.f)/1208.f;
                t.y=1.f-t.y;
                float3 a=country.sample(skyLayer,t,uint(2*k),level(0.f)).rgb;
                float3 b=country.sample(skyLayer,t,uint(2*k+1),level(0.f)).rgb;
                delta=clamp(b-a,-.38f,.34f);
            }else{
                float green=smoothstep(.018f,.21f,result.colour.g-result.colour.b);
                delta=float3(-.028f,.026f,-.004f)*green;
            }
        }
        result.colour=clamp(result.colour+.79f*cam.breeze.springCover*delta,0.f,1.f);
    }
    result.colour*=1.f-float3(.34f,.296f,.225f)*result.shade*beam;
    return result;
}
// A two-metre ground cell can take a large bite out of a narrow paved
// strip. Resolve the edge against surveyed geometry at fragment scale.
// Measurements only. This pass never invents a stripe or a designator.
inline float4 edgePaint(float2 xy,float2 dx,float2 dy,float d,float3 painted,Print source,
                   constant int4* panels,texture2d_array<float> high,texture2d<float> detail){
    int count=panels[25].x;
    if(count<1||d>2020.f)return float4(painted,0.f);
    float range=3.5f,across=0.f;
    float2 offset=0.f;
    float concrete=0.f;
    for(int j=0;j<count;++j){
        float4 line=as_type<float4>(panels[26+2*j]);
        float4 prop=as_type<float4>(panels[27+2*j]);
        float2 v=xy-line.xy,u=line.zw,n=float2(-u.y,u.x);
        float a=dot(v,u),b=dot(v,n);
        float along=abs(a)-prop.x,cross=abs(b)-prop.y;
        if((int(prop.w)&(a<0.f?1:2))!=0)along-=min(1.85f,.16f*prop.x);
        float dist=max(along,cross);
        if(dist<range){
            range=dist;
            offset=along>cross?copysign(1.f,a)*u:copysign(1.f,b)*n;
            concrete=prop.z;
            across=cross;
        }
    }
    if(range>=3.18f)return float4(painted,0.f);
    float footprint=abs(dot(offset,dx))+abs(dot(offset,dy));
    float fade=(1.f-smoothstep(1260.f,2020.f,d))*(1.f-smoothstep(1.88f,4.3f,footprint));
    float width=clamp(.58f*footprint+.047f,.065f,1.34f);
    float keep=1.f-smoothstep(-width,width,range);
    float3 sides=painted;
    if(keep<.999f){
        float2 q=xy+offset*(3.22f-range);
        float2 grid=(q-gbSW)/3000.f;
        int2 ij=int2(floor(grid));
        if(all(ij>=0)){
            int k=ij.x%3+3*(ij.y%3);
            if(all(panels[k+16].xy==ij)){
                float2 uv=(fract(grid)*3000.f+36.f)/3072.f;
                uv.y=1.f-uv.y;
                uint tag=uint(round(255.f*high.read(uint2(uv*3072.f),uint(k),0).a));
                if(tag==5u||tag==9u||tag==0u||tag==1u){
                    float3 turf=high.sample(skyLayer,uv,uint(k),level(.33f)).rgb;
                    sides=mix(turf,painted,smoothstep(.76f,2.16f,range));
                }else if(tag==6u)fade*=.16f;
            }
        }
    }
    float2 at=xy*.053f;
    float noise=detail.sample(tiles,at,gradient2d(dx*.053f,dy*.053f)).r-.5f;
    float shade=mix(.359f,.542f,concrete)+noise*.102f;
    float wear=.022f*(1.f-smoothstep(.026f,.43f,abs(across+.19f)));
    float3 deck=float3(shade+.012f,shade+.007f,shade-.009f)+wear;
    if(source.kind==6u&&range<0.f){
        float strength=max(smoothstep(0.f,1.6f,-range)*.52f,smoothstep(.656f,.784f,painted.g));
        deck=mix(deck,painted,strength);
    }
    return float4(mix(painted,mix(sides,deck,keep),fade),fade*(1.f-smoothstep(1.49f,3.18f,range)));
}
// A mapped strand is not the seabed. It is the band between high and low
// water. Use those two contours to place the breakers, and use the actual
// fine terrain water mask to decide which part the pilot can see under water.
inline float bell(float x,float a,float b,float f){
    return smoothstep(a-f,a,x)*(1.f-smoothstep(b,b+f,x));
}
struct CoastRock{
    float3 pigment;
    float chalk,slip,angle,dip;
};
inline CoastRock stone(float2 m){
    float e=m.x,n=m.y;
    // The island and Purbeck share the folded chalk ridge. Below the
    // ridge the bedding in the Jurassic limestone turns steeply seaward.
    float purbeck=bell(e,365100.f,407020.f,3100.f)*bell(n,73700.f,84200.f,1450.f);
    float back=bell(e,376150.f,385470.f,2300.f)*bell(n,79500.f,82420.f,460.f);
    float east=bell(e,403060.f,406090.f,1560.f)*bell(n,81325.f,83625.f,860.f);
    float island=bell(e,428010.f,469900.f,1220.f)*bell(n,72400.f,92900.f,1740.f);
    float downs=bell(e,427010.f,435000.f,1000.f)*bell(n,85000.f,86750.f,700.f);
    float culver=bell(e,463800.f,466920.f,650.f)*bell(n,84800.f,86900.f,830.f);
    float sussex=bell(e,533030.f,560370.f,1450.f)*bell(n,95500.f,104710.f,3000.f);
    float kent=bell(e,625100.f,640700.f,1250.f)*bell(n,133800.f,147300.f,2400.f);
    float door=bell(e,379345.f,382530.f,425.f)*bell(n,79510.f,79978.f+230.f*bell(e,379200.f,381720.f,240.f),67.f);
    float chalk=saturate((back*(1.f-door))+east+downs+culver+sussex+kent);
    float shale=bell(e,387310.f,394100.f,1560.f)*purbeck;
    float welsh=bell(e,200000.f,261600.f,9000.f)*bell(n,321300.f,385000.f,10300.f);
    float isleSand=bell(e,434680.f,439480.f,1250.f)*island;
    float3 base=mix(float3(.538f,.482f,.428f),float3(.475f,.461f,.441f),welsh);
    base=mix(base,float3(.678f,.612f,.515f),purbeck);
    base=mix(base,float3(.659f,.518f,.376f),island);
    base=mix(base,float3(.806f,.625f,.403f),isleSand);
    base=mix(base,float3(.421f,.385f,.35f),shale);
    float dip=mix(.036f,.204f*back-.071f*east,purbeck);
    float axis=clamp(east+.81f*welsh,0.f,1.f);
    return {mix(base,float3(.969f,.959f,.904f),chalk),chalk,shale,axis,dip};
}
// Profile in a vertical plane. Keep the joint layout continuous round
// corners by blending two stable projections instead of following each
// triangle's normal. Small breaks in the face remain below the turf lip.
inline float3 cliffColour(float3 p,float2 wall,float pixel,float exposure,float broad,float grit,
                          constant Camera& cam,texture2d<float> detail,bool fine,CoastRock strata){
    float normalW=smoothstep(.29f,.89f,abs(wall.x)/max(.01f,length(wall)));
    float2 pos=p.xy;
    float z=p.z;
    float x=pos.x+.31f*pos.y,y=pos.y-.39f*pos.x;
    float levelHint=clamp(log2(max(1.f,pixel*10.72f)),0.f,7.f);
    float2 v=float2(.0177f*x,.011f*z),u=float2(.0177f*y,.011f*z);
    float3 flecks=mix(detail.sample(tiles,v,level(levelHint)).rgb,detail.sample(tiles,u,level(levelHint)).rgb,normalW)-.5f;
    float line=mix(x,y,strata.angle);
    float haze=elements::turfPatch(.0131f*line,.023f*z);
    float3 warm=chalkFace(line,z,wall,pixel,cam.sun.xyz,flecks,grit,exposure,fine);
    float3 colour=warm*strata.pigment;
    float course=z+strata.dip*line+2.64f*(broad-.5f)+.62f*haze+.105f*flecks.y;
    float groove=mix(elements::turfPatch(.048f*x-.057f*z,.92f*course),
                     elements::turfPatch(.052f*y-.039f*z,.83f*course),normalW);
    float fault=elements::turfPatch(.21f*line-.024f*z,z*.048f);
    float steep=smoothstep(.45f,.73f,.66f*groove+.34f*fault+.07f*flecks.b);
    float joints=1.f-smoothstep(.014f,.053f,abs(fault+.072f*(groove-.5f)+.16f*flecks.y-.49f));
    float scale=(1.f-smoothstep(.36f,1.86f,pixel))*(1.f-.75f*strata.chalk);
    colour*=1.f+(.26f*(groove-.51f)+.25f*flecks.x-.23f*joints-.047f*steep)*scale;
    float ochre=smoothstep(.49f,.73f,.39f*haze+.41f*broad+.2f*fault+.23f*grit);
    colour+=float3(.055f,.009f,-.049f)*ochre;
    // Algal staining and dark, narrow tide cracks in the sea-sprayed foot.
    float damp=1.f-smoothstep(.64f+1.17f*fault,3.12f+1.46f*haze,z+.73f*grit+.69f*flecks.y);
    colour*=mix(float3(1.f),float3(.53f,.546f,.521f),damp*(.78f+.22f*steep));
    return colour;
}
inline float3 littoral(float3 colour,float3 p,float2 wall,float3 plane,float d,float pixel,float bank,float salt,
                   float path,float sun,constant Camera& cam,texture2d<float> detail,bool fine,
                   texture2d_array<float> coast,constant int4* panels){
    float2 grid=(p.xy-gbSW)/6000.f;
    if(any(grid<0.f))return colour;
    int2 ij=int2(floor(grid));
    int k=ij.x%4+4*(ij.y%4);
    int4 info=panels[k];
    if(any(ij!=info.xy)||!(info.z&16))return colour;
    float2 t=fract(grid),st=(t*1000.f+12.f)/1024.f;st.y=1.f-st.y;
    float4 layer=coast.sample(skyLayer,st,k,level(0.f));
    float high=layer.r*255.f-128.f,low=layer.g*255.f-128.f,proof=layer.b;
    if(low<=-126.9f||(high>126.9f&&proof<.01f))return colour;
    float border=1.f;
    if((info.z&1)==0)border=min(border,t.x);
    if((info.z&2)==0)border=min(border,1.f-t.x);
    if((info.z&4)==0)border=min(border,t.y);
    if((info.z&8)==0)border=min(border,1.f-t.y);
    float w=smoothstep(0.f,1000.f,float(info.w))*smoothstep(0.f,.034f,border)
              *(1.f-smoothstep(5350.f,7120.f,d))*smoothstep(-126.8f,-89.f,low);
    if(w<.001f)return colour;
    uint code=uint(round(coast.read(uint2(st*1024.f),uint(k),0).a*255.f));
    bool crest=code>16u;
    float peak=max(0.f,layer.a*255.f-16.f);
    if(crest)code=4u;
    float2 q=p.xy;
    float z=p.z;
    float tiltMesh=length(plane.xy)*rsqrt(max(dot(plane,plane),1.e-18f));
    float slope=length(wall);
    // The normals interpolated on a sharp crest can point straight up
    // halfway down a near-vertical triangle. Limit grass by the true plane.
    float projection=smoothstep(.603f,.936f,tiltMesh);
    if(plane.z<0.f)plane=-plane;
    float2 planeXY=plane.xy*rsqrt(max(dot(plane,plane),1.e-18f));
    wall=mix(wall,planeXY,projection*max(0.f,1.f-slope));
    slope=max(slope,tiltMesh*projection);
    if(code==6u||code==8u||code==7u){
        if(slope<.735f||proof<.39f)return colour;
    }
    float shoreLine=high<0.f?mix(high,low,.46f):high;
    float broad=elements::turfPatch(.025f*q.x+.009f*q.y,.017f*q.y-.0025f*q.x);
    float grain=detail.sample(tiles,q*.043f,level(clamp(log2(max(1.f,pixel*21.f)),0.f,7.f))).r-.5f;
    float seams=elements::turfPatch(.163f*q.x,.14f*q.y);
    float grit=.63f*grain+.331f*(seams-.5f);
    CoastRock strata=stone(q+float2(502000.f,108000.f));
    float3 original=colour;
    float tilt=slope+.131f*(broad-.5f)+.17f*grit;
    float fresh=smoothstep(.51f,.81f,tilt+strata.chalk*.105f);
    float exposed=smoothstep(.127f,.51f,proof);
    float face=fresh*max(exposed,smoothstep(.67f,.89f,tilt)*(1.f-smoothstep(81.f,118.f,high)));
    if(crest&&peak>7.f&&proof>.19f){
        float drop=peak-z+.28f*(broad-.5f)+.51f*grit;
        // Gravity keeps the turf fringe close to the crown. On high
        // sea cliffs the steep planes are white down to the splash line.
        float ledge=smoothstep(.59f,.797f,tiltMesh)*exposed;
        float limit=mix(2.8f,1.24f,strata.chalk);
        face=max(face,ledge*smoothstep(limit*.34f,limit,drop)*smoothstep(.3f,.62f,slope+.17f));
    }
    face*=smoothstep(.025f,.87f,z+.096f*grit);
    // The OS beach polygons include chalk landslips and grass on narrow
    // cliff tops. Fade inland according to the measured slope and height.
    if(z>2.9f&&z<187.f&&face<.997f&&high<126.f&&code!=3u&&code!=6u&&code!=8u&&code!=7u){
        float vegetation=smoothstep(.089f,.54f,proof)*(1.f-smoothstep(.61f,.812f,tilt));
        float cap=smoothstep(3.7f,8.1f,z+1.69f*grit)*(1.f-smoothstep(57.f,124.f,high));
        float spray=elements::turfPatch(.076f*q.x+.093f*q.y,.172f*q.y);
        float gorse=smoothstep(.598f,.826f,.62f*broad+.38f*spray+.28f*grit);
        float3 turf=mix(float3(.411f,.461f,.248f),float3(.208f,.242f,.122f),gorse);
        turf+=float3(.174f,.158f,.115f)*(.58f*(spray-.5f)+.47f*(seams-.5f)+grit+.22f*(broad-.5f));
        float sand=smoothstep(.35f,.526f,colour.r)*smoothstep(-.034f,.083f,colour.r-colour.g+.062f);
        float keep=1.f-smoothstep(1.f,42.f,path);
        colour=mix(colour,turf,cap*vegetation*keep*(.287f+.654f*sand));
    }
    if(z<8.5f&&high<91.f&&code!=6u&&code!=8u&&code!=7u){
        float open=1.f-smoothstep(2.f,9.f+12.f*proof,high);
        if(bank< -.76f&&z<.135f&&onSurvey(q)&&d<2260.f)open=max(open,1.f-smoothstep(6.f,26.f,high));
        float coastWet=max(salt,smoothstep(.51f,.966f,open)*(1.f-smoothstep(-.1f,.85f,z)));
        float near=1.f-smoothstep(1700.f,2570.f,d);
        if(!onSurvey(q))near=0.f;
        float edge=mix(shoreLine,bank,near*(1.f-smoothstep(17.f,31.f,abs(bank))));
        float below=1.f-smoothstep(.52f,1.85f,z);
        float water=saturate(coastWet*below);
        float substrate=code==4u?1.f:proof;
        float spray=elements::turfPatch(.065f*q.x-.016f*q.y,.072f*q.y);
        float sunlit=.71f+.29f*sun;
        if(water<.999f){
            float vigour=smoothstep(.08f,.76f,substrate+.17f*grit);
            float beach=code==1u||code==2u?.995f:code==3u?.753f:code==9u?.927f:.646f;
            float land=1.f-smoothstep(2.81f,6.91f,z-.96f*grit-.76f*spray);
            float dry=1.f-smoothstep(4.f,code==1u?68.f:35.f,high-.84f*grit-1.48f*spray);
            float bankSide=1.f-smoothstep(.32f,.69f,tilt);
            float pale=elements::turfPatch(.0741f*q.x,.0183f*q.y);
            float3 sand=code==2u?float3(.611f,.561f,.477f):code==3u?float3(.376f,.355f,.278f):float3(.756f,.69f,.549f);
            if(code!=3u){
                float3 chips=mix(float3(.392f,.353f,.291f),float3(.701f,.678f,.621f),strata.chalk);
                sand=mix(sand,chips,clamp(vigour*(.62f+.5f*spray),0.f,1.f));
            }
            float wet=(1.f-smoothstep(-1.f,4.f,high+5.f*(broad-.5f)+grit))*.58f+
                       .4f*(1.f-smoothstep(.35f,2.12f,z+grit));
            float row=sin(.883f*high+.135f*low+5.f*spray+1.56f*broad)*.026f;
            sand+=float3(.993f,.975f,.971f)*(.147f*(pale-.5f)+.073f*(broad-.5f)+.369f*grit+row);
            sand*=float3(1.f)-float3(.354f,.303f,.241f)*wet;
            float pass=1.f-smoothstep(1.f,23.f,path);
            colour=mix(colour,sand*sunlit,beach*land*dry*bankSide*pass*(1.f-water));
        }
        if(water>.001f&&open>.001f){
            float reach=1.f-smoothstep(2.f,112.f,-low+23.f*(broad-.5f)+13.f*(spray-.5f));
            float lee=elements::turfPatch(.018f*q.x+.016f*q.y,.0043f*q.y-.0027f*q.x);
            float green=saturate(.39f+.44f*strata.chalk+.37f*spray+.36f*(lee-.5f));
            float3 lagoon=colour;
            if(salt<.99f){
                float glint=0.f;
                float3 sea=channelSurface(q,(p-cam.eye.xyz)/max(d,.01f),pixel, cam,detail,glint);
                lagoon=mix(sea,lagoon,salt);
            }
            float3 tint=mix(float3(.038f,.05f,.012f),float3(-.009f,.132f,.084f),green);
            if(code==3u)tint=float3(.051f,.058f,.017f);
            lagoon+=reach*(tint+.12f*(broad-.5f)+.063f*(lee-.5f)+.028f*grain)*sunlit;
            float foam=0.f;
            if(fine&&edge<12.f&&pixel<6.f&&code!=3u){
                float walk=cam.breeze.travel*.246f;
                float range=mix(edge,shoreLine,smoothstep(12.f,32.f,abs(edge)));
                float curl=sin(range*.293f-.312f*walk+q.x*.023f+q.y*.017f+2.17f*lee+.91f*broad);
                float2 wave=q-float2(cam.breeze.east,cam.breeze.north)*walk;
                float2 ripple=detail.sample(tiles,wave*float2(.0153f,.034f),
                         level(clamp(log2(max(1.f,13.f*pixel)),0.f,7.f))).rg-.5f;
                float breakage=elements::turfPatch(.153f*wave.x+.023f*q.y,.204f*wave.y-.052f*range);
                float rush=abs(edge+.82f-1.18f*curl+2.7f*grit+1.84f*ripple.y+1.72f*(spray-.5f));
                float swash=1.f-smoothstep(.04f,2.68f+2.19f*spray+.76f*pixel,rush);
                float surf=smoothstep(.899f,.999f,curl+.081f*grain+.129f*ripple.x)*(1.f-smoothstep(4.f,57.f,-range));
                float cover=smoothstep(.07f,.79f,.55f*breakage+.41f*spray+.31f*grain+.87f*ripple.y);
                float wind=.46f+.54f*saturate(cam.breeze.load);
                foam=(.71f*swash+.51f*surf*(1.f-.91f*swash)*(.2f+.8f*lee))*(.23f+.93f*cover);
                foam*=wind*(1.f-smoothstep(1.f,6.f,pixel));
                lagoon+=reach*(.097f*ripple.x+.131f*(broad-.5f)*(.8f-lee)-.069f*curl*lee);
            }
            lagoon=mix(lagoon,float3(.883f,.931f,.922f)*sunlit,saturate(foam));
            colour=mix(colour,lagoon,open*water);
        }
    }
    if(face>.001f){
        float3 chalk=cliffColour(p,wall,pixel,sun,broad,grit,cam,detail,fine,strata);
        colour=mix(colour,chalk,face);
    }
    return mix(original,colour,w);
}
} // namespace vista

namespace housing {
// A measured door aperture needs only a six-vertex quad. Build the
// panel mouldings in its local frame. Filter them by projected size so
// the door resolves to its own paint colour on a distant village street.
inline float fillet(float2 p,float2 halfSpan,float aa){
    float2 delta=abs(p)-halfSpan;
    return 1.f-smoothstep(-aa,aa,max(delta.x,delta.y));
}
inline float3 entrance(float3 incident,float2 uv,uint code,float mip,
                       float3 dx,float3 dy,float3 ray,float3 sun,float sunlight){
    uint style=(code>>7)&7u, finish=(code>>4)&7u;
    bool doubleLeaf=style==7u;
    bool back=style>=6u;
    // Vary the rear rooms behind the shared door tiles. Roll the
    // frontage within a small palette of joinery and curtain styles.
    uint glassStyle=(finish*3u+((code>>10)&1u)*2u+1u)%7u;
    float3 paint=finish==0u?float3(.315f,.471f,.571f):
        finish==1u?float3(.356f,.506f,.425f):
        finish==2u?float3(.768f,.308f,.221f):
        finish==3u?float3(.334f,.352f,.364f):
        finish==4u?float3(1.157f,1.126f,1.028f):
        finish==5u?float3(.682f,.453f,.277f):
        finish==6u?float3(.594f,.692f,.629f):float3(.314f,.372f,.477f);
    if(back){
        paint=finish==6u?float3(.918f,.958f,.937f):
              finish==2u?float3(.627f,.316f,.246f):
              finish==0u?float3(.457f,.627f,.68f):paint;
    }
    float3 trim=finish==5u?float3(.593f,.397f,.274f):
                finish==3u&&style==3u?paint*1.37f:float3(1.084f,1.078f,1.006f);
    float3 base=incident*(paint*(back?.39f:.71f)+trim*.156f);
    if(mip>5.84f)return base;
    float aa=clamp(.50f*exp2(mip)/517.f,.002f,.066f);
    float2 p=uv;
    if(code&1024u)p.x=1.f-p.x;
    if(doubleLeaf)p.x=1.f-2.f*abs(p.x-.5f);
    float2 t=p-float2(.5f,.479f);
    float jamb=fillet(t,float2(.435f,.442f),aa);
    float shadow=fillet(t,float2(.459f,.451f),aa);
    float3 wood=paint;
    if(finish==5u){
        float tone=sin(p.x*54.f+.55f*cos(p.y*11.f))+.37f*cos(p.x*189.f);
        wood*=1.f+.071f*tone*(1.f-smoothstep(.007f,.033f,aa));
    }
    // Six-panel paintwork, ledged boards, a cottage top light or a
    // large kitchen light. Horizontal glass reflects sky and gardens.
    float2 s=float2(abs(p.x-.5f)-.181f,p.y-.496f);
    bool boards=style==4u;
    float3 colour=wood;
    if(!boards&&!doubleLeaf){
        float v=(s.y<-.217f?-.301f:s.y<.025f?-.089f:.217f);
        float h=s.y<-.217f?.068f:s.y<.025f?.107f:.155f;
        float2 delta=abs(float2(s.x,s.y-v))-float2(.139f,h);
        float edge=max(delta.x*.58f,delta.y);
        float cut=1.f-smoothstep(.005f-aa,.012f+aa,abs(edge));
        colour*=1.f-cut*.39f+(1.f-smoothstep(.0f,.013f+aa,abs(edge+.021f)))*.207f;
    }else if(boards){
        float gap=abs(fract(p.x*7.f)-.5f);
        float nick=1.f-smoothstep(.006f,.037f+4.f*aa,gap);
        colour*=1.f-.319f*nick;
    }
    float light=0.f;
    if(style>0u){
        float top=style==1u?.263f:style==4u?.322f:style==3u?.436f:
                  style==5u?.378f:style==6u?.594f:doubleLeaf?.806f:.44f;
        if(back){
            float h=glassStyle==0u?.42f:glassStyle==1u?.35f:glassStyle==2u?.753f:
                    glassStyle==3u?.605f:glassStyle==4u?.55f:glassStyle==5u?.795f:.451f;
            top=doubleLeaf?(glassStyle==3u?.61f:.806f):h;
        }
        float2 q=p-float2(.5f,.121f);
        q.y-=.5f*(top-.121f);
        float2 span=float2(style==3u?.175f:.346f,.5f*(top-.121f));
        if(style==3u)q.x+=.109f;
        light=fillet(q,span,aa);
        if(style==4u){
            q.y*=2.19f;
            float d=abs(q.x)+abs(q.y);
            light=1.f-smoothstep(.189f-aa,.201f+aa,d);
        }
        bool crossbar=back&&(glassStyle==0u||glassStyle==3u||glassStyle==5u);
        if(style==2u||style==5u||style==1u||crossbar)
            light*=smoothstep(.009f-aa,.027f+aa,abs(q.x));
        if(style==5u||(glassStyle==3u&&back))
            light*=smoothstep(.004f-aa,.017f+aa,abs(q.y));
        if(back&&(glassStyle==5u||glassStyle==1u||(doubleLeaf&&glassStyle==0u)))
            light*=smoothstep(.002f-aa,.013f+aa,abs(fract((q.y+.342f)*4.28f)-.5f)*.233f);
        if(back&&glassStyle==2u)
            light*=smoothstep(.005f-aa,.019f+aa,abs(p.y-.303f));
    }
    float3 n=cross(dx,dy);
    n*=rsqrt(max(1.e-17f,dot(n,n)));
    float3 eye=ray*rsqrt(max(.001f,dot(ray,ray)));
    float3 ref=reflect(eye,n);
    float horizon=ref.z+.077f*sin(13.f*ref.x+8.f*ref.y)+.045f*sin(34.f*ref.y);
    float3 scene=mix(float3(.229f,.27f,.228f),float3(.61f,.714f,.785f),smoothstep(-.14f,.143f,horizon));
    float3 glass=scene*(.465f+.207f*sunlight)+.241f*powr(saturate(dot(ref,sun)),112.f)*sunlight;
    if(back){
        // Light falls across the upper panes. A few kitchens have a
        // blind or net rather than a dark, opaque forest reflection.
        float2 window=uv+float2(dot(float3(n.y,-n.x,0.f),eye),-eye.z)*.06f;
        float sky=1.f-smoothstep(.14f,.43f,window.y);
        float blind=glassStyle==1u?.72f:glassStyle==3u?.334f:glassStyle==6u?.211f:.05f;
        float shade=1.f-smoothstep(blind-.036f-aa,blind+.021f+aa,window.y);
        float ribs=1.f-.15f*cos(78.f*window.y)*(1.f-smoothstep(.012f,.05f,aa));
        float3 room=mix(float3(.094f,.109f,.129f),float3(.193f,.232f,.25f),sky);
        float3 curtain=mix(float3(.448f,.412f,.347f),float3(.356f,.399f,.416f),float(finish&1u));
        glass=mix(glass,mix(room,curtain*ribs,shade),.45f+.27f*shade);
        glass+=float3(.028f,.039f,.054f)*sky;
    }
    float3 result=mix(incident*colour,glass,light);
    float brass=!back?fillet(p-float2(.5f,.549f),float2(.143f,.023f),aa):0.f;
    float2 knob=(p-float2(.858f,.484f))*float2(.48f,1.f);
    brass=max(brass,1.f-smoothstep(.011f,.026f+aa,length(knob)));
    float3 metal=finish<3u?float3(1.043f,.847f,.549f):float3(.612f,.661f,.659f);
    result=mix(result,incident*metal,brass);
    result=mix(incident*trim*(1.f-.611f*shadow),result,jamb);
    result*=.743f+.257f*smoothstep(.033f,.132f,p.y);
    return mix(result,base,smoothstep(3.47f,5.82f,mip));
}
// A small physical layer over the shared window texture. Frame colour is
// keyed to a dwelling. Each room has its own blind or curtain position.
inline float3 aperture(float3 incident,float3 tex,float2 uv,uint code,float mip,
                       float3 dx,float3 dy,float3 ray,float3 sun,float sunlight){
    uint frame=(code>>4)&7u;
    uint furnishing=(code>>7)&3u;
    float style=float((code>>9)&3u)*(1.f/3.f);
    float3 wood=frame==1u?float3(.49f,.59f,.53f):
                frame==2u?float3(.68f,.74f,.69f):
                frame==3u?float3(.68f,.51f,.40f):
                frame==4u?float3(.40f,.43f,.44f):
                frame==5u?float3(.86f,.80f,.67f):
                frame==6u?float3(.373f,.432f,.451f):
                frame==7u?float3(.718f,.736f,.729f):float3(1.04f,1.f,.957f);
    float3 n=cross(dx,dy);
    n*=rsqrt(max(1.e-17f,dot(n,n)));
    float3 eye=ray*rsqrt(max(.01f,dot(ray,ray)));
    if(dot(n,eye)>0.f)n=-n;
    float3 ref=reflect(eye,n);
    float3 lateral=float3(n.y,-n.x,0.f);
    float cosine=saturate(-dot(n,eye));
    float edge=smoothstep(.047f,.121f,min(min(uv.x,1.f-uv.x),min(uv.y,1.f-uv.y)));
    float2 q=uv+.11f*float2(dot(lateral,eye),-eye.z)/max(cosine,.31f);
    float w=exp2(mip)/504.f;
    float pattern=(1.f-smoothstep(.036f,.14f,w));
    float fall=pattern*sin(63.f*q.x+style*4.f+1.7f*q.y);
    float3 curtain=float3(.962f,.871f,.737f);
    float closed=0.f;
    if(furnishing==1u){
        float cut=.263f+.103f*style+.029f*sin(5.f*q.y);
        closed=smoothstep(cut-w-.026f,cut+w+.026f,abs(q.x-.5f));
    }else if(furnishing==2u){
        float cut=.18f+style*.506f;
        closed=1.f-smoothstep(cut-w-.021f,cut+w+.021f,q.y);
        fall=pattern*cos(q.y*104.f);
        curtain=mix(float3(.7f,.729f,.688f),curtain,style);
    }else if(furnishing==3u){
        closed=.57f+.13f*style;
        curtain=float3(.77f,.846f,.821f);
    }
    bool commercial=frame>=6u;
    if(commercial){
        // Cooler interiors with slatted office blinds. Group and floor
        // determine the drop. The light shifts with the observer.
        curtain=mix(float3(.71f,.758f,.757f),float3(.857f,.828f,.75f),style);
        if(furnishing==2u)fall=pattern*cos(q.y*155.f);
    }
    float3 behind=incident*max(tex*.67f,float3(.202f,.223f,.242f));
    behind=mix(behind,incident*curtain*(.836f+.133f*fall),closed*edge);
    // Upright glass reflects sky at shallow eye height, and mainly
    // nearby foliage and roofs when seen from above.
    float horizon=ref.z+.083f*sin(9.f*ref.x+8.f*ref.y)+.036f*sin(38.f*ref.y);
    float3 environment=mix(float3(.273f,.295f,.242f),float3(.739f,.813f,.882f),
                            smoothstep(-.157f,.124f,horizon));
    float grazing=1.f-cosine;
    float fresnel=(commercial?.245f:.13f)+.54f*grazing*grazing*grazing;
    float3 pane=mix(behind,environment*(.77f+.17f*sunlight),fresnel*edge);
    pane+=.34f*powr(saturate(dot(ref,sun)),114.f)*sunlight*edge;
    float bar=smoothstep(.59f,1.57f,tex.g);
    float3 coloured=mix(pane,incident*wood*1.703f,bar);
    // Minified windows resolve to an average tint, avoiding bands of
    // moving, high contrast mullions on distant rows.
    return mix(coloured,incident*mix(float3(.205f,.233f,.258f),wood,.37f),
               smoothstep(4.45f,6.05f,mip));
}
// The tile courses are an atlas repeating every few metres. Age and
// water marks have to follow the individual roof, without a repeat at the
// texture boundary. UV y runs down from the ridge towards the gutter.
inline float3 roofWear(float3 tex,float2 uv,float2 p,uint id,float mip,float dist,float wet){
    float reach=1.f-smoothstep(155.f,515.f,dist);
    if(reach<.002f)return tex;
    float shade=elements::turfPatch(p.x*.086f+.47f,p.y*.086f-.73f);
    float patch=elements::turfPatch(p.x*.684f+.53f*uv.x,p.y*.684f-.81f*uv.y);
    float streak=elements::turfPatch(uv.x*16.3f+shade*1.8f,uv.y*2.173f);
    float clear=1.f-smoothstep(3.9f,5.94f,mip);
    float weather=.59f*patch+.26f*shade+.15f*streak;
    float moss=.68f*smoothstep(.599f,.821f,weather+.079f*smoothstep(-.21f,-.018f,uv.y));
    float chalk=0.f;
    if(clear>.01f){
        float spot=elements::turfPatch(uv.x*71.f+12.f*patch,uv.y*91.f+shade*17.f);
        chalk=clear*smoothstep(.734f,.93f,spot)*smoothstep(.48f,.72f,patch);
        moss*=.65f+.59f*spot;
    }
    float damp=1.f+.093f*(patch-.5f)+.084f*clear*(streak-.5f)-wet*.056f;
    float3 wear=id==5u?float3(.87f,.925f,.738f):float3(.735f,.847f,.751f);
    float3 coat=mix(float3(damp),wear,moss)+chalk*float3(.243f,.235f,.141f);
    return mix(tex,(1.f+.91f*(tex-1.f))*coat,reach);
}
inline float3 coursing(float3 stone,float2 uv,float2 position,float mip){
    // Retain nodules and pale mortar in chalk country. Towards the west
    // and the uplands give exposed stone irregular, roughly level beds.
    float2 km=position*.001f+float2(502.f,108.f);
    float beds=max(1.f-smoothstep(398.f,445.f,km.x),smoothstep(265.f,380.f,km.y));
    beds*=1.f-smoothstep(3.24f,5.53f,mip);
    if(beds<=.001f)return stone;
    float fine=stone.g-.992f;
    float y=uv.y*23.f+.051f*fine;
    float row=floor(y);
    float x=uv.x*(8.49f+6.96f*elements::turfKey(int(row),580))+.46f*row+.031f*fine;
    float off=elements::turfKey(int(floor(x)),int(row));
    float2 f=fract(float2(x,y));float2 g=min(f,1.f-f);
    float l=min(g.x*1.93f,g.y);
    float w=clamp(exp2(mip)*.039f,.021f,.49f);
    float joint=1.f-smoothstep(.052f-w,.052f+w,l);
    float shadow=1.f-smoothstep(.032f-w,.086f+w,abs(f.y-.095f));
    float ridge=.186f*(off-.5f)+.104f*fine+.096f*joint-.098f*shadow;
    float3 face=float3(1.f,.992f,.966f)+ridge*float3(1.04f,1.f,.912f);
    return mix(stone,face,beds*.84f);
}
} // namespace housing

// Open moor, rough grazing and exposed stone. The world-space samples
// never follow the camera. Planar projections on the vertical faces avoid
// stretching the grain into stripes on the steepest parts of a corrie.
namespace upland {
constexpr sampler grain(coord::normalized,address::repeat,filter::linear,mip_filter::linear,max_anisotropy(4));
inline float4 at(texture2d<float> rock,float2 p,float2 dx,float2 dy,float k){
    return rock.sample(grain,p*k,gradient2d(dx*k,dy*k))-.5f;
}
inline float3 weather(float3 rgb,float3 light,float3 p,float2 xy,float d,float3 dx,float3 dy,
               vista::Print cover,float bank,float channel,float road,float beam,float3 sun,
               float wet,float spring,texture2d<float> rock,
               texture2d_array<float> country,constant int2* cells) {
    if(p.z<26.f||d>9730.f||rock.get_width()<256u)return rgb;
    float height=p.z;
    float north=smoothstep(397000.f,575000.f,p.y);
    float high=smoothstep(226.f-100.f*north,483.f-171.f*north,height);
    float cold=smoothstep(530.f,865.f,height+67.f*north);
    float grade=saturate(length(xy));
    float steep=smoothstep(.16f,.58f,grade);
    float foot=max(length(dx),length(dy));
    float upland=max(high,smoothstep(152.f,336.f,height)*steep);
    float landform=0.f,mapped=-1.f;
    if(onSurvey(p.xy)){
        float2 block=(p.xy-xcSW)/12000.f;
        int2 tile=int2(floor(block));
        int k=(tile.x&3)+4*(tile.y&3);
        if(all(cells[k]==tile)){
            float2 uv=(fract(block)*1200.f+4.f)/1208.f;
            uv.y=1.f-uv.y;
            float lod=clamp(log2(max(1.f,foot*.094f)),0.f,1.48f);
            float pigment=country.sample(skyLayer,uv,uint(2*k+1),level(lod)).a;
            if(pigment<.986f){
                mapped=saturate((pigment*255.f-79.f)/164.f);
                upland=smoothstep(.013f,.32f,pigment);
                landform=country.sample(skyLayer,uv,uint(2*k),level(lod)).a-.502f;
            }
        }
    }
    upland*=smoothstep(26.f,118.f-51.f*north,height);
    if(upland<.002f)return rgb;
    float fade=upland*(1.f-smoothstep(5650.f,9730.f,d));
    // Respect mapped infrastructure, cropland, woody cover and wet edges.
    // A river without a surface page is still marked by the survey.
    float certainty=cover.confidence;
    bool natural=cover.kind<=1u||cover.kind==7u;
    bool stream=cover.kind==15u;
    float land=1.f-certainty*float(!natural&&!stream);
    land*=1.f-.96f*cover.building*certainty;
    float slopeWater=stream?certainty:0.f;
    float close=1.f-smoothstep(2150.f,2690.f,d);
    float wetBank=close*(1.f-smoothstep(.62f,4.5f,bank));
    float spill=max(slopeWater,wetBank*smoothstep(.11f,.47f,grade));
    land*=1.f-close*smoothstep(22.f,78.f,road);
    land*=1.f-max(channel,wetBank)*(1.f-spill);
    float weight=fade*land;
    if(weight<.001f)return rgb;
    float3 n=float3(xy,sqrt(saturate(1.f-dot(xy,xy))));
    // Grey faces and broken talus alternate on steep inclines. Mapped
    // scree and bare rock carry some weight even at the foot of the slope.
    float3 t=n*n;t*=t;
    t/=max(.01f,t.x+t.y+t.z);
    float2 axis=float2(.723f,.691f);
    float2 crossAxis=float2(-axis.y,axis.x);
    float2 q=float2(dot(axis,p.xy),dot(crossAxis,p.xy));
    float2 u=float2(dot(axis,dx.xy),dot(crossAxis,dx.xy));
    float2 v=float2(dot(axis,dy.xy),dot(crossAxis,dy.xy));
    float4 wide=at(rock,q,u,v,.000694f);
    float4 moss=at(rock,p.xy,dx.xy,dy.xy,.002391f);
    float4 closeMoss=at(rock,q,u,v,.01421f);
    float4 fine=at(rock,p.xy,dx.xy,dy.xy,.05461f);
    float3 base=rgb/max(float3(.33f),light);
    float lum=dot(base,float3(.251f,.647f,.102f));
    float fresh=smoothstep(.012f,.115f,base.g-base.r);
    float vegetation=smoothstep(.055f,.184f,base.g-base.b);
    float bare=cover.kind==7u?certainty:0.f;
    float crack=grade+.18f*cold+.043f*north+.26f*bare-.093f*vegetation-.14f*fresh;
    float tuft=.12f*wide.a+.23f*moss.a+.18f*closeMoss.a+.095f*fine.a;
    float fracture=.26f*wide.b+.29f*moss.b-.88f*tuft;
    if(mapped>=0.f){
        // Ground cover and the variation of measured slope separate a
        // bare outcrop from similarly inclined moor or close grazing.
        float outcrop=.202f+.455f*mapped+.302f*grade+.029f*cold-.088f*fresh-.043f*vegetation;
        crack=mix(crack,outcrop,.956f);
        fracture*=.46f+.68f*smoothstep(.032f,.523f,mapped);
    }
    float rockFace=smoothstep(.395f,.699f,crack+fracture);
    float scree=smoothstep(.347f,.669f,crack-.095f+.54f*fracture+.154f*cold);
    float grey=max(rockFace,.69f*scree);
    float scatter=0.f;
    float cragLum=0.f;
    if(grey>.008f){
        // Beds dip a little in two directions. Fixed coefficients make
        // the gradient continuous between plan, east and north faces.
        const float3 dip=float3(.151f,-.097f,1.f);
        float z=dot(p,dip)*1.52f;
        float a=dot(dx,dip)*1.52f;
        float b=dot(dy,dip)*1.52f;
        float4 east=at(rock,float2(p.y,z),float2(dx.y,a),float2(dy.y,b),.00292f);
        float4 northFace=at(rock,float2(p.x,z),float2(dx.x,a),float2(dy.x,b),.00277f);
        float4 plate=t.x*east+t.y*northFace+t.z*moss;
        float3 normal=t.x*float3(0.f,east.xy)+t.y*float3(northFace.x,0.f,northFace.y)+t.z*float3(moss.xy,0.f);
        float4 side=at(rock,q+float2(.694f,-1.15f)*p.z,u+float2(.694f,-1.15f)*dx.z,v+float2(.694f,-1.15f)*dy.z,.01056f);
        normal+=.59f*float3(axis*side.x+crossAxis*side.y,.69f*side.x-1.15f*side.y);
        normal-=n*dot(n,normal);
        scatter=dot(sun,normal)*(.42f+.85f*beam);
        cragLum=.607f*plate.b+.463f*side.b+.294f*wide.b+.337f*fine.b;
    }
    // Rebalance the very saturated and very dark parts of the distant
    // survey image. Retain the observed grass / peat boundaries, light
    // streaks of loose stone and changing spring colour.
    float tawny=smoothstep(-.15f,.25f,.59f*wide.a+.51f*moss.a+.39f*closeMoss.a+.17f*fine.a+.042f-.32f*fresh);
    float peat=smoothstep(.026f,.18f,base.r-base.g+.09f*wide.a+.044f*moss.a);
    float3 turf=mix(float3(.357f,.397f,.212f),float3(.475f,.423f,.278f),tawny);
    turf=mix(turf,float3(.334f,.257f,.206f),peat*.78f);
    turf+=spring*float3(-.021f,.038f,.002f);
    turf+=clamp(lum-.371f,-.234f,.236f)*.68f;
    float3 colour=mix(base,turf,.34f+.135f*cold+.16f*fresh+.196f*north*fresh);
    float variation=1.f+1.04f*tuft+.155f*wide.b+.168f*moss.b+.17f*fine.b-.061f*wet;
    colour*=clamp(variation,.604f,1.39f);
    float warmth=clamp(.45f+.91f*wide.a+.41f*closeMoss.a+.39f*peat,0.f,1.f);
    float3 granite=mix(float3(.372f,.379f,.382f),float3(.529f,.483f,.419f),warmth);
    granite+=.41f*clamp(lum-.42f,-.236f,.29f)+.063f*scree-.048f*steep;
    granite*=clamp(1.f+cragLum+scatter-.08f*wet,.42f,1.59f);
    colour=mix(colour,granite,grey*.93f);
    if(spill>.001f){
        float foam=smoothstep(.06f,.36f,wide.a+.54f*closeMoss.b+.22f*fine.a+.34f*steep);
        float3 burn=mix(float3(.214f,.238f,.209f),float3(.507f,.537f,.521f),foam*.78f);
        colour=mix(colour,burn,spill*(.58f+.28f*steep));
    }
    colour*=1.f+landform*(.35f+.12f*grey);
    return mix(rgb,colour*light,weight);
}
} // namespace upland

inline float3 benchFines(float family){
    if(family==1.f)return float3(.704f,.677f,.624f);
    if(family==2.f)return float3(.641f,.616f,.598f);
    if(family==3.f)return float3(.477f,.468f,.469f);
    if(family==4.f)return float3(.551f,.473f,.397f);
    if(family==5.f)return float3(.722f,.608f,.463f);
    return float3(.607f,.561f,.487f);
}

// Industrial ground uses an independent, small window of measured works.
// Both the unlit shade of the underlying terrain and the real contours
// survive. Cut faces carry the bedding plane vertically. Gravity sorts
// dark scree toward the foot and pale fines onto working benches.
inline float3 cutStone(float3 prior,float3 light,float3 p,float2 slope,float d,float pixel,
                      float road,float water,float wet,texture2d<float> chips,
                      texture2d<float> mask,float4 area){
    float2 uv=(p.xy-area.xy)/area.z;
    float4 hit=mask.sample(skyLayer,uv,level(0.f));
    if(hit.r<.014f||water>.24f)return prior;
    float family=round(mask.sample(firstHit,uv,level(0.f)).g*(255.f/32.f));
    float3 dry=benchFines(family),fresh=float3(.473f,.459f,.415f);
    if(family==1.f)fresh=float3(.519f,.532f,.523f);
    else if(family==2.f)fresh=float3(.463f,.464f,.474f);
    else if(family==3.f)fresh=float3(.305f,.327f,.367f);
    else if(family==4.f)fresh=float3(.378f,.355f,.334f);
    else if(family==5.f)fresh=float3(.585f,.424f,.305f);
    float2 u=p.xy;
    float ridge=elements::turfPatch(.012f*u.x+.007f*u.y,.0173f*u.y-.005f*u.x);
    float flat=elements::turfPatch(.047f*u.x-.019f*u.y,.078f*u.y+.026f*u.x);
    float near=1.f-smoothstep(.39f,1.39f,pixel),detail=1.f-smoothstep(.13f,.73f,pixel);
    float2 ground=float2(u.x-.317f*u.y,.317f*u.x+u.y);
    float levelHint=clamp(log2(max(1.f,36.f*pixel)),0.f,7.f);
    float3 dust=chips.sample(tiles,.059f*ground,level(levelHint)).rgb-.5f;
    float gnarl=elements::turfPatch(.253f*u.x-.06f*u.y,.287f*u.y+.037f*u.x);
    float edge=.005f+.23f*(flat-.5f)+.157f*(gnarl-.5f);
    float strength=smoothstep(.079f,.889f,hit.r+edge*.79f)*(1.f-smoothstep(1420.f,1779.f,d));
    float gradient=length(slope);
    float face=smoothstep(.197f,.599f,gradient+.126f*(gnarl-.5f));
    float materials=saturate(.61f*hit.b+.52f*face);
    float2 wall=float2(ground.x*.857f+.38f*u.y,ground.y-.914f*u.x);
    float section=p.z+.023f*u.x-.016f*u.y+.54f*flat+.253f*ridge+.22f*dust.g;
    float along=abs(slope.x)>abs(slope.y)?wall.y:wall.x;
    float bed=elements::turfPatch(.037f*along,.72f*section);
    float broken=elements::turfPatch(1.07f*along+.11f*section,.124f*section);
    float vertical=elements::turfPatch(.226f*along+.07f*section,.079f*section);
    float split=1.f-smoothstep(.012f,.089f,abs(broken+.21f*vertical+.14f*dust.r-.602f));
    float breakage=(.21f*(vertical-.5f)+.275f*(bed-.5f)*near-.125f*split*detail);
    float ledge=1.f-smoothstep(.017f,.096f,abs(bed-.486f+.081f*dust.b));
    float rubble=elements::turfPatch(.867f*ground.x+.019f*section,1.06f*ground.y);
    float grain=(dust.r*.418f+dust.g*.155f+(rubble-.5f)*.168f)*near;
    float tone=1.f+.237f*(ridge-.5f)+.201f*(flat-.5f)+.201f*(gnarl-.5f)+grain;
    float3 rock=mix(dry,fresh,saturate(materials+.43f*(flat-.5f)+.33f*(gnarl-.5f)));
    rock*=tone+face*(breakage-.161f*ledge*near);
    rock+=float3(.046f,.001f,-.064f)*smoothstep(.57f,.81f,ridge+.17f*flat);
    // Smooth compressed twin ruts and dusty edges from the actual
    // survey of access tracks instead of a lattice across the pit.
    float access=max(hit.a,smoothstep(8.f,75.f,road)*(1.f-smoothstep(190.f,214.f,road)));
    float rut=1.f-smoothstep(.064f,.21f,abs(access-.67f+.093f*dust.r));
    float wear=smoothstep(.019f,.80f,access+.087f*(gnarl-.5f))*(1.f-face);
    float3 chalk=dry*(.989f+grain*.55f+.21f*(flat-.5f)+.082f*access-.201f*rut);
    rock=mix(rock,chalk,wear);
    float damp=smoothstep(.17f,.64f,wet)*(.32f+.46f*flat+.13f*gnarl);
    rock*=1.f-.24f*damp;
    return mix(prior,rock*light,strength*.951f);
}

template<TerrainArea terrainArea,bool clear=false>
inline float4 surfaceColour(Vary in,constant Camera& cam,texture2d<float> ortho,texture2d<float> detailMap,texture2d<float> dials,texture2d<float> woodland,texture2d<float> observed,texture2d<float> masonry,
        texture2d<float> water, texture2d<float> depthCloud,
        texture2d<float> cultivation, texture2d<float> regional,texture2d<float> survey,texture2d<float> plots, texture2d<float> castLight,
        texture2d<float> fields, texture2d<float> ring, texture2d<float> materials, texture2d<float> quilt, texture2d<float> summit, texture2d<float> downDetail, texture2d<float> paint,texture2d_array<float> fieldMaps,
        constant float4* bake,texture2d<float> closeMask,texture2d<float> wideMask,
        texture2d<float> gardens,texture2d<float> backGarden,
        texture2d<float> lots,constant float4& propertyArea,
        texture2d<float> lotProfile,constant uint& reliefMode,
        texture2d<float> nearHills,texture2d<float> farHills,depth2d<float> aircraftDepth,
        texture2d<float> projection,depth2d<float> roofs,texture2d<float> clubs,
        depth2d<float> actors,constant float4* actorFrame,texture2d<float> crewAtlas,texture2d_array<float> country,texture2d<float> xcFar,constant int2* cells,texture2d_array<float> vistaWide,texture2d_array<float> vistaNear,texture2d_array<float> foreshore,texture2d<float> scarps,constant int4* panels,texture2d<float> rockMask,float4 rockWindow) {
    if(terrainArea!=AllTerrain){in.kind=0.f;in.arrival=1.f;}
    bool day=clear||cam.motion.z>0.f;
    if(in.kind>1.875f)return instrumentColour(in,cam,dials,detailMap,aircraftDepth,nearHills,farHills);
    float coverage=1.f;
    float d=length(in.ray);
    float3 p=cam.eye.xyz+in.ray;
    float3 rgb=in.c;
    float seaGlint=0.f;
    float3 dxRay=dfdx(in.ray),dyRay=dfdy(in.ray);
    float2 gradX=dxRay.xy,gradY=dyRay.xy;
    float groundFoot=max(length(gradX),length(gradY));
    float seaReflection=0.f;
    bool groundReceiver=in.kind<.5f||in.kind>1.625f||in.kind==elements::stalkTag()||in.kind==elements::trackTag()||in.kind==elements::pitchTag();
    float2 terrainLight=hillLight(p,cam,nearHills,farHills,!groundReceiver,groundReceiver&&reliefMode>1u);
    float cloudSun=day&&!clear?beamAt(p,cam,castLight):1.f;
    float directSun=cloudSun*terrainLight.x;
    bool skinSurface=in.kind==1.02734375f||in.kind==1.07421875f;
    bool feathers=in.kind==1.0859375f;
    bool clothSurface=in.kind==1.03125f||in.kind==1.0703125f||feathers;
    bool sunglasses=in.kind==1.0234375f||in.kind==1.078125f;
    bool fittedCrew=in.kind>=1.0703125f&&in.kind<=1.078125f;
    if(fittedCrew){
        if(crewAtlas.get_width()>=3072u)
            rgb=crewAtlas.sample(leaves,in.c.xy).rgb*in.pilotN;
        else
            rgb=skinSurface?float3(.73f,.53f,.43f):sunglasses?float3(.09f,.12f,.14f):float3(.22f,.29f,.36f);
    }
    bool silver=in.kind==1.03515625f,pressed=in.kind==1.0390625f;
    bool unpainted=in.kind==1.04296875f,lens=in.kind==1.046875f;
    bool carWindow=elements::carGlass(in.kind);
    bool enamel=in.kind==1.05078125f,window=in.kind==1.0546875f||carWindow;
    bool tug=in.kind==1.05859375f;
    if(in.kind==1.0078125f||sunglasses||skinSurface||clothSurface||silver||pressed||unpainted||lens||enamel||window||tug){
        // Moving, painted airframes use the actual loft normals. The
        // coverage atlas only attenuates the direct lobe. A grazing
        // surface already faces away and cannot cast a second dark fringe.
        float3 v=-in.ray/max(d,.01f);
        float3 n=in.normal*rsqrt(max(1.e-12f,dot(in.normal,in.normal)));
        // The fitted crew have closed, outward-facing surfaces. Keep the
        // authored normals at silhouettes so a grazing elbow or jaw cannot
        // suddenly flip into direct sun as the camera goes past.
        if(!fittedCrew&&dot(n,v)<0.f)n=-n;
        if(carWindow){
            rgb=elements::carInterior(in.c,in.kind,n,v,d);
            n=elements::paneNormal(in.c,in.kind,n);
        }
        float facing=saturate(dot(n,cam.sun.xyz));
        float incidence=smoothstep(.015f,.32f,facing);
        float sunlit=directSun*smoothstep(.015f,.115f,cam.sun.z);
        if(facing>.015f&&sunlit>.001f&&d<880.f)
            sunlit*=1.f-incidence*gliderMask(p+.023f*n,cam,projection);
        if((silver||pressed||unpainted||lens||enamel||skinSurface||clothSurface)&&d<260.f&&facing>.03f&&sunlit>.001f){
            float offset=(skinSurface||clothSurface)?.022f:enamel?.071f:.043f;
            float occluded=movingShade(in.ray+n*offset,dxRay,dyRay,d,cam,actors,actorFrame,facing);
            sunlit*=1.f-.824f*occluded*incidence;
        }
        float3 hemi=mix(float3(.445f,.447f,.455f),float3(.708f,.736f,.805f),.5f+.5f*n.z);
        float3 halfVector=cam.sun.xyz+v;
        float gloss=saturate(dot(n,halfVector)*rsqrt(max(1.e-9f,dot(halfVector,halfVector))));
        float clearcoat=(.051f*powr(gloss,24.f)+.28f*powr(gloss,167.f))*incidence*sunlit;
        float rim=powr(saturate(1.f-dot(n,v)),5.f)*smoothstep(.18f,.83f,n.z)*.066f;
        float weathered=0.f;
        if(in.arrival>1.5f){
            weathered=launchFinish(rgb,in.pilotN,uint(in.arrival-.5f),max(length(dxRay),length(dyRay)),detailMap);
            clearcoat*=1.f-.86f*weathered;
            rim*=1.f-.51f*weathered;
        }
        float3 diffuse=rgb;
        if(skinSurface||clothSurface){
            // Soft dermal response and dry fabric. Keep the shiny lobe
            // on the sunglasses, never on a cheek, vest or trouser leg.
            float nf=dot(n,cam.sun.xyz);
            float wrap=saturate((nf+.23f)/1.23f);
            hemi*=skinSurface?float3(.87f,.86f,.83f):float3(.81f,.82f,.84f);
            if(skinSurface)hemi+=float3(.117f,.036f,.014f)*sunlit*wrap*(1.f-facing);
            clearcoat=(skinSurface?.024f*powr(gloss,28.f):.0042f*powr(gloss,5.f))*incidence*sunlit;
            rim*=skinSurface?.34f:.12f;
            if(feathers){
                // Thin feather tips transmit diffuse light even on the
                // return stroke. The dark mask and toes remain opaque.
                float white=smoothstep(.28f,.83f,min(rgb.g,rgb.b));
                float pass=white*sunlit*smoothstep(.14f,.96f,-nf);
                hemi+=white*float3(.061f,.058f,.057f)+pass*float3(.167f,.147f,.111f);
                rim*=1.5f;
            }
            // The sun is often behind the launch line when viewed from
            // the north. A broad low sheen on linen and a narrow warm
            // lobe on thin skin keep the turned side readable. Limit both
            // to the portrait mesh and a lit edge, including self-shadow.
            if(fittedCrew){
                float edge=saturate(1.f-dot(n,v));
                float through=smoothstep(.05f,.84f,-dot(cam.sun.xyz,v));
                float transmitted=through*sunlit*edge*edge*smoothstep(-.57f,.08f,nf);
                hemi+=float3(.054f,.061f,.074f)*(.51f+.49f*n.z);
                hemi+=transmitted*(skinSurface?float3(.31f,.133f,.066f):float3(.13f,.123f,.127f));
                clearcoat+=transmitted*(skinSurface?.018f:.042f);
            }
            facing=mix(facing,wrap,skinSurface?.48f:.17f);
        }
        rgb=rgb*(hemi+float3(.505f,.449f,.337f)*(facing*sunlit))
             +float3(1.f,.964f,.874f)*clearcoat+float3(.75f,.85f,1.f)*rim;
        // Gloss silver carries broad reflections over the shoulder
        // and wheelarches. Keep them in world space as the viewer moves.
        // Punched steel, prismatic lamp glass and textured bumper plastic
        // get different lobes. Multiplying by the bake keeps recesses dark.
        if(silver||pressed||lens||enamel){
            float3 ray=reflect(-v,n);
            float f=powr(saturate(1.f-dot(n,v)),4.f);
            float edge=.043f+.028f*sin(18.f*ray.y+7.f*ray.x)+.012f*sin(39.f*ray.x);
            float blur=(enamel?.196f:silver?.265f:.143f)+.135f*weathered;
            float sky=smoothstep(edge-blur,edge+blur,ray.z);
            float3 low=mix(float3(.320f,.309f,.288f),float3(.137f,.162f,.145f),smoothstep(-.54f,-.05f,ray.z));
            float3 high=mix(float3(.86f,.882f,.911f),float3(.363f,.534f,.722f),saturate(ray.z*1.7f));
            float3 environment=mix(low,high,sky)*(.733f+.256f*sunlit);
            float strength=enamel?.065f:silver?.194f:pressed?.321f:.147f;
            float open=saturate(max(in.c.r,max(in.c.g,in.c.b))*1.644f);
            float3 under=rgb;
            if(silver){
                // Broad, brushed reflection from the tarmac and a softer
                // skylight across the shallow curvature of the flanks.
                float shoulder=smoothstep(-.60f,.83f,ray.z);
                environment=mix(environment,mix(float3(.257f,.268f,.274f),float3(.594f,.662f,.722f),shoulder),.23f);
                under*=.95f+.068f*smoothstep(-.25f,.97f,n.z);
            }
            rgb=mix(under,environment*open,(strength+(1.f-strength)*f*.64f)*(1.f-.53f*weathered));
            float sheen=powr(gloss,silver?35.f:51.f)*(enamel?.022f:silver?.068f:.13f);
            float flash=powr(gloss,lens?380.f:246.f)*(enamel?.336f:silver?.83f:1.04f);
            rgb+=(sheen*(1.f-.33f*weathered)+flash*(1.f-.89f*weathered))*float3(1.f,.958f,.84f)*sunlit*open;
        }else if(unpainted){
            float grazing=powr(saturate(1.f-dot(n,v)),3.f);
            rgb=diffuse*(hemi+float3(.469f,.430f,.391f)*(facing*sunlit))
                +(.042f*powr(gloss,17.f)*incidence*sunlit+.033f*grazing)*saturate(diffuse.g*5.5f)*(1.f-.66f*weathered);
        }
        if(sunglasses||window){
            // The shallow angle to the mobile cab changes markedly on
            // the launch roll. Reflect a soft treeline and a clear sky.
            float3 ray=reflect(-v,n);
            float edge=.039f+.034f*sin(23.f*ray.y+11.f*ray.x)+.021f*sin(48.f*ray.x);
            float f=smoothstep(-.039f,.061f,ray.z-edge);
            float3 landscape=mix(float3(.29f,.30f,.22f),float3(.115f,.166f,.144f),
                                 smoothstep(-.36f,-.04f,ray.z));
            float3 horizon=mix(float3(.84f,.87f,.88f),float3(.31f,.51f,.72f),saturate(1.7f*ray.z));
            float fresnel=.195f+.62f*powr(saturate(1.f-dot(n,v)),4.f);
            rgb=mix(rgb*.81f,mix(landscape,horizon,f)*(.75f+.24f*sunlit),fresnel)
                +float3(.86f,.842f,.775f)*sunlit*powr(gloss,241.f);
        }
    }else if(in.kind==1.f||(in.kind==1.5f&&abs(in.normal.z-129.f)>.5f)){
        float3 n=cross(dxRay,dyRay);
        n*=rsqrt(max(dot(n,n),1.e-22f));
        if(dot(n,in.ray)>0.f)n=-n;
        float face=dot(n,cam.sun.xyz);
        float open=.6f+.4f*saturate(n.z);
        float back=1.f-smoothstep(-.38f,.19f,face);
        float low=1.f-smoothstep(.07f,.48f,cam.sun.z);
        // Undo the direct contribution of the prelit masonry in a hill
        // shadow. Backlit vertical faces retain a small cool sky fill.
        float lamp=in.kind==1.5f?.46f:.27f;
        float loss=lamp*max(0.f,face)*(1.f-directSun)+(.19f+.16f*low)*back*(1.35f-.68f*open);
        rgb*=1.f-float3(1.f,.945f,.79f)*loss*smoothstep(.0f,.10f,cam.sun.z);
    }
    auto relief=settlement::reliefView(in.ray,dxRay,dyRay,cam.sun.xyz,directSun,reliefMode);
    if(in.kind>1.625f){
        float2 dx=dfdx(in.normal.xy),dy=dfdy(in.normal.xy);
        if(in.normal.z>42.5f&&in.normal.z<43.5f){
            float2 span=abs(dx)+abs(dy);
            float grit=detailMap.sample(tiles,p.xy*.221f,gradient2d(.221f*gradX,.221f*gradY)).g;
            float cloud=detailMap.sample(tiles,p.xy*.053f,gradient2d(.053f*gradX,.053f*gradY)).r;
            rgb*=elements::apronStone(in.normal.x,in.normal.y,span.x,span.y,grit,cloud);
        }else if(in.normal.z>43.5f&&in.normal.z<46.5f){
            // Asphalt, repaired concrete, and painted bays at Lasham.
            // All scales are in metres in the world map.
            float2 uv=p.xy;
            bool concrete=abs(in.normal.z-45.f)<.5f,painted=in.normal.z>45.5f;
            float grain=detailMap.sample(tiles,p.xy*.372f,gradient2d(.372f*gradX,.372f*gradY)).g-.5f;
            float wear=detailMap.sample(tiles,p.xy*.081f,gradient2d(.081f*gradX,.081f*gradY)).r-.5f;
            float repair=detailMap.sample(tiles,p.xy*.0165f,gradient2d(.0165f*gradX,.0165f*gradY)).g;
            float patch=smoothstep(.437f,.566f,repair);
            float2 slab=float2(uv.x*.9487f+uv.y*.3162f,-uv.x*.3162f+uv.y*.9487f);
            float2 offset=abs(slab-floor(slab/7.6f+.5f)*7.6f);
            float seam=(1.f-smoothstep(.025f,.08f,min(offset.x,offset.y)))*
                       (1.f-smoothstep(.082f,.29f,length(abs(gradX)+abs(gradY))));
            rgb*=(1.f+.31f*grain+.32f*wear+(concrete?.088f:.063f)*(patch-.5f))*
                 (1.f-(concrete?.162f:.060f)*seam)*(1.f-(painted?.046f:.15f)*cam.breeze.wetGround);
        }else if(in.normal.z>39.5f&&in.normal.z<42.5f){
            // Drip lines along the outside wall. The inner part remains
            // cool in the lee of the house. Moss and the edges of soil
            // beds break up in map space, independent of the viewing angle.
            if(d>=360.f)discard_fragment();
            float lateral=saturate(in.normal.y);
            bool turf=in.normal.z<40.5f;
            bool shingle=in.normal.z>40.5f&&in.normal.z<41.5f;
            float2 grain=detailMap.sample(tiles,p.xy*.071f,gradient2d(.071f*gradX,.071f*gradY)).rg-.5f;
            float2 grit=detailMap.sample(tiles,p.xy*.264f,gradient2d(.264f*gradX,.264f*gradY)).rg-.5f;
            float edge=(turf?.69f:shingle?.826f:.76f)+(grain.y+grit.x*.55f)*(shingle?.36f:.886f);
            float width=clamp(.068f+abs(dx.y)+abs(dy.y),.108f,.42f);
            in.arrival*=saturate(.5f+(edge-lateral)/width)*(1.f-smoothstep(173.f,360.f,d));
            if(in.arrival<.001f)discard_fragment();
            float shade=.638f+.39f*smoothstep(.01f,.81f,lateral);
            rgb*=shade*clamp(1.f+grain.x*.49f+grit.y*(shingle?1.26f:.771f),.64f,1.41f);
            if(turf)rgb*=float3(1.f+.39f*grain.y,1.f,-.42f*grain.y+1.f);
        }else if(in.normal.z>10.5f&&in.normal.z<11.5f){
            float footprint=max(length(dx),length(dy));
            float3 leaf=settlement::sampleGarden(gardens,float2(1),in.normal.xy,2.52f,footprint);
            float3 variation=clamp((leaf-float3(103,110,71)/255.f)*2.4f,-.51f,.59f);
            rgb*=1.f+variation*(1.f-smoothstep(100.f,325.f,d));
        }else{
            if(d>=630.f)discard_fragment();
            float2 uv=float2(p.x/24000.f,1.f-p.y/9000.f);
            float3 base;
            if(regional.get_width()==10800u&&(p.x<0.f||p.x>=24000.f||p.y<0.f||p.y>=9000.f))
                base=surveyColour<AllTerrain>(p,gradX,gradY,cam,regional,country,xcFar,cells);
            else base=ortho.sample(terrainSampler,uv).rgb;
            float fleck=detailMap.sample(tiles,p.xy*.054f).r;
            float2 band=detailMap.sample(tiles,float2(.0108f*p.x+.0042f*p.y,.0108f*p.y-.0042f*p.x)).rg;
            auto coat=elements::street(in.normal.x,in.normal.y,in.normal.z,
                       abs(dx.x)+abs(dy.x),abs(dx.y)+abs(dy.y),base.g,fleck,band.y,band.x,rgb.r,rgb.g,rgb.b,cam.breeze.springCover,cam.breeze.stubble,cam.breeze.dormant,cam.breeze.wetGround);
            if(in.normal.z>4.5f&&in.normal.z<5.5f){
                float l=elements::turfLight(rgb.g,band.x,band.y);
                base*=float3(1.055f*l,l,.917f*l+.045f);
            }
            float3 cover=float3(coat.r,coat.g,coat.b);
            if(in.normal.z>4.5f&&in.normal.z<5.5f){
                // A verge is a feathered deck over the terrain. Texture both
                // sides of its blend, including the part beyond the footway.
                float3 tint=settlement::detail(float3(1),float4(.82f,0,0,0),p.xy,groundFoot,d,gardens,backGarden,relief);
                base*=tint;
                cover*=tint;
            }else if(in.normal.z>9.5f&&in.normal.z<11.5f){
                cover=settlement::detail(rgb,float4(0,1,0,0),p.xy,groundFoot,d,gardens,backGarden,relief);
            }else if(in.normal.z>7.5f&&in.normal.z<9.5f){
                float4 m=in.normal.z<8.5f?float4(1,0,0,0):float4(0,.74f,.26f,0);
                cover=settlement::detail(cover,m,p.xy,groundFoot,d,gardens,backGarden,relief);
            }
            float opacity=coat.opacity*elements::ease((630.f-d)/265.f);
            // At working pits the mineral layer is underneath draped paths.
            // Unsealed haul tracks collect the local dust. Let abrupt cut
            // faces show through where path and elevation surveys differ.
            if(rockWindow.z>0.f&&in.normal.z>15.5f&&in.normal.z<18.5f){
                float2 at=(p.xy-rockWindow.xy)/rockWindow.z;
                float4 quarry=rockMask.sample(skyLayer,at,level(0.f));
                float depth=smoothstep(.237f,.897f,quarry.r);
                if(depth>.001f){
                    float3 normal=cross(dxRay,dyRay);
                    float slope=length(normal.xy)/max(1.e-10f,abs(normal.z));
                    float family=round(rockMask.sample(firstHit,at,level(0.f)).g*(255.f/32.f));
                    float u=abs(in.normal.x);
                    float pair=1.f-smoothstep(.029f,.167f,abs(u-.353f+.068f*(band.x-.5f)));
                    float tread=in.normal.z<16.5f?pair:1.f-smoothstep(.07f,.56f,u);
                    float dark=.938f+.268f*(fleck-.5f)+.273f*(band.y-.5f)-.095f*tread;
                    float damp=1.f-.157f*cam.breeze.wetGround;
                    cover=mix(cover,benchFines(family)*(dark*damp),depth);
                    opacity*=1.f-depth*smoothstep(.156f,.402f,slope);
                }
            }
            if(in.normal.z>13.5f&&in.normal.z<31.5f){
                // Thin trails retain the detailed field surface between
                // clods via the renderer's multisample coverage ramp.
                rgb=cover;
                in.arrival*=opacity;
            }else rgb=mix(base,cover,opacity);
        }
    }else if(in.kind==1.5f&&abs(in.normal.z-129.f)<.5f){
        // Use world-space bedding for a continuous wall all the way round
        // the arch. Individual masonry tiles would repeat at every joint.
        float3 n=cross(dxRay,dyRay);
        n*=rsqrt(max(dot(n,n),1.e-22f));
        if(dot(n,in.ray)>0.f)n=-n;
        float2 xy=p.xy;
        float spread=max(length(dxRay),length(dyRay));
        float mip=clamp(log2(max(1.f,spread*11.f)),0.f,7.f);
        float2 m=xy+float2(502000.f,108000.f);
        float u=m.x-380504.f, v=m.y-80198.f;
        float w=u+.53f*v;
        float broad=elements::turfPatch(.025f*xy.x+.009f*xy.y,.017f*xy.y-.0025f*xy.x);
        auto stone= vista::stone(m);
        bool door=abs(u)<90.f&&abs(v)<37.f;
        if(m.x>428400.f&&m.x<435100.f&&m.y>84600.f&&m.y<85800.f){
            stone.pigment=float3(.943f,.934f,.904f);
            stone.chalk=1.f;stone.dip=.127f;
        }
        if(door){
            stone.pigment=float3(.687f,.619f,.551f);
            stone.dip=.31f;stone.chalk=0.f;
        }
        float h=p.z+stone.dip*w;
        float3 chips=detailMap.sample(tiles,float2(.031f*w,.041f*h),level(mip)).rgb-.5f;
        float grain=elements::turfPatch(1.79f*w-.11f*h,1.69f*h-.201f*w);
        float grit=.51f*chips.r+.25f*(grain-.5f);
        float fm=1.f-smoothstep(.32f,1.83f,spread);
        float beds=elements::turfPatch(.056f*w+.014f*h,1.25f*h+.16f*broad+.064f*grain);
        float seams=elements::turfPatch(.102f*w+.019f*h,.94f*h);
        float cut=(1.f-smoothstep(.009f,.053f,abs(seams-.49f+.06f*(grain-.5f)+.077f*chips.y)))*
                  smoothstep(.24f,.78f,beds);
        // Broad planes have much less normal variation than the eroded
        // skin. Retain the actual orientation of the roof and the soffit.
        float2 sides=normalize(n.xy+float2(.0001f));
        float2 wall=sides;
        if(door&&u> -19.f&&u<41.f){
            float side=v+.036f*(p.z-7.f);
            float face=sign(side);
            float upright=smoothstep(.12f,.85f,abs(side))*smoothstep(.25f,.69f,abs(n.y));
            wall=mix(sides,float2(.09f,face),upright*.71f);
        }
        float3 rock=vista::cliffColour(p,wall,spread,directSun,broad,grit,cam,detailMap,reliefMode>1u,stone);
        float light=clamp(dot(n,cam.sun.xyz)-dot(float3(wall,0.f),cam.sun.xyz),-.85f,.85f);
        float skylight=1.f+.112f*light*directSun+.088f*n.z-.247f*max(-n.z,0.f);
        float foot=1.f-smoothstep(1.f,4.8f,p.z+.86f*grain);
        float summit=abs(in.normal.y-97.f)<.125f?smoothstep(-.36f,.05f,in.normal.x+.59f*grit+.23f*(grain-.5f)):0.f;
        float3 baked=rgb/max(float3(.2f),stone.pigment);
        float presence=1.f-smoothstep(25.f,42.f,u);
        float core=door?presence:1.f;
        float shadow=door?smoothstep(.62f,.91f,abs(v)*.19f)*smoothstep(17.f,42.f,u):0.f;
        float carving=(.136f*(beds-.5f)+.117f*chips.g-.27f*cut+.128f*(grain-.5f))*fm;
        rgb=rock*mix(float3(1.f),baked,.4f*core)*(skylight+carving)*(1.f-.133f*foot-.12f*shadow);
        if(summit>.001f){
            float dust=(grain-.5f)*.132f+.153f*chips.x+.096f*(broad-.5f);
            float cap=.76f+.31f*saturate(dot(n,cam.sun.xyz))*directSun;
            float3 moss=float3(.366f,.418f,.236f)*cap+float3(1.f,.94f,.71f)*dust;
            rgb=mix(rgb,moss,summit);
        }
    }else if(in.kind==1.5f&&abs(in.normal.z-130.f)<.5f){
        // Combed thatch on a curved roof. The second coordinate is the
        // true distance down the coat. Fibres follow each raised dormer.
        float2 uv=in.normal.xy;
        float coarse=elements::turfPatch(uv.x*1.107f,uv.y*.91f);
        float flow=uv.x+.033f*sin(uv.y*2.71f+coarse*.49f);
        float blur=max(length(dxRay),length(dyRay));
        float medium=1.f-smoothstep(.069f,.39f,blur);
        float fine=1.f-smoothstep(.012f,.094f,blur);
        float stroke=elements::turfPatch(flow*19.2f,uv.y*1.791f)-.5f;
        float fibre=elements::turfPatch(flow*95.f,uv.y*4.56f)-.5f;
        float bevel=uv.y-.541f-.055f*sin(8.71f*uv.x);
        float trim=1.f-smoothstep(-.035f-blur,.035f+blur,bevel);
        float lap=1.f-smoothstep(.014f,.047f+blur,abs(bevel-.069f));
        float wear=.932f+.126f*coarse+medium*.187f*stroke+fine*.246f*fibre;
        float3 n=cross(dxRay,dyRay);
        n*=rsqrt(max(1.e-18f,dot(n,n)));
        if(dot(n,in.ray)>0.f)n=-n;
        float old=saturate(dot(n,float3(.7874f,-.4843f,.3817f)));
        float beam=saturate(dot(n,cam.sun.xyz))*smoothstep(.0f,.12f,cam.sun.z);
        float3 prior=float3(.64f,.64f,.704f)+.135f*n.z+old*float3(.54f,.46f,.32f);
        float3 light=float3(.59f,.59f,.661f)+.157f*n.z+beam*float3(.655f,.559f,.40f);
        rgb*=light/prior*wear*(1.f+.162f*trim*float3(1.f,.849f,.59f)-.206f*lap*medium);
    }else if(in.kind>1.375f){
        // Derive level from the continuous coordinates before wrapping.
        // Keep the bilinear footprint inside its own tile at every level.
        float2 uv=in.normal.xy;
        float2 a=dfdx(uv),b=dfdy(uv);
        // Grazing walls can occupy a long thin footprint. Include the major
        // axis and interpolate between levels instead of rounding each frame.
        float area=max(abs(a.x*b.y-a.y*b.x),.40f*max(dot(a,a),dot(b,b)));
        float mip=clamp(.5f*log2(max(1.f,area*348160.f)),0.f,6.f);
        float span=exp2(mip);
        uint encoded=uint(in.normal.z+.5f);
        uint id=encoded&15u;
        float2 cell=float2(float(id&3u),float(id>>2));
        float2 at=(cell+float2(elements::tilePoint(uv.x,span),elements::tilePoint(uv.y,span)))*.25f;
        float3 tex=masonry.sample(leaves,at,level(mip)).rgb*(255.f/128.f);
        if(encoded>=2048u&&encoded<4096u&&id==14u){
            rgb=housing::entrance(rgb,uv,encoded,mip,dxRay,dyRay,in.ray,cam.sun.xyz,directSun);
        }else if(encoded>=2048u&&(id==12u||id==13u)){
            rgb=housing::aperture(rgb,tex,uv,encoded,mip,dxRay,dyRay,in.ray,cam.sun.xyz,directSun);
        }else{
            float heightCode=(in.normal.z-float(encoded))*512.f;
            if(id==1u&&heightCode>0.f)tex=housing::coursing(tex,uv,p.xy,mip);
            if(id>=4u&&id<=6u&&heightCode<.5f&&d<515.f)
                tex=housing::roofWear(tex,uv,p.xy,id,mip,d,cam.breeze.wetGround);
            float shade=skylight::wallShade(heightCode,tex.g);
            if(heightCode>.5f&&heightCode<94.f&&d<306.f&&id<=9u){
                float height=(heightCode-1.f)*(32.f/254.f)-10.f;
                float foot=1.f-smoothstep(128.f,306.f,d);
                float2 patch=detailMap.sample(tiles,p.xy*.0181f,
                                         gradient2d(.0181f*gradX,.0181f*gradY)).rg-.5f;
                float2 fine=detailMap.sample(tiles,p.xy*.163f,
                                         gradient2d(.163f*gradX,.163f*gradY)).rg-.5f;
                float var=.61f*patch.x+.26f*patch.y+.247f*fine.y;
                float stain=(1.f-smoothstep(.094f,.53f,height-var))*foot;
                float moss=stain*smoothstep(-.034f,.221f,patch.y+fine.x*.41f);
                shade+=stain*clamp(.023f+.38f*var,-.078f,.139f);
                rgb*=1.f-stain*float3(.024f,.045f,.053f)-moss*float3(.106f,.02f,.146f);
            }
            rgb*=tex*(1.f-float3(1.f,.95f,.86f)*shade);
        }
    }else if(in.kind>elements::lineTag()){
        // The four directional atlas entries contain premultiplied colour.
        // Limit the last level to four texels per tile to avoid neighbouring
        // crowns bleeding into one another on the far side of the valley.
        float4 leaf=woodland.sample(leaves,in.normal.xy,bias(.235f));
        // Mix premultiplied samples, with a small penumbra where a single
        // leaf is large on screen. The extra tap stays inside the atlas gutter.
        if(d<245.f){
            float4 skirt=woodland.sample(leaves,in.normal.xy,level(2.f));
            leaf+=(skirt-leaf)*(.30f*elements::ease((245.f-d)/190.f));
        }
        coverage=elements::crownCoverage(in.normal.z,in.normal.x,in.normal.y,leaf.a,leaf.g);
        // With one sample retain the midpoint of the coverage ramp.
        // MSAA writes depth only for the samples covered by these leaves.
        if(coverage<=0.f||(cam.centre.w<1.5f&&coverage<.5f))discard_fragment();
        rgb*=leaf.rgb/max(leaf.a,.01f);
    }else if(in.kind==elements::lineTag()){
        float pixel=cam.forward.w*max(.045f,dot(in.ray,cam.forward.xyz));
        coverage=elements::lineCoverage(in.normal.x,in.normal.y/pixel);
        if(coverage<=0.f||(cam.centre.w<1.5f&&coverage<.5f))discard_fragment();
    }else if(in.kind==1.1015625f){
        // Prelit aggregate and blasted rock. Drape grain in world metres
        // over both slopes of each heap so the ridgeline stays continuous.
        float2 q=float2(p.x+.417f*p.y+.218f*p.z,.901f*p.y-.382f*p.x-.671f*p.z);
        float footprint=max(length(dxRay),length(dyRay));
        float mip=clamp(log2(max(1.f,footprint*36.f)),0.f,7.f);
        float3 grain=detailMap.sample(tiles,q*.071f,level(mip)).rgb-.5f;
        float3 powder=detailMap.sample(tiles,q*.187f,level(min(7.f,mip+1.41f))).rgb-.5f;
        float fracture=elements::turfPatch(2.153f*q.x+.024f*p.z,1.813f*q.y);
        float crag=elements::turfPatch(1.319f*q.y+.079f*p.z,.919f*q.x);
        float strata=elements::turfPatch(.139f*q.x,.534f*p.z-.076f*q.y+.146f*(crag-.5f));
        float blend=1.f-smoothstep(.092f,.715f,footprint);
        float recess=1.f-smoothstep(.035f,.173f,abs(fracture-.53f+.17f*grain.r+.08f*crag));
        float bits=(.214f*(crag-.5f)+.197f*(fracture-.5f)-.165f*recess)*blend;
        float shade=clamp(1.f+.44f*powder.r+.456f*grain.g+.211f*(strata-.5f)+bits,.602f,1.351f);
        rgb*=float3(shade+.084f*grain.r,shade,shade-.049f*grain.r);
    }else if(in.kind==elements::pitchTag()){
        // Cut grass and worn earth. The grain is fixed to the world
        // while the players and their shadows move across the surface.
        float2 mowing=clubGrain(detailMap,p.xy*.0741f,gradX*.0741f,gradY*.0741f);
        float2 rye=clubGrain(detailMap,p.xy*.4327f,gradX*.4327f,gradY*.4327f);
        float2 loam=clubGrain(detailMap,p.xy*.0219f,gradX*.0219f,gradY*.0219f);
        float grit=clamp(1.f+.517f*rye.x+.221f*rye.y+.44f*mowing.y+.233f*loam.x,.608f,1.326f);
        float mark=smoothstep(.61f,.75f,rgb.b);
        float dry=saturate(.28f+1.18f*loam.y-.72f*mowing.x+.47f*rye.r);
        if(in.normal.z>1.5f){
            float2 point=abs(in.normal.xy);
            float edge=smoothstep(.995f,1.005f,max(point.x,point.y));
            if(in.normal.z>2.5f){
                // Unknown synthetic or paved surface. Use a quieter green
                // surround across the run-off and a fine mineral texture.
                rgb=mix(rgb,float3(.279f,.399f,.306f),.733f*edge);
                rgb*=clamp(1.f+.249f*rye.y+.188f*loam.x+.115f*mowing.x,.795f,1.166f);
            }else{
                float lane=1.f-smoothstep(.034f,.153f,abs(point.y-1.003f));
                float worn=lane*(1.f-smoothstep(.32f,.81f,point.x))*(.334f+dry*.553f);
                float stripes=.029f*sin(26.f*point.y)*(1.f-edge);
                rgb=mix(rgb,float3(.614f,.506f,.314f),worn);
                rgb*=grit+stripes-.094f*edge;
            }
        }else{
            rgb=mix(rgb,mix(rgb*float3(.842f,1.017f,.932f),float3(.634f,.535f,.357f),dry),.518f*(1.f-mark));
            rgb*=grit;
        }
    }else if(in.kind==elements::trackTag()){
        // Ballast is visible between the sleepers. Anchor the speckle
        // in world metres so the train runs across it and never drags it.
        float2 chips=clubGrain(detailMap,p.xy*.3381f,gradX*.3381f,gradY*.3381f);
        float stain=clubGrain(detailMap,p.xy*.0297f,gradX*.0297f,gradY*.0297f).x;
        rgb*=clamp(1.f+.65f*chips.x+.19f*chips.y+.34f*stain,.61f,1.37f);
    }else if(in.kind==elements::stalkTag()){
        // Keep a softly arriving tip from writing full coverage. The
        // single-sample path uses the tapered geometry and colours alone.
        if(cam.centre.w>1.5f)coverage=in.normal.z;
    }else if(in.kind<.5f){
        float2 uv=float2(p.x/24000.f,1.f-p.y/9000.f);
        // Every use of the distance to the core boundary is saturated
        // by 280 m, including the soil, survey and verge transitions.
        float edge=terrainArea==InlandTerrain?-600.f:terrainArea==EastTerrain?600.f:
                   max(max(-p.x,p.x-24000.f),max(-p.y,p.y-9000.f));
        float fade=terrainArea==InlandTerrain?0.f:terrainArea==EastTerrain?1.f:
                   regional.get_width()==10800u?smoothstep(-280.f,0.f,edge):0.f;
        float3 colour=0.f;
        if(fade<1.f)colour=ortho.sample(terrainSampler,uv).rgb;
        if(fade>0.f){
            float3 base=surveyColour<terrainArea>(p,gradX,gradY,cam,regional,country,xcFar,cells);
            colour=mix(colour,base,fade);
        }
        // Weathered stone, grass and harvest grain beyond the mapped
        // close survey. Keep the texture anchored on steep slopes.
        float nationalWater=-1.f;
        if(terrainArea==AllTerrain&&!onSurvey(p.xy)){
            float2 block=(p.xy-xcSW)/12000.f;
            int2 b=int2(floor(block));int layer=(b.x&3)+4*(b.y&3);
            if(all(cells[layer]==b)){
                float2 at=(fract(block)*1200.f+4.f)/1208.f;
                at.y=1.f-at.y;
                nationalWater=country.sample(terrainSampler,at,uint(layer*2),level(0.f)).a;
            }
            if(d<4800.f){
                float2 coord=p.xy+float2(.66f,-.48f)*p.z;
                float2 du=dxRay.xy+float2(.66f,-.48f)*dxRay.z;
                float2 dv=dyRay.xy+float2(.66f,-.48f)*dyRay.z;
                float3 a=detailMap.sample(terrainSampler,coord*.0027f,gradient2d(du*.0027f,dv*.0027f)).rgb;
                float3 b=detailMap.sample(terrainSampler,coord*.0142f,gradient2d(du*.0142f,dv*.0142f)).rgb;
                float3 c=detailMap.sample(terrainSampler,coord*.00049f,gradient2d(du*.00049f,dv*.00049f)).rgb;
                float high=smoothstep(210.f,675.f,p.z);
                float rocky=smoothstep(.045f,.45f,length(in.normal.xy*2.f-1.f));
                float crag=high*rocky;
                float stone=smoothstep(.16f,.9f,crag+.40f*(a.r-b.r)+.27f*(c.r-.5f));
                float grey=dot(colour,float3(.26f,.56f,.18f));
                float3 worn=mix(colour,float3(1.06f,1.04f,1.025f)*grey,stone*.84f);
                float grain=(a.r-.5f)*.56f+(b.g-.5f)*.29f+(c.r-.5f)*.39f;
                float3 weathered=worn*(1.f+clamp(grain,-.29f,.31f)*(.92f+.85f*stone));
                colour=mix(colour,weathered,1.f-smoothstep(2750.f,4800.f,d));
            }
        }
        auto aerial=vista::read(p.xy,gradX,gradY,d,directSun,cam,vistaWide,vistaNear,panels,country,cells);
        float keepCore=smoothstep(-165.f,95.f,edge);
        float flightWeight=aerial.confidence*mix(smoothstep(1650.f,2940.f,d),1.f,keepCore);
        bool turf=aerial.kind==5u||aerial.kind==9u;
        bool apron=aerial.kind==6u;
        bool airstrip=turf||apron;
        if(flightWeight>.0001f){
            float amount=airstrip?.68f:aerial.kind==2u?.53f:.23f;
            amount*=1.f-smoothstep(.02f,.72f,aerial.building);
            colour=mix(colour,aerial.colour,amount*flightWeight);
        }
        float home=d<1450.f&&edge<=0.f?round(ortho.sample(parcels,uv,level(0.f)).a*255.f):0.f;
        float4 use=0.f;
        float publicSurface=0.f;
        if(d<1450.f){
            if(edge<=0.f)use=settlement::weights(ortho,uv,home);
            else{
                float3 area=regionalSurfaces(p.xy,plots);
                use.xy=saturate(area.xy);publicSurface=area.z;
            }
        }
        float w=saturate(dot(use,float4(1)))*(1.f-smoothstep(1100.f,1450.f,d));
        float3 fieldColour=chanctonbury::soil<terrainArea>(colour,p.xy,d,edge,cam.eye.w,observed,fields,ring,materials,
                                quilt,summit,downDetail,paint,cultivation,plots,survey,
                                fieldMaps,in.ray,dxRay,dyRay,cam.sun.xyz,directSun,home,reliefMode,w);
        float3 ground=mix(fieldColour,colour,w);
        float4 landUse=use;
        if(edge>0.f){
            landUse.y=0.f;
            if(w>.002f&&!airstrip&&(use.x>.002f||publicSurface>0.f)){
                // Suppress field grain in the narrow gaps around homes.
                // The 2 m garden mask already respects mapped paving and
                // the oriented sides of the roof plans. Retain local light
                // and seasonal colour while turning dry yards to short turf.
                float2 noise=detailMap.sample(tiles,p.xy*.0063f).rg-.5f;
                float2 fine=detailMap.sample(tiles,p.xy*.0461f).rg-.5f;
                if(publicSurface>0.f){
                    float3 stone=publicSurface==1.f?float3(.528f,.491f,.429f):
                                 publicSurface==2.f?float3(.477f,.464f,.439f):publicSurface==3.f?float3(.514f,.470f,.396f):float3(.518f,.435f,.328f);
                    stone*=1.f+.11f*noise.x+.19f*fine.y-.13f*cam.breeze.wetGround;
                    ground=mix(ground,stone,.78f*w);
                    if(publicSurface>=3.f)landUse.z=use.y*.87f;
                }else{
                    float strength=smoothstep(.066f,.75f,use.x);
                    float fresh=cam.breeze.springCover;
                    float late=cam.breeze.stubble;
                    float3 lawn=mix(float3(.436f,.480f,.294f),float3(.351f,.469f,.218f),fresh);
                    lawn+=cam.breeze.dormant*float3(.018f,-.037f,.039f)+late*float3(.037f,.012f,.011f);
                    lawn*=.95f+.21f*noise.x+.14f*fine.x+.097f*noise.y-.081f*cam.breeze.wetGround;
                    lawn*=.96f+.16f*clamp(ground.g-.27f,-.3f,.42f);
                    float fade=1.f-smoothstep(860.f,1445.f,d);
                    ground=mix(ground,lawn,(.33f+.48f*strength)*fade*smoothstep(.04f,.295f,use.x));
                }
            }
        }
        // The two-metre exclusion mask extends beyond walls and the road
        // deck. Keep plot geometry excluded. Carry only grass or aggregate
        // grain through exposed slivers of the original apron.
        if((home==1.f||home>=6.f)&&d<360.f){
            float verge=smoothstep(.016f,.12f,colour.g-colour.b);
            float amount=(1.f-smoothstep(200.f,360.f,d))*(1.f-saturate(dot(use,float4(1))));
            landUse+=amount*float4(.84f*verge,0,.58f*(1.f-verge),0);
        }
        float2 groundPoint=p.xy;
        if(d<274.f&&home>1.5f&&home<5.5f&&propertyArea.z>0.f&&w>0.f){
            ground=settlement::property(ground,p.xy,d,groundFoot,relief,propertyArea,
                                        lots,lotProfile,landUse,groundPoint);
        }
        ground=settlement::detail(ground,landUse,groundPoint,groundFoot,d,gardens,backGarden,relief);
        float3 initialLight=rgb;
        rgb*=ground;
        float bankDistance=0.f,tarmac=0.f,channel=0.f;
        if(d<2690.f&&onSurvey(p.xy)&&survey.get_width()==3388u){
            float4 q=nearbySample(p.xy,survey);
            float bank=q.r*255.f, path=q.g*255.f,code=q.a*(255.f/32.f);
            bankDistance=(bank-128.f)*.25f;tarmac=path;
            float outside=terrainArea==InlandTerrain?0.f:terrainArea==EastTerrain?1.f:elements::ease((edge+6.f)/11.f);
            float3 viewRay=in.ray/d;
            float foot=cam.forward.w*dot(in.ray,cam.forward.xyz)/sqrt(max(.055f,abs(viewRay.z)));
            // On dry core pixels the regional crop, paving and shadow
            // terms vanish. reachLight noise is bounded by +/-1.01.
            // At 9 m the bank tint vanishes even at peak noise. The
            // second bound also rules out the widest water footprint.
            bool dryCore=outside==0.f&&code<=1.f&&bankDistance>=max(9.f,3.2f+.60f*foot);
            if(!dryCore){
                float shadow=0.f,occ=0.f;
                if(outside>0.f||bank<190.f){
                    // Occluded sky reflections still use the bank survey.
                    // Buildings cast once after applying all ground materials.
                    if(bank<140.f){
                        for(int j=0;j<4;j++){
                            float dist=j==0?3.f:j==1?8.f:j==2?16.f:30.f;
                            float h=nearbyHeight(p.xy+viewRay.xy*dist,survey);
                            occ=max(occ,elements::ease((h+viewRay.z*dist)*.37f));
                        }
                    }
                }
                float fine=detailMap.sample(tiles,p.xy*.064f,level(clamp(log2(max(1.f,32.768f*foot)),0.f,5.f))).r;
                float broad=detailMap.sample(tiles,p.xy*.0098f,level(clamp(log2(max(1.f,5.018f*foot)),0.f,5.f))).r;
                float glint=bank<144.f?detailMap.sample(tiles,p.xy*.108f-float2(cam.breeze.travel*.003f,0.f),
                          level(clamp(log2(max(1.f,55.296f*foot)),0.f,5.f))).r:.5f;
                float2 plotUV=nearbyUV(p.xy);
                float parcel=outside>0.f?floor(plots.sample(parcels,plotUV,level(0.f)).r*255.f+.5f):0.f;
                if(airstrip&&flightWeight>.72f){
                    parcel=0.f;
                    if(turf&&(path>201.f||path<52.f||path==44.f))path=44.f;
                }
                // The field direction can also come from an extensive patch
                // of upland grazing. Keep the boundaries but suppress cereal
                // drills and machine passes above the arable belt.
                float northLimit=smoothstep(387000.f,615000.f,p.y);
                float rise=smoothstep(248.f-68.f*northLimit,410.f-109.f*northLimit,p.z);
                float grade=length(in.normal.xy*2.f-1.f);
                float drill=1.f-max(rise,smoothstep(.194f,.359f,grade));
                auto coat=elements::reachLight(cam.breeze,p.x,p.y,d,foot,viewRay.x,viewRay.y,viewRay.z,
                            cam.sun.x,cam.sun.y,cam.sun.z,rgb.r,rgb.g,rgb.b,bank,path,code,shadow,occ,
                            fine,broad,glint,outside,parcel,drill);
                float rim=0.f;
                if(parcel>=32.f&&bank>=141.f&&path<59.f&&q.b*255.f<=14.f&&d<2580.f){
                    float2 cultivation=plots.sample(skyLayer,plotUV,level(0.f)).gb*255.f;
                    rim=cultivation.x;
                    auto wind=cam.breeze;
                    if(wind.load>.001f&&parcel>=64.f&&parcel<128.f){
                        float2 axis=float2(wind.east,wind.north);
                        wind.load*=elements::fieldExposure(nearbyHeight(p.xy-6.f*axis,survey),
                            nearbyHeight(p.xy-14.f*axis,survey),nearbyHeight(p.xy-29.f*axis,survey));
                    }
                    float eligible=parcel>=96.f&&parcel<192.f?drill:1.f;
                    coat=elements::pastureLight(wind,coat,p.x,p.y,d,foot,parcel,rim,bank,path,q.b*255.f,shadow,fine,broad,outside*eligible,cultivation.y);
                }
                rgb=float3(coat.r,coat.g,coat.b);
                if(bankDistance<.27f&&path<28.f)
                    rgb=shelteredWater(rgb,p,viewRay,d,foot,occ,bankDistance,cam,detailMap,nearHills,farHills);
                if(reliefMode>1u&&parcel>=64.f&&parcel<96.f&&bank>149.f&&path<4.f&&q.b<.02f&&d<860.f&&p.z>68.f){
                    float pixel=max(foot,max(groundFoot,max(abs(dxRay.z),abs(dyRay.z))));
                    rgb=scarpMeadow(rgb,p,d,pixel,rim,fine,broad,directSun,cam,nearHills);
                }
                // Regional parking is paved inside reachLight. Apply the
                // filtered stone residual after its surface colour is resolved.
                if(edge>0.f&&use.y>.001f&&publicSurface<3.f)
                    rgb=settlement::detail(rgb,float4(0,use.y,0,0),p.xy,groundFoot,d,gardens,backGarden,relief);
            }
        }
        if(flightWeight>.001f){
            float distanceMix=smoothstep(860.f,2050.f,d);
            float3 surface=aerial.colour;
            // Real roofs, moving cars and shaded trees take over at low
            // level. Retain the prior bank, tide and path treatments there.
            if(airstrip){
                float grain=detailMap.sample(tiles,p.xy*.086f,gradient2d(gradX*.086f,gradY*.086f)).r-.5f;
                surface*=1.f+grain*(apron?.26f:.34f)*(1.f-smoothstep(.55f,3.f,groundFoot));
                bool pathVisible=tarmac>51.f&&tarmac<196.f;
                if(panels[25].x>0&&d<2020.f){
                    float4 resolved=vista::edgePaint(p.xy,gradX,gradY,d,surface,aerial,panels,vistaNear,detailMap);
                    surface=resolved.rgb;
                    distanceMix=max(distanceMix,resolved.w);
                    if(apron)pathVisible=false;
                }
                if(!pathVisible)distanceMix=max(distanceMix,turf?.76f:.95f);
            }
            // Beyond the nearby individual sprays the 3D trees use one
            // main crown per ten metres. Keep the measured canopy between
            // them, including low clipped growth with little cast shadow.
            // A roof, road or unrelated field edge must not gain a hedge.
            if(!airstrip&&edge>0.f&&!(tarmac>51.f&&tarmac<196.f)){
                float bush=smoothstep(.009f,.062f,surface.g-surface.r)*
                           smoothstep(.027f,.102f,surface.g-surface.b);
                float foliage=bush*max(aerial.building,.78f*float(aerial.kind>20u));
                float shoulder=smoothstep(88.f,332.f,d)*.94f*foliage;
                float worn=aerial.kind==14u?smoothstep(396.f,936.f,d)*.89f:0.f;
                float verge=aerial.kind==13u?smoothstep(248.f,813.f,d)*.64f:0.f;
                distanceMix=max(distanceMix,max(shoulder,max(worn,verge)));
            }
            float cover=distanceMix*flightWeight;
            if(aerial.kind==3u||aerial.kind==15u)cover*=smoothstep(1400.f,2590.f,d);
            rgb=mix(rgb,initialLight*surface,cover);
        }
        if(terrainArea==AllTerrain&&edge>250.f&&p.z>26.f)
            rgb=upland::weather(rgb,initialLight,p,in.normal.xy*2.f-1.f,d,dxRay,dyRay,aerial,
                 onSurvey(p.xy)?bankDistance:32.f,channel,tarmac,directSun,cam.sun.xyz,
                 cam.breeze.wetGround,cam.breeze.springCover,scarps,country,cells);
        if(rockWindow.z>0.f&&d<1780.f)
            rgb=cutStone(rgb,initialLight,p,in.normal.xy*2.f-1.f,d,max(groundFoot,max(abs(dxRay.z),abs(dyRay.z))),
                         tarmac,channel,cam.breeze.wetGround,detailMap,rockMask,rockWindow);
        if(terrainArea==AllTerrain&&(p.z<3.4f||nationalWater>.05f)&&regional.get_width()==10800u){
            float2 oceanUV=float2(p.x+438000.f,907800.f-p.y)/float2(648000.f,1020000.f);
            float salinity=mix(p.y<2400.f?saltWeight(regional,p.xy,groundFoot):0.f,xcFar.sample(skyLayer,oceanUV,level(0.f)).a,rimWeight(p.xy));
            float salt=salinity*(1.f-smoothstep(1.7f,3.4f,p.z));
            if(nationalWater>=0.f){
                float close=smoothstep(.11f,.93f,nationalWater);
                salt=mix(close,salt,smoothstep(6200.f,10900.f,d));
            }
            if(salt>.001f){
                float sparkle=0.f;
                float3 ocean=channelSurface(p.xy,in.ray/d,groundFoot,cam,detailMap,sparkle);
                channel=salt;seaReflection=salt;seaGlint=sparkle*salt;
                rgb=mix(rgb,ocean,salt);
            }
        }
        bool historic= p.y< -9700.f&&p.x>48400.f&&p.x<53600.f;
        if(terrainArea==AllTerrain&&!historic&&p.z<265.f&&d<7120.f)
            rgb=vista::littoral(rgb,p,in.normal.xy*2.f-1.f,cross(dxRay,dyRay),d,max(groundFoot,max(abs(dxRay.z),abs(dyRay.z))),
                      bankDistance,channel,tarmac,directSun,cam,detailMap,reliefMode>1u,foreshore,panels);
        if(terrainArea==AllTerrain&&historic&&d<5110.f)
            rgb=haven(rgb,p,in.normal.xy*2.f-1.f,d,max(groundFoot,max(abs(dxRay.z),abs(dyRay.z))),
                      bankDistance,channel,tarmac,directSun,cam,detailMap,reliefMode>1u);
        auto local=elements::airside(p.x,p.y);
        if(terrainArea==AllTerrain&&local.u>=0.f&&clubs.get_width()==2304u){
            float2 tile=float2(local.u,local.v)/float2(2304.f,4096.f);
            float pitch=local.v>=2400.f&&local.u<1560.f?.5f:1.f;
            float2 step=float2(1.f/2304.f,-1.f/4096.f)*pitch;
            float4 lay=clubs.sample(terrainSampler,tile,gradient2d(gradX*step,gradY*step));
            float2 bits=0.f;
            if(groundFoot<3.4f&&lay.a>.001f){
                float2 metres=float2(local.u,-local.v)/pitch;
                bits=clubGrain(detailMap,metres*.213f,gradX*.213f,gradY*.213f);
            }
            float noise=.5f+bits.x;
            float grain=bits.x*(1.f-smoothstep(.24f,3.4f,groundFoot));
            // CoreGraphics has premultiplied the airfield atlas already.
            bool lasham=local.v<1424.f;
            float tint=lasham?mix(.213f,.102f,smoothstep(.32f,1.66f,groundFoot)):.315f;
            rgb=rgb*(1.f-lay.a)+lay.rgb*(1.f+grain*tint);
            if(lasham){
                // Preserve the dry, warm patches seen between the grass strips.
                float green=smoothstep(.018f,.071f,lay.g-lay.b)*lay.a;
                // Clumped grass and recent cuts have different nap and
                // colour. Neither uses the paving's grain on its own.
                float tuft=0.f;
                if(green>.01f&&groundFoot<2.f){
                    float2 site=p.xy-float2(-35073.9f,35501.5f);
                    tuft=elements::turfPatch(.46f*site.x-.11f*site.y,.64f*site.y+.13f*site.x)-.5f;
                    float lean=elements::turfPatch(.175f*site.x+.176f*site.y,.118f*site.y-.19f*site.x);
                    tuft=(.46f+.92f*lean)*tuft*(1.f-smoothstep(.34f,2.f,groundFoot));
                }
                rgb+=green*(tuft*float3(.057f,.043f,.016f)+cam.breeze.stubble*float3(.058f,.016f,.019f)
                    +cam.breeze.dormant*float3(-.013f,-.049f,-.008f));
                rgb=airfieldSward(rgb,p.xy-float2(-35073.9f,35501.5f),groundFoot,
                                   green,grain,cam.breeze.springCover,cam.breeze.dormant,cam.breeze.wetGround,reliefMode>=2u);
                float3 lowRay=in.ray/max(d,.01f);
                if(reliefMode>1u&&green>.017f){
                    // Backlight on mown grass and a cool shadow on the
                    // near face of longer swaths. Keep nap in world space.
                    float2 axis=float2(.99567133f,.09294413f);
                    float2 side=float2(.09294413f,-.99567133f);
                    float2 here=p.xy-float2(-35073.9f,35501.5f);
                    float t=dot(here,axis),r=dot(here,side);
                    float lawn=smoothstep(21.5f,23.7f,abs(r))*(1.f-smoothstep(131.f,170.f,abs(r)));
                    float low=1.f-smoothstep(.07f,.62f,abs(lowRay.z));
                    float age=elements::turfPatch(t*.078f,r*.131f+.034f*t);
                    float nb=elements::turfPatch(t*.183f-.251f*r,r*.35f);
                    float windrow=sin(r*.863f+1.56f*age+.38f*nb);
                    float pattern=low*lawn*green*(1.f-smoothstep(.21f,3.2f,groundFoot));
                    float shine=saturate(.32f+.81f*dot(cam.sun.xy,lowRay.xy)+.17f*windrow);
                    float light=directSun*shine*(.031f+.054f*age+.036f*tuft);
                    float grazed=.056f*(nb-.5f)+.10f*tuft+.014f*windrow+.086f*grain;
                    rgb+=pattern*(float3(.89f,.935f,.51f)*light+float3(.83f,.72f,.38f)*grazed);
                }
                rgb=lashamStrip(rgb,p.xy,gradX,gradY,groundFoot,grain,noise,cam.breeze.wetGround,detailMap,
                                lowRay,cam.sun.xyz,directSun,reliefMode>1u);
            }else if(local.main){
                float bars=elements::runwayWhite(p.x,p.y,groundFoot);
                rgb=mix(rgb,float3(.84f,.834f,.771f)+grain*.13f,bars*.952f);
            }
        }
    }
    if(in.arrival<1.f){
        coverage*=saturate(in.arrival);
        if(coverage<=.001f)discard_fragment();
        if(cam.centre.w<1.5f){
            // The one-sample path has no alpha-to-coverage. A stationary
            // subpixel pattern gives it intermediate levels too.
            float rank=fract(52.982f*fract(.06711f*in.clip.x+.005837f*in.clip.y));
            if(coverage<rank)discard_fragment();
        }
    }
    if(groundReceiver){
        // A slope facing the sun can catch light even at a low elevation.
        // Soft roll-off on bright straw and vivid grass keeps the texture.
        float light=clamp(terrainLight.y*1.18f,-.30f,.255f);
        rgb*=1.f+light*directSun*smoothstep(0.f,.09f,cam.sun.z);
        float luma=dot(rgb,float3(.24f,.67f,.09f));
        float peak=max(max(rgb.r,rgb.g),rgb.b);
        float chroma=peak-min(min(rgb.r,rgb.g),rgb.b);
        float green=smoothstep(.04f,.23f,rgb.g-max(rgb.r,rgb.b));
        float satLoss=.14f*smoothstep(.15f,.38f,chroma)+.085f*green;
        rgb=mix(rgb,float3(luma),satLoss);
        float excess=max(0.f,peak-.64f);
        rgb*=1.f-(excess*excess)/((.52f+excess)*max(.64f,peak));
    }
    float openSky=1.f;
    if(groundReceiver&&d<1910.f){
        float2 crown=canopyLight(p.xy,d,groundFoot,cam.render.x,bake,closeMask,wideMask);
        float occ=0.f;
        if(directSun>0.f||crown.y>0.f){
            occ=houseMask(in.ray,dxRay,dyRay,d,-1.f,cam,roofs,actorFrame);
            if(occ<1.f)occ=max(occ,movingShade(in.ray,dxRay,dyRay,d,cam,actors,actorFrame));
        }
        float sunlit=skylight::castFade(d,cam.sun.z,directSun);
        // A single cast term prevents a double shadow against a house.
        float shade=max(occ,.92f*crown.x)*(1.f-.47f*seaReflection);
        rgb*=1.f-float3(.425f,.370f,.275f)*shade*sunlit;
        openSky=1.f-saturate(shade);
        // Visible sky still matters under cloud. Shelter acts on remaining
        // light, attenuated over existing roof shade and in deep cast shadow.
        float shelter=crown.y*(1.f-.52f*occ)*(1.f-.28f*saturate(shade*sunlit));
        rgb*=1.f-float3(.295f,.265f,.225f)*shelter;
    }
    if(!groundReceiver&&in.kind==1.5f&&d<1910.f&&directSun>0.f){
        float3 facing=cross(dxRay,dyRay);
        facing*=rsqrt(max(dot(facing,facing),1.e-22f));
        if(dot(facing,in.ray)>0.f)facing=-facing;
        float key=dot(facing,cam.sun.xyz);
        float occ=key>.06f?houseMask(in.ray,dxRay,dyRay,d,key,cam,roofs,actorFrame):0.f;
        rgb*=1.f-float3(.41f,.36f,.26f)*occ*skylight::castFade(d,cam.sun.z,directSun)*smoothstep(.06f,.28f,key);
        openSky=(1.f-occ)*smoothstep(0.f,.23f,key);
    }
    if(groundReceiver||in.kind==1.5f||in.kind==1.f)
        rgb=groundBackscatter(rgb,p,cam,directSun*openSky,projection);
    auto grade=skylight::summer(rgb.r,rgb.g,rgb.b,d,in.kind<.5f||in.kind>elements::lineTag());
    rgb=float3(grade.r,grade.g,grade.b);
    if(day){
        auto k=skylight::outdoor(directSun,cam.sun.z);
        // Unbounded illumination and airlight go into the same radiance
        // buffer as the direct sun, glass and pilot. Preserve HDR glints.
        rgb=linearLight(rgb)*linearLight(float3(k.r,k.g,k.b)*ridgeFill(terrainLight.x,cam));
        rgb+=float3(1.f,.905f,.723f)*(seaGlint*directSun);
        // A forward canopy flasher emits light even in cloud shadow. Keep
        // intervening air, rain, cloud and camera exposure in the path.
        if(in.kind==1.06640625f)rgb=in.c;
        float glare=dot(normalize(in.ray),cam.sun.xyz);
        float direct=1.f;
        if(!clear&&d>260.f&&d<8400.f)direct=beamAt(cam.eye.xyz+.54f*in.ray,cam,castLight);
        auto air=skylight::airlight(glare,cam.eye.z,d,direct,cam.sun.z);
        rgb=mix(linearLight(float3(air.r,air.g,air.b))*1.28f,rgb,aerialTransmission(d,p.z,glare,cam));
        float airPath=d;
        if(!clear&&(cam.eye.z>500.f||p.z>500.f||cam.motion.z>=8.f||cam.breeze.extinction>0.f)){
            float2 uv=onscreen(in.clip.xy,cam);
            float2 rg=depthCloud.sample(firstHit,uv,level(0.f)).rg;
            float front=(rg.x+rg.y*256.f)*255.f;
            if(front>0.f&&d>front){
                rgb=throughCloud(rgb,uv,water,in.ray/d,front,cam,projection,airPath);
            }
        }
        rgb=scatterPath<clear>(rgb,in.ray/d,airPath,cam,castLight,nearHills,farHills);
        if(!clear)rgb=scatterRain(rgb,onscreen(in.clip.xy,cam),in.ray/d,d,cam,depthCloud,castLight,nearHills,farHills);
        if(!clear)rgb=fogVolume(rgb,in.ray/d,airPath,cam);
        return displayColour(rgb,coverage);
    }
    rgb+=float3(1.f,.91f,.78f)*(.28f*seaGlint*directSun);
    rgb*=1.f-float3(.46f,.407f,.315f)*(1.f-terrainLight.x);
    float cloud=detailMap.sample(tiles,(p.xy-cam.motion.xy*1800.f)*.000119f).r;
    rgb*=float3(.79f,.816f,.88f)+float3(.27f,.239f,.156f)*smoothstep(.28f,.68f,cloud);
    rgb=mix(linearLight(haze)*1.28f,linearLight(rgb),aerialTransmission(d,p.z,dot(in.ray/d,cam.sun.xyz),cam));
        rgb=scatterPath(rgb,in.ray/d,d,cam,castLight,nearHills,farHills);
    return displayColour(rgb,coverage);
}
fragment float4 landColour(Vary in [[stage_in]],constant Camera& cam [[buffer(1)]],texture2d<float> ortho [[texture(0)]],texture2d<float> detailMap [[texture(2)]],texture2d<float> dials [[texture(3)]],texture2d<float> woodland [[texture(4)]],texture2d<float> observed [[texture(5)]],texture2d<float> masonry [[texture(6)]],
        texture2d<float> water [[texture(7)]], texture2d<float> depthCloud [[texture(8)]],
        texture2d<float> cultivation [[texture(10)]], texture2d<float> regional [[texture(11)]],texture2d<float> survey [[texture(12)]],texture2d<float> plots [[texture(13)]], texture2d<float> castLight [[texture(9)]],
        texture2d<float> fields [[texture(18)]], texture2d<float> ring [[texture(19)]], texture2d<float> materials [[texture(20)]], texture2d<float> quilt [[texture(21)]], texture2d<float> summit [[texture(22)]], texture2d<float> downDetail [[texture(23)]], texture2d<float> paint [[texture(24)]],texture2d_array<float> fieldMaps [[texture(25)]],
        constant float4* bake [[buffer(2)]],texture2d<float> closeMask [[texture(26)]],texture2d<float> wideMask [[texture(27)]],
        texture2d<float> gardens [[texture(28)]],texture2d<float> backGarden [[texture(29)]],
        texture2d<float> lots [[texture(30)]],constant float4& propertyArea [[buffer(3)]],
        texture2d<float> lotProfile [[texture(17)]],constant uint& reliefMode [[buffer(4)]],
        texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]],depth2d<float> aircraftDepth [[texture(15)]],
        texture2d<float> projection [[texture(31)]],depth2d<float> roofs [[texture(32)]],constant SlopeField& flow [[buffer(6)]],texture2d<float> clubs [[texture(33)]],
        depth2d<float> actors [[texture(34)]],constant float4* actorFrame [[buffer(7)]],
        texture2d<float> crewAtlas [[texture(35)]],texture2d<float> portrait [[texture(36)]],texture2d_array<float> country [[texture(37)]],texture2d<float> xcFar [[texture(38)]],constant int2* cells [[buffer(8)]],texture2d_array<float> vistaWide [[texture(39)]],texture2d_array<float> vistaNear [[texture(40)]],texture2d_array<float> foreshore [[texture(41)]],texture2d<float> scarps [[texture(42)]],constant int4* panels [[buffer(9)]],texture2d<float> rockMask [[texture(43)]],constant float4& rockWindow [[buffer(10)]]) {
    if(in.kind==2.0625f)return faceLight(in,cam,portrait,aircraftDepth,nearHills,farHills);
    auto lit=surfaceColour<AllTerrain>(in,cam,ortho,detailMap,dials,woodland,observed,masonry,water,depthCloud,cultivation,regional,survey,plots,castLight,fields,ring,materials,quilt,summit,downDetail,paint,fieldMaps,bake,closeMask,wideMask,gardens,backGarden,lots,propertyArea,lotProfile,reliefMode,nearHills,farHills,aircraftDepth,projection,roofs,clubs,actors,actorFrame,crewAtlas,country,xcFar,cells,vistaWide,vistaNear,foreshore,scarps,panels,rockMask,rockWindow);
    return in.kind==0.f?slopeTint(lit,in.ray,cam,flow):lit;
}
// Export three fragment entry points with the same binding layout.
// Use a single declaration so adding a texture cannot desynchronise them.
#define DOWNS_TERRAIN(name, region, clearAir)  \
fragment float4 name(Vary in [[stage_in]],constant Camera& cam [[buffer(1)]],texture2d<float> ortho [[texture(0)]],texture2d<float> detailMap [[texture(2)]],texture2d<float> dials [[texture(3)]],texture2d<float> woodland [[texture(4)]],texture2d<float> observed [[texture(5)]],texture2d<float> masonry [[texture(6)]], \
        texture2d<float> water [[texture(7)]], texture2d<float> depthCloud [[texture(8)]], \
        texture2d<float> cultivation [[texture(10)]], texture2d<float> regional [[texture(11)]],texture2d<float> survey [[texture(12)]],texture2d<float> plots [[texture(13)]], texture2d<float> castLight [[texture(9)]], \
        texture2d<float> fields [[texture(18)]], texture2d<float> ring [[texture(19)]], texture2d<float> materials [[texture(20)]], texture2d<float> quilt [[texture(21)]], texture2d<float> summit [[texture(22)]], texture2d<float> downDetail [[texture(23)]], texture2d<float> paint [[texture(24)]],texture2d_array<float> fieldMaps [[texture(25)]], \
        constant float4* bake [[buffer(2)]],texture2d<float> closeMask [[texture(26)]],texture2d<float> wideMask [[texture(27)]], \
        texture2d<float> gardens [[texture(28)]],texture2d<float> backGarden [[texture(29)]], \
        texture2d<float> lots [[texture(30)]],constant float4& propertyArea [[buffer(3)]], \
        texture2d<float> lotProfile [[texture(17)]],constant uint& reliefMode [[buffer(4)]], \
        texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]],depth2d<float> aircraftDepth [[texture(15)]], \
        texture2d<float> projection [[texture(31)]],depth2d<float> roofs [[texture(32)]],constant SlopeField& flow [[buffer(6)]],texture2d<float> clubs [[texture(33)]], \
        depth2d<float> actors [[texture(34)]],constant float4* actorFrame [[buffer(7)]], \
        texture2d<float> crewAtlas [[texture(35)]],texture2d_array<float> country [[texture(37)]],texture2d<float> xcFar [[texture(38)]],constant int2* cells [[buffer(8)]],texture2d_array<float> vistaWide [[texture(39)]],texture2d_array<float> vistaNear [[texture(40)]],texture2d_array<float> foreshore [[texture(41)]],texture2d<float> scarps [[texture(42)]],constant int4* panels [[buffer(9)]],texture2d<float> rockMask [[texture(43)]],constant float4& rockWindow [[buffer(10)]]) { \
    in.kind=0.f;in.arrival=1.f; \
    auto lit=surfaceColour<region,clearAir>(in,cam,ortho,detailMap,dials,woodland,observed,masonry,water,depthCloud,cultivation,regional,survey,plots,castLight,fields,ring,materials,quilt,summit,downDetail,paint,fieldMaps,bake,closeMask,wideMask,gardens,backGarden,lots,propertyArea,lotProfile,reliefMode,nearHills,farHills,aircraftDepth,projection,roofs,clubs,actors,actorFrame,crewAtlas,country,xcFar,cells,vistaWide,vistaNear,foreshore,scarps,panels,rockMask,rockWindow); \
    return in.kind==0.f?slopeTint(lit,in.ray,cam,flow):lit; \
}
DOWNS_TERRAIN(terrainColour, AllTerrain,false)
DOWNS_TERRAIN(inlandColour, InlandTerrain,false)
DOWNS_TERRAIN(clearInland, InlandTerrain,true)
DOWNS_TERRAIN(eastColour, EastTerrain,false)
#undef DOWNS_TERRAIN


inline float3 cabinAxes(float3 v,constant float4* frame){
    return float3(dot(v,frame[0].xyz),dot(v,frame[1].xyz),dot(v,frame[2].xyz));
}
inline float3 cabinPoint(float3 v,constant float4* frame){
    return cabinAxes(v,frame)+float3(frame[0].w,frame[1].w,frame[2].w);
}
vertex GlassVary glassVertex(uint i [[vertex_id]],device const Vertex* all [[buffer(0)]],
        constant Camera& cam [[buffer(1)]],constant float4* frame [[buffer(3)]]){
    Vertex v=all[i];float3 ray=v.p;
    if(i>=uint(cam.residual.w))ray-=cam.residual.xyz;
    GlassVary out;
    out.clip=float4(dot(ray,cam.right.xyz)/cam.right.w,dot(ray,cam.up.xyz)/cam.up.w,.045f,dot(ray,cam.forward.xyz));
    out.ray=ray;out.c=v.c;out.normal=v.n;out.kind=v.kind;
    out.local=cabinPoint(ray,frame);
    return out;
}
// A virtual eye above the pilot sees the top of the hood, sill, panel
// and lap together. The normal of the real curved bubble still determines
// which portion of that view is returned to each eye ray.
inline float3 cabinProject(float3 p){
    float3 v=p-float3(0.f,.075f,.32f);
    float y=.80f*v.y+.60f*v.z;
    float w=.60f*v.y-.80f*v.z;
    return float3(v.x/.98f,y/1.12f,w);
}
vertex Vary cabinVertex(uint i [[vertex_id]],device const Vertex* all [[buffer(0)]],constant float4* frame [[buffer(3)]]){
    Vertex v=all[i];float3 q=cabinProject(cabinPoint(v.p,frame));
    Vary out;
    out.clip=float4(q.xy,.06f,q.z);
    out.ray=v.p;out.c=v.c;out.normal=v.n;out.kind=v.kind;out.arrival=1.f;
    out.pilotN=(v.kind>=3.0625f&&v.kind<=3.25f)?pilotNormal(v.n.z):float3(0.f);
    if(v.kind==3.125f)skinVary(out,v.n.xy);
    return out;
}
fragment float4 cabinColour(Vary in [[stage_in]],constant Camera& cam [[buffer(1)]],
        texture2d<float> detailMap [[texture(2)]],texture2d<float> dials [[texture(3)]],depth2d<float> aircraftDepth [[texture(15)]],
        texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]]){
    float3 c=instrumentColour(in,cam,dials,detailMap,aircraftDepth,nearHills,farHills).rgb;
    // A sunlit sleeve or coaming is much brighter than a shaded dial.
    // Preserve small returns from the emissive displays in cloud shadow.
    if(in.kind==3.5f||in.kind==3.625f)c*=.55f;
    else if(in.kind==3.75f)c*=.68f;
    else if(in.kind==3.0625f||in.kind==3.125f){
        // The curved acrylic sees the arm at a different angle to the
        // forward camera. The skin shader includes a view-dependent
        // sheen. Carry mainly the diffuse part into this second view.
        float warm=dot(c,float3(.273f,.643f,.084f));
        c=mix(float3(warm),c,.72f)*(.61f-.16f*smoothstep(.12f,.53f,warm));
    }
    return float4(c,1.f);
}
inline float4 cabinReturn(float3 p,float3 d,texture2d<float> cabinet){
    if(d.z>=-.06f)return 0.f;
    // Continuous proxy for the raised coaming forward and the lower sill
    // and lap to either side. No discrete depth layers during a head turn.
    float raised=smoothstep(.12f,.58f,p.y+.39f*d.y);
    float plane=.355f-.185f*raised;
    float t=max(.025f,(p.z+plane)/-d.z);
    float3 q=cabinProject(p+d*t);
    if(q.z<=.06f)return 0.f;
    float2 uv=.5f+float2(.5f,-.5f)*q.xy/q.z;
    float rim=.5f-max(abs(uv.x-.5f),abs(uv.y-.5f));
    if(rim<=0.f)return 0.f;
    constexpr sampler cabin(coord::normalized,address::clamp_to_zero,filter::linear);
    // A soft return at infinity focus with a weaker, very slightly
    // displaced contribution from the opposite face of the acrylic.
    float4 a=cabinet.sample(cabin,uv,level(0.f));
    float2 texel=1.f/float2(cabinet.get_width(),cabinet.get_height());
    // Close reflections spread more than distant ones when the eye is
    // set on the landscape. Integrate premultiplied colour AND coverage
    // across the return, before dividing out the transparent background.
    float2 radius=texel*mix(1.86f,.91f,smoothstep(.22f,1.03f,t));
    float4 b=cabinet.sample(cabin,uv+float2(.44f,1.12f)*radius,level(0.f));
    float4 c=cabinet.sample(cabin,uv+float2(.99f,-.35f)*radius,level(0.f));
    float4 e=cabinet.sample(cabin,uv-float2(.38f,.78f)*radius,level(0.f));
    float4 g=cabinet.sample(cabin,uv-float2(.93f,-.47f)*radius,level(0.f));
    float4 f=.27f*a+.23f*b+.17f*c+.166f*e+.164f*g;
    float fade=smoothstep(.06f,.32f,-d.z)*smoothstep(0.f,.095f,rim)*(1.f-smoothstep(.94f,1.5f,t));
    return float4(f.rgb/max(f.a,.01f),f.a*fade);
}
inline float handling(float3 p,bool panel,texture2d<float> residue,float dist){
    float2 base,uv;
    if(panel){
        base=float2(.25f,.75f);
        uv=float2(p.y-.22f,p.z+.152f+.144f*(p.y-.22f))/.20f;
    }else if(p.z>.045f){
        base=float2(.75f,.75f);
        uv=float2(p.x,p.y-.056f)/.22f;
    }else if(abs(p.x)>.19f){
        base=float2(p.x<0.f?.25f:.75f,.25f);
        uv=float2(p.y-.596f,p.z+.235f+.165f*(p.y-.596f))/.30f;
    }else return 0.f;
    if(any(abs(uv)>.47f))return 0.f;
    constexpr sampler fingers(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear);
    float mip=clamp(.52f+dist*2.1f,.8f,2.8f);
    float mark=residue.sample(fingers,base+.5f*uv,level(mip)).r;
    float blur=residue.sample(fingers,base+.5f*uv,level(mip+1.65f)).r;
    return .64f*mark+.36f*blur;
}
// A material coordinate on the blown hood, measured across the shell and
// along its length. This is evaluated on the actual panes, never in screen
// space. The moving pane and hinged scoop use their inverse transforms.
inline float4 rainRandom(float2 cell){
    float4 q=fract(cell.xyxy*float4(.1031f,.11369f,.13787f,.1099f));
    q+=dot(q,q.wzxy+19.19f);
    return fract((q.xxyz+q.yzzw)*q.zywx);
}
// Signed lens slope, edge strength, coverage. Faster rivulets entrain
// smaller beads. Even the longest wake stays inside the moving cell.
// Keep the three invocations shared. Inlining all the bead, wake and
// speck arithmetic into the reflection shader puts pressure on registers
// for *every* canopy pixel on the M1, including completely dry passes.
__attribute__((noinline)) float4 rainLane(float2 uv,float2 pitch,float radius,float speed,float travel,
                       float load,float airflow,float blur,float salt){
    float2 grid=uv/pitch+salt;
    float lane=floor(grid.x);
    float2 drift=rainRandom(float2(lane,salt)).xy;
    float phase=travel*(speed/pitch.y)*(.43f+.87f*drift.y);
    // Uneven wetting makes the head hesitate and surge. The derivative
    // stays positive even at the slowest part of the run.
    grid.y+=drift.x+phase+.105f*sin(3.55f*phase);
    float4 rand=rainRandom(floor(grid));
    float live=smoothstep(0.f,.105f,load-.86f*rand.w);
    if(live<=0.f)return 0.f;
    float run=airflow*min(1.f,speed*175.f);
    float2 p=(fract(grid)-float2(.26f+.48f*rand.x,.20f+(.60f-.48f*run)*rand.y))*pitch;
    float r=radius*(.46f+.54f*rand.z)*(.81f+.19f*load);
    float l=run*(.13f+.49f*rand.z)*pitch.y;
    if(abs(p.x)>2.25f*r+blur||p.y< -1.58f*(r+blur)||p.y>max(l,3.25f*(r+blur)))return 0.f;
    float t=run*saturate(p.y/max(.0001f,l));
    float ripple=rand.x*74.f+p.y*327.f;
    p.x+=r*t*(.92f*sin(.29f*ripple)+.33f*sin(ripple));
    float2 d=float2(p.x,p.y/(1.f+run*(p.y>0.f?2.25f:.58f)));
    float radial=length(d);
    float mask=(1.f-smoothstep(r-blur,r+blur,radial))*min(1.f,r/blur);
    float2 slope=d/r;
    if(p.y>0.f&&p.y<l){
        float strand=r*(.31f+.19f*sin(ripple)+.085f*sin(2.31f*ripple))*(1.f-.57f*t);
        float tail=(1.f-smoothstep(strand-blur,strand+blur,abs(p.x)))*min(1.f,strand/blur);
        tail*=.78f*run*(1.f-smoothstep(.62f,1.f,t));
        slope=mix(slope,float2(p.x/max(strand,.00012f),.22f*cos(ripple)),smoothstep(.15f,1.1f,p.y/r));
        mask=max(mask,tail);
    }
    return float4(clamp(slope,-1.f,1.f),saturate(radial/r),mask*live);
}
inline float4 wetHood(float4 glass,float3 p,bool panel,float4 water,float3 ray,float3 ambient,
                       float beam,float distance,constant Camera& cam,constant float4* frame){
    float angle=atan2(p.x,p.z+.226f+.156f*p.y);
    float2 uv=float2(.302f*angle*(1.f+.082f*p.y),p.y*(1.f+.035f*p.y));
    if(panel)uv+=float2(.37f,.28f);
    float flow=smoothstep(1.5f,23.f,water.w);
    // The phase is an integral of true airspeed, so slowing down cannot
    // reverse the water. Fixed beads linger after the moving film drains.
    float load=saturate(.73f*sqrt(water.x)+.32f*water.y*water.y);
    float film=saturate(.76f*water.y+.24f*water.x);
    float blur=clamp(.00035f+.65f*distance*cam.forward.w,.00039f,.00145f);
    float4 drop=rainLane(uv,float2(.031f,.161f),.00235f,.0084f,water.z,load,flow,blur,4.24f);
    float4 bead=rainLane(uv,float2(.014f,.042f),.00139f,.0032f,water.z,load,flow,blur,38.07f);
    float4 speck=rainLane(uv,float2(.0084f,.011f),.00068f,0.f,0.f,film,0.f,blur,12.51f);
    if(bead.w>drop.w)drop=bead;
    if(speck.w>drop.w)drop=speck;
    if(drop.w<=0.f)return glass;
    // A curved bead inverts the bright sky and dark earth across its
    // centre. Refract an environment approximation rather than rendering
    // a duplicate of the landscape just for the drops.
    float3 across=cos(angle)*frame[0].xyz-sin(angle)*frame[2].xyz;
    float3 along=frame[1].xyz-(.12f+.21f*p.y)*frame[2].xyz;
    float3 bend=across*drop.x+along*drop.y;
    float3 through=normalize(ray-.72f*bend);
    float horizon=smoothstep(-.11f,.13f,through.z);
    float day=skylight::daylight(cam.sun.z);
    float3 sky=day*float3(.38f,.49f,.61f)+.43f*ambient;
    float3 tint=mix(day*float3(.036f,.051f,.039f),sky,horizon);
    float edge=smoothstep(.36f,.95f,drop.z);
    float alignment=dot(through,cam.sun.xyz);
    float glow=beam*(.116f/(1.f+59.f*(1.f-alignment))+2.5f*exp2(-260.f*(1.f-alignment)));
    tint=tint*(1.f-.51f*edge)+float3(1.f,.91f,.76f)*glow;
    float catchLight=smoothstep(.18f,.68f,-bend.z)*(1.f-smoothstep(.66f,.98f,-bend.z));
    tint+=day*float3(.79f,.88f,.98f)*catchLight;
    float weight=drop.w*(.21f+.36f*edge+.21f*catchLight);
    float alpha=weight+(1.f-weight)*glass.a;
    return float4((glass.rgb*glass.a*(1.f-weight)+tint*weight)/alpha,alpha);
}
fragment float4 glassColour(GlassVary in [[stage_in]],texture2d<float> sky [[texture(1)]],texture2d<float> water [[texture(7)]],texture2d<float> depthCloud [[texture(8)]],texture2d<float> projection [[texture(31)]],constant Camera& cam [[buffer(1)]],
       constant float4& wet [[buffer(5)]],
       constant float4* frame [[buffer(3)]],constant float& reflections [[buffer(4)]],texture2d<float> marks [[texture(0)]],
       texture2d<float> residue [[texture(2)]],texture2d<float> cabinet [[texture(3)]],
       depth2d<float> aircraftDepth [[texture(15)]],texture2d<float> nearHills [[texture(14)]],texture2d<float> farHills [[texture(16)]]) {
    float3 ray=normalize(in.ray);
    if(in.kind==elements::bowTag()||in.kind==elements::washTag()){
        // Coordinates measured in metres down the ribbon and signed
        // widths across it. Keep the narrow shadow on the lee face even
        // where a pressure wave is too small to resolve individual bubbles.
        float2 uv=in.normal.xy;
        float d=length(in.ray);
        float t=cam.eye.w;
        bool bow=in.kind==elements::bowTag();
        float moving=uv.x-.91f*t;
        float a=elements::turfPatch(moving*.83f+uv.y*.52f,uv.y*3.41f-.035f*t);
        float b=elements::turfPatch(uv.x*2.38f-.53f*t,uv.y*5.67f-.057f*t);
        float day=smoothstep(-.084f,.161f,cam.sun.z);
        float3 ink=linearLight(in.c);
        float y=uv.y+.28f*(b-.5f)+.46f*(a-.5f);
        float alpha=in.normal.z;
        if(bow){
            float crest=1.f-smoothstep(.014f,.59f,abs(y+.14f));
            float trough=1.f-smoothstep(.03f,.58f,abs(y-.48f));
            float group=smoothstep(.27f,.74f,.61f*a+.39f*b+
                                    .185f*sin(moving*2.3f+4.58f*y+3.2f*a));
            float flutter=.34f+.76f*group+.26f*b;
            ink=mix(linearLight(float3(.067f,.176f,.198f)),ink,smoothstep(.025f,.40f,crest));
            alpha*=flutter*min(1.f,crest+.89f*trough);
        }else{
            float tongue=1.f-smoothstep(.147f,1.f,abs(y));
            float foam=smoothstep(.295f,.76f,.59f*a+.41f*b+.112f*cos(moving*1.42f+2.48f*y*y+1.92f*b));
            ink*=.64f+.54f*foam;
            alpha*=tongue*(.47f+.69f*foam);
        }
        float3 light=mix(float3(.028f,.041f,.057f),float3(.962f,.984f,1.f),day);
        alpha*=1.f-smoothstep(377.f,5100.f,d);
        return displayColour(ink*light,min(.857f,alpha));
    }
    if(in.kind==elements::wakeTag()||in.kind==elements::rippleTag()){
        // Water marks are depth-tested with continuous opacity, also at
        // one sample. Break the long foam streaks in their own frame.
        float2 uv=in.normal.xy;
        float a=in.normal.z;
        bool wake=in.kind==elements::wakeTag();
        float crest;
        if(wake){
            float grain=elements::turfPatch(uv.x*5.57f+.39f*uv.y,uv.y*2.04f+.76f*uv.x);
            float broad=1.f-smoothstep(.16f,.98f,dot(uv,uv));
            crest=broad*(.49f+.63f*grain);
        }else{
            float soften=1.f-smoothstep(.11f,1.f,abs(uv.y));
            crest=soften*(.91f+.09f*cos(11.f*uv.x));
        }
        float reach=length(in.ray);
        float haze=1.f-smoothstep(wake?255.f:71.f,wake?1540.f:185.f,reach);
        float day=smoothstep(-.094f,.177f,cam.sun.z);
        float3 tint=linearLight(in.c)*mix(float3(.034f,.046f,.063f),float3(.947f,.988f,1.f),day);
        return displayColour(tint,min(.842f,a*crest*haze));
    }
    float3 n=normalize(in.normal);
    if(in.kind==5.8359375f){
        // Rubber pressed into friable soil. Preserve the texture under
        // the wheel and break the edges independently of the camera.
        float x=in.c.x,y=in.c.y;
        float d=elements::turfPatch(x*2.f+y*3.f,y*8.f+.27f*x);
        float lobe=abs(x+.099f*(d-.5f));
        float w=(1.f-smoothstep(.26f,.83f,lobe))*(.64f+.52f*d);
        float rib=1.f-smoothstep(.04f,.22f,abs(lobe-.694f-.136f*d));
        float3 tint=mix(float3(.007f,.0038f,.0026f),float3(.31f,.181f,.102f),rib);
        return float4(tint,in.c.z*(.36f*w+.148f*rib));
    }
    if(in.kind==5.84375f){
        float3 dirt=float3(.368f,.258f,.182f)*(.56f+.63f*in.c.x+.24f*in.c.y);
        return displayColour(dirt*max(.29f,cam.motion.w),in.c.z*.86f);
    }
    if(in.kind==5.828125f){
        float2 st=in.normal.xy;
        float seed=in.normal.z*131.f;
        float fluff=elements::turfPatch(st.x*3.f+seed,st.y*3.f-.7f*seed);
        float drift=elements::turfPatch(st.x*6.f+seed,st.y*5.f+in.c.y);
        float edge=1.f-smoothstep(0.f,.94f,dot(st,st));
        float alpha=in.c.z*edge*(.19f+.89f*fluff+.37f*drift);
        float3 light=float3(.456f,.336f,.227f)*(.77f+.24f*in.c.x);
        return displayColour(light*max(.17f,cam.motion.w),alpha);
    }
    if(in.kind==5.8203125f){
        float2 q=in.c.xy*in.c.xy;
        return float4(.0008f,.0011f,.0016f,in.c.z*(1.f-smoothstep(0.f,1.f,q.x+q.y)));
    }
    if(in.kind==5.8125f){
        // Soft contact in the existing depth-tested translucent pass.
        // A broad rounded rectangle for the chassis and compact, softer
        // ends for the treads. Zero contribution beyond the apron.
        float2 q=in.c.xy*in.c.xy;
        float extent=in.c.z>.4f?dot(q,q)*.61f+.39f*(q.x+q.y):dot(q,q);
        float weight=1.f-smoothstep(.0f,1.f,extent);
        float fade=1.f-smoothstep(43.f,94.f,length(in.ray));
        return float4(.001f,.0013f,.0017f,in.c.z*weight*fade);
    }
    if(in.kind==5.75f){
        // Fraction of a propeller ring covered over the exposure. At
        // grazing angles the narrow white tips foreshorten to a bright edge.
        float a=saturate(in.c.x/max(.13f,abs(dot(ray,n))));
        float light=.27f+1.46f*abs(dot(cam.sun.xyz,n))*smoothstep(-.03f,.17f,cam.sun.z);
        return displayColour(float3(.96f,.975f,1.f)*light*in.c.y,a);
    }
    if(in.kind==5.25f){
        // Both the projected blade width and shutter are in the coverage.
        // Shade the twisted section once. The root sees less open sky.
        float incidence=abs(dot(cam.sun.xyz,n));
        float sun=smoothstep(-.055f,.16f,cam.sun.z)*saturate(cam.motion.w);
        float shelter=.7f+.3f*smoothstep(.05f,.27f,in.c.y);
        float glint=powr(saturate(dot(reflect(ray,n),cam.sun.xyz)),64.f);
        float3 light=float3(.205f,.233f,.265f)+sun*float3(1.04f,.994f,.912f)*(.87f*incidence+.38f*glint);
        return displayColour(light*shelter,saturate(in.c.x));
    }
    float3 r=reflect(ray,n);
    float3 ambient;
    if(cam.motion.z>0.f){
        float f=dot(r,cam.forward.xyz);
        float amt=0.f;
        float2 uv=float2(0.f,0.f);
        if(f>.01f){
            uv=float2(.5f+.5f*dot(r,cam.right.xyz)/(f*cam.right.w),
                             .5f-.5f*dot(r,cam.up.xyz)/(f*cam.up.w));
            amt=saturate((.5f-max(abs(uv.x-.5f),abs(uv.y-.5f)))*14.f);
        }
        ambient=airDay(r,cam,uv,amt,water,depthCloud,projection);
    }else{
        float3 reflected=normalize(r-r.z*cam.motion.xyz);
        float2 uv=float2(.5+atan2(reflected.x,reflected.y)*.159154943,.5-asin(clamp(reflected.z,-1.0f,1.0f))*.318309886);
        float fade=saturate(r.z*6);
        ambient=linearLight(mix(haze,highSky(sky.sample(skies,uv).rgb,r,cam),fade*(2-fade)))*1.28f;
    }
    float a=saturate(1.0f-abs(dot(n,ray)));
    float sun=saturate(dot(r,cam.sun.xyz));
    float sunDot=dot(ray,cam.sun.xyz);
    float beam=(cam.motion.z>0.f?cam.motion.w:1.f)*smoothstep(.003f,.067f,cam.sun.z);
    if(in.kind==5.6875f){
        // Smooth polycarbonate over a separate, fluted reflector.
        float sparkle=beam*powr(sun,520.f);
        return displayColour(ambient*.94f+float3(1.f,.962f,.855f)*sparkle*2.8f,
                             min(.94f,.206f+.51f*a*a*a+.6f*sparkle));
    }
    if(in.kind==5.5625f){
        // Clear flat safety glass on the open carts and observation deck.
        // Enough transmission for the operator and the far mullions to read.
        float edge=a*a*a*a;
        float glint=beam*powr(sun,485.f);
        float darkPane=1.f-smoothstep(.18f,.33f,in.c.g);
        float3 tint=mix(linearLight(in.c),ambient,.134f+.57f*edge);
        return displayColour(tint+float3(1,.95,.82)*glint*2.45f,
                             min(.96f,.32f+.286f*darkPane+.42f*edge+.68f*glint));
    }
    if(in.kind==5.625f){
        // The flat launch-office and truck panes are tinted. The dark
        // far interior reads through the broad daylight reflection.
        float rim=a*a*a*a;
        float glint=beam*pow(sun,460.f);
        float3 colour=mix(linearLight(in.c),ambient,.117f+.53f*rim);
        return displayColour(colour+float3(1,.91,.74)*2.75f*glint,
                             min(.95f,.59f+.292f*rim+.6f*glint));
    }
    if(in.kind==5.5f){
        // Exterior acrylic of the neighbouring aircraft. Curved sky and
        // terrain reflections at the rim leave the cabin visible through
        // the flat portions. Do not sample the player's wear or rain.
        float fresnel=.045f+.94f*a*a*a*a;
        float sunSpot=beam*pow(sun,330.f);
        float3 reflected=mix(linearLight(in.c),ambient,.45f+.46f*fresnel);
        float opacity=min(.94f,.18f+.69f*fresnel+.68f*sunSpot);
        return displayColour(reflected+float3(1,.89,.70)*4.25f*sunSpot,opacity);
    }
    if(beam>.001f&&(sunDot>.945f||sun>.91f)){
        beam*=hillLight(cam.eye.xyz+in.ray,cam,nearHills,farHills,true).x;
        beam*=onGlazing(in.ray,cam,aircraftDepth);
    }
    float flare=pow(sun,150.f)*beam;
    float opacity=min(.87f,(in.kind>4.5f?.39f:(in.c.x>=.74f?.24f:.048f))+.52f*a*a*a*a*a+.35f*flare);
    float3 colour=mix(linearLight(in.c),ambient,.48f)+float3(1,.84,.59f)*(2.7f*flare);
    float intensity=frame[3].w;
    float4 glass=displayColour(colour,opacity);
    bool panel=in.kind==4.25f||in.kind==4.375f;
    bool raining=wet.x>0.f||wet.y>.015f;
    if((intensity<=0.f&&reflections<=0.f&&!raining&&cam.breeze.mist<.005f)||(!panel&&in.kind!=4.125f))return glass;
    // Only the moving sheet receives the inverse slide transform. Reflection
    // always uses its current position. Nothing is drawn through an opening.
    float3 p=in.local-(panel?frame[3].xyz:float3(0.f));
    float4 bounce=reflections>0.f?cabinReturn(in.local,cabinAxes(r,frame),cabinet):float4(0.f);
    if(bounce.a>0.f){
        float3 solar=cabinAxes(cam.sun.xyz,frame);
        float skyBeam=cam.motion.z>0.f?cam.motion.w:1.f;
        // The nose and high coaming shade the cabin in a head-on low
        // sun. Light from the side or over a shoulder reaches the lap.
        float across=abs(solar.x);
        float access=smoothstep(-.13f,.32f,solar.z+.31f*across-.16f*max(0.f,solar.y));
        float sunlit=skyBeam*smoothstep(-.015f,.08f,cam.sun.z)*access;
        float weight=bounce.a*reflections*(.10f+.172f*a*a*a)*(.45f+1.17f*sunlit);
        // Preserve brighter fittings over shaded ground. A dark return
        // absorbs only a little of the light passing through the acrylic.
        float light=dot(bounce.rgb,float3(.26f,.64f,.1f));
        bounce.rgb=mix(float3(light),bounce.rgb,.82f);
        float coverage=min(.39f,weight*(.23f+.28f*saturate(light)));
        float combined=glass.a+(1.f-glass.a)*coverage;
        glass.rgb=(glass.rgb*glass.a*(1.f-coverage)+weight*bounce.rgb)/combined;
        glass.a=combined;
    }
    if(in.kind==4.375f){
        // Unrotate the handling and rain maps. Reflections remain in the
        // live plane of the scoop, including its specular highlight.
        float3 d=p-frame[4].xyz,k=frame[5].xyz;
        float c=frame[4].w;
        p=frame[4].xyz+c*d+frame[5].w*cross(k,d)+(1.f-c)*dot(k,d)*k;
    }
    if(raining)glass=wetHood(glass,p,panel,wet,ray,ambient,beam,length(in.ray),cam,frame);
    if(cam.breeze.mist>=.005f){
        // Condensate is fixed to the inside of the hood. Both local jets
        // open clear areas before the rest of the acrylic warms and dries.
        float arc=.302f*atan2(p.x,p.z+.226f+.156f*p.y);
        float port=saturate(1.f-length((float2(arc,p.y)-float2(-.33f,.25f))*float2(1.88f,1.36f)));
        float duct=saturate(1.f-length((float2(arc,p.y)-float2(.019f,.78f))*float2(2.38f,1.1f)));
        float jets=smoothstep(.06f,.72f,max(port*cam.breeze.clearPort,duct*cam.breeze.clearNose));
        float2 uv=float2(arc,p.y);
        float patch=.5f+.25f*sin(dot(uv,float2(14.f,-8.f)))+.25f*sin(dot(uv,float2(18.f,31.f)));
        float border=smoothstep(.17f,.44f,abs(arc))+smoothstep(.96f,1.33f,p.y);
        float film=cam.breeze.mist*(.78f+.32f*border+.23f*patch);
        float cover=.83f*smoothstep(.06f,1.f,film)*(1.f-.985f*jets);
        float3 tint=.25f*min(ambient,float3(1.35f))+skylight::daylight(cam.sun.z)*float3(.36f,.409f,.43f);
        tint+=beam*float3(.63f,.545f,.39f)/(1.f+16.f*max(0.f,1.f-sunDot));
        float alpha=glass.a*(1.f-cover)+cover;
        glass=float4((glass.rgb*glass.a*(1.f-cover)+tint*cover)/max(.00001f,alpha),alpha);
    }
    if(intensity<=0.f)return glass;
    float soil=handling(p,panel,residue,length(in.ray));
    float halo=smoothstep(.945f,.991f,sunDot);
    float glow=1.f/(1.f+84.f*max(0.f,1.f-sunDot));
    float glint=0.f;
    // The local projection of the sun gives a different highlight for
    // each tangent on the same polishing arc. Keep texture derivatives
    // independent of the solar boundary so there is no visible mip seam.
    float2 uv=float2(.5f+.296f*atan2(p.x,p.z+.226f+.156f*p.y),.208f+.564f*p.y);
    if(panel)uv+=float2(.48f,.21f);
    float2 dx=dfdx(uv),dy=dfdy(uv);
    if(halo>0.f&&beam>.0005f){
        float3 offset=cam.sun.xyz-ray*sunDot;
        float2 delta=dx*dot(offset,cam.right.xyz)-dy*dot(offset,cam.up.xyz);
        delta*=float2(2048.f,3072.f);
        delta*=rsqrt(.000001f+dot(delta,delta));
        float2 axis=float2(delta.x*delta.x-delta.y*delta.y,2.f*delta.x*delta.y);
        constexpr sampler polished(coord::normalized,address::clamp_to_edge,filter::linear,mip_filter::linear,max_anisotropy(4));
        float2 ink=marks.sample(polished,uv,gradient2d(dx*1.28f,dy*1.28f)).rg*2.f-256.f/255.f;
        glint=saturate(length(ink)-.84f*dot(ink,axis)-.003f);
    }
    float lit=beam*halo*glow;
    // Forward scatter through surface wear is strongly concentrated
    // round the source, independent of the camera's flare setting.
    float core=exp2(-700.f*max(0.f,1.f-sunDot));
    float scatter=intensity*(lit*(.026f+.86f*glint+.51f*core)+soil*(.134f+.42f*lit));
    if(scatter>.0001f){
        float3 wash=mix(float3(1.f,.892f,.707f),float3(1.f,.97f,.91f),smoothstep(.045f,.39f,cam.sun.z));
        wash=mix(wash,float3(1.f,.99f,.95f),saturate(2.2f*glint+.36f*glow));
        float veil=min(.54f,scatter*.72f);
        float combined=glass.a+(1.f-glass.a)*veil;
        // Polishing marks reflect a sliver of the direct beam. Their
        // highlights can exceed diffuse white, even in a bright sky.
        float shine=3.4f*intensity*lit*glint;
        glass.rgb=(glass.rgb*glass.a*(1.f-veil)+linearLight(wash)*(scatter+shine))/combined;
        glass.a=combined;
    }
    return glass;
}
