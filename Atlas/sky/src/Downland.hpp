#pragma once
#include "FieldLife.hpp"

// The local land use is stronger evidence than colour. This pass only
// infers texture and small vegetation inside the surviving grass mask.
namespace downland {
using ridge::XY;
using ridge::grain;
using fieldlife::index;

// Short and long runs of the same turf. Smooth two scales separately
// so that the edge of a rough patch can feather into individual tufts.
inline float patch(XY p,float frequency){
    float x=p.x*frequency,y=p.y*frequency;
    int i=int(x),j=int(y);
    float f=elements::ease(x-i),g=elements::ease(y-j);
    auto line=[&](int k){
        return (1.f-f)*grain(grove::hashAt(i,k))+f*grain(grove::hashAt(i+1,k));
    };
    return (1.f-g)*line(j)+g*line(j+1);
}
inline float roughness(float elevation,float grade,float colour,float local){
    float high=elements::ease((elevation-59.f)/65.f);
    float steep=elements::ease((grade-.059f)/.21f);
    float ridge=elements::ease((elevation-123.f)/55.f);
    // Allow a little long grass on open crests and much more on banks
    // where a mower is unlikely. Very pale scars are left exposed.
    return high*(.25f*ridge+steep*(1.f-.25f*ridge))*colour*(.45f+.55f*local);
}

// Half-width bins keep the conservative draw radius near 630 m while
// raising the minimum distance before a nearby clump can be culled.
constexpr int binWidth=150, columns=24000/binWidth, rows=9000/binWidth;
constexpr float range=520.f;
struct Counts {int area=0,tufts=0,thorn=0,fence=0;};
inline Counts prepare(Scene& s,const Image& os,const Image& can,const std::vector<uint8_t>& blocked,
                      const std::string& root){
    struct Clump {XY p;float h,w,light;unsigned seed;bool grass;};
    std::vector<std::vector<Clump>> bins(columns*rows);
    auto& fields=s.cultivation.pixels;
    auto free=[&](int i){
        return !blocked[i]&&(os.pixels.empty()||!(os.pixels[i]&0xffffffu))&&
               ((fields[i]>>16)&255u)>54u&&(fields[i]>>24)<9u;
    };
    auto tone=[&](XY p){
        return s.ground.pixels[(4499-int(.5f*p.y))*12000+int(.5f*p.x)];
    };
    Counts counts;
    // Reserve G=65..99 for increasing roughness on unsown turf. Do not
    // overwrite any bearing, crop, growth, cover or mapped exclusion.
    for(int j=2;j<1798;++j)for(int i=2;i<4798;++i){
        int cell=j*4800+i;
        if((fields[cell]&65535u)!=(64u<<8)||!free(cell))continue;
        float x=i*5.f+2.5f,y=8997.5f-j*5.f;
        float altitude=s.land.height(x,y);
        if(altitude<60.f)continue;
        float dx=s.land.height(x+9,y)-s.land.height(x-9,y);
        float dy=s.land.height(x,y+9)-s.land.height(x,y-9);
        float grade=std::sqrt(dx*dx+dy*dy)/18.f;
        if(grade<.059f&&altitude<123.f)continue;
        uint32_t pixel=tone({x,y});
        float green=(pixel>>8)&255,blue=(pixel>>16)&255;
        float colour=elements::ease((green-blue-8.f)/27.f)*elements::ease((green-48.f)/46.f);
        float local=patch({x,y},.0331f);
        float rough=roughness(altitude,grade,colour,local);
        int level=int(rough*35.f+.5f);
        if(level==0)continue;
        fields[cell]+=unsigned(level)<<8;
        ++counts.area;
    }
    auto plant=[&](XY p,float h,float w,unsigned seed,bool grass,bool fence){
        if(p.x<3||p.x>=23997||p.y<3||p.y>=8997)return;
        int i=index(p.x,p.y);
        int type=(fields[i]>>8)&255;
        if(!free(i)||type>99||type<(fence?32:65))return;
        float cover=s.land.cover(p.x,p.y,(can.pixels[i]&255)*.125f);
        if(cover>(grass?.54f:.98f))return;
        uint32_t pixel=tone(p);
        float g=(pixel>>8)&255;
        if(g<53.f||g<((pixel>>16)&255)+12.f)return;
        float light=std::clamp(.58f+.0026f*g,.73f,1.05f);
        bins[int(p.y/binWidth)*columns+int(p.x/binWidth)].push_back({p,h,w,light,seed,grass});
        if(grass)++counts.tufts;else ++counts.thorn;
        if(fence)++counts.fence;
    };
    // Group a few individuals around a parent, not a regular cover of
    // singletons. Reject each child separately at protected boundaries.
    for(int i=0;i<int(fields.size());++i){
        int level=(fields[i]>>8)&255;
        if(level<=64||level>99)continue;
        float rough=(level-64)/35.f;
        unsigned seed=grove::hashAt(i%4800,i/4800)^0x2d557d25u;
        if(grain(seed)>.319f*rough)continue;
        XY p{5.f*(i%4800+grain(seed+1)),5.f*(1799-i/4800+grain(seed+2))};
        float band=.64f*patch(p,.0331f)+.36f*patch(p,.109f);
        if(grain(seed+3)>elements::ease((band-.25f)*2.1f))continue;
        bool thorn=rough>.39f&&band>.52f&&grain(seed+4)<.42f*rough;
        int n=1+int(3.94f*grain(seed+5));
        float h=thorn?.58f+1.11f*grain(seed+6):.33f+.42f*grain(seed+6);
        for(int k=0;k<n;++k){
            unsigned a=seed+691u*(k+1);
            XY offset={grain(a+1)-.5f,grain(a+2)-.5f};
            XY q=p+offset*(k?(thorn?3.52f:2.6f):0.f);
            bool grass=!thorn||(k>0&&grain(a+3)<.48f);
            float size=(grass&&thorn?.41f:h)*(k?.48f+.61f*grain(a+5):1.f);
            plant(q,size,(grass?1.08f:1.42f)+.58f*grain(a+4),a,grass,false);
        }
    }
    // Seed one narrow, broken strip on either side of actual fence
    // lines. Leave grazed stretches and mapped gates / paths open.
    ridge::Map map;
    if(map.load(root)){
        const auto gates=ridge::openings(map);
        map.segments([&](const ridge::Way& way,XY a,XY b){
            if(way.kind!=ridge::Fence)return;
            XY v=b-a;float len=v.length();
            if(len<.8f)return;
            XY normal=v.left()*(1.f/len);
            int count=std::max(1,int(len/.66f));
            unsigned key=grove::hashAt(int(a.x*10),int(a.y*10));
            for(int i=0;i<count;++i){
                unsigned seed=key+i*607u;
                XY p=a+v*((i+.1f+.8f*grain(seed+1))/count);
                float patchy=patch(p,.067f);
                if(grain(seed)>.27f+.74f*patchy||ridge::nearGate(p,gates,1.36f))continue;
                XY q=p+normal*((grain(seed+2)-.5f)*1.14f);
                bool thorn=patchy>.56f&&grain(seed+3)<.19f;
                float h=(thorn?.54f:.29f)+grain(seed+4)*(thorn?.57f:.39f);
                plant(q,h,1.07f+.43f*grain(seed+5),seed,!thorn,true);
            }
        });
    }
    ridge::Grid ground(s.ground.w,s.ground.h);
    Mesh unused;
    for(int i=0;i<int(bins.size());++i){
        int first=int(s.world.size());
        for(auto& a:bins[i]){
            XY p=a.p;
            auto z=[&](XY at){return ridge::landZ(s.land,at);};
            float sx=z(p+XY{.5f,0})-z(p-XY{.5f,0});
            float sy=z(p+XY{0,.5f})-z(p-XY{0,.5f});
            float root=a.grass?.057f:.12f;
            grove::plant(s.world,unused,a.seed,{p.x,p.y,z(p)-root},a.h+root,a.w,
                         false,a.light,.28f,sx,sy,a.grass);
            // At two metres per texel a full tree shadow would overwhelm
            // these. Conserve a small diffuse contact mark after culling.
            if(a.grass)ground.stroke(p,p+XY{-.66f,.41f}*a.h,1.57f,[&](int ix,float d){
                ridge::paint(s.ground.pixels[ix],{73,79,44},
                             (a.grass?.098f:.31f)*(1.f-d/1.57f));
            });
        }
        ridge::finish(s,i,first,range,110.f,binWidth);
    }
    std::fprintf(stderr,"G6 open downland %.2f km2, tussocks %d, thorn %d, of these beside fences %d\n",
                 counts.area/40000.,counts.tufts,counts.thorn,counts.fence);
    return counts;
}
} // namespace downland
