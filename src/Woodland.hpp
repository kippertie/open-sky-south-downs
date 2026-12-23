#pragma once
#include "Mesh.hpp"
#include "PilotSites.hpp"

// Static geometry only. Every cross section shares an atlas entry with the
// same projection of the same plant. The far mesh drops the outer branch detail.
namespace grove {
constexpr int tiles=8, tile=256, gutter=10;
constexpr float shoulder=.68f; // average canopy height as a fraction of tree height

// Metal and the CPU renderer reject almost edge-on cards. One spare UV
// component stores the three signed axes as a 24-bit integer in a float.
inline float packedNormal(Vec3 a,Vec3 b,Vec3 c){
    Vec3 u={b.x-a.x,b.y-a.y,b.z-a.z},v={c.x-a.x,c.y-a.y,c.z-a.z};
    Vec3 n={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
    float scale=127.5f/std::sqrt(std::max(1.e-12f,n.x*n.x+n.y*n.y+n.z*n.z));
    auto octet=[&](float v){return uint32_t(std::clamp(128.f+scale*v,0.f,255.f));};
    return float(octet(n.x)|(octet(n.y)<<8)|(octet(n.z)<<16));
}

inline void plant(Mesh& nearMesh,Mesh& distantMesh,uint32_t seed,Vec3 base,float height,float widthScale,
                  bool layered=true,float exposure=1.f,float site=0.f,float slopeX=0,float slopeY=0,bool tussock=false,float moisture=0.f){
    const uint32_t originalSeed=seed;
    // Hash once, then use a private stream. Changes here cannot shift a stand.
    seed ^= seed>>16; seed *= 0x7feb352du; seed ^= seed>>15; seed *= 0x846ca68bu; seed ^= seed>>16;
    auto roll=[&](){seed=seed*1664525u+1013904223u; return (seed>>8)*(1.f/16777216.f);};
    bool scrub=height<4.2f+3.8f*roll();
    // Keep the same species through every level of detail. A bare
    // snag is uncommon even in a large stand. Wind-pruned, part-bare
    // crowns are more frequent, particularly on exposed sites.
    float variety=roll();
    float bare=.009f+.011f*std::clamp(site+.13f,0.f,1.f);
    float broken=.043f+.028f*std::clamp(site+.25f,0.f,1.f);
    // The last atlas row includes a grass projection. Reserve it for
    // the new short clumps and a very few small rushes in low scrub.
    int type=(tussock||(layered&&height<2.25f&&variety>.994f))?15:
             scrub?12+int(variety*3):variety<bare?11:variety<bare+broken?10:
             std::min(9,int((variety-bare-broken)*10.f/(1.f-bare-broken)));
    // Favour families of trees in the same pocket. A few isolated
    // evergreens and upright crowns also survive in gardens.
    if(type<10){
        float wet=std::max(moisture,std::clamp((16.f-base.z)/16.f,0.f,1.f)*.43f);
        float stand=.5f+.28f*std::sin(.034f*base.x+.021f*base.y)
                    +.22f*std::cos(.031f*base.y-.017f*base.x);
        float choice=float((seed*3812015801u)>>8)/16777216.f;
        if(type==2||type==5||type==9)type=stand>.58f?4:1;
        if(choice<.015f+.58f*wet)type=5;
        else if(choice>.974f-.13f*wet)type=9;
        else if(choice<.06f+.38f*std::max(0.f,(stand-.66f)*2.94f)&&wet<.21f)type=2;
        else if(stand<.17f&&choice<.61f)type=7;
    }
    constexpr float breadth[]={.76f,.83f,.79f,.68f, .96f,.9f,.86f,.97f, .72f,.49f,.97f,.81f, 1.04f,1.17f,.98f,1.25f};
    // Five habits use the existing sixteen view sets. Broader and narrower
    // crowns occur in groups. All share the same site, atlas and motion
    // at either LOD, so a thinning layer cannot change the species.
    float selector=roll()+.11f*site;
    int habit=selector<.10f?0:selector<.33f?1:selector<.69f?2:selector<.90f?3:4;
    if(type==2||type==9)habit=std::min(2,habit);
    if(type==5)habit=std::max(2,habit);
    constexpr float span[]={.66f,.86f,1.f,1.115f,1.255f};
    constexpr float deep[]={.78f,.735f,.68f,.64f,.605f};
    float width=height*widthScale*breadth[type]*(.92f+.16f*roll())*
                (scrub?.91f+.057f*habit:span[habit]);
    // The bisector of the upright cards points towards the afternoon sun.
    // Small azimuth deviations, different crown slopes and slight leans avoid
    // revealing a whole row edge-on at the same point in a banked turn.
    float a=-1.337f+((type==10||type==11||tussock)?5.6f:.82f)*(roll()-.5f), cs=std::cos(a),sn=std::sin(a);
    float lean=type==2||type==9?.048f:.135f;
    float leanX=lean*(roll()-.5f), leanY=lean*(roll()-.5f);
    // Break bilateral symmetry with a restrained anisotropic crown spread.
    float radial=.88f+.24f*roll(),warmth=(habit-2.f)*.115f;
    // Nearby groups share leaf maturity. Keep cool woods green even in
    // shade. Silver-leaved trees gain luminance across all channels.
    float brightness=.882f+.213f*roll()+.033f*site,gold=.60f*(roll()-.52f)+.23f*site+warmth;
    float grove=.44f*std::cos(.067f*base.x+.041f*base.y)+.32f*std::sin(.093f*base.y-.028f*base.x)+.24f*site;
    float mix=.78f*grove+.22f*(float(type%4)-1.5f)/1.5f;
    float silver=(type==5||type==9||type==13)?1.f:0.f;
    float ash=habit==0?.7f:0.f;
    float sunny=brightness*(1.f+.065f*silver-.064f*ash-.07f*(type==4||type==6));
    Vec3 tint={
        sunny*(.974f+.205f*gold+.17f*mix)*(.085f+.915f*exposure),
        sunny*(1.021f+.057f*gold+.073f*mix)*(.148f+.852f*exposure),
        sunny*(.957f-.076f*gold-.065f*mix+.046f*silver)*(.197f+.803f*exposure)
    };
    // Patches of warmer bracken, blue-green holly and fresh thorn.
    if(scrub&&!tussock){
        if(type==12)tint={tint.x*.84f,tint.y*.94f,tint.z*1.06f};
        else if(type==14)tint={tint.x*1.17f,tint.y*1.055f,tint.z*.86f};
    }
    if(type==11)tint={brightness*exposure,brightness*exposure,brightness*exposure};
    if(tussock){
        float drying=gold*.24f+.09f*mix;
        tint={brightness*exposure*(1.f+drying),brightness*exposure,brightness*exposure*(.97f-.44f*drying)};
    }
    const float tag=pilotveg::Capture::add(nearMesh,originalSeed,base,height,width,type);
    bool thicket=scrub&&!layered&&!tussock;
    auto at=[&](float x,float y,float z){
        x=x*radial+z*leanX; y=y*(2.f-radial)+z*leanY;
        float dx=width*(cs*x-sn*y),dy=width*(sn*x+cs*y);
        float bend=(slopeX*dx+slopeY*dy)*(1-.48f*z);
        return Vec3{base.x+dx,base.y+dy,base.z+height*z+bend};
    };
    auto section=[&](int section,Vec3 nw,Vec3 ne,Vec3 sw,Vec3 se,float light){
        int ix=4*type+section;
        constexpr float pitch=1.f/tiles, bleed=float(gutter)/(tile*tiles);
        float u=(ix%tiles)*pitch,v=(ix/tiles)*pitch;
        Vec3 c={tint.x*light,tint.y*light,tint.z*light};
        float packed=packedNormal(sw,ne,nw);
        // The atlas carries twig-scale illumination. Add a broad light
        // gradient in world space, consistent across all three projections.
        auto vertex=[&](Vec3 p,float x,float y){
            float facing=((p.x-base.x)*.852f-(p.y-base.y)*.524f)/width;
            float level=(p.z-base.z)/height;
            float light=.865f+.135f*level+.185f*facing;
            Vec3 colour{c.x*light,c.y*(.025f+.975f*light),c.z*(.08f+.92f*light)};
            colour={std::clamp(colour.x,.325f,1.496f),std::clamp(colour.y,.325f,1.496f),
                    std::clamp(colour.z,.325f,1.496f)};
            // Anchor both feet of each upright, even on steep sites.
            float arm=section<2?(y==bleed?.972f*height:0.f):
                      section==2?std::clamp(level,.38f,.98f)*height:
                      std::clamp(level,0.f,.97f)*height;
            return Vertex{p,{u+x,v+y,packed},colour,crownTag(arm)+tag};
        };
        auto tl=vertex(nw,bleed,bleed), tr=vertex(ne,pitch-bleed,bleed),
             bl=vertex(sw,bleed,pitch-bleed), br=vertex(se,pitch-bleed,pitch-bleed);
        // Preserve the winding and UV convention of the distant card.
        if(!layered&&(!thicket||section==3)){
            nearMesh.insert(nearMesh.end(),{bl,tr,tl,tr,bl,br});
            return;
        }
        if(layered&&section<3)distantMesh.insert(distantMesh.end(),{bl,tr,tl,tr,bl,br});
        if(section==2){
            // Drape the aerial projection over two offset lobes. All six
            // triangles retain the same projection normal as the distant
            // crown. Coverage is evaluated separately for each cluster of leaves.
            auto edge=[&](Vertex& corner){
                corner.p.z+=height*(.008f-.093f*roll());
                corner.c={.76f*corner.c.x,.78f*corner.c.y,.81f*corner.c.z};
            };
            edge(tl);edge(tr);edge(br);edge(bl);
            float high=.92f+.049f*roll(),low=.829f+.069f*roll();
            if(roll()<.5f)std::swap(high,low);
            auto bud=[&](float sign,float z){
                float x=sign*(.18f+.062f*roll()),y=.14f*(roll()-.5f);
                return vertex(at(x,y,z),pitch*.5f+(pitch-2*bleed)*x,pitch*.5f);
            };
            auto left=bud(-1,high),right=bud(1,low);
            nearMesh.insert(nearMesh.end(),{tr,left,tl,left,tr,right,
                                              bl,right,br,right,bl,left,
                                              tl,bl,left,br,tr,right});
        }else nearMesh.insert(nearMesh.end(),{bl,tr,tl,tr,bl,br});
    };
    constexpr float tip=.972f;
    section(0,at(-.5f,0,tip),at(.5f,0,tip),at(-.5f,0,0),at(.5f,0,0),1);
    section(1,at(0,-.5f,tip),at(0,.5f,tip),at(0,-.5f,0),at(0,.5f,0),1);
    float dx=.21f*(roll()-.5f),dy=.21f*(roll()-.5f);
    auto roof=[&](float x,float y){return at(x,y,(tussock?.34f:thicket?.47f:deep[habit])+dx*x+dy*y);};
    section(2,roof(-.5f,.5f),roof(.5f,.5f),roof(-.5f,-.5f),roof(.5f,-.5f),1);
    if(!layered&&(!thicket||height<2.f))return;
    // An inclined lower spray adds parallax around the leader without
    // duplicating the root. Keep the outer leaves below the crown peaks.
    float sign=roll()<.5f?-1.f:1.f;
    float scale=.79f+.15f*roll(),sway=.09f*(roll()-.5f),lift=thicket?-.09f:.07f+.032f*roll();
    float tilt=(sign>0?1.36f:0.f)+.34f*(roll()-.5f),ct=std::cos(tilt),st=std::sin(tilt);
    auto bough=[&](float x,float z){
        float offset=sign*(.244f-.132f*z),u=x*scale+sway;
        float d=offset*ct+u*st,s=u*ct-offset*st;
        return at((s-d)*.707107f,(s+d)*.707107f,z*.76f+lift);
    };
    section(3,bough(-.5f,1),bough(.5f,1),bough(-.5f,0),bough(.5f,0),.90f+roll()*.12f);
    if(!layered||height<5.4f)return;
    // Small side shoots sit out in front of the crossing planes. Each uses
    // the clipped outer branches of the same tree in the atlas. Lean the
    // sprays inwards with height to break up long straight intersections.
    float angle=6.283185f*roll();
    for(int i=0;i<4;++i){
        angle+=1.31f+.47f*roll();
        float x=std::cos(angle),y=std::sin(angle);
        float reach=.235f+.065f*roll(),span=.47f+.17f*roll();
        float lift=.26f+.22f*roll(),rise=.92f+.054f*roll()-lift;
        auto spray=[&](float u,float v){
            float a=reach*(1.14f-.65f*v),b=span*u;
            return at(x*a-y*b,y*a+x*b,lift+v*rise);
        };
        section(3,spray(-.5f,1),spray(.5f,1),spray(-.5f,0),spray(.5f,0),.90f+.096f*roll());
    }
}
} // namespace grove
#include "CrownSites.hpp"
