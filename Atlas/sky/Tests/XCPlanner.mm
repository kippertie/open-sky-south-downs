#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#include "Display.h"
#include "FlightFrame.hpp"
#include "Panel.h"
#include "Overlay.h"
#include "Sound.hpp"
#include "Session.hpp"
#include "Trials.hpp"
#include "DetailViews.hpp"
#include "DetailPreset.hpp"
#include "NavComputer.hpp"
#ifdef SOUTH_DOWNS_PILOT
#include "CupImport.hpp"
#include "TaskPlanner.hpp"
#endif
#include <chrono>
int main(int argc,char**argv){@autoreleasepool{
    if(argc!=3)return 1;
    [NSApplication sharedApplication];
    auto land=std::make_unique<Land>();
    if(!land->load(std::string(argv[1])+"/Downs.bin"))return 2;
    Flight f{};f.x=-34225;f.y=35582;
    instrument::Controls nav;
    NSString *root=[NSString stringWithUTF8String:argv[1]];
    auto planner=[[SDTaskPlanner alloc]initWithLand:*land flight:f controls:nav places:[root stringByAppendingPathComponent:@"Places.tsv"]];
    auto chart=planner->chart;
    NSPopUpButton *picker=nil;
    for(NSView *view in planner.subviews)if([view isKindOfClass:NSPopUpButton.class]&&((NSPopUpButton*)view).action==@selector(xcRoute:))picker=(NSPopUpButton*)view;
    const size_t count=xc::circuits.size()+xc::visits.size();
    if(!picker||count!=31||chart->entries.size()<60000)return 3;
    for(const auto& x:{"Uffington White Horse","Stonehenge","Newbury","Oxford",
        "Shobdon","Aston Down","Popham","Exeter","Cambridge","Husbands Bosworth",
        "Isle of Wight","The Needles","Tennyson Down","Yr Wyddfa","Snowdon",
        "Pen y Fan","Scafell Pike","Glasgow","Ben Nevis","Isle of Skye",
        "Edinburgh","Cairn Gorm","Cardiff","Penzance","Inverness","Cromer"}){
        auto m=planning::search(chart->entries,[NSString stringWithUTF8String:x],0);
        if(m.empty()){fprintf(stderr,"Missing planner entry: %s\n",x);return 4;}
    }
    // Verify both parse and export outside the original regional rectangle.
    cup::List roundTrip={{"Needles",-72884,-23144,"IOW"},{"Ben Nevis",-285350,663250,"BNV"},
                         {"Land's End",-367674,-82975,"LND"},{"Skye",-358097,716180,"SKY"}};
    auto decoded=cup::parse(cup::encode(roundTrip),*land);
    if(decoded.size()!=roundTrip.size())return 8;
    for(size_t k=0;k<decoded.size();++k){
        if(strcmp(decoded[k].name,roundTrip[k].name)||strcmp(decoded[k].code,roundTrip[k].code)||
           instrument::Task::distance(decoded[k],roundTrip[k])>.02)return 9;
    }
    auto begin=std::chrono::steady_clock::now();
    for(size_t i=0;i<count;++i){
        [picker selectItemWithTag:i+1];[planner xcRoute:picker];
        auto t=planning::decode(planning::encode(chart->task),*land);
        if(t.points.size()!=xc::example(i).points.size()||!t.active()||t.points.size()>instrument::Task::capacity)return 5;
        for(size_t k=1;k<t.points.size();k++){
            auto a=t.points[k-1],b=t.points[k];
            for(int j=0;j<=2000;j++){
                double u=j*.0005;
                if(!land->within(a.x+u*(b.x-a.x),a.y+u*(b.y-a.y)))return 6;
            }
        }
        fprintf(stderr,"%s %.1f km\n",xc::example(i).title,t.length()/1000.);
        [planner layoutSubtreeIfNeeded];
        auto r=[planner bitmapImageRepForCachingDisplayInRect:planner.bounds];
        [planner cacheDisplayInRect:planner.bounds toBitmapImageRep:r];
        NSData *png=[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        NSString* path=[[NSString stringWithUTF8String:argv[2]]stringByAppendingPathComponent:[NSString stringWithFormat:@"plan-%zu.png",i]];
        if(![png writeToFile:path atomically:YES])return 7;
    }
    fprintf(stderr,"%zu planner entries. %.3fs including all bitmap renders\n",chart->entries.size(),std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count());
    return 0;
}}
