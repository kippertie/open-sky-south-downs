#pragma once
#import <Metal/Metal.h>
#include <mach/mach.h>
#include <sys/sysctl.h>
#include <mutex>
#include "FrameRecorder.hpp"

namespace flighttest {
// One reader on a utility queue. The display link only tries to copy a
// completed snapshot. No VM queries or lock waits on the render path.
class MemoryProbe {
    struct State {
        std::mutex lock;
        MemoryPoint latest;
        std::atomic<double> requested{-1};
        host_t host=mach_host_self();
        ~State(){mach_port_deallocate(mach_task_self(),host);}
        void sample(id<MTLDevice> gpu){
            double t=now();
            if(t-requested.load(std::memory_order_relaxed)>1.)return;
            constexpr double mib=1./1048576.;
            MemoryPoint m;
            vm_statistics64_data_t v{};
            mach_msg_type_number_t n=HOST_VM_INFO64_COUNT;
            if(host_statistics64(host,HOST_VM_INFO64,reinterpret_cast<host_info64_t>(&v),&n)==KERN_SUCCESS){
                m.pageSize=vm_page_size;m.swapIn=v.swapins;m.swapOut=v.swapouts;
                m.pageIn=v.pageins;m.decompress=v.decompressions;
            }
            task_vm_info_data_t a{};
            n=TASK_VM_INFO_COUNT;
            if(task_info(mach_task_self(),TASK_VM_INFO,reinterpret_cast<task_info_t>(&a),&n)==KERN_SUCCESS){
                m.resident=a.resident_size*mib;m.compressed=a.compressed*mib;
                if(n>=TASK_VM_INFO_REV1_COUNT)m.footprint=a.phys_footprint*mib;
                if(n>=TASK_VM_INFO_REV3_COUNT)m.graphics=(a.ledger_tag_graphics_footprint+a.ledger_tag_graphics_nofootprint)*mib;
                if(n>=TASK_VM_INFO_REV5_COUNT)m.appDecompress=a.decompressions;
#ifdef TASK_VM_INFO_REV6_COUNT
                if(n>=TASK_VM_INFO_REV6_COUNT)m.appSwap=a.ledger_swapins;
#endif
            }
            task_events_info_data_t e{};
            n=TASK_EVENTS_INFO_COUNT;
            if(task_info(mach_task_self(),TASK_EVENTS_INFO,reinterpret_cast<task_info_t>(&e),&n)==KERN_SUCCESS){
                m.appFaults=e.faults;m.appPageIns=e.pageins;
            }
            if(gpu){m.metal=gpu.currentAllocatedSize*mib;m.budget=gpu.recommendedMaxWorkingSetSize*mib;}
            int pressure=0;size_t size=sizeof(pressure);
            if(sysctlbyname("kern.memorystatus_vm_pressure_level",&pressure,&size,nullptr,0)==0)
                m.pressure=pressure;
            m.stamp=now();
            std::lock_guard<std::mutex> guard(lock);
            latest=m;
        }
    };
    std::shared_ptr<State> state=std::make_shared<State>();
    dispatch_source_t timer=nil;
public:
    void start(id<MTLDevice> device){
        if(timer)return;
        auto shared=state;
        shared->requested=now();
        timer=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,0,
            dispatch_get_global_queue(QOS_CLASS_UTILITY,0));
        dispatch_source_set_event_handler(timer,^{@autoreleasepool{shared->sample(device);}});
        dispatch_source_set_timer(timer,DISPATCH_TIME_NOW,50*NSEC_PER_MSEC,4*NSEC_PER_MSEC);
        dispatch_resume(timer);
    }
    void stamp(Sample& f){
        state->requested.store(f.start,std::memory_order_relaxed);
        std::unique_lock<std::mutex> guard(state->lock,std::try_to_lock);
        if(guard&&f.start-state->latest.stamp<.5)f.memory=state->latest;
    }
    ~MemoryProbe(){if(timer)dispatch_source_cancel(timer);}
};
}
