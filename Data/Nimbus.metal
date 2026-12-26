// Nimbus is appended to the unchanged release cloud shader. The lens,
// rain integration, lightning coordinates and output layout are shared.
struct Brush {
    float4 offset;
    float4 scale;
    float4 axes;
    float4 stride;
    float4 phase;
    float4 detail;
    float4 heads[3];
};
constexpr sampler eddySampler(coord::normalized,address::repeat,filter::linear);
inline float3 eddyFrame(float3 v){
    return float3(dot(v,float3(.36f,-.48f,.8f)),dot(v,float3(.8f,.6f,0.f)),dot(v,float3(-.48f,.64f,.6f)));
}
inline float3 rotateBrush(float3 p,float2 axes){
    return float3(dot(p.xy,axes),p.y*axes.x-p.x*axes.y,p.z);
}

inline float3 nimbusLight(const Cell q,const Brush brush,float4 light,float fwd,float movingSun){
    // The moments retain a broad skylight response under the crown.
    // Reserve the brightest whites for thin sun-facing edges.
    float hemi=light.x,sun=light.y,z=saturate(light.z);
    float root=smoothstep(.01f,.33f,z);
    float high=smoothstep(.06f,.83f,z);
    float key=sun*(.13f+.87f*sun)*q.flow.beam;
    float base=.242f+.12f*root+.081f*high+.58f*hemi;
    float shaft=saturate(q.shower.rate*.65f);
    key*=.53f+.47f*smoothstep(.01f,.35f,z);
    base*=1.f-.46f*shaft*(1.f-high);
    if(brush.scale.w==1.f){
        base*=.80f+.24f*high;
        key*=.77f+1.11f*high;
    }
    if(brush.scale.w==2.f){
        base*=.73f+.25f*high;
        key*=.61f+.18f*high;
    }
    if(brush.scale.w==3.f)key*=1.16f;
    if(q.flow.kind<-.5f)base=.87f+.22f*root;
    float direct=key*(7.400f+8.30f*fwd)+fwd*.63f*hemi;
    if(brush.scale.w==0.f){
        direct*=.99f+1.21f*smoothstep(.14f,.68f,sun)*(.70f+.30f*high)+.59f*fwd;
        base*=1.07f-.16f*high;
    }
    float3 ambient=base*float3(.746f,.93f,1.27f);
    float3 beam=direct*float3(1.079f,1.f,.889f);
    float3 haze=float3(.78f,.93f,1.13f);
    if(movingSun>0.f){
        float day=q.slope.z,warm=q.slope.w;
        float3 sky=float3(.003f,.006f,.019f)+day*float3(.997f,.994f,.981f);
        ambient*=sky*(1.f-.29f*warm);
        haze*=sky;
        beam*=day*sky*float3(1.f+.54f*warm,1.f-.37f*warm,1.f-.80f*warm);
    }
    return mix(haze,ambient+beam,sqrt(q.optics.z));
}


// Premultiplied integral of a single cloud. The depth coordinate is the
// mean free path of the light returned toward the eye.
struct NimbusLayer {float4 rgba;float z;};
inline NimbusLayer noCloud(){return {float4(0.f),40000.f};}
inline void insertCloud(thread NimbusLayer& occupied,thread NimbusLayer& value) {
    if(value.z<occupied.z){
        NimbusLayer old=occupied;occupied=value;value=old;
    }
}
inline NimbusLayer composeCloud(NimbusLayer a,NimbusLayer b){
    float front=smoothstep(-110.f,110.f,b.z-a.z);
    return {a.rgba*(1.f-b.rgba.w*(1.f-front))+b.rgba*(1.f-a.rgba.w*front),min(a.z,b.z)};
}


struct NimbusHull {float4 low[3];float4 high[3];};
inline float4 upperA(float3 p){return p.z+float4(p.x,-p.x,p.y,-p.y);}
inline float4 upperB(float3 p){
    return p.z*1.42f+float4(p.x,p.x,-p.x,-p.x)+float4(p.y,-p.y,p.y,-p.y);
}
inline void clipNimbus(float4 p,float4 d,float4 low,float4 high,thread float4& front,thread float4& back){
    float4 recip=1.f/select(d,float4(1.e-12f),abs(d)<1.e-12f);
    float4 a=(low-p)*recip,b=(high-p)*recip;
    front=max(front,min(a,b));back=min(back,max(a,b));
}
// In brick space a squared distance is quadratic along a ray. Project
// the three local centres once. Only the final displacement varies
// along the integration lattice, independent of the viewing direction.
inline float3 parabola(float3 p,float3 v,float4 lobe){
    float3 d=p-lobe.xyz;
    return float3(-3.75f*dot(v,v),-7.5f*dot(d,v),1.f-3.75f*dot(d,d));
}
kernel void nimbusVolume(constant Lens& lens [[buffer(0)]],
                         device const Cell* cells [[buffer(1)]],
                         device const uint* lists [[buffer(2)]],
                         device const Brush* brushes [[buffer(3)]],
                         constant NimbusHull* hulls [[buffer(4)]],
                         texture3d<float,access::sample> atlas [[texture(0)]],
                         texture2d<float,access::write> colour [[texture(1)]],
                         texture2d<float,access::write> distanceMap [[texture(2)]],
                         texture3d<half,access::sample> paint [[texture(3)]],
                         texture3d<half,access::sample> billows [[texture(4)]],
                         uint2 pixel [[thread_position_in_grid]]) {
    const bool detailed=lens.front.w>1.5f;
    uint width=colour.get_width(),height=colour.get_height();
    if(pixel.x>=width||pixel.y>=height)return;
    uint tile=(pixel.y/lens.layout.z)*lens.layout.w+pixel.x/lens.layout.z;
    uint last=lists[tile+1u],firstIndex=lists[tile];
    float barrier=32001.f;
    NimbusLayer farLayer=noCloud();
    float farWeight=0.f;
    NimbusLayer layer0=noCloud();
    NimbusLayer layer1=noCloud();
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
        for(uint i=firstIndex;i<last;++i){
            uint id=lists[i];const Cell q=cells[id];
            if(q.origin.w>barrier)break;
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
            const Brush brush=brushes[id];
            float3 u=float3(ray.xy-ray.z*q.slope.xy,ray.z)*q.invRange.xyz;
            float3 v=rotateBrush(u,brush.axes.xy);
            float3 o=rotateBrush(q.origin.xyz,brush.axes.xy);
            constant NimbusHull& shape=hulls[uint(brush.phase.w)];
            float4 begin4=0.f,end4=32000.f;
            clipNimbus(float4(o,o.x-o.y),float4(v,v.x-v.y),shape.low[0],shape.high[0],begin4,end4);
            bool evolving=brush.heads[0].w>0.f;
            float drop=evolving?.18f:0.f;
            clipNimbus(upperA(o),upperA(v),shape.low[1]-drop,shape.high[1],begin4,end4);
            clipNimbus(upperB(o),upperB(v),shape.low[2]-1.42f*drop,shape.high[2],begin4,end4);
            float a=max(max(begin4.x,begin4.y),max(begin4.z,begin4.w));
            float b=min(min(end4.x,end4.y),min(end4.z,end4.w));
            if(a>=b)continue;
            float3 speed=abs(v)*brush.stride.xyz;
            // Constrain every axis to the selected voxel pitch and cap
            // the length of a diagonal. Do not change lattice phase when
            // a lobe intersects the ray or when the hull changes.
            float axial=max(speed.x,max(speed.y,speed.z));
            float inc=length(speed);
            float near=1.f-smoothstep(detailed?2200.f:1400.f,detailed?7300.f:5070.0f,q.invRange.w);
            // Match the integration interval to the eddy field within
            // gliding range. The lattice stays locked to the whole cloud
            // even as the ray crosses a hollow or an edge of the hull.
            float reach=.72f*length(1.f/q.invRange.xyz);
            float proximity=1.f-smoothstep(210.f,2220.f,q.invRange.w-reach);
            float stepVoxels=mix(detailed?.555f:1.100f,detailed?0.310f:0.445f,proximity);
            // Close billows retain the dense lattice. Farther along the
            // view, distribute samples by the dominant texture direction.
            inc=max(axial,(.785f+.12f*proximity)*inc);
            // The sheet is much wider than it is tall. It cannot use a
            // bounding sphere as a proxy for resolvable billows.
            if(brush.scale.w==2.f)stepVoxels=detailed?.598f:1.245f;
            float amount=(detailed?1.06f:.97f)*near*(1.47f-.47f*near);
            float3 keyDirection=eddyFrame(normalize(float3(.8f*brush.axes.zw,brush.detail.w)));
            float3 frequency=.72f*brush.detail.xxy;
            float3 drift=float3(brush.detail.z,0.f,0.f);
            float3 dv=v*brush.stride.xyz;
            float3 localEye=(o-float3(0.f,0.f,.48f))*brush.stride.xyz;
            float anchor=-dot(dv,localEye)/dot(dv,dv);
            float3 reference=o+v*anchor;
            float3 flow0=eddyFrame(reference*frequency+brush.phase.xyz+drift*reference.z);
            float3 flow=eddyFrame(v*frequency+drift*v.z);
            float stride=stepVoxels/inc;
            // The brick stores conservative chessboard distances. The
            // largest axial advance bounds the skip on a diagonal ray.
            float emptyStep=3.f*stride*axial;
            float3 lift=float3(brush.heads[0].w,brush.heads[1].w,brush.heads[2].w);
            float3 p0=parabola(reference,v,brush.heads[0]);
            float3 p1=parabola(reference,v,brush.heads[1]);
            float3 p2=parabola(reference,v,brush.heads[2]);
            float3 linear=float3(p0.y,p1.y,p2.y),constantTerm=float3(p0.z,p1.z,p2.z);
            // A dome has derivative at most 2.982 times its height.
            float3 apex=saturate(constantTerm-linear*linear/(4.f*p0.x));
            float extra=3.f*dot(lift,apex)*length(v)*brush.stride.z;
            emptyStep=max(emptyStep,3.f*stride*(speed.z+extra));
            // Clamp to the last empty row so an eroding crown can never
            // sample the next volume in the atlas.
            float ceiling=brush.offset.z+(1.12f-.5f/brush.stride.z)*brush.scale.z;
            float4 light=0.f;float trans=1.f,first=0.f;
            float gain=q.optics.x*brush.offset.w;
            float3 origin=reference*brush.scale.xyz+brush.offset.xyz;
            float3 rate=v*brush.scale.xyz;
            float entry=(a-anchor)/stride;
            float lastIndex=(b-anchor)/stride;
            // A whole-cell midpoint sample lattice. The hull is only a
            // culling primitive and has no effect on the integration grid.
            float index=floor(entry+(a>0.f?.5f:0.f));
            for(;index+.5f<lastIndex;){
                float centre=(index+.5f)*stride;
                float ds=stride;
                if(centre+anchor<.5f*stride){
                    ds=max(0.f,centre+anchor+.5f*stride);
                    centre=.5f*ds-anchor;
                }
                float3 uvw=origin+rate*centre;
                float3 lobes=max(0.f,(p0.x*centre+linear)*centre+constantTerm);
                uvw.z=min(ceiling,uvw.z+min(.18f,dot(lift,lobes*lobes))*brush.scale.z);
                float4 ink=float4(paint.sample(densitySampler,uvw,level(0.f)));
                float mass=(ink.x*255.f-64.f);
                // Advance by a whole number of integration intervals. A
                // changing empty-space skip never shifts the sample grid.
                if(mass<=0.f){
                    index+=max(1.f,ceil(-mass/emptyStep));
                    continue;
                }
                index+=1.f;
                float4 eddy=0.f;
                if(near>0.f)eddy=float4(billows.sample(eddySampler,flow0+flow*centre,level(0.f)))-.5f;
                float z=reference.z+v.z*centre;
                float den=mass*(1.f/191.f);
                float texture=amount*min(1.f,den*14.f);
                mass=max(0.f,den-brush.stride.w+texture*(eddy.x*.62f-.065f));
                float absorb=1.f-exp2(-1.44269504f*ds*gain*mass);
                float sun=saturate(ink.y+dot(ink.zw-.5f,brush.axes.zw)*1.84f);
                float curl=dot(eddy.yzw,keyDirection);
                float relief=0.254f*texture*(curl*.62f+eddy.x*.23f)*(.23f+.77f*smoothstep(.06f,.72f,z));
                float direct=max(0.f,sun*(1.f+.68f*relief)+.16f*relief);
                light+=(trans*absorb)*float4(ink.y*(1.f+relief),direct,z,centre);
                trans*=1.f-absorb;
                if(first==0.f&&trans<.97f)first=anchor+centre;
                if(trans<.006f)break;
            }
            float coverage=(1.f-trans)*q.optics.w;
            if(coverage<.0005f)continue;
            float4 response=light/(1.f-trans);
            if(brush.scale.w==0.f){
                float grazing=smoothstep(.006f,.39f,trans);
                float lit=smoothstep(.05f,.75f,response.z);
                response.y*=1.f+grazing*(.43f+.57f*lit)*.49f;
            }
            float3 tone=nimbusLight(q,brush,response,fwd,lens.sun.w);
            if(q.shower.z>0.f&&ownTau>0.f){
                rain=max(0.f,rain-ownTau*coverage);
                moment=max(0.f,moment-ownMoment*coverage);
            }
            if(lens.pulse.w>.001f&&q.flow.kind>=0.f){
                float d=dot(lens.pulse.xyz,ray);
                float3 sep=lens.pulse.xyz-ray*clamp(d,a,b);
                float3 q0=q.origin.xyz+float3(lens.pulse.xy-lens.pulse.z*q.slope.xy,lens.pulse.z)*q.invRange.xyz;
                float inside=(1.f-smoothstep(.58f,1.27f,dot(q0.xy,q0.xy)))*
                             smoothstep(-.22f,.11f,q0.z)*(1.f-smoothstep(.84f,1.23f,q0.z));
                float lit=smoothstep(-300.f,310.f,d-first)*(1.f-smoothstep(2100.f,4550.f,d-first));
                float halo=exp(-dot(sep,sep)*.00000084f);
                tone+=float3(.52f,.61f,.81f)*(lit*inside*halo*lens.pulse.w*(1.f-smoothstep(6900.f,21900.f,d)));
            }
            // Estimate where the material that produced the pixel actually
            // is. Resolve in front or behind according to that depth, with
            // continuous overlap through one diffuse scattering layer.
            float z=anchor+light.w/(1.f-trans);
            NimbusLayer local={float4(tone*coverage,coverage),z};
            insertCloud(layer0,local);
            insertCloud(layer1,local);
            if(local.rgba.w>0.f){
                // Order-independent, depth-weighted tail. Rebase at the
                // nearest tail sample so a far bank never underflows.
                float zmin=min(farLayer.z,local.z);
                float2 fade=exp2((zmin-float2(farLayer.z,local.z))*.0045f);
                farWeight=farWeight*fade.x+local.rgba.w*fade.y;
                farLayer.rgba.xyz=farLayer.rgba.xyz*fade.x+local.rgba.xyz*fade.y;
                farLayer.rgba.w+=local.rgba.w*(1.f-farLayer.rgba.w);
                farLayer.z=zmin;
            }
            alpha+=coverage*(1.f-alpha);
            if(coverage>.002f){
                uint hit=max(1u,uint(first>0.f?first:z));
                depth=depth?min(depth,hit):hit;
            }

            if(coverage>.991f)barrier=min(barrier,z+122.f);
        }
    }
    farLayer.rgba.xyz*=farLayer.rgba.w/max(.000001f,farWeight);
    farLayer=composeCloud(layer1,farLayer);
    farLayer=composeCloud(layer0,farLayer);
    colour.write(farLayer.rgba,pixel);
    float rainRange=cloudflow::showerRange(rain,moment);
    distanceMap.write(float4(float(depth&255u)/255.f,float(depth>>8)/255.f,
                             volumeOpacity(rain),rainRange),pixel);
}

// Aerial perspective softens the angular boundary of distant clouds.
// Filter premultiplied light and coverage with the same weights. A pair
// is limited by the nearer surface, including when one tap is clear sky.
// This leaves a close wisp against a distant bank sharp. The independent
// water path and first scattering distance never get smeared onto terrain.
inline half horizonAmount(half4 range){
    float d=dot(float2(range.xy),float2(255.f,65280.f));
    return d<.5f?1.h:half(smoothstep(1950.f,7950.f,d));
}
kernel void nimbusDistance(texture2d<half,access::read> raw [[texture(0)]],
                           texture2d<half,access::write> resolved [[texture(1)]],
                           texture2d<half,access::read> ranges [[texture(2)]],
                           uint2 p [[thread_position_in_grid]]) {
    uint2 size=uint2(raw.get_width(),raw.get_height());
    if(any(p>=size))return;
    half4 centre=raw.read(p);
    half nearWeight=horizonAmount(ranges.read(p));
    half4 value=half4(0.h);
    if(nearWeight>0.h){
        for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
            if(x==0&&y==0)continue;
            uint2 q=uint2(clamp(int2(p)+int2(x,y),int2(0),int2(size)-1));
            half amount=min(nearWeight,horizonAmount(ranges.read(q)));
            half w=(x*y==0?.092h:.045h)*amount;
            value+=(raw.read(q)-centre)*w;
        }
    }
    resolved.write(max(value+centre,half4(0.h)),p);
}
