// Isolated mesh and collision regression checks using the installed surveys.
#include "Scene.hpp"
#include "Ridge.hpp"
#include "ReachBuild.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <thread>
#include <atomic>
#include <array>
#include <vector>
#include <string>

using Clock = std::chrono::steady_clock;
struct Row {
    size_t triangles=0,objects=0,solids=0;
    double micros=0.,lowest=1.,highest=-1.;
    double packed=0.,drawn=0.,boundaries=0.,fences=0.;
    size_t tufts=0,aprons=0,approaches=0,damage=0;
    double approachLength=0.;
    bool atLimit=false;
    size_t admitted[12]{};
};
// For each emitted triangle, clip against its interpolated zero lateral
// coordinate. Union the resulting distances along the original segment.
// Both old ruts count once, and stairs and mitre end caps cannot inflate
// the result. This is geometry present after masks, before pixel shading.
double coverage(const Mesh& m,size_t start,ridge::XY a,ridge::XY b){
    using ridge::XY;
    if(start>=m.size())return 0.;
    float length=(b-a).length();
    assert(length>.20f);
    XY axis=(b-a)*(1.f/length);
    std::vector<std::pair<float,float>> ranges;
    for(size_t i=start;i<m.size();i+=3){
        float u=length,v=0;
        for(int j=0;j<3;++j){
            auto& x=m[i+j];
            auto& y=m[i+((j+1)%3)];
            if((x.n.x>0)==(y.n.x>0)&&x.n.x!=0)continue;
            float f=x.n.x==0?0:x.n.x/(x.n.x-y.n.x);
            XY p{x.p.x-a.x,x.p.y-a.y},q{y.p.x-x.p.x,y.p.y-x.p.y};
            float d=axis.dot(p+q*f);
            u=std::min(u,d);
            v=std::max(v,d);
        }
        if(v>u)ranges.push_back({std::max(0.f,u),std::min(length,v)});
    }
    std::sort(ranges.begin(),ranges.end());
    double total=0.;
    float last=0.f;
    for(auto [u,v]:ranges){
        if(v<=last)continue;
        total+=std::max(0.f,v-std::max(last,u));
        last=v;
    }
    assert(total<=length+.02);
    return total;
}
int main(int argc,char** argv){
    if(argc<2||argc>4)return 2;
#ifndef FOOTWAYS_PREVIEW
    // Exercise the shared CPU/Metal shader implementation across pixel
    // widths. The ruts must be distinct and every shoulder fade to zero.
    for(int material=16;material<=19;++material){
        for(float dp:{.0001f,.03f,.1f,.6f,1.f,2.f}){
            for(float noise:{.01f,.25f,.5f,.75f,.99f}){
                auto sample=[&](float u){
                    auto c=elements::street(u,.4f,float(material),dp,.01f,.4f,noise,.5f,.5f,.57f,.53f,.44f);
                    assert(std::isfinite(c.r+c.g+c.b+c.opacity));
                    assert(c.opacity>=0.f&&c.opacity<=1.f);
                    return c.opacity;
                };
                for(int i=0;i<=100;++i)assert(sample(i*.01f)==sample(-i*.01f));
                assert(sample(1.f)==0);
                for(float field:{-1.f,-.6f,0.f,.5f,1.f,2.f,3.f,4.f}){
                    for(int i=-10;i<=10;++i){
                        auto c=elements::street(i*.1f,field,float(material),dp,.01f,.4f,noise,
                                                1.f-noise,.83f,.57f,.53f,.44f);
                        assert(std::isfinite(c.r+c.g+c.b+c.opacity));
                        assert(c.opacity>=0.f&&c.opacity<=1.f);
                        if(abs(i)==10)assert(c.opacity==0.f);
                    }
                }
                if(noise==.5f&&dp<.05f){
#ifdef FOOTWAYS_RURAL
                    if(material==16)assert(sample(.468f)>sample(0)+.27f);
#else
                    if(material==16)assert(sample(.350f)>sample(0)+.27f);
#endif
                    else assert(sample(0)>.84f);
                }
            }
        }
    }
#endif
    const auto root=std::string(argv[1]);
    Land land;
    assert(land.load(root+"/Downs.bin"));
    reach::Region region;
    assert(region.load(root));
    std::vector<Row> rows(region.table.size());
    std::atomic<size_t> next{0};
    int step=argc>=3?std::max(1,std::atoi(argv[2])):1;
    const auto start=Clock::now();
    auto check=[&](){
        Mesh m,test;
        while(true){
            size_t id=next.fetch_add(step);
            if(id>=region.table.size())break;
            const auto& e=region.table[id];
            if(!e.tier)continue;
            auto& r=rows[id];
            // Match production by starting every terrain page with its own
            // blank state, including the choice of river triangulation.
            reach::Page p;
            assert(!p.river);
            assert(p.load(region,int(id))&&!p.core);
            assert(xcfootways::readable(p,e)==bool(e.footways.data));
            m.clear();
            xcfootways::draw(p,land,e,false,m);
            assert(m.empty());
            const auto before=Clock::now();
            xcfootways::draw(p,land,e,true,m);
            r.micros=std::chrono::duration<double,std::micro>(Clock::now()-before).count();
            if(!e.footways.data){
                assert(m.empty());
                continue;
            }
            assert(m.size()%3==0);
            r.triangles=m.size()/3;
            for(auto& v:m){
                auto q=v.p;
                assert(std::isfinite(q.x+q.y+q.z+v.n.x+v.n.y+v.n.z+v.c.x+v.c.y+v.c.z));
                assert(q.x>=p.x-5&&q.y>=p.y-5&&q.x<=p.x+605&&q.y<=p.y+605);
                assert(!(q.x>=0&&q.y>=0&&q.x<24000&&q.y<9000));
            }
            auto emit=[&](float x,float y,float ux,float uy,float l,float w,float lo,float hi){
                assert(std::abs(ux*ux+uy*uy-1.f)<.0001f&&l>0&&l<5&&w>0&&w<1&&lo<hi);
                assert(xcfootways::near(p,e,{x,y},.45f));
                ++r.solids;
            };
            xcfootways::contacts(p,land,e,emit);
            if(r.solids)assert(!m.empty());
            // Check the rendered count after all local masks, separately
            // from the number of encoded records.
            test.clear();
            xcfootways::Surface ground{p,land,airdrome::tile(p.x,p.y)};
#if defined(FOOTWAYS_RURAL)||defined(FOOTWAYS_PREVIEW)
            int limit=1120+540*e.tier;
#else
            int limit=xcfootways::barrierLimit(e.tier);
#endif
            xcfootways::Builder<decltype(emit)> build{ground,&test,emit,limit};
            auto measure=[&](float,float,float,float,float half,float,float,float){r.fences+=2*half;};
            xcfootways::Builder<decltype(measure)> fences{ground,nullptr,measure,limit};
            for(unsigned i=0;i<e.footways.size;i+=sizeof(xcfootways::Record)){
                xcfootways::Record a;
                std::memcpy(&a,e.footways.data+i,sizeof a);
                if(a.kind<xcfootways::Wire)continue;
                if(a.kind>=xcfootways::Foot)break;
                ridge::XY A{p.x+a.x*.01f,p.y+a.y*.01f},B{p.x+a.u*.01f,p.y+a.v*.01f};
                r.boundaries+=(B-A).length();
                if((B-A).dot(B-A)>.04f)fences.barrier(a,A,B);
            }
            assert(r.fences<r.boundaries+1.f);
            for(unsigned i=0;i<e.footways.size;i+=sizeof(xcfootways::Record)){
                xcfootways::Record a;
                std::memcpy(&a,e.footways.data+i,sizeof a);
                if(a.kind>xcfootways::Chicane)break;
                auto count=test.size();
                build.item(a,{p.x+a.x*.01f,p.y+a.y*.01f});
                if(test.size()!=count)++r.admitted[(a.kind==1&&(a.style&4))?11:a.kind];
            }
            r.objects=test.size()/3;
            assert(r.objects<=r.triangles);
            test.clear();
            build.objects(e);
#if !defined(FOOTWAYS_RURAL)&&!defined(FOOTWAYS_PREVIEW)
            auto begin=test.size();
            build.aprons(e);
            r.aprons=(test.size()-begin)/24;
#endif
            assert(test.size()<=m.size()&&(test.empty()||!memcmp(m.data(),test.data(),test.size()*sizeof(Vertex))));
            size_t first=test.size();
#ifdef FOOTWAYS_PREVIEW
            int budget=1580+400*e.tier;
#else
            int budget=xcfootways::pathLimit(e.tier);
#endif
            xcfootways::Trails trails{ground,test,first+size_t(3*budget)};
#if !defined(FOOTWAYS_RURAL)&&!defined(FOOTWAYS_PREVIEW)
            trails.entry=&e;
#endif
            for(unsigned i=0;i<e.footways.size;i+=sizeof(xcfootways::Record)){
                xcfootways::Record a;
                std::memcpy(&a,e.footways.data+i,sizeof a);
                if(a.kind<xcfootways::Foot)continue;
                ridge::XY A{p.x+a.x*.01f,p.y+a.y*.01f},B{p.x+a.u*.01f,p.y+a.v*.01f};
#ifndef FOOTWAYS_PREVIEW
                assert(xcfootways::pathNear(p,e,(A+B)*.5f));
#endif
                auto before=test.size();
                if(before<trails.limit)trails.way(a,A,B);
                r.packed+=(B-A).length();
                r.drawn+=coverage(test,before,A,B);
            }
            assert(test.size()<=m.size()&&test.size()<=trails.limit);
            assert(!test.size()||!memcmp(m.data(),test.data(),test.size()*sizeof(Vertex)));
#if !defined(FOOTWAYS_RURAL)&&!defined(FOOTWAYS_PREVIEW)
            r.approaches=trails.approaches;
            r.approachLength=trails.approachLength;
            assert(r.approachLength>=0&&r.approachLength<=16.*r.approaches);
#endif
            r.atLimit=test.size()==trails.limit;
            size_t tip=test.size();
            while(tip<m.size()&&crown(m[tip].kind))++tip;
            size_t grass=tip-test.size();
            assert(grass%12==0);
            r.tufts=grass/12;
            r.damage=(m.size()-tip)/3;
#if !defined(FOOTWAYS_WAYS)&&!defined(FOOTWAYS_RURAL)&&!defined(FOOTWAYS_PREVIEW)
            assert(r.damage<=size_t(xcfootways::damageLimit(e.tier)));
            for(;tip<m.size();++tip){
                auto& v=m[tip];
                assert(v.kind==elements::stalkTag());
                double above=v.p.z-ground.z({v.p.x,v.p.y});
                assert(above>=-.08&&above<.5);
            }
#else
            assert(!r.damage);
#endif
            for(size_t i=first;i<test.size();++i){
                auto& v=m[i];
                assert(v.kind==1.75f&&(v.n.z==14.f||(v.n.z>=16.f&&v.n.z<=19.f)));
#if !defined(FOOTWAYS_WAYS)&&!defined(FOOTWAYS_RURAL)&&!defined(FOOTWAYS_PREVIEW)
                if(v.n.z>=16)assert((v.n.y>=-1.001f&&v.n.y<=1.001f)||(v.n.y>=1.999f&&v.n.y<=4.001f));
#endif
                double h=v.p.z-ground.z({v.p.x,v.p.y});
                r.lowest=std::min(r.lowest,h);
                r.highest=std::max(r.highest,h);
            }
            if((id/step)%100==0){
                test.clear();
                xcfootways::draw(p,land,e,true,test);
                assert(m.size()==test.size()&&(!m.size()||!memcmp(m.data(),test.data(),m.size()*sizeof(Vertex))));
                auto bad=e;
                --bad.footways.size;
                assert(!xcfootways::readable(p,bad));
                p.core=true;
                assert(!xcfootways::readable(p,e));
            }
        }
    };
    std::thread a(check),b(check);
    check();
    a.join();b.join();
    printf("Completed in %.2f s\n",std::chrono::duration<double>(Clock::now()-start).count());
    std::ofstream report;
    if(argc>=4){
        report.open(argv[3]);
        report<<"id,tier,triangles,models,solids,microseconds,packed_m,drawn_m,verge_tufts,packed_fences_m,drawn_fences_m,junctions,damage_triangles\n";
    }
    for(int tier=0;tier<=3;++tier){
        size_t pages=0,empty=0,all=0,solids=0,counts[12]{};
        size_t capped=0,tufts=0,aprons=0,approaches=0,damage=0,affected=0;
        double approachLength=0.;
        double packed=0.,drawn=0.,boundaries=0.,fences=0.;
        std::vector<size_t> tris;
        std::vector<double> timing;
        double total=0,minHeight=1.,maxHeight=-1.;
        for(size_t id=0;id<rows.size();id+=step){
            auto& e=region.table[id];
            if(!e.tier||(tier&&tier!=e.tier))continue;
            auto& r=rows[id];
            ++pages;
            if(!r.triangles)++empty;
            all+=r.triangles;solids+=r.solids;
            total+=r.micros;
            capped+=r.atLimit;
            damage+=r.damage;affected+=r.damage>0;
            packed+=r.packed;drawn+=r.drawn;tufts+=r.tufts;
            boundaries+=r.boundaries;fences+=r.fences;aprons+=r.aprons;
            approaches+=r.approaches;approachLength+=r.approachLength;
            minHeight=std::min(minHeight,r.lowest);
            maxHeight=std::max(maxHeight,r.highest);
            tris.push_back(r.triangles);
            timing.push_back(r.micros);
            for(int i=1;i<=11;i++)counts[i]+=r.admitted[i];
            if(!tier&&report.is_open())
                report<<id<<","<<int(e.tier)<<","<<r.triangles<<","<<r.objects<<","<<r.solids<<","<<r.micros
                      <<","<<r.packed<<","<<r.drawn<<","<<r.tufts<<","<<r.boundaries<<","<<r.fences<<","<<r.aprons<<","<<r.damage<<"\n";
        }
        if(!pages)continue;
        std::sort(tris.begin(),tris.end());
        std::sort(timing.begin(),timing.end());
        printf("Tier %d  %zu/%zu pages drawn, %zu solids, triangles mean %.1f p95 %zu max %zu, mesh us mean %.2f p95 %.2f\n",
               tier,pages-empty,pages,solids,double(all)/pages,tris[pages*95/100],tris.back(),total/pages,timing[pages*95/100]);
        printf("Items");
        for(int i=1;i<=11;i++)printf(" %zu",counts[i]);
        printf("\n");
        printf("Paths at triangle limit %zu, trail vertex clearance %.4f to %.4f m\n",capped,minHeight,maxHeight);
        printf("Centreline %.1f km packed, %.1f km drawn after masks and budgets, %zu verge tufts\n",
            packed*.001,drawn*.001,tufts);
        printf("Crop disturbance on %zu pages, %zu triangles\n",affected,damage);
        printf("Linear barriers %.1f km packed, %.1f km drawn, %zu junction patches\n",boundaries*.001,fences*.001,aprons);
        printf("Short visual joins %zu, %.1f km outside the measured lines\n",approaches,approachLength*.001);
        assert(minHeight>.01&&maxHeight<.10);
        if(!tier)assert(all<2500*pages);
    }
}
