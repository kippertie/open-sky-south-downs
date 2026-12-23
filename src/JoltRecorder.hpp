#pragma once
#import <Foundation/Foundation.h>
#import <dispatch/dispatch.h>
#include "FrameRecorder.hpp"
#include <deque>
#include <thread>
#include <chrono>

// Pilot only. Batches become immutable on handoff except for the atomic
// Metal results. The worker never touches the scene, app, or flight state.
namespace jolts {
using Batch=std::shared_ptr<flighttest::Series>;
constexpr double thresholdMS=40.,before=3.,after=2.,maxAfter=8.;
constexpr size_t batchSize=32,maxRows=1024,keepFiles=20;

inline NSString *directory(){
    NSURL *library=[NSFileManager.defaultManager URLsForDirectory:NSLibraryDirectory
        inDomains:NSUserDomainMask].firstObject;
    return [library.path stringByAppendingPathComponent:@"Logs/SouthDownsPilot/Jolts"];
}

struct Window {
    std::deque<flighttest::Ticket> history;
    double trigger=-1,until=0,previousDisplay=0;
    bool active()const{return trigger>=0;}

    template<class Save>
    void finish(Save save){
        if(active())save(*this);
        trigger=-1;
    }
    template<class Save>
    void reset(Save save){
        finish(save);
        history.clear();previousDisplay=0;
    }
    template<class Save>
    void accept(const Batch& batch,Save save){
        for(size_t i=0;i<batch->size;i++){
            auto& f=batch->rows[i];
            const double t=f.start;
            if(!history.empty()&&history.back().sample->segment!=f.segment)reset(save);
            if(active()&&(t>until||history.size()>=maxRows))finish(save);
            if(!active()){
                while(!history.empty()&&(history.front().sample->start<t-before||history.size()>=maxRows))
                    history.pop_front();
            }
            history.push_back({batch,&f});
            // A zero timestamp is a known skip. An unconfirmed presentation
            // breaks the chain, so missing data cannot manufacture a gap.
            const double show=f.presented.load();
            double display=0,gpu=0;
            if(batch->metal){
                if(previousDisplay>0&&show>previousDisplay)display=1000*(show-previousDisplay);
                if(show>0)previousDisplay=show;
                else if(f.submit>0&&show<0)previousDisplay=0;
                if(f.completed.load()>0&&f.gpuStart.load()>0)gpu=1000*(f.gpuEnd.load()-f.gpuStart.load());
            }
            if(std::max({f.dt,f.total,f.drawable,gpu,display})>thresholdMS){
                if(!active())trigger=t;
                until=std::min(trigger+maxAfter,t+after);
            }
            if(active()&&t>=until)finish(save);
        }
    }
    void write(std::ostream& csv)const{
        flighttest::writeRange(history.size(),0,history.front().owner->metal,
            [&](size_t i)->const flighttest::Sample&{return *history[i].sample;},csv,trigger);
    }
};

// Only rotate ordinary files created with our exact timestamp/UUID pattern.
// Neither the test app's data nor manually named files are candidates.
inline void rotate(NSString *folder){
    NSFileManager *fm=NSFileManager.defaultManager;
    auto names=[fm contentsOfDirectoryAtPath:folder error:nil];
    NSPredicate *match=[NSPredicate predicateWithFormat:@"SELF MATCHES %@",
        @"Jolt-[0-9]{8}-[0-9]{6}-[0-9]{3}Z-[A-F0-9]{8}\\.csv"];
    auto files=[[names filteredArrayUsingPredicate:match] sortedArrayUsingSelector:@selector(compare:)];
    for(NSUInteger i=keepFiles;i<files.count;i++){
        auto path=[folder stringByAppendingPathComponent:files[i-keepFiles]];
        if([[[fm attributesOfItemAtPath:path error:nil] fileType] isEqual:NSFileTypeRegular])
            [fm removeItemAtPath:path error:nil];
    }
}
inline bool saveCSV(const Window& window,NSString *folder){
    if(!folder||![NSFileManager.defaultManager createDirectoryAtPath:folder withIntermediateDirectories:YES
        attributes:nil error:nil])return false;
    NSDateFormatter *formatter=[NSDateFormatter new];
    formatter.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
    formatter.timeZone=[NSTimeZone timeZoneForSecondsFromGMT:0];
    formatter.dateFormat=@"yyyyMMdd-HHmmss-SSS'Z'";
    NSDate *event=[NSDate dateWithTimeIntervalSinceNow:window.trigger-flighttest::now()];
    NSString *leaf=[NSString stringWithFormat:@"Jolt-%@-%@.csv",[formatter stringFromDate:event],
        [NSUUID.UUID.UUIDString substringToIndex:8]];
    std::ostringstream csv;
    csv.imbue(std::locale::classic());
    window.write(csv);
    auto bytes=csv.str();
    auto data=[NSData dataWithBytes:bytes.data() length:bytes.size()];
    if(![data writeToFile:[folder stringByAppendingPathComponent:leaf] options:NSDataWritingAtomic error:nil])
        return false;
    rotate(folder);
    return true;
}

struct Recorder {
    dispatch_queue_t queue=dispatch_queue_create("uk.southdowns.jolts",
        dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,QOS_CLASS_UTILITY,0));
    dispatch_group_t work=dispatch_group_create();
    dispatch_semaphore_t slots=dispatch_semaphore_create(6);
    std::shared_ptr<Window> window=std::make_shared<Window>();
    NSString *folder;
    Batch current;
    int segment=0;
    bool replay=false;
    double base=0,last=0,thermalAt=0;
    int thermal=-1;

    explicit Recorder(NSString *destination=directory()):folder(destination){}
    void send(bool end){
        if(!current)return;
        auto sealed=std::move(current);
        // If storage is stalled, drop a batch and break the timeline.
        // Never wait for space on the rendering thread.
        if(dispatch_semaphore_wait(slots,DISPATCH_TIME_NOW)!=0){last=0;return;}
        auto gate=slots;
        auto sink=window;
        NSString *path=folder;
        dispatch_group_async(work,queue,^{
            @autoreleasepool {
                // The last frames may still be in flight. Only this utility
                // queue waits, and only up to a quarter of a second.
                const double deadline=flighttest::now()+.25;
                while(sealed->pending()&&flighttest::now()<deadline)
                    std::this_thread::sleep_for(std::chrono::milliseconds(4));
                auto save=[path](const Window& w){
                    if(!saveCSV(w,path))NSLog(@"South Downs could not save a frame log.");
                };
                sink->accept(sealed,save);
                if(end)sink->reset(save);
            }
            dispatch_semaphore_signal(gate);
        });
    }
    void interrupt(){send(true);last=0;}
    // Called before the next update, after all CPU work on the last frame.
    // Even if the pause did not get a display tick, a new clock origin
    // invalidates the interval to that previous frame.
    Batch begin(double now,double previous,bool metal,bool review){
        if(current&&(last!=previous||current->metal!=metal||review!=replay))interrupt();
        if(current&&current->size==batchSize)send(false);
        if(!current){
            current=std::make_shared<flighttest::Series>("Pilot",0,metal,batchSize);
            if(last!=previous||!last||replay!=review){base=now;++segment;}
        }
        replay=review;last=now;
        return current;
    }
    void stamp(flighttest::Sample& f){
        if(f.start==base)f.dt=0;
        if(f.start>=thermalAt){
            thermal=int(NSProcessInfo.processInfo.thermalState);
            thermalAt=f.start+1.;
        }
        f.thermal=thermal;
    }
    void shutdown(){
        interrupt();
        dispatch_group_wait(work,dispatch_time(DISPATCH_TIME_NOW,2*NSEC_PER_SEC));
    }
};
}
