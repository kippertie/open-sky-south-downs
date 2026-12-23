#pragma once
#import <Metal/Metal.h>
#include "FrameRecorder.hpp"

namespace flighttest {
// Optional compute and render stage timestamps. Keep clouds in the normal command
// buffer, with no extra submission, GPU fence or synchronous CPU wait.
struct CloudCounters {
    id<MTLCounterSampleBuffer> buffer[3]={};
    MTLTimestamp origin=0;
    double started=0,msPerTick=0;
    void setup(id<MTLDevice> d){
        if(![d supportsCounterSampling:MTLCounterSamplingPointAtStageBoundary])return;
        @try {
            for(id<MTLCounterSet> set in d.counterSets){
                if(![set.name isEqualToString:MTLCommonCounterSetTimestamp])continue;
                MTLCounterSampleBufferDescriptor *desc=[MTLCounterSampleBufferDescriptor new];
                desc.counterSet=set;desc.storageMode=MTLStorageModeShared;desc.sampleCount=6;
                for(auto &b:buffer){
                    b=[d newCounterSampleBufferWithDescriptor:desc error:nil];
                    if(!b)return;
                }
                MTLTimestamp cpu;
                const double before=now();
                [d sampleTimestamps:&cpu gpuTimestamp:&origin];
                started=.5*(before+now());
                return;
            }
        } @catch(NSException *e){started=0;}
    }
    id<MTLCounterSampleBuffer> available(id<MTLDevice> d,unsigned slot){
        if(!started||!buffer[slot])return nil;
        if(!msPerTick){
            const double before=now();
            if(before-started<.5)return nil;
            MTLTimestamp cpu,stamp;
            [d sampleTimestamps:&cpu gpuTimestamp:&stamp];
            const double duration=.5*(before+now())-started;
            if(stamp<=origin){started=0;return nil;}
            msPerTick=1000.*duration/double(stamp-origin);
        }
        return buffer[slot];
    }
    static void attach(MTLRenderPassDescriptor *pass,id<MTLCounterSampleBuffer> samples){
        if(!samples)return;
        auto a=pass.sampleBufferAttachments[0];
        a.sampleBuffer=samples;
        a.startOfVertexSampleIndex=2;a.endOfVertexSampleIndex=3;
        a.startOfFragmentSampleIndex=4;a.endOfFragmentSampleIndex=5;
    }
    static double resolve(id<MTLCounterSampleBuffer> samples,double factor,Sample& row,bool cloud){
        if(!samples||factor<=0)return -1;
        @try {
            const NSUInteger first=cloud?0:2;
            NSData *data=[samples resolveCounterRange:NSMakeRange(first,6-first)];
            if(data.length!=(6-first)*sizeof(MTLCounterResultTimestamp))return -1;
            auto times=static_cast<const MTLCounterResultTimestamp*>(data.bytes);
            auto span=[&](NSUInteger i){
                uint64_t a=times[i-first].timestamp,b=times[i+1-first].timestamp;
                return !a||b<=a||b==MTLCounterErrorValue?-1.:(b-a)*factor;
            };
            row.gpuVertex.store(span(2));row.gpuFragment.store(span(4));
            // Stages can overlap. Measure the envelope rather than adding durations.
            uint64_t lo=UINT64_MAX,hi=0;
            for(NSUInteger i=first;i<6;i++){
                uint64_t t=times[i-first].timestamp;
                if(!t||t==MTLCounterErrorValue)return cloud?span(0):-1.;
                lo=std::min(lo,t);hi=std::max(hi,t);
            }
            if(hi>lo)row.stageMS.store((hi-lo)*factor);
            return cloud?span(0):-1.;
        } @catch(NSException *e){return -1;}
    }
};
}
