#pragma once
#include "Downland.hpp"
#include "Woodland.hpp"
#include <cstring>

// Rebuilds only the visual detail, once at scene load. The aerial survey,
// contact terrain, ridge flow and flight model remain unchanged.
namespace downs {
using ridge::XY;
using ridge::grain;
using ridge::landZ;

struct Site {
    char kind;
    uint64_t id;
    XY p,u;
    float l,w;
    XY at(float x,float y)const{return p+u*x+u.left()*y;}
    ridge::House shape()const{return {p,u,l,w,0,0};}
};
struct Survey {
    std::vector<Site> sites;
    bool load(const std::string& root,std::vector<uint8_t>& blocked){
        std::ifstream f(root+"/DownsDetail.txt");
        std::string magic;int count;
        if(!(f>>magic>>count)||magic!="SDG4"||count<1||count>30000)return false;
        sites.reserve(count);
        ridge::Grid mask(4800,1800);
        for(int i=0;i<count;++i){
            Site s;
            if(!(f>>s.kind>>s.id>>s.p.x>>s.p.y>>s.u.x>>s.u.y>>s.l>>s.w))return false;
            if(!std::strchr("RTPLHYAUMWGD",s.kind)||!(s.p.x>0&&s.p.x<24000&&s.p.y>0&&s.p.y<9000&&
               s.l>=0&&s.l<560&&s.w>=0&&s.w<100&&std::abs(s.u.dot(s.u)-1)<.001f))return false;
            if(std::strchr("RTP",s.kind)){
                if(s.l<5||s.w<2||s.l>151)return false;
                mask.box(s.shape(),{},.15f,[&](int j,float,float){blocked[j]=1;});
            }
            sites.push_back(s);
        }
        return true;
    }
};

struct Shrub { XY p; float h,width,light; unsigned seed; bool domestic; };
inline void margins(Scene& s,Survey& survey,const Image& os,const Image& can,
                    const std::vector<uint8_t>& blocked,landscape::Shadows &shadows,
                    const std::string& root){
    using fieldlife::index;
    std::vector<std::vector<Shrub>> bins(ridge::cols*ridge::rows);
    int edgeCount=0,planted=0,beds=0;
    auto plant=[&](XY p,float h,float w,float light,unsigned seed,bool domestic){
        int i=index(p.x,p.y);
        if((!domestic&&blocked[i])||(!os.pixels.empty()&&(os.pixels[i]&0xff00)))return;
        if(s.land.cover(p.x,p.y,(can.pixels[i]&255)*.125f)>1.7f)return;
        bins[ridge::cellOf(p)].push_back({p,h,w,light,seed,domestic});
        if(domestic)++planted;else ++edgeCount;
    };
    // A low, discontinuous second storey. Require both a mapped wood and
    // a measured high return beside a low one. Jitter along the tangent
    // so there is no contour following the 5 m mask. Preserve clearings.
    if(!os.pixels.empty()){
        auto tall=[&](int i){return (os.pixels[i]&255)&&(can.pixels[i]&255)>36;};
        for(int j=2;j<1798;++j)for(int i=2;i<4798;++i){
            int n=j*4800+i;
            auto mask=os.pixels[n];
            if((mask&0xffff00)||blocked[n]||(can.pixels[n]&255)>13||
               ((s.cultivation.pixels[n]>>8)&255)>100)continue;
            unsigned seed=grove::hashAt(i,j);
            if(grain(seed)>.61f)continue;
            XY normal{};int adjacent=0;
            for(int a=-1;a<=1;++a)for(int b=-1;b<=1;++b)if(tall(n+a-4800*b)){
                normal=normal+XY{float(a),float(b)};++adjacent;
            }
            if(!adjacent||normal.length()<.5f)continue;
            normal=normal*(1.f/normal.length());
            float x=5.f*i+2.5f,y=8997.5f-5.f*j;
            float band=.24f*std::sin(x*.065f+y*.049f)+.19f*std::cos(y*.154f-x*.098f);
            if(grain(seed+3)>((mask&255)?.66f:.41f)+band)continue;
            XY p=XY{x,y}+normal*(.25f+1.72f*grain(seed+7))+normal.left()*(3.7f*(grain(seed+1)-.5f));
            float h=1.19f+1.74f*grain(seed+4)+.46f*band;
            float light=.78f+.18f*grain(seed+2);
            plant(p,h,1.41f+.39f*grain(seed+5),light,seed,false);
            // Offset the sunny skirt down into the grass, keeping individual
            // low feet rooted on their own terrain sample.
            if(grain(seed+6)<.66f){
                XY q=p-normal*(.65f+1.21f*grain(seed+8))+normal.left()*(3.4f*(grain(seed+9)-.5f));
                int at=index(q.x,q.y);
                if(((s.cultivation.pixels[at]>>8)&255)<=100&&!(os.pixels[at]&0xffff00))
                    plant(q,h*(.31f+.33f*grain(seed+10)),1.78f,light+.13f,seed+105,false);
            }
        }
    }
    ridge::Grid ground(s.ground.w,s.ground.h);
    for(auto &g:survey.sites){
        if(g.kind!='G'&&g.kind!='D')continue;
        // The offline test fits an unoccupied strip on the sheltered side
        // of a mapped dwelling. The exact lawn and planting are suggestions.
        unsigned seed=grove::hashAt(int(g.p.x*10),int(g.p.y*10));
        float a=0,b=0;bool water=false;
        for(int n=-1;n<=1;++n)for(int m=-1;m<=1;++m){
            XY p=g.at(.43f*g.l*n,.43f*g.w*m);int i=index(p.x,p.y);
            a+=float((can.pixels[i]&255)>25);
            b=std::max(b,std::abs(landZ(s.land,p)-landZ(s.land,g.p)));
            if(!os.pixels.empty()&&(os.pixels[i]&0xff00))water=true;
        }
        if(a>=5||water||b>2.f){g.kind='-';continue;}
        ++beds;
        s.plots.push_back({g.p.x,g.p.y,g.u.x,g.u.y,g.l,g.w,0.f,grain(seed+28)});
        float light=.84f+.28f*grain(seed+7);
        float side=grain(seed+1)<.5f?-1.f:1.f;
        float patio=grain(seed+2)<.71f?std::min(g.l*.32f,2.2f+grain(seed)*1.8f):0.f;
        float run=g.w*(.26f+.13f*grain(seed+4));
        Vec3 lawn=ridge::scaled({106+11*grain(seed+10),125,71+12*grain(seed+9)},light);
        ground.box(g.shape(),{},0,[&](int i,float dist,float across){
            XY p{float(i%ground.w)*2+1,8999.f-float(i/ground.w)*2};
            float along=(p-g.p).dot(g.u)+g.l*.5f;
            bool paved=along<patio&&std::abs(across)<run;
            bool planted=across*side>g.w*.5f-.92f||along>g.l-.87f;
            if(s.surfaces[i]!=1&&s.surfaces[i]<6)s.surfaces[i]=paved?3:planted?5:2;
            Vec3 base=paved?Vec3{158,147,130}:planted?Vec3{61,73,42}:lawn;
            float mowing=.96f+.05f*grain(seed+int(along*.52f));
            ridge::paint(s.ground.pixels[i],ridge::scaled(base,mowing),(.34f+.33f*ridge::sat(dist))*(g.kind=='D'?1.f:.82f));
        });
        int count=g.l>10?4:3;
        float bulk=.68f+.53f*grain(seed+41);
        // Leaf tips project past the clipped centre of a garden hedge.
        // Leave some recently cut, and interrupt the rest at unequal gaps.
        if(grain(seed+71)>=.19f&&grain(seed+145)<.79f){
            float y=side*(g.w*.5f-.45f),height=.77f+grain(seed+27)*.99f;
            float low=-.5f*g.l+.56f+.42f*patio;
            float length=.5f*g.l-.44f-low;
            int n=std::clamp(int(length/(1.65f*height)+.5f),1,5);
            for(int j=0;j<n;++j){
                unsigned k=seed+673*j+229;
                float x=low+(j+.23f+.52f*grain(k))*length/n;
                plant(g.at(x,y),height*(1.23f+.26f*grain(k+1)),1.26f,.93f,k,true);
            }
        }
        for(int j=0;j<count;++j){
            unsigned key=seed+103u*j;
            float x=g.l*((j+.32f+.27f*grain(key+17))/count-.5f);
            float y=g.w*(.25f+.13f*grain(key+11))*side;
            if(j==count-1&&grain(seed+23)<.46f)y*=-.8f;
            float h=std::min(.46f*g.w,(1.13f+grain(key+35)*1.73f)*bulk);
            if(j==count-1&&g.w>=6.f&&grain(seed+121)>.43f)h=3.2f+grain(seed+127)*1.33f;
            plant(g.at(x,y),h,1.23f,.89f+.18f*grain(key+33),key,true);
        }
    }
    Mesh spare;
    for(size_t c=0;c<bins.size();++c){
        if(bins[c].empty())continue;
        int start=int(s.world.size());
        for(auto &q:bins[c]){
            auto p=q.p;
            float sx=.5f*(landZ(s.land,p+XY{1,0})-landZ(s.land,p-XY{1,0}));
            float sy=.5f*(landZ(s.land,p+XY{0,1})-landZ(s.land,p-XY{0,1}));
            size_t branch=s.world.size();
            grove::plant(s.world,spare,q.seed,{p.x,p.y,landZ(s.land,p)-.14f},q.h+.14f,q.width,
                         false,q.light,.44f,sx,sy);
            shadows.plant(p.x,p.y,q.h,q.width,s.land,q.seed);
            // A few copper-leaved and silver-green ornamental shrubs.
            if(q.domestic&&q.light>.88f&&grain(q.seed+401)<.13f){
                float t=grain(q.seed+402);
                Vec3 tint=t>.56f?Vec3{1.16f,.81f,.82f}:Vec3{1.035f,1.08f,1.12f};
                for(size_t k=branch;k<s.world.size();++k){
                    auto& c=s.world[k].c;c={c.x*tint.x,c.y*tint.y,c.z*tint.z};
                }
            }
        }
        ridge::finish(s,int(c),start,695.f,220);
    }
    downland::prepare(s,os,can,blocked,root);
    fprintf(stderr,"G4 woodland margin shrubs %d, garden strips %d, garden plants %d\n",edgeCount,beds,planted);
}
}
