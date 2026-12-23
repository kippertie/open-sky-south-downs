#pragma once
#import <dispatch/dispatch.h>
#include <cassert>

// The render thread issues slots. Metal may return them on any thread.
// Each token owns one complete set of motion, plant and weather uploads.
// Never enqueue an unpooled copy while presentation or a GPU job is stalled.
namespace graphics {
struct UploadSlots {
    static constexpr unsigned count=3;
    dispatch_semaphore_t available[count];
    unsigned cursor=0;
    UploadSlots(){
        for(auto &gate:available)gate=dispatch_semaphore_create(1);
    }
    UploadSlots(const UploadSlots&)=delete;
    UploadSlots& operator=(const UploadSlots&)=delete;

    class Lease {
        dispatch_semaphore_t gate=nil;
        unsigned index=0;
        bool trySlot(UploadSlots& pool,unsigned slot,dispatch_time_t until){
            if(dispatch_semaphore_wait(pool.available[slot],until))return false;
            gate=pool.available[slot];
            index=slot;
            pool.cursor=(slot+1)%count;
            return true;
        }
    public:
        bool waited=false;
        // Check every slot first. Under pressure allow the oldest submission
        // a small part of a refresh interval. If it still has not completed,
        // keep the current picture and try the newest state on the next tick.
        explicit Lease(UploadSlots& pool,int64_t budget=5*NSEC_PER_MSEC){
            const auto first=pool.cursor;
            for(unsigned n=0;n<count;++n)
                if(trySlot(pool,(first+n)%count,DISPATCH_TIME_NOW))return;
            waited=true;
            if(budget<=0||trySlot(pool,first,dispatch_time(DISPATCH_TIME_NOW,budget)))return;
            for(unsigned n=1;n<count;++n)
                if(trySlot(pool,(first+n)%count,DISPATCH_TIME_NOW))return;
        }
        Lease(const Lease&)=delete;
        Lease& operator=(const Lease&)=delete;
        ~Lease(){if(gate)dispatch_semaphore_signal(gate);}
        explicit operator bool()const{return gate!=nil;}
        unsigned slot()const{assert(gate);return index;}
        // ARC keeps the gate alive in the completion block, including when
        // the view goes away. All early returns release via the destructor.
        dispatch_semaphore_t submit(){
            assert(gate);
            auto token=gate;
            gate=nil;
            return token;
        }
    };
};
}
