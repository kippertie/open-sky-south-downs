#pragma once
// In-memory measurements only while drawing. Each submitted frame has a
// stable slot. Metal callbacks retain its series and may arrive out of order.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include <QuartzCore/CABase.h>

namespace flighttest {
inline double now(){return CACurrentMediaTime();}
inline double msSince(double start){return (now()-start)*1000.;}

// Cumulative VM counters, sampled independently of the display link.
// Values of -1 indicate unavailable data. Memory sizes are in MiB.
struct MemoryPoint {
    double stamp=0,footprint=-1,resident=-1,compressed=-1,graphics=-1,metal=-1,budget=-1;
    int64_t pressure=-1,swapIn=-1,swapOut=-1,pageIn=-1,decompress=-1,pageSize=-1;
    int64_t appFaults=-1,appPageIns=-1,appDecompress=-1,appSwap=-1;
};
struct Sample {
    MemoryPoint memory;
    std::atomic<double> kernelMS{-1},stageMS{-1};
    double panelWorker=-1,panelAge=-1,residencyRequest=0;

    double start=0,dt=0,target=0,elapsed=0,sim=0,x=0,y=0,alt=0,ias=0,bank=0,heading=0;
    double wind=0,turbulence=0,windFrom=0;
    int day=0,mode=0,flags=0,segment=0,thermal=-1,width=0,height=0,detail=0;
    int widgets=0,clouds=0,cloudWidth=0,cloudMode=0,pages=0,meshes=0,uploads=0,busy=0,prefetched=0;
    size_t vertices=0,visible=0,verticesUploaded=0,coreDrawn=0,districtDrawn=0;
    double physics=0,prep=0,cockpit=0,wings=0,shadow=0,weather=0,scenery=0,terrain=0;
    double panel=0,join=0,assemble=0,encodeCloud=0,drawable=0,encodeDraw=0;
    double submit=0,draw=0,ui=0,total=0;
    // -1 = no callback. A zero presentation timestamp means an explicit skip.
    std::atomic<double> presented{-1},gpuStart{0},gpuEnd{0},gpuCloud{-1},gpuVertex{-1},gpuFragment{-1};
    std::atomic<int> completed{0};
    void finishGPU(double startGPU,double endGPU,bool ok,double cloudMS){
        if(ok&&startGPU>0&&endGPU>startGPU){
            gpuStart.store(startGPU);gpuEnd.store(endGPU);gpuCloud.store(cloudMS);
        }
        completed.store(ok?1:-1);
    }
    bool pending()const{return submit>0&&(!completed.load()||presented.load()<0);}
};
struct Series {
    const std::string name;
    const int warm;
    const bool metal;
    const size_t capacity;
    std::unique_ptr<Sample[]> rows;
    size_t size=0;
    explicit Series(std::string desc,int warmSeconds,bool gpu,size_t count):
        name(std::move(desc)),warm(warmSeconds),metal(gpu),capacity(count),rows(new Sample[count]){}
    Sample* next(){return size<capacity?&rows[size++]:nullptr;}
    bool pending()const{
        for(size_t i=size;i>0;--i)if(rows[i-1].pending())return true;
        return false;
    }
};
struct Ticket {
    std::shared_ptr<Series> owner;
    Sample *sample=nullptr;
};
// An MTKView draw is synchronous on the calling thread. Callbacks copy the
// ticket, never a reference to the current view or to a later frame.
inline thread_local Ticket current;
struct Capture {
    Sample* frame;
    Capture(const std::shared_ptr<Series>& series,double start,double dt,int segment)
        : frame(series?series->next():nullptr){
        if(frame){
            frame->start=start;frame->dt=dt*1000.;frame->segment=segment;
            current={series,frame};
        }
    }
    ~Capture(){current={};}
    Capture(const Capture&)=delete;
    Capture& operator=(const Capture&)=delete;
};
struct Span {
    std::vector<double> values;
    int over20=0,over33=0,over50=0,over100=0,longest=0,run=0;
    double total=0,peak=0,at=0;
    void add(double value,double t){
        if(!std::isfinite(value)||value<0)return;
        total+=value;values.push_back(value);
        if(value>peak){peak=value;at=t;}
        if(value>20){++over20;longest=std::max(longest,++run);}else run=0;
        over33+=value>33.334;over50+=value>50.;over100+=value>100.;
    }
    std::string describe(bool rate=false){
        if(values.empty())return "unavailable";
        std::sort(values.begin(),values.end());
        auto pct=[&](double q){return values[size_t(std::ceil(q*values.size()))-1];};
        std::ostringstream out;out<<std::fixed<<std::setprecision(2);
        if(rate&&total>0)out<<1000.*values.size()/total<<" fps, ";
        out<<"median "<<pct(.5)<<" ms, p95 "<<pct(.95)<<", p99 "<<pct(.99)
           <<", worst "<<peak<<" ms at "<<at<<" s\n    Over 20 / 33.33 / 50 / 100 ms   "
           <<over20<<" / "<<over33<<" / "<<over50<<" / "<<over100
           <<" of "<<values.size()<<". Longest run over 20 ms   "<<longest;
        return out.str();
    }
};
struct Report {
    Span display,cpu,gpu,cloud,wait,callbacks;
    double measuredMS=0;
    bool enoughDisplayData()const{
        return !display.values.empty()&&display.total>=.95*measuredMS;
    }
    int submitted=0,skipped=0,unconfirmed=0,unsubmitted=0,failed=0,outOfOrder=0,unresolved=0;
    int segments=0,resizes=0,fallback=0,hidden=0,defocused=0,measured=0,full=0;
    int width=0,height=0;
    std::string summary(const Series& s,bool complete){
        std::ostringstream out;
        out<<s.name<<"  |  "<<(complete?"completed":"partial")<<"  |  "<<measured<<" samples after "
           <<s.warm<<" s warm-up\n";
        if(s.metal){
            out<<"  Metal  "<<width<<" x "<<height<<"  |  full detail "<<full<<"/"<<measured
               <<"  |  portable cloud frames "<<fallback<<"\n"
               <<"  Displayed     "<<(enoughDisplayData()?display.describe(true):"INCOMPLETE   Insufficient presentation coverage. Rate withheld.")<<"\n"
               <<"  GPU total     "<<gpu.describe()<<"\n"
               <<"  GPU clouds    "<<cloud.describe()<<"\n"
               <<"  Drawable wait "<<wait.describe()<<"\n"
               <<"  Submitted / skipped / unconfirmed / no submission   "<<submitted<<" / "
               <<skipped<<" / "<<unconfirmed<<" / "<<unsubmitted<<"\n"
               <<"  Failed / pending GPU commands   "<<failed<<" / "<<unresolved
               <<"    Non-increasing timestamps   "<<outOfOrder<<"\n"
               <<"  Segments / resizes / hidden / not key   "<<segments<<" / "<<resizes<<" / "<<hidden<<" / "<<defocused<<"\n";
            if(skipped)out<<"  Skips include drawables for which Metal returned a zero presentation timestamp.\n";
            if(failed||unresolved||resizes||segments>1||unconfirmed||outOfOrder||hidden||!complete||full<measured)
                out<<"  Check interruptions and incomplete data before comparing runs.\n";
        }else out<<"  CPU preparation only. No GPU or presentation measurements.\n";
        out<<"  CPU work      "<<cpu.describe()<<"\n";
        if(s.metal)out<<"  Update gaps   "<<callbacks.describe()<<"\n";
        return out.str();
    }
};
// Store all samples, including warm-up, in submission order. Do not join
// display intervals across pauses, warm-up or an unconfirmed callback.
// An incident can span several sealed batches. Read it in place so the
// callback-owned atomics are never copied or reset for another submission.
template<class At>
inline Report writeRange(size_t size,int warmSeconds,bool metal,At at,std::ostream& csv,double trigger=-1){
    Report r;
    csv<<"frame,segment,warmup,elapsed_s,sim_s,x_m,y_m,alt_ft,ias_kt,bank_deg,heading_deg,day,wind_kt,wind_from_deg,turbulence,view,flags,thermal_state,width,height,detail_step,frame_start_s,update_gap_ms,target_s,simulation_ms,prep_ms,cockpit_ms,wings_ms,shadow_ms,weather_ms,scenery_ms,terrain_ms,panel_refresh,panel_ms,join_ms,assemble_ms,cloud_encode_ms,drawable_wait_ms,draw_encode_ms,draw_call_ms,ui_ms,cpu_total_ms,submit_s,gpu_result,gpu_start_s,gpu_end_s,submit_to_gpu_ms,gpu_ms,cloud_gpu_ms,present_s,display_gap_ms,start_to_present_ms,cloud_mode,cloud_width,cloud_cells,pages_in,meshes_new,uploads,vertices_uploaded,moving_vertices,visible_batches,busy_slot,core_indices,district_indices,vertex_gpu_ms,fragment_gpu_ms,prefetched";
    csv<<",kernel_ms,stage_span_ms,mem_sample_s,pressure,app_footprint_mib,app_resident_mib,app_compressed_mib,graphics_mib,metal_allocated_mib,metal_budget_mib,page_size,swap_in_pages,swap_out_pages,host_pageins,host_decompressions,app_faults,app_pageins,app_decompressions,app_swapins,panel_worker_ms,panel_age_ms,residency_request_mib";
    if(trigger>=0)csv<<",jolt_offset_s";
    csv<<'\n';
    csv<<std::fixed<<std::setprecision(6);
    double prior=0;int segment=-1;
    for(size_t i=0;i<size;i++){
        const auto& f=at(i);bool warm=f.elapsed<warmSeconds;
        int done=f.completed.load();
        double show=f.presented.load(),a=done>0?f.gpuStart.load():0,b=done>0?f.gpuEnd.load():0;
        double gm=(a>0&&b>a)?(b-a)*1000.:-1.,cm=done>0?f.gpuCloud.load():-1.;
        bool first=f.segment!=segment;
        if(first){segment=f.segment;prior=0;r.display.run=r.callbacks.run=r.cpu.run=r.wait.run=r.gpu.run=r.cloud.run=0;}
        double gap=(prior>0&&show>prior)?1000.*(show-prior):-1.;
        if(!warm){
            if(r.measured==0||first)++r.segments;
            if(r.measured&&r.width>0&&f.width>0&&(r.width!=f.width||r.height!=f.height))++r.resizes;
            r.width=f.width;r.height=f.height;
            ++r.measured;r.full+=f.detail==0;
            r.cpu.add(f.total,f.elapsed);
            if(metal){
                if(!first&&r.measured>1){r.callbacks.add(f.dt,f.elapsed);r.measuredMS+=f.dt;}
                if(f.submit>0){
                    ++r.submitted;
                    if(done<0)++r.failed;
                    if(!done)++r.unresolved;
                    if(show<0)++r.unconfirmed;
                    if(show==0)++r.skipped;
                }else ++r.unsubmitted;
                if(show>0&&prior>0&&show<=prior)++r.outOfOrder;
                r.display.add(gap,f.elapsed);r.gpu.add(gm,f.elapsed);r.cloud.add(cm,f.elapsed);
                r.wait.add(f.drawable,f.elapsed);r.fallback+=f.cloudMode==2&&f.clouds>0;
                r.defocused+=(f.flags&8)!=0;r.hidden+=(f.flags&16)!=0;
            }
        }
        if(warm)prior=0;
        else if(show>0)prior=show;
        else if(f.submit>0&&show<0)prior=0;
        csv<<i<<','<<segment<<','<<warm<<','<<f.elapsed<<','<<f.sim<<','<<f.x<<','<<f.y<<','<<f.alt<<','
           <<f.ias<<','<<f.bank<<','<<f.heading<<','<<f.day<<','<<f.wind<<','<<f.windFrom<<','<<f.turbulence<<','
           <<f.mode<<','<<f.flags<<','<<f.thermal<<','<<f.width<<','<<f.height<<','<<f.detail<<','<<f.start<<','
           <<f.dt<<','<<f.target<<','<<f.physics<<','<<f.prep<<','<<f.cockpit<<','<<f.wings<<','<<f.shadow<<','
           <<f.weather<<','<<f.scenery<<','<<f.terrain<<','<<f.widgets<<','<<f.panel<<','<<f.join<<','<<f.assemble<<','
           <<f.encodeCloud<<','<<f.drawable<<','<<f.encodeDraw<<','<<f.draw<<','<<f.ui<<','<<f.total<<','
           <<f.submit<<','<<done<<','<<a<<','<<b<<','<<(a>0&&f.submit>0?1000*(a-f.submit):-1)<<','
           <<gm<<','<<cm<<','<<show<<','<<gap<<','<<(show>0?1000*(show-f.start):-1)<<','
           <<f.cloudMode<<','<<f.cloudWidth<<','<<f.clouds<<','<<f.pages<<','<<f.meshes<<','<<f.uploads<<','
           <<f.verticesUploaded<<','<<f.vertices<<','<<f.visible<<','<<f.busy<<','<<f.coreDrawn<<','<<f.districtDrawn
           <<','<<(done>0?f.gpuVertex.load():-1.)<<','<<(done>0?f.gpuFragment.load():-1.)<<','<<f.prefetched;
        const auto& m=f.memory;
        csv<<','<<f.kernelMS.load()<<','<<f.stageMS.load()<<','<<m.stamp<<','<<m.pressure
           <<','<<m.footprint<<','<<m.resident<<','<<m.compressed<<','<<m.graphics<<','<<m.metal<<','<<m.budget
           <<','<<m.pageSize<<','<<m.swapIn<<','<<m.swapOut<<','<<m.pageIn<<','<<m.decompress
           <<','<<m.appFaults<<','<<m.appPageIns<<','<<m.appDecompress<<','<<m.appSwap<<','<<f.panelWorker<<','<<f.panelAge<<','<<f.residencyRequest;
        if(trigger>=0)csv<<','<<(f.start-trigger);
        csv<<'\n';
    }
    return r;
}
inline Report writeFrames(const Series& s,std::ostream& csv){
    return writeRange(s.size,s.warm,s.metal,[&](size_t i)->const Sample&{return s.rows[i];},csv);
}
}
