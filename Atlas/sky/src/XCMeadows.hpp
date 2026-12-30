#pragma once
// Included after the surveys in ReachBuild.hpp. Margin positions come
// from the pasture survey. Planting and tyre wear are interpretations.
#include <array>

namespace xcmeadows {
using ridge::XY;
using ridge::grain;
using ridge::scaled;
constexpr int side=reach::side;
struct Counts {
    int arable=0,turf=0,groups=0,heads=0,sprays=0,clods=0;
    int banks=0,bankTriangles=0,damp=0,paths=0,slopes=0,fringe=0,umbels=0,raised=0;
    float metres=0,drainLength=0;
    int drains=0,rushes=0,drainTriangles=0;
    int classes[5]{},sheltered=0,blooms=0,ears=0,scatter=0,low=0;
};
struct Node {
    XY p;
    float rim,rate,heat,light,z,cut;
    int tag;
    bool open;
};
struct Station {
    XY p;
    unsigned seed;
    uint8_t tag;
    float heat;
};
struct Border {
    const reach::Page& t;
    const Land& land;
    const reach::Entry& e;
    Mesh& dst;
    Counts count{};
    const bool club;
    size_t cap;
    std::array<Station,192> sites;
    int used=0,offers=0;
    float growth[11][11];
    std::array<uint8_t,30*30> paths{};
    // Keep a small page index for the repeated plant checks. Include
    // the same supported continuation at an isolated end as FieldLife.
    struct Clearance {XY start,d;float scale,radius;};
    struct Reference {int item,next;};
    std::array<int,30*30> first{};
    std::vector<Clearance> trails;
    std::vector<Reference> links;
    void pathsAt(){
        if(!xcfootways::readable(t,e))return;
        xcfootways::Surface ground{t,land,club};
        XY origin{float(t.x),float(t.y)};
        for(unsigned i=0;i<e.footways.size;i+=sizeof(xcfootways::Record)){
            xcfootways::Record r;std::memcpy(&r,e.footways.data+i,sizeof r);
            bool path=r.kind>=xcfootways::Foot;
            if(r.kind<=xcfootways::Chicane){r.u=r.x;r.v=r.y;}
            XY a{r.x*.01f,r.y*.01f},b{r.u*.01f,r.v*.01f};
            int index=int(trails.size());
            if(path){
                XY d=b-a;
                float l=d.length();
                if((r.style&192)==192&&l>=.21f){
                    XY v=d*(1.f/l);
                    auto extend=[&](XY& p,XY out){
                        XY q=p+origin;
                        if(xcfootways::extend(ground,&e,q,out,l)>0)p=q-origin;
                    };
                    if(r.start==126)extend(a,v*(-1.f));
                    if(r.end==126)extend(b,v);
                    d=b-a;
                }
                float w=std::max(.5f*xcfootways::width(r),xcfootways::tread(r));
                trails.push_back({a,d,1.f/std::max(.001f,d.dot(d)),w});
            }
            auto bin=[](float x){return std::clamp(int(x/20.f),0,29);};
            int l=bin(std::min(a.x,b.x)-9),b0=bin(std::min(a.y,b.y)-9);
            int h=bin(std::max(a.x,b.x)+9),w=bin(std::max(a.y,b.y)+9);
            for(int j=b0;j<=w;++j)for(int m=l;m<=h;++m){
                int key=j*30+m;
                paths[key]|=path?1:2;
                if(path){
                    links.push_back({index,first[key]});
                    first[key]=int(links.size());
                }
            }
        }
    }
    // Reserve both the complete tread and a strip for its own low
    // vegetation. For plants the extra radius includes leaning tips.
    bool closeToPath(XY p,float radius)const{
        if(trails.empty())return false;
        p=p-XY{float(t.x),float(t.y)};
        int i=std::clamp(int(p.x)/20,0,29),j=std::clamp(int(p.y)/20,0,29);
        for(int k=first[i+30*j];k;k=links[k-1].next){
            auto& a=trails[links[k-1].item];
            XY d=p-a.start;
            d=d-a.d*std::clamp(d.dot(a.d)*a.scale,0.f,1.f);
            float w=a.radius+radius;
            if(d.dot(d)<=w*w)return true;
        }
        return false;
    }
    bool overTrail(XY p,float radius)const{return closeToPath(p,radius+.58f);}
    Border(const reach::Page& page,const Land& l,const reach::Entry& entry,Mesh& m):
        t(page),land(l),e(entry),dst(m),club(airdrome::tile(t.x,t.y)),
        cap(m.size()+3*(entry.tier==3?9300:entry.tier==2?5800:3400)){}
    bool valid(int k)const{
        auto q=t.map[k];
        return (q&255)>=153&&!(q&0xe000ff00u)&&((q>>16)&255)<10&&
            (t.built.empty()||(!t.built[k].roof&&t.built[k].surface==128));
    }
    bool fieldClear(XY p)const{
        return !club||(!airdrome::keepClear(p.x,p.y)&&!airdrome::onStand(p.x,p.y)&&
                       !airdrome::mown(p.x,p.y)&&!airdrome::paved(p.x,p.y));
    }
    // A 60 m variation in management. The pattern remains in place
    // across survey pages. Increase continuity in busy places by keeping
    // more of the lighter patches, without shifting existing clumps.
    float growthAt(int i,int j)const{
        int x=std::min(i/12,9),y=std::min(j/12,9);
        float f=elements::ease((i-12*x)/12.f),g=elements::ease((j-12*y)/12.f);
        auto row=[&](int y){return growth[y][x]*(1.f-f)+growth[y][x+1]*f;};
        float v=(1.f-g)*row(y)+g*row(y+1);
        float cut=e.tier==3?.053f:e.tier==2?.456f:.632f;
        // Match across tiers where a field happens to change priority.
        float edge=std::min({i,j,120-i,120-j});
        float threshold=.439f+(cut-.439f)*elements::ease(edge/6.f);
        return elements::ease((v-threshold)*4.8f);
    }
    void offer(XY p,int tag,float heat,unsigned seed){
        // Keep stem budgets independent of whether a particular strip
        // occurs at the northern or the southern end of a busy page.
        int n=e.tier==3?192:e.tier==2?102:55;
        int i=offers<n?offers:int((seed>>9)%unsigned(offers+1));
        ++offers;
        if(i<n){
            sites[i]={p,seed,uint8_t(tag),heat};
            used=std::min(offers,n);
        }
    }
    // Sample the original two-metre cells at matching signed offsets
    // from each terrain vertex. The 2 m image is staggered by a metre
    // on alternate lattice rows and columns. Average 16 samples and
    // measure the normal of the smoothed inward-distance contour.
    void contour(Node& n,int i,int j,int k){
        int a=i&1,b=j&1;
        auto d=[&](int offset){
            auto f=t.pasture[k+offset];
            return (f&255)==n.tag?float(f>>8):-1.6f;
        };
        float west=0,east=0;
        auto row=[&](int y,float weight){
            int offset=y*side;
            float left=d(offset-3),right=d(offset+2+a);
            west+=weight*left;east+=weight*right;
            return .2f*(left+right)+.3f*(d(offset-1)+d(offset+a));
        };
        float south=row(-3,.2f),north=row(2+b,.2f);
        float mean=.2f*(south+north)+.3f*(row(-1,.3f)+row(b,.3f));
        float dx=(east-west)/(10+2*a),dy=(north-south)/(10+2*b);
        // Avoid parallel wheel marks where no machine can turn. Short
        // grass remains on the sharp corner or sliver between two cuts.
        float room=elements::ease((dx*dx+dy*dy-.32f)*1.92f);
        n.rate*=.35f+.65f*room;
        n.rim=std::clamp(mean+.12f*(n.rim-mean),.1f,31.f);
        // Fade before a rejected neighbouring face. On a planted bank
        // a clipped line ending exactly on a grid edge looks like paving.
        int l=a-3,r=a+2,u=(b+2)*side,v=(b-3)*side;
        if(!valid(k+l)||!valid(k+r)||!valid(k+u)||!valid(k+v)||
           !valid(k+u+l)||!valid(k+v+r))n.rate*=.075f;
    }
    void sample(Node& n,int i,int j){
        const int x=5*i,y=5*j;
        const int k=4+x/2+side*(4+y/2);
        int value=t.pasture[k],d=value>>8;
        n.p={float(t.x+x),float(t.y+y)};
        n.rim=float(d);
        n.cut=0;
        n.tag=value&255;
        n.open=valid(k);
        n.rate=0;
        n.z=-500.f;
        if(!n.open||n.tag<32||n.tag>=192||d>16)return;
        // A lattice vertex coincides with one, two or four sample centres.
        // Only interpolate distances belonging to the same parcel class.
        auto rim=[&](int m){int q=t.pasture[m];return (q&255)==n.tag?q>>8:0;};
        if(!(i&1))n.rim=.5f*(d+rim(k-1));
        if(!(j&1))n.rim=.5f*(n.rim+(i&1?float(rim(k-side)):.5f*(rim(k-side)+rim(k-side-1))));
        float amount=growthAt(i,j);
        if(amount<=.01f)return;
        if(!fieldClear(n.p)){n.open=false;return;}
        auto seed=grove::hashAt(t.x+x,t.y+y)^0x1894bac1u;
        int knd=n.tag>>5;
        // Class and drill direction are constant across survey tiles.
        // The cultivation plane combines observed May/July contrast,
        // canopy shelter and the bake's small-scale soil variation.
        float ripeness=knd==1?.15f:knd==2?.25f:knd==3?.40f:knd==4?.72f:.63f;
        float dryness=ripeness+.38f*(grain(n.tag*2713u+91u)-.5f)
                        +.18f*(grain(seed+714u)-.5f);
        float anomaly=t.cultivation.empty()?0.f:(t.cultivation[k]-128.f)/64.f;
        n.heat=std::clamp(dryness+.34f*anomaly,0.f,1.f);
        n.light=std::clamp(.922f+.144f*anomaly+.126f*grain(seed+175u),.69f,1.21f);
        n.rate=amount*(.72f+.27f*grain(n.tag*3811u+17u));
        contour(n,i,j,k);
        if(i&&j&&i<120&&j<120&&d>=2&&d<=(knd==4?10:5)&&
           grain(seed+21)<amount*.56f)offer(n.p,n.tag,n.heat,seed);
    }
    // Every 5 m face is coplanar with its parent in the terrain, including
    // the 10 m inland lattice. Cache heights only for accepted triangles.
    Vertex point(Node& n,int tag,int material){
        if(n.z< -400.f)n.z=xcgardens::groundAt(t,land,n.p)+.024f;
        float distance=0,presence=0;
        Vec3 colour{.38f,.416f,.228f};
        if(n.tag==tag){
            distance=n.rim;presence=n.rate;
            if(presence>0){
                float h=n.heat;
                colour=scaled({.271f+.326f*h,.375f+.136f*h,.154f+.141f*h},n.light);
            }
        }
        return {{n.p.x,n.p.y,n.z},{distance,2.f*tag+presence,float(material)},colour,1.75f};
    }
    void face(Node& a,Node& b,Node& c,int k){
        if(std::max({a.rate,b.rate,c.rate})<.11f||!a.open||!b.open||!c.open)return;
        auto f=t.pasture[k];
        int tag=f&255;
        if(tag<32||tag>=192||!valid(k))return;
        bool tilled=tag>=96&&tag<160;
        if((f>>8)>(tilled?11:8))return;
        auto distance=[&](const Node& n){return n.tag==tag?n.rim:0.f;};
        float da=distance(a),db=distance(b),dc=distance(c);
        if(std::min({da,db,dc})>(tilled?8.74f:5.55f)||std::max({da,db,dc})<1.8f)return;
        if((a.tag!=tag||a.rate<.1f)&&(b.tag!=tag||b.rate<.1f)&&(c.tag!=tag||c.rate<.1f))return;
        XY mid=a.p+((b.p-a.p)+(c.p-a.p))*(1.f/3.f);
        if(!fieldClear(mid))return;
        if(overTrail(mid,.34f))return;
        int mat=tilled?20:21;
        auto p=point(a,tag,mat),q=point(b,tag,mat),r=point(c,tag,mat);
        dst.insert(dst.end(),{p,q,r});
        if(tilled)++count.arable;else ++count.turf;
    }
    // Each edge crosses one 5 m terrain square. Collect both crossings
    // of an inward distance contour, preserving its direction so grass
    // and exposed soil stay on the correct side of the field.
    struct Edge {
        XY a,b;
        unsigned seed;
        float weight,heat;
        int tag,material;
    };
    std::vector<Edge> edges;
    void propose(Node& sw,Node& se,Node& ne,Node& nw){
        if(std::max({sw.rate,se.rate,ne.rate,nw.rate})<.018f)return;
        Node* corner[]={&sw,&se,&ne,&nw,&sw};
        // The cut edge undulates coherently inside the surveyed limit.
        // Use the same threshold at both appearances of a shared corner.
        auto width=[](Node& n){
            if(!n.cut)n.cut=2.18f+.68f*grain(938u*n.tag+52u)+.98f*xcwild::patch(n.p,.0183f);
            return n.cut;
        };
        float best=100.f;
        int tag=0;
        for(int i=0;i<4;++i){
            auto& p=*corner[i];
            if(!p.open||p.tag<32||p.tag>=192||p.rim<2.16f||p.rim>11.f||p.rate<=.015f||p.rim<width(p))continue;
            float score=p.rim-.79f*p.rate;
            if(score<best){tag=p.tag;best=score;}
        }
        if(!tag)return;
        auto dist=[&](Node& n){return n.tag==tag?n.rim-width(n):-4.56f;};
        XY a{},b{};int hits=0;
        for(int i=0;i<4;++i){
            auto& p=*corner[i];auto& q=*corner[i+1];
            float x=dist(p),y=dist(q);
            if((x<0)==(y<0))continue;
            (x<0?a:b)=p.p+(q.p-p.p)*(x/(x-y));++hits;
        }
        if(hits!=2)return; // saddle or narrow sliver
        XY mid=(a+b)*.5f;
        float length=(b-a).length();
        if(length<1.03f||mid.x<t.x+2.68f||mid.y<t.y+2.68f||
           mid.x>t.x+597.32f||mid.y>t.y+597.32f)return;
        int pos=t.cell(mid.x,mid.y),crop=t.pasture[pos];
        if((crop&255)!=tag||(crop>>8)>6||!valid(pos)||((t.map[pos]>>16)&255)>4)return;
        XY out=(b-a).left()*(1.f/length);
        auto beyond=mid+out*4.2f;
        auto ahead=mid-out*4.2f;
        int inner=t.pasture[t.cell(ahead.x,ahead.y)];
        if((inner&255)!=tag||(inner>>8)<4)return;
        // The parcel tiling includes narrow residual triangles. Require a
        // sizeable interior across the shoulder, not just a matching cell.
        auto inland=[&](XY p){
            int t0=t.pasture[t.cell(p.x,p.y)];
            return (t0&255)==tag?float(t0>>8):0.f;
        };
        auto field=mid-out*8.f,side=out.left()*4.15f;
        if(inland(field)<6.f||inland(field+side)+inland(field-side)<11.f)return;
        auto water=t.at(beyond.x,beyond.y);
        auto bank=t.at(mid.x+out.x*7.25f,mid.y+out.y*7.25f);
        auto damp=[](unsigned q){return (q&255)<147&&!(q&0x8000ff00u)&&(q>>29)>0;};
        auto trail=[](unsigned q){int k=(q>>8)&255;return k&&k!=44&&k<=74;};
        bool path=paths[int(mid.x-t.x)/20+30*(int(mid.y-t.y)/20)]&1;
        int type=(damp(water)||damp(bank))?23:(trail(water)||trail(bank)||
            (path&&closeToPath(mid,5.6f)))?24:22;
        // Two cultivation polygons often share an open edge. Retain one
        // uninterrupted clump sequence rather than parallel lines in the crop.
        auto neighbour=t.pasture[t.cell(mid.x+out.x*7.4f,mid.y+out.y*7.4f)];
        int facing=neighbour&255;
        if(type==22&&facing>=32&&facing<192){
            if(facing<tag&&facing>=96)return;
            if(tag<96&&facing>=96)return;
            if(tag==facing&&out.x+.71f*out.y<0.f)return;
            if(tag<96&&facing<96&&facing<tag)return;
        }
        // Prefer short runs near measured water/paths. For other edges
        // use coherent zones of taller growth, with gaps at field access.
        float rate=.69f*xcwild::patch(mid,.014f)+.31f*xcwild::patch(mid,.051f);
        float weight=rate+(type==22?0.f:type==23?.14f:.104f)+(tag>=96?.05f:-.055f);
        // Ripe hay and pasture rims shelter longer runs. Frequently cut
        // paddocks keep larger gaps. Key this to the actual parcel.
        float custom=grain(tag*571u+39u);
        weight+=.161f*(custom-.5f)+(tag<64?-.049f:tag<96?.063f:tag>=160?.031f:0.f);
        if(weight<(e.tier==3?.37f:e.tier==2?.484f:.56f))return;
        if(!fieldClear(mid))return;
        unsigned seed=grove::hashAt(int(sw.p.x),int(sw.p.y))^0x54fa154bu;
        float heat=t.cultivation.empty()?.52f:std::clamp((t.cultivation[pos]-74.f)*.009f,.09f,.96f);
        heat=.43f*heat+.37f*xcwild::patch(mid,.022f)+.20f*grain(2713u*tag+91u);
        edges.push_back({a,b,seed,weight,heat,tag,type});
    }
    void install(const Edge& s);
    void verges(){
        if(edges.empty())return;
        size_t n=e.tier==3?253:e.tier==2?111:61;
        if(edges.size()>n){
            std::nth_element(edges.begin(),edges.begin()+n,edges.end(),[](auto& a,auto& b){
                return a.weight==b.weight?a.seed<b.seed:a.weight>b.weight;
            });
            edges.resize(n);
        }
        for(const auto& s:edges){
            if(dst.size()+258>cap)break;
            install(s);
        }
    }
    void channels();
    void herbs(const Station& s);
    void run(){
        if(!e.tier||t.core||!e.turfBytes||t.pasture.empty())return;
        for(int j=0;j<=10;++j)for(int i=0;i<=10;++i)
            growth[j][i]=grain(grove::hashAt(t.x+60*i,t.y+60*j)^0x741c9134u);
        pathsAt();
        Node rows[2][121];
        for(int j=0;j<=120;++j){
            auto row=rows[j&1],prev=rows[1-(j&1)];
            for(int i=0;i<=120;++i)sample(row[i],i,j);
            if(!j)continue;
            int v=(4+(5*j-4)/2)*side+4,w=(4+(5*j-2)/2)*side+4;
            for(int i=0;i<120&&dst.size()<cap;++i){
                if(std::max({prev[i].rate,prev[i+1].rate,row[i].rate,row[i+1].rate})<.11f)continue;
                propose(prev[i],prev[i+1],row[i+1],row[i]);
                face(prev[i],prev[i+1],row[i],v+(5*i+1)/2);
                face(row[i],prev[i+1],row[i+1],w+(5*i+3)/2);
            }
        }
        for(int j=0;j<used&&dst.size()<cap;++j)herbs(sites[j]);
        cap+=3*(e.tier==3?7180:e.tier==2?3590:2030);
        verges();
        cap+=3*(e.tier==3?2020:e.tier==2?1512:1080);
        channels();
    }
};
// Gather pairs of seed-grass sprays along the actual margin normal. The
// woodland atlas has camera-matched lateral and aerial grass projections.
// Wind lever zero pins both lower corners. No tree or collision sites.
inline void Border::herbs(const Station& site){
    unsigned key=site.seed;
    auto roll=[&](unsigned n){return grain(key+n);};
    int k=t.cell(site.p.x,site.p.y),tag=site.tag,kind=tag>>5;
    auto edge=[&](int off){int q=t.pasture[k+off];return (q&255)==tag?float(q>>8):-1.f;};
    XY gradient{edge(2)-edge(-2),edge(2*side)-edge(-2*side)};
    float len=gradient.length();
    if(len<1.05f)return;
    XY v=gradient*(1.f/len),u=v.left()*(-1.f);
    XY centre=site.p+u*((roll(1)-.5f)*3.98f)+v*(1.22f*(roll(2)-.5f));
    auto allowed=[&](XY p){
        if(p.x<t.x+1.4f||p.x>t.x+598.6f||p.y<t.y+1.4f||p.y>t.y+598.6f)return false;
        if(club)for(float x:{-2.5f,2.5f})for(float y:{-2.5f,2.5f})
            if(!fieldClear({p.x+x,p.y+y}))return false;
        int n=t.cell(p.x,p.y);
        int f=t.pasture[n];
        return (f&255)==tag&&(f>>8)>1&&(f>>8)<(kind==4?11:6)&&valid(n)&&
               ((t.map[n]>>16)&255)<4&&fieldClear(p);
    };
    if(!allowed(centre)||overTrail(centre,1.98f)||
       xcfootways::near(t,e,centre,1.95f))return;
    auto base=xcwild::ground(t,land,centre);
    if(base.grade()>.52f)return;
    ++count.groups;
    if(kind==4&&(t.pasture[k]>>8)>4){
        // Smaller throws use the same coverage and soil response as
        // FieldLife's moving close pass. Leave a little broken straw.
        float h=site.heat;
        Vec3 loam{.429f+.118f*h,.359f+.10f*h,.229f+.079f*h};
        auto chip=[&](Vec3 a,Vec3 b,Vec3 tip,Vec3 tint){
            Vec3 n{0,0,.81f};float tag=elements::stalkTag();
            dst.insert(dst.end(),{{a,n,scaled(tint,.765f),tag},{b,n,scaled(tint,.81f),tag},
                                  {tip,n,scaled(tint,1.091f),tag}});
        };
        int pieces=roll(21)<.57f?2:3;
        for(int j=0;j<pieces;++j){
            unsigned d=937u*j;
            auto p=centre+u*(1.52f*(roll(5+d)-.5f))+v*(.86f*(roll(6+d)-.5f));
            if(!allowed(p))continue;
            float z=xcgardens::groundAt(t,land,p);
            float r=.071f+.098f*roll(7+d);
            auto at=[&](float x,float y,float height){
                XY off=u*(r*x)+v*(r*y);
                return Vec3{p.x+off.x,p.y+off.y,z+base.dx*off.x+base.dy*off.y+r*height};
            };
            auto soil=scaled(loam,.82f+.31f*roll(12+d));
            auto tip=at(.13f,.04f,.29f+.29f*roll(8+d));
            Vec3 q[]={at(-1.49f,-.14f,-.13f),at(-.43f,-.73f,-.17f),at(.92f,-.52f,-.11f),
                      at(1.21f,.15f,-.19f),at(-.08f,.79f,-.14f)};
            for(int b=0;b<5;++b)chip(q[b],q[(b+1)%5],tip,scaled(soil,.83f+.26f*roll(d+70+b)));
            if(roll(16+d)>.48f)
                chip(at(-1.72f,.69f,.11f),at(-1.75f,.45f,.12f),at(.59f,1.42f,.16f),{.77f,.644f,.415f});
            ++count.clods;
        }
        return;
    }
    // Uneven heads above a lower seam. The run along a headland follows
    // the crop edge while the secondary spray bends across it.
    float height=(kind==3?.50f:kind==1?.238f:kind==2?.525f:kind==5?.334f:.409f)*
                 (.63f+.77f*roll(12));
    for(int j=0;j<2;++j){
        unsigned d=493u*j;
        auto p=centre+u*((j-.5f)*(.74f+.43f*roll(5+d)))+v*(.46f*(roll(6+d)-.5f));
        if(!allowed(p))continue;
        float z=xcgardens::groundAt(t,land,p);
        float h=height*(.73f+.42f*roll(7+d)),r=h*(.99f+.48f*roll(8+d));
        if(overTrail(p,1.68f*r))continue;
        auto at=[&](XY off,float t){
            return Vec3{p.x+off.x,p.y+off.y,z+base.dx*off.x+base.dy*off.y+t};
        };
        auto card=[&](int b,Vec3 a,Vec3 c,Vec3 g,Vec3 l,float bright){
            int tile=60+b;
            float n=grove::packedNormal(a,g,l);
            float heat=site.heat;
            Vec3 colour=scaled({.70f+.55f*heat,1.07f-.07f*heat,.893f-.13f*heat},bright);
            auto leaf=[&](Vec3 p,float x,float y,float exposure,float lever){
                Vec3 uv{((tile%8)+x)*.125f,((tile/8)+y)*.125f,n};
                return Vertex{p,uv,scaled(colour,exposure),crownTag(lever*h)};
            };
            auto A=leaf(a,.049f,.951f,b==2?.916f:.72f,b==2?.46f:0.f);
            auto B=leaf(c,.951f,.951f,b==2?.945f:.77f,b==2?.37f:0.f);
            auto C=leaf(g,.951f,.049f,1.21f,.89f);
            auto D=leaf(l,.049f,.049f,1.087f,.74f);
            dst.insert(dst.end(),{A,C,D,C,A,B});
        };
        XY cross=u*r+v*(r*(roll(9+d)-.5f)*.86f);
        XY lean=u*(r*.31f)+v*(h*(.67f*roll(10+d)-.385f));
        card(j,at(cross*(-1.f),-.05f),at(cross,-.05f),
             at(cross+lean,h),at(lean-cross,.81f*h),.93f+.19f*roll(11+d));
        card(2,at((u+v*.54f)*(-r),.18f*h),at((u-v*.61f)*r,.31f*h),
             at((u+v*.51f)*r+lean,.48f*h),at((v*.69f-u)*r+lean,.58f*h),1.08f);
        ++count.sprays;
    }
    if(roll(45)>(kind==4?.22f:kind==5?.17f:kind==2?.55f:.38f))return;
    // Mixed beds of little cream or yellow umbels. A few small patches
    // of warm red in the cereal margins, keyed by area rather than stem.
    auto cell=grove::hashAt(int(std::floor(centre.x/34)),int(std::floor(centre.y/34)));
    float family=grain(cell+164u);
    Vec3 petal=kind==3&&family<.12f?Vec3{174,56,39}:family<.46f?
               Vec3{212,174,64}:Vec3{211,212,162};
    int heads=2+int(roll(61)*2.99f);
    for(int j=0;j<heads;++j){
        unsigned d=411u*j;
        XY p=centre+u*(1.74f*(roll(70+d)-.5f))+v*(.76f*(roll(71+d)-.5f));
        if(!allowed(p))continue;
        float z=xcgardens::groundAt(t,land,p);
        float h=height*(.74f+.43f*roll(72+d));
        float r=.037f+.024f*roll(73+d);
        auto root=Vec3{p.x,p.y,z-.025f};
        auto top=p+u*(h*.21f)+v*(h*(roll(74+d)-.53f)*.41f);
        auto pos=[&](float x,float y,float h0){
            XY q=top+u*(r*x)+v*(r*y);
            return Vec3{q.x,q.y,z+h+r*h0};
        };
        auto a=pos(-.97f,-.21f,.12f),b=pos(.08f,-.91f,-.21f),
             c=pos(1.01f,.13f,.19f),w=pos(-.11f,.94f,.34f);
        ridge::triangle(dst,root,pos(.096f,.093f,0),pos(-.12f,-.04f,0),{96,113,41});
        ridge::triangle(dst,a,b,c,petal,.83f,.89f,1.06f);
        ridge::triangle(dst,a,c,w,petal,.83f,1.06f,1.12f);
        ++count.heads;
    }
}

// Low turf shoulders inside the surveyed cultivation limit. These are
// soft grass/root surfaces, with the higher side of the roll restricted
// to a real bank, a change of cross-slope or a mapped drainage channel.
inline void Border::install(const Edge& s){
    XY mid=(s.a+s.b)*.5f;
    float length=(s.b-s.a).length();
    XY f=(s.b-s.a)*(1.f/length),v=f.left()*(-1.f);
    auto roll=[&](unsigned id){return grain(s.seed+id);};
    bool wet=s.material==23,trail=s.material==24,crop=s.tag>=96;
    int kind=s.tag>>5;
    bool grazed=kind==1,meadow=kind==2,cereal=kind==3,cut=kind==4,hay=kind==5;
    auto mask=paths[int(mid.x-t.x)/20+30*(int(mid.y-t.y)/20)];
    bool pathsHere=mask&1,solids=mask&2;
    if((pathsHere&&closeToPath(mid,1.28f))||(solids&&xcfootways::near(t,e,mid,1.38f)))return;
    float vigour=std::clamp(s.weight-(trail?.115f:0.f),.13f,1.f);
    auto ground=[&](XY p){return xcgardens::groundAt(t,land,p);};
    auto soil=[&](XY p){
        if(p.x<t.x+.16f||p.y<t.y+.16f||p.x>t.x+599.84f||p.y>t.y+599.84f)return false;
        int k=t.cell(p.x,p.y),turf=t.pasture[k];
        if((turf&255)!=s.tag||(turf>>8)>7||!valid(k)||!fieldClear(p))return false;
        return ((t.map[k]>>16)&255)<6;
    };
    float w=.39f+.39f*vigour+.142f*roll(1);
    if(trail)w*=.88f;
    for(auto p:{s.a,mid,s.b}){
        if(!soil(p)||!soil(p-v*w)||!soil(p+v*w))return;
        if(pathsHere&&overTrail(p,w+.12f))return;
        if(club)for(float x:{-2.f,2.f})for(float y:{-2.f,2.f})
            if(!fieldClear({p.x+x,p.y+y}))return;
    }
    auto grade=xcwild::ground(t,land,mid);
    if(grade.grade()>.44f)return;
    float cross=grade.dx*v.x+grade.dy*v.y;
    float step=elements::ease((std::abs(cross)-.018f)*9.2f);
    float pockets=xcwild::patch(mid,.046f);
    float habit=.47f*xcwild::patch(mid,.092f)+.53f*vigour;
    bool raised=(wet||(step>.42f&&pockets>.36f)||(trail&&crop&&pockets>.565f));
    if(!crop&&!wet&&step<.48f)raised=false;
    float height=raised?(.043f+.072f*step+(wet?.033f:0))*(.82f+.22f*habit):0.f;
    // Sample the hedge side, deliberately avoiding the cultivation
    // inside the parcel. Heights can include overhanging trees. Reject
    // a built cell so a house is never mistaken for a shelter belt.
    auto cover=[&](float x,float y){
        XY q=mid+f*x-v*y;
        int k=t.cell(q.x,q.y);
        if(!t.built.empty()&&t.built[k].roof)return 0.f;
        return elements::ease((((t.map[k]>>16)&255)*.25f-.47f)*.28f);
    };
    float shelter=.4f*cover(0.f,5.4f)+.3f*cover(-3.5f,7.f)+.3f*cover(3.5f,7.f);
    float shade=std::clamp(.163f+grade.dy*.91f+.49f*shelter,0.f,1.f);
    float moist=wet?1.f:.55f*shade+.36f*(1.f-s.heat);
    float ripe=cut?.25f:hay?.187f:cereal?.039f:grazed?-.164f:-.115f;
    float dry=std::clamp(.11f+.893f*s.heat+ripe-.31f*moist-.14f*shelter,0.f,1.f);
    float lay=grain(s.tag*3413u+161u);
    float body=.66f*habit+.19f*lay+.15f*xcwild::patch(mid,.016f);
    if(raised){
        Vec3 green{.271f+.24f*dry,.354f+.132f*dry,.162f+.119f*dry};
        Vec3 face=wet?Vec3{.286f,.357f,.213f}:trail?Vec3{.391f,.405f,.253f}:
                  Vec3{.295f+.23f*dry,.324f+.096f*dry,.184f+.069f*dry};
        float sun=1.f+.41f*(-grade.dx*.784f+grade.dy*.494f);
        auto ring=[&](XY p){
            float z=ground(p);
            float strength=.36f+.55f*elements::ease((xcwild::patch(p,.106f)-.19f)*1.86f);
            auto point=[&](float n,float lift,Vec3 colour){
                auto q=p+v*(n*w);
                float groundZ=n==0?z:ground(q);
                return Vertex{{q.x,q.y,groundZ+lift},{n,strength,float(s.material)},
                              scaled(colour,sun),1.75f};
            };
            return std::array<Vertex,3>{point(-1,.009f,face),point(0,height*strength,scaled(green,1.04f)),
                                         point(1,.009f,scaled(green,.89f))};
        };
        auto a=ring(s.a),b=ring(s.b);
        auto span=[&](auto& m,auto& n){
            for(int i=0;i<2;++i)
                dst.insert(dst.end(),{m[i],m[i+1],n[i+1],n[i+1],n[i],m[i]});
            count.bankTriangles+=4;
        };
        // Hold the centre and both flanks to each change of grade. The
        // feathered contact sits below the tips of the herbaceous layer.
        auto c=ring(mid);
        float error=0;
        for(int i=0;i<3;++i)
            error=std::max(error,std::abs(.5f*(a[i].p.z+b[i].p.z)-c[i].p.z));
        // Test each half of the shoulder in a separate mask cell. A small
        // drainage cut or footpath can pass between the two surveyed toes.
        auto safe=[&](const Vertex& x,const Vertex& y,const Vertex& z){
            XY q{float((double(x.p.x)+y.p.x+z.p.x)/3.),float((double(x.p.y)+y.p.y+z.p.y)/3.)};
            if(!soil(q))return false;
            float dz=(x.p.z+y.p.z+z.p.z)/3.f-ground(q);
            return dz>-.097f&&dz<.296f&&(!pathsHere||!closeToPath(q,.09f));
        };
        auto clearSpan=[&](auto& m,auto& n){
            for(int i=0;i<2;++i)if(!safe(m[i],m[i+1],n[i+1])||!safe(n[i+1],n[i],m[i]))return false;
            return true;
        };
        if(error>.043f){
            if(!clearSpan(a,c)||!clearSpan(c,b))return;
            span(a,c);span(c,b);
        }else{
            if(!clearSpan(a,b))return;
            span(a,b);
        }
        ++count.raised;
    }
    ++count.classes[kind-1];
    if(shelter>.46f)++count.sheltered;
    count.metres+=length;
    ++count.banks;
    if(wet)++count.damp;
    if(trail)++count.paths;
    if(step>.48f)++count.slopes;

    // A swathe of different species and heights, rooted against the two
    // shoulders of the same bank. The wind lever stops at each planted
    // foot. A tilted, independent aerial projection fills gaps in a bank.
    // Shorn edges remain low. Vary the location and height of adjacent
    // clumps independently of the underlying five-metre sampling grid.
    // Closely cropped paddocks, seed-bearing meadow, ripening grain,
    // stubble and raked hay have different heights and spacings. Raise
    // a second, looser rank in the moister pockets of the taller stands.
    float leaf=wet?.726f:grazed?.279f:meadow?.582f:cereal?.543f:cut?.44f:.366f;
    leaf*=.44f+.886f*body+.224f*shelter+.17f*moist;
    if(trail)leaf*=.79f;
    float spacing=.487f+.75f*leaf+(grazed?.17f:0.f)-.09f*shelter;
    int sprays=std::clamp(int(length/spacing+.54f),1,7);
    XY run=s.b-s.a;
    float front=(xcwild::patch(mid,.105f)-.5f)*1.16f;
    float width=w*(grazed?.93f:1.43f)+.45f*body+.22f*moist;
    for(int i=0;i<sprays;++i){
        unsigned j=i*419u;
        float u=(i+.03f+.94f*roll(j+4))/sprays;
        if(i&&roll(j+29)<.25f*(1.f-body))continue;
        float flank=front+width*(roll(j+5)-.5f)*(1.11f+.74f*roll(j+19));
        XY p=s.a+run*u+v*flank;
        if(!soil(p)||(solids&&xcfootways::near(t,e,p,.54f)))continue;
        float h=leaf*(.49f+.925f*roll(j+6)),half=(length/sprays)*(.65f+.63f*roll(j+7));
        float r=std::clamp(half,h*.79f,h*(grazed?2.72f:2.23f));
        r=std::min(1.43f,r);
        if(p.x<t.x+2.5f||p.y<t.y+2.5f||p.x>t.x+597.5f||p.y>t.y+597.5f)continue;
        if(overTrail(p,r*1.04f+h*.89f))continue;
        float z=ground(p);
        float jitter=(roll(j+8)-.5f)*1.82f;
        XY tangent=(f*(1.f-.49f*jitter*jitter)+v*jitter)*r;
        XY bend=f*(h*(roll(j+9)-.5f)*.57f)+v*((roll(j+10)-.46f)*h*.69f);
        float light=(.873f+.238f*roll(j+11))*(1.f-.059f*shelter);
        auto at=[&](XY offset,float high){
            return Vec3{p.x+offset.x,p.y+offset.y,z+offset.x*grade.dx+offset.y*grade.dy+high};
        };
        auto card=[&](Vec3 A,Vec3 B,Vec3 C,Vec3 D,int projection){
            float packed=grove::packedNormal(A,C,D);
            int tile=60+projection;
            float salt=.08f*(roll(j+24)-.5f);
            Vec3 tint=scaled({.65f+.708f*dry+salt,1.061f-.047f*dry,
                .824f+.19f*moist+.088f*shelter-.035f*dry},light);
            auto tip=[&](Vec3 p,float x,float y,float l,float sway){
                return Vertex{p,{((tile%8)+x)*.125f,((tile/8)+y)*.125f,packed},
                              scaled(tint,l),crownTag(h*sway)};
            };
            bool top=projection==2;
            auto ll=tip(A,.053f,.945f,top?.86f:.61f,top?.18f:0.f);
            auto lr=tip(B,.945f,.945f,top?.92f:.73f,top?.29f:0.f);
            auto ur=tip(C,.945f,.052f,1.21f,top?.61f:.96f);
            auto ul=tip(D,.053f,.052f,1.09f,top?.52f:.84f);
            dst.insert(dst.end(),{ll,ur,ul,ur,ll,lr});
        };
        float crest=height*std::max(0.f,1.f-std::abs(flank)/w);
        card(at(tangent*(-1.f),-.046f),at(tangent,-.046f),
             at(tangent*.89f+bend,h+crest),at(tangent*(-.94f)+bend,h*(.63f+.36f*roll(j+12))+crest),
             roll(j+13)>.5f?0:1);
        auto wing=tangent.left()*(-.71f*h/r);
        card(at(wing-tangent,h*.16f+crest),at(tangent+wing,h*.23f+crest),
             at(tangent-wing+bend,h*.46f+crest),at(bend-tangent-wing,h*.39f+crest),2);
        ++count.fringe;
    }
    // The shorter growth between the seed-bearing clumps has a second
    // scale. It hugs the sheltered side, changing flanks along longer
    // runs rather than repeating one raised tussock every few metres.
    // Keep the side and aerial projections on the same patch of ground.
    if(length>1.89f&&body+.32f*pockets>(grazed?.67f:hay?.61f:.46f)){
        float reach=.16f+.143f*body+.08f*moist;
        int patches=length>3.5f?2:1;
        for(int k=0;k<patches;++k){
            unsigned id=7401u+k*317u;
            float width0=length/patches;
            float sway=(roll(id+1)-.5f)*.44f;
            float up=reach*(.73f+.58f*roll(id+2))*(grazed?.72f:1.f);
            float r=std::min({.978f,width0*(.372f+.178f*roll(id)),up*(2.26f+.74f*roll(id+6))});
            float side=front*.79f+w*(.61f*roll(id+3)-.22f);
            XY centre=s.a+f*(width0*(k+.41f+.17f*roll(id+4)))+v*side;
            if(overTrail(centre,r+.38f)||(solids&&xcfootways::near(t,e,centre,.73f)))continue;
            XY A=centre-f*r-v*(r*sway),B=centre+f*r+v*(r*sway);
            float half=.311f+.55f*up;
            if(!soil(A)||!soil(B)||!soil(centre)||!soil(A+v*half)||!soil(A-v*half)||
               !soil(B+v*half)||!soil(B-v*half))continue;
            float z0=ground(A),z1=ground(B);
            if(std::abs(.5f*(z0+z1)-ground(centre))>.077f)continue;
            float lift=height*std::max(.07f,1.f-std::abs(side/w));
            float L=.929f+.21f*roll(id+5);
            Vec3 tint=scaled({.691f+.48f*dry,1.014f-.083f*dry,.798f+.144f*moist},L);
            auto at=[&](XY p,float z,float offset,float high){
                XY q=p+v*offset;
                float dz=offset*(grade.dx*v.x+grade.dy*v.y);
                return Vec3{q.x,q.y,z+dz+high};
            };
            auto ribbon=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 d,int projection){
                int tile=60+projection;
                auto packed=grove::packedNormal(a,c,d);
                auto vertex=[&](Vec3 p,float u,float w,float l,float motion){
                    Vec3 uv{((tile%8)+u)*.125f,((tile/8)+w)*.125f,packed};
                    return Vertex{p,uv,scaled(tint,l),crownTag(motion*up)};
                };
                bool top=projection==2;
                auto ll=vertex(a,.089f,.905f,top?.958f:.941f,0);
                auto lr=vertex(b,.942f,.905f,top?.917f:.897f,0);
                auto ur=vertex(c,.945f,.061f,1.114f,.78f);
                auto ul=vertex(d,.063f,.071f,1.06f,.84f);
                dst.insert(dst.end(),{ll,ur,ul,ur,ll,lr});
            };
            ribbon(at(A,z0,0,-.047f),at(B,z1,0,-.048f),
                   at(B,z1,.154f,up+lift),at(A,z0,-.071f,up*.86f+lift),roll(id+9)>.5f);
            ribbon(at(A,z0,half,.034f+lift),at(B,z1,half,.041f+lift),
                   at(B,z1,-half,up*.37f+lift),at(A,z0,-half,up*.46f+lift),2);
            ++count.low;
        }
    }
    // Leave small throws of cut straw just inside exposed cut fields.
    // Each sheaf lies across the slope on two surveyed feet. Offset and
    // twist consecutive ribbons so their pale tips catch different light.
    // The scale stays below the moving hay bales and the perimeter tyres.
    auto blade=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 colour,float foot,float end){
        Vec3 n{0,0,.893f};
        float k=elements::stalkTag();
        dst.insert(dst.end(),{{a,n,scaled(colour,foot),k},{b,n,colour,k},{c,n,scaled(colour,end),k}});
    };
    if((cut||hay)&&!wet&&length>2.9f&&roll(80)<(.54f+.19f*body)){
        XY p=mid+v*(.88f+.72f*roll(81))+f*(roll(82)-.5f);
        float span=hay?.628f:.474f;
        if(soil(p)&&!overTrail(p,span*1.21f)&&
            (!solids||!xcfootways::near(t,e,p,span+.14f))){
            Vec3 straw{.537f+.121f*dry,.468f+.125f*dry,.273f+.063f*dry};
            for(unsigned i=0;i<(hay?4u:3u);++i){
                unsigned j=99+701*i;
                float shift=roll(j)-.5f;
                XY tip=p+v*(.57f*shift);
                XY fore=f*(span*(.45f+.53f*roll(j+1)))+v*(.228f*(roll(j+2)-.5f));
                XY back=tip-fore,end=tip+fore;
                if(!soil(back)||!soil(end))continue;
                float h=(hay?.036f:.028f)*(.46f+.79f*roll(j+3));
                auto at=[&](XY q,float lift){
                    return Vec3{q.x,q.y,ground(q)+lift};
                };
                Vec3 a=at(back,.012f),b=at(tip+v*(h*.46f),.008f);
                Vec3 c=at(end,.019f),d=at(tip-v*.013f,h);
                auto tint=scaled(straw,.78f+.33f*roll(j+4));
                blade(a,d,b,tint,.68f,.88f);
                blade(b,d,c,tint,.91f,1.17f);
                ++count.scatter;
            }
        }
    }
    // Small drifts of flowering herbs, among seed heads and the rushes.
    // The patch scale chooses a family, then spacing and colour vary
    // within each family. Open cereal margins sometimes carry poppies.
    if(length<2.45f)return;
    float seed=xcwild::patch(mid,.035f);
    float colony=xcwild::patch(mid,.086f);
    float favour=.46f*colony+.36f*seed+.18f*lay;
    float threshold=grazed?.613f:hay?.661f:cut?.605f:meadow?.467f:.536f;
    threshold+=.07f*shelter-.061f*moist;
    bool flowering=favour>threshold;
    if(!flowering&&roll(30)>(wet?.78f:meadow?.625f:cereal?.485f:.194f))return;
    if(flowering&&roll(31)>.72f+.28f*body)return;
    float family=xcwild::patch(mid,.012f);
    bool poppy=cereal&&family>.69f&&shelter<.293f;
    bool violet=(wet||meadow)&&family<.22f;
    Vec3 petal=poppy?Vec3{.848f,.248f,.164f}:
               violet?Vec3{.675f,.511f,.703f}:family<.444f?
                 Vec3{.887f,.734f,.27f}:Vec3{.806f,.792f,.61f};
    Vec3 head=wet?Vec3{.584f,.488f,.299f}:
               Vec3{.582f+.207f*dry,.525f+.168f*dry,.285f+.144f*dry};
    Vec3 stem{.283f+.24f*dry,.382f+.112f*dry,.131f+.149f*dry};
    int stems=flowering?2+int(roll(32)*3.f):3+int(roll(32)*3.f);
    auto anchor=mid+v*((roll(33)-.5f)*w*1.58f)+f*((roll(34)-.5f)*length*.37f);
    float lean=roll(35)-.5f;
    int first=count.umbels;
    for(int i=0;i<stems;++i){
        unsigned j=43+i*3167;
        XY p=anchor+v*((roll(j)-.5f)*.65f)+f*((roll(j+1)-.5f)*(flowering?1.67f:1.07f));
        if(p.x<t.x+.76f||p.y<t.y+.76f||p.x>t.x+599.24f||p.y>t.y+599.24f)continue;
        if(!soil(p)||overTrail(p,.62f)||(solids&&xcfootways::near(t,e,p,.48f)))continue;
        float z=ground(p);
        float h=std::max(.198f,leaf*(.75f+.56f*roll(j+2))+(flowering?.056f:.136f));
        h=std::min(1.17f,h+height*.69f);
        float spread=.016f+.012f*roll(j+3);
        XY bow=f*(h*(.267f*lean+.33f*(roll(j+4)-.5f)))+
               v*(h*(.31f*(roll(j+5)-.47f)));
        auto at=[&](float x,float y,float rise){
            auto q=p+f*x+v*y+bow*rise;
            return Vec3{q.x,q.y,z+h*rise};
        };
        auto a=at(-spread,0,-.048f),b=at(spread,.023f,-.048f),tip=at(0,0,1);
        blade(a,b,tip,stem,.59f,1.14f);
        float r=.022f+roll(j+7)*.032f;
        if(flowering){
            // Rounded nectar head and one narrow bract. The petal
            // centres brighten without using unlit billboard sprites.
            auto L=at(-r,r*.09f,.969f),R=at(.84f*r,-.27f*r,1.016f),U=at(.13f*r,r,.981f),D=at(-.36f*r,-.73f*r,1.027f);
            auto cap=tip;cap.z+=.64f*r;
            Vec3 tint=scaled(petal,.844f+.219f*roll(j+8));
            blade(L,cap,U,tint,.81f,.92f);blade(U,cap,R,tint,.92f,1.04f);
            blade(R,cap,D,tint,1.04f,.86f);blade(D,cap,L,tint,.86f,.81f);
            float sign=roll(j+9)>.5f?1.f:-1.f;
            blade(at(0,0,.28f),at(.096f*sign,-.06f,.436f),
                  at(.25f*sign,-.072f,.537f),stem,.75f,1.23f);
            ++count.umbels;
        }else{
            // Spikelets and bulrushes have upright seed cases. Their
            // light-catching flank is visible along the length of a field.
            float x=.081f*(roll(j+8)-.42f),width=wet?.033f:.026f;
            auto L=at(-width,.01f,.92f),R=at(width,-.01f,.96f);
            auto seedTip=at(x,.027f,1.112f);
            blade(at(0,0,.78f),R,L,head,.61f,.88f);
            blade(L,R,seedTip,head,.88f,1.19f);
            ++count.ears;
        }
    }
    if(count.umbels>first)++count.blooms;
}

// The one-cell drain raster contains connected survey samples. Bilinear
// sampling of the shoreline byte alone disconnects their diagonal runs.
// Keep narrow silt shadow and reeds on these recorded courses. Do not
// reinterpret water areas, tidal margins, or generate extra water cells.
inline void Border::channels(){
    if(!e.wet||club)return;
    size_t left=e.tier==3?2020:e.tier==2?1512:1080;
    auto line=t.source.data()+2*reach::texels;
    auto water=[&](int k){return line[k]==3&&(t.map[k]&65535u)==108u;};
    auto height=[&](XY p){return xcgardens::groundAt(t,land,p);};
    struct Bend{XY p,v;};
    auto bend=[&](int k,int i,int j,XY f){
        XY p{float(t.x+2*i-7),float(t.y+2*j-7)};
        XY sum{0,0},tangent=f;float total=0;
        // Smooth the survey's 2 m turns over adjacent samples only.
        for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
            if((x==0&&y==0)||!water(k+side*y+x))continue;
            if(x&&y&&(water(k+x)||water(k+side*y)))continue;
            XY towards{float(x),float(y)};
            sum=sum+towards;
            tangent=tangent+towards*(towards.dot(f)<0?-1.f:1.f);
            ++total;
        }
        if(total==2)p=p+sum*.593f;
        XY normal=tangent.left()*(1.f/tangent.length());
        return Bend{p,normal};
    };
    auto clear=[&](XY p){
        if(p.x<=t.x||p.x>=t.x+600||p.y<=t.y||p.y>=t.y+600)return false;
        int k=t.cell(p.x,p.y);
        auto q=t.map[k];
        return !(q&0x8000ff00u)&&(t.built.empty()||(!t.built[k].roof&&t.built[k].surface==128));
    };
    // Join as much of a waterway as possible before spending its
    // remaining budget on rushes. Sample along the entire page.
    struct Rush{XY p;unsigned seed;float cover;};
    std::array<Rush,168> rushes;
    unsigned offers=0;
    auto run=[&](int k,int i,int j,int dx,int dy){
        int other=k+dx+dy*side;
        if(!water(other)||(dy&&dx&&(water(k+dx)||water(k+dy*side))))return;
        float length=dy&&dx?2.828427f:2.f;
        XY f{2.f*dx/length,2.f*dy/length};
        auto a=bend(k,i,j,f),b=bend(other,i+dx,j+dy,f);
        auto mid=(a.p+b.p)*.5f;
        if(!clear(a.p)||!clear(b.p)||!clear(mid))return;
        if((b.p-a.p).dot(f)<.8f||a.v.dot(b.v)<.56f)return;
        int mask=paths[int(mid.x-t.x)/20+30*(int(mid.y-t.y)/20)];
        if((mask&1)&&closeToPath(mid,.72f))return;
        float width=.925f+.24f*xcwild::patch(mid,.066f);
        auto station=[&](Bend s,float gain){
            auto at=[&](float lateral){
                XY p=s.p+s.v*(width*lateral);
                return Vertex{{p.x,p.y,height(p)+.029f},{lateral,gain,25.f},{.286f,.337f,.203f},1.75f};
            };
            return std::array<Vertex,2>{at(-1.f),at(1.f)};
        };
        if(!clear(a.p-a.v*width)||!clear(a.p+a.v*width)||!clear(b.p-b.v*width)||!clear(b.p+b.v*width))return;
        auto m=station(a,.51f),n=station(b,.51f);
        auto sideVector=(a.v+b.v)*.5f;
        auto o=station({mid,sideVector},1.f);
        auto check=[&](const Vertex& a,const Vertex& b,const Vertex& c){
            XY p{float((double(a.p.x)+b.p.x+c.p.x)/3.),float((double(a.p.y)+b.p.y+c.p.y)/3.)};
            // Keep acute survey bends from turning a flank inside out.
            // Reject steep cuts where one raised toe could span a hollow.
            float det=(b.p.x-a.p.x)*(c.p.y-a.p.y)-(b.p.y-a.p.y)*(c.p.x-a.p.x);
            float lift=(a.p.z+b.p.z+c.p.z)/3.f-height(p);
            return det>.105f&&lift>-.084f&&lift<.132f&&clear(p)&&
                   (!(mask&1)||!closeToPath(p,.17f));
        };
        auto safe=[&](auto& l,auto& r){
            return check(l[0],r[0],r[1])&&check(l[0],r[1],l[1]);
        };
        bool divide=std::abs(m[0].p.z+n[0].p.z-2.f*o[0].p.z)>.048f||
                    std::abs(m[1].p.z+n[1].p.z-2.f*o[1].p.z)>.048f;
        if(divide?(!safe(m,o)||!safe(o,n)):!safe(m,n))return;
        auto span=[&](auto& l,auto& r){
            dst.insert(dst.end(),{l[0],r[0],r[1],l[0],r[1],l[1]});
        };
        if(divide){span(m,o);span(o,n);left-=4;count.drainTriangles+=4;}
        else{span(m,n);left-=2;count.drainTriangles+=2;}
        ++count.drains;count.drainLength+=(b.p-a.p).length();
        unsigned seed=grove::hashAt(int(t.x+2*i),int(t.y+2*j));
        float cover=xcwild::patch(mid,.057f);
        if(grain(seed+97)>.133f+.613f*cover)return;
        XY p=mid+sideVector*((grain(seed+3)<.5f?1.f:-1.f)*(1.68f+.37f*grain(seed+4)));
        if(p.x<t.x+2||p.x>t.x+598||p.y<t.y+2||p.y>t.y+598||!valid(t.cell(p.x,p.y)))return;
        if(overTrail(p,1.27f))return;
        if((mask&2)&&xcfootways::near(t,e,p,.92f))return;
        unsigned key=offers<rushes.size()?offers:(seed>>7)%(offers+1);
        if(key<rushes.size())rushes[key]={p,seed,cover};
        ++offers;
    };
    int n=4*side+4;
    while(n<304*side&&left>=48){
        auto hit=static_cast<const unsigned char*>(std::memchr(line+n,3,304*side-n));
        if(!hit)break;
        int k=int(hit-line),j=k/side,i=k-side*j;n=k+1;
        if(i<4||i>303||!water(k))continue;
        run(k,i,j,1,0);
        run(k,i,j,1,1);
        run(k,i,j,0,1);
        run(k,i,j,-1,1);
    }
    for(unsigned i=0;i<std::min<unsigned>(offers,rushes.size())&&left>=6;++i){
        auto [p,seed,cover]=rushes[i];
        auto base=xcwild::ground(t,land,p);
        if(base.grade()>.36f)continue;
        float h=.359f+.483f*cover+.239f*grain(seed+5);
        Mesh unused;
        grove::plant(dst,unused,seed,{p.x,p.y,base.z-.082f},h,1.27f,false,.913f,.22f,
                     base.dx,base.dy,true);
        ++count.rushes;left-=6;
    }
}

inline void draw(reach::Page& t,const Land& land,const reach::Entry& e,bool detail,Mesh& dst){
    if(detail&&e.tier&&!t.core&&e.turfBytes)Border(t,land,e,dst).run();
}
} // namespace xcmeadows
