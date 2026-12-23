#pragma once
// Two flat, north-up light maps shared by all ground materials. The origin
// moves only by integral texels. The same roots always project to the same
// world texels regardless of view heading, lens, or visible TreeLab LOD.
namespace pilotveg {
struct CrownLight {
    using F=treelab::F;
    static constexpr int side=2048;
    struct Caster { F root, shape; };
    struct Tile {
        id<MTLTexture> mask=nil;
        F area={}, light={};
        std::array<int,reach::slots> pages{};
        bool valid=false;
    } tiles[2];
    id<MTLRenderPipelineState> stamp=nil;
    bool prepare(id<MTLDevice> d,id<MTLLibrary> lib){
        MTLRenderPipelineDescriptor *p=[MTLRenderPipelineDescriptor new];
        p.vertexFunction=[lib newFunctionWithName:@"castCrown"];
        p.fragmentFunction=[lib newFunctionWithName:@"crownShadow"];
        if(!p.vertexFunction||!p.fragmentFunction)return false;
        auto a=p.colorAttachments[0];
        a.pixelFormat=MTLPixelFormatRGBA8Unorm;
        // Coverage union. Many overlapping crowns cannot accumulate
        // more darkness than a single patch of full canopy.
        a.blendingEnabled=YES;
        a.sourceRGBBlendFactor=MTLBlendFactorOne;
        a.destinationRGBBlendFactor=MTLBlendFactorOneMinusSourceColor;
        a.sourceAlphaBlendFactor=MTLBlendFactorOne;
        a.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
        NSError* err=nil;
        stamp=[d newRenderPipelineStateWithDescriptor:p error:&err];
        if(!stamp){NSLog(@"TreeLab ground light %@",err);return false;}
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:a.pixelFormat
             width:side height:side mipmapped:YES];
        desc.mipmapLevelCount=5;
        desc.storageMode=MTLStorageModePrivate;
        desc.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;
        // The broad map also carries two 1024-square tiles along its
        // lower edge. Independent channels follow the five visibility
        // ranges while using the same two terrain texture bindings.
        for(auto& t:tiles){
            desc.height=(&t==tiles)?side:side+side/2;
            t.mask=[d newTextureWithDescriptor:desc];
            if(!t.mask)return false;
        }
        return true;
    }
    template<class Growth> void bake(Growth& owner,const Scene& s,id<MTLCommandBuffer> cmd){
        auto sun=s.cam.sun;
        auto eye=s.cam.eye;
        F ray={sun.x,sun.y,sun.z,0};
        for(int n=0;n<2;++n){
            auto& t=tiles[n];
            const float pitch=n?1.5f:.25f, span=side*pitch, snap=128*pitch;
            float east=snap*roundf(eye.x/snap),north=snap*roundf(eye.y/snap);
            float pad=.5f*span+158.f;
            // Do not invalidate the local tile on distant streaming.
            std::array<int,reach::slots> pages{};
            for(int i=0;i<reach::slots;++i){
                const auto& page=s.district.cache[i];
                if(!page||fabsf(page->x+300.f-east)>pad+316.f||
                          fabsf(page->y+300.f-north)>pad+316.f)continue;
                int layers=(!page->life.woody.empty()?1:0)+(!page->facade.woody.empty()?2:0);
                if(layers)pages[i]=4*(page->id+1)+layers;
            }
            if(t.valid&&east==t.area.x&&north==t.area.y&&t.pages==pages&&
               simd_length_squared(ray-t.light)<.000001f)continue;
            F area={east,north,1/span,pitch};
            std::vector<Caster> draw[3];
            auto add=[&](const Site& tree,int band){
                // All bands are fully present in the fine tile. In the
                // broad map separate long / 5, 6 / 7 and regional band 2.
                int tile=!n?0:band==2?2:band>=6?1:0;
                float x=tree.x,y=tree.y,h=tree.h;
                float reach=tile?1024.f+158.f:pad;
                if(fabsf(x-east)>reach||fabsf(y-north)>reach||h<.18f)return;
                int k=owner.form(tree);
                // A signed index selects BA instead of RG, even for form zero.
                if(n&&(band==5||band==7))k=-1-k;
                // AirRun scales each normalised catalogue form to the surveyed height.
                float angle=owner.turn(tree).angle;
                // A tangent plane avoids downhill shadows climbing back
                // under the tree. Above the crest use the same blended DEM.
                float r=std::clamp(h*.52f,2.5f,10.f);
                auto z=[&](float dx,float dy){return float(s.land.height(x+dx,y+dy));};
                float sx=(z(r,0)-z(-r,0))/(2*r),sy=(z(0,r)-z(0,-r))/(2*r);
                float sink=std::clamp(tree.z-z(0,0),-.12f*h,.025f*h);
                draw[tile].push_back({{x-east,y-north,sink,h/12.f},{angle,float(k),sx,sy}});
            };
            for(const auto& block:s.woody.stands){
                float reach=pad+block.radius;
                if(fabsf(block.centre.x-east)>reach||fabsf(block.centre.y-north)>reach)continue;
                for(auto i=block.begin;i<block.end;++i)add(s.woody.sites[i],block.band);
            }
            // Include offscreen casters and both sides of page seams.
            for(int i=0;i<reach::slots;++i)if(pages[i]){
                const auto& page=s.district.cache[i];
                for(auto& root:page->life.woody)add(root,1);
                for(auto& root:page->facade.woody)add(root,2);
            }
            id<MTLBuffer> sites[3]={nil,nil,nil};
            bool failed=false;
            for(int j=0;j<3;++j)if(!draw[j].empty()){
                sites[j]=owner.gpu.upload(draw[j]);
                failed|=!sites[j];
            }
            if(failed){t.valid=false;continue;}
            auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
            auto a=pass.colorAttachments[0];
            a.texture=t.mask;
            a.clearColor=MTLClearColorMake(0,0,0,0);
            a.loadAction=MTLLoadActionClear;a.storeAction=MTLStoreActionStore;
            auto enc=[cmd renderCommandEncoderWithDescriptor:pass];
            if(!enc){t.valid=false;continue;}
            enc.label=@"TreeLab projected ground light";
            [enc setRenderPipelineState:stamp];
            [enc setVertexBuffer:owner.run.map.regions offset:0 atIndex:1];
            [enc setFragmentTexture:owner.run.map.colour atIndex:0];
            for(int j=0;j<3;++j)if(sites[j]){
                // 192 m of movement is 96 compact texels, integral at all
                // five mips. Keep the viewport and scissor aligned.
                NSUInteger size=j?side/2:side,x=j==2?side/2:0,y=j?side:0;
                [enc setViewport:MTLViewport{double(x),double(y),double(size),double(size),0.,1.}];
                [enc setScissorRect:MTLScissorRect{x,y,size,size}];
                F constants[]={area,ray};
                if(j){constants[0].z=1.f/2048.f;constants[0].w=2.f;}
                [enc setVertexBytes:constants length:sizeof(constants) atIndex:0];
                [enc setVertexBuffer:sites[j] offset:0 atIndex:2];
                [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:2*draw[j].size()];
            }
            [enc endEncoding];
            auto blit=[cmd blitCommandEncoder];
            [blit generateMipmapsForTexture:t.mask];[blit endEncoding];
            t.area=area;t.light=ray;t.pages=pages;t.valid=blit!=nil;
        }
    }
    void bind(id<MTLRenderCommandEncoder> enc){
        F area[]={tiles[0].area,tiles[1].area};
        if(!tiles[0].valid||!tiles[1].valid)area[0].z=0.f;
        [enc setFragmentBytes:area length:sizeof(area) atIndex:2];
        [enc setFragmentTexture:tiles[0].mask atIndex:26];
        [enc setFragmentTexture:tiles[1].mask atIndex:27];
    }
};
}
