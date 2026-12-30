#include "Scene.hpp"
#include "PlumeField.hpp"
#include "FrameMetrics.hpp"
#include "Aircraft.hpp"
#include "Lab.hpp"
#include "Landscape.hpp"
#include "Woodland.hpp"
#include "Ridge.hpp"
#include "FieldEdges.hpp"
#include "FieldLife.hpp"
#include "CrestPaths.hpp"
#include "Landmarks.hpp"
#include "RangeMesh.hpp"
#include "Skyline.hpp"
#include "ReachBuild.hpp"
#include "GroundViews.hpp"
#include "CountyTraffic.hpp"
#include "FieldMap.hpp"
#include "Clubs.hpp"
#include "LaunchView.hpp"
#include "AirTraffic.hpp"
#include "ActivityLayer.hpp"
#include <cstdio>
#include <cstring>
#include <cmath>
namespace {
using P=Vec3;
P operator+(P a,P b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
P operator-(P a,P b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
P operator*(P a,float s){return {a.x*s,a.y*s,a.z*s};}
float dot(P a,P b){return a.x*b.x+a.y*b.y+a.z*b.z;}
P unit(P a){return a*(1/std::sqrt(.000001f+dot(a,a)));}
struct Seed {
 unsigned v=86433;
 float operator()(){v=v*1664525u+1013904223u;return (v>>8)/16777216.f;}
};
float sat(float a){return std::clamp(a,0.f,1.f);}
const P sun={.7874f,-.4843f,.3817f};

// Supplement the sparse 300 m pilot patches only after their original
// triangle ranges have been indexed. These roots never enter the mesh,
// ground material, crop survey, or the flight model's obstacle grid.
void recoverCanopy(Scene& s,const Image& can,const std::vector<uint8_t>& blocked){
    auto& home=s.woody;
    std::vector<pilotveg::Sites> tiles(ridge::cols*ridge::rows);
    auto tile=[&](float x,float y)->pilotveg::Sites&{return tiles[ridge::cellOf({x,y})];};
    auto soft=[&](float x,float y){
        int u=int(.5f*x),v=s.ground.h-1-int(.5f*y);
        int cover=s.surfaces[v*s.ground.w+u];
        return cover==0||cover==2||cover==5;
    };
    size_t count=0,edges=0;
    {
        pilotveg::returns::Spacing room(0,0,24000,9000,home.sites);
        for(auto p:home.edges){
            // FieldLife has already checked the exact clearance of any
            // roadside stem. Water and building exclusions still win.
            auto mask=blocked[fieldlife::index(p.x,p.y)];
            if((mask&&mask!=ridge::roadMargin)||!soft(p.x,p.y)||room.occupied(p.x,p.y))continue;
            p.first=UINT32_MAX;
            tile(p.x,p.y).push_back(p);
            room.occupy(p.x,p.y,p.h);
            ++edges;
        }
        pilotveg::Sites().swap(home.edges);
        // Rank across the entire home raster to avoid tile-edge seams.
        // Store only the pixel index until a sample has room for a stem.
        std::array<std::vector<int>,256> levels;
        for(int j=0;j<can.h;j++)for(int i=0;i<can.w;i++){
            int n=j*can.w+i,top=can.pixels[n]&255;
            if(top<20||blocked[n]||grove::Survey::contains(5*i,5*(can.h-1-j)))continue;
            // A lone low return is often a crop, a fence or an outlier.
            if(top<40){
                int support=0;
                for(int y=std::max(0,j-1);y<=std::min(can.h-1,j+1);y++)
                    for(int x=std::max(0,i-1);x<=std::min(can.w-1,i+1);x++){
                        int k=y*can.w+x;
                        if(k!=n&&!blocked[k]&&(can.pixels[k]&255)>=18)++support;
                    }
                if(support<(top<28?2:1))continue;
            }
            levels[top].push_back(n);
        }
        for(int top=255;top>=20;top--)for(int n:levels[top]){
            int col=n%can.w,row=can.h-1-n/can.w;
            auto key=grove::hashAt(col,row)^0x6584ab27u;
            float x=col*5+.55f+3.9f*ridge::grain(key+1);
            float y=row*5+.55f+3.9f*ridge::grain(key+2);
            float h=std::min(27.f,.125f*top)*(.95f+.09f*ridge::grain(key+3));
            grove::Site p{x,y,h,key};
            if(!room.clear(p)||!soft(x,y))continue;
            room.plant(tile(x,y),p,float(s.land.meshHeight(x,y)));
            ++count;
        }
    }
    home.sites.reserve(home.sites.size()+edges+count);
    for(int i=0;i<int(tiles.size());i++){
        auto& sites=tiles[i];
        if(sites.empty())continue;
        float x=(i%ridge::cols)*300+150,y=(i/ridge::cols)*300+150;
        P centre{x,y,float(s.land.meshHeight(x,y))};
        float radius=0;
        for(auto& p:sites){
            P d=centre-P{p.x,p.y,p.z};
            radius=std::max(radius,std::sqrt(dot(d,d))+1.6f*std::max(p.h,p.width));
        }
        uint32_t begin=uint32_t(home.sites.size());
        home.sites.insert(home.sites.end(),sites.begin(),sites.end());
        home.stands.push_back({centre,radius,935.f,begin,uint32_t(home.sites.size()),5});
    }
    pilotveg::Capture::exposure(home.sites);
    fprintf(stderr,"TreeLab home additions: %zu canopy returns, %zu hedge and thorn sites (%zu total)\n",count,edges,home.sites.size());
}
}
bool Scene::load(std::string root,bool makeSoftwareMips){
    crewAtlasPath=root+"/CrewAtlas.png";
    faceTexture=false;
    facePath=root+"/FlightHead.png";
    pilotFace.load(root);
    parked=false;stationParts={};
    sceneryJob.reset();
    Image can;
    if(!land.load(root+"/Downs.bin")||land.crestCm.empty()||!sky.load(root+"/Sky.jpg")||!ground.load(root+"/Meadows.jpg")||!detail.load(root+"/Detail.png")||!can.load(root+"/Canopy.png"))return false;
    if(!masonry.load(root+"/Masonry.png")||masonry.w!=2048||masonry.h!=2048)return false;
    if(!woodland.load(root+"/Woodland.png")||can.w!=4800||can.h!=1800||
       ground.w!=12000||ground.h!=4500||woodland.w!=2048||woodland.h!=2048)return false;
    std::vector<uint8_t> blocked(can.w*can.h,0);
    crest::Paths paths;
    if(!ridge::exclude(root,blocked)||!paths.load(root))return false;
    // Block generic returns over the two hangar rows and the strip at Parham.
    for(int i=961;i<1150;i++)for(int j=1300;j<1480;j++)
        if(airdrome::keepClear(i*5+2.5,j*5+2.5))blocked[(1799-j)*4800+i]=1;
    downs::Survey detailSites;
    if(!detailSites.load(root,blocked))return false;
    landscape::Shadows shadows(ground);
    if(land.region){
        auto db=std::make_shared<reach::Region>();
#ifndef OPEN_SKY_GENERATE_DONORS
        if(auto domain=land.region->country)
            db->landmarks=std::shared_ptr<const xc::places::Atlas>(domain,&domain->places);
#endif
        if(!db->load(root)||!photos.load(root,land.region->country)||!regional.load(root+"/Summer.jpg")||regional.w!=10800||regional.h!=4000)return false;
        Image arm;
        if(land.region->limb.empty()||!arm.load(root+"/Lasham.jpg")||arm.w!=2880||arm.h!=2040)return false;
        regional.h=4720;
        // Avoid vector geometric growth keeping double the large atlas resident.
        std::vector<uint32_t> atlas(regional.w*regional.h);
        std::copy(regional.pixels.begin(),regional.pixels.end(),atlas.begin());
        regional.pixels.swap(atlas);
        std::vector<uint32_t>().swap(atlas);
        for(int k=0;k<3;k++)for(int j=-20;j<700;j++){
            int row=std::clamp(k*680+j,0,2039);
            auto src=arm.pixels.data()+row*2880;
            auto dst=regional.pixels.data()+(4020+j)*10800+20+2920*k;
            std::fill(dst-20,dst,src[0]);std::copy(src,src+2880,dst);
            std::fill(dst+2880,dst+2900,src[2879]);
        }
        if(land.region->skyline.empty()||!skyline::install(regional,root))return false;
        if(!clubGround.load(root+"/ClubGround.png")||clubGround.w!=2304||clubGround.h!=4096)return false;
        district.data=std::move(db);
        network=std::make_shared<county::Network>();
        if(!network->load(root))return false;
        // Prepare all road silhouettes off the first visible frame.
        (void)groundfleet::road::stock();
        (void)groundfleet::riders::models();
        population=std::make_shared<activity::District>();
        if(!population->load(root)||!loadPastures(root))return false;
        localAir=std::make_shared<neighbours::Traffic>();
        if(!localAir->load(root,land))return false;
    }
    world.clear();world.reserve(land.region?size_t(33100000)+xc::tiles.size()*80000:28000000);patches.clear();
    pilotveg::Capture vegetation(woody.sites,world);
    Mesh far;far.reserve(1900000);
    cover.reset(land);
    auto canopy=[&](float x,float y) {
        if(blocked[std::clamp(can.h-1-int(y*.2f),0,can.h-1)*can.w+std::clamp(int(x*.2f),0,can.w-1)])return 0.f;
        float base=(can.pixels[std::clamp(can.h-1-int(y*.2f),0,can.h-1)*can.w+std::clamp(int(x*.2f),0,can.w-1)]&255)*.125f;
        return float(land.cover(x,y,base));
    };
    auto H=[&](float x,float y) {
        float ox=std::abs(x-std::clamp(x,0.f,24000.f)),oy=std::abs(y-std::clamp(y,0.f,9000.f));
        if(land.region||ox+oy==0)return float(land.height(x,y));
        float fade=sat((ox+oy)*.00055f);
        float remote=32.f+19*std::cos(x*.00135f+y*.0019f)+13*std::sin(y*.0023f-x*.00069f)+6*std::cos(y*.005f);
        return (1-fade)*float(land.height(x,y))+fade*remote;
    };
    // The 2.5 m core and 5 m collar divide every 300 m block exactly.
    // A reusable heap allocation keeps preview and render threads light.
    std::vector<std::array<Vertex,121>> grid(121);
    auto sites=grove::scan(canopy);
    Seed rng;
    for(int y=-18900;y<27900;y+=300)for(int x=-18900;x<42900;x+=300){
        const float step=float(land.meshStep(x,y));
        const int d=std::max(10,int(step)); // vegetation density class
        if(d==300 && (land.region||x%900!=0||y%900!=0))continue;
        int span=d==300?900:300;
        int first=int(world.size()),coarseStart=int(far.size());
        auto vertex=[&](float ax,float ay){
            const bool edge=ax==x||ax==x+span||ay==y||ay==y+span;
            float z=edge&&d<300?float(land.meshVertex(ax,ay)):H(ax,ay);
            // Tie every edge point to the exact same linear segments.
            const float pitch=land.region?60.f:300.f;
            if(d<300&&(ax==0||ax==24000)){
                float a=std::floor(ay/pitch)*pitch,t=(ay-a)/pitch;
                z=(1-t)*H(ax,a)+t*H(ax,a+pitch);
            }
            if(d<300&&(ay==0||ay==9000)){
                float a=std::floor(ax/pitch)*pitch,t=(ax-a)/pitch;
                z=(1-t)*H(a,ay)+t*H(a+pitch,ay);
            }
            // Preserve the rounded turf and northern valleys in oblique light.
            // Fade the kernel back to the regional spacing inside the skirt.
            float e=d==10?12.f-10.f*float(land.crestWeight(ax,ay)):float(d);
            P normal=unit({H(ax-e,ay)-H(ax+e,ay),H(ax,ay-e)-H(ax,ay+e),2*e});
            float shade=dot(sun,normal)-sun.z;
            float cloud=std::sin(ax*.00236f+ay*.0011f)+.53f*std::sin(ay*.0043f-ax*.0018f)+.32f*std::sin(ay*.006f+ax*.005f);
            float lit=1.085f+.65f*shade-.215f*sat((cloud-.4f)*1.6f);
            if(d<100) {float occl=canopy(ax,ay);lit*=1-.09f*sat((occl-2.f)/11);}
            return Vertex{{float(ax),float(ay),z},normal,{lit*1.055f,lit,lit*.917f+.045f},0};
        };
        int end=int(span/step);
        for(int i=0;i<=end;i++)for(int j=0;j<=end;j++)grid[i][j]=vertex(x+i*step,y+j*step);
        auto finishAt=[&](float ox,float oy,float width,float limit,float reach){
            if(first==int(world.size()))return;
            float cx=ox+width*.5f,cy=oy+width*.5f;
            patches.push_back({{cx,cy,H(cx,cy)},width*.84f,limit,{first,int(world.size())-first},{coarseStart,int(far.size())-coarseStart},reach});
            coarseStart=int(far.size());
            first=int(world.size());
        };
        auto finish=[&](float limit,float reach){finishAt(x,y,span,limit,reach);};
        // Finer terrain needs finer culling: 150 m blocks in the 1 m survey
        // limit wasted triangles behind the cockpit and beyond the shoulders.
        int size=step<10?end/2:end;
        for(int X=0;X<end;X+=size)for(int Y=0;Y<end;Y+=size){
            int right=X+size,top=Y+size;
            for(int i=X;i<right;i++)for(int j=Y;j<top;j++){
                auto &a=grid[i][j],&b=grid[i+1][j],&c=grid[i][j+1],&q=grid[i+1][j+1];
                world.insert(world.end(),{a,b,c,c,b,q});
            }
            // Retain every perimeter sample, including between blocks at
            // different detail settings. Link it to the low-resolution interior.
            auto targets=step<10?std::make_shared<crest::Targets>(size):nullptr;
            auto reduce=[&](bool protect){
                int stride=step<10?int(crest::Paths::span/step):d==10?3:5;
                for(int i=X;i<right;i+=stride)for(int j=Y;j<top;j+=stride){
                    int u=i+stride,v=j+stride;
                    auto keep=[&](int I,int J){return protect&&paths.keep(int(x+I*step),int(y+J*step));};
                    if(keep(i,j)){
                        for(int l=i;l<u;l++)for(int m=j;m<v;m++){
                            auto &a=grid[l][m],&b=grid[l+1][m],&c=grid[l][m+1],&q=grid[l+1][m+1];
                            far.insert(far.end(),{a,b,c,c,b,q});
                        }
                        continue;
                    }
                    bool south=j==Y||keep(i,j-stride),east=u==right||keep(u,j);
                    bool north=v==top||keep(i,v),west=i==X||keep(i-stride,j);
                    if(targets){
                        unsigned edges=unsigned(south)+2u*east+4u*north+8u*west;
                        crest::build(grid,i,j,stride,edges,X,Y,*targets,far);
                        continue;
                    }
                    auto &a=grid[i][j],&b=grid[u][j],&c=grid[i][v],&q=grid[u][v];
                    if(!south&&!east&&!north&&!west){
                        far.insert(far.end(),{a,b,c,c,b,q});continue;
                    }
                    auto &mid=grid[i+stride/2][j+stride/2];
                    auto tri=[&](Vertex &p,Vertex &r){far.insert(far.end(),{mid,p,r});};
                    if(!south)tri(a,b);else for(int t=i;t<u;t++)tri(grid[t][j],grid[t+1][j]);
                    if(!east)tri(b,q);else for(int t=j;t<v;t++)tri(grid[u][t],grid[u][t+1]);
                    if(!north)tri(q,c);else for(int t=i;t<u;t++)tri(grid[t+1][v],grid[t][v]);
                    if(!west)tri(c,a);else for(int t=j;t<v;t++)tri(grid[i][t+1],grid[i][t]);
                }
            };
            if(d<300)reduce(step<10);
            finishAt(x+X*step,y+Y*step,size*step,16500,step<10?380.f:d==10?1240.f:3100.f);
            // Keep the protected strip in the coarse topology too. There is
            // no second, abrupt swap when the last path marking fades.
            patches.back().crestTargets=std::move(targets);
        }
        if(d==300)continue;
        bool core=d==10,middle=d==30 || (y>=1500 && y<6300);
        bool survey=grove::Survey::contains(x,y);
        // Full parallax only where it can be seen. Outside the crest,
        // a single set of projections serves all ranges without duplicating
        // the same trunks and branches in a second static vertex buffer.
        auto plant=[&](grove::Site t,float width,bool detailed){
            float z=float(land.meshHeight(t.x,t.y));
            float sink=std::min(t.h*.113f,core?.43f:.85f);
            float light=survey?grove::exposure(land,canopy,t,z):1.f;
            float group=.53f*std::sin(.021f*t.x+.014f*t.y)+.47f*std::cos(.049f*t.x-.024f*t.y);
            if(t.h>2.f)cover.addTree(land,t.x,t.y,t.h);
            float sx=0,sy=0;
            if(survey&&!detailed){
                float r=std::max(1.f,t.h*.5f);
                sx=float((land.meshHeight(t.x+r,t.y)-land.meshHeight(t.x-r,t.y))/(2*r));
                sy=float((land.meshHeight(t.x,t.y+r)-land.meshHeight(t.x,t.y-r))/(2*r));
            }
            grove::plant(world,far,t.key,{t.x,t.y,z-sink},t.h+sink,width,detailed,light,group,sx,sy);
            shadows.plant(t.x,t.y,t.h,width,land,t.key);
        };
        if(survey){
            const auto& crowns=sites.tile(x,y);
            for(auto t:crowns)if(t.h>=5.4f)plant(t,1.135f,true);
            finish(3320,560);
            for(auto t:crowns)if(t.h<5.4f){
                float width=1.13f+.34f*float(t.key&255u)/255.f;
                plant(t,width,false);
            }
            finish(935,0);
        }else{
            int bins=core?35:(middle?18:11);
            float step=span/float(bins);
            for(int i=0;i<bins;i++)for(int j=0;j<bins;j++){
                float tx=x+step*(i+.07f+rng()*.86f),ty=y+step*(j+.07f+rng()*.86f);
                float h=canopy(tx,ty);
                if(h<(core?1.85f:(middle?3.25f:5.f)))continue;
                h=std::min(27.f,h)*(.97f+.11f*rng());
                float width=core?1.17f:(middle?1.44f:1.62f);
                plant({tx,ty,h,rng.v},width,core);
            }
            finish(3320,560);
        }
    }
    for(auto& p:patches){
        if(p.coarse.count)p.coarse.first+=int(world.size());
        if(p.distant.count)p.distant.first+=int(world.size());
    }
    world.insert(world.end(),far.begin(),far.end());
    Mesh().swap(far);
    if(!cultivation.load(root+"/Cultivation.png")||cultivation.w!=4800||cultivation.h!=1800)return false;
    if(!fieldlife::prepare(*this,root,can,blocked,shadows))return false;
    if(!ridge::add(*this,root,can,shadows,blocked))return false;
    // Tyres and contact shadows on the existing moving routes use the
    // very same swept deck triangles as the bridge renderer.
    if(district.data){
        for(int y=0;y<9000;y+=600)for(int x=0;x<24000;x+=600){
            auto& e=district.data->table[(y-reach::south)/600*reach::columns+(x-reach::west)/600];
            reach::Page tile;tile.core=true;Mesh scratch;
            for(auto& span:e.spans)if(span.kind==0)
                reach::crossing::build(span,scratch,land,tile,false,&traffic.grade);
            else if(span.kind==2)reach::crossing::build(span,scratch,land,tile,false,&traffic.railDeck);
        }
    }
    ridge::fieldEdges(*this,root);
    auto contact=std::make_shared<strike::Survey>();
    {
        // This independent OS layer is only needed while building the scene.
        // Keep the physical terrain, colour photograph and OSM routes intact.
        Image os;
        if(os.load(root+"/OpenCover.png")&&os.w==4800&&os.h==1800){
            for(size_t i=0;i<os.pixels.size();++i){
                uint32_t mask=os.pixels[i];
                auto& growth=cultivation.pixels[i];
                // Water excludes all growth. Keep grass in clearings and
                // public grounds, but omit inferred agriculture there.
                if((mask&0xff00u)||((mask&0xff00ffu)&&((growth>>8)&255)>100))
                    growth&=0xff00ffffu;
            }
        }else os.pixels.clear();
        downs::margins(*this,detailSites,os,can,blocked,shadows,root);
        contact->fields(*this,os);
        life.survey(root,cultivation.pixels,can.pixels,os.pixels,&land);
        // Preserve the water exclusions for the later visual-only pass
        // without retaining a second copy of the OpenCover image.
        for(size_t i=0;i<os.pixels.size();i++)if(os.pixels[i]&0xff00u)blocked[i]=1;
        fprintf(stderr,"Fieldwork tracks after terrain and mask checks: %zu\n",life.tractors());
        fprintf(stderr,"Grazing positions after crop, canopy and map checks: %zu\n",life.cattle());
    }
    downs::landmarks(*this,detailSites);
    if(district.data&&!airdrome::install(*this,root,*contact))return false;
    if(land.region){
        relief::append(*this,[&](float x,float y){
            constexpr float d=40.f;
            P normal=unit({H(x-d,y)-H(x+d,y),H(x,y-d)-H(x,y+d),2*d});
            float shade=dot(sun,normal)-sun.z;
            float cloud=std::sin(x*.00236f+y*.0011f)+.53f*std::sin(y*.0043f-x*.0018f)+.32f*std::sin(y*.006f+x*.005f);
            float lit=1.085f+.65f*shade-.215f*sat((cloud-.4f)*1.6f);
            return Vertex{{x,y,H(x,y)},normal,{lit*1.055f,lit,lit*.917f+.045f},0};
        });
    }
    // Measure the terrain and vegetation resolutions once. Thin slivers of ground and small groups
    // of houses occupied only a fraction of their old 300 m bounding cells.
    if(district.data)district.foundations.resize(reach::rows*reach::columns);
    for(auto& p:patches){
        const float d=p.farLimit;
        p.groundPatch=d==16500.f&&world[p.range.first].kind==0;
        if(p.groundPatch&&district.data&&
           reach::contains(p.centre.x,p.centre.y)){
            int id=(int(p.centre.y-reach::south)/600)*reach::columns+int(p.centre.x-reach::west)/600;
            district.foundations[id].push_back({p.range.first,p.range.count});
        }
        // The last vertex leaves before its patch is eligible for removal.
        // Terrain, long wires and horizon silhouettes keep their own range.
        if(d<4000.f&&d>=54.f){
            int band=d>=3320?3:d>=2420?4:d>=930?5:d>=620?6:d>=470?7:d>=390?8:
                     d>=300?9:d>=240?10:d>=180?11:d>=125?12:d>=85?13:14;
            p.range.band=p.coarse.band=p.distant.band=band;
        }
        Vec3 lo=world[p.range.first].p,hi=lo;
        for(auto* piece:{&p.range,&p.coarse,&p.distant}){
            // Never send a fading band or mixed batch to the opaque pipeline.
            piece->opaqueTerrain=piece->count>0&&!piece->band;
            for(int i=piece->first;i<piece->first+piece->count;i++){
                if(world[i].kind!=0.f)piece->opaqueTerrain=0;
                auto point=world[i].p;
                lo={std::min(lo.x,point.x),std::min(lo.y,point.y),std::min(lo.z,point.z)};
                hi={std::max(hi.x,point.x),std::max(hi.y,point.y),std::max(hi.z,point.z)};
            }
        }
        if(p.groundPatch){
            const int terrain=Piece::terrainFor(lo.x,lo.y,hi.x,hi.y);
            for(auto* piece:{&p.range,&p.coarse,&p.distant})
                if(piece->opaqueTerrain)piece->opaqueTerrain=terrain;
        }
        p.midpoint=(hi+lo)*.5f;
        p.extents=(hi-lo)*.5f+P{.03f,.03f,.03f};
        p.trees=crown(world[p.range.first].kind);
        if(p.trees)p.extents=p.extents+P{3.5f,3.5f,0.f};
    }
    woody.index(patches);
    recoverCanopy(*this,can,blocked);
    if(!strike::install(*this,root,contact))return false;
    // Match the actual visibility distances of draped track overlays,
    // including long segments which extend into the next terrain block.
    std::vector<const Patch*> overlays;
    for(const auto& p:patches)if(p.farLimit<=1000&&!p.coarse.count)overlays.push_back(&p);
    for(auto& p:patches)if(p.distant.count){
        for(auto ptr:overlays){
            const auto& q=*ptr;
            if(q.farLimit>1000 || q.coarse.count)continue;
            float kind=world[q.range.first].kind;
            if(kind!=0.f&&kind!=1.75f)continue;
            auto separation=p.midpoint-q.midpoint;
            if(std::abs(separation.x)>p.extents.x+q.extents.x||
               std::abs(separation.y)>p.extents.y+q.extents.y)continue;
            auto offset=p.centre-q.centre;
            p.drapedTo=std::max(p.drapedTo,q.farLimit+q.radius+std::sqrt(dot(offset,offset)));
        }
    }
    const bool fineGround=chalk::prepare(chalkMap,root);
    if(!fineGround)fprintf(stderr,"Local ground detail unavailable. Using regional map.\n");
    // Save the exposed soil fraction within BNG 510000–515000,
    // 110000–115000 before the original caster heights reclaim alpha.
    tileWeight.resize(2500*2500);
    for(int row=0;row<2500;row++){
        auto ptr=ground.pixels.data()+(row+1000)*ground.w+4000;
        for(int x=0;x<2500;x++)tileWeight[row*2500+x]=uint8_t(ptr[x]>>24);
    }
    shadows.apply(ground,fineGround);
    if(makeSoftwareMips)makeMips();
    fprintf(stderr,"Scene: %zu triangles / %zu patches\n",world.size()/3,patches.size());
    return true;
}
void Scene::makeMips(){
    if(clubs&&clubs->people.ready&&!clubs->softwareCrew){
        auto atlas=std::make_shared<Image>();
        if(atlas->load(crewAtlasPath)&&atlas->w==3072&&atlas->h==1024*clubs->people.rows)
            clubs->softwareCrew=std::move(atlas);
    }
    if(!regional.pixels.empty())landscape::pyramid(regional,regionalMips,5);
    landscape::pyramid(chalkMap,chalkMips,6);
    landscape::pyramid(ground,soilMips,5);
    landscape::pyramid(woodland,treeMips,6);
    landscape::pyramid(detail,detailMips,5);
    landscape::pyramid(masonry,houseMips,6);
}
std::shared_ptr<reach::Page> reach::Window::decode(const Region& region,int id){
    auto p=std::make_shared<Page>();
    return p->load(region,id)?p:nullptr;
}

// Called only by the Metal owner before selecting the next frame. Prioritise
// the centres of the strips. These pages have to be ready together when a
// 600 m boundary crosses the camera, independent of where the pilot looks.
int reach::Window::nextIncoming(Vec3 eye,int& at){
    // A crossing is resolved over several frames. For the first
    // fraction of a metre even the centre of the new strip can still
    // be deferred. Do not evict it as soon as lastX or lastY changes.
    if(!data||lastX==-999||pending)return -1;
    int next=-1;
    float x=eye.x-(west+lastX*size),y=eye.y-(south+lastY*size);
    int sx=x<85?-1:x>size-85?1:0,sy=y<85?-1:y>size-85?1:0;
    for(int n=0;n<strip;n++)for(int axis=0;axis<2;axis++){
        const int d=(n%2==0?-1:1)*((n+1)/2);
        const int i=lastX+(axis?d:sx*(ring/2+1));
        const int j=lastY+(axis?sy*(ring/2+1):d);
        const int k=axis*strip+n;
        int id=(axis?sy:sx)&&valid(i,j)?j*columns+i:-1;
        if(incoming[k]&&incoming[k]->id!=id)incoming[k].reset();
        if(next<0&&id>=0&&!incoming[k]){next=id;at=k;}
    }
    return next;
}

std::vector<uint16_t> Scene::stationIndices(){
    stationParts={};
    return clubs?clubs->stationIndices(stationParts):std::vector<uint16_t>{};
}
void Scene::parkSoftware(){
    if(parked)return;
    // Only the foundation pieces are used by the live regional grid.
    // All visible patch indices continue to address the original GPU pages.
    size_t n=0;
    for(const auto& cell:district.foundations)for(auto piece:cell)n+=piece.count;
    Mesh keep;
    // Preserve the exact vertex bytes, including colour, normal and
    // triangle order. A hash collision only stores another copy. Keep
    // the working set bounded even when the source area is very large.
    keep.reserve(n/5);
    auto& corners=district.foundationIndices;
    corners.clear();corners.reserve(n);
    uint32_t recent[8192]={};
    for(auto& cell:district.foundations)for(auto& piece:cell){
        auto start=world.data()+piece.first;
        piece.first=int(corners.size());
        for(int i=0;i<piece.count;++i){
            const auto& v=start[i];
            uint32_t x,y,z;
            std::memcpy(&x,&v.p.x,4);
            std::memcpy(&y,&v.p.y,4);
            std::memcpy(&z,&v.p.z,4);
            auto& k=recent[(x*73856093u ^ y*19349663u ^ z*83492791u)>>19];
            if(!k||std::memcmp(&keep[k-1],&v,sizeof(Vertex))){
                keep.push_back(v);
                k=uint32_t(keep.size());
            }
            corners.push_back(k-1);
        }
    }
    world.swap(keep);
    // Ground, cultivation and regional pixels are still used for close
    // grass colours, field type and shelter. Keep their exact samples.
    if(clubs)clubs->softwareCrew.reset();
    detail={};masonry={};woodland={};sky={};chalkMap={};
    soilMips.clear();regionalMips.clear();treeMips.clear();
    detailMips.clear();chalkMips.clear();houseMips.clear();
    std::vector<uint8_t>().swap(tileWeight);
    std::vector<uint8_t>().swap(surfaces);
    parked=true;
}
bool Scene::restoreSoftware(const std::string& root){
    if(!parked)return true;
    auto loaded=std::make_unique<Scene>();
    if(!loaded->load(root)||loaded->patches.size()!=patches.size())return false;
    for(size_t i=0;i<patches.size();i++){
        auto same=[](Piece a,Piece b){return a.first==b.first&&a.count==b.count;};
        const auto& a=patches[i];const auto& b=loaded->patches[i];
        if(!same(a.range,b.range)||!same(a.coarse,b.coarse)||!same(a.distant,b.distant))return false;
    }
    world.swap(loaded->world);
    district.foundations.swap(loaded->district.foundations);
    district.foundationIndices.swap(loaded->district.foundationIndices);
    if(clubs&&loaded->clubs)clubs->softwareCrew=std::move(loaded->clubs->softwareCrew);
    detail=std::move(loaded->detail);masonry=std::move(loaded->masonry);
    woodland=std::move(loaded->woodland);sky=std::move(loaded->sky);chalkMap=std::move(loaded->chalkMap);
    soilMips.swap(loaded->soilMips);regionalMips.swap(loaded->regionalMips);
    treeMips.swap(loaded->treeMips);detailMips.swap(loaded->detailMips);
    chalkMips.swap(loaded->chalkMips);houseMips.swap(loaded->houseMips);
    parked=false;
    return true;
}
Axis Scene::orient(Flight& pose,const Weather&w,double look,double dt,double elevation,Controls controls){
    const auto x=pose.x,y=pose.y,z=pose.z,time=pose.time;
    if(pose.time==0){
        // Preview the actual release attitude, trim and strip loads without
        // consuming a physics tick or creating a replay sample.
        pose.step(1./120.,controls,land,w);
        pose.x=x;pose.y=y;pose.z=z;
    }else if(pose.forward.length()<.5)pose.setAxes();
    atmosphere=w;airTime=time;hideWater=false;clearHaze=false;
    cam.sun=soaring::sunlight(w.ordinal,w.solarTime(time));
    shadow.set(pose,cam.sun);
    if(cam.sun.z>.015f)shadow.shapeOf(pose);else shadow.shell.clear();
    cloudX=-std::sin(w.from)*w.speed*time;
    cloudY=-std::cos(w.from)*w.speed*time;
    if(rig.roadside()&&history&&history->review)groundviews::compose(*this,*history);
    Axis eye=rig.update(cam,pose,land,look,elevation,dt,&cover,&cam.residual);
    auto vec=[](Axis v){return Vec3{float(v.x),float(v.y),float(v.z)};};
    cabinRight=vec(pose.right);cabinForward=vec(pose.forward);cabinUp=vec(pose.up);
    dvShift=pose.isGrob()?Vec3{}:vec(shell18::panelDisplacement(pose.vent));
    scoopPhase=pose.pilot.scoop;
    canopyWater={float(pose.rain),float(pose.wetness),float(pose.waterTravel),float(pose.tas)};
    if(rig.followShadow&&rig.mode==ViewMode::Pilot&&!cockpit){
        // A clear sight line from the moving pilot, pointed opposite the
        // sun. Keep the horizon level while the glider banks underneath.
        Axis a{-cam.sun.x,-cam.sun.y,-cam.sun.z};
        Axis right=a.cross({0,0,1}).unit();
        if(right.length()>.5){
            Axis up=right.cross(a).unit();
            Axis front=(a+up*.062).unit();
            cam.front=vec(front);cam.right=vec(right);cam.up=vec(right.cross(front).unit());
        }
    }
    breeze=elements::wind(w,time+w.epoch,cam.eye);
    if(rig.mode==ViewMode::Pilot&&cockpit){
        breeze.mist=float(pose.condensation);
        breeze.clearPort=float(pose.portDry);breeze.clearNose=float(pose.noseDry);
    }
    trafficSky=elements::airTraffic(time,cam.eye,w);
    plumes::collect(*this,rig.aspect);
    if(population)population->birds.sampleLift(*this,time,false);
    return eye;
}
// Keep all wind sampling on the simulation thread. Worker threads must
// not spin up their own full-map convection cache to animate a windsock.
void Scene::localFlights(const Flight& f,const Flight* visual){
    airdrome::wind(*this,f.time);
    launchview::draw(*this,visual?*visual:f);
    neighbours::drawings::draw(*this,f);
    if(population)population->sky.report(*this,f);
}
void Scene::surroundings(const Flight& f){
    gather(rig.aspect);
    actorBegin=std::min(moving.size(),life.groundStart);
    roadFirst=nearbyGlass.size();
    traffic.draw(moving,land,cam.eye,cam.front,f.time,&district,detailedTraffic,&nearbyGlass,this);
    if(network)network->draw(moving,land,district,traffic,cam.eye,cam.front,f.time+atmosphere.epoch,cam.sun,this,detailedTraffic);
    roadEnd=nearbyGlass.size();
    if(population)population->draw(*this,f.time);
    airdrome::line::draw(*this);
    actorEnd=moving.size();
    if(population){population->sky.draw(*this,f.time);population->birds.draw(*this,f.time);}
    fieldlife::draw(*this,float(cam.tanH/std::max(.5,rig.aspect)));
}
void Scene::prepare(const Flight& f,const Weather&w,double look,double dt,double elevation,Controls controls){
    Flight pose=f;
    Axis eye=orient(pose,w,look,dt,elevation,controls);
    clearMotion();localFlights(f);life.update(moving,land,w,f,dt,this);
    surroundings(f);
    bool pilot=rig.mode==ViewMode::Pilot;
    if(!pilot && diagnostics)drawLoads(moving,pose,eye,diagnostics,history);
    if(!pilot || cockpit)drawAircraft(moving,pose,eye,pilot,diagnostics,cam.sun);
    if(pilot && cockpit){
        drawCockpit(moving,pose,controls,rig.head,rig.cutaway,cam.sun);
        if(pose.motor.rpm>0.)cockpitRotor(moving,pose,eye,cam.sun);
    }
}
void Scene::observe(const ViewCam& v,double aspect,const Weather& w,double seconds,bool clearClouds,bool clearAir){
    watchFlight(v,aspect,w,seconds,clearClouds,clearAir,nullptr);
}
void Scene::watchFlight(const ViewCam& v,double aspect,const Weather& w,double seconds,bool clearClouds,bool clearAir,const Flight* aircraft){
    // An independent camera. Never step a Flight or touch the recorder.
    ridgeGuide.image.enabled=0;
    atmosphere=w;airTime=seconds;hideWater=clearClouds;clearHaze=clearAir;
    canopyWater={};
    // Ground and tracking cameras share the live clock, including a
    // selected fixed sun. Weather and ground actors continue moving.
    cam=v;cam.sun=soaring::sunlight(w.ordinal,w.solarTime(seconds));
    cam.time=float(seconds);shadow.centre.z=-10000;
    // Keep the pilot and camera separate. People on the ground can see
    // the aircraft even when the replay is filmed from a fixed tripod.
    if(aircraft)shadow.set(*aircraft,cam.sun);
    // Seek the sky as well as the wind. Never inherit the preceding flight's drift.
    cloudX=-std::sin(w.from)*w.speed*seconds;
    cloudY=-std::cos(w.from)*w.speed*seconds;
    trafficSky=elements::airTraffic(seconds,cam.eye,w);breeze=elements::wind(w,seconds+w.epoch,cam.eye);
    plumes::collect(*this,aspect);
    if(population)population->birds.sampleLift(*this,seconds,true);
    clearMotion();gather(aspect);
    airdrome::wind(*this,seconds);
    // Traffic and foliage can be sought directly, even when the lab runs
    // backwards. Leave stateful bird flocks and the flight recorder alone.
    actorBegin=moving.size();
    life.drawGround(moving,land,{cam.eye.x,cam.eye.y,cam.eye.z},seconds,this);
    roadFirst=nearbyGlass.size();
    traffic.draw(moving,land,cam.eye,cam.front,seconds,&district,detailedTraffic,&nearbyGlass,this);
    if(network)network->draw(moving,land,district,traffic,cam.eye,cam.front,seconds+w.epoch,cam.sun,this,detailedTraffic);
    roadEnd=nearbyGlass.size();
    if(population)population->draw(*this,seconds);
    airdrome::line::draw(*this);
    actorEnd=moving.size();
    if(population){population->sky.draw(*this,seconds);population->birds.draw(*this,seconds);}
    fieldlife::draw(*this,float(cam.tanH/std::max(.5,aspect)));
}
void Scene::buildDetail(const reach::Page& p,int part,Mesh& out,pilotveg::Sites* sites,reach::Deck* deck,uint32_t* feet)const{
    // Page input planes are immutable after load. Never touch or copy its
    // live output meshes while the foreground may be generating them too.
    reach::Page scratch;
    scratch.copySurvey(p);
    reach::landscape(scratch,land,district.data->table[p.id],part==2);
    auto& layer=part==1?scratch.life:scratch.facade;
    out.swap(layer.mesh);
    if(feet)*feet=layer.feet;
    if(sites)*sites=std::move(layer.woody);
    if(deck&&part==1)*deck=std::move(scratch.deck);
}
void Scene::gather(double aspect){
    photos.update(cam.eye.x,cam.eye.y,!parked);
    float tanV=float(cam.tanH/std::max(.5,aspect));
    const P planes[]={cam.front*cam.tanH+cam.right,cam.front*cam.tanH-cam.right,
                      cam.front*tanV+cam.up,cam.front*tanV-cam.up};
    auto inFrame=[&](P delta,P extent){
        for(auto n:planes){
            P a{std::abs(n.x),std::abs(n.y),std::abs(n.z)};
            if(dot(delta,n)+dot(extent,a)<0)return false;
        }
        return true;
    };
#ifdef DOWNS_FRAME_METRICS
    const auto before=district.seq;
    const double started=flighttest::now();
#endif
    const float architecture=buildingScale();
    district.update(land,cam.eye,cam.front,cam.right,cam.up,cam.tanH,tanV,&world,architecture);
    national.update(land,district,cam.eye,inFrame);
#ifdef DOWNS_FRAME_METRICS
    if(auto* r=flighttest::current.sample){
        r->terrain=flighttest::msSince(started);r->meshes=int(district.seq-before);
    }
#endif
    visible.clear();
    for(auto& layer:layers)layer.clear();
    // Keep terrain transitions independent of discrete feedback steps.
    // The eased range retains both endpoints of the original Metal ladder.
    float lod=1.f-(1.f-quality.range)*(.36f/.46f);
    // Rows are in northing then easting order. Skip wholly distant strips
    // before walking their constituent patches, preserving draw order.
    size_t row=0;
    for(size_t k=0;k<patches.size();++k){
        if(row<reliefRows.size()&&k==reliefRows[row].first){
            const auto r=reliefRows[row++];
            if(std::abs(cam.eye.y-r.north)>17500.f){k=r.end-1;continue;}
            auto it=std::lower_bound(patches.begin()+r.first,patches.begin()+r.end,cam.eye.x-17500.f,
                [](const auto& p,float x){return p.centre.x<x;});
            if(it==patches.begin()+r.end){k=r.end-1;continue;}
            k=size_t(it-patches.begin());
        }
        const auto& p=patches[k];
        if(row&&k<reliefRows[row-1].end&&p.centre.x>cam.eye.x+17500.f){
            k=reliefRows[row-1].end-1;continue;
        }
        P v=p.centre-cam.eye;
        float r2=dot(v,v);
        float farLimit=p.range.band==8?p.farLimit*architecture:p.farLimit;
        float limit=farLimit*elements::reachScale(p.range.band,quality.range)+p.radius;
        if(r2>limit*limit||!inFrame(p.midpoint-cam.eye,p.extents))continue;
        if(p.groundPatch){
            auto t=district.find(p.centre.x,p.centre.y);
            if(t&&t->relief.draw)continue;
        }
        Piece range=p.range;
        // A wide lens can trigger a terrain LOD switch before the near road
        // paint has faded. Keep its supporting triangles through the fade.
        bool attached=p.farLimit==16500.f&&p.switchAt>=1240.f&&r2<(640.f+p.radius)*(640.f+p.radius);
        if(p.trees&&p.coarse.count)attached=r2<(525.f+p.radius)*(525.f+p.radius);
        if(p.crestTargets){
            // Mirror the patch-wide transition in staticScene. Allow a small
            // guard interval at the fully collapsed end. Zoom and position
            // drive this transition continuously, never an adaptive tier.
            float dz=std::max(0.f,cam.eye.z-300.f);
            float lens=std::min(cam.tanH,1.f);
            if((v.x*v.x+v.y*v.y+dz*dz)*lens*lens>380.f*380.f)range=p.coarse;
        }else if(!attached&&p.coarse.count&&r2*cam.tanH*cam.tanH>.7041f*lod*lod*p.switchAt*p.switchAt)
            range=p.distant.count&&r2>p.drapedTo*p.drapedTo?p.distant:p.coarse;
        auto& batch=layers[!p.trees?0:r2<400.f*400.f?1:r2<820.f*820.f?2:r2<1600.f*1600.f?3:4];
        if(!batch.empty()&&batch.back().first+batch.back().count==range.first&&batch.back().band==range.band&&
           batch.back().opaqueTerrain==range.opaqueTerrain)batch.back().count+=range.count;
        else batch.push_back(range);
    }
    // Opaque ground first, then nearer crowns occlude more distant ones.
    for(const auto& batch:layers)visible.insert(visible.end(),batch.begin(),batch.end());
}

// Off-screen houses still cast onto a visible field. Build only the closed
// shell when the regional page has no resident coarse building layer.
void regionalCasters(const reach::Page& t,const Land& land,std::vector<Vec3>& result){
    result.clear();
    if(t.source.size()<=reach::planOffset)return;
    auto append=[&](const Mesh& mesh){
        for(size_t j=0;j+2<mesh.size();j+=3)if(mesh[j].kind==1.5f)
            result.insert(result.end(),{mesh[j].p,mesh[j+1].p,mesh[j+2].p});
    };
    if(t.life.serial&&!t.life.mesh.empty()){append(t.life.mesh);return;}
    Mesh mesh;
    reach::forHouses(t,land,[&](ridge::House h){
        if(h.fit)xcgardens::orient(h,t,{});
        mesh.clear();
        ridge::Roof(h).draw(h,mesh,false,[&](ridge::XY p){return t.height(p.x,p.y,land);});
        append(mesh);
    });
    mesh.clear();
    xc::architecture::page(mesh,land,t.x,t.y,false);
    xc::places::draw(mesh,xc::places::cell(land,t.x,t.y),1);
    append(mesh);
}
