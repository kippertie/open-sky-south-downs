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
#include "XCAirspaceMap.hpp"
#include "FlightSetup.hpp"
#include "CockpitAtlas.hpp"
#include <cassert>
int main(int argc,char**argv){@autoreleasepool{
    if(argc!=4)return 1;
    assert(!skychart::local());
    [NSApplication sharedApplication];
    [NSApp setAppearance:[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua]];
    auto land=std::make_unique<Land>();
    if(!land->load(std::string(argv[1])+"/Downs.bin"))return 2;
    for(int feet:{1800,3480,3500,3600,3618}){
        assert(skychart::sliceFeet(british::feet(british::metres(feet)))==feet);
        assert(skychart::sliceFeet(feet-.01)==feet-1);
    }
    Flight f{};f.x=-34225;f.y=35582;f.z=british::metres(3200.);
    instrument::Controls nav;
    NSString *root=[NSString stringWithUTF8String:argv[1]],*out=[NSString stringWithUTF8String:argv[2]];
    auto places=[root stringByAppendingPathComponent:@"Places.tsv"];
    auto render=[&](NSView *page,NSString* name){
        page.wantsLayer=YES;page.layer.backgroundColor=deck::navy().CGColor;
        page.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        [page layoutSubtreeIfNeeded];
        auto r=[page bitmapImageRepForCachingDisplayInRect:page.bounds];
        [page cacheDisplayInRect:page.bounds toBitmapImageRep:r];
        auto png=[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        assert([png writeToFile:[out stringByAppendingPathComponent:name] atomically:YES]);
    };
    skychart::Chart data;
    if(!strcmp(argv[3],"--fetch")){
#ifdef OPEN_SKY_ATLAS_PREVIEW
        assert(NSProcessInfo.processInfo.environment[@"ATLAS_AIP_TEST_CACHE"]);
        assert([[SDUKAIPDownload new] run]);
        data=skychart::local();
        auto offline=skychart::cached();
        assert(offline&&data&&offline->zones.size()==data->zones.size());
#else
        return 3;
#endif
    }else{
        auto bytes=[NSData dataWithContentsOfFile:[NSString stringWithUTF8String:argv[3]]];
        NSString *why=nil;
        data=skychart::decode(bytes,time(nullptr),&why);
        if(!data){NSLog(@"%@",why);return 4;}
        std::atomic_store(&skychart::localAtlas,data);
    }
    assert(data&&data->current(time(nullptr)));
    {
        auto flight=std::make_unique<Session>();flight->route=0;flight->reset();
        auto setup=[[SDFlightSetup alloc]initWithSession:*flight terrain:*land];
        [setup showPage:3];
        auto locations=(NSPopUpButton*)[setup valueForKey:@"location"];
        auto launch=(NSPopUpButton*)[setup valueForKey:@"launch"];
        [launch selectItemAtIndex:0];[setup refresh:launch];
        double lowest=1e6;
        int hits=0;
        for(int i=0;i<atlasflights::count;i++){
            const auto &p=atlasflights::starts[i];
            assert([locations selectItemWithTag:atlasflights::tag-i]);
            [setup refresh:locations];
            auto q=[setup previewPose];
            assert([setup airfieldIndex]==-1&&q.x==p.e-502000&&q.y==p.n-108000);
            assert(fabs(q.hdg/ship::rad-p.heading)<.001);
            assert(std::abs(q.z-land->height(q.x,q.y)-p.agl)<7.63);
            [setup applyTo:*flight];
            flight->reset();flight->setPaused(false);
            for(int frame=0;frame<90;frame++)flight->advance(1./30.,*land);
            assert(!flight->outside&&!flight->ended&&std::isfinite(flight->f.z));
            double u=sin(q.hdg),v=cos(q.hdg);
            for(int d=0;d<=2500;d+=25)for(int l:{0,-160,-80,80,160}){
                NSPoint pos={q.x+d*u-l*v,q.y+d*v+l*u};
                double ground=land->height(pos.x,pos.y),z=q.z-d/31.;
                lowest=std::min(lowest,z-ground);
                for(auto& area:data->zones)
                    if(area.contains(pos)&&area.floorAt(british::feet(ground))<=british::feet(z)&&
                       area.topAt(british::feet(ground))>british::feet(z))hits++;
            }
            if(i==3)render(setup,@"launch.png");
        }
        assert([locations selectItemWithTag:-100]);[setup refresh:locations];
        assert([setup airfieldIndex]==0&&[setup previewPose].x==deck::airfields[0].x);
        assert([locations selectItemWithTag:-1]);[setup refresh:locations];
        assert([setup airfieldIndex]==-1&&[setup previewPose].x==surveys[0].x);
        NSLog(@"%d ridge starts, minimum terrain margin %.1f m, %d sample hits in this cycle",atlasflights::count,lowest,hits);
        assert(lowest>45.);
        // A future chart can legitimately include new or amended areas.
        if(getenv("ATLAS_REVIEW_STARTS"))assert(hits==0);
    }
    auto local=[[SDXCAirspaceMap alloc]initWithLand:*land flight:f controls:nav places:places];
    auto chart=local->chart;
    assert(chart->atlas->surveyed&&chart->atlas==skychart::local()&&local->overlay.enabled);
    assert(chart->atlas->effective==data->effective&&data->zones.size()==chart->atlas->zones.size());
    assert(skychart::withTerrain(chart->atlas,land.get())==chart->atlas);
    int offshore=0;
    for(auto& v:chart->atlas->zones)if(v.overWater){
        assert(v.topAGL&&v.maximum()==v.hi);
        assert(skychart::visible(v,v.hi-1,15)&&!skychart::visible(v,v.hi,15));
        assert(!skychart::atGround(v,v.hi,15,0));
        ++offshore;
    }
    size_t budget=500000;
    assert(!skychart::overSea(NSMakeRect(f.x-1000,f.y-1000,2000,2000),*land->region->country,budget));
    NSLog(@"Checked %d offshore AGL plan outlines against sea level",offshore);
    data=chart->atlas;
    NSPoint home={f.x,f.y};
    auto reading=[chart column:home];
    NSLog(@"HOME %@",reading);
    bool found=false;
    for(auto& v:chart->atlas->zones)if(v.contains(home)&&v.group==0&&v.lo<7000)found=true;
    assert(found);
    int intersections=0,areas=0;
    for(auto& v:chart->atlas->zones){
        assert(skychart::visible(v,v.lo,15)&&!skychart::visible(v,v.maximum(),15));
        assert(!skychart::visible(v,-1,0));
        if(!v.contains(v.label)){NSLog(@"outside %@",v.name);continue;}
        areas++;
        for(NSPoint offset:std::array<NSPoint,3>{{{1.,0.},{0.,1.},{.7071,.7071}}}){
            NSPoint a={v.label.x-200000*offset.x,v.label.y-200000*offset.y};
            NSPoint b={v.label.x+200000*offset.x,v.label.y+200000*offset.y};
            int centre=0;
            skychart::crossings(v,a,b,[&](double l,double r){
                assert(r>l&&r<=1&&l>=0);double k=(l+r)*.5;
                assert(v.contains({a.x+k*(b.x-a.x),a.y+k*(b.y-a.y)}));
                if(l<.5&&r>.5)centre++;intersections++;
            });
            assert(centre==1);
        }
    }
    NSLog(@"%d layers, %d cross-sections",areas,intersections);assert(areas==int(data->zones.size()));
    render(local,@"local.png");
    [local->slice selectItemAtIndex:1];[local filter:nil];
    [local selectPin:{-16500.,45100.}];render(local,@"stack.png");
    assert(local->section->maxHeight>=19500.);
    nav.task.points=xc::circuits[2].points;
    auto panel=[[SDXCAirspaceMap alloc]initWithLand:*land flight:f controls:nav places:places];
    [panel->chart fit:YES];render(panel,@"task.png");
    for(int i=0;i<20;i++){
        [panel->slice selectItemAtIndex:i];[panel filter:nil];
        assert(panel->chart->altitude==skychart::level(i,skychart::sliceFeet(british::feet(f.z))));
        if(i==8)render(panel,@"slice.png");
    }
    auto plan=[[SDTaskPlanner alloc]initWithLand:*land flight:f controls:nav places:places];
    auto layer=(NSPopUpButton*)[plan valueForKey:@"mapLayer"];
    assert(layer.numberOfItems==5);
    [layer selectItemAtIndex:4];[plan updateForecast:layer];
    assert(plan->chart->airLayer);[plan showReading:[plan->chart column:home]];
    render(plan,@"planner-air.png");
    [layer selectItemAtIndex:0];[plan updateForecast:layer];
    assert(!plan->chart->airLayer&&plan->chart->forecastLayer==planning::outlook::Terrain);
    auto s=std::make_unique<Session>();s->f=f;
    nav.zoom=1.9;
    nav.zoom=32.;
    if(skychart::local()){
        std::vector<uint32_t> original;
        for(int j=0;j<2;j++){
            Image img;nav.airspace=j;
            updateDials(img,f,land.get(),s.get(),&nav);
            constexpr auto navRect=cockpit::nav;
            auto r=[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:nil pixelsWide:navRect.w pixelsHigh:navRect.h bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:navRect.w*4 bitsPerPixel:32];
            for(int k=0;k<navRect.h;k++)
                memcpy(r.bitmapData+int(k*navRect.w)*4,img.pixels.data()+int((img.h-navRect.y-navRect.h+k)*img.w+navRect.x),int(navRect.w)*4);
            auto png=[r representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
            assert([png writeToFile:[out stringByAppendingPathComponent:j?@"n1.png":@"off.png"] atomically:YES]);
            if(j)assert(original!=img.pixels);else original=img.pixels;
        }
        NSLog(@"N1 optional overlay passed");
    }
    auto expired=std::make_shared<skychart::Atlas>(*data);
    expired->effective-=28*86400;
    std::atomic_store(&skychart::localAtlas,skychart::Chart(expired));
    assert(!skychart::local());
    local->overlay.state=NSControlStateValueOn;
    chart->atlas=expired;plan->chart->atlas=expired;plan->chart->airLayer=true;
    assert([[chart column:home] isEqualToString:@"No current UK AIP loaded"]);
    [chart checkEdition:nil];[plan->chart checkEdition:nil];
    assert(chart->atlas->zones.empty()&&plan->chart->atlas->zones.empty());
    assert(!local->overlay.enabled&&local->overlay.state==NSControlStateValueOff);
    render(local,@"cycle-change.png");
    assert(local->section->maxHeight==0.);
    NSLog(@"PASS cycle change with the map, profile, planner and cockpit open");
    NSLog(@"PASS aircraft, route profile, column, 20 filters and planner switching");return 0;
}}
