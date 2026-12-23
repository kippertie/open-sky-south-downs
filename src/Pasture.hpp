#pragma once
// Additional features near the actual crest. Include after the road and
// terrain helpers in Ridge.hpp. The flocks are synthetic, not a livestock survey.
#include "Woodland.hpp"
namespace ridge {
struct Opening { XY p,dir; float halfWidth; };
inline float cross(XY p,XY q){return p.x*q.y-p.y*q.x;}
inline bool locality(XY p){return p.x>=10225&&p.x<12575&&p.y>=3325&&p.y<4775;}
// A gate is inferred only at a path crossing a mapped fence or hedge.
// Aggressive duplicate rejection deals with a shared endpoint of both ways.
inline std::vector<Opening> openings(const Map& map){
    struct TrackLine {XY a,b;float width;};
    std::vector<TrackLine> tracks;
    std::vector<Opening> result;
    map.segments([&](const Way& w,XY a,XY b){
        if(w.kind>=Foot&&w.kind<=Track&&(locality(a)||locality(b)))
            tracks.push_back({a,b,w.width});
    });
    map.segments([&](const Way& w,XY a,XY b){
        if((w.kind!=Fence&&w.kind!=Hedge)||(!locality(a)&&!locality(b)))return;
        XY axis=b-a;
        float length=axis.length();if(length<1.f)return;
        for(auto t:tracks){
            XY path=t.b-t.a;
            float denom=cross(axis,path);
            if(std::abs(denom)<std::max(.2f,.62f*length*path.length()))continue;
            float u=cross(t.a-a,path)/denom,v=cross(t.a-a,axis)/denom;
            if(u<-.001f||u>1.001f||v<-.001f||v>1.001f)continue;
            XY point=a+axis*u;
            if(!locality(point))continue;
            bool duplicate=false;
            for(auto &other:result)if((other.p-point).length()<8){duplicate=true;break;}
            if(!duplicate)result.push_back({point,axis*(1/length),std::clamp(.56f*t.width+.36f,1.25f,2.35f)});
        }
    });
    return result;
}
inline bool nearGate(XY p,const std::vector<Opening>& gates,float extra){
    for(const auto& g:gates)if((g.p-p).length()<g.halfWidth+extra)return true;
    return false;
}
inline void gates(Scene& s,const std::vector<Opening>& openings,const GroundLight& light){
    for(auto gate:openings){
        int first=int(s.world.size());
        float half=gate.halfWidth;
        XY a=gate.p-gate.dir*half,b=gate.p+gate.dir*half;
        float left=landZ(s.land,a),right=landZ(s.land,b);
        if(std::abs(left-right)>.8f)continue;
        Vec3 wood{136,120,94},zinc{154,150,140};
        auto point=[&](float t,float y,float z){
            XY p=gate.p+gate.dir*t+gate.dir.left()*y;
            float base=left+(.5f+t/(2*half))*(right-left);
            return Vec3{p.x,p.y,z+base};
        };
        // A local basis follows any difference in gatepost heights.
        auto timber=[&](float x0,float x1,float z0,float z1,float depth,float width,Vec3 colour,float y=0.f){
            Vec3 A=point(x0,y-depth,z0),B=point(x1,y-depth,z1),C=point(x1,y+depth,z1),D=point(x0,y+depth,z0),
                 E=point(x0,y-depth,z0+width),F=point(x1,y-depth,z1+width),G=point(x1,y+depth,z1+width),H=point(x0,y+depth,z0+width);
            quad(s.world,A,B,F,E,colour);quad(s.world,B,C,G,F,colour);
            quad(s.world,C,D,H,G,colour);quad(s.world,D,A,E,H,colour);
            quad(s.world,E,F,G,H,colour);
        };
        for(float end:{-half,half}){
            timber(end-.095f,end+.095f,-.16f,-.16f,.102f,1.57f,wood);
            float upright=end-std::copysign(.193f,end);
            timber(upright-.047f,upright+.047f,.14f,.14f,.052f,1.09f,zinc);
            XY p=gate.p+gate.dir*end;
            drape(s,light,p,p+XY{-2.69f,1.65f},{-.524f,-.852f},{-.524f,-.852f},0,.103f,.5f,.5f,true);
        }
        for(int k=0;k<5;k++){
            float z=.18f+k*.244f;
            timber(.18f-half,half-.18f,z,z,.033f,.065f,zinc);
        }
        timber(.18f-half,half-.18f,.194f,1.13f,.022f,.075f,zinc,-.05f);
        timber(-.04f,.04f,.175f,.175f,.025f,1.025f,zinc,.05f);
        finish(s,cellOf(gate.p),first,195,0);
    }
}

// Reconstruct low linear hedges missed by laser samples only along mapped
// hedgerows. A repeatable omitted run and the gates keep real openings visible.
inline void fieldHedges(Scene& s,const Map& map,const std::vector<Opening>& gates,const GroundLight &light){
    struct Shrub{XY p;float height;uint32_t key;};
    std::vector<std::vector<Shrub>> cells(cols*rows);
    map.segments([&](const Way& way,XY a,XY b){
        if(way.kind!=Hedge||(!locality(a)&&!locality(b)))return;
        XY d=b-a;
        float len=d.length();if(len<1.1f)return;
        XY across=d.left()*(1.f/len);
        int n=std::max(1,int(len/1.85f+.5f));
        for(int i=0;i<n;i++){
            unsigned key=grove::hashAt(int(a.x*10)+i,int(a.y*10)-i);
            XY p=a+d*((i+.32f+.36f*grain(key))/n)+across*(.69f*grain(key+2)-.345f);
            if(!locality(p)||nearGate(p,gates,1.26f))continue;
            if(s.land.cover(p.x,p.y,0)>.4)continue;
            if(s.land.cover(p.x+across.x,p.y+across.y,0)>.8||s.land.cover(p.x-across.x,p.y-across.y,0)>.8)continue;
            // Field management produces runs in the hedge height, rather
            // than a row of independent saplings.
            float band=.27f*std::sin(.079f*p.x+.056f*p.y)+.33f*std::sin(.019f*p.x-.084f*p.y);
            float h=1.30f+band+.865f*grain(key+1);
            if(h<1.01f || grain(key+3)<.057f)continue;
            // Occasional mature standards rise above managed hedge height.
            if(grain(key+5)<.037f)h=5.7f+grain(key+6)*4.8f;
            cells[cellOf(p)].push_back({p,h,key});
        }
    });
    Mesh unused;
    for(int i=0;i<cols*rows;i++){
        int first=int(s.world.size());
        for(auto t:cells[i]){
            XY p=t.p;
            float z=landZ(s.land,p),sx=.5f*(landZ(s.land,p+XY{1,0})-landZ(s.land,p-XY{1,0})),
                  sy=.5f*(landZ(s.land,p+XY{0,1})-landZ(s.land,p-XY{0,1}));
            if(t.height>2.f)s.cover.addTree(s.land,p.x,p.y,t.height);
            grove::plant(s.world,unused,t.key,{p.x,p.y,z-.21f},t.height+.21f,t.height>4.f?.95f:1.39f,false,.93f,.55f,sx,sy);
        }
        finish(s,i,first,1330,180);
        first=int(s.world.size());
        for(auto t:cells[i]){
            XY p=t.p,side{.524f,.852f},direction{-2.06f,1.27f};
            float h=t.height;
            XY end=p+direction*h;
            float dz=landZ(s.land,end)-landZ(s.land,p);
            end=p+direction*(h*std::clamp(h/std::max(.1f,h+dz),.52f,1.42f));
            // Positive left normal relative to the shadow direction.
            XY taper=p+(end-p)*.78f;
            float r=h*(h>4.f?.32f:.48f);
            drape(s,light,p,taper,side*(-1),side*(-1),0,r,.5f,.61f,true);
            drape(s,light,taper,end,side*(-1),side*(-1),0,r,.61f,-.52f,true);
        }
        finish(s,i,first,615,185);
    }
}

struct Ewe {
    XY at,fore;
    uint32_t id;
    float scale;
    void draw(Scene& s)const{
        float base=landZ(s.land,at);
        XY right=fore.left()*-1;
        float dx=.5f*(landZ(s.land,at+right)-landZ(s.land,at-right));
        float dy=.5f*(landZ(s.land,at+fore)-landZ(s.land,at-fore));
        auto vertex=[&](float x,float y,float h){
            XY p=at+(fore*y+right*x)*scale;
            return Vec3{p.x,p.y,base+scale*(h+x*dx+y*dy)};
        };
        Vec3 wool=scaled({218,208,181},.85f+.23f*grain(id+11));
        Vec3 face=grain(id+4)>.36f?Vec3{115,101,85}:Vec3{175,169,149};
        auto band=[&](float y,float z,float r,float h){
            std::array<Vec3,7> row;
            for(int i=0;i<7;i++){
                const float t=6.2831853f*i/7;
                row[i]=vertex(r*std::cos(t),y,z+h*std::sin(t));
            }
            return row;
        };
        auto join=[&](auto a,auto b,Vec3 c){
            for(int i=0;i<7;i++){
                int j=(i+1)%7;
                quad(s.world,a[i],b[i],b[j],a[j],scaled(c,i>3?.8f:1.f));
            }
        };
        auto close=[&](auto a,Vec3 v,Vec3 c,bool front){
            for(int i=0;i<7;i++){
                int j=(i+1)%7;
                if(front)triangle(s.world,a[j],a[i],v,c);
                else triangle(s.world,a[i],a[j],v,c);
            }
        };
        auto tail=band(-.45f,.535f,.18f,.19f),torso=band(-.17f,.515f,.268f,.259f),shoulder=band(.30f,.516f,.22f,.229f);
        close(tail,vertex(0,-.53f,.53f),wool,false);
        join(tail,torso,wool);join(torso,shoulder,wool);
        bool look=grain(id+7)<.21f;
        auto neck=band(.46f,look?.68f:.425f,.137f,.147f);
        auto head=band(.60f,look?.76f:.216f,.104f,.123f);
        join(shoulder,neck,wool);join(neck,head,face);
        close(head,vertex(0,look?.775f:.704f,look?.67f:.037f),face,true);
        for(float d:{-1.f,1.f})for(float y:{-.34f,.29f}){
            float x=d*.15f;
            Vec3 a=vertex(x-.047f,y-.043f,.46f),b=vertex(x+.046f,y-.043f,.46f),c=vertex(x,y+.053f,.46f),
                 foot=vertex(x,y+.05f,-.11f);
            triangle(s.world,a,foot,b,face);triangle(s.world,b,foot,c,face);triangle(s.world,c,foot,a,face);
        }
    }
};

inline constexpr XY flockCentres[]={{11646,4024},{11082,3916},{12027,3914},{10747,4580}};
inline void flock(Scene& s,const Map&map,const GroundLight& light){
    // Small groups on open grass either side of the South Downs Way.
    // Keep every site away from trees, fences and paths.
    struct Barrier {XY a,v;float inverse;};
    std::vector<Barrier> local;
    map.segments([&](const Way&,XY a,XY b){
        if(std::max(a.x,b.x)<10200||std::min(a.x,b.x)>12600||
           std::max(a.y,b.y)<3300||std::min(a.y,b.y)>4800)return;
        XY v=b-a;
        local.push_back({a,v,1.f/std::max(.01f,v.dot(v))});
    });
    std::vector<Ewe> animals;
    for(auto centre:flockCentres){
        uint32_t key=grove::hashAt(int(centre.x),int(centre.y));
        int first=int(s.world.size());
        size_t start=animals.size();
        for(int k=0;k<7;k++){
            float heading=6.2831853f*grain(key+1);
            XY patch=centre+XY{(grain(key+2)-.5f)*102,(grain(key+3)-.5f)*46};
            for(int j=0;j<9;j++){
                key+=971u;
                XY p=patch+XY{(grain(key)-.5f)*29,(grain(key+1)-.5f)*19};
                if(s.land.cover(p.x,p.y,0)>.3f)continue;
                if(std::abs(landZ(s.land,p+XY{0,2})-landZ(s.land,p-XY{0,2}))>.81f)continue;
                bool clear=true;
                for(auto &a:animals)if((p-a.at).length()<2.2f){clear=false;break;}
                if(!clear)continue;
                for(const auto &barrier:local){
                    XY u=p-barrier.a,v=barrier.v;
                    XY d=u-v*sat(u.dot(v)*barrier.inverse);
                    if(d.dot(d)<3.6f*3.6f){clear=false;break;}
                }
                if(!clear)continue;
                float theta=heading+2.84f*(grain(key+8)-.5f);
                animals.push_back({p,{std::cos(theta),std::sin(theta)},key,.77f+grain(key+9)*.36f});
            }
        }
        for(size_t i=start;i<animals.size();i++){
            const auto& e=animals[i];e.draw(s);
            XY side{-.524f,-.852f};
            drape(s,light,e.at,e.at+XY{-1.57f,.966f}*e.scale,side,side,0,.46f*e.scale,.47f,.36f,true);
        }
        finish(s,cellOf(centre),first,720,105);
    }
}
} // namespace ridge
