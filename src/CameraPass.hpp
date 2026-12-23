#pragma once
#import <MetalFX/MetalFX.h>
// The drawable remains at presentation resolution. The MSAA colour and
// depth targets, projection, cloud layout and TreeLab all use the input size.
struct CameraPass {
    id<MTLRenderPipelineState> finish=nil,readSensor=nil,probe=nil;
    id<MTLComputePipelineState> meter=nil;
    id<MTLBuffer> adaptation=nil;
    graphics::MeterClock clock;
    unsigned take=0;
    ViewCam lastView{};
    simd_float2 elapsed{};
    float sceneEV=0,sensorStops=graphics::Look::normalStops;
    id<MTLTexture> colour=nil,depth=nil,resolved=nil,captured=nil,upscaled=nil,lut=nil;
    id<MTLBuffer> visible=nil;
    id<MTLFXSpatialScaler> fx=nil;
    int previous=-1,lastScale=-1,outW=0,outH=0;
    std::shared_ptr<const graphics::Cube> previousCube;
    graphics::Tone previousTone{};
    simd_float4 sun={},effects={},optics={};
    bool testing=false;
    bool prepare(id<MTLDevice> device){
        NSError *error=nil;
        const char* shader=R"METAL(
#include <metal_stdlib>
using namespace metal;
struct Screen {float4 position [[position]];float2 uv;float beam [[flat]];float gain [[flat]];};
vertex float4 sunTest(uint i [[vertex_id]],constant float4& sun [[buffer(0)]]){
    float2 p=float2(i&1?1:-1,i&2?1:-1);
    return float4((sun.xy+sun.zw*p)*float2(2,-2)+float2(-1,1),0,1);
}
fragment float4 invisible(){return 0.f;}
vertex Screen outputTriangle(uint i [[vertex_id]],device const uint* hits [[buffer(0)]],constant float4& e [[buffer(1)]],
                             constant float2& adaptation [[buffer(2)]],constant float& sceneEV [[buffer(3)]]){
    float2 uv=float2(i==1?2:0,i==2?2:0);
    float gain=exp2(sceneEV+adaptation.y);
    return {float4(uv*float2(2,-2)+float2(-1,1),0,1),uv,saturate(float(hits[0])*e.x),gain};
}
constexpr sampler linearTap(coord::normalized,address::clamp_to_edge,filter::linear);
// A single group meters a fixed 64 by 36 grid before scaling or grading.
// The HUD is composited afterwards. The measured image is never fed back
// through the lens or the LUT, even when exposure compensation changes.
kernel void meterScene(texture2d<float> scene [[texture(0)]],device float2& state [[buffer(0)]],
                       constant float2& timing [[buffer(1)]],uint lane [[thread_index_in_threadgroup]]){
    threadgroup float3 sums[256];
    float3 acc=0;
    for(uint i=lane;i<64*36;i+=256){
        float2 uv=(float2(i%64,i/64)+.5f)/float2(64,36);
        float2 p=uv-.5f;
        float w=.24f+exp2(-10.f*dot(p,p));
        float3 rgb=scene.sample(linearTap,uv,level(0)).rgb;
        // Protect the arithmetic mean from a tiny solar disc crossing a
        // sample point. The logarithmic meter sees its full radiance.
        float y=dot(rgb,float3(.2126f,.7152f,.0722f));
        acc+=w*float3(min(y,2.f),log2(max(y,0x1p-14f)),1.f);
    }
    sums[lane]=acc;
    for(uint span=128;span;span>>=1){
        threadgroup_barrier(mem_flags::mem_threadgroup);
        if(lane<span)sums[lane]+=sums[lane+span];
    }
    if(lane==0){
        // The arithmetic component protects the sky. The log component
        // gives the dark panel some influence without chasing black trim.
        float2 mean=sums[0].xy/sums[0].z;
        float light=mix(mean.x,exp2(mean.y),.56f);
        float wanted=clamp(.70f*log2(.18f/light),-3.f,3.f);
        if(timing.x<0){
            state=float2(wanted);
        }else{
            // Integrate a short metering delay and a slower iris response
            // exactly for this frame. Close faster than opening into shade.
            float2 old=state;
            float lag=.20f*timing.y,iris=(wanted<old.y?.55f:1.f)*timing.y;
            float a=exp(-timing.x/lag),b=exp(-timing.x/iris);
            float ev=mix(wanted,old.y,b)+(old.x-wanted)*lag/(lag-iris)*(a-b);
            state=float2(mix(wanted,old.x,a),clamp(ev,-3.f,3.f));
        }
    }
}
float3 cubic(texture2d<float> input,float2 uv){
    // Separable Catmull-Rom. Collapse each pair of positive inner
    // coefficients into one bilinear lookup. Limit halo overshoot.
    float2 size=float2(input.get_width(),input.get_height());
    float2 p=uv*size,b=floor(p-.5f)+.5f,t=p-b;
    float2 a=t*(-.5f+t*(1.f-.5f*t)),d=t*t*(.5f*t-.5f);
    float2 c=t*(.5f+t*(2.f-1.5f*t)),m=1.f-a-d;
    float2 left=(b-1.f)/size,mid=(b+c/m)/size,right=(b+2.f)/size;
    float3 xyz=float3(left.x,mid.x,right.x),w=float3(a.x,m.x,d.x);
    float3 ys=float3(left.y,mid.y,right.y),h=float3(a.y,m.y,d.y);
    float3 sum=0;
    for(int j=0;j<3;j++)for(int i=0;i<3;i++)
        sum+=input.sample(linearTap,float2(xyz[i],ys[j]),level(0)).rgb*w[i]*h[j];
    float3 ref=input.sample(linearTap,uv,level(0)).rgb;
    float3 radius=.19f*ref+.003f;
    return clamp(sum,max(ref-radius,0.f),ref+radius);
}
// Scene units are relative to a diffuse white in open daylight. The
// sensor clips each channel to a physical exposure window around 18%
// grey. White / black is exactly 2^range, regardless of the iris.
// The toe and shoulder then fit that captured interval onto the monitor.
inline float3 capture(float3 photons,float range){
    float low=-.55f*range, high=.45f*range;
    float3 stops=clamp(log2(max(photons*(1.f/.18f),0x1p-36f)),low,high);
    float3 end=select(float3(low),float3(high),stops>=0.f);
    float3 extent=select(float3(.46f),float3(.54f),stops>=0.f);
    float3 distance=stops/end;
    float3 shoulder=stops/((.70f+.045f*range)*extent*4.f);
    return .46f+extent*shoulder*rsqrt(1.f-distance*distance+shoulder*shoulder);
}
inline float3 expose(Screen v,texture2d<float> input,float4 sun,float4 effects,float4 shape,float4 optics){
    float2 uv=v.uv;
    float3 rgb=effects.y>0.f?cubic(input,uv):input.sample(linearTap,uv).rgb;
    rgb=clamp(rgb,0.f,65504.f);
    if(effects.z>0){
        float2 r=(uv-.5f)*float2(shape.x,1);
        float lens=effects.z;
        // The sun occlusion query runs against the actual depth attachment,
        // including the wing and canopy framing. Cloud transmission is separate.
        if(v.beam>0.f){
            float2 s=(sun.xy-.5f)*float2(shape.x,1),q=r-s;
            float d2=dot(q,q);
            float3 veil=float3(1,.84f,.62f)*(.034f/(1.f+13.f*d2)+.170f/(1.f+300.f*d2)+.94f/(1.f+2900.f*d2));
            float u=length(r+.58f*s),w=length(r-.27f*s);
            float3 ghosts=float3(.46f,.74f,.64f)*(.048f*(1-smoothstep(.038f,.049f,u))
                         +.037f*exp(-abs(u-.049f)*320.f))
                    +float3(.95f,.49f,.27f)*.031f*(1-smoothstep(.013f,.021f,w))
                    +float3(.62f,.54f,.95f)*.022f*(1-smoothstep(.073f,.097f,length(r+1.08f*s)));
            rgb+=v.beam*shape.y*lens*(veil+ghosts);
        }
    }
    // Lens losses attenuate incident light before the sensor saturates.
    float2 sensor=(uv-.5f)*float2(shape.x,1.f);
    float r2=4.f*dot(sensor,sensor)/(1.f+shape.x*shape.x);
    return capture(rgb*v.gain*(1.f-optics.x*r2*r2),shape.z);
}
fragment float4 sensorImage(Screen v [[stage_in]],texture2d<float> input [[texture(0)]],
    constant float4& sun [[buffer(0)]],constant float4& effects [[buffer(1)]],
    constant float4& shape [[buffer(2)]],constant float4& optics [[buffer(3)]]){
    return float4(expose(v,input,sun,effects,shape,optics),1);
}
fragment float4 finishCamera(Screen v [[stage_in]],texture2d<float> input [[texture(0)]],
    texture3d<float> cube [[texture(1)]],constant float4& sun [[buffer(0)]],
    constant float4& effects [[buffer(1)]],constant float4& shape [[buffer(2)]],constant float4& optics [[buffer(3)]]){
    float3 rgb=shape.w>0.f?input.sample(linearTap,v.uv).rgb:expose(v,input,sun,effects,shape,optics);
    if(effects.w>0.f){
        float n=float(cube.get_width());
        rgb=cube.sample(linearTap,(saturate(rgb)*(n-1.f)+.5f)/n).rgb;
    }
    if(optics.y>0.f){
        // Grain is monochrome, at output resolution and locked to the flight
        // clock. Repainting a paused view therefore preserves its texture.
        uint2 pixel=uint2(v.position.xy);
        uint h=pixel.x*0x8da6b343u ^ pixel.y*0xd8163841u ^ uint(optics.z)*0xcb1ab31fu;
        h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
        float noise=(float(h&65535u)+float(h>>16))*(1.f/65535.f)-1.f;
        float y=saturate(dot(rgb,float3(.2126f,.7152f,.0722f)));
        rgb+=noise*optics.y*(.24f+3.04f*y*(1.f-y));
    }
    return float4(saturate(rgb),1);
}
)METAL";
        auto lib=[device newLibraryWithSource:[NSString stringWithUTF8String:shader] options:nil error:&error];
        if(!lib){NSLog(@"Camera shader %@",error);return false;}
        meter=[device newComputePipelineStateWithFunction:[lib newFunctionWithName:@"meterScene"] error:&error];
        if(!meter||meter.maxTotalThreadsPerThreadgroup<256){NSLog(@"Light meter %@",error);return false;}
        adaptation=[device newBufferWithLength:sizeof(simd_float2) options:MTLResourceStorageModePrivate];
        if(!adaptation)return false;
        auto desc=[MTLRenderPipelineDescriptor new];
        desc.vertexFunction=[lib newFunctionWithName:@"outputTriangle"];
        desc.fragmentFunction=[lib newFunctionWithName:@"finishCamera"];
        desc.colorAttachments[0].pixelFormat=MTLPixelFormatBGRA8Unorm;
        finish=[device newRenderPipelineStateWithDescriptor:desc error:&error];
        if(!finish){NSLog(@"Camera pipeline %@",error);return false;}
        desc.fragmentFunction=[lib newFunctionWithName:@"sensorImage"];
        desc.colorAttachments[0].pixelFormat=MTLPixelFormatRGBA16Float;
        readSensor=[device newRenderPipelineStateWithDescriptor:desc error:&error];
        if(!readSensor){NSLog(@"Sensor pipeline %@",error);return false;}
        desc.vertexFunction=[lib newFunctionWithName:@"sunTest"];
        desc.fragmentFunction=[lib newFunctionWithName:@"invisible"];
        desc.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
        desc.rasterSampleCount=4;desc.colorAttachments[0].writeMask=MTLColorWriteMaskNone;
        probe=[device newRenderPipelineStateWithDescriptor:desc error:&error];
        visible=[device newBufferWithLength:256 options:MTLResourceStorageModePrivate];
        return probe&&visible;
    }
    bool grade(id<MTLDevice> d,const graphics::Look& look){
        if(previous==look.grade&&previousCube==look.custom&&previousTone==look.tone&&lut)return true;
        const auto cube=look.colourCube();
        const auto src=&cube;
        auto desc=[MTLTextureDescriptor new];
        desc.textureType=MTLTextureType3D;
        desc.width=desc.height=desc.depth=src->edge;
        desc.pixelFormat=MTLPixelFormatRGBA16Float;
        desc.usage=MTLTextureUsageShaderRead;
        desc.storageMode=MTLStorageModeShared;
        auto next=[d newTextureWithDescriptor:desc];
        if(!next)return false;
        std::vector<__fp16> codes(src->rgba.begin(),src->rgba.end());
        [next replaceRegion:MTLRegionMake3D(0,0,0,src->edge,src->edge,src->edge) mipmapLevel:0 slice:0
              withBytes:codes.data() bytesPerRow:8*src->edge bytesPerImage:8*src->edge*src->edge];
        lut=next;previousTone=look.tone;previous=look.grade;previousCube=look.custom;
        return true;
    }
    bool resize(id<MTLDevice> d,int w,int h,int dw,int dh,int mode){
        if(resolved&&depth&&colour&&resolved.width==w&&resolved.height==h&&dw==outW&&dh==outH&&lastScale==mode)return true;
        lastScale=mode;outW=dw;outH=dh;fx=nil;captured=nil;upscaled=nil;
        const MTLPixelFormat rgba=MTLPixelFormatRGBA16Float;
        auto target=[&](MTLPixelFormat format,int width,int height,MTLTextureUsage usage,bool ms){
            auto t=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:width height:height mipmapped:NO];
            t.storageMode=MTLStorageModePrivate;t.usage=usage;
            if(ms){
                t.textureType=MTLTextureType2DMultisample;t.sampleCount=4;
                if([d supportsFamily:MTLGPUFamilyApple4])t.storageMode=MTLStorageModeMemoryless;
            }
            return [d newTextureWithDescriptor:t];
        };
        if(mode==2&&w<dw&&h<dh&&[MTLFXSpatialScalerDescriptor supportsDevice:d]){
            auto spec=[MTLFXSpatialScalerDescriptor new];
            spec.inputWidth=w;spec.inputHeight=h;spec.outputWidth=dw;spec.outputHeight=dh;
            spec.colorTextureFormat=rgba;spec.outputTextureFormat=rgba;
            // On M1 the scaler's internal HDR compression loses most of
            // the solar range above ~255. Expose the linear scene first.
            // Both the camera image and scaled result retain 16-bit floats.
            spec.colorProcessingMode=MTLFXSpatialScalerColorProcessingModePerceptual;
            fx=[spec newSpatialScalerWithDevice:d];
            if(fx){
                captured=target(rgba,w,h,fx.colorTextureUsage|MTLTextureUsageRenderTarget,false);
                upscaled=target(rgba,dw,dh,fx.outputTextureUsage|MTLTextureUsageShaderRead,false);
                if(!captured||!upscaled){fx=nil;captured=nil;upscaled=nil;}
            }
        }
        depth=target(MTLPixelFormatDepth32Float,w,h,MTLTextureUsageRenderTarget,true);
        colour=target(rgba,w,h,MTLTextureUsageRenderTarget,true);
        resolved=target(rgba,w,h,MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead,false);
        if(fx){fx.colorTexture=captured;fx.outputTexture=upscaled;}
        NSLog(@"Camera %d x %d -> %d x %d, %@",w,h,dw,dh,w==dw?@"native":fx?@"MetalFX Spatial":mode?@"Catmull-Rom":@"bilinear");
        return colour&&depth&&resolved;
    }
    MTLRenderPassDescriptor *begin(id<MTLCommandBuffer> cmd,const Scene& s,int width,int height,id<MTLTexture> dst,float transmission){
        id<MTLDevice> d=cmd.device;
        auto& look=s.look;
        if(!grade(d,look)||!resize(d,width,height,int(dst.width),int(dst.height),look.scaler))return nil;
        auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
        auto a=pass.colorAttachments[0];
        a.texture=colour;a.resolveTexture=resolved;
        a.clearColor=MTLClearColorMake(0,0,0,1);
        a.loadAction=MTLLoadActionClear;a.storeAction=MTLStoreActionMultisampleResolve;
        pass.depthAttachment.texture=depth;
        pass.depthAttachment.clearDepth=0.;
        pass.depthAttachment.loadAction=MTLLoadActionClear;pass.depthAttachment.storeAction=MTLStoreActionDontCare;
        const auto& v=s.cam;
        bool reframed=v.tanH!=lastView.tanH||v.front.x!=lastView.front.x||v.front.y!=lastView.front.y||
                      v.front.z!=lastView.front.z||v.eye.x!=lastView.eye.x||v.eye.y!=lastView.eye.y||v.eye.z!=lastView.eye.z;
        if(s.lensTake!=take){clock.active=false;take=s.lensTake;}
        elapsed={clock.step(s.airTime,s.atmosphere.epoch,s.atmosphere.ordinal,look.autoExposure,reframed),
                 std::clamp(look.autoSpeed,.20f,2.50f)};
        lastView=v;
        sceneEV=std::clamp(look.sceneEV,graphics::Look::minEV,graphics::Look::maxEV);
        sensorStops=std::clamp(look.sensorStops,graphics::Look::minStops,graphics::Look::maxStops);
        auto dot=[&](Vec3 axis){return axis.x*v.sun.x+axis.y*v.sun.y+axis.z*v.sun.z;};
        float f=dot(v.front),k=.5f/(v.tanH*std::max(.001f,f));
        float aspect=width/float(height),r=std::max(2.f,float(width)*.00235f/v.tanH);
        sun={.5f+k*dot(v.right),.5f-k*aspect*dot(v.up),r/width,r/height};
        testing=look.lens&&f>.01f&&v.sun.z>0.f&&sun.x>0&&sun.x<1&&sun.y>0&&sun.y<1;
        auto clear=[cmd blitCommandEncoder];[clear fillBuffer:visible range:NSMakeRange(0,8) value:0];[clear endEncoding];
        if(testing)pass.visibilityResultBuffer=visible;
        float edge=std::min({sun.x,sun.y,1.f-sun.x,1.f-sun.y});
        effects={testing?1.f/(16*r*r):0.f,look.scaler&&!fx&&width!=outW?1.f:0.f,
                 look.lens==2?1.7f:float(look.lens),float(look.grade)};
        optics={look.vignette,look.grain,float(std::floor(s.airTime*24.)),0.f};
        beam=elements::ease(edge*16.f)*transmission*elements::ease(v.sun.z*28.f);
        return pass;
    }
    float beam=0;
    void sunProbe(id<MTLRenderCommandEncoder> en,id<MTLDepthStencilState> sky){
        if(!testing)return;
        [en setDepthStencilState:sky];[en setCullMode:MTLCullModeNone];
        [en setRenderPipelineState:probe];[en setVertexBytes:&sun length:sizeof(sun) atIndex:0];
        [en setVisibilityResultMode:MTLVisibilityResultModeCounting offset:0];
        [en drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
        [en setVisibilityResultMode:MTLVisibilityResultModeDisabled offset:0];
    }
    void image(id<MTLCommandBuffer> cmd,id<MTLTexture> src,id<MTLTexture> dst,bool finalPass){
        auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
        pass.colorAttachments[0].texture=dst;
        pass.colorAttachments[0].loadAction=MTLLoadActionDontCare;
        pass.colorAttachments[0].storeAction=MTLStoreActionStore;
        auto en=[cmd renderCommandEncoderWithDescriptor:pass];
        [en setRenderPipelineState:finalPass?finish:readSensor];
        [en setVertexBuffer:visible offset:0 atIndex:0];
        [en setVertexBytes:&effects length:sizeof(effects) atIndex:1];
        if(clock.active)[en setVertexBuffer:adaptation offset:0 atIndex:2];
        else{
            const simd_float2 neutral={};
            [en setVertexBytes:&neutral length:sizeof(neutral) atIndex:2];
        }
        [en setVertexBytes:&sceneEV length:sizeof(sceneEV) atIndex:3];
        [en setFragmentBytes:&sun length:sizeof(sun) atIndex:0];
        [en setFragmentBytes:&effects length:sizeof(effects) atIndex:1];
        simd_float4 shape={float(outW)/outH,beam,sensorStops,finalPass&&fx?1.f:0.f};
        [en setFragmentBytes:&shape length:sizeof(shape) atIndex:2];
        [en setFragmentBytes:&optics length:sizeof(optics) atIndex:3];
        [en setFragmentTexture:src atIndex:0];if(finalPass)[en setFragmentTexture:lut atIndex:1];
        [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [en endEncoding];
    }
    void present(id<MTLCommandBuffer> cmd,id<MTLTexture> dst){
        // Keep the history on this camera's command queue. No readback
        // or CPU wait is needed, including with multiple frames in flight.
        if(clock.active&&elapsed.x!=0){
            auto update=[cmd computeCommandEncoder];
            [update setComputePipelineState:meter];
            [update setTexture:resolved atIndex:0];
            [update setBuffer:adaptation offset:0 atIndex:0];
            [update setBytes:&elapsed length:sizeof(elapsed) atIndex:1];
            [update dispatchThreadgroups:MTLSizeMake(1,1,1) threadsPerThreadgroup:MTLSizeMake(256,1,1)];
            [update endEncoding];
        }
        if(fx){
            image(cmd,resolved,captured,false);
            [fx encodeToCommandBuffer:cmd];
        }
        image(cmd,upscaled?:resolved,dst,true);
    }
};
