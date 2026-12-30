#import "Display.h"
#import "Shader.h"
#include "SceneryIndex.hpp"
#include "StreetVisibility.hpp"
#include "Aircraft.hpp"
#include "CockpitAtlas.hpp"
#import <MetalKit/MetalKit.h>
#import <simd/simd.h>
#include <atomic>
#include "DayFrame.hpp"
#include "CloudScreen.hpp"
#include "MetalCloud.hpp"
#include "FrameMetrics.hpp"
#include "UploadSlots.hpp"
#ifdef DOWNS_FLIGHT_TEST
#include "FlightTestMetal.hpp"
#endif
static std::atomic<double> gpuTime{0};
struct Camera { simd_float4 eye,right,up,forward,motion,centre,part[5],sun; elements::Breeze breeze; elements::Airways trafficSky; simd_float4 render,airOrigin,tug,cloudLight,hillCentres,residual; };
static_assert(sizeof(Camera)==3904,"Camera uniform layout");
static_assert(sizeof(Vertex)==40,"Metal vertex stride");
static id<MTLTexture> texture(id<MTLDevice>d,id<MTLCommandQueue>q,const Image&a,int levels=0,const std::vector<uint8_t>* surfaces=nullptr) {
    if(a.w<1||a.h<1)return nil;
    MTLTextureDescriptor* desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:a.w height:a.h mipmapped:YES];
    if(levels>0)desc.mipmapLevelCount=std::min<NSUInteger>(desc.mipmapLevelCount,levels);
    desc.usage=MTLTextureUsageShaderRead;
    desc.storageMode=MTLStorageModeShared;
    id<MTLTexture> tex=[d newTextureWithDescriptor:desc];
    if(!tex)return nil;
    if(surfaces){
        // Substitute only the GPU alpha plane. Preserve the legacy height
        // field in CPU memory for software rendering and live field queries.
        if(surfaces->size()!=a.pixels.size())return nil;
        constexpr int rows=64;
        std::vector<uint32_t> stripe(rows*a.w);
        for(int y=0;y<a.h;y+=rows){
            int count=std::min(a.h-y,rows);
            for(int i=0;i<count*a.w;i++){
                int k=y*a.w+i;
                stripe[i]=(a.pixels[k]&0xffffffu)|(uint32_t((*surfaces)[k])<<24);
            }
            [tex replaceRegion:MTLRegionMake2D(0,y,a.w,count) mipmapLevel:0
                withBytes:stripe.data() bytesPerRow:a.w*4];
        }
    }else [tex replaceRegion:MTLRegionMake2D(0,0,a.w,a.h) mipmapLevel:0 withBytes:a.pixels.data() bytesPerRow:a.w*4];
    if(tex.mipmapLevelCount==1)return tex;
    auto c=[q commandBuffer];
    auto b=[c blitCommandEncoder];[b generateMipmapsForTexture:tex];[b endEncoding]; [c commit];
    return tex;
}
#include "TileMetal.hpp"
#include "GardenBake.hpp"
#include "PilotGrowth.hpp"
#include "TerrainLight.hpp"
#include "CameraPass.hpp"
#include "AirframeLight.hpp"
#include "CastLight.hpp"
#include "CanopyWear.hpp"
#include "CabinReflection.hpp"
static id<MTLRenderPipelineState> program(id<MTLDevice>d,id<MTLLibrary> l,NSString*v,NSString*f,NSUInteger samples){
    MTLRenderPipelineDescriptor *p=[MTLRenderPipelineDescriptor new];
    p.vertexFunction=[l newFunctionWithName:v];if(f)p.fragmentFunction=[l newFunctionWithName:f];
    if(!p.vertexFunction||(f&&!p.fragmentFunction))return nil;
    p.colorAttachments[0].pixelFormat=MTLPixelFormatRGBA16Float;
    if(!f)p.colorAttachments[0].writeMask=MTLColorWriteMaskNone;
    if([f isEqualToString:@"glassColour"]||[f isEqualToString:@"driftColour"]){
        auto a=p.colorAttachments[0];
        a.blendingEnabled=YES;
        a.sourceRGBBlendFactor=MTLBlendFactorSourceAlpha;
        a.destinationRGBBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
        a.sourceAlphaBlendFactor=MTLBlendFactorOne;
        a.destinationAlphaBlendFactor=MTLBlendFactorOneMinusSourceAlpha;
    }
    p.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
    p.rasterSampleCount=samples;
    if(samples>1 && [f isEqualToString:@"landColour"]){
        p.alphaToCoverageEnabled=YES;
        // The pass clears alpha to one. Use leaf and stalk alpha for the
        // MSAA mask alone, never for compositing the view over the desktop.
        p.colorAttachments[0].writeMask=MTLColorWriteMaskRed|MTLColorWriteMaskGreen|MTLColorWriteMaskBlue;
    }
    NSError*e=nil;auto result=[d newRenderPipelineStateWithDescriptor:p error:&e];if(e)NSLog(@"Pipeline %@",e);return result;
}
// A colour layer, first-hit distances (two little-endian bytes) and a
// direct-beam map. All are private to one in-flight frame.
static id<MTLTexture> layer(id<MTLDevice> d,id<MTLTexture> previous,int w,int h,MTLPixelFormat format=MTLPixelFormatRGBA8Unorm) {
    if(previous&&previous.width==w&&previous.height==h&&previous.pixelFormat==format)return previous;
    auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
        width:w height:h mipmapped:NO];
    desc.storageMode=format==MTLPixelFormatRGBA16Float?MTLStorageModePrivate:MTLStorageModeShared;
    desc.usage=MTLTextureUsageShaderRead|MTLTextureUsageShaderWrite;
    return [d newTextureWithDescriptor:desc];
}
static void upload(id<MTLTexture> tex,const Image& img) {
    [tex replaceRegion:MTLRegionMake2D(0,0,img.w,img.h) mipmapLevel:0
         withBytes:img.pixels.data() bytesPerRow:img.w*4];
}
#include "XCMetal.hpp"
struct RegionBuffer {
    id<MTLBuffer> vertices=nil,indices=nil;
    size_t count=0,drawn=0;
    bool valid=false;
    sceneryPages::Groups groups;
};
static RegionBuffer packLayer(id<MTLDevice> device,const reach::Layer& part,int j,std::vector<StaticVertex>& scratch,float x=0,float y=0){
    size_t n=part.mesh.size();
    if(!n)return {nil,nil,0,0,true};
    scratch.resize(n);
    size_t kept=0;
    for(size_t i=0;i<n;i++){
        if(j&&pilotveg::replaced(part.mesh[i].kind))continue;
        auto v=StaticVertex::encode(part.mesh[i]);
        if(j)v.kind|=(i>=n-part.feet?9:j)<<4;
        else if(!part.morph.empty()&&part.morph[i]){v.kind=240;v.normal=part.morph[i];}
        scratch[kept++]=v;
    }
    n=kept;
    if(!n)return {nil,nil,0,0,true};
    // The same lossless indexer serves both the normal and look-ahead paths.
    auto indices=[device newBufferWithLength:n*sizeof(uint32_t) options:MTLResourceStorageModeShared];
    auto used=indices?sceneryPages::compact(scratch.data(),n,static_cast<uint32_t*>(indices.contents)):n;
    auto vertices=[device newBufferWithBytes:scratch.data() length:used*sizeof(StaticVertex) options:MTLResourceStorageModeShared];
    RegionBuffer result{vertices,indices,used,n,vertices!=nil};
    if(indices&&j)result.groups=sceneryPages::group(scratch.data(),static_cast<uint32_t*>(indices.contents),n,j,x,y);
    return result;
}

// The scene owns this job and its immutable terrain inputs. Only teardown
// waits for an unfinished job. An abrupt look or a seek uses normal loading.
struct SceneryJob {
    dispatch_group_t group=dispatch_group_create();
    std::shared_ptr<const reach::Page> page;
    std::shared_ptr<reach::Page> decoded;
    int incomingSlot=-1;
    int slot=-1,part=0;
    reach::Layer result;
    reach::Deck deck;
    RegionBuffer upload;
    std::vector<StaticVertex> scratch;
    ~SceneryJob(){dispatch_group_wait(group,DISPATCH_TIME_FOREVER);}
};
#ifdef XC_CAPTURE
// Offscreen regression fixture. Same renderer and attachment formats as the flight view.
static id<MTLTexture> xcResult;
static double xcGpuMS=0.;
static size_t xcLocalVertices=0;
static NSString *xcFixture;
#endif
@interface FlightMetal : MTKView
- (void)readAhead:(Scene&)s;
- (BOOL)refiningTrees;
- (BOOL)setup:(Scene&)s;
- (void)setFlightActive:(BOOL)active;
- (void)show:(const Scene&)s lighting:(soaring::DayFrame*)lighting;
@end
@implementation FlightMetal {
    std::unique_ptr<pilotveg::Growth> _growth;
    std::vector<pilotveg::Filter> _filters;
    size_t _layerCounts[reach::slots*3];
    sceneryPages::Groups _groups[reach::slots*3];
    id<MTLCommandQueue> _q;
    id<MTLBuffer> _handIndices,_stationIndices,_bodyOrder[2];
#ifdef DOWNS_FRAME_METRICS
    id _staticSet;
    BOOL _flightActive,_residencyBlocked;
    double _requestedMiB;
#endif
    id<MTLRenderPipelineState> _skyProg,_blueProg,_driftProg,_mapProg,_landProg,_glassProg,_terrainProg,_pilotProg;
    id<MTLRenderPipelineState> _inlandProg,_eastProg,_clearInland,_depthOnly;
    id<MTLDepthStencilState> _depth,_driftDepth,_skyDepth;
    chanctonbury::Tiles _tiles;
    GardenBake _gardens;
    TerrainLight _hills;
    XCTextures _country;
    CameraPass _camera;
    AirframeLight _airframe;
    CastLight _cast;
    CabinReflection _reflections;
    id<MTLTexture> _wear,_contacts,_crewAtlas,_pilotAtlas;
    id<MTLTexture> _clubGround,_regional,_ground,_sky,_detail,_dials,_woodland,_masonry,_cultivation;
    unsigned _revision,_mineralRevision;
    id<MTLTexture> _mineral;
    Vec3 _mineralOrigin;
    id<MTLTexture> _atlas[3];
    id<MTLTexture> _water[3],_distance[3],_beam[3];
    MetalCloud _kernel;
#ifdef DOWNS_FLIGHT_TEST
    flighttest::CloudCounters _counters;
#endif
    dispatch_group_t _readers[3];
    int _atlasIndex;
    NSMutableArray<id<MTLBuffer>> *_world, *_indices;
    id<MTLTexture> _survey,_plots;
    int _chart[reach::slots];
    RegionBuffer _countryMesh[gb::slots];
    uint64_t _countrySerial[gb::slots];
    id<MTLBuffer> _nearby[reach::slots*3],_localIndices[reach::slots*3];
    std::vector<StaticVertex> _packed;
    uint64_t _serial[reach::slots*3];
    NSUInteger _page;
    id<MTLBuffer> _motion[3];
    graphics::UploadSlots _uploads;
    const Scene*_s;
    soaring::DayFrame* _lighting;
}
// Ask for static terrain before a run. Keep using normal direct bindings
// when the API is unavailable. Never add streaming pages or drawables.
- (void)setFlightActive:(BOOL)active{
#ifdef DOWNS_FRAME_METRICS
    if(_flightActive==active)return;
    _flightActive=active;
    if(@available(macOS 15.0,*)){
        id<MTLResidencySet> terrain=_staticSet;
        if(!active){
            if(_requestedMiB>0){
                [_q removeResidencySet:terrain];
                [terrain endResidency];
                _requestedMiB=0;
            }
            _residencyBlocked=NO;
            return;
        }
        if(_residencyBlocked||![self.device supportsFamily:MTLGPUFamilyApple6])return;
#ifdef DOWNS_FLIGHT_TEST
        if([[NSBundle.mainBundle objectForInfoDictionaryKey:@"SDNoResidency"] boolValue])return;
#endif
        if(!terrain){
            MTLResidencySetDescriptor *desc=[MTLResidencySetDescriptor new];
            desc.label=@"South Downs fixed scenery";
            desc.initialCapacity=_world.count+_indices.count+18;
            terrain=[self.device newResidencySetWithDescriptor:desc error:nullptr];
            if(!terrain)return;
            for(id<MTLBuffer> b in _world)[terrain addAllocation:b];
            for(id<MTLBuffer> b in _indices)[terrain addAllocation:b];
            id<MTLTexture> maps[]={_ground,_regional,_clubGround,_crewAtlas,_pilotAtlas,_cultivation,_tiles.observed,_tiles.fieldMaps,_tiles.gardens,_tiles.backGarden,_detail,_woodland,_sky,_masonry};
            for(auto texture:maps)if(texture)[terrain addAllocation:texture];
            for(auto map:_tiles.maps)if(map)[terrain addAllocation:map];
            [terrain commit];
            _staticSet=terrain;
        }
        if(!terrain.allocatedSize||terrain.allocatedSize>self.device.recommendedMaxWorkingSetSize/3)return;
        [terrain requestResidency];
        [_q addResidencySet:terrain];
        _requestedMiB=terrain.allocatedSize/1048576.;
    }
#endif
}
- (BOOL)refiningTrees{return _growth&&_growth->settling();}
- (BOOL)setup:(Scene&)s{
    auto d=self.device;
    _q=[d newCommandQueue];
#ifdef DOWNS_FLIGHT_TEST
    _counters.setup(d);
#endif
    _atlasIndex=-1;
    for(int i=0;i<3;i++){
        _readers[i]=dispatch_group_create();
    }
    self.paused=YES;self.enableSetNeedsDisplay=NO;self.autoResizeDrawable=NO;
    self.depthStencilPixelFormat=MTLPixelFormatDepth32Float;
    self.colorPixelFormat=MTLPixelFormatBGRA8Unorm;
    // Reverse float depth so centimetres on the long lens remain distinct.
    // Keep the 45 mm cockpit clip and use 4 subpixel coverage samples where available.
    self.clearDepth=0.;self.clearColor=MTLClearColorMake(0.,0.,0.,1.);
    self.sampleCount=[d supportsTextureSampleCount:4]?4:([d supportsTextureSampleCount:2]?2:1);
    NSError *error=nil;
#ifdef XC_CAPTURE
    NSString *shaderPath=xcFixture;
#else
    NSString *shaderPath=NSBundle.mainBundle.resourcePath;
#endif
    NSString* src=downsShader(shaderPath,&error);
    if(!src)return NO;
    // Keep the shared staticScene clip calculation invariant between
    // the depth-only pipeline and its equal-depth colour resolve.
    MTLCompileOptions *options=[MTLCompileOptions new];
    options.preserveInvariance=YES;
    id<MTLLibrary> lib=[d newLibraryWithSource:src options:options error:&error];
    if(!lib){NSLog(@"Shader %@",error);return NO;}
    if(!_hills.prepare(d,lib,s.land)||!_camera.prepare(d)||!_airframe.prepare(d,lib)||!_reflections.prepare(d,lib))return NO;
    if(!_cast.prepare(d,lib))return NO;
    _driftProg=program(d,lib,@"driftVertex",@"driftColour",self.sampleCount);
    _skyProg=program(d,lib,@"canopySky",@"skyColour",self.sampleCount);
    _blueProg=program(d,lib,@"canopySky",@"blueSky",self.sampleCount);
    _mapProg=program(d,lib,@"staticScene",@"landColour",self.sampleCount);
    _landProg=program(d,lib,@"landscape",@"landColour",self.sampleCount);
    _glassProg=program(d,lib,@"glassVertex",@"glassColour",self.sampleCount);
    _pilotProg=program(d,lib,@"landscape",@"pilotColour",self.sampleCount);
    _terrainProg=program(d,lib,@"staticScene",@"terrainColour",self.sampleCount);
    _depthOnly=program(d,lib,@"staticScene",nil,self.sampleCount);
    _inlandProg=program(d,lib,@"staticScene",@"inlandColour",self.sampleCount);
    _clearInland=program(d,lib,@"staticScene",@"clearInland",self.sampleCount);
    _eastProg=program(d,lib,@"staticScene",@"eastColour",self.sampleCount);
    if(!_driftProg||!_skyProg||!_mapProg||!_landProg||!_glassProg||!_pilotProg||!_terrainProg)return NO;
    auto ds=[MTLDepthStencilDescriptor new];ds.depthWriteEnabled=YES;ds.depthCompareFunction=MTLCompareFunctionGreater;
    _depth=[d newDepthStencilStateWithDescriptor:ds];
    ds.depthWriteEnabled=NO;
    _driftDepth=[d newDepthStencilStateWithDescriptor:ds];
    ds.depthCompareFunction=MTLCompareFunctionEqual;
    _skyDepth=[d newDepthStencilStateWithDescriptor:ds];
    if(!_skyDepth||!_driftDepth)return NO;
    if(self.sampleCount!=4)return NO;
    NSString* treeShader=[shaderPath stringByAppendingPathComponent:@"TreeLab.metal"];
    NSRange split=[src rangeOfString:@"vertex Vary canopySky"];
    if(!treeShader||split.location==NSNotFound)return NO;
    NSString* body=[NSString stringWithContentsOfFile:treeShader encoding:NSUTF8StringEncoding error:&error];
    if(!body)return NO;
    NSString* code=[[src substringToIndex:split.location] stringByAppendingString:body];
    _growth=std::make_unique<pilotveg::Growth>(d,code);
    if(!_growth->ready){NSLog(@"TreeLab catalogue unavailable");return NO;}
    _page=sceneryPages::capacity(d.maxBufferLength);
    if(!_page || s.world.empty() || s.world.size()%3)return NO;
    _world=[NSMutableArray new];_indices=[NSMutableArray new];
    {
        std::vector<StaticVertex> mesh;
        for(size_t first=0;first<s.world.size();first+=_page){
            size_t count=std::min<size_t>(_page,s.world.size()-first);
            mesh.resize(count);
            sceneryPages::encodePage(mesh.data(),s.world.data(),s.patches,first,count);
            // Strip every woody projection, including distant duplicates.
            // Preserve source offsets for CPU mode and regional foundations.
            auto& filter=_filters.emplace_back();
            count=filter.strip(mesh.data(),s.world.data()+first,count);
            size_t space=std::max<size_t>(1,count);
            auto index=[d newBufferWithLength:space*sizeof(uint32_t) options:MTLResourceStorageModeShared];
            if(!index)return NO;
            size_t used=sceneryPages::compact(mesh.data(),count,static_cast<uint32_t*>(index.contents));
            auto page=[d newBufferWithBytes:mesh.data() length:std::max<size_t>(1,used)*sizeof(StaticVertex) options:MTLResourceStorageModeShared];
            if(!page)return NO;
            [_world addObject:page];[_indices addObject:index];
        }
    }
    _cast.index(s,_page,_world,_indices,_filters);
    if(s.district.data){
        constexpr int pixels=reach::side*reach::ring;
        auto format=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
            width:pixels height:pixels mipmapped:NO];
        format.usage=MTLTextureUsageShaderRead;format.storageMode=MTLStorageModePrivate;
        _survey=[d newTextureWithDescriptor:format];
        // Same RGBA8 layout as the survey. B carries crop variation, A is the surface class.
        _plots=[d newTextureWithDescriptor:format];
        if(!_survey||!_plots)return NO;
    }
    if(!_country.prepare(d,_q,s))return NO;
    _regional=s.land.region?texture(d,_q,s.regional):nil;
    _clubGround=s.land.region?texture(d,_q,s.clubGround):_detail;
    if(s.land.region&&(!_regional||!_clubGround))return NO;
    _ground=texture(d,_q,s.ground,0,&s.surfaces);_sky=texture(d,_q,s.sky);
    _detail=texture(d,_q,s.detail);_woodland=texture(d,_q,s.woodland,7);
    if(!_gardens.prepare(d,lib)||!_tiles.load(d,_q,s)){NSLog(@"Chanctonbury terrain inputs unavailable");return NO;}
    {
        Image atlas;
        if(!s.crewAtlasPath.empty()&&atlas.load(s.crewAtlasPath)&&atlas.w==3072&&(atlas.h==1024||atlas.h==2048))
            _crewAtlas=texture(d,_q,atlas);
        // The crew shader can still fall back to vertex colours when the
        // optional atlas cannot be installed. Never sample an unrelated map.
        if(!_crewAtlas)_crewAtlas=texture(d,_q,Image{1,1,0,{0xffffffff}},1);
        if(!_crewAtlas)return NO;
        Image face;
        if(s.pilotFace.available()&&face.load(s.facePath)&&face.w==1024&&face.h==1024)
            _pilotAtlas=texture(d,_q,face);
        s.faceTexture=_pilotAtlas!=nil;
    }
    _wear=acrylic::scratches(d,_q);
    _contacts=acrylic::contacts(d,_q);
    if(!_wear||!_contacts)return NO;
    _masonry=texture(d,_q,s.masonry,7);
    _cultivation=chanctonbury::crops(d,_q,s.cultivation);
    if(!(_world&&_ground&&_sky&&_detail&&_woodland&&_masonry&&_cultivation&&_q&&_depth))return NO;
    // Retain the expanded CPU path when the immutable index buffer cannot be allocated.
    auto order=cockpit::handIndices();
    _handIndices=[d newBufferWithBytes:order.data() length:order.size()*sizeof(uint16_t)
                                    options:MTLResourceStorageModeShared];
    s.indexedHands=_handIndices!=nil;
    for(int k=0;k<2;k++){
        auto order=exteriorOrder(k?&s.pilotFace:nullptr);
        _bodyOrder[k]=[d newBufferWithBytes:order.data() length:order.size()*sizeof(uint32_t)
                            options:MTLResourceStorageModeShared];
    }
    s.hands.indexExterior=_bodyOrder[0]&&_bodyOrder[1];
    auto bank=s.stationIndices();
    if(!bank.empty())_stationIndices=[d newBufferWithBytes:bank.data() length:bank.size()*sizeof(uint16_t)
                                                 options:MTLResourceStorageModeShared];
    s.stationParts.enabled=_stationIndices!=nil;
    return YES;
}
- (void)readAhead:(Scene&)s{
    auto& w=s.district;
    if(!s.sceneryJob&&!w.data)return;
    if(!s.sceneryJob)s.sceneryJob=std::make_shared<SceneryJob>();
    auto job=s.sceneryJob.get();
    if(dispatch_group_wait(job->group,DISPATCH_TIME_NOW)!=0)return;
    if(job->decoded)w.incoming[job->incomingSlot]=std::move(job->decoded);
    int slot=-1;
    int request=w.nextIncoming(s.cam.eye,slot);
    if(job->page){
        auto& page=w.cache[job->slot];
        if(page==job->page){
            auto& part=job->part==1?page->life:page->facade;
            if(!part.serial&&job->upload.valid){
                part.mesh.swap(job->result.mesh);
                part.feet=job->result.feet;
                part.woody=std::move(job->result.woody);
                if(job->part==1)page->deck=std::move(job->deck);
                part.serial=++w.seq;
                const int at=job->slot*3+job->part;
                _layerCounts[at]=job->upload.drawn;
                _groups[at]=std::move(job->upload.groups);
                _nearby[at]=job->upload.vertices;
                _localIndices[at]=job->upload.indices;
                _serial[at]=part.serial;
#ifdef DOWNS_FRAME_METRICS
                if(auto r=flighttest::current.sample)r->prefetched=1;
#endif
            }
        }
        job->page.reset();job->upload={};job->result=reach::Layer{};
    }
    // The previous frame nominated a page just outside the viewing cone
    // or the distance limit. At most one generation and upload can be live.
    int k=w.nextSlot,j=w.nextPart;
    if(k<0||!w.cache[k]||(j==1?w.cache[k]->life:w.cache[k]->facade).serial){
        // Use the existing worker only when no detail mesh is pending.
        // The region is immutable and stays alive until decoding finishes.
        if(request>=0){
            job->incomingSlot=slot;
            auto data=w.data;
            dispatch_group_async(job->group,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
                job->decoded=reach::Window::decode(*data,request);
            });
        }
        return;
    }
    job->slot=k;job->part=j;job->page=w.cache[k];
    auto device=self.device;
    dispatch_group_async(job->group,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        @autoreleasepool {
            s.buildDetail(*job->page,j,job->result.mesh,&job->result.woody,&job->deck,&job->result.feet);
            job->upload=packLayer(device,job->result,j,job->scratch,job->page->x,job->page->y);
        }
    });
}
- (void)show:(const Scene&)s lighting:(soaring::DayFrame*)lighting{
    _s=&s;
    CGSize a=self.bounds.size;
    if(a.width<1||a.height<1)return;
    // A long-lens pass occupies a small part of a Retina screen. Let the
    // observer use up to 2560 display pixels, bounded by native scale.
    // Preserve the pilot budget and the four-sample depth configuration.
    bool observer=s.rig.mode==ViewMode::Ground;
    double k=std::min({(observer?2560.:1920.)/a.width,(observer?1664.:1320.)/a.height,
                       double(self.window.backingScaleFactor)});
    // Internal scale is independent of presentation and terrain range.
    CGSize size=CGSizeMake(std::max(1.,round(a.width*k)),std::max(1.,round(a.height*k)));
    if(!CGSizeEqualToSize(size,self.drawableSize))self.drawableSize=size;
    _lighting=lighting;
    [self draw];
    _lighting=nullptr;
}
- (void)drawRect:(NSRect)rect {
    if(!_s||!_q)return;
    const Scene&s=*_s;const auto&v=s.cam;
#ifdef DOWNS_FRAME_METRICS
    auto ticket=flighttest::current;
    auto *measure=ticket.sample;
    if(measure){
        // Yield to critical memory pressure and wait for the next flight.
        if(_requestedMiB>0&&measure->memory.pressure>=4){
            [self setFlightActive:NO];
            _residencyBlocked=YES;
        }
        measure->residencyRequest=_requestedMiB;
    }
#endif
#ifdef DOWNS_FLIGHT_TEST
    id<MTLCounterSampleBuffer> samples=nil;
#endif
    graphics::UploadSlots::Lease uploadSlot(_uploads);
#ifdef DOWNS_FRAME_METRICS
    // 1 waited for a slot, 2 coalesced a tick without submitting GPU work.
    if(measure)measure->busy=uploadSlot?int(uploadSlot.waited):2;
#endif
    if(!uploadSlot)return;
    auto slot=uploadSlot.slot();
    // All instrument pages are refreshed as a set. The rest of the atlas
    // is static. Each pool entry is seeded once before partial transfers.
    if(s.dials.revision!=_revision){
        const auto& a=s.dials;
        int slot=-1;
        for(int i=0;i<3;i++)if(dispatch_group_wait(_readers[i],DISPATCH_TIME_NOW)==0){slot=i;break;}
        id<MTLTexture> tex=slot<0?nil:_atlas[slot];
        if(slot<0){
            // Every atlas is being sampled. Keep the previous dials and
            // retry the latest revision next draw, without allocating a
            // full extra atlas during a GPU stall.
        }else if(!tex||tex.width!=a.w||tex.height!=a.h){
            auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:a.w height:a.h mipmapped:NO];
            desc.storageMode=MTLStorageModeShared;desc.usage=MTLTextureUsageShaderRead;
            tex=[self.device newTextureWithDescriptor:desc];
            [tex replaceRegion:MTLRegionMake2D(0,0,a.w,a.h) mipmapLevel:0 withBytes:a.pixels.data() bytesPerRow:a.w*4];
            _atlas[slot]=tex;
        }else for(auto r:cockpit::liveRects){
            const int x=int(r.x),y=a.h-int(r.y+r.h);
            [tex replaceRegion:MTLRegionMake2D(x,y,int(r.w),int(r.h)) mipmapLevel:0
                  withBytes:a.pixels.data()+y*a.w+x bytesPerRow:a.w*4];
        }
        if(tex){_atlasIndex=slot;_dials=tex;_revision=a.revision;}
    }
    auto cmd=[_q commandBuffer];
    if(!cmd)return;
    id<MTLTexture> water=_detail,range=_detail,beam=_detail;
    int pixelWidth=int(self.drawableSize.width),pixelHeight=int(self.drawableSize.height);
    float renderScale=s.look.percent()*.01f;
    pixelWidth=std::max(1,int(roundf(pixelWidth*renderScale)));
    pixelHeight=std::max(1,int(roundf(pixelHeight*renderScale)));
    // Weather keeps its full sampling grid through every range adjustment.
    constexpr int baseWidth=graphics::levels[0].clouds;
    _kernel.nimbus=s.nimbusClouds;
    _kernel.detailed=s.fineClouds;
    _kernel.clearHaze=s.clearHaze;
    const int width=(_kernel.attempted&&!_kernel.pipeline)?256:
                    s.fineClouds?std::min(1024,baseWidth*3/2):baseWidth;
    auto& wx=_lighting?*_lighting:soaring::frame(s,pixelWidth,pixelHeight,width,true);
    if(_lighting)wx.sizeVolume(v,pixelWidth,pixelHeight,width,true);
    bool weather=wx.active;
#ifdef DOWNS_FRAME_METRICS
    double cloudStart=flighttest::now();
    if(measure){
#ifdef DOWNS_FLIGHT_TEST
        samples=_counters.available(self.device,slot);
#endif
        measure->width=pixelWidth;measure->height=pixelHeight;
        if(weather){measure->cloudWidth=wx.colour.w;measure->clouds=int(wx.cells.size());}
    }
#endif
    if(weather){
        auto format=wx.cells.empty()?MTLPixelFormatRGBA8Unorm:MTLPixelFormatRGBA16Float;
        auto a=layer(self.device,_water[slot],wx.colour.w,wx.colour.h,format);
        if(!a)a=layer(self.device,nil,wx.colour.w,wx.colour.h);
        auto b=layer(self.device,_distance[slot],wx.colour.w,wx.colour.h);
        auto c=layer(self.device,_beam[slot],wx.shade.w,wx.shade.h);
        if(a&&b&&c){
            _water[slot]=a;_distance[slot]=b;_beam[slot]=c;
            water=a;range=b;beam=c;
            upload(c,wx.shade);
            float aspect=float(pixelWidth)/pixelHeight;
            const auto& sky=s.breeze;
            _kernel.pulse=simd_make_float4(sky.lightX-v.eye.x,sky.lightY-v.eye.y,
                                           sky.lightZ-v.eye.z,sky.lightPulse);
            bool encoded=false;
#ifdef DOWNS_FLIGHT_TEST
            if(!wx.cells.empty())encoded=_kernel.encode(self.device,cmd,v,aspect,wx.cells,a,b,samples);
#else
            if(!wx.cells.empty())encoded=_kernel.encode(self.device,cmd,v,aspect,wx.cells,a,b);
#endif
#ifdef DOWNS_FRAME_METRICS
            if(measure)measure->cloudMode=encoded?1:wx.cells.empty()?0:2;
#endif
            if(!encoded){
                // The portable fallback uploads byte pixels. Never send
                // them to the private, eight-byte-per-pixel cloud target.
                if(wx.colour.w>256||a.pixelFormat!=MTLPixelFormatRGBA8Unorm){
                    int w=std::min(256,wx.colour.w);
                    wx.colour.h=std::max(2,int(std::round(wx.colour.h*(float(w)/wx.colour.w))));
                    wx.colour.w=w;
                    water=layer(self.device,nil,wx.colour.w,wx.colour.h);
                    range=layer(self.device,b,wx.colour.w,wx.colour.h);
                    if(!water||!range){weather=false;water=range=_detail;}
                }
                if(weather){
                    soaring::renderVolume(v,aspect,wx.cells,wx.colour,wx.range,s.clearHaze);
                    upload(water,wx.colour);upload(range,wx.range);
                }
            }
        }else weather=false;
    }
    // Acquire a display surface only after the independent uploads and
    // cloud commands are ready. A skipped drawable must release its slot.
#ifdef DOWNS_FRAME_METRICS
    if(measure&&weather){
        measure->encodeCloud=flighttest::msSince(cloudStart);measure->cloudWidth=wx.colour.w;
    }
    double acquire=flighttest::now();
#endif
#ifdef XC_CAPTURE
    auto dsc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:self.colorPixelFormat
        width:self.drawableSize.width height:self.drawableSize.height mipmapped:NO];
    dsc.storageMode=MTLStorageModeShared;
    dsc.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead|MTLTextureUsageShaderWrite;
    xcResult=[self.device newTextureWithDescriptor:dsc];
    struct Target { id<MTLTexture> texture; operator bool()const{return texture!=nil;} } drawable{xcResult};
#else
    auto drawable=self.currentDrawable;
#endif
    auto pass=drawable?_camera.begin(cmd,s,pixelWidth,pixelHeight,drawable.texture,weather?wx.beam:1.f):nil;
#ifdef DOWNS_FRAME_METRICS
    if(measure){
        measure->drawable=flighttest::msSince(acquire);
        if(drawable){
            // Include the actual presented texture size even for a scaled view.
            measure->width=int(drawable.texture.width);
            measure->height=int(drawable.texture.height);
        }
    }
    double renderStart=flighttest::now();
#endif
    if(!pass||!drawable)return;
    _gardens.bake(s,cmd,_tiles);
    _country.update(s,cmd);
    _hills.bake(s,cmd);
    _growth->groundLight.bake(*_growth,s,cmd);
    _growth->update(s,pixelWidth,pixelHeight);
    // Stage only arrivals in the command buffer that draws them. CPU writes
    // never race a previous frame sampling the same atlas coordinates.
    if(_survey){
        id<MTLBlitCommandEncoder> blit=nil;
        for(int k=0;k<reach::slots;k++){
            auto& page=s.district.cache[k];if(!page||_chart[k]==page->id+1)continue;
            constexpr int stride=1280,rows=reach::side;
            auto uploadPage=[self.device newBufferWithLength:stride*rows*2 options:MTLResourceStorageModeShared];
            if(!uploadPage)continue;
            for(int j=0;j<reach::side;j++)memcpy((uint8_t*)uploadPage.contents+stride*j,
                page->map.data()+j*reach::side,reach::side*4);
            // The two planes already reserve 1280-byte rows. A full
            // 308-pixel RGBA plot row fits without increasing staging space.
            static_assert(stride>=rows*4);
            const auto* built=page->built.empty()?nullptr:page->built.data();
            const auto* crop=page->cultivation.empty()?nullptr:page->cultivation.data();
            auto* plotBytes=static_cast<uint8_t*>(uploadPage.contents)+stride*rows;
            for(int j=0;j<rows;j++){
                auto* row=reinterpret_cast<uint32_t*>(plotBytes+j*stride);
                for(int x=0;x<rows;x++){
                    int i=j*rows+x;
                    uint32_t extra=(uint32_t(crop?crop[i]:0)<<16)|(uint32_t(built?built[i].surface:128)<<24);
                    row[x]=uint32_t(page->pasture[i])|extra;
                }
            }
            if(!blit)blit=[cmd blitCommandEncoder];
            [blit copyFromBuffer:uploadPage sourceOffset:0 sourceBytesPerRow:stride sourceBytesPerImage:stride*reach::side
                 sourceSize:MTLSizeMake(reach::side,reach::side,1) toTexture:_survey destinationSlice:0 destinationLevel:0
                 destinationOrigin:MTLOriginMake((k%reach::ring)*reach::side,(k/reach::ring)*reach::side,0)];
            [blit copyFromBuffer:uploadPage sourceOffset:stride*rows sourceBytesPerRow:stride sourceBytesPerImage:stride*rows
                 sourceSize:MTLSizeMake(rows,rows,1) toTexture:_plots destinationSlice:0 destinationLevel:0
                 destinationOrigin:MTLOriginMake((k%reach::ring)*rows,(k/reach::ring)*rows,0)];
#ifdef DOWNS_FRAME_METRICS
            if(measure)++measure->uploads;
#endif
            _chart[k]=page->id+1;
        }
        if(blit)[blit endEncoding];
    }
#ifdef DOWNS_FLIGHT_TEST
    flighttest::CloudCounters::attach(pass,samples);
#endif
    auto vec=[](Vec3 a,float b){return simd_make_float4(a.x,a.y,a.z,b);};

    Camera cam={vec(v.eye,float(s.airTime)),vec(v.right,v.tanH),vec(v.up,v.tanH*pixelHeight/pixelWidth),vec(v.front,2.f*v.tanH/float(pixelWidth)),
        simd_make_float4(s.cloudX/1800.f,s.cloudY/1800.f,0,0)};
    // Use the actual grid origins from TerrainLight. Recomputing the
    // snap in Metal can pick the neighbouring patch for one frame near
    // a half-step, especially far from the scenery coordinate origin.
    cam.hillCentres={_hills.area[0].place.x,_hills.area[0].place.y,
                     _hills.area[1].place.x,_hills.area[1].place.y};
    if(weather){
        // Day zero is the legacy sky. +8 allows rain texture reads. The
        // fractional part increases continuously as we approach a shower,
        // so a distant cell appearing cannot switch all the haze at once.
        float nearby=0.f;
        for(const auto& c:wx.cells)if(c.rain>0.f){
            float x=c.x-v.eye.x,y=c.y-v.eye.y;
            float d2=x*x+y*y;
            float fade=std::clamp((240250000.f-d2)/94000000.f,0.f,1.f);
            nearby=std::max(nearby,std::min(1.f,c.rain*fade/(1.f+d2/16000000.f)));
        }
        float mode=float(std::max(1,s.atmosphere.day))+(nearby>0.f?8.f+.5f*nearby:0.f);
        cam.motion=simd_make_float4(wx.west,wx.south,mode,wx.beam);
    }
    cam.sun=simd_make_float4(v.sun.x,v.sun.y,v.sun.z,1.f/v.sun.depth());
    cam.render={s.quality.range,s.clearHaze?0.f:s.look.density(),water.pixelFormat==MTLPixelFormatRGBA16Float?1.f:0.f,0.f};
    // DayFrame::light pre-fills the entire atlas with 255. Only
    // footprints can change it, even when cloud visibility is disabled.
    // Preserve the <0.5 test for the portable receiver format.
    if(weather&&wx.footprints.empty())cam.render.z=cam.render.z>.5f?2.f:-1.f;
    // The droplet response is proportional to the local illumination
    // of a Nimbus volume. The release and portable paths keep their scale.
    cam.cloudLight.x=weather&&cam.render.z>.5f&&_kernel.nimbus&&_kernel.palette.pipeline?1.f:0.f;
    cam.breeze=s.breeze;cam.trafficSky=s.trafficSky;
    cam.centre=vec(s.shadow.centre,float(self.sampleCount));
    _cast.bake(s,cmd,_depth,cam);
    // Zero means no aircraft projection. One enables ordinary casters.
    // A longer distance supplies the common receiving patch on vapour.
    if(weather&&cam.part[0].w>0.f&&wx.beam>.01f)
        cam.part[0].w=soaring::volume::shadowRange(v,wx.cells,float(pixelWidth)/pixelHeight);
    // Upload each worker's output once. Establish opaque aircraft depth
    // first so covered landscape pixels can be rejected on the GPU.
    id<MTLBuffer> dynamic=nil;
    size_t total=s.motionCount(),glassStart=0,glassCount=0,lateCount=0,otherGlass=0;
    if(total){
        NSUInteger bytes=total*sizeof(Vertex);
        if(_motion[slot].length<bytes){
            NSUInteger capacity=(bytes+262143)&~NSUInteger(262143);
            _motion[slot]=[self.device newBufferWithLength:capacity options:MTLResourceStorageModeShared];
        }
        dynamic=_motion[slot];
        if(dynamic){
            Vertex *dst=static_cast<Vertex*>(dynamic.contents);
            auto copy=[&](const Mesh& mesh){
                if(mesh.empty())return;
                memcpy(dst,mesh.data(),mesh.size()*sizeof(Vertex));dst+=mesh.size();
                size_t solid=mesh.size();
                while(solid>=3&&mesh[solid-1].kind>=4)solid-=3;
                glassCount=mesh.size()-solid;
            };
            copy(s.moving);s.aircraftParts(copy);
            otherGlass=s.nearbyGlass.size();
            if(otherGlass)memcpy(dst,s.nearbyGlass.data(),otherGlass*sizeof(Vertex));
            glassStart=total-glassCount-otherGlass;
            // External meshes can be built on the aircraft worker too.
            // Keep them in the landscape pass with distance fog, as before.
            lateCount=s.rig.mode==ViewMode::Pilot?std::min(s.moving.size(),glassStart):glassStart;
        }
    }
    // The cabin and own aircraft are already in exact eye space. The
    // following outdoor glass vertices use the rounded survey origin.
    cam.residual=vec(v.residual,float(glassStart+glassCount));
    _cast.bakeTraffic(s,cmd,_depth,cam,dynamic,s.land.height(cam.eye.x,cam.eye.y),_stationIndices);
    cam.airOrigin=vec(s.airOrigin,0.f);
    size_t handBase=s.rig.mode==ViewMode::Pilot?total-s.nearbyGlass.size()-s.cabin[2].size():s.moving.size();
    const AirframeDraw faces{_handIndices,handBase,s.hands,_bodyOrder[s.hands.exterior.portrait]};
    _airframe.bake(cmd,_depth,cam,dynamic,s.moving.size(),glassStart,
                   s.rig.mode==ViewMode::Pilot && s.cockpit,faces);
    auto h=s.rig.head;
    Vec3 pivot,axis;float sweep;
    scoopSurface(pivot,axis,sweep);
    simd_float4 frame[]={vec(s.cabinRight,h.x),vec(s.cabinForward,h.y),vec(s.cabinUp,h.z),
        vec(s.dvShift,s.rig.mode==ViewMode::Pilot?s.look.canopy:0.f),
        vec(pivot,cosf(sweep*s.scoopPhase)),vec(axis,-sinf(sweep*s.scoopPhase))};
    float reflections=s.rig.mode==ViewMode::Pilot?s.look.reflections:0.f;
    if(glassCount&&reflections>0.f&&!_reflections.bake(cmd,_depth,cam,frame,dynamic,
            s.moving.size()+s.wings.size(),glassStart,_detail,_dials?:_detail,_airframe.map,_hills,faces))
        reflections=0.f;
    auto en=[cmd renderCommandEncoderWithDescriptor:pass];
    if(!en)return;
    [en setVertexBytes:&cam length:sizeof(cam) atIndex:1];
    [en setFragmentBytes:&cam length:sizeof(cam) atIndex:1];
    [en setFragmentTexture:_ground atIndex:0];[en setFragmentTexture:_sky atIndex:1];[en setFragmentTexture:_detail atIndex:2];
    [en setFragmentTexture:(_dials?:_detail) atIndex:3];[en setFragmentTexture:_woodland atIndex:4];
    _country.bind(en);
    _tiles.bind(en);
    _growth->groundLight.bind(en);
    _hills.bind(en);
    _gardens.bind(en);
    _cast.bind(en);
    const uint32_t reliefMode=s.groundRelief?3u:1u;
    const float architecture=s.buildingScale();
    const float facadeInv2=1.f/(architecture*architecture);
    [en setVertexBytes:&facadeInv2 length:sizeof(facadeInv2) atIndex:4];
    const auto& flow=s.ridgeGuide.image;
    [en setFragmentBytes:&flow length:sizeof(flow) atIndex:6];
    [en setFragmentBytes:&reliefMode length:sizeof(reliefMode) atIndex:4];
    [en setFragmentTexture:_masonry atIndex:6];
    [en setFragmentTexture:_cultivation atIndex:10];
    [en setFragmentTexture:(_regional?_regional:_ground) atIndex:11];
    [en setFragmentTexture:(_clubGround?:_ground) atIndex:33];
    // Published windows are immutable. The command buffer holds the previous
    // texture through its last GPU use even after crossing a tile boundary.
    auto bounds=s.quarryBounds;
    if(bounds.z>0&&(!_mineral||s.quarry.revision!=_mineralRevision||
                       bounds.x!=_mineralOrigin.x||bounds.y!=_mineralOrigin.y)){
        const Image& layer=s.quarry;
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                        width:layer.w height:layer.h mipmapped:NO];
        desc.storageMode=MTLStorageModeShared;desc.usage=MTLTextureUsageShaderRead;
        auto area=[self.device newTextureWithDescriptor:desc];
        if(area){
            [area replaceRegion:MTLRegionMake2D(0,0,layer.w,layer.h) mipmapLevel:0
                      withBytes:layer.pixels.data() bytesPerRow:size_t(layer.w)*4];
            _mineral=area;
            _mineralOrigin=bounds;
            _mineralRevision=layer.revision;
        }else bounds.z=0;
    }
    float rockWindow[4]={bounds.x,bounds.y,bounds.z,0};
    [en setFragmentBytes:rockWindow length:sizeof(rockWindow) atIndex:10];
    [en setFragmentTexture:(_mineral?:_detail) atIndex:43];
    [en setFragmentTexture:_crewAtlas atIndex:35];
    [en setFragmentTexture:(_pilotAtlas?:_crewAtlas) atIndex:36];
    [en setFragmentTexture:(_survey?:_detail) atIndex:12];
    [en setFragmentTexture:(_plots?:_detail) atIndex:13];
    [en setFragmentTexture:water atIndex:7];
    [en setFragmentTexture:range atIndex:8];
    [en setFragmentTexture:beam atIndex:9];
    [en setDepthStencilState:_depth];
    [en setFragmentTexture:_airframe.map atIndex:15];
    // No optical volume, projected shadow, rain or fog to sample.
    // Keep the normal pipelines available across weather changes.
    bool clearAir=weather&&wx.cells.empty()&&wx.footprints.empty()&&
                  cam.motion.z>0.f&&cam.motion.z<8.f&&cam.breeze.extinction<=0.f;
    _growth->gpu.clearAir=clearAir;
    if(dynamic&&glassStart>lateCount){
        [en setRenderPipelineState:_pilotProg];
        [en setVertexBuffer:dynamic offset:0 atIndex:0];
        faces.draw(en,lateCount,glassStart);
    }
    // Establish the original terrain depth before depth-writing
    // vegetation. Only defer the colour of fully opaque inland batches
    // under clear skies. Each 4x sample in a gap gets the same surface.
    struct LandSpan { size_t page,base,n; };
    std::vector<LandSpan> deferred;
    id<MTLRenderPipelineState> active=nil;
    const bool haveRegion=_regional.width==10800;
    auto selectMap=[&](int terrain){
        auto next=terrain?_terrainProg:_mapProg;
        if(terrain==Piece::Inland&&_inlandProg)next=clearAir&&_clearInland?_clearInland:_inlandProg;
        if(terrain==Piece::East&&_eastProg&&haveRegion)next=_eastProg;
        if(active!=next){[en setRenderPipelineState:next];active=next;}
    };
    size_t bound=SIZE_MAX;
    for(auto p:s.visible)sceneryPages::each(p.first,p.count,_page,[&](size_t page,size_t base,size_t n){
        const auto& filter=_filters[page];
        auto end=filter.offset(base+n);
        base=filter.offset(base);n=end-base;
        if(!n)return;
#ifdef DOWNS_FRAME_METRICS
        if(measure)measure->coreDrawn+=n;
#endif
        if(_depthOnly&&_clearInland&&clearAir&&p.opaqueTerrain==Piece::Inland){
            deferred.push_back({page,base,n});
            if(active!=_depthOnly){[en setRenderPipelineState:_depthOnly];active=_depthOnly;}
        }else selectMap(p.opaqueTerrain);
        if(bound!=page){[en setVertexBuffer:_world[page] offset:0 atIndex:0];bound=page;}
        [en drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:n indexType:MTLIndexTypeUInt32
                      indexBuffer:_indices[page] indexBufferOffset:base*sizeof(uint32_t)];
    });
    for(int k=0;k<gb::slots;k++){
        const auto& part=s.national.cells[k].layer;
        if(!part.draw)continue;
        auto& gpu=_countryMesh[k];
        if(_countrySerial[k]!=part.serial){
            gpu=packLayer(self.device,part,0,_packed);
            if(!gpu.valid)continue;
            _countrySerial[k]=part.serial;
        }
        selectMap(Piece::Mixed);
        [en setVertexBuffer:gpu.vertices offset:0 atIndex:0];
        if(gpu.indices)
            [en drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:gpu.drawn indexType:MTLIndexTypeUInt32
                          indexBuffer:gpu.indices indexBufferOffset:0];
        else [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:gpu.drawn];
    }
#ifdef XC_CAPTURE
    xcLocalVertices=0;
#endif
    const sceneryPages::Sight sight{v.eye,v.front,v.right,v.up,cam.right.w,cam.up.w,
                                     s.quality.range,architecture};
    for(int k=0;k<reach::slots;k++){
        auto page=s.district.cache[k].get();
        for(int j=0;j<3;j++){
            int at=k*3+j;
            if(!page){_nearby[at]=nil;_localIndices[at]=nil;_serial[at]=0;continue;}
            auto& part=j==0?page->relief:j==1?page->life:page->facade;
            if(_serial[at]!=part.serial){
                _serial[at]=0;_nearby[at]=nil;_localIndices[at]=nil;
                if(!part.mesh.empty()&&part.draw){
                    auto upload=packLayer(self.device,part,j,_packed,page->x,page->y);
                    if(!upload.valid)continue;
                    _layerCounts[at]=upload.drawn;
                    _groups[at]=std::move(upload.groups);
#ifdef DOWNS_FRAME_METRICS
                    if(measure)measure->verticesUploaded+=upload.count;
#endif
                    _nearby[at]=upload.vertices;_localIndices[at]=upload.indices;_serial[at]=part.serial;
                }
            }
            if(_nearby[at]&&part.draw){
                // Reach relief includes a vertical skirt and height morph.
                // Neither changes XY beyond the owning 600 m square.
                selectMap(j==0?Piece::terrainFor(page->x,page->y,page->x+reach::size,page->y+reach::size)
                              :Piece::Mixed);
                [en setVertexBuffer:_nearby[at] offset:0 atIndex:0];
                sight.each(_groups[at],_layerCounts[at],[&](size_t first,size_t count){
#ifdef DOWNS_FRAME_METRICS
                    if(measure)measure->districtDrawn+=count;
#endif
#ifdef XC_CAPTURE
                    xcLocalVertices+=count;
#endif
                    if(_localIndices[at])
                        [en drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:count indexType:MTLIndexTypeUInt32
                                  indexBuffer:_localIndices[at] indexBufferOffset:first*sizeof(uint32_t)];
                    else [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:first vertexCount:count];
                });
            }
        }
    }
    // Only moving scenery (or the complete external view) remains here.
    if(dynamic&&lateCount){
        [en setRenderPipelineState:_landProg];
        [en setVertexBuffer:dynamic offset:0 atIndex:0];
        StationDraw{_stationIndices,s.stationParts}.draw(en,0,lateCount,[&](size_t first,size_t end){
            faces.draw(en,first,end);
        });
    }
    // Reverse depth clears to zero. Only uncovered samples still equal
    // zero, including between leaves. Shade those before blending glass.
    [en setDepthStencilState:_skyDepth];
    [en setRenderPipelineState:clearAir&&_blueProg?_blueProg:_skyProg];
    [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    // TreeLab resolves its own distant subpixel silhouettes with blending.
    // Draw after the sky, using the pilot's existing reverse depth buffer.
    [en setFragmentTexture:_detail atIndex:10];
    [en setFragmentTexture:range atIndex:12];
    _growth->gpu.beginPlants(int(slot));
    _growth->draw(en,[&](){
        if(deferred.empty())return;
        // Restore the bindings changed by the tree pass. The same vertex
        // entry point, buffers and collapse factors reproduce the depths.
        // Equal (the existing sky state) tests each sample without writes.
        [en setVertexBytes:&cam length:sizeof(cam) atIndex:1];
        [en setVertexBytes:&facadeInv2 length:sizeof(facadeInv2) atIndex:4];
        [en setFragmentTexture:_ground atIndex:0];
        [en setFragmentTexture:_sky atIndex:1];
        [en setFragmentTexture:(_dials?:_detail) atIndex:3];
        [en setFragmentTexture:_woodland atIndex:4];
        [en setFragmentTexture:_cultivation atIndex:10];
        [en setFragmentTexture:(_survey?:_detail) atIndex:12];
        [en setFragmentTexture:_airframe.map atIndex:15];
        [en setDepthStencilState:_skyDepth];
        [en setRenderPipelineState:_clearInland];
        size_t last=SIZE_MAX;
        for(auto p:deferred){
            if(last!=p.page){[en setVertexBuffer:_world[p.page] offset:0 atIndex:0];last=p.page;}
            [en drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:p.n indexType:MTLIndexTypeUInt32
                          indexBuffer:_indices[p.page] indexBufferOffset:p.base*sizeof(uint32_t)];
        }
        // Resume with the original premultiplied speck pass.
        [en setFragmentTexture:_growth->run.map.guide.planes atIndex:4];
        [en setFragmentTexture:_detail atIndex:10];
        [en setFragmentTexture:range atIndex:12];
        [en setFragmentTexture:_growth->shrub atIndex:15];
    });
    [en setVertexBytes:&cam length:sizeof(cam) atIndex:1];
    [en setFragmentTexture:_ground atIndex:0];
    [en setFragmentTexture:_sky atIndex:1];
    [en setFragmentTexture:(_dials?:_detail) atIndex:3];
    [en setFragmentTexture:_cultivation atIndex:10];
    [en setFragmentTexture:(_survey?:_detail) atIndex:12];
    if(s.hints.count){
        [en setDepthStencilState:_driftDepth];
        [en setRenderPipelineState:_driftProg];
        [en setVertexBytes:s.hints.p length:s.hints.count*sizeof(plumes::Puff) atIndex:0];
        [en drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:s.hints.count];
    }
    // Opaque framing can eclipse the sun, transparent glass cannot.
    _camera.sunProbe(en,_skyDepth);
    if(glassCount||otherGlass){
        [en setDepthStencilState:_depth];
        [en setRenderPipelineState:_glassProg];
        // The wear map follows the physical bubble through head turns.
        // Keep the glider exterior free of the pilot's interior reflections.
        [en setVertexBytes:frame length:sizeof(frame) atIndex:3];
        [en setFragmentBytes:frame length:sizeof(frame) atIndex:3];
        [en setFragmentBytes:&reflections length:sizeof(reflections) atIndex:4];
        auto wet=s.rig.mode==ViewMode::Pilot?s.canopyWater:std::array<float,4>{};
        [en setFragmentBytes:wet.data() length:sizeof(wet) atIndex:5];
        [en setFragmentTexture:_wear atIndex:0];
        [en setFragmentTexture:_contacts atIndex:2];
        [en setFragmentTexture:_reflections.map atIndex:3];
        [en setFragmentTexture:_airframe.map atIndex:15];
        _hills.bind(en);
        [en setVertexBuffer:dynamic offset:0 atIndex:0];
        // Glazing on the tug and other aircraft sits behind the pilot's
        // canopy, but never takes part in the cockpit shadow or reflection.
        if(otherGlass){
            NSUInteger base=glassStart+glassCount;
            // The launch wheel and water disturbances have soft,
            // overlapping edges. Depth-test against the world but leave
            // its depth intact for the next ripple or canopy.
            size_t at=0;
            auto layer=[&](size_t first,size_t last){
                first=std::clamp(first,at,otherGlass);
                last=std::clamp(last,first,otherGlass);
                if(last<=first)return;
                if(first>at)[en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:base+at vertexCount:first-at];
                [en setDepthStencilState:_driftDepth];
                [en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:base+first vertexCount:last-first];
                [en setDepthStencilState:_depth];
                at=last;
            };
            std::array<std::pair<size_t,size_t>,3> soft{{
                {s.printFirst,s.printEnd},{s.roadFirst,s.roadEnd},{s.waveFirst,s.waveEnd}
            }};
            std::sort(soft.begin(),soft.end());
            for(auto interval:soft)layer(interval.first,interval.second);
            if(otherGlass>at)[en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:base+at vertexCount:otherGlass-at];
        }
        if(glassCount)[en drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:glassStart vertexCount:glassCount];
    }
    [en endEncoding];
    _camera.present(cmd,drawable.texture);
    dispatch_group_t readers=_atlasIndex>=0?_readers[_atlasIndex]:nil;
    if(readers)dispatch_group_enter(readers);
#ifdef DOWNS_FLIGHT_TEST
    const double factor=_counters.msPerTick;
#endif
#if defined(DOWNS_FRAME_METRICS) && !defined(XC_CAPTURE)
    if(measure){
        measure->encodeDraw=flighttest::msSince(renderStart);
        [drawable addPresentedHandler:^(id<MTLDrawable> surface){
            ticket.sample->presented.store(surface.presentedTime);
        }];
    }
#endif
    dispatch_semaphore_t gate=uploadSlot.submit();
    [cmd addCompletedHandler:^(id<MTLCommandBuffer> b){
#ifdef DOWNS_FRAME_METRICS
        if(ticket.sample){
            bool ok=b.status==MTLCommandBufferStatusCompleted;
            if(b.kernelStartTime>0&&b.kernelEndTime>=b.kernelStartTime)
                ticket.sample->kernelMS.store(1000.*(b.kernelEndTime-b.kernelStartTime));
            double cloud=-1;
#ifdef DOWNS_FLIGHT_TEST
            if(ok)cloud=flighttest::CloudCounters::resolve(samples,factor,*ticket.sample,ticket.sample->cloudMode==1);
#endif
            ticket.sample->finishGPU(b.GPUStartTime,b.GPUEndTime,ok,cloud);
        }
#endif
        if(readers)dispatch_group_leave(readers);
        dispatch_semaphore_signal(gate);
        double ms=(b.GPUEndTime-b.GPUStartTime)*1000.;
        if(ms>0&&ms<500)gpuTime.store(.9*gpuTime.load()+.1*ms);
    }];
#ifndef XC_CAPTURE
    if(auto delivery=s.delivery){
        ++delivery->queued;
        [drawable addPresentedHandler:^(id<MTLDrawable> surface){
            const double t=surface.presentedTime;
            dispatch_async(dispatch_get_main_queue(),^{delivery->presented(t);});
        }];
    }
    // The display link sets the 30 Hz rate. On a 60 Hz display this
    // guard rules out a one-refresh flash without pushing small amounts
    // of timestamp jitter over the two-refresh boundary. It also avoids
    // dropping a late frame to catch a stale absolute presentation time.
    if(s.pacePresentation)[cmd presentDrawable:drawable afterMinimumDuration:.022];
    else [cmd presentDrawable:drawable];
#endif
#ifdef DOWNS_FRAME_METRICS
    if(measure)measure->submit=flighttest::now();
#endif
    [cmd commit];
#ifdef XC_CAPTURE
    [cmd waitUntilCompleted];
    xcGpuMS=(cmd.GPUEndTime-cmd.GPUStartTime)*1000.;
    if(cmd.status!=MTLCommandBufferStatusCompleted){NSLog(@"GPU error %@",cmd.error);std::exit(4);}
}
- (void)capture:(Scene&)s size:(CGSize)size {
    _s=&s;self.drawableSize=size;xcResult=nil;
    [self drawRect:NSMakeRect(0,0,size.width,size.height)];
    if(!xcResult)std::exit(8);
#endif
}
@end
@implementation LandscapeView {
    FlightMetal *_metal;
    Image _cpu;
    Scene *_scene;
    BOOL _active;
}
- (instancetype)initWithFrame:(NSRect)area scene:(Scene&)s {
    if((self=[super initWithFrame:area])){
        _scene=&s;
        self.wantsLayer=YES;
        id<MTLDevice> gpu=MTLCreateSystemDefaultDevice();
        if(gpu){
            @try {
                FlightMetal* v=[[FlightMetal alloc]initWithFrame:self.bounds device:gpu];
                if([v setup:s]){
                    _metal=v; _active=YES;
                    _metal.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
                    [self addSubview:v];
                }
            } @catch(NSException*e) {NSLog(@"Using software renderer: %@",e);}
        }
#ifdef SOUTH_DOWNS_PILOT
        if(_active)s.parkSoftware();
        else if(s.soilMips.empty())s.makeMips();
#endif
    }
    return self;
}
- (void)readAhead:(Scene&)s{if(_active)[_metal readAhead:s];}
- (double)gpuMS{return gpuTime.load();}
- (BOOL)refiningTrees{return _active&&[_metal refiningTrees];}
- (BOOL)hasMetal{return _metal!=nil;}
- (BOOL)usingMetal{return _active;}
#ifdef DOWNS_FLIGHT_TEST
- (NSString*)metalDeviceName{return _active?_metal.device.name:nil;}
#endif
- (void)setFlightActive:(BOOL)active{[_metal setFlightActive:active&&_active];}
- (void)toggleRenderer{
    if(!_metal)return;
#ifdef SOUTH_DOWNS_PILOT
    if(_active){
        [_metal setFlightActive:NO];
        if(!_scene->restoreSoftware(NSBundle.mainBundle.resourcePath.fileSystemRepresentation)){
            NSLog(@"Could not restore the software renderer. Staying on Metal.");return;
        }
    }else{
        _scene->parkSoftware();_cpu={};
    }
#endif
    _active=!_active;_metal.hidden=!_active;self.needsDisplay=YES;
}
- (NSView*)hitTest:(NSPoint)p{return nil;}
- (void)presentScene:(Scene&)s weather:(const Weather&)w{
    [self presentScene:s lighting:nullptr];
}
- (void)presentScene:(Scene&)s lighting:(soaring::DayFrame*)lighting{
    if(_active){[_metal show:s lighting:lighting];return;}
    auto r=self.bounds.size;
    if(r.width<1||r.height<1)return;
    double k=std::min(1088./r.width,800./r.height)*s.quality.settings().scale;
    _cpu.w=std::max(2,int(r.width*k));_cpu.h=std::max(2,int(r.height*k));
    renderCPU(s,_cpu);
    self.needsDisplay=YES;
}
- (void)drawRect:(NSRect)rect{
    if(_active||!_cpu.w)return;
    auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto provider=CGDataProviderCreateWithData(NULL,_cpu.pixels.data(),_cpu.pixels.size()*4,NULL);
    auto image=CGImageCreate(_cpu.w,_cpu.h,8,32,_cpu.w*4,cs,kCGBitmapByteOrder32Big|kCGImageAlphaPremultipliedLast,provider,nil,true,kCGRenderingIntentDefault);
    CGContextDrawImage(NSGraphicsContext.currentContext.CGContext,self.bounds,image);
    CGImageRelease(image);CGDataProviderRelease(provider); CGColorSpaceRelease(cs);
}
@end
