// Cross-check the per-frame crop clearance index against full segment
// scans. Also probe one planted path centre on each suitable close page.
#include "Scene.hpp"
#include "Ridge.hpp"
#include "FieldLife.hpp"
#include "ReachBuild.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <array>
#include <algorithm>
using namespace xcfootways;

static void synthetic(const Land& land){
    reach::Window w;
    w.data=std::make_shared<reach::Region>();
    w.data->table.resize(1);
    auto& e=w.data->table.front();
    e.tier=3;
    w.cache[0]=std::make_shared<reach::Page>();
    auto& t=*w.cache[0];
    t.id=0;t.x=30000;t.y=12000;
    t.map.assign(reach::texels,255);
    t.facade.draw=t.relief.draw=true;
    Record roads[]={{0,30000,60000,30000,Foot,3,11,58,0,0},
                    {0,0,60000,60000,Bridle,3,20,22,0,0},
                    {0,60000,60000,0,Track,3,30,23,0,0},
                    {0,30100,30600,30100,Foot,3,9,8,0,126}};
    e.footways={(const uint8_t*)roads,sizeof(roads)};
    StalkClearance c;
    auto reset=[&](){c.gather(w,land,30300,12300);};
    reset();
    assert(c.edge.size()==4);
    assert(c.growth(30200,12300).amount==1.f); // outside current window
    assert(c.growth(30262,12300).amount==0.f);
    assert(c.growth(30262,12302.9f).amount==1.f);
    float previous=0;
    for(int i=0;i<=124;i++){
        auto g=c.growth(30262,12300-i*.01f);
        assert(g.amount>=previous-.01f&&g.amount<previous+.07f);
        if(g.amount>0.f&&g.amount<1.f)assert(g.lean.y<0);
        previous=g.amount;
    }
    assert(previous==1.f);
    auto brute=c;
    brute.head.fill(-1);brute.links.clear();
    for(int i=0;i<int(brute.edge.size());++i)brute.links.push_back({i,i-1});
    brute.head.fill(int(brute.edge.size())-1);
    for(int i=0;i<100000;++i){
        float x=30204.f+192.f*grain(8381*i+71),y=12204.f+192.f*grain(2131*i+7);
        auto actual=c.growth(x,y),reference=brute.growth(x,y);
        assert(actual.amount==reference.amount&&actual.shoulder==reference.shoulder);
        assert(actual.lean.x==reference.lean.x&&actual.lean.y==reference.lean.y);
    }
    w.cache[1]=std::make_shared<reach::Page>();
    c.gather(w,land,30000,12300);
    assert(c.growth(30000,12300).amount==0.f);
    assert(c.growth(29999.99f,12300).amount==1.f); // unloaded neighbour
    e.tier=0;reset();assert(c.edge.empty());e.tier=1;
    t.relief.draw=false;reset();assert(c.edge.empty());t.relief.draw=true;
    t.facade.draw=false;reset();assert(c.edge.empty());t.facade.draw=true;
    t.core=true;reset();assert(c.edge.empty());t.core=false;
    e.footways.size--;reset();assert(c.edge.empty());e.footways.size++;
    t.id=-1;reset();assert(c.edge.empty());t.id=10;reset();assert(c.edge.empty());t.id=0;
    c.gather(w,land,1000,5000);assert(c.edge.empty());
    reset();assert(c.edge.size()==4);
    using Clock=std::chrono::steady_clock;
    std::vector<double> times;
    double sum=0;
    for(int i=0;i<301;++i){
        auto start=Clock::now();
        reset();
        for(int j=0;j<10000;++j){
            float x=30230.f+.62f*(j%197),y=12260.f+1.63f*(j/197);
            auto g=c.growth(x,y);
            sum+=g.amount+.71*g.shoulder;
        }
        times.push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
    }
    std::sort(times.begin(),times.end());
    assert(sum>0.);
    printf("Synthetic 4-way gather + 10000 roots, median %.2f us, p95 %.2f us\n",times[150],times[285]);
    w.data.reset();reset();assert(c.edge.empty());
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    std::string root=argv[1];
    Land land;
    assert(land.load(root+"/Downs.bin"));
    synthetic(land);
    auto scene=std::make_unique<Scene>();
    auto& w=scene->district;
    w.data=std::make_shared<reach::Region>();
    assert(w.data->load(root));
    std::array<size_t,8> probes{};
    StalkClearance c;
    for(size_t id=0;id<w.data->table.size();++id){
        auto& e=w.data->table[id];
        if(!e.tier||!e.footways.size)continue;
        auto& current=w.cache[reach::Window::slot(id%reach::columns,id/reach::columns)];
        current=std::make_shared<reach::Page>();
        auto& t=*current;
        assert(t.load(*w.data,int(id)));
        t.relief.draw=t.facade.draw=true;
        for(unsigned i=0;i<e.footways.size;i+=sizeof(Record)){
            Record r;std::memcpy(&r,e.footways.data+i,sizeof r);
            if(r.kind<Foot||r.kind>Steps||r.kind==24)continue;
            XY a{t.x+.01f*r.x,t.y+.01f*r.y},b{t.x+.01f*r.u,t.y+.01f*r.v};
            if((a-b).length()<8)continue;
            XY p=(a+b)*.5f;
            if(p.x<t.x+2||p.y<t.y+2||p.x>t.x+598||p.y>t.y+598||!fieldlife::plotAt(*scene,p.x,p.y))continue;
            c.gather(w,land,p.x,p.y);
            assert(c.growth(p.x,p.y).amount==0.f);
            t.facade.draw=false;
            c.gather(w,land,p.x,p.y);
            assert(c.growth(p.x,p.y).amount==1.f);
            ++probes[(t.pasture[t.cell(p.x,p.y)]>>5)&7];
            break;
        }
        current.reset();
    }
    printf("Live survey root probes by parcel class");
    for(int i=1;i<8;i++)printf(" %d=%zu",i,probes[i]);
    printf("\n");
    assert(probes[3]&&probes[4]&&probes[5]);
}
