#pragma once
#include "StationDraw.hpp"
void regionalCasters(const reach::Page&,const Land&,std::vector<Vec3>&);

// The moving aircraft is small enough to filter its whole projected area.
// Buildings need a depth comparison on the actual terrain. Keep their two
// snapped projections until the sun or the local survey window changes.
struct CastLight {
    static constexpr int side=1536, hull=1024;
    id<MTLRenderPipelineState> aircraft=nil,houses=nil,regional=nil;
    id<MTLTexture> wing=nil,wingDepth=nil,roofs=nil;
    id<MTLTexture> pairMap=nil,pairDepth=nil;
    static constexpr uint32_t roadSide=1152,closeSide=2048;
#ifdef XC_CAPTURE
    // Give the film camera room to orbit a whole group of walkers at
    // fine resolution. The interactive build never requests this map.
    static inline bool wideFilmBand=false;
#endif
    bool deferred=false;
    id<MTLRenderPipelineState> actors=nil;
    id<MTLTexture> traffic=nil;
    simd_float4 receiverFrame[3]{}; // Two actor bands and the shared roof origin.
    bool dual=false;
    struct Patch {
        id<MTLBuffer> vertices=nil,indices=nil;
        size_t first=0,count=0;
        float x=0,y=0,r=0;
        int page=-1;
    };
    std::vector<Patch> home;
    Patch area[reach::slots];
    simd_float4 transform[5]{};
    float cx=0.f,cy=0.f;
    bool valid=false;

    bool prepare(id<MTLDevice> d,id<MTLLibrary> lib){
        auto pipeline=[&](NSString* name,bool glider){
            auto p=[MTLRenderPipelineDescriptor new];
            p.vertexFunction=[lib newFunctionWithName:name];
            if([name isEqualToString:@"actorSun"]){
                p.fragmentFunction=[lib newFunctionWithName:@"actorShadowCoverage"];
                if(!p.fragmentFunction)return (id<MTLRenderPipelineState>)nil;
            }else if(glider){
                p.fragmentFunction=[lib newFunctionWithName:@"sailplaneInk"];
                p.colorAttachments[0].pixelFormat=MTLPixelFormatRG16Float;
            }
            p.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
            NSError* error=nil;
            auto pipe=[d newRenderPipelineStateWithDescriptor:p error:&error];
            if(!pipe)NSLog(@"Cast %@ %@",name,error);
            return pipe;
        };
        actors=pipeline(@"actorSun",false);
        aircraft=pipeline(@"sailplaneSun",true);
        houses=pipeline(@"buildingSun",false);
        regional=pipeline(@"regionalSun",false);
        auto map=[&](MTLPixelFormat format,int x,int y,bool mip){
            auto t=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:x height:y mipmapped:mip];
            t.storageMode=MTLStorageModePrivate;t.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
            return [d newTextureWithDescriptor:t];
        };
        wing=map(MTLPixelFormatRG16Float,hull,hull,true);
        wingDepth=map(MTLPixelFormatDepth32Float,hull,hull,false);
        roofs=map(MTLPixelFormatDepth32Float,2*side,side,false);
        traffic=map(MTLPixelFormatDepth32Float,2*roadSide,roadSide,false);
        return actors&&traffic&&aircraft&&houses&&regional&&wing&&wingDepth&&roofs;
    }
    // The core already has indexed Metal buffers. Store draw ranges only.
    template<class Buffers,class Filters>
    void index(const Scene& s,size_t pageSize,Buffers vertices,Buffers indices,const Filters& filters){
        home.clear();
        for(const auto& p:s.patches){
            if(!p.range.count||p.farLimit<1800.f||(!p.clubCaster&&s.world[p.range.first].kind!=1.5f))continue;
            sceneryPages::each(p.range.first,p.range.count,pageSize,[&](size_t slot,size_t first,size_t count){
                auto& filter=filters[slot];
                size_t start=filter.offset(first),end=filter.offset(first+count);
                if(end>start)home.push_back({vertices[slot],indices[slot],start,end-start,p.centre.x,p.centre.y,p.radius});
            });
        }
    }
    static MTLRenderPassDescriptor* pass(id<MTLTexture> target,bool store){
        auto p=[MTLRenderPassDescriptor renderPassDescriptor];
        p.depthAttachment.texture=target;
        p.depthAttachment.loadAction=MTLLoadActionClear;p.depthAttachment.clearDepth=0.;
        p.depthAttachment.storeAction=store?MTLStoreActionStore:MTLStoreActionDontCare;
        return p;
    }
    void bakeShip(id<MTLCommandBuffer> cmd,id<MTLDepthStencilState> depth,
                  Camera& cam,const ShipShadow& shadow){
        auto& shell=shadow.shell;
        cam.tug={0,0,0,0};dual=false;
        cam.part[0].w=0.f;
        if(cam.centre.z< -500.f||cam.sun.z<=.015f||shell.empty())return;
        auto buf=[cmd.commandQueue.device newBufferWithBytes:shell.data() length:shell.size()*sizeof(Vec3)
                           options:MTLResourceStorageModeShared];
        if(!buf)return;
        id<MTLBuffer> second=nil;
        if(!shadow.tugShell.empty()){
            auto d=cmd.commandQueue.device;
            if(!pairMap||!pairDepth){
                auto map=[&](MTLPixelFormat fmt,bool mip){
                    auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:2*hull height:hull mipmapped:mip];
                    desc.storageMode=MTLStorageModePrivate;desc.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
                    return [d newTextureWithDescriptor:desc];
                };
                pairMap=map(MTLPixelFormatRG16Float,true);
                pairDepth=map(MTLPixelFormatDepth32Float,false);
            }
            second=[d newBufferWithBytes:shadow.tugShell.data() length:shadow.tugShell.size()*sizeof(Vec3)
                                     options:MTLResourceStorageModeShared];
            dual=pairMap&&pairDepth&&second;
        }else{pairMap=nil;pairDepth=nil;}
        auto target=dual?pairMap:wing;
        auto p=pass(dual?pairDepth:wingDepth,false);
        auto ink=p.colorAttachments[0];
        ink.texture=target;ink.loadAction=MTLLoadActionClear;ink.storeAction=MTLStoreActionStore;
        ink.clearColor=MTLClearColorMake(0,0,0,0);
        auto en=[cmd renderCommandEncoderWithDescriptor:p];
        if(!en)return;
        en.label=@"Sailplane projected coverage and caster distance";
        [en setRenderPipelineState:aircraft];[en setDepthStencilState:depth];
        [en setVertexBuffer:buf offset:0 atIndex:0];
        [en setVertexBytes:&cam length:sizeof(cam) atIndex:1];
        [en setViewport:MTLViewport{0,0,hull,hull,0,1}];
        [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:shell.size()];
        if(dual){
            auto c=shadow.tugCentre;cam.tug={c.x,c.y,c.z,1.f};
            [en setViewport:MTLViewport{hull,0,hull,hull,0,1}];
            [en setVertexBuffer:second offset:0 atIndex:0];
            [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:shadow.tugShell.size()];
        }
        [en endEncoding];
        auto blit=[cmd blitCommandEncoder];if(!blit)return;
        [blit generateMipmapsForTexture:target];[blit endEncoding];
        cam.part[0].w=1.f;
    }
    void bake(const Scene& scene,id<MTLCommandBuffer> cmd,id<MTLDepthStencilState> depth,Camera& cam){
        bakeShip(cmd,depth,cam,scene.shadow);
        if(cam.sun.z<=.015f){cam.part[2].w=0.f;return;}
        float x=64.f*roundf(cam.eye.x/64.f),y=64.f*roundf(cam.eye.y/64.f);
        const float sunStep=.0004f*std::clamp(2.f*cam.sun.z,.20f,1.f);
        bool rebuild=!valid||x!=cx||y!=cy||simd_length_squared(cam.sun.xyz-transform[2].xyz)>sunStep*sunStep;
        std::vector<Vec3> verts;
        for(int k=0;k<reach::slots;++k){
            auto t=scene.district.cache[k].get();
            auto& q=area[k];
            int idPage=t?t->id:-1;
            if(q.page==idPage)continue;
            if(q.count)rebuild=true;
            q=Patch{};q.page=idPage;
            if(!t)continue;
            regionalCasters(*t,scene.land,verts);
            if(verts.empty())continue;
            q.vertices=[cmd.commandQueue.device newBufferWithBytes:verts.data() length:verts.size()*sizeof(Vec3)
                          options:MTLResourceStorageModeShared];
            if(!q.vertices){q.page=-1;continue;}
            q.count=verts.size();q.x=t->x+300.f;q.y=t->y+300.f;q.r=550.f;
            rebuild=true;
        }
        if(rebuild){
            valid=false;
            simd_float3 sun=simd_normalize(cam.sun.xyz);
            simd_float3 u=simd_make_float3(-sun.y,sun.x,0.f);
            u=simd_length_squared(u)<1.e-8f?simd_make_float3(1.f,0.f,0.f):simd_normalize(u);
            simd_float3 v=simd_cross(sun,u);
            receiverFrame[2]={x,y,145.f,0.f};
            transform[0]=simd_make_float4(u,0.f);
            transform[1]=simd_make_float4(v,0.f);
            transform[2]=simd_make_float4(sun,1.f);
            auto absolute=[&](simd_float3 axis){return double(x)*axis.x+double(y)*axis.y+145.*axis.z;};
            auto snap=[](double a,float width){
                const double texel=double(width)/side;
                return float(std::round(a/texel)*texel-a);
            };
            for(int i=0;i<2;i++){
                // Snap the absolute grid in double precision, then send only
                // the subtexel residual in the shared local caster frame.
                float span=i?3968.f:768.f;
                float vertical=span*sun.z+440.f*v.z;
                transform[3+i]={snap(absolute(u),span),snap(absolute(v),vertical),1.f/span,1.f/vertical};
            }
            auto en=[cmd renderCommandEncoderWithDescriptor:pass(roofs,true)];
            if(!en){cam.part[2].w=0.f;return;}
            en.label=@"Sun depth from the village shells";
            [en setDepthStencilState:depth];
            [en setVertexBytes:transform length:sizeof(transform) atIndex:1];
            [en setVertexBytes:&receiverFrame[2] length:sizeof(receiverFrame[2]) atIndex:3];
            for(unsigned i=0;i<2;i++){
                [en setViewport:MTLViewport{double(i*side),0,side,side,0,1}];
                [en setScissorRect:MTLScissorRect{i*side,0,side,side}];
                [en setVertexBytes:&i length:sizeof(i) atIndex:2];
                auto draw=[&](const Patch& p){
                    if(!p.count||fabsf(p.x-x)>2870.f+p.r||fabsf(p.y-y)>2870.f+p.r)return;
                    if(!i&&fabsf((p.x-x)*u.x+(p.y-y)*u.y)>390.f+p.r)return;
                    [en setVertexBuffer:p.vertices offset:0 atIndex:0];
                    if(p.indices)[en drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:p.count
                        indexType:MTLIndexTypeUInt32 indexBuffer:p.indices indexBufferOffset:p.first*sizeof(uint32_t)];
                    else [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:p.count];
                };
                [en setRenderPipelineState:houses];
                for(const auto& q:home)draw(q);
                [en setRenderPipelineState:regional];
                for(const auto& q:area)draw(q);
            }
            [en endEncoding];valid=true;cx=x;cy=y;
        }
        float ship=cam.part[0].w;
        std::copy(transform,transform+5,cam.part);
        cam.part[0].w=ship;
    }
    // Reuse the triangles already streamed to Metal. Separate depth
    // storage leaves the village atlas cached between camera changes.
    void bakeTraffic(const Scene& s,id<MTLCommandBuffer> cmd,id<MTLDepthStencilState> depth,
                     const Camera& cam,id<MTLBuffer> dynamic,float floor,id<MTLBuffer> indices=nil){
        receiverFrame[0]=receiverFrame[1]=simd_make_float4(0.f);
        float agl=std::max(0.f,cam.eye.z-floor);
        // Only enlarge the inner map. The outer band keeps the same
        // 650 m coverage, phase and resolution during climbs and descents.
        bool fine=traffic.height>=closeSide;
        bool need=s.fineShadows&&agl<(fine?218.f:178.f);
        if(!need)deferred=false;
        uint32_t nearSide=need?closeSide:roadSide;
#ifdef XC_CAPTURE
        if(need&&wideFilmBand)nearSide=3*closeSide;
#endif
        if(traffic.height!=nearSide&&!deferred){
            auto fmt=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                        width:nearSide+roadSide height:nearSide mipmapped:false];
            fmt.storageMode=MTLStorageModePrivate;
            fmt.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
            auto alt=[cmd.commandQueue.device newTextureWithDescriptor:fmt];
            if(alt)traffic=alt;
            else deferred=need; // No repeated allocation attempts on a short approach.
        }
        uint32_t inner=uint32_t(traffic.height);
        bool region=s.actorEnd>s.actorBegin&&s.actorEnd<=s.moving.size();
        bool air=s.skyEnd>s.skyBegin&&s.skyEnd<=s.moving.size();
        if(!dynamic||(!region&&!air)||!cam.part[2].w)return;
        if(agl>=780.f||cam.sun.z<.027f)return;
        auto en=[cmd renderCommandEncoderWithDescriptor:pass(traffic,true)];
        if(!en)return;
        en.label=@"Near walkers, riders and moving vehicles";
        [en setRenderPipelineState:actors];[en setDepthStencilState:depth];
        [en setVertexBuffer:dynamic offset:0 atIndex:0];
        [en setVertexBytes:&cam length:sizeof(cam) atIndex:1];
        float presence=std::clamp((780.f-agl)*.005f,0.f,1.f);
        for(unsigned i=0;i<2;++i){
            // Match the existing 46.875 mm grid even on a wide take.
            float span=i?650.f:96.f*std::max(1u,inner/closeSide);
            uint32_t pixels=i?roadSide:inner,x0=i?inner:0;
            float weight=i?presence:std::clamp((166.f-agl)/58.f,0.f,1.f);
            if(weight<=0.f)continue;
            // Move the useful area a little ahead of the observer. Snap
            // both coordinates in light space to preserve subpixel motion.
            simd_float3 centre=simd_make_float3(cam.eye.x,cam.eye.y,floor);
            float lead=span*.197f;
            if(!i&&fine){
                // A long lens sees a narrow strip ahead. Leaving half the
                // near atlas behind a low camera was putting the launch
                // office in the 56 cm road texels even in a tight shot.
                // Slide the useful area forward, without rescaling a texel.
                // A raised camera can retain the same strip further ahead.
                auto ease=[](float v){v=std::clamp(v,0.f,1.f);return v*v*(3.f-2.f*v);};
                float tele=ease((.461f-cam.right.w)/.244f);
                float overhead=ease((agl-4.f)/12.f)*(1.f-ease((-cam.forward.z-.095f)/.34f));
                lead+=tele*(19.f+91.f*overhead);
                // Once airborne, the ground under the eye is usually
                // outside the picture. Centre fine coverage near the
                // ground in the lower half of the view. Keep the same
                // snapped texels and a broad overlap with the far band.
                const float slope=std::max(.15f,-cam.forward.z+.12f*
                    std::abs(cam.up.z)*std::min(.85f,cam.right.w/float(std::max(.5,s.rig.aspect))));
                const float ahead=std::clamp(agl/slope,18.f,165.f);
                const float airborne=ease((agl-5.f)/17.f);
                lead+=(ahead-lead)*airborne;
            }
            centre.xy+=cam.forward.xy*lead;
            if(!i&&fine&&s.land.within(centre.x,centre.y)){
                float offset=float(s.land.height(centre.x,centre.y))-floor;
                centre.z+=std::clamp(offset,-.28f*lead,.28f*lead);
            }
            // Keep the world grid locked in double precision. The shader
            // subtracts this same exactly representable origin BEFORE the
            // projection so sub-decimetre samples survive 40 km from zero.
            double ox=512.*std::floor(cam.eye.x/512.f+.5f);
            double oy=512.*std::floor(cam.eye.y/512.f+.5f);
            long long centreTexel[2];
            auto snap=[&](int j){
                auto axis=cam.part[j];
                double c=double(centre.x)*axis.x+double(centre.y)*axis.y+double(centre.z)*axis.z;
                centreTexel[j]=std::llround(c*pixels/span);
                return float(centreTexel[j]*double(span)/pixels-(ox*axis.x+oy*axis.y+145.*axis.z));
            };
            receiverFrame[i]={snap(0),snap(1),1.f/span,weight};
            // Texture Y is inverted. Using the absolute light-texel index
            // keeps partial caster coverage fixed when the crop origin jumps.
            const uint32_t phase[]={uint32_t(centreTexel[0]-pixels/2-x0),uint32_t(-centreTexel[1]-pixels/2)};
            [en setViewport:MTLViewport{double(x0),0,double(pixels),double(pixels),0,1}];
            [en setScissorRect:MTLScissorRect{x0,0,pixels,pixels}];
            [en setVertexBytes:&receiverFrame[i] length:sizeof(receiverFrame[i]) atIndex:2];
            [en setFragmentBytes:phase length:sizeof(phase) atIndex:0];
            if(region)StationDraw{indices,s.stationParts}.draw(en,s.actorBegin,s.actorEnd,[&](size_t first,size_t end){
                [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:first vertexCount:end-first];
            });
            if(air)[en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:s.skyBegin vertexCount:s.skyEnd-s.skyBegin];
        }
        [en endEncoding];
    }
    void bind(id<MTLRenderCommandEncoder> en){
        [en setFragmentTexture:traffic atIndex:34];
        [en setFragmentBytes:receiverFrame length:sizeof(receiverFrame) atIndex:7];
        [en setFragmentTexture:dual?pairMap:wing atIndex:31];
        [en setFragmentTexture:roofs atIndex:32];
    }
};
