#pragma once
#include "SeedBank.hpp"
#include <condition_variable>
#include <mutex>
#include <thread>
#include <deque>
#include <atomic>

namespace treelab {
// An image page and its graph have independent deadlines and lifetimes.
// The first half holds directional textures, the second holds geometry.
constexpr int pageCount=2*formCount,hotLimit=68;
using Priorities=std::array<float,pageCount>;
constexpr size_t hotBytes=960ULL<<20;
constexpr float riseTime=.38f;
using Page=std::shared_ptr<Specimen>;
struct Arrival {int id;Page spec;size_t bytes;double ms;};

// Only this worker reads the high mips and grows the original seeded
// graphs. No render encoders, command queue access or waits on the GPU.
struct CanopyCache {
    Renderer& gpu;
    Catalogue& bank;
    struct Entry {
        Page page;
        size_t bytes=0;
        int touched=0;
        float ready=0;
        bool releasing=false;
    };
    std::array<Entry,pageCount> entries;
    std::array<size_t,pageCount> costs{};
    Priorities priority;
    std::mutex lock;
    std::condition_variable changed;
    std::deque<int> work;
    std::deque<Arrival> done;
    std::vector<Page> retired;
    bool closing=false;
    int busy=-1;
    std::thread worker;
    int frame=0,resident=0,pending=0,built=0,evicted=0,errors=0;
    double lastMS=0;
    size_t capacity=hotBytes; // The pilot shares memory with the regional maps.
    size_t bytes=0;
    explicit CanopyCache(Renderer& device,Catalogue& b):gpu(device),bank(b){
        priority.fill(1e9f);
        std::fill_n(costs.begin(),formCount,10ULL<<20);
        std::fill_n(costs.begin()+formCount,formCount,16ULL<<20);
        worker=std::thread([this]{run();});
    }
    ~CanopyCache(){
        {std::lock_guard<std::mutex> guard(lock);closing=true;}
        changed.notify_all();worker.join();
    }
    CanopyCache(const CanopyCache&)=delete;
    Specimen& active(int k){
        auto& graph=entries[k+formCount];
        return graph.page?*graph.page:*entries[k].page;
    }
    Arrival grow(int id){
        double start=CACurrentMediaTime();
        int k=id%formCount;auto& p=bank.info[k];
        auto page=std::make_shared<Specimen>();auto& s=*page;
        auto& t=s.model;
        if(id>=formCount){
            t.build(Model(p.recipe));
            if(!p.restore(t))return {id,nullptr,0,0};
            s.blades=gpu.upload(t.blades);s.stems=gpu.upload(t.stems);
            s.organs=gpu.upload(t.organs.staging);
            if(!s.organs||(!t.blades.empty()&&!s.blades)||(!t.stems.empty()&&!s.stems))return {id,nullptr,0,0};
            t.organs.bind(static_cast<const Organ*>(s.organs.contents));
            // The original rank prefix remains available when the optional
            // sorted buffer is absent. Each facet belongs to one organ.
            size_t count=max(t.blades.size(),t.stems.size());
            if(count*sizeof(BladeGroup::Diamond)>gpu.diamonds.length)return {id,nullptr,0,0};
            s.leaves.prepare(gpu.dev,t.blades);
            gpu.compact(s,true);
            if(!t.primaryIndices.empty()&&(!s.base||!s.primary))return {id,nullptr,0,0};
        }else{
            // The projection needs its support and error calibration even
            // while the detailed graph is still in the worker's queue.
            t.tree[0].box=p.box;t.projectedArea=p.projectedArea;t.crownError=p.crownError;
            std::vector<uint8_t> data;
            if(!bank.read(k,&data,true))return {id,nullptr,0,0};
            std::vector<uint32_t> coverage(coverageWords);
            buildCoverage(data,coverage.data(),true);
            s.coverageMap=gpu.upload(coverage);
            if(!s.coverageMap)return {id,nullptr,0,0};
            s.atlas=gpu.texture(crownSize,crownSize,color,1,directions,true,MTLStorageModeShared);
            s.relief=gpu.texture(crownSize,crownSize,MTLPixelFormatR8Unorm,1,directions,true,MTLStorageModeShared);
            if(!s.atlas||!s.relief)return {id,nullptr,0,0};
            size_t tail=0,top=textureBytes(pageMip,lastMip+1);
            for(int level=0;level<=lastMip;level++){
                int w=crownSize>>level;
                auto& offset=level<pageMip?top:tail;
                for(int c:{4,1})for(int j=0;j<directions;j++){
                    Texture tex=c==4?s.atlas:s.relief;
                    [tex replaceRegion:MTLRegionMake2D(0,0,w,w) mipmapLevel:level slice:j
                           withBytes:data.data()+offset bytesPerRow:w*c bytesPerImage:w*w*c];
                    offset+=w*w*c;
                }
            }
        }
        s.cut.model=&t;s.cut.shape=p.recipe;
        size_t size=s.coverageMap.allocatedSize+s.atlas.allocatedSize+s.relief.allocatedSize+s.organs.allocatedSize+
            s.blades.allocatedSize+s.stems.allocatedSize+s.leaves.triangles.allocatedSize+s.leaves.bins.capacity()*sizeof(BladeGroup::Bin)+s.base.allocatedSize+
            s.primary.allocatedSize+t.bounds.capacity()*sizeof(Bounds)+t.structural.capacity()+
            4*(t.begin.capacity()+t.order.capacity()+t.primary.capacity()+t.primaryIndices.capacity()+
               t.radii.capacity()+t.ranks.capacity())+sizeof(Specimen);
        return {id,std::move(page),size,(CACurrentMediaTime()-start)*1e3};
    }
    void run(){
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INITIATED,0);
        for(;;)@autoreleasepool{
            int job=-1;
            std::vector<Page> garbage;
            {
                std::unique_lock<std::mutex> guard(lock);
                changed.wait(guard,[&]{return closing||(!work.empty()&&done.size()<2)||!retired.empty();});
                if(closing)return;
                garbage.swap(retired);
                if(!work.empty()&&done.size()<2){
                    busy=job=work.front();work.pop_front();
                }
            }
            garbage.clear();
            if(job<0)continue;
            Arrival page=grow(job);
            {
                std::lock_guard<std::mutex> guard(lock);
                busy=-1;done.push_back(std::move(page));
            }
            changed.notify_all();
        }
    }
    // Calls from the flight thread take a short queue lock only. Evicted
    // resources are released off-thread. Metal retains in-flight buffers.
    void service(float dt,bool blocking=false){
        frame++;
        for(auto& e:entries)if(e.page){
            // A departing graph yields to its crown, and a departing atlas to
            // the shared mips. The same coverage test runs in either direction.
            if(e.releasing&&!blocking)e.ready=std::max(0.f,e.ready-dt/.20f);
            else e.ready=min(1.f,e.ready+dt/riseTime);
            e.releasing=false;
        }
        std::deque<Arrival> incoming;
        {
            std::unique_lock<std::mutex> guard(lock);
            if(blocking)changed.wait(guard,[&]{return !done.empty()||(busy<0&&work.empty());});
            incoming.swap(done);
        }
        std::vector<Page> discard;
        std::deque<Arrival> waiting;
        for(auto& a:incoming){
            if(!a.spec){errors++;continue;}
            costs[a.id]=a.bytes;
            if(priority[a.id]>=1e8f||a.bytes>capacity||entries[a.id].page){
                discard.push_back(std::move(a.spec));continue;
            }
            // Do not evict anything for an arrival that cannot fit. Reserve
            // victims in scratch space before touching either allocation.
            std::array<int,hotLimit> victims;
            int count=0,take=0;
            size_t space=bytes;
            if(resident>=hotLimit||space+a.bytes>capacity){
                for(int i=0;i<pageCount;i++)
                    if(entries[i].page&&priority[i]>priority[a.id])victims[count++]=i;
                std::sort(victims.begin(),victims.begin()+count,[&](int l,int r){
                    if(priority[l]!=priority[r])return priority[l]>priority[r];
                    if(entries[l].touched!=entries[r].touched)return entries[l].touched<entries[r].touched;
                    return l<r;
                });
                while(take<count&&(resident-take>=hotLimit||space+a.bytes>capacity))
                    space-=entries[victims[take++]].bytes;
            }
            if(resident-take>=hotLimit||space+a.bytes>capacity){
                discard.push_back(std::move(a.spec));continue;
            }
            bool fading=false;
            if(!blocking)for(int j=0;j<take;j++){
                auto& old=entries[victims[j]];
                // A form outside the guarded flight cone has no fine detail
                // in use. Only a still-requested form needs a reverse fade.
                if(priority[victims[j]]<1e8f&&old.ready>0.f)fading=old.releasing=true;
            }
            if(fading){waiting.push_back(std::move(a));continue;}
            for(int j=0;j<take;j++){
                auto& old=entries[victims[j]];
                bytes-=old.bytes;resident--;evicted++;
                discard.push_back(std::move(old.page));old={};
            }
            auto& e=entries[a.id];
            e.page=std::move(a.spec);e.bytes=a.bytes;e.ready=blocking?1.f:0.f;e.touched=frame;
            resident++;built++;bytes+=a.bytes;lastMS=a.ms;
        }
        {
            std::lock_guard<std::mutex> guard(lock);
            // Count deferred arrivals as completed work to throttle the
            // loader and prevent a duplicate request during the short fade.
            for(auto& a:waiting)done.push_back(std::move(a));
            for(auto& p:discard)retired.push_back(std::move(p));
            pending=int(work.size()+done.size())+(busy>=0);
        }
        changed.notify_all();
    }
    void schedule(const Priorities& scores){
        priority=scores;
        std::vector<int> wanted;
        for(int i=0;i<pageCount;i++)if(scores[i]<1e8f){
            wanted.push_back(i);
            if(entries[i].page)entries[i].touched=frame;
        }
        std::sort(wanted.begin(),wanted.end(),[&](int a,int b){return scores[a]<scores[b]||(scores[a]==scores[b]&&a<b);});
        std::lock_guard<std::mutex> guard(lock);
        work.clear();
        int keep=0;size_t reserved=0;
        for(int i:wanted){
            reserved+=costs[i];
            if(++keep>hotLimit||reserved>capacity)break;
            if(entries[i].page||i==busy)continue;
            if(std::any_of(done.begin(),done.end(),[&](auto& a){return a.id==i;}))continue;
            work.push_back(i);
        }
        pending=int(work.size()+done.size())+(busy>=0);
        changed.notify_all();
    }
    void settle(){
        while(pending)service(1,true);
        for(auto& e:entries)if(e.page)e.ready=1;
    }
};
}
