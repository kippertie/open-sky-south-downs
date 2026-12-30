// Check reported sidewalk segments, every page offset and ambiguous
// bends, then fit the densest samples to their own terrain triangles.
#include "ReachBuild.hpp"
#include <algorithm>
#include <cstdio>
#include <cassert>
#include <chrono>
#include <numeric>
#include <sstream>
int main(int argc,char**argv){
    if(argc!=2)return 2;
    std::string root=argv[1];
    Land land;assert(land.load(root+"/Downs.bin")&&land.region);
    reach::Region region;assert(region.load(root));
    size_t pages=0,all=0,eligible=0,joins=0,missed=0;
    size_t kinds[4]={};
    std::vector<std::pair<int,int>> order;
    auto const& map=region.pavements;
    for(unsigned id=0;id<reach::columns*reach::rows;++id){
        auto records=map.select(id);
        if(!records.n)continue;
        ++pages;all+=records.n;
        for(unsigned i=0;i<records.n;++i){
            auto r=records[i];
            assert(r.half>=48&&r.half<=190&&r.use()&&!(r.flags&0xc0));
            assert(std::min({r.ax,r.ay,r.bx,r.by})>=-610&&std::max({r.ax,r.ay,r.bx,r.by})<=30610);
            float d=std::hypot(r.ax-r.bx,r.ay-r.by)*.02f;
            assert(d>.05f&&d<8.01f);
            assert(std::max(std::abs(r.start),std::abs(r.end))*.0001f*r.half<d*.49f);
            if(r.end)++joins;
            ++kinds[r.use()];
        }
        if(!region.table[id].packed){missed+=records.n;continue;}
        eligible+=records.n;
        order.push_back({int(records.n),int(id)});
    }
    std::printf("%zu mapped records (%zu pavement, %zu crossing, %zu island) on %zu pages, %zu mitres, %zu in scenery, %zu off survey\n",all,kinds[1],kinds[2],kinds[3],pages,joins,eligible,missed);
    assert(eligible>all*.96&&all>3000000&&joins>100000);
    std::sort(order.rbegin(),order.rend());
    int tests=0;
    size_t input=0,shown=0,triangles=0,largest=0;
    double seconds=0.;
    for(unsigned i=0;i<order.size();i++){
        if(i>=55&&i%80!=27)continue;
        int id=order[i].second;
        reach::Page t;assert(t.load(region,id));
        if(t.core)continue;
        assert(t.paving.n==unsigned(order[i].first));
        input+=t.paving.n;
        for(unsigned j=0;j<t.paving.n;++j){
            auto r=t.paving[j];
            float x=(r.ax+r.bx)*.01f,y=(r.ay+r.by)*.01f;
            if(x>=0.f&&x<600.f&&y>=0.f&&y<600.f)
                assert(t.paving.near(x,y,0.f));
        }
        assert(!t.paving.near(-1,0,.2f)&&!t.paving.near(600,0,.2f));
        auto time=std::chrono::steady_clock::now();
        xcstreets::MappedWalks pavement(t,land);
        Mesh mesh;
        shown+=pavement.draw(mesh);
        seconds+=std::chrono::duration<double>(std::chrono::steady_clock::now()-time).count();
        assert(mesh.size()%3==0);triangles+=mesh.size()/3;largest=std::max(largest,mesh.size()/3);
        for(auto& v:mesh){
            auto p=v.p;
            assert(p.x>=t.x-.064f&&p.x<=t.x+600.064f&&p.y>=t.y-.064f&&p.y<=t.y+600.064f);
            assert(std::isfinite(p.z)&&p.z>-150.f&&p.z<1600.f);
        }
        ++tests;
    }
    std::printf("%d page tests, %zu of %zu permitted, %zu triangles (peak %zu), mean %.3f ms\n",
            tests,shown,input,triangles,largest,seconds*1000./std::max(1,tests));
    assert(tests>300&&shown>input*.5);
}
