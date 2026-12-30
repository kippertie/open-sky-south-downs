#pragma once
// Called inside the normal vegetation capture, after both the 10 m leaders
// and the 5 m recoveries have been resolved. No dependency on another page
// or on which of the two layers the background worker happened to draw first.
#include <zlib.h>
#include <cstring>
namespace xcwild {
using ridge::XY;
using ridge::grain;
enum : unsigned { Wood=1,Meadow=2,Field=4,Rim=8,Managed=16,Keep=32,WildGrass=64,Scrub=128 };
constexpr int pitch=124;
struct Survey {
    // Second plane contains selected 0.80–1.48 m first returns.
    // Zero means no supplemental evidence, including legacy areas.
    uint8_t mask[2*pitch*pitch];
    uint8_t low(int k)const{return mask[k+pitch*pitch];}
    const uint8_t* rows=nullptr;
    int stations=0;
    bool load(const reach::Entry& e){
        auto p=e.wild.data;
        if(!p||e.wild.size<4||p[0]!='W'||(p[1]!='1'&&p[1]!='2'))return false;
        unsigned end=4+p[2]+256u*p[3];
        if(end>e.wild.size||(e.wild.size-end)%4||(e.wild.size-end)>60000u*4)return false;
        const uLongf len=p[1]=='2'?sizeof mask:pitch*pitch;
        uLongf n=len;
        if(uncompress(mask,&n,p+4,end-4)!=Z_OK||n!=len)return false;
        if(n<sizeof mask)std::memset(mask+n,0,sizeof mask-n);
        rows=p+end;stations=int((e.wild.size-end)/4);
        return true;
    }
};
struct Foot {
    float z,dx,dy;
    float grade()const{return std::sqrt(dx*dx+dy*dy);}
};
// Match reach::surface, including its coarse seam across 5 m river pages.
// A bilinear height can suspend a whole tussock over a steep chalk bank.
inline Foot ground(const reach::Page& t,const Land& land,XY p){
    float d=t.pitch();
    float x=t.x+d*int((p.x-t.x)/d),y=t.y+d*int((p.y-t.y)/d);
    auto h=[&](float a,float b){return t.nodeHeight(a,b,land);};
    float u=p.x-x,v=p.y-y;
    bool high=u+v>d;
    float z=h(x+high*d,y+high*d),div=high?-d:d;
    float dx=(h(x+(!high)*d,y+high*d)-z)/div,dy=(h(x+high*d,y+(!high)*d)-z)/div;
    return {z+(u-high*d)*dx+(v-high*d)*dy,dx,dy};
}
// Spatially correlated cutting and grazing. Floor is important west of the
// original strip where the regional coordinates are negative.
inline float patch(XY p,float rate){
    float x=p.x*rate,y=p.y*rate;
    int i=int(std::floor(x)),j=int(std::floor(y));
    float a=elements::ease(x-i),b=elements::ease(y-j);
    auto row=[&](int k){
        return (1-a)*grain(grove::hashAt(i,k))+a*grain(grove::hashAt(i+1,k));
    };
    return (1-b)*row(j)+b*row(j+1);
}
// Keep the recovered stems and only fill the holes. Tall trees can have
// understorey below their eaves, but never directly on top of their trunk.
struct Space {
    struct Root {XY p;float exclusion;int next;};
    std::array<int,62*62> head{};
    std::vector<Root> roots;
    int x0,y0;
    int cell(XY p)const{
        return 63+std::clamp(int((p.x-x0)*.1f),0,59)+62*std::clamp(int((p.y-y0)*.1f),0,59);
    }
    void occupy(XY p,float h){
        auto& slot=head[cell(p)];
        float exclusion=std::min(3.8f,.58f+.196f*h);
        roots.push_back({p,exclusion,slot});slot=int(roots.size());
    }
    Space(const reach::Page& t,const std::vector<grove::Site>& leaders):x0(t.x),y0(t.y){
        roots.reserve(t.facade.woody.size()+leaders.size()+680);
        for(auto& q:t.facade.woody)occupy({q.x,q.y},q.h);
        for(auto& q:leaders)occupy({q.x,q.y},q.h);
        // The gutter stands in for the next page's independent capture.
        auto c=t.source.data()+3*reach::texels;
        auto border=[&](int x,int y){
            int h=c[x+2+pitch*(y+2)];
            if(h>=3&&h<64)occupy({t.x+5*x+2.5f,t.y+5*y+2.5f},h*.5f);
        };
        for(int i=0;i<120;i++){
            border(-1,i);border(120,i);border(i,-1);border(i,120);
        }
    }
    bool free(XY p,float h)const{
        int at=cell(p);
        for(int j=-62;j<=62;j+=62)for(int i=-1;i<=1;i++)
            for(int k=head[at+i+j];k;k=roots[k-1].next){
                auto& q=roots[k-1];XY d=q.p-p;
                float r=q.exclusion+.193f*h;
                if(d.dot(d)<r*r)return false;
            }
        return true;
    }
};
// Geometry limits apply independently per 600 m page. Keep the densest
// nearby terrain out of the broader visibility pass.
inline int groundBudget(int tier){return tier==3?7540:tier==2?4860:3360;}
inline int sprigBudget(int tier){return tier==3?1560:tier==2?774:438;}
inline int triangles(int tier){return groundBudget(tier)+sprigBudget(tier);}
inline int woodLimit(int tier){return tier==3?221:tier==2?138:88;}
inline int grassLimit(int tier){return tier==3?344:tier==2?217:149;}
inline int stemLimit(int tier){return 78+84*tier;}
inline int linkLimit(int tier){return 39+55*tier;}
inline int scrubLimit(int tier){return 27+26*tier;}
struct Counts {
    int bays=0,hedge=0,wood=0,thorn=0,turf=0,margin=0,stones=0;
    int links=0,linked=0,scrub=0,bracken=0,sprays=0,beds=0;
    int bends=0,clipped=0,recovered=0,sprigs=0,skirt=0,forks=0;
    int woody()const{return hedge+wood+thorn+linked+scrub;}
    int grass()const{return turf+margin+bracken;}
};
struct Patch {
    reach::Page& page;
    const Land& land;
    const Survey& survey;
    Mesh& dst;
    const reach::Entry& entry;
    std::array<uint8_t,pitch*pitch> marked{},tracks{};
    const uint8_t* cells;
    Space room;
    // Carry the decorative branches separately. Trimming them at the
    // visual budget must never alter later obstacle placements.
    Mesh unused,branch;
    size_t reserve;
    Counts count{};
    int tier,woodyLimit,grassLimit;
    size_t last;
    bool airfield;
    Patch(reach::Page& t,const Land& g,const Survey& s,Mesh& m,const reach::Entry& e,
          const std::vector<grove::Site>& leaders):
          page(t),land(g),survey(s),dst(m),entry(e),cells(t.source.data()+3*reach::texels),
          room(t,leaders),reserve(3*sprigBudget(e.tier)),tier(e.tier),woodyLimit(woodLimit(e.tier)),grassLimit(xcwild::grassLimit(e.tier)),
          last(m.size()+3*groundBudget(e.tier)),airfield(airdrome::tile(t.x,t.y)){
        branch.reserve(reserve);
        // A sparse path mask avoids repeatedly walking the whole trail
        // inventory. Each candidate cell includes two neighbours on every
        // side for the widest track and a full shrub contact radius.
        if(!xcfootways::readable(t,e))return;
        using R=xcfootways::Record;
        for(unsigned off=0;off<e.footways.size;off+=sizeof(R)){
            R r;std::memcpy(&r,e.footways.data+off,sizeof(R));
            if(r.kind<xcfootways::Foot)continue;
            int l=std::min(r.x,r.u)/500,rt=std::min(pitch-1,4+std::max(r.x,r.u)/500);
            int b=std::min(r.y,r.v)/500,top=std::min(pitch-1,4+std::max(r.y,r.v)/500);
            if(l>rt)continue;
            for(int j=b;j<=top;j++)
                std::fill(tracks.begin()+j*pitch+l,tracks.begin()+j*pitch+rt+1,uint8_t(1));
        }
    }
    int index(XY p)const{
        return 2+int((p.x-page.x)/5)+pitch*(2+int((p.y-page.y)/5));
    }
    bool dry(XY p,bool bush,float radius=.85f)const{
        // Leave the measured transport network, mapped openings, launch
        // strips, garden plots and every crossing of wet ground unplanted.
        int i=page.cell(p.x,p.y);
        auto a=page.map[i];
        if((a&255)<174||(a&0xe000ff00u))return false;
        if(!page.built.empty()){
            auto b=page.built[i];
            if(b.roof||b.surface!=128)return false;
        }
        if(airfield&&airdrome::keepClear(p.x,p.y))return false;
        if(bush){
            constexpr int k=reach::side;
            for(int off:{1,-1,k,-k,k-1,k+1,-k+1,-k-1}){
                auto q=page.map[i+off];
                if((q&255)<154||(q&0xe000ff00u))return false;
                if(!page.built.empty()&&page.built[i+off].roof)return false;
            }
        }
        return !tracks[index(p)]||!xcfootways::pathNear(page,entry,p,bush?radius:.38f);
    }
    bool clear(XY p,bool bush,float height=0.f)const{
        float pad=bush?.91f:.08f;
        if(p.x<page.x+pad||p.y<page.y+pad||p.x>=page.x+600-pad||p.y>=page.y+600-pad)return false;
        int at=index(p);
        // strike::Tree limits a shrub's horizontal reach to .94 of
        // its total height. Include the sunken part of the root here.
        float radius=std::max(.92f,.94f*(height+.165f)+.07f);
        if((survey.mask[at]&Keep)||cells[at]>=64||!dry(p,bush,radius))return false;
        if(!page.fronts.foliage(p.x-page.x,p.y-page.y,bush?std::min(1.53f,radius):.42f))return false;
        return true;
    }
    bool shrub(XY p,float h,float width,float light,unsigned seed,int& kind){
        if(count.wood+count.thorn+count.scrub>=woodyLimit||dst.size()+36>last||!clear(p,true,h))return false;
        if(cells[index(p)]>9||!room.free(p,h))return false;
        auto field=page.pasture[page.cell(p.x,p.y)];
        if(!cells[index(p)]&&(field&255)>=96&&(field>>8)>4)return false;
        Foot f=ground(page,land,p);
        if(f.grade()>.63f)return false;
        const float sink=std::min(.16f,.097f*h);
        grove::plant(dst,unused,seed,{p.x,p.y,f.z-sink},h+sink,width,false,light,.17f,f.dx,f.dy);
        room.occupy(p,h);++kind;return true;
    }
    bool tuft(XY p,float h,float width,float light,unsigned seed,int& kind){
        if(count.grass()>=grassLimit||dst.size()+18>last||!clear(p,false))return false;
        auto field=page.pasture[page.cell(p.x,p.y)];
        if((field&255)>=192||((field&255)>=96&&(field>>8)>4))return false;
        if(cells[index(p)]>1||((page.at(p.x,p.y)>>16)&255)>13)return false;
        Foot f=ground(page,land,p);
        if(f.grade()>.60f)return false;
        // Three views of the same seed heads. Root the central fan, then
        // offset a shorter spray to its lee and tilt the overhead leaves.
        // A right-angle cross gives a very regular star at glider height.
        float a=6.283185f*grain(seed+143);
        float r=.46f*h*width,dryness=patch(p,.053f);
        XY u{cosf(a),sinf(a)},v=u.left();
        XY lean=v*(h*(.35f+.23f*grain(seed+144)))+u*(h*(grain(seed+145)-.5f)*.44f);
        auto at=[&](XY d,float t){
            return Vec3{p.x+d.x,p.y+d.y,f.z+f.dx*d.x+f.dy*d.y+t};
        };
        auto fan=[&](int j,Vec3 a,Vec3 b,Vec3 c,Vec3 d,float gain){
            int tile=60+j;
            float n=grove::packedNormal(a,c,d);
            float g=gain*light*(.92f+.16f*grain(seed+150+j));
            Vec3 tint{g*(.66f+.345f*dryness),g*(1.09f-.12f*dryness),g*(.91f-.09f*dryness)};
            auto leaf=[&](Vec3 vertex,float x,float y,float lum,float arm){
                Vec3 uv{((tile%8)+x)*.125f,((tile/8)+y)*.125f,n};
                return Vertex{vertex,uv,ridge::scaled(tint,lum),crownTag(arm)};
            };
            float foot=j==2?.82f:.62f;
            auto bl=leaf(a,.057f,.943f,foot,j==2?h*.32f:0.f);
            auto br=leaf(b,.943f,.943f,foot+.09f,j==2?h*.41f:0.f);
            auto tr=leaf(c,.943f,.057f,1.137f,h*.88f);
            auto tl=leaf(d,.057f,.057f,1.041f,h*.91f);
            dst.insert(dst.end(),{bl,tr,tl,tr,bl,br});
        };
        float upper=h*(.70f+.29f*grain(seed+146));
        fan(0,at(u*(-r),-.056f),at(u*r,-.056f),
              at(u*(.91f*r)+lean,h),at(u*(-1.07f*r)+lean,upper),1.f);
        float side=grain(seed+155)<.5f?1.f:-1.f;
        XY root=u*(.19f*side*r)-v*(.23f*h);
        XY span=(u*.72f+v*(.43f*side))*r;
        fan(1,at(root-span,-.055f),at(root+span,-.062f),
              at(root+span-lean*.84f,h*.57f),at(root-span-lean*.64f,h*.78f),.96f);
        // Stagger the seed heads over the two flanks. Fade the rim by
        // keeping the transparent portion of the overhead projection.
        fan(2,at(u*(-.84f*r)-v*(.81f*h),h*.21f),at(u*(.93f*r)-v*(.75f*h),h*.36f),
              at(u*(1.16f*r)+v*(.93f*h),h*.46f),at(u*(-1.03f*r)+v*h,h*.62f),1.f);
        ++kind;return true;
    }
    // Lower mats of broad leaves give the isolated taller ears a softer
    // transition into the short sward. Vary the lean, the shape and the
    // height of the two faces with the slope and a patch of local growth.
    // This is ankle-to-knee high ground cover with no extra solid roots.
    void bed(XY p,unsigned seed,float gain){
        if(count.beds>=29*tier||dst.size()+12>last||!clear(p,false))return;
        auto k=index(p);
        if(cells[k]>5||(page.pasture[page.cell(p.x,p.y)]&255)>=96)return;
        Foot f=ground(page,land,p);
        if(f.grade()>.47f)return;
        auto roll=[&](unsigned i){return grain(seed+i);};
        float a=6.283185f*roll(1),growth=patch(p,.064f);
        float r=.91f+.57f*roll(2)+.29f*growth,h=.31f+.22f*roll(3)+.13f*growth;
        XY u{r*cosf(a),r*sinf(a)},v=u.left();
        auto point=[&](float x,float y,float z){
            XY d=u*x+v*y;
            return Vec3{p.x+d.x,p.y+d.y,f.z+d.x*f.dx+d.y*f.dy+h*z};
        };
        int type=12+int(2.99f*roll(4));
        float tone=gain*(1.38f+.32f*roll(5));
        auto leaves=[&](int j,Vec3 a,Vec3 b,Vec3 c,Vec3 d){
            int tile=4*type+j;
            float n=grove::packedNormal(a,c,d);
            auto leaf=[&](Vec3 pos,float x,float y,float light,float lever){
                float g=tone*light;
                Vec3 tint{g*(1.17f-.22f*growth),g*1.03f,g*.75f};
                Vec3 uv{.125f*((tile%8)+x),.125f*((tile/8)+y),n};
                return Vertex{pos,uv,tint,crownTag(h*lever)};
            };
            auto L=leaf(a,.078f,.946f,.69f,0),R=leaf(b,.924f,.946f,.77f,0);
            auto TL=leaf(d,.078f,.070f,1.07f,.95f),TR=leaf(c,.924f,.070f,1.17f,.82f);
            dst.insert(dst.end(),{L,TR,TL,TR,L,R});
        };
        leaves(1,point(-.84f,-.23f,-.19f),point(.83f,-.12f,-.18f),
                 point(.76f,.40f,.81f),point(-1.01f,.19f,1.12f));
        leaves(2,point(-.65f,.49f,.11f),point(1.24f,.37f,.27f),
                 point(.91f,-.68f,.51f),point(-.79f,-.56f,.79f));
        ++count.beds;
    }
    void chips(XY p,unsigned seed){
        if(count.stones>=tier*8||dst.size()+15>last||!clear(p,false)||cells[index(p)])return;
        auto f=ground(page,land,p);
        if(f.z<68.f||f.grade()<.093f||f.grade()>.42f)return;
        // Small exposed chips and clods. Their buried edges follow the
        // relief triangle rather than protruding through the downslope.
        float a=6.283185f*grain(seed+12),r=.118f+.19f*grain(seed+1);
        XY u{r*cosf(a),r*sinf(a)},v=u.left();
        auto at=[&](float x,float y,float z){
            XY d=u*x+v*y;
            return Vec3{p.x+d.x,p.y+d.y,f.z+f.dx*d.x+f.dy*d.y+r*z};
        };
        Vec3 crown=at(.24f,-.17f,.24f+.27f*grain(seed+2));
        Vec3 edge[]={at(.91f,0,-.13f),at(.34f,.48f,-.17f),at(-.67f,.54f,-.13f),
                     at(-.89f,-.29f,-.17f),at(.18f,-.64f,-.11f)};
        auto colour=grain(seed+4)<.32f?Vec3{144,141,122}:Vec3{106,96,78};
        for(int i=0;i<5;i++)ridge::triangle(dst,edge[i],edge[(i+1)%5],crown,colour,.68f,.76f,1.13f);
        ++count.stones;
    }
    // A torn shoulder of bramble or blackthorn. A short fork of bare
    // wood carries an offset leafy crown, and the crown itself has a
    // humped outline. Keep the branch planes independent of the longer
    // clipped hedge below, especially when approaching along the line.
    void sprig(XY p,XY tangent,float h,float r,unsigned seed,bool edge=false){
        if(branch.size()+18>reserve||!clear(p,true,1.26f))return;
        int i=page.cell(p.x,p.y),c=cells[index(p)];
        if(c>20)return;
        auto plot=page.pasture[i];
        if((plot&255)>=96&&(plot>>8)>4)return;
        auto f=ground(page,land,p);
        if(f.grade()>.55f)return;
        auto roll=[&](unsigned j){return grain(seed+j);};
        float a=(roll(1)-.5f)*1.41f;
        XY u=tangent*cosf(a)+tangent.left()*sinf(a),v=u.left();
        float spread=.48f+.47f*roll(2),lean=.49f*(roll(3)-.5f),rise=.68f+.19f*roll(4);
        auto at=[&](float x,float y,float z){
            XY d=u*(x*r+lean*z)+v*(y*r*spread+.19f*h*z);
            return Vec3{p.x+d.x,p.y+d.y,f.z+f.dx*d.x+f.dy*d.y+h*z};
        };
        int species=12+int(2.997f*roll(5));
        float warmth=.73f*patch(p,.051f)+.27f*roll(6);
        float tone=(edge?1.02f:1.05f)+.21f*roll(7);
        Vec3 colour{tone*(.77f+.39f*warmth),tone*(.95f+.115f*warmth),tone*(1.03f-.27f*warmth)};
        auto leaf=[&](int j,Vec3 A,Vec3 B,Vec3 C,Vec3 D,float gain){
            int tile=species*4+j;
            float n=grove::packedNormal(A,C,D);
            auto vertex=[&](Vec3 q,float x,float y,float arm,float light){
                Vec3 uv{((tile&7)+x)*.125f,((tile>>3)+y)*.125f,n};
                return Vertex{q,uv,ridge::scaled(colour,gain*light),crownTag(h*arm)};
            };
            auto l=vertex(A,.059f,.928f,j==2?.5f:0.f,.77f);
            auto b=vertex(B,.931f,.928f,j==2?.59f:.01f,.83f);
            auto t=vertex(C,.931f,.051f,.78f,1.15f);
            auto d=vertex(D,.059f,.051f,.93f,1.07f);
            branch.insert(branch.end(),{l,t,d,t,l,b});
        };
        float foot=roll(8)<.5f?.07f:-.07f;
        leaf(0,at(-.85f,-.31f,foot),at(.74f,.11f,-.08f),
               at(1.13f,.26f,rise),at(-.91f,.47f,1.1f),.985f);
        leaf(1,at(.06f,-.92f,-.08f),at(-.22f,.87f,foot),
               at(.41f,.89f,1.05f),at(-.08f,-1.14f,rise),.952f);
        leaf(2,at(-.97f,-.7f,.48f),at(.71f,-1.05f,.61f),
               at(.95f,1.f,rise),at(-1.14f,.74f,.88f),1.088f);
        ++count.sprigs;
        if(edge)++count.skirt;
        if(branch.size()+18>reserve||h<.9f||roll(9)>.4f)return;
        // Three tapering blades with two orientations each. The base is
        // buried on this exact terrain triangle. These small forks belong
        // to a neighbouring measured stem, not a separate collision site.
        auto fork=[&](Vec3 base,Vec3 tip,float thick,float light){
            Vec3 bark=ridge::scaled({98,81,58},light);
            auto blade=[&](XY d,float g){
                Vec3 l{base.x-d.x,base.y-d.y,base.z},r{base.x+d.x,base.y+d.y,base.z};
                ridge::triangle(branch,l,r,tip,bark,.62f*g,.91f*g,1.18f*g);
            };
            blade(u*thick,1.f);blade(v*thick,.78f);
        };
        float side=roll(10)<.5f?-1.f:1.f;
        fork(at(.1f,-.31f,-.09f),at(-.07f,-.37f,.61f),.048f,.93f);
        fork(at(.04f,-.34f,.19f),at(.52f*side,-.61f,.67f),.029f,1.11f);
        fork(at(-.01f,-.37f,.35f),at(-.38f*side,-.54f,.72f),.027f,.83f);
        ++count.forks;
    }
    // Close the low crown over each mapped or measured part of a hedge.
    // Interrupt it at gates, footways, protected areas and openings.
    void bay(XY a,XY b,XY tangent,unsigned seed,float measured=0.f){
        auto roll=[&](unsigned n){return grain(seed+n);};
        XY lateral=tangent.left();
        XY outerA=a-tangent*(.89f+.48f*roll(2));
        XY outerB=b+tangent*(.86f+.54f*roll(3));
        // Do not extend an end across the first protected cell or trail.
        if(clear(outerA,true))a=outerA;
        if(clear(outerB,true))b=outerB;
        auto clip=[&](XY p){return XY{
            std::clamp(p.x,page.x+.08f,page.x+599.92f),std::clamp(p.y,page.y+.08f,page.y+599.92f)};};
        a=clip(a);b=clip(b);
        if((b-a).length()<.5f)return;
        Foot fa=ground(page,land,a),fb=ground(page,land,b);
        if(std::abs(fa.z-fb.z)>2.3f)return;
        float growth=patch((a+b)*.5f,.033f);
        float aged=patch((a+b)*.5f,.0121f);
        // Cut height varies over several neighbouring sections. A
        // second scale of growth produces individual domes and hollows.
        float maturity=.55f*growth+.45f*aged;
        float width=.61f+.78f*growth+.27f*aged;
        float bulk=measured>0.f?measured*(.73f+.22f*growth):.79f+.98f*growth+.64f*aged;
        float l=bulk*(.73f+.38f*patch(a,.154f)+.22f*roll(1));
        float r=bulk*(.71f+.37f*patch(b,.154f)+.24f*roll(4));
        float da=.56f*(roll(5)-.5f)+.63f*(patch(a,.047f)-.5f);
        float db=.57f*(roll(6)-.5f)+.68f*(patch(b,.047f)-.5f);
        // Never stretch a single shrub projection down the whole row.
        // Successive crowns lean to different sides, with smaller lateral
        // leaves and a broad top projection visible during a banked pass.
        float span=(b-a).length();
        int parts=std::clamp(int(span/(1.48f+.33f*roll(22))+.7f),2,6);
        int leftBudget=int((last-dst.size())/6);
        if(leftBudget<1)return;
        parts=std::min(parts,leftBudget);
        float widthStep=span/parts;
        float sway=roll(35)<.5f?-1.f:1.f;
        for(int j=0;j<parts;j++){
            unsigned key=seed+3889u*(j+1);
            auto noise=[&](unsigned k){return grain(key+k);};
            float t=(j+.39f+.23f*noise(1))/parts;
            float side=(j%2?-1.f:1.f)*sway;
            float rise=(l+(r-l)*t)*(.84f+.31f*noise(3));
            float shift=da+(db-da)*t+side*width*(.09f+.23f*noise(2));
            float tilt=side*(.19f+.37f*noise(4));
            float depth=(.69f+.46f*noise(6))*width;
            float radius=std::clamp(widthStep*(.76f+.29f*noise(7)),.82f,1.73f);
            float angle=.96f*(noise(9)-.5f);
            XY along=tangent*cosf(angle)+lateral*sinf(angle);
            XY normal=along.left();
            XY centre=a+(b-a)*t+lateral*shift;
            float z=fa.z+(fb.z-fa.z)*t;
            float dx=fa.dx+(fb.dx-fa.dx)*t,dy=fa.dy+(fb.dy-fa.dy)*t;
            z+=shift*(lateral.x*dx+lateral.y*dy);
            auto at=[&](float x,float y,float h){
                XY d=along*(x*radius)+normal*(y*depth+tilt*h);
                return Vec3{centre.x+d.x,centre.y+d.y,z+d.x*dx+d.y*dy+h*rise};
            };
            int species=12+int(2.999f*noise(10));
            float warmth=.53f*aged+.28f*growth+.19f*noise(11);
            float tone=.84f+.16f*growth+.23f*noise(8);
            auto leaves=[&](int plane,Vec3 p,Vec3 q,Vec3 m,Vec3 n){
                int tile=4*species+plane;
                float packed=grove::packedNormal(p,m,n);
                bool top=plane==2;
                auto v=[&](Vec3 vertex,float u,float w,float arm,float light){
                    float c=tone*light;
                    Vec3 uv{.125f*((tile%8)+u),.125f*((tile/8)+w),packed};
                    return Vertex{vertex,uv,{c*(.82f+.31f*warmth),c*(.97f+.12f*growth),
                                            c*(1.08f-.35f*warmth)},crownTag(arm)};
                };
                auto A=v(p,.071f,.936f,top?.42f*rise:0,top?.94f:.58f);
                auto B=v(q,.928f,.936f,top?.48f*rise:0,top?.89f:.67f);
                auto C=v(m,.928f,.055f,rise*.90f,top?1.07f:1.04f);
                auto D=v(n,.071f,.055f,rise*.97f,top?1.09f:1.12f);
                dst.insert(dst.end(),{A,C,D,C,A,B});
                --leftBudget;
            };
            leaves(j%2,at(-.91f,-.21f,-.12f),at(.92f,.17f,-.10f),
                   at(1.12f,-.08f,.87f+.24f*noise(12)),at(-1.04f,.24f,.89f+.28f*noise(13)));
            // Reserve one upright for every remaining lobe in this bay.
            if(leftBudget<=parts-j-1)continue;
            if(j%2==0||noise(14)<.275f)
                leaves(2,at(-.97f,-.77f,.43f),at(.83f,-1.16f,.59f),
                       at(1.01f,1.08f,.81f),at(-.86f,.97f,.73f));
            else
                leaves(1,at(.17f,-1.01f,-.11f),at(-.17f,.96f,-.08f),
                       at(.24f,1.13f,.91f),at(-.26f,-.83f,.8f));
            if(leftBudget<=parts-j-1||noise(15)>.18f*maturity)continue;
            leaves(0,at(-.62f,.17f*side,-.06f),at(.86f,.35f*side,-.1f),
                   at(.63f,1.14f*side,.48f),at(-.86f,1.03f*side,.7f));
            ++count.sprays;
        }
        // Alternate the sunlit shoulder and shaded foot. Junctions and
        // newly cut stretches keep a simpler profile. Separate shoots
        // grow from irregular offsets, never from a fixed row of dots.
        if(branch.size()+18<=reserve&&roll(25)<.39f+.17f*tier+.44f*maturity){
            XY along=b-a;
            float span=along.length();
            int n=1+(span>3.3f&&roll(26)<.15f+.94f*maturity)
                    +(span>5.1f&&roll(27)<.55f*maturity);
            for(int j=0;j<n;j++){
                unsigned key=seed+8191u*(j+2);
                float u=(j+.16f+.68f*grain(key+1))/n;
                float sign=grain(key+2)<.5f?-1.f:1.f;
                bool high=grain(key+3)<.35f+.38f*growth;
                float shift=width*sign*(high?.28f+.39f*grain(key+4):.65f+.57f*grain(key+4));
                float h=(l+(r-l)*u)*(high?.94f+.37f*grain(key+5):.34f+.46f*grain(key+5));
                float rad=.71f+.52f*grain(key+6)+.28f*growth;
                if(measured>0.f&&measured<1.48f)h=std::min(h,measured);
                sprig(a+along*u+lateral*shift,tangent,h,rad,key);
            }
        }
        if(measured>0)++count.links;else ++count.bays;
    }
    void hedges(){
        int n=survey.stations;
        if(!n)return;
        int maxStems=145+tier*86;
        XY start{},end{},axis{};
        unsigned key=0;
        int length=0;
        auto flush=[&](){
            if(length)bay(start,end,axis,key);
            length=0;
        };
        // The resident centre line and 5 m returns are independent. Run a
        // low continuous shoulder even under an existing clipped plant,
        // but do not plant a second stem or climb into a tall crown.
        for(int i=0;i<n&&dst.size()+18<=last;i++){
            uint16_t xy[2];
            std::memcpy(xy,survey.rows+4*i,4);
            int a=xy[0]&8191,b=xy[1]&8191;
            if(a>=6000||b>=6000){flush();continue;}
            XY p{page.x+a*.1f,page.y+b*.1f};
            int at=index(p);
            for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)marked[at+j*pitch+i]=1;
            if(!clear(p,true)||cells[index(p)]>16||patch(p,.053f)<.102f){flush();continue;}
            unsigned seed=grove::hashAt(10*page.x+a,10*page.y+b);
            float angle=((xy[0]>>13)+8*(xy[1]>>13))*.049087385f;
            XY u{cosf(angle),sinf(angle)};
            XY d=p-end;
            if(length&&(length>=3+int(key%3u)||d.dot(d)>6.f||std::abs(u.dot(axis))<.979f||
                        std::abs(d.dot(axis.left()))>.67f))flush();
            if(dst.size()+18>last)break;
            float growth=patch(p,.031f);
            float h=std::clamp(.97f+1.07f*growth+.56f*patch(p,.102f)+.75f*grain(seed+7),1.07f,3.19f);
            XY stem=p+u.left()*((grain(seed+1)-.5f)*1.15f+.49f*(patch(p,.073f)-.5f))+
                  u*((grain(seed+5)-.5f)*.69f);
            if(room.free(p,h+1.31f)){
                if(count.hedge>=maxStems){flush();continue;}
                if(!clear(stem,true,h)||!room.free(stem,h)){
                    if(!clear(p,true,h)){flush();continue;}
                    stem=p;
                }
                auto foot=ground(page,land,stem);
                if(foot.grade()>.59f){flush();continue;}
                // As in the original home hedge pass, record a TreeLab
                // root and contact at the measured location. The low
                // shoulder provides the CPU-visible continuous outline.
                page.facade.woody.push_back({stem.x,stem.y,foot.z-.135f,h+.135f,
                    h*(1.27f+.64f*grain(seed+16)),seed,UINT32_MAX,uint8_t(12+seed%3u)});
                room.occupy(stem,h);++count.hedge;
            }
            if(!length){start=end=p;axis=u;key=seed;}
            else{
                XY step=p-start;
                if(step.dot(step)<.38f){flush();continue;}
                end=p;axis=step*(1.f/step.length());
            }
            ++length;
        }
        flush();
    }
    // A field line alone must never create an obstacle. Fit a narrow
    // principal axis through the 5 m return cells on both sides of this
    // measured root. The two-cell gutter makes the estimate local to the
    // owner page even at a boundary. Reject deep woods and broad clumps.
    void connect(){
        int n=int(grove::hashAt(page.x,page.y)%14400u);
        for(int scan=0;scan<14400&&count.links<linkLimit(tier)&&dst.size()+24<=last;
            scan++,n=(n+2191)%14400){
            int x=n%120,y=n/120,k=(y+2)*pitch+x+2;
            int h=cells[k],m=survey.mask[k];
            if(h<3||h>19||marked[k]||(m&(Keep|Managed|Wood)))continue;
            bool field=false,edge=false;
            for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
                int q=k+j*pitch+i;
                edge|=(survey.mask[q]&Rim)!=0;
                field|=(survey.mask[q]&Field)!=0;
            }
            if(!field||!edge)continue;
            // Work in cell units until a line has survived the fit.
            int xx=0,xy=0,yy=0,u=0,v=0,low=0,tall=0;
            XY delta[24];
            for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++)if(i||j){
                int q=k+j*pitch+i,c=cells[q];
                if(c<3||c>=64||(survey.mask[q]&(Keep|Managed)))continue;
                if(c>21||(survey.mask[q]&Wood)){++tall;continue;}
                xx+=i*i;xy+=i*j;yy+=j*j;u+=i;v+=j;
                delta[low++]={float(i),float(j)};
            }
            if(low<2||low>11||tall>4)continue;
            // A centered covariance preserves the orientation along a
            // diagonal staircase. Narrower sites can also keep a taller
            // specimen overhanging the mixed hedge.
            xx=xx*(low+1)-u*u;xy=xy*(low+1)-u*v;yy=yy*(low+1)-v*v;
            float q=float((xx-yy)*(xx-yy)+4*xy*xy),sum=float(xx+yy);
            if(sum<=0||q<.415f*sum*sum)continue;
            float angle=.5f*atan2f(2.f*xy,float(xx-yy));
            XY axis{cosf(angle),sinf(angle)},normal=axis.left();
            float negative=5,positive=5;
            for(int i=0;i<low;i++){
                float cross=delta[i].dot(normal),along=axis.dot(delta[i]);
                if(std::abs(cross)>.89f)continue;
                if(along<-.57f)negative=std::min(negative,-along);
                if(along>.57f)positive=std::min(positive,along);
            }
            if(std::max(negative,positive)>2.28f||std::min(negative,positive)>1.49f)continue;
            XY centre{page.x+5*x+2.5f,page.y+5*y+2.5f};
            unsigned seed=grove::hashAt(page.x/5+x,page.y/5+y)^0x93bceb23u;
            float offset=std::clamp((u*normal.x+v*normal.y)*4.1f/(low+1),-1.43f,1.43f);
            XY p=centre+normal*offset;
            if(!clear(p,true))continue;
            // The existing stem is located in the principal cell. Span
            // at most half a diagonal towards each next measured cell.
            float a=std::min(3.61f,2.5f*negative),b=std::min(3.61f,2.5f*positive);
            auto tip=[&](float along){
                XY r=p+axis*along;
                return XY{std::clamp(r.x,page.x+.12f,page.x+599.88f),
                          std::clamp(r.y,page.y+.12f,page.y+599.88f)};
            };
            XY left=tip(-a+.68f),right=tip(b-.68f);
            if(!clear(left,true)||!clear(right,true))continue;
            auto f=ground(page,land,p);
            if(f.grade()>.51f)continue;
            float height=std::clamp(h*.39f,1.22f,2.68f);
            // Never replace a recorded gap with an invented leader. New
            // root centres must have a return in their own 5 m cell.
            bool covered=false;
            for(int i=0;i<3;i++){
                unsigned key=seed+1009u*(i+3);
                float d=i==0?0.f:i==1?-a*.61f:b*.61f;
                XY r=tip(d+(grain(key+18)-.5f)*.86f)+normal*((grain(key+1)-.5f)*1.22f);
                if(!clear(r,true,height+.55f))continue;
                int c=cells[index(r)];
                if(c<3||c>21)continue;
                if(!room.free(r,height+.48f)){covered=true;continue;}
                if(count.linked>=stemLimit(tier))continue;
                float top=std::min(height+.34f,c*.47f)*(.83f+.24f*grain(key+2));
                auto root=ground(page,land,r);
                if(root.grade()>.55f)continue;
                page.facade.woody.push_back({r.x,r.y,root.z-.115f,top+.115f,
                    top*(1.29f+.6f*grain(key+3)),key,UINT32_MAX,uint8_t(12+key%3u)});
                room.occupy(r,top);++count.linked;covered=true;
            }
            if(!covered)continue;
            bay(left,right,axis,seed,height);
            // Suppress parallel copies from a second band of low cells.
            for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)
                if(std::abs(i*axis.x+j*axis.y)<.67f)marked[k+j*pitch+i]=1;
        }
    }
    // A clipped bend can fail the wider covariance fit. Follow two
    // opposing limbs through the centre, with a narrower tolerance when
    // that centre is a sub-1.48 m laser return. Never invent a centre
    // in the open gap between two planted ends. At least one limb must
    // be immediately adjacent, and a path or gate breaks the trace.
    void bend(int x,int y,int k){
        bool shortRow=!cells[k];
        auto weak=survey.low(k);
        if(shortRow&&!weak)return;
        if(count.links>=linkLimit(tier)||dst.size()+24>last)return;
        if(cells[k]>21||marked[k]||(survey.mask[k]&(Keep|Managed|Wood)))return;
        bool field=false,edge=false;
        struct Limb{XY d;float radius;int h;};
        Limb limbs[24];
        int n=0,tall=0;
        for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++)if(i||j){
            int z=k+j*pitch+i,c=cells[z],m=survey.mask[z];
            if(std::abs(i)<=1&&std::abs(j)<=1){
                field|=(m&Field)!=0;edge|=(m&Rim)!=0;
            }
            if(c<3||c>=64||(m&(Keep|Managed)))continue;
            int r=i*i+j*j;
            bool high=c>21||(m&Wood);
            if(high)++tall;
            if(r>5||(shortRow&&high))continue;
            limbs[n++]={{float(i),float(j)},std::sqrt(float(r)),high?0:c};
        }
        if(!field||!edge||n<2||n>(shortRow?8:12)||tall>(shortRow?3:8))return;
        float best=0,la=0,lb=0;XY a{},b{};
        for(int i=0;i<n;i++)for(int j=0;j<i;j++){
            const auto& l=limbs[i];const auto& r=limbs[j];
            if(!l.h&&!r.h)continue;
            if(std::min(l.radius,r.radius)>1.43f)continue;
            float match=-l.d.dot(r.d)/(l.radius*r.radius);
            if(match<(shortRow?.855f:.698f))continue;
            float score=match-.136f*(l.radius+r.radius)+(l.h&&r.h?.09f:0.f);
            if(score>best){a=l.d;b=r.d;la=l.radius;lb=r.radius;best=score;}
        }
        if(best<=0)return;
        XY axis=b-a;
        axis=axis*(1.f/axis.length());
        XY normal=axis.left();
        int connected=0,across=0;
        for(int i=0;i<n;i++){
            auto& leaf=limbs[i];
            float cross=std::abs(normal.dot(leaf.d));
            if(cross<.79f&&leaf.h)++connected;
            if(cross>.83f&&leaf.radius<1.48f)++across;
        }
        if(connected<(shortRow?2:1)||across>(shortRow?1:2))return;
        unsigned seed=grove::hashAt(page.x/5+x,page.y/5+y)^0xdf4a975bu;
        float offset=normal.dot(a+b)*1.18f+.61f*(grain(seed)-.5f);
        XY p{page.x+x*5.f+2.5f,page.y+y*5.f+2.5f};
        p=p+normal*std::clamp(offset,-1.41f,1.41f);
        if(!clear(p,true))return;
        auto fieldUse=page.pasture[page.cell(p.x,p.y)];
        if(shortRow&&(fieldUse&255)>=96&&(fieldUse>>8)>4)return;
        float h=shortRow?.7f+weak*.1f:std::clamp(float(cells[k])*.39f,1.18f,2.79f);
        // Half-distance arms keep foliage on the measured portion,
        // even on a corner flanked by a much taller standard.
        XY from=p+a*std::min(1.911f,2.83f/la),to=p+b*std::min(1.911f,2.83f/lb);
        if(!clear(from,true)||!clear(to,true))return;
        auto f=ground(page,land,p);
        if(f.grade()>.52f)return;
        if(room.free(p,h+.69f)){
            if(count.linked>=stemLimit(tier))return;
            float top=h*(.89f+.146f*grain(seed+9));
            if(!clear(p,true,top))return;
            page.facade.woody.push_back({p.x,p.y,f.z-.105f,top+.105f,
                    top*(1.51f+.35f*grain(seed+2)),seed,UINT32_MAX,uint8_t(12+seed%3u)});
            room.occupy(p,top);++count.linked;
            if(shortRow)++count.recovered;
        }
        auto before=count.links;
        bay(from,to,axis,seed,h);
        if(count.links!=before){
            ++count.bends;
            if(shortRow)++count.clipped;
        }
        for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)
            if(std::abs(i*axis.x+j*axis.y)<.59f)marked[k+j*pitch+i]=1;
    }
    void fragments(){
        int n=int(grove::hashAt(page.x,page.y)%14400u);
        for(int scan=0;scan<14400&&count.links<linkLimit(tier)&&dst.size()+24<=last;
            scan++,n=(n+2191)%14400){
            int x=n%120,y=n/120,k=(y+2)*pitch+x+2;
            if(!cells[k]&&!survey.low(k))continue;
            if(cells[k]>21||marked[k]||(survey.mask[k]&(Keep|Managed|Wood)))continue;
            // Check that this is a margin before searching for the bend.
            if(!((survey.mask[k-1]|survey.mask[k+1]|survey.mask[k]|survey.mask[k-pitch]|
                  survey.mask[k+pitch]|survey.mask[k+pitch+1]|survey.mask[k+pitch-1]|
                  survey.mask[k-pitch+1]|survey.mask[k-pitch-1])&Rim))continue;
            bend(x,y,k);
        }
    }
    // Mapped scrub on low returns and isolated heathy ground. Preserve
    // open crop interiors even inside a broader, older habitat polygon.
    void thicket(XY p,int k,unsigned seed){
        auto roll=[&](unsigned i){return grain(seed+201+i);};
        bool heath=survey.mask[k]&WildGrass;
        if((survey.mask[k]&Wood)||roll(1)>(heath?.059f:.104f)*tier)return;
        if(count.scrub>=scrubLimit(tier)||!clear(p,true))return;
        float band=patch(p,.057f);
        if(roll(2)>.19f+.97f*band)return;
        auto field=page.pasture[page.cell(p.x,p.y)];
        if((field&255)>=96)return;
        float head=(heath?.54f:.79f)+(.67f*band+.59f*roll(3))*(heath?.77f:1.f);
        for(int n=0;n<3&&count.scrub<scrubLimit(tier);n++){
            XY at=p+XY{roll(4+2*n)-.5f,roll(5+2*n)-.5f}*(n?4.65f:2.74f);
            if(!clear(at,true)||!(survey.mask[index(at)]&Scrub))continue;
            if((page.pasture[page.cell(at.x,at.y)]&255)>=96)continue;
            float h=std::max(.62f,head*(n?.51f+.47f*roll(10+n):1.f));
            if(shrub(at,h,1.32f+.63f*roll(13+n),1.08f,seed+1723u*n,count.scrub)){
                XY fringe=at+XY{roll(51+n)-.5f,roll(56+n)-.5f}*2.81f;
                bed(fringe,seed+1927u*(n+1),.97f);
            }
        }
    }
    void vegetation(){
        hedges();
        connect();
        fragments();
        // Co-prime stride gives all parts of dense pages a chance before
        // reaching the per-page cap. The position of every candidate is
        // still fixed in world metres.
        int k=int(grove::hashAt(page.x,page.y)%14400u);
        float density=.43f+.25f*tier;
        for(int scan=0;scan<14400;scan++,k=(k+2191)%14400){
            if(dst.size()+18>last||(count.wood+count.thorn+count.scrub>=woodyLimit&&count.grass()>=grassLimit))break;
            int i=k%120,j=k/120,at=i+2+pitch*(j+2);
            int c=cells[at],m=survey.mask[at];
            if(c>7||(m&Keep)||((m&Managed)&&!(m&Scrub)))continue;
            auto seed=grove::hashAt(page.x/5+i,page.y/5+j)^0x6e339d4bu;
            auto roll=[&](unsigned s){return grain(seed+s);};
            XY p{page.x+i*5.f+2.5f,page.y+j*5.f+2.5f};
            if(m&Scrub)thicket(p,at,seed^0xb51a0a47u);
            bool edge=m&Rim;
            if(count.wood+count.thorn+count.scrub<woodyLimit&&roll(1)<.87f*density){
                XY normal{0,0};int high=0,low=0;
                for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++)if(u||v){
                    int other=at+pitch*v+u,h=cells[other];
                    if(h>=64||h<3)continue;
                    if(h>=10&&(survey.mask[other]&Wood)){
                        normal=normal+XY{float(u),float(v)};++high;
                    }else if(h<17)++low;
                }
                if(high&&normal.dot(normal)>.5f){
                    normal=normal*(1.f/normal.length());
                    float cover=patch(p,.043f);
                    XY q=p+normal*(.36f+1.37f*roll(2))+normal.left()*(3.56f*(roll(3)-.5f));
                    if(roll(4)<.32f+.76f*cover+((m&Wood)?.19f:0)){
                        float h=1.05f+1.58f*roll(6)+.36f*cover;
                        if(shrub(q,h,1.40f+.28f*roll(7),.81f+.12f*roll(8),seed,count.wood)){
                            // Step the lower storey down the sunny side of
                            // the canopy, allowing for the local slope.
                            auto foot=q-normal*(1.31f+.92f*roll(10))+normal.left()*(3.08f*(roll(11)-.5f));
                            if(roll(9)<.43f+.14f*tier)
                                shrub(foot,std::max(.62f,h*(.39f+.21f*roll(12))),1.69f,1.01f,seed+719u,count.wood);
                            if(roll(129)<.12f+.119f*tier&&branch.size()+18<=reserve){
                                XY at=foot-normal*(.38f+1.2f*roll(193));
                                if(clear(at,true)&&(page.pasture[page.cell(at.x,at.y)]&255)<96)
                                    sprig(at,normal.left(),.48f+.82f*roll(194),
                                          1.03f+.81f*roll(195),seed+2113u,true);
                            }
                            if(roll(13)<.22f+.154f*tier){
                                if(roll(110)<.37f)bed(foot-normal*1.04f,seed+831u,.86f);
                                for(int r=0;r<1+int(3*roll(14));r++){
                                    XY base=foot-normal*(.81f+1.44f*roll(132+r))
                                           +normal.left()*(3.15f*(roll(144+r)-.5f));
                                    tuft(base,.38f+.47f*roll(123+r),2.64f,.84f,
                                         seed+2407u*(r+1),count.bracken);
                                }
                            }
                        }
                    }
                }else if(low>=2&&edge&&c>=3&&roll(6)<.61f){
                    // A parcel edge alone is not a hedge. Require a low
                    // return in this cell and two more at the same boundary.
                    XY q=p+XY{roll(7)-.5f,roll(8)-.5f}*3.42f;
                    shrub(q,.79f+.30f*c,1.38f,.96f,seed,count.thorn);
                }
            }
            if(c||count.grass()>=grassLimit)continue;
            if(edge&&roll(16)<.205f*density){
                auto trial=p+XY{roll(17)-.5f,roll(18)-.5f}*3.6f;
                auto a=page.pasture[page.cell(trial.x,trial.y)];
                if((a&255)&&((a>>8)>4||(a&255)>=192))continue;
                // Follow the headland's local major axis, including at
                // diagonal edges between adjacent occupied fields. At a
                // corner or junction the eigenvalues may tie.
                int xx=0,yy=0,xy=0;
                for(int v=-2;v<=2;v++)for(int u=-2;u<=2;u++)
                    if(survey.mask[at+pitch*v+u]&Rim){xx+=u*u;yy+=v*v;xy+=u*v;}
                float a0=xx==yy&&!xy?3.14159265f*roll(22):.5f*atan2f(2.f*xy,float(xx-yy));
                XY tangent{cosf(a0),sinf(a0)};
                float band=patch(trial,.042f);
                if(roll(24)>.13f+.96f*band)continue;
                for(int q=0;q<3+int(4*roll(25));q++){
                    float u=(.74f+.71f*roll(101))*(q-1.79f)+.68f*roll(83+q);
                    auto r=trial+tangent*u+tangent.left()*(1.54f*(roll(90+q)-.5f));
                    tuft(r,.36f+.49f*roll(30+q),2.13f+1.22f*roll(36+q),.92f+.21f*band,seed+733u*q,count.margin);
                }
                if(roll(38)<.18f)chips(trial,seed+149u);
                continue;
            }
            if((m&Wood)||roll(41)>.58f*density)continue;
            unsigned crop=page.pasture[page.cell(p.x,p.y)]&255;
            if(crop>=96||!dry(p,false))continue;
            Foot f=ground(page,land,p);
            bool natural=m&(WildGrass|Scrub);
            if(!natural&&(f.z<54.f||(f.grade()<.042f&&f.z<112.f)))continue;
            float level=elements::ease((f.z-59.f)/65.f),ridge=elements::ease((f.z-123.f)/55.f);
            float slope=elements::ease((f.grade()-.059f)/.21f);
            float main=patch(p,.0331f),local=.64f*main+.36f*patch(p,.109f);
            float cover=level*(.27f*ridge+slope*(1-.27f*ridge))*(.45f+.55f*main);
            if(natural)cover=std::max(cover,.17f+.45f*main);
            if(roll(42)>cover||roll(43)>elements::ease((local-.25f)*2.1f))continue;
            p=p+XY{roll(44)-.5f,roll(45)-.5f}*3.54f;
            for(int q=0;q<2+int(4.76f*roll(47));q++){
                XY child=p+XY{roll(50+2*q)-.5f,roll(51+2*q)-.5f}*(q?4.06f:0.f);
                float h=.35f+.51f*roll(60+q);
                tuft(child,h,2.03f+1.13f*roll(70+q),.89f+.22f*main,seed+413u*q,count.turf);
            }
            if(natural||roll(79)<.75f)bed(p,seed+463u,1.f);
            if(roll(80)<.17f)chips(p,seed+839u);
        }
    }
};
inline Counts scatter(reach::Page& t,const Land& land,const reach::Entry& entry,bool detail,Mesh& dst,
                      const std::vector<grove::Site>& leaders={}){
    if(!detail||t.core||entry.tier<1||entry.tier>3)return {};
    Survey s;
    if(!s.load(entry))return {};
    Patch patch(t,land,s,dst,entry,leaders);
    patch.vegetation();
    if(!patch.branch.empty())dst.insert(dst.end(),patch.branch.begin(),patch.branch.end());
    return patch.count;
}
inline void draw(reach::Page& t,const Land& land,const reach::Entry& entry,bool detail,Mesh& dst,
                 const std::vector<grove::Site>& leaders={}){
    scatter(t,land,entry,detail,dst,leaders);
}
} // namespace xcwild
