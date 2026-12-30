#pragma once
// Included at global scope after reach::forHouses. All inputs belong to
// the immutable survey on this page. No extra disk IO or cross-page state.
#include "AtlasStreetIndex.hpp"
namespace xcgardens {
using ridge::XY;
using ridge::grain;

inline bool domestic(const ridge::House& h){
    return (h.use==0||h.use==7)&&h.l>=(h.fit?3.5f:6.25f)&&h.w>=4.1f&&h.w<16.2f&&h.l<99.f;
}
inline int road(const reach::Page& t,XY p){
    return t.source[reach::texels+t.cell(p.x,p.y)];
}
// Shoot from the actual wall. Distinguish paved streets, lanes and access
// roads from lighter footpaths, car parks, runway paint and the railway.
// Fractional road-edge pixels are common at this resolution.
inline float approach(const reach::Page& t,XY p,XY axis){
    for(float d=.85f;d<=22.9f;d+=1.35f){
        XY q=p+axis*d;
        if(q.x<t.x-6||q.y<t.y-6||q.x>t.x+606||q.y>t.y+606)break;
        int i=t.cell(q.x,q.y),k=t.source[reach::texels+i];
        if(k==155||k==206||k==246){
            float edge=d;
            while(edge>1.f&&d-edge<2.4f&&road(t,p+axis*(edge-.41f))>62)edge-=.41f;
            return edge;
        }
        if(k==138||k==104||k==44||k==210||k==225||t.source[i]<139)break;
        if(d>4.5f&&!t.built.empty()&&t.built[i].roof>42)break;
    }
    return 100.f;
}
inline void inferFacing(ridge::House& h,const reach::Page& t,const reach::Entry& entry){
    bool house=domestic(h);
    bool shop=h.fit&&h.use==3&&h.l>=4.5f&&h.l<26.f&&h.w>=3.68f&&h.w<13.75f;
    // Long low ranges, blocks of flats and campus wings have a single
    // main door too. Only turn the wall normal, never move the ridge.
    bool premises=h.fit&&!(h.fit&4)&&h.use==3&&(h.fabric==8||h.fabric==16||h.fabric==17)&&
        h.l>=5.85f&&h.l<81.f&&h.w>=4.1f&&h.w<43.f;
    bool trade=h.survey.trade()!=0;
    if((!entry.tier&&!h.fit)||t.core||(!house&&!shop&&!trade&&!premises))return;
    if(trade&&h.survey.entrance()){
        int side=h.survey.entrance();
        if(side==2)h.reverse();
        if(side>=3)h.entryEnd=side==3?-1:1;
        h.doorFraction=h.survey.location();
        return;
    }
    // The same 180 degree rotation on both passes keeps the footprint,
    // ridge and dormers in register with the doors and entry canopies.
    auto measure=[&](XY axis){
        XY e=h.p+axis*(h.w*.5f);
        float d=approach(t,e,axis);
        if(h.l>9.f){
            XY offset=h.u*(.31f*h.l);
            d=std::min({d,.47f+approach(t,e+offset,axis),.47f+approach(t,e-offset,axis)});
        }
        return d;
    };
    auto left=h.u.left();
    float ahead=measure(left*(-1.f)),back=measure(left);
    bool flip=back<ahead;
    bool testEnd=h.fit&&!(h.fit&4)&&h.w>=3.68f&&h.l<(trade?39.9f:30.f);
    auto endGap=[&](float sign){
        if(!testEnd||h.party(sign))return 100.f;
        XY direction=h.u*sign;
        XY wall=h.p+direction*(.5f*h.l);
        float near=approach(t,wall,direction);
        if(near>12.9f)return 100.f;
        // A street beyond a hedge is possible. A street seen along one
        // ray at a corner is poor evidence of a gable-fronted house.
        XY q=left*(h.w*.267f);
        float l=approach(t,wall+q,direction),r=approach(t,wall-q,direction);
        float second=std::min(l,r);
        if(second>near+4.1f)return 100.f;
        return .65f*near+.35f*second+(std::max(l,r)>near+4.4f?1.41f:0.f);
    };
    float neg=endGap(-1.f),pos=endGap(1.f);
    bool gateAtFront=false;
    if(h.fit&&t.plots&&(h.l<35.f||premises)){
        const auto& src=*t.plots;
        auto markers=[&](int start,int n,float range,auto visit){
            src.within(start,n,h.p.x-t.x,h.p.y-t.y,range,[&](reach::PlotInfo::Mark v){
                XY d={t.x-h.p.x+.1f*(int(v.x)-300),t.y-h.p.y+.1f*(int(v.y)-300)};
                visit(d.dot(h.u),d.dot(left));
            });
        };
        float best=1.e6f,where=0,side=0;
        int8_t edge=0;
        markers(src.drives,src.doors,.51f*(h.l+h.w)+1.7f,[&](float along,float offset){
            float gap=std::abs(std::abs(offset)-.5f*h.w);
            if(std::abs(along)<=.5f*h.l-.31f&&gap<=1.34f){
                float street=offset>0?back:ahead;
                float cost=gap+.017f*std::min(23.f,street)+.037f*std::abs(along);
                if(cost<best){best=cost;where=along;side=offset;edge=0;}
            }
            if(testEnd&&std::abs(offset)<.5f*h.w-.36f&&!h.party(along)){
                float gap=std::abs(std::abs(along)-.5f*h.l);
                float street=along>0?pos:neg;
                float cost=gap+.017f*std::min(23.f,street)+.037f*std::abs(offset)+.012f;
                if(gap<1.19f&&cost<best){
                    best=cost;edge=along<0?-1:1;where=edge*offset;
                }
            }
        });
        if(best<10.f){
            // Snap to an actual window bay. This remains the same door
            // in both mesh passes, the path, the hood and the shadow.
            if(edge){h.entryEnd=edge;h.doorFraction=where/h.w;return;}
            flip=side>0;
            h.doorFraction=where/h.l;
        }else if(std::min(ahead,back)>6.f||std::abs(ahead-back)<2.17f){
            // A nearby gate is evidence for which side faces the street
            // only when the street measurements are ambiguous.
            markers(src.drives+src.doors,src.gates,.5f*h.l+17.f,[&](float along,float offset){
                float gap=std::abs(offset)-.5f*h.w;
                if(gap<1.1f||gap>10.2f||std::abs(along)>.46f*h.l)return;
                float cost=gap+.45f*std::abs(along);
                if(cost<best){best=cost;flip=offset>0;gateAtFront=cost<7.5f;}
            });
        }
    }
    float gap=std::min(neg,pos);
    if(!h.hasEntrance()&&!gateAtFront&&gap<(h.row()?8.4f:11.5f)&&gap+(h.row()?3.9f:2.14f)<std::min(ahead,back)){
        h.entryEnd=neg<pos?-1:1;
        return;
    }
    if(flip)h.reverse();
}

inline void orient(ridge::House& h,const reach::Page& t,const reach::Entry& entry){
    if(!t.core&&(h.garageLink()||h.use==1||h.fabric==15)&&!h.survey.trade()){
        // The ridge is fixed. Look for a service road along the length
        // of the shed and favour a clear face over the back of a yard.
        auto access=[&](XY d){
            float cost=0;
            for(float s:{-.33f,0.f,.33f}){
                XY wall=h.p+d*(.5f*h.w)+h.u*(s*h.l);
                float q=approach(t,wall,d);
                cost+=std::min(27.f,q);
                for(float r:{1.5f,4.25f}){
                    auto p=wall+d*r;
                    if(p.x<t.x||p.y<t.y||p.x>=t.x+600||p.y>=t.y+600)continue;
                    if(t.fronts.inWall(h.p.x-t.x,h.p.y-t.y,p.x-t.x,p.y-t.y,.43f))cost+=18.f;
                }
            }
            return cost;
        };
        if(access(h.u.left())+.2f<access(h.u.left()*-1.f))h.reverse();
        return;
    }
    inferFacing(h,t,entry);
    if(!h.fit||t.core||h.hasEntrance()||(h.fit&4)||h.l>=35.f||h.w>=16.2f||
       (!h.survey.trade()&&!domestic(h)&&(h.use!=3||h.l<4.5f||h.w<3.68f)))return;
    const auto& cells=t.fronts;
    auto local=XY{h.p.x-t.x,h.p.y-t.y};
    auto test=[&](ridge::House& trial){
        ridge::Roof roof(trial);
        XY u=trial.endAccess()?trial.u.left()*float(trial.entryEnd):trial.u;
        XY normal=u.left()*-1.f;
        float width=trial.endAccess()?trial.w:trial.l;
        float depth=trial.endAccess()?trial.l:trial.w;
        int n=roof.facadeBays(trial,1),chosen=roof.doorBay(trial,1,0,n);
        auto open=[&](int i){
            XY p=local+normal*(.5f*depth)+u*(width*((i+.5f)/n-.5f));
            auto blocked=[&](float d,float extra){
                auto q=p+normal*d;
                return cells.inWall(local.x,local.y,q.x,q.y,extra);
            };
            return !blocked(.09f,.398f)&&!blocked(.64f,.521f)&&!blocked(1.08f,.324f);
        };
        if(open(chosen))return true;
        for(int hop=1;hop<n;++hop){
            for(int k:{chosen-hop,chosen+hop}){
                if(k<0||k>=n||!open(k))continue;
                trial.entryBay=int8_t(k);return true;
            }
        }
        return false;
    };
    if(test(h))return;
    // An annex across the whole front can obscure every available bay.
    // Try another exposed wall. Do not open a door onto a party wall.
    auto alt=h;
    if(h.endAccess()){
        alt.entryEnd=0;
        XY d=alt.u.left();
        if(approach(t,h.p+d*(.5f*h.w),d)<approach(t,h.p-d*(.5f*h.w),d*-1.f))alt.reverse();
        if(test(alt)){h=alt;return;}
    }
    auto broad=alt;
    for(int sign:{-1,1}){
        if(h.party(sign)||h.entryEnd==sign||h.w<3.81f)continue;
        XY normal=h.u*float(sign);
        if(approach(t,h.p+normal*(.5f*h.l),normal)>13.61f)continue;
        alt=h;alt.entryEnd=int8_t(sign);
        if(test(alt)){h=alt;return;}
    }
    broad.reverse();
    if(test(broad)){h=broad;return;}
    h.entryEnd=0;h.noStep=true;
}

#include "XCGardensSurface.hpp"

struct Results {
    int kerbPaths=0,extraDivisions=0,sharedFronts=0,sharedMeasured=0;
    int backSpace=0,backEligible=0,backTests=0,backGardens=0,recovered=0,gardenPaths=0,beds=0,outhouses=0;
    int units=0,drives=0,paths=0,cars=0,lawn=0,patios=0,divisions=0,plants=0,gates=0,courts=0,frontages=0,walls=0;
    int mappedDrives=0,mappedDoors=0,gableDoors=0,mappedGates=0,mappedTrees=0,joins=0;
    int parishWalls=0,markerStones=0,kiosks=0,postboxes=0;
    int premises=0,landings=0,connections=0,flanks=0;
    int pads=0,aprons=0,alleys=0,sideGates=0,shortWalks=0,shops=0,pavedShops=0,highStreet=0;
    int greenEnds=0,dividers=0,measuredEnds=0,backEnds=0,tracedBacks=0,coaches=0,stalls=0;
};
struct Lot {
    XY centre,u;
    float width,depth,door;
    uint32_t seed;
    // Save the actual kerb connection while laying out garden surfaces.
    float edge=0,offset=0,radius=0,corner=0;
    bool active=false;
    float rear=0;
};
struct Designer {
    const reach::Page& t;
    const Land& land;
    const reach::Entry& entry;
    Mesh& dst;
    size_t limit;
    xc::places::Cell exclusions;
    bool field;
    int plantLimit,carLimit;
    // One bit per square metre (~44 KiB transiently). The interpolated
    // 5 m blocker extends several metres through a genuine doorway. Use
    // the actual oriented plans for property edges within this page.
    std::vector<uint64_t> reserved,planted,access;
    Mesh unused;
    Results count;
#ifdef ATLAS_TRACE_ACCESS
    void (*visit)(const Designer&,const Lot&)=nullptr;
#endif

    Designer(const reach::Page& p,const Land& l,const reach::Entry& e,Mesh& m):
        t(p),land(l),entry(e),dst(m),
        limit(m.size()+3*(e.tier==3?20500:e.tier==2?11300:6700)),
        exclusions(xc::places::cell(l,p.x,p.y)),
        field(airdrome::tile(p.x,p.y)),
        plantLimit(e.tier==3?570:e.tier==2?325:205),carLimit(e.tier==3?31:e.tier==2?19:11){}
    bool inside(XY p,float margin=.77f)const{
        return p.x>t.x+margin&&p.y>t.y+margin&&p.x<t.x+600-margin&&p.y<t.y+600-margin;
    }
    bool airside(XY p)const{
        // A 600 m page can include both a village and the southern edge
        // of an aerodrome. Suppress optional landmarks by position.
        return field&&(airdrome::club(p.x,p.y)||airdrome::onStand(p.x,p.y)||airdrome::keepClear(p.x,p.y));
    }
    int cover(XY p)const{
        int col=2+int((p.x-t.x)/5),row=2+int((p.y-t.y)/5);
        int old=t.source[3*reach::texels+124*row+col];
        if((old&64)&&!(old&128))return old;
        if(!inside(p,2.2f))return old;
        // A coarse 5 m building return often extends over the garden.
        // Actual plans have already been marked in reserved. Only replace
        // the canopy test here, retaining all mapped obstacles in free().
        if(t.native){
            int k=t.native->blocker(int(p.x-t.x-.5f),int(p.y-t.y-.5f));
            if(k>=0)return std::min(63,(k+2)/4);
        }
        if((old&128)&&t.dwelling&&inside(p,6.f)){
            if(!t.built.empty()&&t.built[t.cell(p.x,p.y)].roof>87)return 64;
            return 0;
        }
        return old;
    }
    bool free(XY p,bool hard=false,bool parking=false)const{
        if(!inside(p)||t.pitches.occupied(p.x,p.y,parking?1.19f:.834f)||
           exclusions.covers(p.x,p.y,xc::places::Vegetation|xc::places::Solid,.31f))return false;
        auto i=t.cell(p.x,p.y);
        int use=t.plotKind(i);
        if((use>=3&&use!=9&&!(parking&&use==10))||t.source[i]<146||t.source[2*reach::texels+i]||(t.pasture[i]&255)||
           (t.source[reach::texels+i]>12&&!(parking&&use==10&&t.source[reach::texels+i]==138)))return false;
        int bit=600*int(p.y-t.y)+int(p.x-t.x);
        if(!reserved.empty()&&(reserved[bit/64]&(uint64_t{1}<<(bit%64))))return false;
        if(hard&&!planted.empty()&&(planted[bit/64]&(uint64_t{1}<<(bit%64))))return false;
        if(!inside(p,8.f)&&!t.built.empty()&&t.built[i].roof>20)return false;
        int obstacle=cover(p);
        if((obstacle>=64&&obstacle<128)||(hard&&obstacle>=13&&obstacle<64))return false;
        return !field||(!airdrome::keepClear(p.x,p.y)&&!airdrome::onStand(p.x,p.y));
    }
    float ground(XY p)const{return groundAt(t,land,p);}
    void reserve(XY p,XY f,float half,float depth,bool path=false){
        if(path&&access.empty())access.resize(600*600/64);
        if(reserved.empty())reserved.resize(600*600/64);
        XY mid=p+f*(.5f*depth),v=f.left();
        float r=.5f*depth;
        float dx=std::abs(f.x)*r+std::abs(v.x)*half;
        float dy=std::abs(f.y)*r+std::abs(v.y)*half;
        int left=std::max(0,int(mid.x-t.x-dx)-1);
        int right=std::min(599,int(mid.x-t.x+dx)+1);
        int low=std::max(0,int(mid.y-t.y-dy)-1);
        int high=std::min(599,int(mid.y-t.y+dy)+1);
        for(int j=low;j<=high;++j)for(int i=left;i<=right;++i){
            XY q={t.x+i+.5f-mid.x,t.y+j+.5f-mid.y};
            int bit=j*600+i;
            if(std::abs(v.dot(q))<half+.20f&&std::abs(f.dot(q))<r+.20f){
                auto value=uint64_t{1}<<(bit%64);
                reserved[bit/64]|=value;
                if(path)access[bit/64]|=value;
            }
        }
    }
    // Probe the full strip width, including corners. Shorten lawns or
    // terraces at an obstacle. A drive must be clear through to the road.
    float clear(XY start,XY f,float half,float length,bool hard)const{
        int n=std::max(1,int(std::ceil((2*half-.21f)/1.55f)));
        auto v=f.left()*(half-.1f);
        float z=ground(start);
        if(!inside(start+v)||!inside(start-v))return 0;
        float d0=0;
        for(float d=1.22f;;d+=1.29f){
            float u=std::min(d,length);
            XY mid=start+f*u;
            for(int i=0;i<=n;++i){
                auto p=mid+v*(2.f*i/n-1.f);
                if(!free(p,hard))return d0;
            }
            float h=ground(mid);
            if(std::abs(h-z)>.34f+.19f*(u-d0))return d0;
            if(u>=length)return length;
            z=h;d0=u;
        }
    }
    void plant(XY p,float h,uint32_t key){
        if(count.plants>=plantLimit||dst.size()>=limit||!free(p)||cover(p)>=3||!inside(p,1.f+.69f*h))return;
        if(t.paving.near(p.x-t.x,p.y-t.y,std::clamp(.52f*h,.38f,.97f)))return;
        if(!t.fronts.foliage(p.x-t.x,p.y-t.y,std::clamp(.46f*h+.18f,.38f,1.34f)))return;
        int bit=600*int(p.y-t.y)+int(p.x-t.x);
        if(planted.empty())planted.resize(600*600/64);
        if(planted[bit/64]&(uint64_t{1}<<(bit%64)))return;
        if(xcfootways::near(t,entry,p,.45f))return;
        planted[bit/64]|=uint64_t{1}<<(bit%64);
        size_t start=dst.size();
        if(h<1.85f)shrub(p,h,key);
        else grove::plant(dst,unused,key,{p.x,p.y,ground(p)-.15f},h+.15f,h<2.f?1.28f:.91f,false,.99f,.14f);
        // A few bushes carry warm new leaves as in the core streets.
        if(h<1.95f&&grain(key+31)<.145f)for(size_t j=start;j<dst.size();++j){
            Vec3& c=dst[j].c;
            c={1.22f*c.x,1.06f*c.y,.83f*c.z};
        }
        ++count.plants;
    }
    void shrub(XY p,float h,uint32_t key);
    void bays();
    void pads();
    void park(XY p,XY f,uint32_t key,bool parking=false){
        if(count.cars>=carLimit||!inside(p,3.f)||airside(p))return;
        if(xcfootways::near(t,entry,p,2.58f))return;
        float z=ground(p);
        for(float d:{-2.44f,0.f,2.44f})for(float side:{-1.11f,0.f,1.11f}){
            auto q=p+f*d+f.left()*side;
            int obstacle=cover(q);
            if(!free(q,true,parking)||(parking&&t.plotKind(t.cell(q.x,q.y))!=10)||
               (obstacle>=5&&obstacle<128)||std::abs(ground(q)-z)>.31f)return;
        }
        f=f*(grain(key+11)<.46f?1.f:-1.f);
        bool coach=count.coaches<(entry.tier==3?11:entry.tier==2?6:3);
        if(coach)++count.coaches;
        size_t start=dst.size();
        roadVehicle(dst,{p.x,p.y,z},{f.x,f.y,0},grain(key+12)<.24f?1:0,int(grain(key+13)*8),
                    223.,1.,[&](double x,double y){return double(ground({float(x),float(y)})+.034f);},coach);
        if(coach&&dst.size()>start+456)limit+=dst.size()-start-456;
        ++count.cars;
        if(parking){
            ++count.stalls;
            reserve(p-f*2.38f,f,1.08f,4.76f);
        }
    }
    // Give garden panels and walls the same real-world course scale as
    // adjoining buildings. Store the previous normal in the masonry tag.
    void finishSides(size_t first,XY start,XY axis,float lo,int tile,uint32_t seed){
        for(size_t j=first;j<dst.size();j++){
            auto& v=dst[j];XY offset{v.p.x-start.x,v.p.y-start.y};
            auto tag=skylight::masonryTag(tile,v.n.x,v.n.y,v.p.z-lo,true);
            float d=std::abs(v.n.x*axis.x+v.n.y*axis.y)>.7f?offset.dot(axis.left()):offset.dot(axis);
            v.n={grain(seed+31)+d/(tile==ridge::Boards?3.63f:4.725f),
                 grain(seed+34)+(lo-v.p.z)*.213f,float(tag)};
            v.kind=1.5f;
        }
    }
    void yard(XY p,XY f,float width,float length,bool rear,uint32_t key);
    void posts(XY p,XY f,float width,uint32_t key);
    void doorstep(XY p,XY f,uint32_t key);
    void court(const ridge::House& h);
    bool landing(const ridge::House&);
    void flags(const ridge::House&,const xcstreets::Index&);
    float partition(XY p,XY f,float length,float width,uint32_t key);
    bool masonry(XY p,XY f,float length,uint32_t key);
    void verge(XY wall,XY f,float low,float high,float depth,uint32_t key);
    bool atDrive(XY p)const{
        if(access.empty()||!inside(p,0))return false;
        int bit=600*int(p.y-t.y)+int(p.x-t.x);
        return access[bit/64]&(uint64_t{1}<<(bit%64));
    }
    void parishes();
    void grounds();
    void lines();
    float rearLimit(const Lot&)const;
    void returnEdge(XY,XY,float,float,uint32_t,bool);
    struct Garden {
        XY p,f;
        float half,depth,patio;
        uint32_t seed;
    };
    void finishGarden(const Garden&);
    void storeShed(XY,XY,float,float,float,uint32_t);
    size_t extraGarden=0;
    void divide(const Lot&);
    void lineOfFronts(const std::vector<Lot>&);
    void frontage(uint32_t,XY,XY,float,bool,float);
    bool turn(Lot&,XY,XY,XY,float&);
    void threshold(const Lot&,XY,XY,bool);
    void alley(const Lot&);
    void shortWalk(Lot&,XY,XY,float&,bool measured=false,bool pavement=false);
    void finalBoundary(const Lot&);
    void gather(std::vector<Lot>&,std::vector<ridge::House>&,std::vector<ridge::House>&,std::vector<ridge::House>&);
    void edgePaths(std::vector<Lot>&);
    void connect(Lot& plot);
    void arrange(const Lot& plot);
    void run();
};

#include "AtlasBoundaries.hpp"
#include "AtlasGrounds.hpp"
#include "AtlasCourts.hpp"
#include "AtlasShopPaving.hpp"
#include "AtlasForecourts.hpp"
#include "AtlasParish.hpp"
#include "AtlasEntrances.hpp"
#include "AtlasSidePaths.hpp"
#include "AtlasWalls.hpp"
#include "AtlasNextDoor.hpp"
#include "AtlasBacks.hpp"
#include "AtlasKitchenGardens.hpp"
#include "XCGardensPlots.hpp"

inline void draw(reach::Page& t,const Land& land,const reach::Entry& entry,bool detail,Mesh& dst){
    if(detail&&entry.tier&&!t.core&&(t.source.size()>reach::planOffset||!t.paths.empty()))
        Designer(t,land,entry,dst).run();
}
} // namespace xcgardens
