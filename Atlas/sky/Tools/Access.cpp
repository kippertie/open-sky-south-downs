// Portable building step for door-to-street paths straddling two pages.
// Scan actual fitted entrances, use street widths, then test ground and
// competing structures in BOTH pages. Does not modify input resources.
#include "ReachBuild.hpp"
#include <atomic>
#include <cassert>
#include <chrono>
#include <future>
#include <set>
#include <map>
#include <tuple>
#include <sstream>
using ridge::XY;
using reach::DoorPath;
using namespace xcgardens;
namespace {
struct Row {
    DoorPath first,second;
};
using Rows=std::vector<Row>;
constexpr double range=18.;
XY origin(int id){
    return {float(reach::west+(id%reach::columns)*600),float(reach::south+(id/reach::columns)*600)};
}
bool inside(XY p,float m){
    return p.x>=m&&p.x<600-m&&p.y>=m&&p.y<600-m;
}
// Avoid inflating pages which cannot have a doorway near a seam.
bool candidate(const reach::Entry& entry){
    if(!entry.tier||!entry.packed)return false;
    for(unsigned i=0;i+20<=entry.homes.size;i+=20){
        auto* a=entry.homes.data+i;
        if((a[10]!=0&&a[10]!=7)||(a[16]>>3&7)>3)continue;
        uint16_t v[5];memcpy(v,a,10);
        int edge=std::min({int(v[0]),60000-v[0],int(v[1]),60000-v[1]});
        if(edge<2100+(v[3]+v[4])/2)return true;
    }
    return false;
}
struct Page {
    reach::Page t;
    Mesh mesh;
    int id;
    const reach::Entry& entry;
    const Land& land;
    XY base;
    xcstreets::Index streets;
    std::unique_ptr<Designer> g;
    Page(const reach::Region& region,int k,const Land& l):id(k),entry(region.table[k]),land(l),base(origin(k)),streets(entry){
        if(!t.load(region,k))throw std::runtime_error("missing page");
        if(!t.paths.empty())throw std::runtime_error("expected an input without a previous Access.bin");
        g=std::make_unique<Designer>(t,l,entry,mesh);
    }
    void testStreet(XY start,XY f,float half,float& length,float& delta,float& cosine,int& kind)const{
        const auto q=start-base;
        for(unsigned i=0;i<streets.count;i++){
            xcstreets::Segment s;
            std::memcpy(&s,streets.bytes+i*sizeof(s),sizeof(s));
            if(s.kind<3||s.kind>8||s.half<1000||s.half>7500)continue;
            XY a{s.ax/32.f,s.ay/32.f},b{s.bx/32.f,s.by/32.f};
            if(std::abs(q.x-a.x)>43.f||std::abs(q.y-a.y)>43.f)continue;
            auto axis=b-a;
            float n=axis.length();
            if(n<.08f||n>18.1f)continue;
            axis=axis*(1.f/n);
            auto v=axis.left();
            if(v.dot(f)<0)v=v*-1.f;
            if(v.dot(f)<.56f)continue;
            float d=((a-q).dot(v)-.001f*s.half)/v.dot(f);
            if(d<-.62f||d>=length)continue;
            float along=(q+f*d-a).dot(axis);
            if(along<-.38f||along>n+.38f)continue;
            length=d;delta=-half*f.left().dot(v)/v.dot(f);cosine=v.dot(f);kind=s.kind;
        }
    }
    bool clearPoint(XY point,float d,float remaining,float& z,float cosine,int kind)const{
        auto q=point-base;
        if(!inside(q,0)||g->airside(point))return false;
        auto k=t.cell(point.x,point.y);
        int r=road(t,point),use=t.plotKind(k);
        if(t.source[k]<146||t.source[2*reach::texels+k]||t.pasture[k]&255||
           (use!=0&&use!=1&&use!=2&&use!=4&&use!=5&&use!=6))return false;
        if(use>=3&&remaining>1.9f)return false;
        if(r==44||r==104||r==138||r==210||r==225)return false;
        if(r>12&&remaining>1.91f&&!xcstreets::footwayAtKerb(r,remaining,cosine,kind))return false;
        if(g->exclusions.covers(point.x,point.y,xc::places::Solid|xc::places::Vegetation,.2f))return false;
        if(d>2.2f&&inside(q,1.84f)&&g->cover(point)>5)return false;
        float h=g->ground(point);
        if(std::isfinite(z)&&std::abs(h-z)>.297f)return false;
        z=h;return true;
    }
};
using Cell=std::unique_ptr<Page>;
void test(Page& a,Page& b,const Lot& lot,XY start,XY f,Rows& rows){
    if(b.t.core)return;
#ifdef ATLAS_PATH_DEBUG
    bool show=std::abs(start.x+502000-471400)<16&&std::abs(start.y+108000-138885)<18&&f.x<0;
    if(show)std::fprintf(stderr,"Test start %.1f %.1f direction %.1f %.1f\n",start.x+502000,start.y+108000,f.x,f.y);
#endif
    float width=.416f+.117f*ridge::grain(lot.seed+1051);
    float length=100,skew=0,cosine=1.f;int kind=0;
    a.testStreet(start,f,width,length,skew,cosine,kind);
    b.testStreet(start,f,width,length,skew,cosine,kind);
#ifdef ATLAS_PATH_DEBUG
    if(show)std::fprintf(stderr,"Street %.1f skew %.2f\n",length,skew);
#endif
    if(length<1.53f||length>range||length+std::abs(skew)>range+.98f)return;
    XY end=start+f*length;
    if(std::abs(lot.u.dot(end-lot.centre))>.5f*lot.width-.29f)return;
    if(inside(end-a.base,.78f)&&inside(start-a.base,.34f))return;
    if(!inside(end-b.base,-1.18f))return;
    if(!inside(start-a.base,-19.f)||!inside(start-b.base,-21.f))return;
    auto local=[&](Page& p,XY point){
        auto owner=lot.centre-p.base,q=point-p.base;
        return p.t.fronts.inWall(owner.x,owner.y,q.x,q.y,.085f);
    };
    for(float side:{-1.f,0.f,1.f}){
        XY door=start+f.left()*(side*(width-.05f));
        float len=length+skew*side;
        int n=int(std::ceil(len/.489f));
        float z=NAN;
        for(int j=0;j<=n;j++){
            float d=len*j/n;
            XY point=door+f*d;
            if(d>.18f&&(local(a,point)||local(b,point))){
#ifdef ATLAS_PATH_DEBUG
                if(show)std::fprintf(stderr,"Blocked by wall %.1f at %.1f %.1f\n",d,point.x+502000,point.y+108000);
#endif
                return;
            }
            Page& page=inside(point-a.base,0)?a:b;
            if(!page.clearPoint(point,d,len-d,z,cosine,kind)){
#ifdef ATLAS_PATH_DEBUG
                if(show){
                    auto k=page.t.cell(point.x,point.y);
                    std::fprintf(stderr,"Blocked at %.1f, %.1f m to go. XY %.1f %.1f road %d cover %d use %d, previous %.1f z %.1f\n",d,len-d,point.x+502000,point.y+108000,road(page.t,point),page.g->inside(point)?page.g->cover(point):-1,page.t.plotKind(k),z,page.g->ground(point));
                }
#endif
                return;
            }
        }
    }
    auto record=[&](Page& p){
        auto at=start-p.base;
        return DoorPath{uint32_t(p.id),lot.seed,at.x,at.y,f.x,f.y,width,length-.091f,skew};
    };
    rows.push_back({record(a),record(b)});
}
bool eligible(const reach::Region& region,int i,int j){
    if(!reach::valid(i,j))return false;
    auto& e=region.table[j*reach::columns+i];
    return e.packed&&e.tier&&e.homes.data;
}
void scan(Page& a,const Land& land,const reach::Region& region,Rows& rows){
    if(a.t.core||a.g->field)return;
    std::vector<Lot> lots;
    std::vector<ridge::House> yards,shops,links;
    a.g->gather(lots,yards,shops,links);
    Cell pages[4];
    for(auto& lot:lots){
        XY f=lot.u.left()*-1.f;
        XY start=lot.centre+lot.u*lot.door+f*(.5f*lot.depth);
        if(inside(start-a.base,range+1.15f)||lot.width<3.24f||lot.width>21.8f||lot.depth>24.f)continue;
        XY finish=start+f*range-a.base;
        for(int j=0;j<4;j++){
            int dx=(j==0?-1:j==1?1:0),dy=(j==2?-1:j==3?1:0);
            float d=dx?finish.x:finish.y;
            if(dx+dy<0?d>1.04f:d<598.96f)continue;
            int u=a.id%reach::columns+dx,v=a.id/reach::columns+dy;
            if(!eligible(region,u,v))continue;
            if(!pages[j])pages[j]=std::make_unique<Page>(region,v*reach::columns+u,land);
            // Test walking lines in order of increasing deviation. The
            // measured cover can hide a gap in a roadside hedge to one
            // side of the entrance. Keep the gate within this frontage.
            auto old=rows.size();
            for(float lean:{0.f,.098f,-.098f,.176f,-.176f,.276f,-.276f,.37f,-.37f}){
                auto dir=f*std::sqrt(1.f-lean*lean)+lot.u*lean;
                test(a,*pages[j],lot,start,dir,rows);
                if(rows.size()!=old)break;
            }
            if(rows.size()!=old)break;
        }
    }
}
}

namespace {
bool conflict(const DoorPath& a,const DoorPath& b){
    float m=a.half+b.half+.084f;
    XY p{a.x,a.y},q{b.x,b.y},u{a.u,a.v},v{b.u,b.v};
    if(std::abs(p.x-q.x)>a.length+b.length+m||std::abs(p.y-q.y)>a.length+b.length+m)return false;
    auto dist=[](XY p,XY a,XY u,float d){
        return ((p-a)-u*std::clamp((p-a).dot(u),0.f,d)).length();
    };
    if(std::min({dist(p,q,v,b.length),dist(p+u*a.length,q,v,b.length),
                 dist(q,p,u,a.length),dist(q+v*b.length,p,u,a.length)})<m)return true;
    auto side=[](XY p,XY q,XY v){return (q-p).dot(v.left());};
    return side(p,q,u)*side(p,q+v*b.length,u)<0&&side(q,p,v)*side(q,p+u*a.length,v)<0;
}
}
int main(int argc,char**argv){
    if(argc<4)return 1;
    auto started=std::chrono::steady_clock::now();
    std::string root=argv[1],output=argv[2];
    int jobs=std::clamp(std::stoi(argv[3]),1,14);
    auto land=std::make_unique<Land>();auto region=std::make_unique<reach::Region>();
    if(!land->load(root+"/Downs.bin")||!region->load(root)||!region->access.all.empty())return 2;
    std::set<int> chosen;
    for(int i=4;i<argc;i++){
        std::string file=argv[i];std::ifstream f(file);if(!f)return 3;
        std::string line;
        while(std::getline(f,line)){
            std::istringstream in(line);float e,n;std::string tag;
            if(!(in>>tag>>e>>n))continue;
            int x=int(e-502000-reach::west)/600,y=int(n-108000-reach::south)/600;
            for(int j=y-1;j<=y+1;j++)for(int i=x-1;i<=x+1;i++)
                if(reach::valid(i,j))chosen.insert(j*reach::columns+i);
        }
    }
    std::vector<int> list;
    for(size_t k=0;k<region->table.size();k++){
        if(argc>4&&!chosen.count(int(k)))continue;
        if(candidate(region->table[k]))list.push_back(int(k));
    }
    auto clock=[&](){return std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count();};
    std::fprintf(stderr,"Inspecting %zu occupied boundary pages on %d threads, %.1f s\n",list.size(),jobs,clock());
    std::atomic<size_t> next{},done{};
    auto work=[&](){
        Rows result;
        for(;;){
            auto i=next.fetch_add(1);if(i>=list.size())break;
            Page p(*region,list[i],*land);
            scan(p,*land,*region,result);
            auto n=done.fetch_add(1)+1;
            if(n%5000==0||n==list.size())std::fprintf(stderr,"Inspected %zu / %zu after %.1f s\n",n,list.size(),clock());
        }
        return result;
    };
    std::vector<std::future<Rows>> future;
    for(int k=0;k<jobs;k++)future.push_back(std::async(std::launch::async,work));
    Rows all;
    for(auto& f:future){
        auto rows=f.get();
        all.insert(all.end(),rows.begin(),rows.end());
    }
    // Stable order by length then position. Prefer the shortest path
    // if two doors would compete for the same kerb.
    std::sort(all.begin(),all.end(),[](const auto& a,const auto& b){
        auto key=[](const auto& r){
            return std::make_tuple(r.first.length,r.first.page,r.first.x,r.first.y,r.first.seed,r.second.page);
        };
        return key(a)<key(b);
    });
    std::map<int,std::vector<DoorPath>> byPage;
    uint32_t count=0;
    for(auto& pair:all){
        auto ok=[&](const auto& r){
            for(auto& other:byPage[r.page])if(conflict(r,other))return false;
            return true;
        };
        if(!ok(pair.first)||!ok(pair.second))continue;
        byPage[pair.first.page].push_back(pair.first);
        byPage[pair.second.page].push_back(pair.second);
        ++count;
    }
    if(!count)return 4;
    std::ofstream out(output+".partial",std::ios::binary|std::ios::trunc);
    uint32_t records=count*2;
    out.write("OSWALK01",8);out.write((const char*)&records,4);out.write((const char*)&count,4);
    for(auto& [key,v]:byPage)if(v.size())out.write((const char*)v.data(),v.size()*sizeof(DoorPath));
    out.close();
    if(!out||std::rename((output+".partial").c_str(),output.c_str())!=0)return 5;
    std::fprintf(stderr,"Accepted %u entrance paths in %zu pages (%zu candidates) in %.1f seconds\n",count,byPage.size(),all.size(),clock());
    return 0;
}
