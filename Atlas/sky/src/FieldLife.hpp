#pragma once
#include "Ridge.hpp"
#include "Landscape.hpp"
#include "FieldWind.hpp"
#include "FieldSurface.hpp"
#include "RoadMargins.hpp"
#include "ClubSites.hpp"
#include "XCFootwayClearance.hpp"

// The same field classes feed the shading model and the small plants. Preserve
// the survey and the flight mesh. Only the visual surface grows above the turf.
namespace fieldlife {
inline int index(float x,float y){
    return std::clamp(1799-int(y*.2f),0,1799)*4800+std::clamp(int(x*.2f),0,4799);
}
inline bool prepare(Scene& scene,const std::string& root,const Image& canopy,
                    std::vector<uint8_t>& blocked,landscape::Shadows &shade){
    ridge::Map map;
    if(!map.load(root))return false;
    ridge::Grid g(4800,1800);
    verge::Network lanes;
    // Clear even the minor paths, busier verges, streams and runway. The
    // small-scale material must stop at the same boundary as its geometry.
    map.segments([&](const ridge::Way &w,ridge::XY a,ridge::XY b){
        if(w.kind==ridge::Hedge||w.kind==ridge::Fence)return;
        g.stroke(a,b,3.55f+w.width*.5f,[&](int i,float){blocked[i]|=ridge::obstruction(w);});
        if(ridge::obstruction(w)==ridge::roadMargin)lanes.add(a,b,w.width*.5f);
    });
    auto& fields=scene.cultivation.pixels;
    // Reuse the spare byte in the loaded image, without changing the PNG
    // or allocating another full-resolution texture.
    for(size_t i=0;i<fields.size();++i){
        fields[i]=(fields[i]&(blocked[i]?0x0000ffffu:0x00ffffffu))|
                  ((canopy.pixels[i]&255u)<<24);
    }
    // The inherited sheep areas take precedence over inferred cultivation.
    // Convert the occupied plot, not a square of the same size around every
    // flock. Join only equal crop classes and headings in adjacent 5 m cells.
    std::vector<int> grazing;
    for(auto c:ridge::flockCentres){
        for(int j=-9;j<=9;j++)for(int i=-14;i<=14;i++){
            int site=index(c.x+5.f*i,c.y+5.f*j);
            if(((fields[site]>>8)&255)>100)grazing.push_back(site);
        }
    }
    while(!grazing.empty()){
        int i=grazing.back();grazing.pop_back();
        auto tag=fields[i]&65535u;
        if(tag<=(100u<<8))continue;
        fields[i]=(fields[i]&0xffff0000u)|(64u<<8);
        for(int step:{-4800,4800,1,-1}){
            int j=i+step;
            if(j<0||j>=int(fields.size())||(std::abs(step)==1&&i/4800!=j/4800))continue;
            if((fields[j]&65535u)==tag)grazing.push_back(j);
        }
    }
    struct Plant {ridge::XY p;float height,width;unsigned key;};
    std::vector<std::vector<Plant>> spots(ridge::cols*ridge::rows);
    scene.woody.edges.clear();
    auto add=[&](ridge::XY p,float height,float width,unsigned key,bool extra,bool mapped=false){
        if(p.x<0||p.x>=24000||p.y<0||p.y>=9000)return;
        int i=index(p.x,p.y);
        if(blocked[i]&&(!mapped||blocked[i]!=ridge::roadMargin))return;
        if(mapped&&!lanes.clear(p,height))return;
        if(scene.land.cover(p.x,p.y,(canopy.pixels[i]&255)*.125)>1.14)return;
        if(extra){
            // Keep field labels and CPU triangle ranges intact. As for
            // other home roots, the strike grid uses these exact positions.
            float z=ridge::landZ(scene.land,p),h=height+.14f;
            uint8_t type=uint8_t(12+key%3u);
            scene.woody.edges.push_back({p.x,p.y,z-.14f,h,h*width,key,0,type});
            return;
        }
        spots[ridge::cellOf(p)].push_back({p,height,width,key});
        auto cover=std::max(fields[i]>>24,unsigned(height*8.f+.5f));
        fields[i]=(fields[i]&65535u)|(cover<<24);
    };
    // Preserve the existing lidar/gate reconstruction near the Ring. Extend
    // mapped low hedges across the wider corridor without duplicating tall crowns.
    map.segments([&](const ridge::Way& w,ridge::XY a,ridge::XY b){
        if(w.kind!=ridge::Hedge)return;
        auto v=b-a;
        float len=v.length();if(len<.75f)return;
        auto outside=[](ridge::XY p){return p.x<6000||p.x>=17250||p.y<2400||p.y>=6310;};
        bool border=outside(a)&&outside(b);
        float interval=border?1.31f:2.55f;
        int count=std::max(1,int(len/interval+.5f));
        auto normal=v.left()*(1.f/len);
        for(int i=0;i<count;++i){
            auto p=a+v*((i+.5f)/count);
            if(ridge::locality(p))continue;
            bool extra=outside(p);
            auto seed=grove::hashAt(int(p.x*10),int(p.y*10));
            if(ridge::grain(seed+5)<.045f)continue;
            float shape=.32f*std::sin(.081f*p.x+.024f*p.y)+.41f*std::sin(.017f*p.x-.041f*p.y);
            float h=1.67f+shape+.88f*ridge::grain(seed+1);
            if(extra){
                // Jitter within one station so junctions remain unplanted.
                // Mix individual stems with longer runs of cut or overgrown wood.
                auto t=verge::briar(p,v,normal,seed,count,h);
                add(t.p,t.h,t.width,seed,true,true);
            }else add(p,h,1.4f+.27f*ridge::grain(seed+2),seed,false);
        }
    });
    // A few sprawling thorn clumps on interrupted edges of the scarp. Demand
    // an adjacent canopy return and open grass at their feet.
    // Keep the old grid phase and keys while covering the complete map.
    for(int y=3160%11+11;y<9000-17;y+=11)for(int x=9400%11+11;x<24000-17;x+=11){
        bool extra=x<9400||x>=13600||y<3160||y>=5000;
        auto key=grove::hashAt(x,y);
        if(ridge::grain(key)<.55f)continue;
        float px=x+10*ridge::grain(key+1),py=y+10*ridge::grain(key+2);
        auto v=fields[index(px,py)];
        if(((v>>8)&255)!=64||((v>>16)&255)<78)continue;
        float top=0;
        for(auto d:{ridge::XY{6,0},{0,6},{-6,0},{0,-6}}){
            float X=px+d.x,Y=py+d.y;
            top=std::max(top,float(scene.land.cover(X,Y,(canopy.pixels[index(X,Y)]&255)*.125)));
        }
        if(top<1.4f)continue;
        for(int j=1;j<=3;j++){
            auto k=key+j*511u;
            add({px+3.f*(ridge::grain(k)-.5f),py+3.f*(ridge::grain(k+1)-.5f)},
                .55f+1.58f*ridge::grain(k+2),1.43f+ridge::grain(k+3)*.50f,k,extra);
        }
    }
    Mesh unused;
    int tally=0;
    for(size_t i=0;i<spots.size();i++){
        int first=int(scene.world.size());
        for(auto& t:spots[i]){
            auto p=t.p;
            float z=ridge::landZ(scene.land,p);
            float sx=.5f*(ridge::landZ(scene.land,p+ridge::XY{1,0})-ridge::landZ(scene.land,p-ridge::XY{1,0}));
            float sy=.5f*(ridge::landZ(scene.land,p+ridge::XY{0,1})-ridge::landZ(scene.land,p-ridge::XY{0,1}));
            grove::plant(scene.world,unused,t.key,{p.x,p.y,z-.14f},t.height+.14f,t.width,
                         false,.96f,.43f,sx,sy);
            if(t.height>2.f)scene.cover.addTree(scene.land,p.x,p.y,t.height);
            shade.plant(p.x,p.y,t.height,t.width,scene.land,t.key);
            ++tally;
        }
        ridge::finish(scene,int(i),first,812.f,220);
    }
    fprintf(stderr,"Extra low hedge and shrub sites: %d\n",tally);
    return true;
}
}
#include "MeadowSurface.hpp"
namespace fieldlife {
// A stand appears progressively. One stalk in each metre comes up first,
// then two neighbours. The remaining stems use the shorter close range.
// Root positions and rank never depend on the eye, wind or frame number.
constexpr float firstReach=90.f;
inline float reachFor(int j,float base,float spread){
    return base*(j==0?1.19f+.06f*spread:j<3?1.065f+.05f*spread:1.f);
}
inline float fadeFor(float distance,float reach){
    return elements::ease((reach-distance)/(reach*.46f));
}
// Low irregular clods and broken straw at the foot of a ploughed
// field. Each station is stable in metres, even across the page seam.
// Only this residue has a silhouette. The furrows use the relief map.
inline void tilth(Scene& s,float x,float y,float z,float angle,uint32_t key,uint32_t soil,float distance,float fade){
    if(!s.groundRelief||distance>=29.f)return;
    float cover=fade*elements::ease((29.f-distance)/13.f);
    if(cover<.023f)return;
    const Vec3 earth{float(soil&255)*.829f/255.f,float((soil>>8)&255)*.801f/255.f,
                     float((soil>>16)&255)*.771f/255.f};
    float a=angle+1.04f*(ridge::grain(key+52)-.5f);
    float u=std::sin(a),v=std::cos(a);
    auto emit=[&](Vec3 p,Vec3 q,Vec3 r,float albedo){
        Vec3 n{0,0,cover};
        float tag=elements::stalkTag();
        auto foot=ridge::scaled(earth,.68f*albedo),top=ridge::scaled(earth,1.13f*albedo);
        s.moving.insert(s.moving.end(),{{p,n,foot,tag},{q,n,foot,tag},{r,n,top,tag}});
    };
    float size=(.38f+.77f*ridge::grain(key+42))*cover;
    float cx=x+.018f*size*u,cy=y+.018f*size*v;
    float h=z+.054f*size;
    Vec3 tip{cx,cy,h};
    auto corner=[&](float b,float t){
        return Vec3{x+size*(u*b+v*t),y+size*(v*b-u*t),z-.013f*size};
    };
    Vec3 m=corner(.082f,.046f),n=corner(.017f,.192f),o=corner(-.074f,.048f);
    Vec3 p=corner(-.041f,-.148f),q=corner(.069f,-.137f);
    float side=.195f*(u*s.cam.sun.x+v*s.cam.sun.y);
    emit(n,m,tip,.86f+side);emit(o,n,tip,.87f-side);emit(p,o,tip,.96f-side);
    emit(q,p,tip,.90f);emit(m,q,tip,.89f+side);
    if(ridge::grain(key+44)>.884f){
        // A little chaff lying down on the tilth. No upright ears.
        Vec3 l=corner(.011f,-.015f),r=corner(.035f,-.009f);
        Vec3 end=corner(.137f,.213f);end.z=z+.035f*size;
        emit(r,l,end,1.32f);emit(l,r,end,1.32f);
    }
}
inline void draw(Scene& s,float tanV){
    const auto &eye=s.cam.eye;
    if(s.cultivation.pixels.empty())return;
    if(!inStrip(eye.x,eye.y)&&(!s.district.data||s.regional.pixels.empty()))return;
    // Above this height the eye cannot resolve stalk parallax. A generous
    // vertical allowance covers nearby uphill terrain in the close pass.
    if(eye.z>floorAt(s,eye.x,eye.y)+140)return;
    // The airfield material already contains distant mower bands and
    // flecks. Only the nearest irregular tips need silhouette and parallax.
    bool clipped=false;
    if(s.groundRelief&&s.parked&&s.clubGround.w==2304){
        for(const auto& box:airdrome::bounds){
            if(eye.x>=box.west-firstReach&&eye.x<=box.east+firstReach&&eye.y>=box.south-firstReach&&eye.y<=box.north+firstReach){
                clipped=true;break;
            }
        }
    }
    const auto& b=s.breeze;
    static_assert(firstReach+2.f<=xcfootways::StalkClearance::span*.5f);
    thread_local xcfootways::StalkClearance trails;
    trails.gather(s.district,s.land,eye.x,eye.y);
    const float reach=firstReach;
    auto dot=[](Vec3 a,Vec3 d){return a.x*d.x+a.y*d.y+a.z*d.z;};
    for(int y=int(std::floor(eye.y-reach));y<=int(eye.y+reach);y++)
      for(int x=int(std::floor(eye.x-reach));x<=int(eye.x+reach);x++){
        float ex=(x+.5f)-eye.x,ey=(y+.5f)-eye.y;
        if(ex*ex+ey*ey>(reach+1.f)*(reach+1.f))continue;
        uint32_t key=grove::hashAt(x,y);
        float X=x+.07f+.86f*ridge::grain(key+1),Y=y+.07f+.86f*ridge::grain(key+2);
        bool shortSite=clipped&&airdrome::mown(X,Y);
        if(shortSite&&ex*ex+ey*ey>47.f*47.f)continue;
        uint32_t swatch=shortSite?shortTurf(s,X,Y):0u;
        // Do not let an underlying parcel send a cereal across the
        // asphalt if the airfield is mown or its atlas texel is grey.
        if(shortSite&&!swatch)continue;
        uint32_t crop=shortSite?((213u<<16)|(69u<<8)):plotAt(s,X,Y);
        float mask=((crop>>16)&255)/255.f;
        if(mask<.11f)continue;
        int type=(crop>>8)&255;
        bool standing=type>180,grass=type>=64&&type<=99;
        float rough=grass?(type-64)/35.f:0.f;
        const float base=shortSite?36.f:standing?72.f:(grass?53.f+11.f*rough:32.f);
        float spread=ridge::grain(key+31);
        float radius=reachFor(0,base,spread);
        float dx=X-eye.x,dy=Y-eye.y,d2=dx*dx+dy*dy;
        if(d2>=radius*radius)continue;
        float z=floorAt(s,X,Y);
        Vec3 p{dx,dy,z-eye.z};
        float d=dot(p,s.cam.front);
        if(d< -1.f||std::abs(dot(p,s.cam.right))>d*s.cam.tanH+1.28f||
                     std::abs(dot(p,s.cam.up))>d*tanV+1.28f)continue;
        float distance=std::sqrt(d2+p.z*p.z);
        const float outer=fadeFor(distance,radius);
        if(outer<.035f)continue;
        // Use thinner samples of a stand as the leaves become subpixel.
        // Retain the leading plant to the same distance in each cell.
        const bool mown=airdrome::mown(X,Y);
        const bool cereal=standing&&!inStrip(X,Y)&&!mown;
        const float middle=fadeFor(distance,cereal?54.f+8.f*spread:reachFor(1,base,spread));
        const float inner=fadeFor(distance,cereal?41.f+10.f*spread:base);
        float angle=inStrip(X,Y)?((crop&255)-1.f)*.01241736f:-(crop&31)*.09817477f;
        float u=standing?std::sin(angle):0.f,v=standing?std::cos(angle):1.f;
        float run=standing?elements::turfPatch(.178f*(u*X+v*Y),.069f*(v*X-u*Y)):
                           elements::turfPatch(.367f*X+.213f*Y,.367f*Y-.213f*X);
        if(!standing&&ridge::grain(key)>.12f+(.16f+.81f*run+.53f*rough)*mask)continue;
        uint32_t soil=turfColour(s,X,Y);
        if(type>102&&type<165&&!mown){
            if(trails.growth(X,Y).amount>.61f)
                tilth(s,X,Y,z,angle,key,soil,distance,outer);
            continue;
        }
        float h=(shortSite?.084f:mown?.073f:standing?.76f:grass?.235f+.196f*rough:.13f)*
                (.55f+.56f*run+.34f*ridge::grain(key+3));
        auto local=exposure(s,X,Y);
        local.load*=.32f+.68f*elements::standResponse(X,Y);
        float bend=elements::windPatch(local,X,Y);
        float response=standing?1.f:(grass?.74f+.20f*rough:.32f);
        float lean=response*(.40f*local.load+.54f*bend);
        float flutter=.115f*response*local.load;
        // At close range show seed heads. Taper continuously to the
        // stalk centreline before omitting the extra triangles.
        float seed=standing?elements::ease((35.f-distance)/18.f):
                   rough*elements::ease((24.f-distance)/14.f);
        float leaf=elements::ease((32.f-distance)/16.f);
        // The ear, stalk and soil collapse into one sample in the
        // distance. Bring their tones together as the projected width
        // falls, so newly arriving stems do not flicker as dark specks.
        float resolved=.27f+.73f*elements::ease((62.f-distance)/37.f);
        float light=(1.f+resolved*(-.02f+.15f*ridge::grain(key+4)+.08f*bend))/255.f;
        Vec3 tint{(soil&255)*light,((soil>>8)&255)*light,((soil>>16)&255)*light};
        if(shortSite){
            float q=255.f*light/std::max(1u,swatch>>24);
            tint={float(swatch&255)*q,float((swatch>>8)&255)*q,float((swatch>>16)&255)*q};
            tint.x+=.042f*b.stubble-.014f*b.dormant;
            tint.y+=.015f*b.stubble-.053f*b.dormant;
        }
        if(mown||grass){
            // A lit hillside can have dark turf and vice versa. Limit
            // blade contrast so a crest is never fringed by white spikes.
            tint={.67f*tint.x+.126f,.68f*tint.y+.136f,.68f*tint.z+.074f};
        }
        // Keep the original South Downs planting. In wider arable fields
        // form an upright centre with shorter, splayed shoots. In spring
        // the flag leaves dominate. After harvest only cut stalks remain.
        float bulk=1.f;
        if(cereal){
            float day=s.atmosphere.ordinal;
            // The parcel's bearing is stable across tiles and along the
            // mapped shoulders. Stagger growth without changing root IDs.
            float date=day>0?day+12.f*(ridge::grain((crop&31)*239+852)-.5f):182.f;
            float green=elements::ease((date-60.f)/82.f);
            float cut=elements::ease((date-208.f)/28.f);
            float growth=green*(1.f-cut);
            float ripe=elements::ease((date-156.f)/60.f);
            float ears=elements::ease((date-119.f)/46.f)*(1.f-cut);
            bulk=growth;
            h*=.192f+.808f*growth;
            seed*=ears;
            float straw=elements::cap(.48f*ripe+.88f*std::max(0.f,tint.x-tint.y+.17f)+.13f*cut);
            float value=.883f+.351f*(tint.x*.3f+tint.y*.7f)+.16f*(run-.5f);
            auto plant=[&](float from,float live,float gold){
                return .38f*from+.62f*value*(live+straw*(gold-live));
            };
            tint={plant(tint.x,.35f,.66f),plant(tint.y,.431f,.573f),plant(tint.z,.199f,.335f)};
        }
        // A two-segment spray has a firmer foot and a pliable seed head.
        // Face these thin surfaces towards the viewer by changing only the
        // winding. Their geometry and light stay independent of the eye.
        auto blade=[&](Vertex a,Vertex b,Vertex c){
            // Keep moving sprigs in the plain-colour path, with a small
            // coverage hint in the spare normal for subpixel stems.
            // Fully resolved blades must receive the same canopy light as the soil.
            a.kind=b.kind=c.kind=elements::stalkTag();
            a.n.z=b.n.z=c.n.z=resolved;
            Vec3 u{b.p.x-a.p.x,b.p.y-a.p.y,b.p.z-a.p.z},v{c.p.x-a.p.x,c.p.y-a.p.y,c.p.z-a.p.z};
            Vec3 n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
            Vec3 ray{eye.x-a.p.x,eye.y-a.p.y,eye.z-a.p.z};
            if(dot(n,ray)<0.f)std::swap(a,b);
            s.moving.push_back(a);s.moving.push_back(b);s.moving.push_back(c);
        };
        // Stagger the taper among cells, so there is no moving band at
        // one particular range in a long view across a field.
        const float fans=cereal?elements::ease((36.f+8.f*spread-distance)/27.f)*bulk:0.f;
        const float fine=cereal?elements::ease((22.f+6.f*spread-distance)/15.f):elements::ease((19.f-distance)/12.f);
        const int coarse=mown?5:standing?7:grass?8:3;
        const int count=coarse+(fine>.01f?(mown?11:standing?18:grass?29:3):0);
        // The rank of stems behind a disturbed edge is conspicuous
        // in silhouette. A small close-range cohort shares the parcel
        // drill and wind, tapering away before the wider cereal LOD.
        int extras=0;
        float edgeFade=0;
        if(standing&&!mown&&distance<43.f&&!trails.edge.empty()){
            float lip=trails.growth(X,Y).shoulder;
            if(lip>.01f){
                extras=5+int(4.f*ridge::grain(key+431));
                edgeFade=elements::ease((43.f-distance)/21.f);
            }
        }
        for(int j=0;j<count+extras;j++){
            bool extra=j>=count;
            const float fade=j==0?outer:j<3?middle:inner;
            if(fade<.035f)break;
            uint32_t k=key+719u*(extra?57+j-count:j);
            float ax=ridge::grain(k+7)-.5f,ay=ridge::grain(k+8)-.5f;
            // Spread a cereal sample over its own square metre and settle
            // each foot into a drill row with a small independent error.
            // Rough grass grows in tighter fans around the same heart.
            float tx=standing?x+.5f+ax:X+ax*(.59f-.25f*rough);
            float ty=standing?y+.5f+ay:Y+ay*(.59f-.25f*rough);
            if(standing){
                float phase=elements::drillPhase(u*tx+v*ty,v*tx-u*ty);
                float shift=.25f*(std::floor(phase+.5f)-phase)+.04f*(ridge::grain(k+18)-.5f);
                tx+=u*shift;ty+=v*shift;
            }
            Planting planted;
            auto site=shortSite?(shortTurf(s,tx,ty)?crop:0u):plotAt(s,tx,ty,cereal?&planted:nullptr);
            int use=(site>>8)&255;
            if(((site>>16)&255)<29||(grass?(use<64||use>99):use!=type))continue;
            auto edge=trails.growth(tx,ty);
            if(cereal&&planted.edge>5.f)
                Wheels::layout(planted.tag).press(tx,ty,planted.edge,edge);
            if(edge.amount<.045f)continue;
            float root=floorAt(s,tx,ty);
            // Keep both segments at constant length as wind changes. Taper
            // extra near geometry in space only, independently of the gust.
            float nearWeight=j<coarse?fade:fine;
            if(extra){
                nearWeight=edgeFade*elements::ease(edge.shoulder*2.6f);
                if(nearWeight<.045f)continue;
            }
            float g=ridge::grain(k+9);
            float l=h*(grass?.37f+.75f*g:.71f+.36f*g)*nearWeight;
            // The same parcel sample drives the tyres and the visible tips.
            // Test the final planted root, including either side of a boundary.
            bool low=standing&&fieldroll::shortCereal(site);
            if(low)l*=.24f/.76f;
            // Bruised crop is short nearest the boot prints and bends
            // away from the tread. Keep normal wind motion farther out.
            float cut=1.f-edge.amount;
            if(cut>0.f)l*=.12f+.88f*elements::ease(edge.amount);
            // Taper the close grass as the finer individual leaves
            // appear. Release a few stems above the shorter blades.
            float width=(mown?.014f:low?.046f:standing?.076f:grass?.054f-.025f*fine:.062f)*nearWeight;
            if(cut>0)width*=.48f+.52f*edge.amount;
            float spreadWidth=width;
            if(cereal)width*=.49f+.51f*(1.f-fans);
            float rx=width*ay,ry=-width*ax;
            auto foot=ridge::scaled(tint,1.f+resolved*(-.31f+.16f*ridge::grain(k+19)));
            auto tip=ridge::scaled(tint,1.f+resolved*(.12f+.19f*ridge::grain(k+10)));
            if(cut>0.f)tip=ridge::scaled(tip,.81f+.19f*edge.amount);
            if(extra){
                // A thicker, half-height bank with a dark understorey.
                l*=.56f+.43f*ridge::grain(k+49);
                foot=ridge::scaled(foot,.78f);
                tip=ridge::scaled(tip,.92f);
            }
            Vec3 n{0,0,1};
            // Two links of constant length bend forward under load. The
            // shorter free end can also move across the prevailing wind.
            // A short phase lag at each tip preserves a planted, firmer base.
            float tail=(standing||grass)?elements::windPatch(local,tx-.39f*b.east,ty-.39f*b.north):bend;
            float cross=flutter*std::sin(6.283f*ridge::grain(k+11)+bend*1.9f-.82f*b.travel);
            auto limb=[&](Vec3 p,float height,float slope,float spread,float side){
                float dx=ax*spread+slope*b.east-side*b.north;
                float dy=ay*spread+slope*b.north+side*b.east;
                if(cut>0.f){dx+=1.61f*edge.lean.x;dy+=1.61f*edge.lean.y;}
                float dz=height/std::sqrt(1+dx*dx+dy*dy);
                return Vec3{p.x+dz*dx,p.y+dz*dy,p.z+dz};
            };
            Vec3 joint=limb({tx,ty,root},l*.64f,lean*.36f,grass?1.27f-.67f*g:.21f,cross*.18f);
            Vec3 end=limb(joint,l*.36f,lean*1.36f+.42f*(tail-bend),grass?3.9f-2.9f*g:.57f,cross);
            Vertex a{{tx-rx,ty-ry,root-.045f},n,foot,1},c{{tx+rx,ty+ry,root-.045f},n,foot,1};
            Vertex head{end,n,tip,1};
            Vertex u{{joint.x-.51f*rx,joint.y-.51f*ry,joint.z},n,tint,1};
            Vertex v{{joint.x+.51f*rx,joint.y+.51f*ry,joint.z},n,tint,1};
            blade(a,c,u);blade(c,v,u);blade(u,v,head);
            if(fans>.04f&&l>.026f&&edge.amount>.34f){
                // Young side shoots from the same planted crown. Keep the
                // narrow end and colour attached to the wind-bent tip.
                float angle=6.283185f*ridge::grain(k+442);
                float ex=std::cos(angle),ey=std::sin(angle);
                float reach=l*fans*std::min(1.f,1.45f*edge.amount)*(1.f-.39f*edge.shoulder);
                float lateral=spreadWidth*fans*(.298f+.207f*g);
                for(int side:{-1,1}){
                    uint32_t sub=side<0?k+62:k+85;
                    float tall=.437f+.478f*ridge::grain(sub);
                    float branch=(.163f+.262f*ridge::grain(sub+1))*reach;
                    float elbow=branch*(.24f+.39f*ridge::grain(sub+2));
                    float lift=(end.z-root)*tall;
                    // As the distant shoots thin, move the elbow into
                    // the main stem before removing the narrow triangle.
                    float px=tx+tall*(joint.x-tx)+ex*elbow;
                    float py=ty+tall*(joint.y-ty)+ey*elbow;
                    float hinge=root+lift*(.65f+.154f*ridge::grain(sub+3));
                    float exposure=ex*s.cam.sun.y-ey*s.cam.sun.x;
                    auto lit=ridge::scaled(tint,.914f+.245f*ridge::grain(sub+4)+.128f*exposure);
                    Vertex L{{px-lateral*ey,py+lateral*ex,hinge},n,lit,1};
                    Vertex R{{px+lateral*ey,py-lateral*ex,hinge},n,ridge::scaled(lit,.857f),1};
                    Vertex crown{{tx,ty,root-.008f},n,foot,1};
                    Vertex pennant{{tx+tall*(end.x-tx)+ex*branch,ty+tall*(end.y-ty)+ey*branch,
                            root+lift+(.097f-.206f*ridge::grain(sub+5))*reach},
                            n,ridge::scaled(tip,.842f+.248f*ridge::grain(sub+6)),1};
                    blade(crown,R,L);blade(L,R,pennant);
                    float q=-.614f*ex-.789f*ey;ey=.789f*ex-.614f*ey;ex=q;
                }
            }
            if(leaf>.01f&&!mown&&fans<.85f){
                // Two opposite leaves, attached below and at the joint,
                // pick up the gust without moving the root. Their tips
                // follow a little behind the leader.
                for(float sign:{-1.f,1.f}){
                    float fill=sign<0?.54f:1.f;
                    float reach=l*leaf*(.24f+.20f*ridge::grain(k+12))*sign;
                    float sx=tx+fill*(joint.x-tx),sy=ty+fill*(joint.y-ty);
                    float sz=root+fill*(joint.z-root);
                    float breadth=(.78f+1.48f*fans)*(1.f-elements::ease((fans-.32f)/.53f));
                    float dx=breadth*rx*leaf,dy=breadth*ry*leaf;
                    auto shade=sign<0?foot:tint;
                    Vertex L{{sx-dx,sy-dy,sz},n,shade,1};
                    Vertex R{{sx+dx,sy+dy,sz},n,shade,1};
                    float lag=.34f*leaf;
                    Vec3 p={sx+1.7f*ax*reach+lag*(end.x-joint.x),
                            sy+1.7f*ay*reach+lag*(end.y-joint.y),
                            sz+std::abs(reach)*.52f};
                    blade(L,R,{p,n,ridge::scaled(tint,1.095f),1});
                }
            }
            // Scattered heads of chalk flowers. Select clumps in metre
            // space. One disk rides the actual tip, including under gusts.
            float flowers=shortSite?(.19f+.65f*b.springCover)*(1.f-b.dormant):.32f;
            if(cut<.51f&&grass&&j<3&&g>.54f&&distance<28.f&&run>.49f&&ridge::grain(key+132)<flowers){
                float size=(.012f+.013f*g)*nearWeight*elements::ease((28.f-distance)/17.f);
                Vec3 petal=ridge::grain(key+197)>(shortSite?.13f:.34f)?Vec3{.852f,.82f,.68f}:Vec3{.91f,.71f,.26f};
                Vertex heart{end,n,{.65f,.52f,.14f},1};
                auto lobe=[&](int j){
                    float a=j*1.256637f;
                    return Vertex{{end.x+size*cosf(a),end.y+size*sinf(a),end.z+.43f*size},n,petal,1};
                };
                for(int k=0;k<5;k++)blade(heart,lobe(k),lobe(k+1));
            }
            if(cut<.56f&&seed>.01f&&(!grass||g>.71f)){
                // A tapered ear follows the upper link. Its collar is on
                // the stem, so the two cannot separate in strong gusts.
                Vec3 straw{1.079f*tip.x,1.02f*tip.y,.84f*tip.z};
                auto along=[&](float t,float w){
                    return Vertex{{end.x+(end.x-joint.x)*t+rx*w,
                                   end.y+(end.y-joint.y)*t+ry*w,
                                   end.z+(end.z-joint.z)*t},n,straw,1};
                };
                float husk=(.61f+.53f*fans)*seed;
                auto left=along(-.15f*seed,-husk),right=along(-.15f*seed,husk);
                blade(along(-.33f*seed,0),right,left);
                blade(left,right,along(.13f*seed,0));
            }
        }
    }
}
} // namespace fieldlife
