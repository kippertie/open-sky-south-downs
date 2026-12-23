#pragma once
#import <Cocoa/Cocoa.h>
#include "FlightTestSample.hpp"
#include "AppVersion.h"

namespace flighttest {
// The interactive test build is a separate pilot bundle. Files stay local.
// Flush only between scenarios. Waiting for the last callbacks does not
// stop AppKit or introduce waits into any of the measured frames.
struct Recorder {
    Plan plan;
    std::shared_ptr<Series> recording;
    NSString *directory=nil;
    NSString *status=nil;
    int segment=0;
    bool automatic=false,interrupted=false,problem=false,shortRun=false,viewCycle=false;
    int nextCase()const{
        if(!shortRun)return plan.index+1;
        if(plan.index==0)return 5;
        if(plan.index==5)return viewCycle?count-2:count-1;
        return plan.index+1;
    }
    int position()const{
        if(!shortRun)return plan.index+1;
        if(plan.index==0)return 1;
        if(plan.index==5)return 2;
        return viewCycle&&plan.index==count-1?4:3;
    }
    double drain=0,manualTime=0;
    NSProcessInfoThermalState state=NSProcessInfoThermalStateNominal;
    double readStateAt=0;
    void interrupt(){
        if(!recording||interrupted)return;
        ++segment;interrupted=true;
    }
    bool open(bool suite,NSString *gpu,NSScreen *screen){
        auto fm=NSFileManager.defaultManager;
        auto library=[fm URLsForDirectory:NSLibraryDirectory inDomains:NSUserDomainMask].firstObject;
        auto logs=[library.URLByStandardizingPath.path stringByAppendingPathComponent:@"Logs/SouthDownsFlightTests"];
        NSDateFormatter *fmt=[NSDateFormatter new];
        fmt.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
        fmt.dateFormat=@"yyyy-MM-dd_HH-mm-ss";
        NSString *name=[NSString stringWithFormat:@"%@-%@-%@",[fmt stringFromDate:NSDate.date],
            suite?@"auto":@"manual",[NSUUID.UUID.UUIDString substringToIndex:6]];
        directory=[logs stringByAppendingPathComponent:name];
        NSError *error=nil;
        if(!directory||![fm createDirectoryAtPath:directory withIntermediateDirectories:YES attributes:nil error:&error]){
            status=@"Unable to create test log folder";return false;
        }
        std::ofstream info(file("summary.txt"));
        auto env=NSProcessInfo.processInfo;
        info<<"South Downs "<<downsVersion.UTF8String<<"   |   Flight tests 3   |   "<<(suite?"Automated":"Manual")<<"\n"
            <<env.operatingSystemVersionString.UTF8String<<"   |   "<<(gpu?gpu.UTF8String:"Metal unavailable")
            <<"   |   "<<env.activeProcessorCount<<" active CPU cores\n"
            <<"Screen maximum "<<screen.maximumFramesPerSecond<<" Hz   |   "
            <<"Backing scale "<<screen.backingScaleFactor<<"   |   Low power mode "<<int(env.lowPowerModeEnabled)<<"\n";
        if([[NSBundle.mainBundle objectForInfoDictionaryKey:@"SDTestMonitor"] boolValue])
            info<<"Compact monitor. Check the Metal width and height in the CSV.\n";
        if(suite)info<<"Fixed full detail. Seed 17. Muted. Target 60 fps. "<<(shortRun?cases[0].seconds+cases[5].seconds+cases[count-1].seconds+(viewCycle?cases[count-2].seconds:0):totalSeconds())<<" simulated seconds.\n";
        info<<"All times in milliseconds unless marked. CPU and GPU work overlap. Warm-up rows remain in the CSV.\n"
            <<"Missing times are marked -1 or left at zero. Cloud and render stage times need hardware timestamp counters.\n\n";
        info.close();
        problem=false;status=nil;manualTime=0;
        if(!info||!gpu){
            status=gpu?@"Unable to write test report":@"Metal unavailable. Flight tests did not run.";
            return false;
        }
        automatic=suite;
        if(!suite)start("Manual flight",0,65536);
        return true;
    }
    std::string file(const std::string& leaf)const{
        return std::string(directory.fileSystemRepresentation)+"/"+leaf;
    }
    void start(const char* name,int warmSeconds,int maxFrames){
        segment=0;interrupted=false;drain=0;
        recording=std::make_shared<Series>(name,warmSeconds,true,maxFrames);
    }
    bool next(Session& s,int index){
        if(!plan.begin(s,index)){
            status=@"Could not cue the replay";automatic=false;return false;
        }
        start(plan.test().name,warmup,(plan.test().seconds+5)*144);
        return true;
    }
    void sample(Sample& r,const Session& s,const Scene& scene,NSWindow* window){
        if(!automatic)manualTime+=r.dt*.001;
        conditions(r,s,scene,automatic?plan.elapsed(s):manualTime);
        if(!window.keyWindow)r.flags|=8;
        if(!(window.occlusionState&NSWindowOcclusionStateVisible))r.flags|=16;
        if(r.start>=readStateAt){state=NSProcessInfo.processInfo.thermalState;readStateAt=r.start+1.;}
        r.thermal=int(state);
        if(automatic&&(plan.finished(s)||s.paused))drain=now();
        if(recording->size==recording->capacity)drain=now();
    }
    bool save(bool complete){
        if(!recording)return true;
        const std::string filename=automatic?std::to_string(plan.index+1)+".csv":"manual.csv";
        std::ofstream csv(file(filename));
        auto report=writeFrames(*recording,csv);
        csv.close();
        problem|=!report.enoughDisplayData()||report.skipped||report.failed||report.unresolved||report.unconfirmed||
                 report.outOfOrder||report.unsubmitted||report.resizes||report.hidden||report.segments>1||
                 report.fallback||report.full<report.measured;
        std::ofstream info(file("summary.txt"),std::ios::app);
        info<<filename<<"   "<<report.summary(*recording,complete)<<"\n";
        if(!csv)info<<"ERROR writing the frame file.\n";
        info.close();
        recording.reset();drain=0;
        if(!info||!csv){status=@"Error saving flight measurements";automatic=false;return false;}
        return true;
    }
    void stop(bool complete){
        if(!recording)return;
        bool suite=automatic;
        if(!save(complete))return;
        automatic=false;
        status=complete?(problem?@"Saved with gaps · Check summary":@"Test results saved"):
            (suite?@"Tests stopped · Partial results saved":@"Partial recording saved");
        std::ofstream info(file("summary.txt"),std::ios::app);
        info<<(complete?"Completed":"Stopped early")<<"   |   "<<(problem?"Review measurement gaps.":"")<<"\n";
    }
    NSString* title(const Session& s)const{
        if(automatic)return [NSString stringWithFormat:@"South Downs  ·  Metal     %d / %d     %s     %d / %d s     Esc to stop",
            position(),shortRun?(viewCycle?4:3):count,plan.test().name,int(plan.elapsed(s)),plan.test().seconds];
        if(recording)return @"South Downs  ·  Recording your flight     ⌘L to save";
        if(status)return [NSString stringWithFormat:@"South Downs  ·  %@     ⌘E for results",status];
        return nil;
    }
};
}
