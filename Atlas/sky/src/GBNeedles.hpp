#pragma once
#include "Mesh.hpp"
#include <initializer_list>

// The Needles. Shorelines from OS OpenMap Local, lighthouse from GeoNames.
// Contains OS data © Crown copyright and database right 2026.
// Original illustrative mesh. See britain/needles for source and scale notes.
namespace gb {
inline void needles(Mesh& m,const Land& land,int X,int Y){
    if(X!=-73200||Y!=-23400)return;
    // Local offsets in metres from E428900 N84800. All faces stay inside
    // one life tile, including the cliff that ties into the terrain.
    constexpr float ox=-73100.f,oy=-23200.f;
    bool cliffStone=true;
    auto tri=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 colour){
        const Vec3 u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
        Vec3 n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        float r=n.x*n.x+n.y*n.y+n.z*n.z;
        if(r<1.e-8f)return;
        r=1.f/std::sqrt(r);
        n={n.x*r,n.y*r,n.z*r};
        for(auto p:{a,b,c}){
            Vec3 point{p.x+ox,p.y+oy,p.z};
            if(cliffStone){
                // Material 129 has the same bedding, splash line, fine
                // chips and sun response as neighbouring cliff faces.
                bool top=colour.y-colour.z>.106f&&std::min({a.z,b.z,c.z})>6.f;
                if(!top){
                    float pat=.955f+.05f*std::sin(.85f*p.x+.8f*p.y+.31f*p.z);
                    Vec3 tint{.903f*pat,.899f*pat,.855f*pat};
                    m.push_back({point,{p.x*.091f,p.z*.125f,129.f},tint,1.5f});
                    continue;
                }
                float pat=.88f+.145f*std::sin(.23f*p.x+1.7f*p.y)+.117f*std::cos(.196f*p.y+.33f*p.z);
                m.push_back({point,n,{.412f*pat,.465f*pat,.262f*pat},1.f});
            }else{
                float shade=.887f+.115f*n.z+.204f*std::max(0.f,.55f*n.x-.545f*n.y+.545f*n.z);
                m.push_back({point,n,{colour.x*shade,colour.y*shade,colour.z*shade},1.f});
            }
        }
    };
    auto quad=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 col){
        tri(a,b,c,col);tri(a,c,d,col);
    };
    auto tone=[](Vec3 c,float t){return Vec3{c.x*t,c.y*t,c.z*t};};
    const Vec3 chalk{.87f,.86f,.79f},flint{.49f,.49f,.45f},wet{.27f,.30f,.28f};
    // Profiles follow the high-water margins. Keep the missing fourth
    // stack's gap open. Local changes in bedding give the faces separate
    // vertical fissures, an undulating tide line and crumbling crowns.
    struct Rib{float x,s,n,h;};
    auto stack=[&](std::initializer_list<Rib> ribs,bool cliff=false){
        Vec3 prev[11]{};
        int j=0;
        for(auto t:ribs){
            float a=t.x,b=t.s,c=t.n,w=c-b,y=b+w*.48f;
            float split=.5f+.5f*std::sin(a*1.37f),top=t.h;
            float tooth=std::min(top*.19f,1.1f+4.1f*split);
            float l=w*(.073f+.11f*split),r=w*(.165f-.08f*split);
            float apron=std::min(w*.48f,2.1f+split*3.1f);
            float lip=.7f+.6f*split;
            Vec3 q[11]={
                {a,b-apron,-4},{a,b-apron,.13f+split*.33f},{a,b,lip},
                {a,b+.3f,top*.32f},{a,b+l,top-tooth},{a,y,top},
                {a,c-r,top-.69f*tooth},{a,c-.3f,top*.36f},{a,c,lip+.42f},
                {a,c+apron,.1f+split*.23f},{a,c+apron,-4}
            };
            if(j){
                int steps=std::clamp(int((a-prev[0].x)/1.55f),1,9);
                Vec3 last[11],now[11];
                std::copy(prev,prev+11,last);
                for(int s=1;s<=steps;++s){
                    float u=float(s)/steps;
                    float bed=std::sin((a+s*1.37f)*2.85f);
                    for(int k=0;k<=10;++k){
                        auto l0=prev[k],r0=q[k];
                        now[k]=r0;
                        if(s==steps)continue;
                        float wobble=.66f*bed+.25f*std::sin(1.4f*k+a);
                        now[k]={l0.x+u*(r0.x-l0.x),l0.y+u*(r0.y-l0.y)+(k<5?wobble:-wobble),
                                l0.z+u*(r0.z-l0.z)+(k>=3&&k<=7?wobble*1.28f:0.f)};
                    }
                    for(int k=0;k<10;++k){
                        int h=std::min(k,9-k);
                        Vec3 col=h==0?wet:h==1?flint:h==2?tone(chalk,.98f):
                                 h==3?chalk:cliff?Vec3{.54f,.54f,.36f}:tone(chalk,1.04f);
                        float tint=.91f+.065f*split+.056f*bed;
                        if(h==3&&bed<-.89f)tint-=.09f;
                        if(k>5)tint*=.89f;
                        quad(last[k],now[k],now[k+1],last[k+1],tone(col,tint));
                    }
                    std::copy(now,now+11,last);
                }
            }else{
                Vec3 centre{a,y,top*.34f};
                for(int k=0;k<10;++k)tri(centre,q[k],q[k+1],k<2||k>7?wet:chalk);
                tri(centre,q[10],q[0],wet);
            }
            std::copy(q,q+11,prev);
            ++j;
        }
        Vec3 centre{prev[5].x,prev[5].y,prev[5].z*.34f};
        for(int k=0;k<10;++k)tri(centre,prev[k+1],prev[k],k<2||k>7?wet:chalk);
        tri(centre,prev[0],prev[10],wet);
    };
    stack({{60,8,11,6},{65,9,19,9},{72,11,23,10},{76,11,24,18},
           {81,13,24,24},{85,13,27,23},{87,14,25,19},{92,14,28,25},
           {103,16,31,27},{110,18,31,28},{116,19,36,25},{121,21,36,28},
           {132,25,39,28},{136,27,41,29},{139,28,38,25},{143,29,32,8}});
    stack({{172,46,48,6},{178,45,51,13},{183,45,54,19},{189,46,56,22},
           {195,45,57,24},{201,47,60,25},{206,48,58,19},{208,47,60,22},
           {216,48,62,29},{222,50,61,28},{226,49,64,31},{235,52,66,29},
           {240,54,67,31},{244,56,66,28},{248,60,65,16},{250,63,65,8}});
    stack({{345,89,94,16},{348,87,96,22},{354,84,97,26},{359,85,98,25},
           {364,87,99,29},{370,89,99,27},{376,92,102,22},{378,91,102,26},
           {383,96,103,27},{390,98,105,19},{394,99,106,11},{397,102,105,5}});
    // Narrow western spur ends between the nearest 50 m posts. Broaden
    // it to meet the surveyed promontory and bury its inner end.
    // At the first high post the rendered 60 m facets are still low.
    // Continue the ridge across them, ending below the wider plateau.
    float end=std::clamp(float(land.height(ox+783,oy+71))-15.f,6.f,47.f);
    // The national Atlas now has the scanned headland, including the
    // gully at the end of the down. Keep the older spur as a fallback.
    bool surveyed=land.region&&land.region->country&&
        land.region->country->places.find(ox+90.f,oy+21.f).contains(xc::places::SeaCut);
    if(!surveyed)stack({{417,108,110,4},{425,102,112,9},{441,101,113,12},{449,103,114,18},
           {460,102,115,23},{470,102,116,28},{477,96,114,24},{481,93,115,30},
           {494,84,119,44},{504,76,121,46},{512,70,119,53},{527,59,124,54},
           {534,56,122,60},{544,55,124,62},{558,54,125,68},{570,55,130,69},
           {583,51,129,72},{601,45,134,74},{615,40,134,73},{631,34,137,76},
           {646,31,139,78},{661,22,135,76},{675,19,140,78},{693,15,133,80},
           {708,21,131,77},{727,31,120,71},{750,42,104,62},{761,50,93,56},
           {783,62,79,end}},true);
    cliffStone=false;
    // Lighthouse on its own tidal shelf. The deck is deliberately static.
    const Vec3 red{.76f,.098f,.061f},white{.91f,.90f,.86f},iron{.15f,.18f,.19f};
    auto at=[](float a,float r,float z){return Vec3{49.f+r*std::cos(a),9.f+r*std::sin(a),z};};
    constexpr float tau=6.283185307f;
    auto ring=[&](float z0,float r0,float z1,float r1,Vec3 col,int n=24){
        for(int k=0;k<n;++k){
            float a=tau*k/n,b=tau*(k+1)/n;
            float f=.92f+.07f*std::cos(a+1.2f);
            quad(at(a,r0,z0),at(b,r0,z0),at(b,r1,z1),at(a,r1,z1),tone(col,f));
        }
    };
    ring(-4,11,.55f,9,wet);
    ring(.55f,9,1.25f,7,flint);
    ring(1.25f,7,1.25f,6,flint);
    ring(1.25f,6,2.1f,6,flint);
    ring(2.1f,6,2.1f,4.75f,flint);
    ring(2.1f,4.75f,3.4f,4.15f,flint);
    ring(3.4f,4.15f,7.1f,4.15f,white);
    ring(7.1f,4.15f,11.1f,4.15f,red);
    ring(11.1f,4.15f,15.1f,4.15f,white);
    ring(15.1f,4.15f,19.1f,4.15f,red);
    ring(19.1f,4.15f,21.1f,4.15f,white);
    ring(21.1f,4.15f,21.8f,4.83f,white);
    ring(21.8f,4.83f,22.12f,4.83f,red);
    ring(22.12f,4.83f,22.12f,2.48f,iron);
    ring(22.12f,2.48f,23.1f,2.48f,red);
    ring(23.1f,2.48f,26.25f,2.48f,{.27f,.38f,.43f});
    ring(26.25f,2.48f,26.35f,2.77f,red);
    ring(26.35f,2.77f,27.9f,.4f,red);
    ring(27.9f,.4f,28.3f,0,iron);
    ring(23.05f,4.75f,23.18f,4.75f,iron);
    for(int k=0;k<12;++k){
        float a=tau*k/12.f;
        quad(at(a-.033f,2.5f,23),at(a+.033f,2.5f,23),
             at(a+.033f,2.5f,26.35f),at(a-.033f,2.5f,26.35f),red);
        quad(at(a-.012f,4.75f,22.1f),at(a+.012f,4.75f,22.1f),
             at(a+.012f,4.75f,23.18f),at(a-.012f,4.75f,23.18f),iron);
        if(k%3==0)for(float z:{4.6f,12.3f,19.5f})
            quad(at(a-.105f,4.23f,z),at(a+.105f,4.23f,z),
                 at(a+.105f,4.23f,z+1.14f),at(a-.105f,4.23f,z+1.14f),iron);
        if(k%2==0){
            for(float s:{-1.f,1.f}){
                float b=a+s*tau/12.f;
                quad(at(a-.042f,4.25f,22),at(a+.042f,4.25f,22),
                     at(b+.028f,6.25f,30.75f),at(b-.028f,6.25f,30.75f),iron);
            }
        }
    }
    ring(30.5f,0,30.5f,7.25f,iron,12);
    ring(30.5f,7.25f,31,7.25f,red,12);
    ring(31,7.25f,31,6.77f,white,12);
    ring(31,6.77f,31,0,{.21f,.34f,.32f},12);
    auto line=[&](float x,float y,float w,float h){
        quad({49+x,9+y,31.03f},{49+x+w,9+y,31.03f},
             {49+x+w,9+y+h,31.03f},{49+x,9+y+h,31.03f},white);
    };
    line(-1.7f,-2.5f,.69f,5);line(1.01f,-2.5f,.69f,5);line(-1.01f,-.34f,2.02f,.68f);
}
}
