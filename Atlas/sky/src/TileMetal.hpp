#pragma once
#include "DownsDetail.hpp"
// Included after the pilot's ordinary RGBA texture uploader.
// Keep imagery and the pre-joined high-frequency channels distinct.
namespace chanctonbury {
struct Tiles {
    id<MTLTexture> observed=nil, maps[7]{};

    id<MTLTexture> fieldMaps=nil,gardens=nil,backGarden=nil;
    // Synthesise relief into the unused alpha of the opaque generated
    // sheet during upload. A dark flagstone and a pale one are level.
    // Only local joints become depressions. Green foliage sits above soil.
    static void gardenHeight(Image& image){
        const int n=image.w/2,w=image.w;
        auto tone=[&](int x,int y){
            auto v=image.pixels[y*w+x];
            return float((v&255u)+2*((v>>8)&255u)+((v>>16)&255u))*(1.f/1020.f);
        };
        auto unit=[](float v){return std::clamp(v,0.f,1.f);};
        for(int y=0;y<w;++y)for(int x=0;x<w;++x){
            int u=x/n*n,v=y/n*n;
            auto around=[&](int dx,int dy){return tone(std::clamp(x+dx,u,u+n-1),std::clamp(y+dy,v,v+n-1));};
            float c=tone(x,y);
            float local=.25f*(around(-5,0)+around(5,0)+around(0,5)+around(0,-5));
            float h=0.f;
            if(!v&&!u)h=.39f+1.76f*(c-local)+.52f*(c-.4f);
            else if(!v){
                float joint=unit((local-c-.042f)*6.8f);
                h=.72f-.66f*joint+.16f*(c-local);
            }else if(!u)h=.46f+1.48f*(c-local);
            else{
                uint32_t a=image.pixels[y*w+x];
                float green=(float((a>>8)&255u)-float(a&255u))/255.f;
                float leaf=unit(.27f+3.7f*green+.91f*(local-.36f));
                h=.065f+.78f*leaf+.72f*(c-local);
            }
            auto& dst=image.pixels[y*w+x];
            dst=(dst&0x00ffffffu)|(uint32_t(unit(h)*255.f+.5f)<<24);
        }
    }


    bool loadFields(id<MTLDevice> device,id<MTLCommandQueue> queue){
        constexpr NSUInteger size=treelab::downs_detail::side;
        auto data=treelab::downsDetail();
        auto format=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                     width:size height:size mipmapped:YES];
        format.textureType=MTLTextureType2DArray;
        format.arrayLength=4;
        format.storageMode=MTLStorageModeShared;
        format.usage=MTLTextureUsageShaderRead;
        fieldMaps=[device newTextureWithDescriptor:format];
        if(!fieldMaps)return false;
        for(NSUInteger i=0;i<4;i++){
            [fieldMaps replaceRegion:MTLRegionMake2D(0,0,size,size) mipmapLevel:0 slice:i
                    withBytes:data.data()+i*size*size bytesPerRow:4*size bytesPerImage:4*size*size];
        }
        auto cmd=[queue commandBuffer];
        auto blit=[cmd blitCommandEncoder];
        if(!blit)return false;
        [blit generateMipmapsForTexture:fieldMaps];
        [blit endEncoding];
        [cmd commit];
        return true;
    }

    static id<MTLTexture> mono(id<MTLDevice> device,id<MTLCommandQueue> queue,
                               const void* bytes,NSUInteger side){
        if(!bytes)return nil;
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm
            width:side height:side mipmapped:YES];
        desc.storageMode=MTLStorageModeShared;
        desc.usage=MTLTextureUsageShaderRead;
        auto layer=[device newTextureWithDescriptor:desc];
        if(!layer)return nil;
        [layer replaceRegion:MTLRegionMake2D(0,0,side,side) mipmapLevel:0 withBytes:bytes bytesPerRow:side];
        auto command=[queue commandBuffer];
        auto blit=[command blitCommandEncoder];
        if(!blit)return nil;
        [blit generateMipmapsForTexture:layer];
        [blit endEncoding];
        [command commit];
        return layer;
    }

    bool load(id<MTLDevice> device,id<MTLCommandQueue> queue,const Scene& s){
        NSString* dir=NSBundle.mainBundle.resourcePath;
        const std::string root=std::string(dir.fileSystemRepresentation)+"/";
        {
            // Only the registered 5 km square and a sampling gutter of the
            // July Sentinel-2 reference are needed. No resampling or flip.
            Image source,crop;
            if(!source.load(root+"Fields.jpg")||source.w!=4800||source.h!=1800)return false;
            crop.w=crop.h=1024;crop.pixels.resize(crop.w*crop.h);
            for(int j=0;j<crop.h;j++)
                std::copy_n(source.pixels.data()+source.w*(388+j)+1588,crop.w,crop.pixels.data()+j*crop.w);
            observed=texture(device,queue,crop);
            if(!observed)return false;
        }
        const char* names[]={"Fields.png","Ring.png","Materials.png"};
        for(int i=0;i<3;i++){
            Image picture;
            if(!picture.load(root+names[i])||picture.w!=1254||picture.h!=1254)return false;
            maps[i]=texture(device,queue,picture);
            if(!maps[i])return false;
        }
        NSString* bands[]={@"Plain.bin",@"Summit.bin",@"Down.bin"};
        for(int i=0;i<3;i++)@autoreleasepool {
            NSUInteger n=i==0?4096:2048;
            NSData* bytes=[NSData dataWithContentsOfFile:[dir stringByAppendingPathComponent:bands[i]]
                options:NSDataReadingMappedIfSafe error:nullptr];
            if(bytes.length!=n*n)return false;
            maps[i+3]=mono(device,queue,bytes.bytes,n);
            if(!maps[i+3])return false;
        }
        if(s.tileWeight.size()!=2500*2500)return false;
        maps[6]=mono(device,queue,s.tileWeight.data(),2500);
        Image areas;
        if(!areas.load(root+"Gardens.png")||areas.w!=1254||areas.h!=1254)return false;
        gardenHeight(areas);
        gardens=texture(device,queue,areas,7);
        if(!areas.load(root+"BackGarden.png")||areas.w!=1254||areas.h!=1254)return false;
        backGarden=texture(device,queue,areas);
        return gardens&&backGarden&&maps[6]!=nil&&loadFields(device,queue);
    }

    void bind(id<MTLRenderCommandEncoder> en)const{
        [en setFragmentTexture:observed atIndex:5];
        [en setFragmentTexture:fieldMaps atIndex:25];
        [en setFragmentTexture:gardens atIndex:28];
        [en setFragmentTexture:backGarden atIndex:29];
        for(int i=0;i<7;i++)[en setFragmentTexture:maps[i] atIndex:18+i];
    }
};

// The 5 m parcel grid is shared with stalks and livestock. Recompute the
// internal-edge channel for the GPU upload alone, as in Chanctonbury Tiles.
inline id<MTLTexture> crops(id<MTLDevice> d,id<MTLCommandQueue> q,const Image& grid){
    Image field=grid;
    int w=grid.w,h=grid.h;
    for(int y=1;y<h-1;y++)for(int x=1;x<w-1;x++){
        auto p=&grid.pixels[y*w+x];
        auto same=[&](int offset){return ((p[0]^p[offset])&65535u)==0;};
        bool interior=same(-1)&&same(1)&&same(-w)&&same(w);
        field.pixels[y*w+x]=(p[0]&0xff00ffffu)|(interior?0x00ff0000u:0u);
    }
    // The copied texture's blue channel is now the parcel-interior mask.
    // On its otherwise unused alpha channel retain an eligibility weight
    // from the ORIGINAL blue growth and alpha obstacle bytes. This copy
    // leaves CPU vegetation, canopy heights, and road exclusions intact.
    auto fade=[](float x){
        x=std::clamp(x,0.f,1.f);
        return x*x*(3.f-2.f*x);
    };
    for(size_t i=0;i<field.pixels.size();i++){
        auto src=grid.pixels[i];
        float growth=float((src>>16)&255u)/255.f;
        float canopy=float(src>>24)/255.f;
        float gate=fade((growth-.02f)/.29f)*(1.f-fade((canopy-.064f)/.306f));
        field.pixels[i]=(field.pixels[i]&0xffffffu)|(uint32_t(255.f*gate+.5f)<<24);
    }
    return texture(d,q,field,1);
}
}
