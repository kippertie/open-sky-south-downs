// Trace real centre lines crossing the 600 m survey lattice. For each
// selected boundary fit the very same segment independently on both sides.
// No path through either mesh may rely on the much coarser national DEM.
#include "ReachBuild.hpp"
#include <cassert>
#include <algorithm>
#include <cstdio>
#include <vector>
#include <set>

namespace {
using namespace xcstreets;
using namespace reach;
constexpr int bound=600*32;
struct Sample{unsigned id,index;int dx,dy;uint32_t key;};
struct Count{
    size_t segments=0,edges=0,drawn=0,filtered=0,partial=0;
    size_t sides=0,vertices=0,native=0,pitchChange=0,spanning=0;
    float maxHeight=0,discrepancy=0,overhang=0,chord=0;
    size_t submerged=0,floating=0;
};
// Check every arrangement of dry and wet samples at distances of one and
// two cells on the two axes. The four corners have four independent owners.
void checkDrains(){
    constexpr int span=reach::size/2, apron=side-span;
    std::vector<uint8_t> shore(texels,106),road(texels,150);
    auto classify=[&](int x,int y,int bits) {
        const int dx[]={-2,-1,1,2,0,0,0,0},dy[]={0,0,0,0,-2,-1,1,2};
        for(int q=0;q<8;q++){
            const int u=x+dx[q],v=y+dy[q];
            if(u>=0&&u<side&&v>=0&&v<side)shore[v*side+u]=bits&(1<<q)?249:106;
        }
        return coveredDrain(shore.data(),road.data(),x,y);
    };
    for(int bits=0;bits<256;++bits){
        const bool supported=((bits&3)&&(bits&12))||((bits&48)&&(bits&192));
        assert(classify(101,93,bits)==supported);
        for(int i=0;i<apron;i++){
            assert(classify(i,93,bits)==classify(i+span,93,bits));
            assert(classify(101,i,bits)==classify(101,i+span,bits));
            for(int j=0;j<apron;j++){
                bool ref=classify(i,j,bits);
                assert(ref==classify(i+span,j,bits));
                assert(ref==classify(i,j+span,bits));
                assert(ref==classify(i+span,j+span,bits));
            }
        }
    }
    // Water fringed with dry grass on both banks must stay open.
    std::fill(road.begin(),road.end(),0);
    assert(!classify(101,93,255));
    std::puts("All 256 drain neighbourhoods agree at shared edges and corners.");
}
struct Edge{float low=1.e8f,high=-1.e8f;bool any=false;};
Segment at(Index idx,unsigned k){
    assert(k<idx.count);
    Segment s;std::memcpy(&s,idx.bytes+k*sizeof(s),sizeof(s));
    return s;
}
bool same(const Segment& a,const Segment& b){
    return a.kind==b.kind&&a.key==b.key&&a.phase==b.phase&&a.half==b.half
        &&a.ax==b.ax&&a.ay==b.ay&&a.bx==b.bx&&a.by==b.by;
}
Edge draw(Count& count,const Page& page,const Land& land,const Segment& s,bool vertical,float seam,
          float centre,bool baseline){
    Edge contact;
    Mesh m;
    Ground surface{page,land,airdrome::tile(page.x,page.y)};
    surface.segment(m,s);
    assert(m.size()%3==0);
    if(m.empty())return contact;
    for(auto& p:m){
        assert(std::isfinite(p.p.x+p.p.y+p.p.z+p.n.x+p.n.y+p.n.z));
        float excess=std::max({page.x-p.p.x,p.p.x-(page.x+600),page.y-p.p.y,p.p.y-(page.y+600)});
        if(excess>count.overhang){
            std::printf("Page %d kind %d, edge error %.8g at %.8g %.8g, material %.1f\n",page.id,s.kind,excess,p.p.x-page.x,p.p.y-page.y,p.n.z);
            count.overhang=excess;
        }
        if(p.n.z==6.f||p.n.z==15.f)continue;
        float real=xcgardens::groundAt(page,land,{p.p.x,p.p.y});
        float lift=p.p.z-real;
        count.maxHeight=std::max(count.maxHeight,std::abs(lift));
        ++count.vertices;
        float across=vertical?p.p.x:p.p.y,along=vertical?p.p.y:p.p.x;
        if(std::abs(across-seam)<.0001f){
            contact.any=true;
            contact.low=std::min(contact.low,along);
            contact.high=std::max(contact.high,along);
        }
    }
    if(contact.any){
        ++count.sides;
        // Both halves must meet at the track, except deliberate exclusions.
        assert(contact.low<=centre+.22f&&contact.high>=centre-.22f);
        if(page.native)++count.native;
        if(baseline)assert(s.kind==16&&contact.high-contact.low>3.f);
    }
    return contact;
}
void exercise(const Region& region,const Land& land,Sample v,Count& tally,bool baseline=false){
    Page a,b;
    unsigned peer=unsigned(int(v.id)+v.dx+v.dy*columns);
    assert(a.load(region,v.id)&&b.load(region,peer));
    Index ia(region.table[v.id]),ib(region.table[peer]);
    StreetJoints own(ia,&a),next(ib,&b);
    auto s=own.roads[v.index],shift=s;
    shift.ax-=bound*v.dx;shift.bx-=bound*v.dx;
    shift.ay-=bound*v.dy;shift.by-=bound*v.dy;
    const Segment* found=nullptr;
    for(const auto& t:next.roads)if(same(t,shift)){
        assert(t.lx==s.lx&&t.ly==s.ly&&t.rx==s.rx&&t.ry==s.ry);
        found=&t;break;
    }
    assert(found&&"Segment was dropped when crossing the page edge");
    auto p=XY{s.ax/32.f,s.ay/32.f},q=XY{s.bx/32.f,s.by/32.f};
    bool vertical=v.dx!=0;float boundary=(v.dx+v.dy>0?600.f:0.f);
    float r=(boundary-(vertical?p.x:p.y))/(vertical?q.x-p.x:q.y-p.y);
    assert(r>0&&r<1);
    auto crossing=p+(q-p)*r;
    float seam=(vertical?a.x:a.y)+boundary;
    float centre=vertical?a.y+crossing.y:a.x+crossing.x;
    Edge first=draw(tally,a,land,s,vertical,seam,centre,baseline);
    Edge second=draw(tally,b,land,*found,vertical,seam,centre,baseline);
    if(!first.any&&!second.any){
        // An explicit exclusion on both sides (e.g. a deck replacing the
        // road bed) is not an interruption caused by survey ownership.
        assert(!baseline);
        auto omit=[&](const Page& t,const Segment& s){
            Ground g{t,land,airdrome::tile(t.x,t.y)};
            XY a{t.x+s.ax/32.f,t.y+s.ay/32.f},b{t.x+s.bx/32.f,t.y+s.by/32.f};
            XY mid=(a+b)*.5f;
            int route=g.route(mid);
            return !g.clear(mid)||route==225||(s.kind==16&&route>=155);
        };
        assert(omit(a,s)&&omit(b,*found));
        ++tally.filtered;return;
    }
    if(!first.any||!second.any){
        assert(!baseline);
        if(tally.partial<6)std::printf("One side missing, %u %u kind %d index %d\n",v.id,peer,s.kind,v.index);
        ++tally.partial;return;
    }
    ++tally.drawn;
    tally.pitchChange+=a.pitch()!=b.pitch();
    tally.discrepancy=std::max({tally.discrepancy,std::abs(first.low-second.low),std::abs(first.high-second.high)});
    for(int i=1;i<=11;++i){
        float f=i/12.f;
        float u=std::max(first.low,second.low),w=std::min(first.high,second.high);
        assert(u<w);
        float at=u+f*(w-u);
        XY xy=vertical?XY{seam,at}:XY{at,seam};
        float za=xcgardens::groundAt(a,land,xy),zb=xcgardens::groundAt(b,land,xy);
        // At the exact handover the same chord is used by both grids.
        tally.chord=std::max(tally.chord,std::abs(za-zb));
    }
    // Estimate what the former off-page sampler would have used at the
    // far end of this segment, keeping the same elevation and bias.
    auto end=r<.5f?p:q;
    if((vertical?std::abs(end.x-boundary):std::abs(end.y-boundary))>.3f){
        XY xy{a.x+end.x,a.y+end.y};
        float prior=float(land.height(xy.x,xy.y));
        float terrain=xcgardens::groundAt(b,land,xy);
        ++tally.spanning;
        if(prior-terrain<-.1f)++tally.submerged;
        if(prior-terrain>.1f)++tally.floating;
    }
}
}
int main(int argc,char** argv){
    if(argc<2)return 2;
    std::setvbuf(stdout,nullptr,_IOLBF,0);
    unsigned cap=argc>2?std::max(4,atoi(argv[2])):750;
    std::string root=argv[1];
    Land land;assert(land.load(root+"/Downs.bin")&&land.region);
    Region region;assert(region.load(root));
    checkDrains();
    // A covered drain whose lane lies 5.5 m into the neighbouring survey.
    // Require real road geometry on both sides, even in the smaller smoke test.
    Count culvert;
    exercise(region,land,{1537226,36,0,-1,0},culvert);
    assert(culvert.drawn==1&&culvert.sides==2&&culvert.discrepancy<.18f);
    // Compare fractional positions through the entire eight-metre apron.
    // Both adjoining surveys must address exactly the same two-metre cell.
    Page p,q;
    p.x=-600;p.y=0;q.x=0;q.y=600;
    for(int offset=-255;offset<256;offset++){
        float d=offset/32.f;
        assert(p.cell(d,0)%side-q.cell(d,600)%side==300);
        assert(p.cell(-600,d+600)/side-q.cell(0,d+600)/side==300);
    }
    std::vector<Sample> pairs[2];
    Count tally[2],fixed;
    for(unsigned id=0;id<region.table.size();id++){
        const auto& row=region.table[id];
        if(!row.tier||!row.packed)continue;
        Index idx(row);
        for(unsigned i=0;i<idx.count;++i){
            auto s=at(idx,i);
            int k=s.kind==16;
            ++tally[k].segments;
            int dx=std::min(s.ax,s.bx)<0?-1:std::max(s.ax,s.bx)>bound?1:0;
            int dy=std::min(s.ay,s.by)<0?-1:std::max(s.ay,s.by)>bound?1:0;
            if(!dx&&!dy)continue;
            ++tally[k].edges;
            // Test isolated edges with a measurable overlap on both sides.
            if(dx&&dy)continue;
            int edge=dx+dy>0?bound:0;
            int x=(dx?s.ax:s.ay)-edge,y=(dx?s.bx:s.by)-edge;
            if(x*y>=0||std::min(std::abs(x),std::abs(y))<10)continue;
            int n=int(id)+dx+dy*columns;
            if(n<0||unsigned(n)>=region.table.size()||!region.table[n].packed||!region.table[n].tier)continue;
            unsigned seed=fieldwork::hash(67213u*id+2451u*i+53u);
            Sample item{id,i,dx,dy,seed};
            if(id==281461&&k&&dx==1&&std::min(s.ay,s.by)>340*32&&std::max(s.ay,s.by)<420*32)
                exercise(region,land,item,fixed,true);
            pairs[k].push_back(item);
        }
    }
    std::printf("Basingstoke, %zu continuous rail crossings, worst width difference %.4f m\n",fixed.drawn,fixed.discrepancy);
    assert(fixed.drawn==4&&fixed.discrepancy<.015f);
    for(int k=0;k<2;k++){
        auto& q=pairs[k];
        auto& c=tally[k];
        assert(q.size()>cap);
        std::nth_element(q.begin(),q.begin()+cap,q.end(),[](Sample a,Sample b){return a.key<b.key;});
        for(unsigned i=0;i<cap;++i)exercise(region,land,q[i],c);
        std::printf("%s, %zu records, %zu over edges, %u samples, %zu continuous, %zu deliberately filtered, %zu one-sided. %zu vertices, %zu native sides, %zu mixed pitches. Peak offset %.4f m, edge disagreement %.4f m. Previous coarse estimate below %zu above %zu of %zu.\n",
            k?"Rail":"Road",c.segments,c.edges,cap,c.drawn,c.filtered,c.partial,c.vertices,c.native,c.pitchChange,
            c.maxHeight,c.discrepancy,c.submerged,c.floating,c.spanning);
        std::printf("Max error from page edge %.7g, max chord difference %.7g.\n",c.overhang,c.chord);
        // At the far edge of the map a float coordinate can be spaced
        // 62.5 mm apart. A clip right at the false origin can accumulate
        // sub-millimetre error on the final interpolation.
        assert(c.drawn>=cap*.8&&c.sides&&c.vertices);
        assert(c.overhang<.0001f&&c.chord<.025f&&c.discrepancy<.18f);
        assert(c.partial==0&&c.drawn+c.filtered==cap);
    }
    std::puts("Complete");
}
