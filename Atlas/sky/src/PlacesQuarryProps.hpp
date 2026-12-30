#pragma once
#include "PlacesWorks.hpp"
#include <cstring>
#include <fstream>

namespace activity::places {
enum QuarryForm:uint8_t { RockLip, Spoil, Stock, Conveyor, Drill, ServiceGear, Debris };
struct QuarryProp {
    float x,y,bearing,width,length,height;
    uint8_t kind,stone;
    uint16_t reserved;
    uint32_t seed;
};
static_assert(sizeof(QuarryProp)==32);
inline Colour geology(uint8_t kind,uint32_t seed){
    Colour base{157,146,127};
    switch(kind){
        case 32:base={178,171,146};break;
        case 64:base={152,146,140};break;
        case 96:base={103,105,110};break;
        case 128:base={122,117,109};break;
        case 160:base={161,142,113};break;
    }
    return tone(base,.91+.17*unit(seed+676u));
}
inline void stone(Scene& s,V at,double angle,double w,double l,double h,Colour dye,uint32_t key,int lod){
    const int sides=lod>1?8:5;
    const V along=horizontal(angle),cross=rightward(angle);
    Shape m{s.moving,Frame{{}},light(s)};
    auto ring=[&](int k,bool upper){
        const int k0=k%sides;
        const double theta=k0*2.*pi/sides;
        const auto salt=uint32_t(k0)*997u;
        const double v=.73+.48*unit(key+salt+801u);
        const double shrink=upper?.50+.42*unit(key+salt+607u):1.;
        V p=at+(cross*(w*std::cos(theta))+along*(l*std::sin(theta)))*(.5*v*shrink);
        if(upper)p=p+cross*(.13*w*(unit(key+179u)-.5))+along*(.25*l*(unit(key+258u)-.5));
        return onGround(s,p,upper?h*(.74+.34*unit(key+salt)): -.075*h);
    };
    const V peak=onGround(s,at+along*(.087*l),h*.98);
    const auto begin=s.moving.size();
    for(int i=0;i<sides;++i){
        const V a=ring(i,false),b=ring(i+1,false),c=ring(i+1,true),d=ring(i,true);
        const auto salt=uint32_t(i)*131u;
        m.face(a,b,c,d,tone(dye,.77+.19*unit(key+salt+312u)),(d+c)*.5-peak);
        m.tri(d,c,peak,tone(dye,.91+.12*unit(key+salt+487u)),vertical);
    }
    for(size_t i=begin;i<s.moving.size();++i)s.moving[i].kind=mineralTag;
}
inline void rockLip(Scene& s,const QuarryProp& p,double apparent){
    const V centre{p.x,p.y,0.};
    const V into=horizontal(p.bearing),edge=rightward(p.bearing);
    const Colour rock=geology(p.stone,p.seed);
    const Colour colour=tone(Colour{rock.x*.89f,rock.y*.93f,rock.z*.98f},.87);
    const int lod=apparent<115.?2:apparent<430.?1:0;
    const int count=lod?4+int(p.seed%4u):3;
    // Angular fragments both on the cut bank and in its toe. The grade
    // itself remains the actual terrain; no wall is projected onto a
    // flat yard or built above an unmapped cliff.
    for(int i=0;i<count;++i){
        const auto key=p.seed+uint32_t(i)*68779u;
        double u=(i+.5)/count-.5;
        V at=centre+edge*(p.width*(u+.16*(unit(key)-.5)))+into*(p.length*.42*(unit(key+7u)-.51));
        const double w=p.width*(.26+.20*unit(key+18u));
        const double d=p.length*(.23+.21*unit(key+72u));
        const double h=.19+p.height*(.21+.26*unit(key+80u));
        stone(s,at,p.bearing+.51*(unit(key+45u)-.5),w,d,h,colour,key,lod);
    }
}
inline void spoil(Scene& s,const QuarryProp& p,double apparent,bool sorted){
    const V centre{p.x,p.y,0.};
    const V along=horizontal(p.bearing),across=rightward(p.bearing);
    Colour dye=geology(p.stone,p.seed);
    if(sorted){
        const double fac=.84+.20*unit(p.seed+2401u);
        dye=tone(dye,fac);
    }
    mineralMound(s,centre,p.bearing,p.width,p.length,p.height,dye,p.seed,apparent<175.?2:apparent<475.?1:0);
    if(apparent<650.){
        // Small flakes skirt the toe and a few ribbed cascades remain
        // distinct from the main mound on a low pass.
        const int count=apparent<168.?23:13;
        const double yaw=unit(p.seed+888u)*2.*pi;
        for(int i=0;i<count;++i){
            const auto k=p.seed+uint32_t(i)*4297u;
            const double t=i*2.39996323+yaw,w=.80+.35*unit(k+38u);
            V at=centre+(along*(p.length*std::cos(t))+across*(p.width*std::sin(t)))*w;
            const double r=.19+.67*unit(k+9u);
            stone(s,at,t,r*1.38,r,.13+r*.36,tone(dye,.76+.27*unit(k+14u)),k,apparent<155.?1:0);
        }
    }
}
inline void debris(Scene& s,const QuarryProp& p,double apparent){
    const V centre{p.x,p.y,0.};
    const V into=horizontal(p.bearing),along=rightward(p.bearing);
    const Colour dye=geology(p.stone,p.seed);
    const int count=apparent<234.?24:apparent<508.?14:8;
    for(int i=0;i<count;++i){
        const uint32_t key=p.seed+uint32_t(i)*35603u;
        const double x=(unit(key)*2.-1.)*p.width*.46;
        const double r=.17+std::pow(unit(key+667u),2.6)*(apparent<470.?1.08:.64);
        const double v=(.46+unit(key+28u)*.55)*std::sin(unit(key+811u)*pi);
        const double y=(v-.53)*p.length;
        V at=centre+along*x+into*y;
        stone(s,at,p.bearing+unit(key+602u)*pi,r*(1.12+.35*unit(key+38u)),r*.78,
              std::min(double(p.height),r*.74),tone(dye,.78+.24*unit(key+61u)),key,0);
    }
}
inline void stacker(Scene& s,const QuarryProp& p,double time,double apparent,Puffs& out){
    const double w=p.width;
    const V at{p.x,p.y,0.};
    const auto frame=grounded(s,at,p.bearing,6.1,2.27);
    Shape a{s.moving,frame,light(s)};
    const int lod=apparent<240.?1:0;

    const auto finish=equipment::finish(equipment::RadialConveyor,p.seed,equipment::Mixed);
    const Colour paint=finish.body,rail=finish.guard,belt=finish.rubber;
    const V b{0,-.63*w,1.07},e{0,.61*w,p.height+.85};
    const V span=e-b,x{.59,0,0};
    a.face(b-x,b+x,e+x,e-x,belt,vertical);
    a.box({-1.43,-1.54,.27},{1.43,1.67,1.10},metal,false);
    for(double side:{-1.,1.}){
        const V sideRail{side*.76,0,0},strut{side*1.17,.84,.43};
        a.beam(b+sideRail-vertical*.15,e+sideRail-vertical*.15,.073,.078,paint,5);
        a.beam(b+sideRail+vertical*.32,e+sideRail+vertical*.32,.081,.065,paint,5);
        a.beam(strut,e+sideRail-span*.14,.092,.094,paint,5);
        a.beam(strut+V{0,-2.40,0},e+sideRail-span*.31,.078,.065,metal,5);

        for(int n=0;n<(lod?11:7);++n){
            int pieces=lod?11:7;
            const V v=b+sideRail+span*(double(n)/pieces);
            const V q=b+sideRail+span*(double(n+1)/pieces);
            a.beam(v-vertical*.15,v+vertical*.32,.054,.052,rail,4);
            a.beam(v-vertical*.15,q+vertical*.32,.042,.041,metal,4);
        }
    }
    for(double y:{-.94,.42})equipment::axle(a,y,1.20,.57,.36,{},finish,lod);
    a.box({-.85,-.64*w-.22,.83},{.85,-.54*w,1.30},rail,false);
    // Open feed quarry hopper and rough belt load.
    a.face(b+V{-1.10,-1.88,1.06},b+V{1.10,-1.88,1.06},b+V{.66,-1.09,.10},b+V{-.66,-1.09,.10},paint);
    a.face(b+V{1.10,-1.88,1.06},b+V{1.12,.26,1.07},b+V{.63,.04,.13},b+V{.66,-1.09,.10},paint);
    a.face(b+V{-1.12,.26,1.07},b+V{-1.10,-1.88,1.06},b+V{-.66,-1.09,.10},b+V{-.63,.04,.13},paint);
    const Colour rock=geology(p.stone,p.seed);
    if(lod){
        for(int i=0;i<22;++i){
            const double u=cycle((time+unit(p.seed+uint32_t(i)*117u)*3.)*.109+double(i)/22.,1.);
            const V at=b+span*u+V{.31*std::sin(u*712.),0.,.064};
            const double r=.072+.11*unit(p.seed+uint32_t(i)*617u);
            a.box(at-V{r*.61,r*.66,.018},at+V{r*.78,r*.56,r*.64},tone(rock,.81+.29*unit(p.seed+uint32_t(i)*73u)),false);
        }
    }
    V drop=a.at(e+V{0,.56,0.});
    const double base=floor(s,drop.x,drop.y);
    const double heap=std::max(.73,std::min(p.height*.52,drop.z-base-1.1));
    QuarryProp mound{float(drop.x),float(drop.y),p.bearing,.23f*p.width,.26f*p.width,
                     float(heap),Stock,p.stone,0,p.seed+22337u};
    spoil(s,mound,apparent,true);
    if(lod){
        for(int i=0;i<9;++i){
            const double u=cycle(time*1.4+i*.127,1.);
            V pebble=e+V{.42*(unit(p.seed+uint32_t(i)*98u)-.5),.21+.55*u,-2.51*u*u};
            a.box(pebble,pebble+V{.073,.068,.055},rock,false);
        }
    }
    if(apparent<710.&&s.atmosphere.moisture<.00105){
        const double age=cycle(time*1.31+.27,1.);
        V q=drop;q.z=base+heap+.19+age*.52;
        V heading=horizontal(s.atmosphere.from+pi);
        q=q+heading*(age*s.atmosphere.speed*.65);
        out.push(s,q,.79+1.05*age,.61,{.68f,.63f,.54f},.13*(1.-age),
                 cycle(time*.43,2.*pi));
    }
}
inline void drillRig(Scene& s,const QuarryProp& p,double t,double apparent){
    const auto stock=p.stone==32?equipment::Limestone:p.stone==64?equipment::Granite:
        p.stone==96?equipment::Slate:p.stone==160?equipment::Sand:equipment::Mixed;
    const double k=std::clamp(p.height/7.1,.57,.98);
    equipment::Motion motion;
    const auto period=equipment::secondsPerCycle(equipment::CrawlerDrill);
    motion.phase=t!=0.?cycle(t+unit(p.seed+71u)*41.,period)/period:0.;
    const int lod=apparent<81.?2:apparent<325.?1:0;
    equipment::place(s,equipment::CrawlerDrill,{p.x,p.y,0.},p.bearing,k,p.seed,stock,motion,lod);
}

class QuarryProps {
    static constexpr int scale=600;
    struct Cell {int x,y;size_t first,last;};
    std::vector<QuarryProp> props;
    std::vector<Cell> cells;
public:
    bool load(const std::string& root){
        std::ifstream file(root+"/Activity/PlacesQuarry.bin",std::ios::binary|std::ios::ate);
        if(!file)return false;
        const auto bytes=file.tellg();
        file.seekg(0);
        char sig[8];uint32_t n;
        if(!file.read(sig,8)||std::memcmp(sig,"OSQPROP1",8)||
           !file.read(reinterpret_cast<char*>(&n),4)||!n||n>65000||
           bytes!=std::streamoff(12+uint64_t(n)*sizeof(QuarryProp)))return false;
        std::vector<QuarryProp> stage(n);
        if(!file.read(reinterpret_cast<char*>(stage.data()),n*sizeof(QuarryProp)))return false;
        std::vector<Cell> pages;
        std::pair<int,int> last{-2000,-2000};
        for(size_t i=0;i<stage.size();++i){
            auto& p=stage[i];
            if(!gb::contains(p.x,p.y)||!std::isfinite(p.x+p.y+p.bearing+p.width+p.length+p.height)||
               !(p.width>.8f&&p.width<26.f&&p.length>.8f&&p.length<31.f&&p.height>.19f&&p.height<14.f)||
               std::abs(p.bearing)>3.15f||p.kind>Debris||p.stone>160||p.stone%32||p.reserved)return false;
            const int x=int(std::floor(p.x/scale)),y=int(std::floor(p.y/scale));
            const std::pair<int,int> key{y,x};
            if(key<last)return false;
            if(key!=last)pages.push_back({x,y,i,i+1});
            else pages.back().last=i+1;
            last=key;
        }
        props.swap(stage);cells.swap(pages);
        return true;
    }
    void draw(Scene& s,double seconds,const Clock& time,double zoom,Puffs& puffs)const{
        if(cells.empty()||s.cam.sun.z<-.032)return;
        constexpr double reach=1950.;
        const V eye=vector(s.cam.eye);
        const int west=int(std::floor((eye.x-reach)/scale)),east=int(std::floor((eye.x+reach)/scale));
        const int south=int(std::floor((eye.y-reach)/scale)),north=int(std::floor((eye.y+reach)/scale));
        struct Visible{const QuarryProp* prop;double apparent,priority;};
        std::array<Visible,168> visible{};
        size_t count=0;
        const auto nearer=[](const Visible& a,const Visible& b){return a.priority<b.priority;};
        auto keep=[&](Visible v){
            if(count==visible.size()){
                if(!nearer(v,visible[0]))return;
                std::pop_heap(visible.begin(),visible.begin()+count,nearer);
                visible[count-1]=v;
            }else visible[count++]=v;
            std::push_heap(visible.begin(),visible.begin()+count,nearer);
        };
        for(int j=south;j<=north;++j){
            auto row=std::lower_bound(cells.begin(),cells.end(),std::pair<int,int>{j,west},
                [](const Cell& a,const auto& b){return std::pair<int,int>{a.y,a.x}<b;});
            for(;row!=cells.end()&&row->y==j&&row->x<=east;++row)
                for(size_t i=row->first;i<row->last;++i){
                    const auto& p=props[i];
                    const V at{p.x,p.y,0.};
                    if(std::hypot(p.x-eye.x,p.y-eye.y)>reach||!s.land.within(p.x,p.y)||!openGround(s,at,true))continue;
                    const V centre=onGround(s,at+vertical*(p.height*.52));
                    const double apparent=(centre-eye).length()*zoom;
                    const double max=(p.kind==RockLip||p.kind==Debris)?840.:p.kind==Spoil||p.kind==Stock?1440.:1240.;
                    if(apparent>max||!sphere(s,centre,p.width+p.height+3.))continue;
                    const double priority=apparent*((p.kind==RockLip||p.kind==Debris)?1.25:1.);
                    keep({&p,apparent,priority});
                }
        }
        std::sort_heap(visible.begin(),visible.begin()+count,nearer);
        const size_t begin=s.moving.size();
        const double t=time.hour>=7.15&&time.hour<17.30&&time.weekday<6?seconds:0.;
        for(size_t i=0;i<count&&s.moving.size()-begin<57500;++i){
            const auto& hit=visible[i];
            const auto& p=*hit.prop;
            const double apparent=hit.apparent;
            switch(p.kind){
                case RockLip:rockLip(s,p,apparent);break;
                case Spoil:spoil(s,p,apparent,false);break;
                case Stock:spoil(s,p,apparent,true);break;
                case Conveyor:stacker(s,p,t,apparent,puffs);break;
                case Drill:drillRig(s,p,t,apparent);break;
                case Debris:debris(s,p,apparent);break;
                case ServiceGear:{
                    Site site{};site.seed=p.seed;site.length=p.width>5.5?1.31f:1.14f;
                    Travel paused{{p.x,p.y,0.},p.bearing,.06,0.,.0,(p.seed&1u)!=0};
                    hauler(s,site,paused,apparent<170.?1:0);
                    break;
                }
            }
        }
    }
};
} // namespace activity::places
