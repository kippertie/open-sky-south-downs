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
#include "XCInspection.hpp"
#include "DetailPreset.hpp"
#include "NavComputer.hpp"
#ifdef SOUTH_DOWNS_PILOT
#include "CupImport.hpp"
#include "TaskPlanner.hpp"
#include "XCAirspaceMap.hpp"
#endif
#include "FlightSetup.hpp"
#include "WeatherPreferences.hpp"
#include "ForecastJob.hpp"
#include "FlyingKeys.hpp"
#include "LightingStarts.hpp"
#include "CloudFlights.hpp"
#include "ShowerStart.hpp"
#include "FlightChoices.hpp"
#include "AircraftDesk.hpp"
#ifdef DOWNS_FLIGHT_TEST
#include "FlightTestRecorder.hpp"
#elif defined(DOWNS_JOLT_LOG)
#include "FlightTestSample.hpp"
#include "JoltRecorder.hpp"
#endif
#include "AppVersion.h"
#include "ColourLab.hpp"
#include "QuickDetail.hpp"
#ifdef DOWNS_FRAME_METRICS
#include "MemoryProbe.hpp"
#endif

#include <fstream>
struct ParkedFlight {
    Session session;
    std::unique_ptr<Session> live;
    ViewRig rig,liveRig;
    int diagnostic=0,liveDiagnostic=0,trial=0,ridge=0;
    bool cockpit=true,liveCockpit=true,wasFlying=false;
};
@interface FlightView : NSView
-(void)begin;
-(void)action:(int)action;
-(void)showGoal;
-(void)lightRelease:(NSMenuItem*)item;
-(void)cloudStart:(NSMenuItem*)item;
-(void)renderAction:(NSMenuItem*)sender;
-(void)changeRendering:(NSInteger)action;
-(void)changeRendering:(NSInteger)action selection:(NSInteger)choice;
-(void)quickDetail:(id)sender;
-(void)closeDetail:(BOOL)restoreMouse;
-(NSString*)renderLabel:(NSInteger)action;
-(void)pauseForBlur;
-(void)shutdown;
-(void)help;
#ifdef DOWNS_FLIGHT_TEST
-(void)shortTests:(id)sender;
-(void)toggleRecording:(id)sender;
-(void)showResults:(id)sender;
-(void)runTests:(id)sender;
#endif
@end

@implementation FlightView {
    Scene _scene;
    FlightFrame _frame;
#ifdef DOWNS_FRAME_METRICS
    flighttest::MemoryProbe _memory;
#endif
#ifdef DOWNS_FLIGHT_TEST
    flighttest::Recorder _tests;
    id _testActivity;
#elif defined(DOWNS_JOLT_LOG)
    jolts::Recorder _jolts;
#endif
    graphics::Controller _detail;
    graphics::DetailPreset _presets;
    graphics::CameraPreset _cameraPreset;
    SDColourLab *_colourLab;
    SDQuickDetail *_quickDetail;
    BOOL _detailCaptured,_detailOutside;
    double _previousWork;
    BOOL _previousMetal;
    weatherlab::Observer _lab;
    SDFlightSetup *_draft;
    std::shared_ptr<weatherlab::ForecastJob> _forecast;
    dispatch_queue_t _weatherQueue;
    double _forecastStart,_seekReady;
    std::unique_ptr<ParkedFlight> _parked;
    BOOL _labDrag,_labScrub,_panelsLoaded,_dayClick;
    weatherlab::PanelDrag _panelDrag;
    double _labMotion;
    NSPoint _labOrigin;
    Session _session;
    instrument::Controls _computer;
    Sound _sound;
    LandscapeView*_terrain;
    BOOL _scrubbing,_dragging,_wasFlying;
    int _ridgeWind;
    flightday::Start _light;
    BOOL _customDay;
    std::unique_ptr<Session> _live;
    ViewRig _liveRig,_beforeNav;
    BOOL _beforeNavCockpit;
    int _liveDiagnostic;
    BOOL _liveCockpit,_clean,_cleanPaused;
    double _dialTime, _nextTitle;
    BOOL _tour,_holdTour,_xcTour;
    int _tourBase,_tourLength;
    ViewMode _fromReplay;
    int _shot;
    double _shotTime;
    std::unique_ptr<Life> _parkedLife;
#ifdef DOWNS_BENCHMARK
    int _bench;
    double _marks[5];
    NSString *_cpuResult;
#endif
    Overlay*_overlay;
    id _timer;
    double _last;
    graphics::DisplayClock _flightClock;
    double _timerSlot;
    BOOL _cursorHeld, _playing, _dirty;
    BOOL _encoderHeld,_encoderMoved;
    NSPoint _dialStart,_dialPrevious;
    double _rotation,_scrollClicks;
}
-(BOOL)acceptsFirstResponder{return YES;}
-(BOOL)acceptsFirstMouse:(NSEvent*)event{return YES;}
-(void)restoreRendering {
    NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
    [prefs registerDefaults:@{@"RangeMode":@1,@"RenderSize":@5,@"Scaling":@2,@"Look":@1,@"Optics":@1,@"Haze":@1,@"DetailedGroundCrew":@YES,
                              @"FineLocalShadows":@YES,@"DetailedPilot":@YES,@"FineClouds":@NO,@"FineGround":@YES,@"AirframeFinish":@YES,@"GroundRelief":@YES}];
    auto value=[&](NSString* name,int limit){
        return int(std::clamp<NSInteger>([prefs integerForKey:name],0,limit));
    };
    auto& look=_scene.look;
    look.resolution=value(@"RenderSize",5);look.scaler=value(@"Scaling",2);
    look.grade=value(@"Look",2);look.lens=value(@"Optics",2);look.haze=value(@"Haze",2);
    graphics::restoreColour(look,prefs);
    _scene.portraitCrew=[prefs boolForKey:@"DetailedGroundCrew"];
    _scene.fineShadows=[prefs boolForKey:@"FineLocalShadows"];
    if([prefs objectForKey:@"PreviousOpenSkyDetail"])
        _presets.previous=value(@"PreviousOpenSkyDetail",graphics::DetailPreset::all);
    _scene.groundRelief=[prefs boolForKey:@"GroundRelief"];
    _scene.clearCoat=[prefs boolForKey:@"AirframeFinish"];
    _scene.detailedTraffic=[prefs boolForKey:@"FineGround"];
    _scene.fineClouds=[prefs boolForKey:@"FineClouds"];
    _scene.portraitPilot=[prefs boolForKey:@"DetailedPilot"];
    int mode=value(@"RangeMode",2);
    _detail.reset(mode!=0,mode==1?30:60);
    _scene.quality=_detail.quality();
}
-(NSString*)renderLabel:(NSInteger)action {
    auto &look=_scene.look;
    switch(action){
    case 0:return [NSString stringWithFormat:@"Draw distance  ·  %@",!_scene.quality.automatic?@"Full":_scene.quality.target==30?@"Auto 30 fps":@"Auto 60 fps"];
    case 1:case 2:return [NSString stringWithFormat:@"Render resolution  ·  %d%%",look.percent()];
    case 3:return [NSString stringWithFormat:@"Upscaling  ·  %@%@",@[@"Bilinear",@"Catmull-Rom",@"MetalFX Spatial"][look.scaler],look.percent()==100?@" (native at 100%)":@""];
    case 4:return [NSString stringWithFormat:@"Colour LUT  ·  %@",@[@"Off",@"Daylight",@"Warm print",@"Imported",@"Neutral",@"Open Sky"][look.grade]];
    case 5:return [NSString stringWithFormat:@"Flare  ·  %@",@[@"Off",@"Subtle",@"Strong"][look.lens]];
    case 6:return [NSString stringWithFormat:@"Haze  ·  %@",@[@"Light",@"Natural",@"Heavy"][look.haze]];
    case 7:return @"Load 3D LUT…";
    case 9:return @"Camera, colour & lens…";
    case 20:return @"Light";
    case 21:return @"Balanced";
    case 22:return @"High";
    case 23:return @"Previous detail settings";
    case 24:return @"Open Sky";
    case 25:return @"Previous camera settings";
    case 27:return @"Nimbus clouds";
    case 26:return _scene.groundRelief?@"Ground relief  ·  On":@"Ground relief  ·  Flat";
    case 15:return _scene.fineShadows?@"Local shadows  ·  Fine":@"Local shadows  ·  Standard";
    case 19:return _scene.clearCoat?@"Glider finish  ·  Gloss":@"Glider finish  ·  Standard";
    case 18:return _scene.detailedTraffic?@"Ground traffic  ·  Detailed up close":@"Ground traffic  ·  Standard";
    case 17:return @"Fine clouds";
    case 16:return _scene.portraitPilot?@"Pilot  ·  Detailed up close":@"Pilot  ·  Standard";
    case 14:return _scene.portraitCrew?@"Ground crew  ·  Detailed up close":@"Ground crew  ·  Standard";
    case 10:return @"Automatic exposure";
    case 11:return @"Darken by ⅓ stop";
    case 12:return @"Brighten by ⅓ stop";
    case 13:return [NSString stringWithFormat:@"Reset compensation  ·  %+.2f EV",look.sceneEV];
    default:return @"Restore display defaults";
    }
}
-(void)renderAction:(NSMenuItem*)sender {
    [self changeRendering:sender.tag];
}
-(void)refreshDetail {
    if(!_quickDetail)return;
    [_quickDetail read:_scene presets:_presets metal:_terrain.usingMetal];
    [_quickDetail rate:_session.fps paused:_session.paused];
}
-(void)closeDetail:(BOOL)restoreMouse {
    if(!_quickDetail)return;
    [_quickDetail removeFromSuperview];_quickDetail=nil;
    _detailOutside=NO;
    if(_detailCaptured){
        _session.gaze=NO;
        if(restoreMouse&&self.window.isKeyWindow&&NSApp.isActive&&!_session.paused&&
           !_session.review&&!_session.ended&&!_session.electricalPanel)[self capture:YES];
    }
    _detailCaptured=NO;
    if(restoreMouse)[self.window makeFirstResponder:self];
    _dirty=YES;
}
-(void)quickDetail:(id)sender {
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(_quickDetail){[self closeDetail:YES];return;}
    if(_lab.active||_tour||_colourLab.visible||!self.window)return;
    _detailCaptured=_cursorHeld;
    if(_detailCaptured){
        // Reuse the existing look-around stability assist while the pointer
        // is off the stick. Tow, rollout and low-speed exclusions still apply.
        _session.gaze=true;
        _session.pan=_session.look;_session.tilt=_session.elevation;
        [self capture:NO];
    }
    _encoderHeld=_dragging=_scrubbing=_detailOutside=NO;
    __weak FlightView *weak=self;
    _quickDetail=[[SDQuickDetail alloc]initWithEdit:^(NSInteger action,NSInteger selection){
        FlightView *view=weak;
        if(!view)return;
        if(action<0){[view closeDetail:YES];return;}
        [view changeRendering:action selection:selection];
        [view.window makeFirstResponder:view];
    }];
    NSSize size=_quickDetail.frame.size;
    [_quickDetail setFrameOrigin:NSMakePoint(NSMaxX(self.bounds)-size.width-16,NSMaxY(self.bounds)-size.height-16)];
    [self addSubview:_quickDetail];
    [self.window makeFirstResponder:self];
    [self refreshDetail];
}
-(void)changeRendering:(NSInteger)action {
    [self changeRendering:action selection:-1];
}
-(void)changeRendering:(NSInteger)action selection:(NSInteger)choice {
    auto& look=_scene.look;
    if(action!=0&&!_terrain.usingMetal){[_overlay toast:action==26?@"Ground relief requires Metal":@"Camera controls require Metal"];return;}
    if(action==27){
        _scene.nimbusClouds=!_scene.nimbusClouds;
        [self refreshDetail];
        _dirty=YES;
        [_overlay toast:_scene.nimbusClouds?@"Clouds  ·  Nimbus":@"Clouds  ·  Open Sky 0.28.1"];
        return;
    }
    auto prefs=NSUserDefaults.standardUserDefaults;
    if((action>=14&&action<=19)||action==26){
        _presets.previous=graphics::DetailPreset::read(_scene);
        [prefs setInteger:_presets.previous forKey:@"PreviousOpenSkyDetail"];
    }
    switch(action){
    case 0:{
        int mode=choice>=0?int(choice):!_scene.quality.automatic?1:_scene.quality.target==30?2:0;
        _detail.reset(mode!=0,mode==1?30:60);
        _scene.quality=_detail.quality();
        break;
    }
    case 1:case 2:look.resolution=std::clamp(choice>=0?int(choice):look.resolution+(action==1?-1:1),0,5);break;
    case 3:look.scaler=choice>=0?std::min(int(choice),2):(look.scaler+1)%3;break;
    case 4:look.grade=look.grade>=4?0:(look.grade+1)%(look.custom?4:3);break;
    case 5:look.lens=(look.lens+1)%3;break;
    case 6:look.haze=(look.haze+1)%3;break;
    case 7:{
        [self pauseForBlur];
        auto panel=NSOpenPanel.openPanel;
        panel.allowedFileTypes=@[@"cube"];panel.allowsMultipleSelection=NO;
        panel.message=@"Select an SDR .cube table with a 0–1 input range and 2–65 samples per axis.";
        if([panel runModal]!=NSModalResponseOK)return;
        NSNumber* length=nil;
        [panel.URL getResourceValue:&length forKey:NSURLFileSizeKey error:nil];
        std::ifstream file(panel.URL.fileSystemRepresentation);
        if(!file||length.unsignedLongLongValue>(32ULL<<20)||!look.importCube(file)){
            [_overlay toast:@"Invalid or unsupported 3D LUT. Colour unchanged."];
            return;
        }
        action=4;
        break;
    }
    case 10:look.autoExposure=!look.autoExposure;break;
    case 11:case 12:look.adjustExposure(action==11?-1:1);break;
    case 13:look.sceneEV=0;break;
    case 26:_scene.groundRelief=!_scene.groundRelief;break;
    case 15:_scene.fineShadows=!_scene.fineShadows;break;
    case 19:_scene.clearCoat=!_scene.clearCoat;break;
    case 18:_scene.detailedTraffic=!_scene.detailedTraffic;break;
    case 17:_scene.fineClouds=!_scene.fineClouds;break;
    case 16:_scene.portraitPilot=!_scene.portraitPilot;break;
    case 14:_scene.portraitCrew=!_scene.portraitCrew;break;
    case 24:case 25:
        if(!_cameraPreset.change(look,action==25))return;
        break;
    case 20:case 21:case 22:case 23:
        if(!_presets.choose(_scene,int(action)-20))return;
        [prefs setInteger:_presets.previous forKey:@"PreviousOpenSkyDetail"];
        break;
    case 8:
        _scene.nimbusClouds=true;
        _presets.choose(_scene,1);
        [prefs removeObjectForKey:@"PreviousOpenSkyDetail"];
        _presets.previous=-1;
        look=graphics::Look{};
        _detail.reset(true,30);_scene.quality=_detail.quality();
        break;
    case 9:{
        if(_colourLab.visible){[_colourLab close];return;}
        [self pauseForBlur];
        if(!_colourLab){
            __weak FlightView *weak=self;
            _colourLab=[[SDColourLab alloc]initWithLook:&look onEdit:^{
                FlightView *view=weak;
                if(!view)return;
                graphics::saveColour(view->_scene.look,NSUserDefaults.standardUserDefaults);
                view->_dirty=YES;
            }];
            NSRect bounds=self.window.screen.visibleFrame;
            NSRect f=_colourLab.frame;
            [_colourLab setFrameOrigin:NSMakePoint(NSMaxX(bounds)-f.size.width-14,NSMidY(bounds)-f.size.height/2)];
        }
        [_colourLab refresh];
        [_colourLab orderFront:self];_dirty=YES;
        return;
    }
    default:return;
    }
    [prefs setInteger:!_scene.quality.automatic?0:_scene.quality.target==30?1:2 forKey:@"RangeMode"];
    [prefs setInteger:look.resolution forKey:@"RenderSize"];
    [prefs setInteger:look.scaler forKey:@"Scaling"];
    graphics::saveColour(look,prefs);
    [_colourLab refresh];
    [prefs setInteger:look.haze forKey:@"Haze"];
    [prefs setBool:_scene.portraitCrew forKey:@"DetailedGroundCrew"];
    [prefs setBool:_scene.fineShadows forKey:@"FineLocalShadows"];
    [prefs setBool:_scene.groundRelief forKey:@"GroundRelief"];
    [prefs setBool:_scene.clearCoat forKey:@"AirframeFinish"];
    [prefs setBool:_scene.detailedTraffic forKey:@"FineGround"];
    [prefs setBool:_scene.fineClouds forKey:@"FineClouds"];
    [prefs setBool:_scene.portraitPilot forKey:@"DetailedPilot"];
    [self refreshDetail];
    _detail.suspend();_previousWork=0;_dirty=YES;
    // Avoid duplicate banners over controls that already show the selection.
    if(_quickDetail&&(action<=3||(action>=14&&action<=23)||action==26))return;
    if(action>=10&&action<=13)[_overlay toast:[NSString stringWithFormat:@"%@ exposure    %+.2f EV",look.autoExposure?@"Auto":@"Manual",look.sceneEV]];
    else if(action==24)[_overlay toast:@"Open Sky camera  ·  −0.19 EV  ·  14.8 stops"];
    else if(action==25)[_overlay toast:@"Previous camera settings restored"];
    else if(action==23)[_overlay toast:@"Previous detail settings restored"];
    else if(action>=20&&action<=22)[_overlay toast:[NSString stringWithFormat:@"Scene detail  ·  %@",[self renderLabel:action]]];
    else if(action==17)[_overlay toast:_scene.fineClouds?@"Fine clouds on":@"Fine clouds off"];
    else [_overlay toast:action==8?@"Display defaults restored":[self renderLabel:action]];
}
-(BOOL)validateMenuItem:(NSMenuItem*)item {
#ifdef SOUTH_DOWNS_PILOT
    if(item.action==@selector(airspaceSource:)||item.action==@selector(airspaceMap:)){
#ifdef DOWNS_FLIGHT_TEST
        if(_tests.automatic||_tests.recording)return NO;
#endif
        return !_tour&&!_lab.active&&!_live&&!_parked&&!_session.review;
    }
#endif
    if(item.action==@selector(lowLevelTour:)){
#ifdef DOWNS_FLIGHT_TEST
        if(_tests.automatic||_tests.recording)return NO;
#endif
        return !_tour&&!_lab.active&&!_live&&!_parked&&!_session.review&&!_colourLab.visible;
    }
    if(item.action==@selector(quickDetail:)){
#ifdef DOWNS_FLIGHT_TEST
        if(_tests.automatic)return NO;
#endif
        item.state=_quickDetail?NSControlStateValueOn:NSControlStateValueOff;
        return !_tour&&!_lab.active&&!_colourLab.visible;
    }
    if(item.action==@selector(deckAction:)||item.action==@selector(lightRelease:)||item.action==@selector(cloudStart:)){
        if(_tour||_lab.active)return NO;
#ifdef DOWNS_FLIGHT_TEST
        if(_tests.automatic)return NO;
#endif
        if(item.action==@selector(lightRelease:)||item.action==@selector(cloudStart:))return !_parked&&!_live&&!_session.review;
        if(item.tag>=uiHangar&&item.tag<=uiSailplane){
            if(item.tag==uiSailplane)item.state=_session.f.isGrob()?NSControlStateValueOff:NSControlStateValueOn;
            return !_parked&&!_live&&!_session.review;
        }
        if(item.tag==uiElectric){
            item.title=_session.f.isGrob()?@"Engine controls    E":@"Electric sustainer    E";
            return !_session.ended&&!_session.review;
        }
        if(item.tag==uiTow&&_session.f.isGrob())return NO;
        if(item.tag>=uiMotor&&item.tag<=uiFull)return _session.f.isGrob()&&!_session.ended&&!_session.review;
        if(item.tag==uiReplay)return _session.review||_session.replayDuration()>0;
        if(item.tag==uiCloudBase){
            auto& w=_session.air;
            item.title=w.cloudBaseMSL?[NSString stringWithFormat:@"Cloud base  ·  %.0f ft MSL…",british::feet(w.cloudBaseMSL)]:@"Cloud base…";
            return !_parked&&!_session.review&&!_session.ended&&fronts::adjustableBase(w.day,fronts::at(w,_session.f.time).pattern);
        }
        if(item.tag==uiOpenLab)return !_session.review;
        if(item.tag==uiChoices||item.tag==uiPlanner||item.tag==uiSetup||item.tag==uiRestart)return !_parked&&!_session.review;
        if(item.tag==uiPlay){item.title=_session.paused?@"Resume flight":@"Pause flight";return !_session.ended||_session.review;}
        return YES;
    }
    if(item.action!=@selector(renderAction:))return YES;
    if(item.tag==10)item.state=_scene.look.autoExposure?NSControlStateValueOn:NSControlStateValueOff;
    auto tag=item.tag;
    if(tag==17)item.state=_scene.fineClouds?NSControlStateValueOn:NSControlStateValueOff;
    if(tag==27)item.state=_scene.nimbusClouds?NSControlStateValueOn:NSControlStateValueOff;
    if(tag==24)item.state=_scene.look.filmCamera()?NSControlStateValueOn:NSControlStateValueOff;
    if(tag==25&&!_cameraPreset.available(_scene.look))return NO;
    if(tag>=20&&tag<=22)
        item.state=graphics::DetailPreset::mode(_scene)==tag-20?NSControlStateValueOn:NSControlStateValueOff;
    if(tag==23&&(_presets.previous<0||_presets.previous==graphics::DetailPreset::read(_scene)))return NO;
    if(tag==1||tag==2){
        item.title=[NSString stringWithFormat:@"%@ resolution  ·  %d%%",tag==1?@"Lower":@"Raise",_scene.look.percent()];
        if(tag==1?_scene.look.resolution==0:_scene.look.resolution==5)return NO;
    }else item.title=[self renderLabel:tag];
    return tag==0||_terrain.usingMetal;
}
-(void)begin {
#ifndef DOWNS_BENCHMARK
#ifdef DOWNS_FLIGHT_TEST
    _detail.reset(false);
#else
    [self restoreRendering];
#endif
#endif
    auto resources=NSBundle.mainBundle.resourcePath.fileSystemRepresentation;
#ifdef SOUTH_DOWNS_PILOT
    constexpr bool softwareMips=false;
#else
    constexpr bool softwareMips=true;
#endif
    if(!resources||!_scene.load(resources,softwareMips)){
        NSAlert* alert=[NSAlert new];alert.messageText=@"Open Sky scenery could not be read";
        alert.informativeText=@"Please start the application from a complete unzipped copy.";[alert runModal];[NSApp terminate:nil];return;
    }
#ifdef SOUTH_DOWNS_PILOT
    cup::restore(_scene.land);
    _computer.task=planning::restore(_scene.land);
    cup::refresh(_scene.land);
#endif
    self.wantsLayer=YES;self.layer.backgroundColor=NSColor.blackColor.CGColor;
    _terrain=[[LandscapeView alloc]initWithFrame:self.bounds scene:_scene];
    _frame.warmExterior(_scene);
#ifdef DOWNS_FRAME_METRICS
    _frame.backgroundPanel=true;
    _memory.start(_terrain.usingMetal?MTLCreateSystemDefaultDevice():nil);
#endif

    _overlay=[[Overlay alloc]initWithFrame:self.bounds];[self showGoal];
    for(NSView *v in @[_terrain,_overlay]){
        v.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;v.wantsLayer=YES;[self addSubview:v];
    }
    _scene.history=&_session;
    _dialTime=-1;
    _last=CACurrentMediaTime();_dirty=YES;
    // Align frame starts with the current screen, including when the
    // window moves between a ProMotion display and a desktop monitor.
    if(@available(macOS 14.0,*)){
        CADisplayLink *link=[self displayLinkWithTarget:self selector:@selector(tick:)];
        link.preferredFrameRateRange=CAFrameRateRangeMake(60,60,60);
        [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
        _timer=link;
    }
    if(!_timer){
        NSTimer *timer=[NSTimer timerWithTimeInterval:1./60 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
        [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
        _timer=timer;
    }
    [self.window makeFirstResponder:self];
#ifndef DOWNS_BENCHMARK
    // Start paused in the combined day. The observer and tour are both
    // reachable immediately without capturing the cursor on launch.
    _session.wind=Session::dayWind(soaring::Fair);
    _customDay=YES;_light=flightday::spring;
    _session.reset();_light.apply(_session.air);
    _last=CACurrentMediaTime();
#endif
    [self tick:nil];
#ifdef DOWNS_FLIGHT_TEST
    BOOL compact=[[NSBundle.mainBundle objectForInfoDictionaryKey:@"SDShortFlightTests"] boolValue];
    [self runTests:compact?@YES:nil];
#endif
#ifdef DOWNS_BENCHMARK
    if(_terrain.usingMetal)[_terrain toggleRenderer];
    _bench=1;_session.stats=true;_session.muted=true;
    _session.setPaused(false);_last=CACurrentMediaTime();
#endif
}
-(void)resizeSubviewsWithOldSize:(NSSize)oldSize{[super resizeSubviewsWithOldSize:oldSize];_dirty=YES;}
#ifdef DOWNS_FLIGHT_TEST
-(void)showResults:(id)sender{
    if(_tests.directory)[NSWorkspace.sharedWorkspace openURL:[NSURL fileURLWithPath:_tests.directory isDirectory:YES]];
}
-(void)toggleRecording:(id)sender{
    if(_tests.automatic||_lab.active||_tour)return;
    if(_tests.recording)_tests.drain=flighttest::now();
    else _tests.open(false,_terrain.metalDeviceName,self.window.screen);
    _dirty=YES;_nextTitle=0;
}
-(void)stopSuite:(BOOL)complete{
    _tests.stop(complete);
    if(_testActivity){[NSProcessInfo.processInfo endActivity:_testActivity];_testActivity=nil;}
    _session.setPaused(true);_session.muted=false;
    [self capture:NO];_previousWork=0;_nextTitle=0;_dirty=YES;
    if([[NSBundle.mainBundle objectForInfoDictionaryKey:@"SDAutoClose"] boolValue])
        dispatch_async(dispatch_get_main_queue(),^{[NSApp terminate:nil];});
}
-(void)cueTest:(int)index{
    _frame.panel.invalidate();
    if(!_tests.next(_session,index)){[self stopSuite:NO];return;}
    _scene.rig=ViewRig{};_scene.diagnostics=0;_scene.cockpit=true;
    _computer=instrument::Controls{};
    _detail.reset(false);_scene.quality=_detail.quality();_scene.timing={};
    _previousWork=0;_dialTime=-1;_nextTitle=0;_dirty=YES;
    _last=flighttest::now();
}
-(void)shortTests:(id)sender{[self runTests:@YES];}
-(void)runTests:(id)sender{
    if(_tests.recording||_lab.active||_tour)return;
    [self pauseForBlur];
    _tests.shortRun=[sender isKindOfClass:NSNumber.class]&&[sender boolValue];
    _tests.viewCycle=[[[NSBundle mainBundle] objectForInfoDictionaryKey:@"SDViewCycle"] boolValue];
    if(!_tests.open(true,_terrain.metalDeviceName,self.window.screen)){
        self.window.title=_tests.status;_dirty=YES;return;
    }
    _clean=_cleanPaused=NO;
    [_overlay resetGuide];[_overlay trial:0];
    _testActivity=[NSProcessInfo.processInfo beginActivityWithOptions:NSActivityIdleDisplaySleepDisabled|NSActivityUserInitiated
        reason:@"Measure frame presentation during the automated flight suite"];
    [self cueTest:0];
}
// Let AppKit and the display continue to run while the last few Metal
// completions arrive. No log writes or callback waits within a measured leg.
-(BOOL)testTransition:(double)now{
    if(!_tests.drain)return NO;
    if(now-_tests.drain<1.5&&_tests.recording->pending())return YES;
    if(!_tests.automatic){_tests.stop(YES);_nextTitle=0;_dirty=YES;_last=flighttest::now();return YES;}
    int next=_tests.nextCase();
    if(!_tests.plan.finished(_session)||_session.ended){[self stopSuite:NO];return YES;}
    if(next>=flighttest::count){[self stopSuite:YES];return YES;}
    if(!_tests.save(true)){[self stopSuite:NO];return YES;}
    [self cueTest:next];return YES;
}
#endif
-(void)capture:(BOOL)on{
    if(on==_cursorHeld)return;
    _cursorHeld=on;
    if(on){
        [NSCursor hide];CGAssociateMouseAndMouseCursorPosition(false);
    }else{
        CGAssociateMouseAndMouseCursorPosition(true);[NSCursor unhide];
    }
}
-(void)pauseForBlur {
    [self closeDetail:NO];
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
    _tests.interrupt();
#elif defined(DOWNS_JOLT_LOG)
    _jolts.interrupt();
#endif
    #ifdef DOWNS_BENCHMARK
    if(_bench)return;
    #endif
    if(_lab.active){
        _lab.paused=true;_lab.clearKeys();_labScrub=_labDrag=NO;_panelDrag.end();_dirty=YES;
    }
    if(!_session.paused){
        _session.setPaused(true);_dirty=YES;
    }
    // A hidden window may receive no further display links.
    [_terrain setFlightActive:NO];
    _frame.panel.invalidate();
    _scrubbing=_dragging=NO;
    [self capture:NO];
    _sound.update(_session.f,_session.ctrl,true,false);
}
-(void)resumeFlight {
    [self closeDetail:NO];
    if(_colourLab.visible)[_colourLab close];
    if(!self.window.isKeyWindow)return;
    _cleanPaused=NO;
    if(_session.ended)[self resetFlight];
    if(!_playing){_sound.start();_playing=YES;}
    // Do the one-off request before starting the live simulation clock.
    [_terrain setFlightActive:YES];
    _session.setPaused(false);_last=CACurrentMediaTime();_dirty=YES;
    [self capture:!_session.review];
}
-(void)shutdown{
    if(_lab.active)[self savePanels];
    if(_forecast)_forecast->stop=true;
    [_colourLab close];_colourLab=nil;
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.recording)_tests.stop(false);
    if(_testActivity){[NSProcessInfo.processInfo endActivity:_testActivity];_testActivity=nil;}
#elif defined(DOWNS_JOLT_LOG)
    _jolts.shutdown();
#endif
    [_terrain setFlightActive:NO];
    [self pauseForBlur];[_timer invalidate];_timer=nil;_sound.stop();
}
-(void)changeRenderer {
    [_terrain toggleRenderer];
    [self refreshDetail];
    _last=CACurrentMediaTime();_previousWork=0;_dirty=YES;
}
-(void)tick:(id)sender {
    if(!_terrain)return;
#ifdef SOUTH_DOWNS_PILOT
    if(!NSApp.modalWindow&&cup::publish(_computer)){_dialTime=-1;_dirty=YES;}
#endif
    bool paced=_scene.quality.automatic&&_scene.quality.target==30&&_terrain.usingMetal&&!_tour&&!_lab.active;
#ifdef DOWNS_FLIGHT_TEST
    if(getenv("PACE30"))paced=true;
#endif
    double previous=_last,now=CACurrentMediaTime();
    if(paced&&!_session.paused){
        // Take input on the latest display tick we can afford. A
        // single late present must not add an extra frame indefinitely.
        double slot=now;
        if(@available(macOS 14.0,*)){
            if([sender isKindOfClass:CADisplayLink.class]){
                slot=[(CADisplayLink*)sender targetTimestamp];
            }
        }
        if(slot<_timerSlot-.002&&_timerSlot-slot<.060)return;
        // Try the next refresh before starting simulation or taking an
        // upload slot. A missing callback cannot block the run loop.
        const auto& feedback=_scene.delivery;
        if(feedback&&feedback->queued>=3&&now-previous<.06)return;
        _timerSlot=std::abs(_timerSlot-slot)>.020?slot+1./30:_timerSlot+1./30;
    }else _timerSlot=0;
    double dt=std::max(0.,now-previous);_last=now;
    Session&s=_session;
#ifdef DOWNS_BENCHMARK
    if(_bench==3)return;
#else
#ifdef DOWNS_FLIGHT_TEST
    if([self testTransition:now])return;
    if(_tests.automatic){
        if(!(self.window.occlusionState&NSWindowOcclusionStateVisible)){
            _tests.interrupt();return;
        }
        if(_tests.interrupted)dt=1./60;
    }else if(!s.paused&&(!self.window.keyWindow||!NSApp.isActive||dt>1.0))[self pauseForBlur];
    if(_tests.recording&&(_tour||_lab.active||s.paused))_tests.interrupt();
#else
    if(!s.paused&&(!self.window.keyWindow||!NSApp.isActive||dt>1.0))[self pauseForBlur];
#endif
#endif
#ifdef DOWNS_JOLT_LOG
    bool recording=!s.paused&&!_tour&&!_lab.active&&!self.inLiveResize&&
        (self.window.occlusionState&NSWindowOcclusionStateVisible);
    if(!recording)_jolts.interrupt();
#endif
    // Only consecutive live/replay frames contribute. Time spent in a
    // menu, a paused flight, a tour or a different renderer is unrelated.
    bool continuous=!_tour&&!_lab.active&&!s.paused&&_previousWork>0&&_previousMetal==_terrain.usingMetal&&dt<.5;
    if(!continuous){_detail.suspend();_scene.timing={};_scene.delivery.reset();}
    _scene.pacePresentation=paced&&!s.paused;
    if(!_tour&&!_lab.active&&!s.paused&&_terrain.usingMetal){
        if(!_scene.delivery)_scene.delivery=std::make_shared<graphics::Delivery>();
        auto& feedback=*_scene.delivery;
        const double span=_terrain.gpuMS;
        for(unsigned k=0;k<feedback.count;k++){
            _detail.delivered(feedback.period[k],span);
            _scene.timing.add(feedback.period[k],_previousWork,span,(paced?1./30:1./60)+.0005);
        }
        feedback.count=0;
    }else if(continuous)_detail.sample(dt,_previousWork,0.);
    _previousWork=0;
    _scene.rig.presentationLag=0;
    _scene.quality=_detail.quality();
#ifdef DOWNS_FRAME_METRICS
    [_terrain setFlightActive:!_tour&&!_lab.active&&!s.paused];
#endif
    if(_tour){
        if(!self.window.keyWindow||!NSApp.isActive)return;
        if(_holdTour&&!_dirty&&![_terrain refiningTrees])return;
        _dirty=NO;
        if(!_holdTour)_shotTime+=std::min(dt,.12);
        double duration=_xcTour?xcinspection::seconds:views::duration(_shot);
        if(_shotTime>=duration){
            _shotTime-=duration;_shot=_xcTour?_tourBase+(_shot+1-_tourBase)%_tourLength:(_shot+1)%views::count;
        }
        // Keep the live flight, recorder, camera settings and controls
        // parked. The tour uses this same world, GPU and framebuffer.
        auto rig=_scene.rig;auto history=_scene.history;
        int diagnostic=_scene.diagnostics;bool cockpit=_scene.cockpit;
        auto size=self.bounds.size;
        if(_xcTour)xcinspection::observe(_scene,_shot,_shotTime,size.width/std::max(1.,size.height));
        else views::prepare(_scene,_shot,_shotTime,size.width/std::max(1.,size.height),_holdTour?0:dt);
        [_terrain presentScene:_scene weather:_scene.atmosphere];
        _scene.rig=rig;_scene.history=history;_scene.diagnostics=diagnostic;_scene.cockpit=cockpit;
        if(_xcTour){
            auto& camera=xcinspection::series[_shot];
            self.window.title=[NSString stringWithFormat:@"Open Sky Atlas    /    %s   ·   %.0f m AGL   ·   %d of %d      /      ← →   Views      Space   %@      M   Midpoint      Esc   Return",
                camera.label,camera.agl,_shot+1-_tourBase,_tourLength,_holdTour?@"Play":@"Hold"];
        }else self.window.title=[NSString stringWithFormat:@"%@    /    %@    ·    %d of %d    /    %@    /    J   JM     F   Fields     D   Details     ↑   Rivers     ← →   View     Space   %@       Esc   Return",
            downsVersion,[NSString stringWithUTF8String:views::label(_shot)],_shot+1,views::count,_terrain.usingMetal?@"Metal":@"CPU",_holdTour?@"Play":@"Hold"];
        return;
    }
    if(_lab.active){[self observerTick:dt];return;}
    if(s.paused&&!_dirty&&![_terrain refiningTrees])return;
    _dirty=NO;
    double target=0;
    if(@available(macOS 14.0,*)){
        if([sender isKindOfClass:CADisplayLink.class])target=[(CADisplayLink*)sender targetTimestamp];
    }
    const double frameTime=_flightClock.step(now,previous,s.paused?0:target,dt);
#ifdef DOWNS_FLIGHT_TEST
    flighttest::Capture capture(s.paused?nullptr:_tests.recording,now,dt,_tests.segment);
    if(capture.frame)_tests.interrupted=false;
#elif defined(DOWNS_JOLT_LOG)
    auto batch=recording?_jolts.begin(now,previous,_terrain.usingMetal,s.review):nullptr;
    flighttest::Capture capture(batch,now,dt,_jolts.segment);
#endif
#ifdef DOWNS_FRAME_METRICS
    auto *metrics=capture.frame;
    if(metrics){metrics->target=target;_memory.stamp(*metrics);}
#endif
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)_tests.plan.step(s,_scene.land,_scene.rig,frameTime);
    else s.advance(frameTime,_scene.land);
#else
    s.advance(frameTime,_scene.land);
#endif
    if(!s.review&&!s.paused&&!_live&&!_parked&&_computer.task.advance(s.f.x,s.f.y,s.f.time)){
        [self showGoal];_dialTime=-1;
        [_overlay toast:_computer.task.finished()?@"Task complete":[@"Next    ·    " stringByAppendingString:_overlay.taskLabel]];
    }
    if(s.paused||s.review||s.electricalPanel)[self capture:NO];
    if(_terrain.usingMetal&&!s.paused&&_scene.timing.actualRate>0)s.fps=_scene.timing.actualRate;
    if(_quickDetail)[_quickDetail rate:s.fps paused:s.paused];
    float chase=s.review&&_scene.rig.mode==ViewMode::Robin?float(_scene.rig.robinDistance):0.f;
    float propDistance=0.f;
    if(s.f.isGrob()&&_scene.rig.mode!=ViewMode::Pilot){
        auto& camera=_scene.cam;
        auto position=Axis{camera.eye.x,camera.eye.y,camera.eye.z};
        auto hub=Axis{s.f.x,s.f.y,s.f.z}+s.f.forward*(grob::propellerX+s.f.cgShift)+s.f.up*grob::propellerZ;
        double range=(position-hub).length();
        propDistance=float(std::isfinite(range)&&range>0.&&range<5000.?std::max(1.,range):_scene.rig.distance);
    }
    _sound.update(s.f,s.ctrl,s.paused||s.muted,s.vario,.01f*s.varioLevel,&s.air,&_scene.contacts,chase,propDistance);
#ifdef DOWNS_FRAME_METRICS
    if(metrics)metrics->physics=flighttest::msSince(now);
#endif
#ifdef DOWNS_BENCHMARK
    double sim=CACurrentMediaTime();
#endif
    auto sz=self.bounds.size;
    _scene.rig.aspect=sz.width/std::max(1.,sz.height);
    _scene.rig.zoom=s.zoom;
    _scene.rig.skyHeld=s.keys[44];
    _scene.rig.stepGlance(frameTime,s.paused);
    auto display=s.displayPose(_scene.rig.headState,_scene.rig.presentationLag);
    bool refresh=_scene.cockpit && _scene.rig.mode==ViewMode::Pilot &&
        (s.paused || s.f.time<_dialTime || s.f.time-_dialTime>=.079);
    if(!s.paused&&_terrain.usingMetal)[_terrain readAhead:_scene];
    instrument::Controls temporary;
    const auto *nav=&_computer;
    if((_live||_parked)&&_computer.task.active()){temporary=_computer;temporary.task={};nav=&temporary;}
    auto lighting=_frame.prepare(_scene,s,*nav,refresh,s.paused?0:frameTime,_terrain.usingMetal,true,&display);
    _scene.ridgeGuide.update(_scene.land,s.air,display,s.ridgeGuide&&!_clean&&!_scene.rig.navFocus&&(!s.paused||s.review));
    if(refresh)_dialTime=s.f.time;
    double prep=CACurrentMediaTime();
    [_terrain presentScene:_scene lighting:lighting];
#ifdef DOWNS_FRAME_METRICS
    double afterDraw=flighttest::now();
    if(metrics){metrics->prep=1000.*(prep-now);metrics->draw=1000.*(afterDraw-prep);}
#endif
    if(!s.paused){
        if(!_terrain.usingMetal)_scene.timing.add(dt,(prep-now)*1000.,0.);
        else _scene.timing.prep=(prep-now)*1000.;
    }
    if(s.paused || now>_nextTitle || _nextTitle==0){
        NSString* mode=_terrain.usingMetal?@"Metal":@"CPU";
#ifdef DOWNS_FLIGHT_TEST
        NSString *testTitle=_tests.title(s);
        if(testTitle)self.window.title=testTitle;
        else
#endif
        self.window.title=s.stats?[NSString stringWithFormat:@"Open Sky Atlas    ·    %@    ·    %.0f fps",mode,s.fps]:
            s.review?@"Open Sky Atlas    ·    Replay":s.paused?
                (_cleanPaused?[NSString stringWithFormat:@"Open Sky Atlas    ·    %@    ·    Return to fly",_scene.nimbusClouds?@"Nimbus clouds":@"0.28.1 clouds"]:@"Open Sky Atlas"):
                @"Open Sky Atlas    ·    Esc to pause";
        _nextTitle=now+.75;
    }
    _overlay.hidden=(_colourLab.visible&&s.paused)||(_clean&&(!s.paused||s.review))||(_cleanPaused&&s.paused&&!s.review&&!s.ended);
    [_overlay update:&s scene:&_scene metal:_terrain.usingMetal];
#ifdef DOWNS_FRAME_METRICS
    if(metrics){
        metrics->ui=flighttest::msSince(afterDraw);
        metrics->total=flighttest::msSince(now);
#ifdef DOWNS_FLIGHT_TEST
        _tests.sample(*metrics,s,_scene,self.window);
#else
        flighttest::conditions(*metrics,s,_scene,now-_jolts.base);
        _jolts.stamp(*metrics);
#endif
    }
#endif
    if(!s.paused){
        _previousWork=1000*(CACurrentMediaTime()-now);
        _previousMetal=_terrain.usingMetal;
    }
#ifdef DOWNS_BENCHMARK
    if(_bench && !s.paused){
        double end=CACurrentMediaTime();
        if(s.f.time>.35){
            _marks[0]++;_marks[1]+=dt;_marks[2]+=sim-now;_marks[3]+=prep-sim;_marks[4]+=end-prep;
        }
        if(_marks[1]>=2.4){
            double k=1000./_marks[0];
            NSString *t=[NSString stringWithFormat:@"%@ %.1f fps   sim %.2f   prep %.2f   draw %.2f   GPU %.2f ms",_terrain.usingMetal?@"Metal":@"CPU",_marks[0]/_marks[1],k*_marks[2],k*_marks[3],k*_marks[4],_terrain.usingMetal?_terrain.gpuMS:0.];
            if(_bench==1){
                _cpuResult=t;[_terrain toggleRenderer];s.reset();_bench=2;
                for(auto&v:_marks)v=0;
            }else{
                _bench=3;s.setPaused(true);[_timer invalidate];
                self.window.title=[NSString stringWithFormat:@"%@  /  %@",_cpuResult,t];
                [NSTimer scheduledTimerWithTimeInterval:100 repeats:NO block:^(NSTimer*tm){[NSApp terminate:nil];}];
            }
        }
    }
#endif
}
-(void)endNavigator {
    if(!_scene.rig.navFocus)return;
    auto& v=_scene.rig;
    double t=v.navMix;
    v=_beforeNav;
    if(v.mode==ViewMode::Pilot&&!v.cutaway&&_beforeNavCockpit)v.navMix=t;
    v.reset();_scene.cockpit=_beforeNavCockpit;_dialTime=-1;_dirty=YES;
}
-(void)navigator {
    auto& v=_scene.rig;
    if(v.navFocus){[self endNavigator];return;}
    _beforeNav=v;_beforeNavCockpit=_scene.cockpit;
    v.mode=ViewMode::Pilot;v.cutaway=v.showPedals=false;
    v.navFocus=true;v.reset();_scene.cockpit=true;_dialTime=-1;_dirty=YES;
    if(_computer.enabled)[_overlay toast:@"P   Page      − / =   MC      Scroll   Map scale"];
}
#include "WeatherController.hpp"
-(void)setView:(ViewMode)m {
    [self endNavigator];_scene.rig.navMix=0;
    if(_scene.rig.followShadow){_scene.rig.followShadow=false;_scene.cockpit=true;}
    _scene.rig.mode=m;
    if(m!=ViewMode::Pilot){_scene.rig.instruments=false;_scene.rig.glance=0;}
    _scene.rig.reset();_dirty=YES;
    if(m==ViewMode::Pilot)_dialTime=-1;
    [_overlay toast:[NSString stringWithFormat:@"%s    ·    Tab to switch",ViewRig::label(m)]];
}
-(void)saveTrace:(BOOL)igc {
    [self pauseForBlur];
    if((igc?_session.recordedDuration():_session.replayDuration())==0){[_overlay toast:@"Fly for a moment to record a flight"];return;}
    if(igc&&_session.recordedDuration()<1.){[_overlay toast:@"A simulated IGC track needs one second of flight"];return;}
    NSSavePanel *save=[NSSavePanel savePanel];
    save.title=@"Export the recorded flight";save.nameFieldStringValue=igc?@"South-Downs-SIM.igc":@"South-Downs-Flight.csv";
    save.canCreateDirectories=YES;
    if([save runModal]==NSModalResponseOK && save.URL){
        bool ok=igc?_session.exportIGC(save.URL.fileSystemRepresentation):_session.exportCSV(save.URL.fileSystemRepresentation);
        [_overlay toast:ok?(igc?@"Full simulated flight saved as IGC":@"Recorded flight exported to CSV"):@"Could not save this trace"];
        if(!ok)NSBeep();
    }
    [self.window makeFirstResponder:self];_dirty=YES;_last=CACurrentMediaTime();
}
-(void)resetFlight {
    [_overlay resetGuide];_session.reset(&_scene.land);_scene.rig.reset();
    _frame.panel.invalidate();
    if(!_parked){_computer.task.reset();[self showGoal];}
    if(_customDay&&!_session.setup.active)_light.apply(_session.air);
    sunward::frame(_scene,_session);_dialTime=-1;_dirty=YES;
}
-(void)deckAction:(NSMenuItem*)item {
    [self action:int(item.tag)];
}
-(void)cloudStart:(NSMenuItem*)item {
    if(_tour||_lab.active||_session.review||_live||_parked)return;
    if(item.tag<0||item.tag>=cloudflights::count)return;
    const auto& start=cloudflights::starts[item.tag];
    if(_colourLab.visible){[_colourLab close];[self.window makeKeyAndOrderFront:nil];}
    [self endNavigator];
    BOOL resume=!_session.paused;
    [self pauseForBlur];
    if(_session.advanced){
        auto ask=[NSAlert new];
        ask.messageText=[NSString stringWithFormat:@"Start %s?",start.label];
        ask.informativeText=@"Starting another flight clears the current track and replay.";
        [ask addButtonWithTitle:@"Start flight"];[ask addButtonWithTitle:@"Cancel"];
        if([ask runModal]!=NSAlertFirstButtonReturn){
            if(resume)[self resumeFlight];
            return;
        }
    }
    cloudflights::configure(_session,start);
    _ridgeWind=_session.wind;_computer.overview=false;
    _clean=NO;_cleanPaused=YES;
    [self resetFlight];
    cloudflights::aim(_scene,_session,start);
    _previousWork=0;_detail.suspend();_nextTitle=0;
    [self.window makeFirstResponder:self];_last=CACurrentMediaTime();
}
-(void)lightRelease:(NSMenuItem*)item {
    if(_tour||_lab.active||_session.review||_live||_parked){
        [_overlay toast:@"Return to live flight before choosing a start"];return;
    }
    if(_colourLab.visible){[_colourLab close];[self.window makeKeyAndOrderFront:nil];}
    [self endNavigator];[self pauseForBlur];
    bool cloud=item.tag==1;
    if(item.tag==6){
        if(!sunward::shower(_session,_scene.land)){[_overlay toast:@"Shower release is outside the scenery"];return;}
    }else if(item.tag>=3)sunward::practice(_session,_scene.land,int(item.tag));
    else sunward::configure(_session,cloud);
    _ridgeWind=_session.wind;_computer.overview=false;
    _scene.rig.stand=Stand{};_cleanPaused=NO;
    [self resetFlight];_previousWork=0;_detail.suspend();
    [self.window makeFirstResponder:self];
    [self resumeFlight];
    if(item.tag>=3&&item.tag<6&&_session.f.isGrob()){
        [_overlay toast:@"Fixed gear   ·   B for airbrakes     G on rollout"];return;
    }
    [_overlay toast:item.tag==6?@"Sunlit shower    ·    Eastbound    ·    21 June   16:20 UTC":item.tag>=3?[NSString stringWithFormat:@"%s   ·   Gear down   ·   B on rollout",_session.setup.name.c_str()]:cloud?@"Cloud glory     ·     0 returns to the cockpit":@"West along the ridge     ·     10 April   17:52 UTC"];
}
-(void)route:(int)n {
    Session&s=_session;
    s.setup.active=false;
    auto high=[](int r){return r==4||r==5;};
    if(high(s.route)&&!high(n))s.wind=_ridgeWind;
    if(!high(s.route)&&high(n))_ridgeWind=s.wind;
    if(high(n))s.wind=3;
    if(isSurvey(n)){
        if(!_scene.land.region)return;
        if(s.wind>2)s.wind=0;
#ifdef SOUTH_DOWNS_PILOT
        static_assert(instrument::ridgeCount==surveyCount+1);
        int release=n-surveyFirst;
        _computer.target=release==surveyCount-1?release:release+2;
#else
        _computer.target=surveys[n-surveyFirst].target;
#endif
    }else if(isSurvey(s.route))_computer.target=0;
    s.route=n;
    [self resetFlight];
    if(isSurvey(n)){
        [_overlay toast:[NSString stringWithFormat:@"%s   ·   Ridge flight",surveys[n-surveyFirst].name]];
        return;
    }
    if(!s.paused)[_overlay toast:@[@"Chanctonbury   ·   Eastbound",@"Home ridge   ·   Westbound",@"Three bowls   ·   Eastbound",@"Steyning   ·   High start",@"Still air    ·    5,000 ft   /   54 kt",@"Still air    ·    5,000 ft   /   100 kt",@"Chanctonbury   ·   Crest pass"][n]];
}
-(void)trial:(int)index {
    [self endNavigator];_scene.rig.navMix=0;
    if(!_live){
        _live=std::make_unique<Session>(std::move(_session));
        if(!_live->review)_wasFlying=!_live->paused;
        _liveRig=_scene.rig;_liveDiagnostic=_scene.diagnostics;_liveCockpit=_scene.cockpit;
    }
    _session=Session{};
    _session.muted=_live->muted;_session.vario=_live->vario;_session.varioLevel=_live->varioLevel;
    _scene.rig=ViewRig{};_scene.cockpit=true;_scene.diagnostics=index>=4?0:1;
    _scene.rig.mode=index==4?ViewMode::Rigid:ViewMode::Orbit;
    _scene.rig.orbitAz=-.55;_scene.rig.orbitEl=.44;_scene.rig.distance=18.;
    if(index==8){
        _scene.rig.mode=ViewMode::Pilot;_scene.rig.cutaway=true;_scene.rig.showPedals=true;
    }
    if(index==7||index==9){
        _scene.rig=_liveRig;_scene.rig.mode=ViewMode::Pilot;
        _scene.rig.reset();_scene.rig.instruments=false;_scene.rig.glance=0;
        _scene.rig.cutaway=_scene.rig.showPedals=false;
    }
    if(index==6){
        _scene.rig.orbitAz=2.83;_scene.rig.orbitEl=-.20;_scene.rig.distance=16.;
        _session.stats=true;
    }
    if(index==5){
        _scene.rig.orbitAz=2.15;_scene.rig.orbitEl=-.14;_scene.rig.distance=10.;
        _session.losses=true;
    }
    _clean=_scrubbing=_dragging=NO;
    [self capture:NO];
    if(!trials::generate(_session,_scene.land,index)){
        _session=std::move(*_live);_live.reset();_scene.rig=_liveRig;
        _scene.diagnostics=_liveDiagnostic;_scene.cockpit=_liveCockpit;
        [_overlay trial:0];_dirty=YES;[self pauseForBlur];
        [_overlay toast:@"Unable to prepare flight"];return;
    }
    _dialTime=-1;_cleanPaused=NO;[_overlay trial:index];
    if(index==9)[_overlay toast:@"Comma   Nav computer   ·   Shift T   Trace   ·   Click Take over to fly"];
    [self resumeFlight];
}
-(void)matchScreen {
    [self pauseForBlur];
    auto& v=_scene.rig;
    NSAlert* a=[NSAlert new];
    a.messageText=@"Match the pilot view to your screen";
    a.informativeText=@"Measure the width of the simulator picture, then your distance from the centre of the screen. Enter both in centimetres. Recheck after resizing. Scroll to return to a wider view.";
    NSView* fields=[[NSView alloc]initWithFrame:NSMakeRect(0,0,300,74)];
    auto field=[&](NSString* label,double value,double y){
        NSTextField* name=[NSTextField labelWithString:label];name.frame=NSMakeRect(0,y+3,175,20);
        NSTextField* val=[[NSTextField alloc]initWithFrame:NSMakeRect(178,y,112,25)];
        val.doubleValue=value;[fields addSubview:name];[fields addSubview:val];return val;
    };
    auto width=field(@"Picture width (cm)",v.screenWidth>0?v.screenWidth:60,42);
    auto dist=field(@"Eye distance (cm)",v.eyeDistance>0?v.eyeDistance:60,8);
    width.nextKeyView=dist;dist.nextKeyView=width;
    a.accessoryView=fields;[a addButtonWithTitle:@"Apply"];[a addButtonWithTitle:@"Cancel"];
    [a.window setInitialFirstResponder:width];
    if([a runModal]==NSAlertFirstButtonReturn){
        if(v.calibrate(width.doubleValue,dist.doubleValue)){
            v.mode=ViewMode::Pilot;v.instruments=false;v.reset();_dialTime=-1;
            [_overlay toast:[NSString stringWithFormat:@"Pilot field of view   %.1f°",v.fov]];
        }else [_overlay toast:@"Use positive measurements giving a 24°–105° view"];
    }
    [self.window makeFirstResponder:self];_dirty=YES;_last=CACurrentMediaTime();
}
-(void)toggleTour {
    if(_tour){
        _scene.life=std::move(*_parkedLife);_parkedLife.reset();
        _session.gaze=false;_dialTime=-1;_nextTitle=0;
    }else{
        [self pauseForBlur];
        _parkedLife=std::make_unique<Life>(_scene.life);
        _holdTour=NO;_shot=0;_shotTime=0;
    }
    _xcTour=NO;_tour=!_tour;_overlay.hidden=_tour;_dirty=YES;_last=CACurrentMediaTime();
}
-(void)lowLevelTour:(id)sender {
    if(_tour||_lab.active||_session.review||_live||_parked)return;
    if(_quickDetail)[self closeDetail:YES];
    [self toggleTour];_xcTour=YES;
    bool national=[sender tag]==1,ridges=[sender tag]==2;
    _tourBase=ridges?xcinspection::count-xcinspection::atlasCount:(national?xcinspection::ruralCount:0);
    _tourLength=ridges?xcinspection::atlasCount:(national?xcinspection::nationalCount:xcinspection::ruralCount);
    _shot=_tourBase;
}
#include "TourerController.hpp"
-(void)flightChoices:(int)group {
    if(_tour||_session.review||_lab.active||_live)return;
    if(_parked){[self openWeatherLab];return;}
    if(_colourLab.visible)[_colourLab close];
    [self pauseForBlur];
    auto cards=[NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:@"Views"];
    auto page=[[SDFlightChoices alloc]initWithGroup:group advanced:_session.advanced assets:cards];
    BOOL go=[SDFlightSheet present:page title:@"Flight choices" accept:@"Start flight"
        note:@"Choose a tow or an airborne start, practise an approach or watch a demonstration." parent:self.window];
    [self.window makeKeyAndOrderFront:nil];[self.window makeFirstResponder:self];
    _dirty=YES;_last=CACurrentMediaTime();
    if(go)[self action:int(page.choice)];
}
#ifdef SOUTH_DOWNS_PILOT
-(void)airspaceSource:(NSMenuItem*)sender {
    if(_tour||_session.review||_lab.active||_live||_parked)return;
    if(_colourLab.visible)[_colourLab close];
    [self pauseForBlur];
    bool inspect=skychart::manage();
    if(!skychart::local())_computer.airspace=false;
    _frame.panel.invalidate();_dialTime=-1;_dirty=YES;_last=CACurrentMediaTime();
    [self.window makeKeyAndOrderFront:nil];[self.window makeFirstResponder:self];
    if(inspect)[self airspaceMap:nil];
}
-(void)airspaceMap:(id)sender {
    if(_tour||_session.review||_lab.active||_live||_parked)return;
    if(_colourLab.visible)[_colourLab close];
    [self pauseForBlur];
    if(skychart::load(nil)->zones.empty()){
        [self airspaceSource:nil];return;
    }
    NSString* path=[NSBundle.mainBundle pathForResource:@"Places" ofType:@"tsv"];
    auto page=[[SDXCAirspaceMap alloc]initWithLand:_scene.land flight:_session.f controls:_computer places:path];
    BOOL apply=[SDFlightSheet present:page title:@"Airspace map" accept:nil
        note:@"Click to inspect, drag to pan and scroll to zoom. Simulation only. Never use for navigation." parent:self.window];
    if(apply){
        _computer.airspace=skychart::local()&&page->overlay.state==NSControlStateValueOn;
        if(_computer.airspace)_computer.enabled=true;
        _frame.panel.invalidate();
    }
    [self.window makeKeyAndOrderFront:nil];[self.window makeFirstResponder:self];
    _dialTime=-1;_dirty=YES;_last=CACurrentMediaTime();
}
-(void)taskPlanner {
    if(_tour||_session.review||_lab.active||_live||_parked)return;
    if(_colourLab.visible)[_colourLab close];
    [self pauseForBlur];
    NSString* path=[NSBundle.mainBundle pathForResource:@"Places" ofType:@"tsv"];
    auto draft=[[SDTaskPlanner alloc]initWithLand:_scene.land flight:_session.f controls:_computer places:path];
    [draft forecastFor:_session.air];
    BOOL apply=[SDFlightSheet present:draft title:@"Task planner" accept:@"Set task"
        note:@"Add points in order. Drag the map to pan or scroll to zoom." parent:self.window];
    [self.window makeKeyAndOrderFront:nil];[self.window makeFirstResponder:self];
    if(apply){
        [draft apply:_computer];
        if(draft.releaseAtStart){
            auto& s=_session;
            const auto& points=_computer.task.points;const auto& p=points.front();
            auto pose=startFlight(0,s.air);pose.x=p.x;pose.y=p.y;
            pose.z=_scene.land.height(p.x,p.y)+british::metres(2500.);
            if(points.size()>1)pose.hdg=std::atan2(points[1].x-p.x,points[1].y-p.y);
            pose.tas=pose.ias/std::sqrt(ship::sigma(pose.z));pose.setAxes();
            s.setup={true,s.air,pose,p.name,0};s.route=0;
            [self endNavigator];_scene.rig.mode=ViewMode::Pilot;_scene.cockpit=true;_scene.diagnostics=0;
            [self resetFlight];
        }
        _frame.panel.invalidate();
        [self showGoal];
    }
    _dialTime=-1;_dirty=YES;_last=CACurrentMediaTime();
}
#endif
-(void)showGoal{
    const auto& task=_computer.task;
    _overlay.taskLabel=task.active()?(task.finished()?@"Task complete":
        [NSString stringWithFormat:@"%zu/%zu   %s",task.index()+1,task.points.size(),task.goal().name]):nil;
}
-(void)action:(int)n {
    if(n==uiDetail){[self quickDetail:nil];return;}
    if(_quickDetail)[self closeDetail:YES];
    Session &s=_session;ViewRig&v=_scene.rig;_dirty=YES;
    if(n>=uiHangar&&n<=uiSailplane){[self chooseAircraft:n];return;}
    if(n>=uiMotor&&n<=uiFull){[self tourerAction:n];return;}
    if(s.f.isGrob()&&(abs(n)==uiBallast||abs(n)==uiCG)){[self chooseAircraft:uiHangar];return;}
    if(n==uiElectric){
        if(s.ended||s.review||_tour||_lab.active)return;
        [self endNavigator];
        BOOL editing=!s.electricalPanel;
        if(s.paused&&editing)[self resumeFlight];
        if(s.paused)return;
        _clean=_cleanPaused=NO;
        _encoderHeld=_dragging=_scrubbing=NO;
        _rotation=_scrollClicks=0.;
        s.electricalPanel=editing;
        s.gaze=false;
        [self capture:!editing];
        _overlay.needsDisplay=YES;
        return;
    }
    if(abs(n)>=uiFCU&&abs(n)<=uiPush){
        if(s.f.isGrob()||!s.electricalPanel||s.paused||s.review||s.ended)return;
        auto& e=s.ctrl.electrical;
        switch(abs(n)){
            case uiFCU:e.display=!e.display;break;
            case uiGuard:e.cover();break;
            case uiCooling:s.ctrl.nozzle=!s.ctrl.nozzle;break;
            case uiPower:if(e.guard)e.power=!e.power;else [_overlay toast:@"Lift the red guard first"];break;
            case uiThrottle:e.rotate(n>0?1:-1);break;
            case uiPush:++e.press;break;
        }
        _dialTime=-1;_overlay.needsDisplay=YES;return;
    }
    if(n==uiChoices||n==uiApproaches){[self flightChoices:n==uiApproaches?3:0];return;}
#ifdef SOUTH_DOWNS_PILOT
    if(n==uiPlanner){[self taskPlanner];return;}
#endif
    if(n>=uiDayFirst&&n<uiDayFirst+outings::Count){
        if(s.review||_parked||_tour||_live||_lab.active)return;
        int day=n-uiDayFirst;
        if(!outings::prepare(s,_scene.land,day)){[_overlay toast:@"This start is outside the scenery"];return;}
        [self endNavigator];[self pauseForBlur];
        v=ViewRig{};_scene.cockpit=true;_scene.diagnostics=0;
        _clean=_cleanPaused=NO;_customDay=YES;
        const auto& a=s.setup.weather;_light={a.ordinal,a.epoch,a.holdSun};
        _ridgeWind=s.wind;_computer.overview=false;
#ifdef SOUTH_DOWNS_PILOT
        _computer.target=outings::cards[day].site;
#endif
        [self resetFlight];[self resumeFlight];return;
    }
    if(n==uiLashamLocal||n==uiLashamDowns){
        if(s.review||_parked||_tour||_live||_lab.active)return;
        if(!_scene.land.within(-34220.,35580.)){[_overlay toast:@"Lasham terrain unavailable"];return;}
        [self endNavigator];[self pauseForBlur];
        v=ViewRig{};_scene.cockpit=true;_scene.diagnostics=0;
        _clean=_cleanPaused=NO;_customDay=YES;_light=flightday::spring;
        s.route=0;_computer.overview=false;
#ifdef SOUTH_DOWNS_PILOT
        _computer.target=n==uiLashamDowns?instrument::butserIndex():instrument::lashamIndex;
#endif
        s.wind=_ridgeWind=Session::dayWind(soaring::Fair);s.weatherSeed=17;
        s.applyWeather();_light.apply(s.air);
        bool local=n==uiLashamLocal;
        if(local){s.air.from=265.*ship::rad;s.air.speed=7.;s.air.turbulence=.45;}
        s.setup={true,s.air,towing::start(_scene.land,s.air,local?towing::Local:towing::Downs),
                 local?"Lasham · Local aerotow":"Lasham · Southbound",0};
        [self resetFlight];[self resumeFlight];return;
    }
    if(n==uiScenery){[self toggleTour];return;}
    if(n==uiTow){
        if(s.f.isGrob()){[_overlay toast:@"Self-launch   ·   Use E for the engine"];return;}
        if(!s.review&&!s.ended){
            ++s.ctrl.releaseSerial;
            [_overlay toast:s.paused?@"Tow release   ·   Pull on resume":@"Tow release   ·   Single pull"];
        }
        return;
    }
    if(n>=uiRouteFirst&&n<uiRouteFirst+surveyFirst+surveyCount){
        if(s.review||_parked)return;
        [self endNavigator];v=ViewRig{};_scene.cockpit=true;_scene.diagnostics=0;
        _ridgeWind=s.wind=0;_customDay=YES;_light=flightday::spring;
        [self route:n-uiRouteFirst];[self resumeFlight];return;
    }
    if(n>=uiAirFirst&&n<uiAirFirst+Session::windCount){
        if(s.review||_parked)return;
        [self endNavigator];v=ViewRig{};_scene.cockpit=true;_scene.diagnostics=0;
        s.setup.active=false;s.wind=_ridgeWind=n-uiAirFirst;s.route=0;
        [self resetFlight];[self resumeFlight];return;
    }
    if(n==uiSetup||n==uiCloudBase){
        if(!s.review&&!_parked){
            [self openWeatherLab];
            _lab.setupVisible=true;_lab.help=_lab.clean=false;
            [_draft showPage:n==uiSetup?3:0];[self refreshPanels];
        }
        return;
    }
    if(n==uiColour){NSMenuItem *item=[NSMenuItem new];item.tag=9;[self renderAction:item];return;}
    if((n>=uiGrass&&n<=uiSunset)||n==uiShower){
        NSMenuItem *item=[NSMenuItem new];item.tag=n==uiShower?6:n>=uiGlory?1+n-uiGlory:3+n-uiGrass;
        [self lightRelease:item];return;
    }
    if(abs(n)==uiStepBrake||n==uiGear){
        if(s.review||s.ended)return;
        if(n==uiGear){
            if(s.f.isGrob()){[_overlay toast:@"Fixed gear   ·   Hold G for the wheel brakes"];return;}
            if(s.f.tow.engaged()&&(s.f.tow.onWheel||s.f.z-s.f.tow.field<50.)){
                [_overlay toast:@"Wheel down during launch"];return;
            }
            s.ctrl.gear=s.ctrl.gear>.5?0.:1.;
            [_overlay toast:s.ctrl.gear>.5?@"Gear down selected":@"Gear up selected"];
        }else s.changeAirbrake(n>0?1:-1);
        return;
    }
    if(abs(n)==uiTraffic){
        if(s.review){[_overlay toast:@"Leave replay to change local air traffic"];return;}
        _scene.trafficLevel=(_scene.trafficLevel+(n>0?1:3))%4;
        _dirty=YES;[_overlay setNeedsDisplay:YES];return;
    }
    if(n==uiRidgeGuide){
        s.ridgeGuide=!s.ridgeGuide;
        if(s.ridgeGuide)_clean=_cleanPaused=NO;
        if(!s.paused)[_overlay toast:s.ridgeGuide?@"Ridge wind    ·    Amber rises    ·    Blue sinks":@"Ridge wind guide off"];
        _dirty=YES;[_overlay setNeedsDisplay:YES];return;
    }
    if(n==uiOpenLab){if(!s.review)[self openWeatherLab];return;}
    if(n==uiGuide||n==uiNextCore){
        if(n==uiNextCore)[_overlay nextCore];else [_overlay toggleGuide];
        if(_overlay.guideEnabled){_clean=NO;_cleanPaused=NO;}
        if(!s.paused&&n==uiGuide)[_overlay toast:_overlay.guideEnabled?@"Estimated climb in a 33° turn   ·   ⇧ K   Next core":@"Thermal guide off"];
        return;
    }
    switch(abs(n)){
        case uiFlyFair:case uiFlySingle:case uiPanel:case uiCamera:case uiResetView:
        case uiPilot:case uiCutaway:case uiField:case uiFore:case uiHeight:
            [self endNavigator];v.navMix=0;break;
    }
    int d=n<0?-1:1;
    if(s.review){
        switch(abs(n)){
            case uiFair:case uiBlue:case uiSingle:case uiShear:case uiRidge:case uiSeed:case uiSources:case uiFlyFair:case uiFlySingle:
            case uiRoute:case uiSurvey:case uiWind:case uiAssist:case uiStick:case uiRestart:case uiCG:case uiBallast:
                [_overlay toast:@"Return to your flight first"];return;
        }
    }
    switch(abs(n)){
        case uiPlay:if(s.paused)[self resumeFlight];else [self pauseForBlur];break;
        case uiSurvey:{
            if(!_scene.land.region)break;
            int launch=isSurvey(s.route)?(s.route-surveyFirst+1)%surveyCount:0;
            [self endNavigator];v.mode=ViewMode::Pilot;v.cutaway=false;v.instruments=false;
            [self route:surveyFirst+launch];
            break;
        }
        case uiRoute:{
            int count=surveyFirst+(_scene.land.region?surveyCount:0);
            [self route:(count+s.route+d)%count];break;
        }
        case uiWind:
            s.setup.active=false;
            s.wind=(Session::windCount+s.wind+d)%Session::windCount;
            if(isSurvey(s.route)&&s.wind>=4){s.route=0;_computer.target=0;}
            [self resetFlight];
            if(!s.paused)[_overlay toast:[airLabel(s.wind) stringByAppendingString:@"   ·   Flight reset"]];
            break;
        case uiFair:case uiBlue:case uiSingle:case uiShear:case uiRidge:{
            int wind=Session::dayWind(n==uiRidge?soaring::Legacy:soaring::Day(n-uiFair+1));
            if(!s.setup.active&&wind==s.wind&&(n!=uiSingle||s.route==0))break;
            s.setup.active=false;
            s.wind=wind;
            if(n==uiSingle||(isSurvey(s.route)&&wind>=4)){s.route=0;_computer.target=0;}
            [self resetFlight];
            break;
        }
        case uiSources:
            if(s.air.day&&s.air.day!=soaring::Single&&!s.fromLab){
                s.fieldSources=(s.fieldSources+3+d)%3;
                [self resetFlight];
            }
            break;
        case uiSeed:
            if(s.air.day&&s.air.day!=soaring::Single){
                s.weatherSeed=1+(s.weatherSeed-1+99+d)%99;
                [self resetFlight];
            }
            break;
        case uiFlyFair:case uiFlySingle:
            s.setup.active=false;
            s.route=0;_computer.target=0;s.wind=Session::dayWind(n==uiFlyFair?soaring::Fair:soaring::Single);
            _light=flightday::spring;_customDay=YES;
            if(n==uiFlyFair)s.weatherSeed=17;
            v.mode=ViewMode::Pilot;v.cutaway=v.showPedals=v.instruments=false;v.glance=0;
            _scene.cockpit=true;_scene.diagnostics=0;_clean=NO;
            [self resetFlight];[self resumeFlight];
            break;
        case uiAssist:s.assist=(3+s.assist+d)%3;break;
        case uiStick:s.spring=!s.spring;break;
        case uiRestart:[self resetFlight];[self resumeFlight];break;
        case uiVarioGain:case uiVarioSwitch:{
            if(n==uiVarioSwitch)s.vario=!s.vario;else s.changeVario(d);
            [_overlay toast:!s.vario?@"Vario off":[NSString stringWithFormat:@"Vario   %d%%%@",s.varioLevel,s.muted?@"   ·   Master muted":@""]];
            break;
        }
        case uiSound:s.muted=!s.muted;[_overlay toast:s.muted?@"Sound off":@"Sound on"];break;
        case uiStats:s.losses=false;s.stats=!s.stats;break;
        case uiBallast:s.ballast=(4+int(s.ballast/40)+d)%4*40.;[self resetFlight];break;
        case uiCG:s.cgShift=((7+int(lround(s.cgShift*50))+d)%5-2)*.02;[self resetFlight];break;
        case uiCamera:[self setView:v.nextMode(d,s.review,s.f.tow.destination!=towing::None)];break;
        case uiTugCamera:
            if(s.review&&s.f.tow.destination!=towing::None)
                [self setView:v.mode==ViewMode::Robin?ViewMode::Orbit:ViewMode::Robin];
            break;
        case uiHoldStand:{
            if(v.roadside()&&v.stand.cut>=0&&s.review){
                v.stand.held=!v.stand.held;
                [_overlay toast:v.stand.held?@"Camera held    ·    Drag to follow    ·    F to release":@"Automatic ground views"];
            }
            break;
        }
        case uiGround:{
            auto next=!s.review?ViewMode::Ground:v.mode==ViewMode::Pass?ViewMode::Tripod:
                      v.mode==ViewMode::Tripod?ViewMode::Ground:ViewMode::Pass;
            [self setView:next];
            [_overlay toast:next==ViewMode::Pass?@"Ground pan    ·    Fixed lens with room to move":
                next==ViewMode::Tripod?@"Tripod    ·    Stationary view between cuts":@"Telephoto    ·    Automatic tracking"];
            break;
        }
        case uiHead:v.headScale=.5*((int(lround(2*v.headScale))+4+d)%4);
            [_overlay toast:[NSString stringWithFormat:@"Head motion   %.0f%%",100*v.headScale]];break;
        case uiScale:[self matchScreen];break;
        case uiWatch:[self trial:7];break;
        case uiPilot:[self trial:8];break;
        case uiThermal:[self trial:9];break;
        case uiCutaway:
            v.followShadow=false;
            if(v.mode!=ViewMode::Pilot)[self setView:ViewMode::Pilot];
            v.cutaway=!v.cutaway;v.showPedals=false;v.instruments=false;v.glance=0;
            _scene.cockpit=true;_dialTime=-1;
            s.pan=s.tilt=s.look=s.elevation=0;
            [_overlay toast:v.cutaway?@"Control cutaway   ·   Shift C to return":@"Pilot view"];
            break;
        case uiPanel:
            v.followShadow=false;
            if(v.mode!=ViewMode::Pilot)[self setView:ViewMode::Pilot];
            v.cutaway=false;v.instruments=!v.instruments;_scene.cockpit=true;_dialTime=-1;
            s.pan=s.tilt=s.look=s.elevation=0;break;
        case uiField:if(v.roadside()){v.scroll(d);break;}v.setFov(v.fov+d*2.);
            [_overlay toast:[NSString stringWithFormat:@"Pilot field of view   %.0f°",v.fov]];break;
        case uiHeight:v.height=std::clamp(v.height+d*.005,-.05,.045);break;
        case uiFore:v.fore=std::clamp(v.fore+d*.01,-.08,.06);break;
        case uiResetView:s.losses=false;v=ViewRig{};_scene.cockpit=true;_scene.diagnostics=0;
            s.pan=s.tilt=s.look=s.elevation=0;s.resetZoom();s.gaze=false;_dialTime=-1;break;
        case uiAnalyse:_scene.diagnostics=(_scene.diagnostics+d+6)%6;break;
        case uiSlow:case uiBreak:case uiRudder:case uiLoop:case uiConfig:case uiDive:[self trial:n-uiSlow+1];break;
        case uiReplay:{
            _clean=NO;
            if(_live){
                bool muted=s.muted,vario=s.vario;int level=s.varioLevel;
                s=std::move(*_live);_live.reset();s.muted=muted;s.vario=vario;s.varioLevel=level;
                s.keys.fill(false);s.gaze=false;s.resetZoom();
                _scene.rig=_liveRig;_scene.diagnostics=_liveDiagnostic;_scene.cockpit=_liveCockpit;
                [_overlay trial:0];_dialTime=-1;
                if(s.paused)[self pauseForBlur];else{_last=CACurrentMediaTime();[self capture:!s.review];}
            }else if(s.review){
                s.returnLive();if(v.replayOnly())[self setView:_fromReplay];_scene.rig.reset();_dialTime=-1;
                if(_wasFlying&&!s.ended)[self resumeFlight];
                else [self pauseForBlur];
            }else{
                _wasFlying=!s.paused;
                _fromReplay=v.mode;
                if(s.beginReplay()){
                    _scene.rig.reset();[self pauseForBlur];
                }else [_overlay toast:@"Fly for a moment to record a flight"];
            }
            break;
        }
        case uiSpeed:{
            constexpr double speed[]={.1,.25,.5,1.,2.,4.};
            int i=0;while(i<5&&speed[i]!=s.replaySpeed)i++;
            s.replaySpeed=speed[(6+i+d)%6];break;
        }
        case uiBack:case uiNext:s.jogReplay(n==uiBack?-1.:1.);break;
        case uiRecord:
            if(s.reFly()){_last=CACurrentMediaTime();_scene.rig.reset();}
            else [_overlay toast:@"Move the playhead back to re-fly"];break;
        case uiTakeOver:
            if(s.takeOver()){
                if(!_parked){if(_live)_computer.task.reset();else _computer.task.rewind(s.f.time);[self showGoal];}
                if(v.replayOnly())v.mode=ViewMode::Pilot;
                if(_live){
                    _live.reset();[_overlay trial:0];
                    if(_scene.rig.mode!=ViewMode::Pilot){_scene.rig=_liveRig;_scene.rig.mode=ViewMode::Pilot;}
                    _scene.rig.instruments=false;_scene.rig.cutaway=false;_scene.rig.showPedals=false;
                    _scene.rig.glance=0;_scene.diagnostics=0;
                    _dialTime=-1;
                }
                _clean=NO;_scene.rig.reset();[self resumeFlight];
            }
            else [_overlay toast:@"Choose a point before the flight ended"];break;
        case uiSave:[self saveTrace:NO];break;
        case uiHelp:[self help];break;
    }
}
-(void)moveView:(NSEvent*)e{
    if(_tour)return;
    if(_scene.rig.mode==ViewMode::Pilot){
        _scene.rig.followShadow=false;
        _session.gaze=true;_session.pointer(e.deltaX,e.deltaY);
    }else{
        if(_scene.rig.roadside()){_scene.rig.stand.frame(e.deltaX,e.deltaY);_dirty=YES;return;}
        if(_scene.rig.mode!=ViewMode::Orbit&&_scene.rig.mode!=ViewMode::Robin)[self setView:ViewMode::Orbit];
        _scene.rig.adjustOrbit(e.deltaX,e.deltaY);
    }
    _dirty=YES;
}
-(void)mouseMoved:(NSEvent*)e{
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(!_cursorHeld)return;
    if(_session.gaze)[self moveView:e];else _session.pointer(e.deltaX,e.deltaY);
}
-(void)scrub:(NSEvent*)e{
    double t=[_overlay fraction:[self convertPoint:e.locationInWindow fromView:nil]];
    if(_session.seekReplay(t*_session.replayDuration())){_dirty=YES;}
}
-(void)mouseDragged:(NSEvent*)e{
    if(_quickDetail)return;
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(_lab.active){
        if(_panelDrag.active()){
            auto p=[self convertPoint:e.locationInWindow fromView:nil];
            double k=weatherlab::panelScale(self.bounds.size.width,self.bounds.size.height);
            _labMotion=std::max(_labMotion,hypot(p.x-_labOrigin.x,p.y-_labOrigin.y));
            if(k>0&&_labMotion>=2.){
                _panelDrag.update(p.x/k,p.y/k,self.bounds.size.width/k,self.bounds.size.height/k,_lab.panels,_lab.compact);
                [self refreshPanels];
            }
            return;
        }
        _dirty=YES;
        if(_labScrub){
            _lab.seek([_overlay fraction:[self convertPoint:e.locationInWindow fromView:nil]]);
            _seekReady=CACurrentMediaTime()+.10;
        }
        if(_labDrag){
            _labMotion+=fabs(e.deltaX)+fabs(e.deltaY);
            _lab.drag(e.deltaX,e.deltaY,(e.modifierFlags&NSEventModifierFlagShift)!=0,self.bounds.size.width);
        }
        return;
    }
    if(_session.electricalPanel){
        if(_encoderHeld){
            if(_session.f.isGrob()){[self tourerPower:e];return;}
            NSPoint m=[self convertPoint:e.locationInWindow fromView:nil],p=_dialPrevious,o=_overlay.encoder;
            _dialPrevious=m;
            if(hypot(m.x-_dialStart.x,m.y-_dialStart.y)>3.)_encoderMoved=YES;
            if(!_encoderMoved)return;
            double x=p.x-o.x,y=p.y-o.y,u=m.x-o.x,v=m.y-o.y;
            if(hypot(_dialStart.x-o.x,_dialStart.y-o.y)>10.&&hypot(x,y)>6.&&hypot(u,v)>6.)
                _rotation+=std::remainder(atan2(u,v)-atan2(x,y),2.*M_PI)/.26;
            else _rotation+=(m.x-p.x+m.y-p.y)/10.;
            int ticks=int(_rotation);
            _rotation-=ticks;
            if(ticks){
                _session.ctrl.electrical.rotate(ticks,(e.modifierFlags&NSEventModifierFlagShift)!=0);
                _dirty=YES;_dialTime=-1;_overlay.needsDisplay=YES;
            }
        }
        return;
    }
    if(_scrubbing){[self scrub:e];return;}
    if(_dragging){[self moveView:e];return;}
    [self mouseMoved:e];
}
-(void)mouseUp:(NSEvent*)e{
    if(_quickDetail){if(_detailOutside)[self closeDetail:YES];return;}
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(_lab.active){
        if(_panelDrag.active()){
            if(_dayClick&&_labMotion<2.)_lab.change(weatherlab::collapseDay);
            _panelDrag.end();[self refreshPanels];[self savePanels];return;
        }
        if(_labDrag&&_labMotion<3.){
            _lab.pick(_labOrigin.x/std::max(1.,self.bounds.size.width),_labOrigin.y/std::max(1.,self.bounds.size.height));
        }
        _labDrag=_labScrub=NO;_dirty=YES;return;
    }
    if(_encoderHeld){
        if(_session.electricalPanel&&!_encoderMoved&&!_session.f.isGrob())[self action:uiPush];
        _encoderHeld=NO;return;
    }
    if(_scrubbing)[self scrub:e];
    if(_dragging)_session.gaze=false;
    _scrubbing=_dragging=NO;
}
-(void)rightMouseDragged:(NSEvent*)e{
    if(_quickDetail)return;
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(_lab.active){if(!_lab.help)_lab.drag(e.deltaX,e.deltaY,true,self.bounds.size.width);_dirty=YES;return;}
    [self moveView:e];
}
-(void)otherMouseDown:(NSEvent*)e{
    // A middle click is accessible even when flying with the pointer captured.
    if(e.buttonNumber==2&&!_tour&&!_lab.active){[self quickDetail:nil];return;}
    [super otherMouseDown:e];
}
-(void)rightMouseDown:(NSEvent*)e{
    if(_quickDetail)return;
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(!_lab.active)_session.gaze=true;}
-(void)rightMouseUp:(NSEvent*)e{
    if(_quickDetail)return;
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(!_lab.active)_session.gaze=false;}
-(void)flagsChanged:(NSEvent*)e{
    if(_quickDetail)return;
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    bool shift=(e.modifierFlags&NSEventModifierFlagShift)!=0;
    if(_lab.active)_lab.fast=shift;else _session.gaze=shift&&!_session.electricalPanel;
}
-(void)magnifyWithEvent:(NSEvent*)e{
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(_lab.active&&!_lab.help){_lab.dolly(-9*e.magnification);_dirty=YES;}
}
-(void)scrollWheel:(NSEvent*)e{
    if(_quickDetail)return;
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(_tour)return;
    double delta=e.scrollingDeltaY;
    // Shift can move a detented wheel's vertical input onto AppKit's X axis.
    if(_session.electricalPanel&&_session.f.isGrob()&&(e.modifierFlags&NSEventModifierFlagShift)
        &&std::abs(e.scrollingDeltaX)>std::abs(delta))delta=e.scrollingDeltaX;
    double steps=-delta*(e.hasPreciseScrollingDeltas?.045:1.);
    if(_session.electricalPanel){
        if(e.momentumPhase!=NSEventPhaseNone)return;
        _scrollClicks-=steps;
        int clicks=int(_scrollClicks);
        _scrollClicks-=clicks;
        if(clicks){
            if(_session.f.isGrob()){
                auto& throttle=_session.ctrl.piston.throttle;
                throttle=std::clamp(throttle+clicks*((e.modifierFlags&NSEventModifierFlagShift)?.005:.025),0.,1.);
            }else _session.ctrl.electrical.rotate(clicks,(e.modifierFlags&NSEventModifierFlagShift)!=0);
            _dirty=YES;_dialTime=-1;_overlay.needsDisplay=YES;
        }
        return;
    }
    if(_lab.active){if(!_lab.help)_lab.dolly(steps,(e.modifierFlags&NSEventModifierFlagOption)!=0);_dirty=YES;return;}
    auto &v=_scene.rig;
    if(v.navFocus&&_computer.enabled){_computer.overview=false;_computer.scale(steps);_dialTime=-1;}
    else if(v.mode==ViewMode::Pilot)v.setFov(v.fov+2.*steps);
    else v.scroll(steps);
    _dirty=YES;
}
-(void)mouseDown:(NSEvent*)e{
    if(_quickDetail){_detailOutside=YES;return;}
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(_tour)return;
    if(_lab.active){[self observerMouse:e];return;}
    if(_cursorHeld)return;
    int action=_overlay.hidden?0:[_overlay action:[self convertPoint:e.locationInWindow fromView:nil]];
    if(_session.electricalPanel){
        if(action==uiGrobSlider&&_session.f.isGrob()){
            _encoderHeld=YES;_encoderMoved=YES;[self tourerPower:e];return;
        }
        if(action==uiEncoder){
            _encoderHeld=YES;_encoderMoved=NO;_rotation=0.;
            _dialPrevious=_dialStart=[self convertPoint:e.locationInWindow fromView:nil];return;
        }
        if(abs(action)==uiThrottle&&(e.modifierFlags&NSEventModifierFlagShift)){
            _session.ctrl.electrical.rotate(action>0?1:-1,true);_dirty=YES;_dialTime=-1;return;
        }
        [self action:action?action:uiElectric];return;
    }
    if(action==uiSeek){_scrubbing=YES;[self scrub:e];return;}
    if(action){[self action:action];return;}
    if(_session.ended&&!_session.review)return;
    if(_session.review||(e.modifierFlags&NSEventModifierFlagShift)){_dragging=YES;return;}
    [self resumeFlight];
}
-(void)keyDown:(NSEvent*)e{
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic){
        if(e.keyCode==53)[self stopSuite:NO];
        else if(e.modifierFlags&NSEventModifierFlagCommand)[super keyDown:e];
        return;
    }
    if(_tests.recording&&e.keyCode==5&&(e.modifierFlags&NSEventModifierFlagShift))return;
#endif
    auto code=e.keyCode;
    if(e.modifierFlags&NSEventModifierFlagCommand){[super keyDown:e];return;}
    if(_lab.active){[self observerKey:e];return;}
    if(code==16&&!_tour&&!(e.modifierFlags&(NSEventModifierFlagOption|NSEventModifierFlagControl))){
        if(!e.isARepeat)[self quickDetail:nil];
        return;
    }
    if(_quickDetail){
        if(e.isARepeat)return;
        if(code==53||code==36||code==76)[self closeDetail:YES];
        else if(code>=18&&code<=20&&_terrain.usingMetal)[self changeRendering:20+code-18];
        else if(code==5&&(e.modifierFlags&NSEventModifierFlagShift))[self changeRenderer];
        return;
    }
    if(_session.electricalPanel&&(code==27||code==24)){
        if(_session.f.isGrob()){[self action:code==24?uiMore:uiLess];return;}
        _session.ctrl.electrical.rotate(code==24?1:-1,(e.modifierFlags&NSEventModifierFlagShift)!=0);
        _dirty=YES;_dialTime=-1;_overlay.needsDisplay=YES;return;
    }
    const bool plainBrake=(code==2||code==8)&&!_tour&&!_session.review&&!_session.ended&&
        !(e.modifierFlags&(NSEventModifierFlagShift|NSEventModifierFlagOption|NSEventModifierFlagControl));
    if(e.isARepeat&&!(_session.review&&(code==123||code==124))&&code!=41&&code!=39&&!plainBrake)return;
    if(code==35&&(e.modifierFlags&NSEventModifierFlagOption)){
        [self changeRendering:26];
        return;
    }
    if(_tour&&code==53){[self toggleTour];return;}
    if(_tour){
        if(code==49)_holdTour=!_holdTour;
        if(_xcTour){
            if(code==46){_shotTime=.5*xcinspection::seconds;_holdTour=YES;}
            if(code==123||code==124){
                _shot=_tourBase+(_shot-_tourBase+(code==124?1:-1)+_tourLength)%_tourLength;
                _shotTime=_holdTour?.5*xcinspection::seconds:0;
            }
            _dirty=YES;return;
        }
        if(code==3||code==38||code==126||code==125||code==2){
            _shot=code==3?views::fields:code==38?views::study:code==2?views::settlements:code==126?views::legacy:0;
            _shotTime=_holdTour?.5*views::duration(_shot):0;
        }
        if(code==123||code==124){
            _shot=(_shot+(code==124?1:-1)+views::count)%views::count;
            _shotTime=_holdTour?.5*views::duration(_shot):0;
        }
        if(code==5&&(e.modifierFlags&NSEventModifierFlagShift))[self changeRenderer];
        _dirty=YES;return;
    }
    if(code==13&&!(e.modifierFlags&(NSEventModifierFlagShift|NSEventModifierFlagOption|NSEventModifierFlagControl))){
        if(!_session.review)[self action:uiOpenLab];return;
    }
    if(code==14&&!(e.modifierFlags&NSEventModifierFlagShift)){[self action:uiElectric];return;}
    if(_session.f.isGrob()&&!_session.review&&!_session.ended){
        const auto mods=e.modifierFlags&(NSEventModifierFlagShift|NSEventModifierFlagOption|NSEventModifierFlagControl);
        if(!mods&&code==40){[self action:uiMotor];return;}
        if(mods==NSEventModifierFlagShift&&code==11){[self action:uiParking];return;}
        if(!mods&&code==42&&!_scene.rig.navFocus){[self action:uiPitch];return;}
        if(_session.electricalPanel){
            if(code==36||code==76||code==32||code==53){[self action:uiElectric];return;}
            if(code==18){[self action:uiMagneto];return;}
            if(code==19){[self action:uiStarter];return;}
            if(code==20){[self action:uiHeat];return;}
            if(code==21){[self action:uiParking];return;}
        }
    }
    if(_session.electricalPanel&&!_session.f.isGrob()){
        if(code==18){[self action:uiFCU];return;}
        if(code==19){[self action:uiCooling];return;}
        if(code==20){[self action:uiGuard];return;}
        if(code==21){[self action:uiPower];return;}
        if(code==36||code==76){[self action:uiPush];return;}
        if(code==32){[self action:uiElectric];return;}
    }
    // AppKit can interchange the ISO key beside left Shift and the ANSI
    // grave position. Also honour a literal backtick on remapped layouts.
    const bool grave=code==10||code==50||[e.charactersIgnoringModifiers isEqualToString:@"`"];
    if((grave||(_session.review&&code==6))&&!(e.modifierFlags&(NSEventModifierFlagOption|NSEventModifierFlagControl))){
        _session.tapZoom((e.modifierFlags&NSEventModifierFlagShift)!=0);
        [_overlay toast:_session.focusStep?[NSString stringWithFormat:@"Zoom   %.1f×    ·    ` cycles",_session.magnification()]:@"Normal view"];
        _dirty=YES;return;
    }
    if(_scene.rig.navFocus&&_computer.enabled&&code==44){
        if((_session.review||_parked)&&_computer.task.active())return;
        _computer.select((e.modifierFlags&NSEventModifierFlagShift)?-1:1,_session.f.time);
        [self showGoal];
        [_overlay toast:[NSString stringWithFormat:@"Target   ·   %s",_computer.site().name]];
        _dirty=YES;_dialTime=-1;return;
    }
    if(_scene.rig.navFocus && !(e.modifierFlags&NSEventModifierFlagShift)){
        NSString* note=nil;
        if(grave&&(e.modifierFlags&NSEventModifierFlagOption)){
            _computer.enabled=!_computer.enabled;
            note=_computer.enabled?@"N1   ·   P changes page":@"Original map";
        }else if(_computer.enabled){
            if(code==35){
                _computer.next();
                note=(@[@"Automatic pages",@"Cruise page",@"Thermal page"])[int(_computer.page)];
            }else if(code==27||code==24){
                _computer.changeMC(code==24?1:-1);
                note=[NSString stringWithFormat:@"MacCready   %.1f kt",british::knots(_computer.mc)];
            }else if(code==29){
                _computer.overview=false;_computer.zoom=1.;note=@"Automatic map scale";
            }else if(code==42){
                _computer.overview=!_computer.overview;
                note=_computer.overview?@"N1   ·   Whole flight":@"N1   ·   Local map";
            }
        }
        if(note){[_overlay toast:note];_dialTime=-1;_dirty=YES;return;}
    }
    // No keyboard accelerator may replace a live flight, open a tour,
    // enter replay or create a new branch from the tape.
    bool shifted=(e.modifierFlags&NSEventModifierFlagShift)!=0;
    if(shifted&&code==15){if(!e.isARepeat)[self action:uiRidgeGuide];return;}
    if((shifted&&(code==0||code==13||code==9||code==35))||
       code==15||code==14||code==16||code==18||code==19||code==20||code==21||
       code==22||code==23||code==26||code==28||code==25)return;
    if(!(e.modifierFlags&NSEventModifierFlagControl)){
        auto key=_session.flightKeyDown(code,e.modifierFlags&NSEventModifierFlagOption,shifted,e.isARepeat);
        if(key!=Session::KeyResult::Other){
            if(key==Session::KeyResult::Flap)
                [_overlay toast:[NSString stringWithFormat:@"Flap   %+.0f°",ship::flapAngle(_session.ctrl.flap)/ship::rad]];
            _dirty=YES;return;
        }
    }
    if(code==11||code==44)_session.keys[code]=true;
    if(code==11&&!_session.review&&!_session.ended){
        _session.ctrl.brake=_session.airbrakeDemand();_dirty=YES;return;
    }
    Session&s=_session;_dirty=YES;
    const int d=(e.modifierFlags&NSEventModifierFlagShift)?-1:1;
    if(d<0&&(code==27||code==24)){[self action:code==24?uiVarioGain:-uiVarioGain];return;}
    if(code==44)return; // hold slash to look up, independent of trim and replay
    if(code==53&&s.paused&&_cleanPaused&&!s.review){_cleanPaused=NO;return;}
    if(code==43||(code==47&&d<0)){[self navigator];return;}
    if(code==4&&d<0){[self action:uiGuide];return;}
    if(code==40&&d<0){[self action:uiNextCore];return;}
    if(code==46&&d<0){
        if(s.review){[_overlay toast:@"Choose Take over to move the window"];return;}
        if(e.isARepeat)return;
        if(e.modifierFlags&NSEventModifierFlagControl){
            s.ctrl.nozzle=!s.ctrl.nozzle;
            [_overlay toast:s.ctrl.nozzle?@"Pulling panel vent open":@"Pushing panel vent closed"];
        }else if(e.modifierFlags&NSEventModifierFlagOption){
            s.ctrl.scoop=!s.ctrl.scoop;
            if(s.ctrl.scoop)s.ctrl.vent=false;
            [_overlay toast:s.ctrl.scoop?@"DV air scoop opening":@"DV air scoop closing"];
        }else{
            s.ctrl.vent=!s.ctrl.vent;
            if(s.ctrl.vent)s.ctrl.scoop=false;
            [_overlay toast:s.ctrl.vent?@"Sliding window opening":@"Sliding window closing"];
        }
        return;
    }
    if(code==17&&d<0){
        if(!s.showTrace()){s.traceVisibility=1;s.driftTrace=false;}
        else if(!s.driftTrace)s.driftTrace=true;
        else {s.traceVisibility=0;s.driftTrace=false;}
        [_overlay toast:!s.showTrace()?@"Trace off   ·   Shift T to restore":
            s.driftTrace?@"Wind-corrected trace   ·   Shift T to hide":@"Ground trace   ·   Shift T for drift"];
        return;
    }
    if(code==38){
        if(d<0){
            [self action:uiTow];
            return;
        }
    }
    if(code==8&&d<0){[self action:uiCutaway];return;}
    if(code==3&&d<0){[self matchScreen];return;}
    if(s.ended&&!s.review&&(code==53||code==36||code==76||code==35)){_cleanPaused=NO;return;}
    switch(code){
        case 53:if(s.review)[self action:uiReplay];else [self action:uiPlay];break;
        case 36:case 76:case 35:[self action:uiPlay];break;
        case 17:if(s.review)[self action:uiReplay];break;
        case 32:if(s.paused&&!s.review)_cleanPaused=!_cleanPaused;else _clean=!_clean;break;
        case 47:[self action:uiPanel];break;
        case 48:[self action:uiCamera*d];break;
        case 31:if(d<0)[self action:uiGround];else [self setView:ViewMode::Orbit];break;
        case 29:if(_scene.rig.roadside())_scene.rig.reset();else [self action:uiResetView];break;
        case 37:[self action:uiAnalyse*d];break;
        case 45:[self action:uiHead*d];break;
        case 27:case 24:[self action:code==27?-uiField:uiField];break;
        case 7:if(d<0)[self saveTrace:YES];else [self action:uiSave];break;
        case 49:if(s.review)[self action:uiPlay];else s.centre();break;
        case 46:[self action:uiSound];break;
        case 9:[self action:uiVarioSwitch];break;
        case 34:if(d<0){s.losses=!s.losses;if(s.losses)s.stats=false;}else {s.losses=false;[self action:uiStats];}break;
        case 5:
            if(d<0){[self changeRenderer];[_overlay toast:_terrain.usingMetal?@"Metal":@"Software renderer"];}
            else [self action:uiGear];
            break;
        case 8:[self endNavigator];_scene.rig.followShadow=false;_scene.rig.navMix=0;_scene.cockpit=!_scene.cockpit;_dialTime=-1;break;
        case 4:[self help];break;
        default:
            if(s.review){
                switch(code){
                    case 3:[self action:uiHoldStand];break;
                    case 123:case 124:{
                        auto& v=_scene.rig;
                        if(v.roadside()&&v.stand.count&&(e.modifierFlags&NSEventModifierFlagOption)){
                            int index=std::clamp(v.stand.cut+(code==123?-1:1),0,v.stand.count-1);
                            v.stand.held=false;
                            s.seekReplay((index+.5)*s.replayDuration()/v.stand.count);
                        }else s.jogReplay((code==123?-1.:1.)*(d<0?1./120.:1.));
                        break;
                    }
                    case 125:case 126:[self action:code==125?-uiSpeed:uiSpeed];break;
                }
                break;
            }
            switch(code){
                case 38:[self action:uiStick];[_overlay toast:s.spring?@"Gentle stick return":@"Stick holds position"];break;
                case 3:[self action:uiAssist];[_overlay toast:@[@"Coordinated rudder",@"Reduced assistance",@"Manual rudder"][s.assist]];break;
                case 12:s.ctrl.trim=0;[_overlay toast:@"Trim neutral"];break;
            }
    }
}
-(void)keyUp:(NSEvent*)e{
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(_lab.active){if(e.keyCode<128)_lab.held[e.keyCode]=false;_dirty=YES;return;}
    _session.flightKeyUp(e.keyCode);
    if(e.keyCode==11&&!_session.review&&!_session.ended){_session.ctrl.brake=_session.airbrakeDemand();_dirty=YES;}
    if(e.keyCode==44)_dirty=YES;
}
-(void)help {
#ifdef DOWNS_FLIGHT_TEST
    if(_tests.automatic)return;
#endif
    if(_lab.active){_lab.help=true;_dirty=YES;return;}
    [self pauseForBlur];
    auto keys=[SDFlyingKeys new];
    if(_session.f.isGrob())[keys showGrob];
    [SDFlightSheet present:keys title:@"Flying controls" accept:nil
        note:@"English Mac keyboard    ·    ⌘ Command    ·    ⇧ Shift    ·    ⌥ Option    ·    ⌃ Control" parent:self.window];
    [self.window makeFirstResponder:self];_last=CACurrentMediaTime();_dirty=YES;
}
@end

@interface App : NSObject<NSApplicationDelegate,NSWindowDelegate>
@end
@implementation App{
    NSWindow*_window;
    FlightView*_root;
}
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender{return YES;}
-(void)windowDidResignKey:(NSNotification*)n{[_root pauseForBlur];}
-(void)windowDidBecomeKey:(NSNotification*)n{[_window makeFirstResponder:_root];}
-(void)applicationWillResignActive:(NSNotification*)n{[_root pauseForBlur];}
-(void)windowWillClose:(NSNotification*)n{[_root shutdown];}
-(void)applicationWillTerminate:(NSNotification*)n{[_root shutdown];}
-(void)showControls:(id)sender{[_root help];}
-(void)readBook:(NSMenuItem*)sender{
    [_root pauseForBlur];
    NSString *book=sender.tag==1?@"Flight study":@"Pilot guide";
    NSURL *url=[NSBundle.mainBundle URLForResource:book withExtension:@"html"];
    if(url&&[NSWorkspace.sharedWorkspace openURL:url])return;
    NSAlert *alert=[NSAlert new];alert.messageText=@"The guide could not be opened.";
    alert.informativeText=@"You can also find the pilot guide and flight study beside the app.";
    [alert runModal];
}
-(void)readXC:(id)sender{
    NSString *document=[sender tag]==1?@"Airspace":@"Lasham XC";
    NSURL *url=[NSBundle.mainBundle URLForResource:document withExtension:@"txt"];
    if(url)[NSWorkspace.sharedWorkspace openURL:url];
}
-(void)about:(id)sender{
    [_root pauseForBlur];
    NSAlert*a=[NSAlert new];a.messageText=[@"South Downs " stringByAppendingString:downsVersion];
#ifdef SOUTH_DOWNS_PILOT
    a.messageText=downsVersion;
    [a addButtonWithTitle:@"OK"];
    [a addButtonWithTitle:@"Data licences"];
#endif
    a.informativeText=@"Open Sky · South Downs by John Marchant\nhttps://store.kippertie.com/gliding/\n\n"
        @"Atlas extends the original simulator and Lasham XC with mainland Great Britain and the Isle of Wight. Try Flight → Ridges and coasts tour.\n\n"
        @"G-LAKB  ·  JM  ·  18 m\nA simulated LAK-17B FES with experimental SD-18 aerodynamics, an electric sustainer and Robin DR400 aerotows.\n\n"
        @"Map features © OpenStreetMap contributors · openstreetmap.org/copyright · ODbL 1.0\nContains OS data © Crown copyright and database right 2026.\nContains modified Copernicus Sentinel data 2023, 2024, 2025 and 2026.\n\n"
        @"Terrain from the Environment Agency, Welsh Government, NRW, UKCEH and Scottish surveys. See Data licences for survey credits and terms. Rights of way via ROWMaps and councils. Flight patterns informed by BGA Ladder samples.\n\n"
        @"Optional UK AIP layers from NATS. No live activations or NOTAMs. For recreation only. Do not use for navigation or training.";
    if([a runModal]==NSAlertSecondButtonReturn){
        NSURL *url=[NSBundle.mainBundle URLForResource:@"Data-licences" withExtension:@"txt"];
        if(url)[NSWorkspace.sharedWorkspace openURL:url];
    }
}
#ifdef DOWNS_JOLT_LOG
-(void)showJolts:(id)sender{
    [_root pauseForBlur];
    auto path=jolts::directory();
    if(path&&[NSFileManager.defaultManager createDirectoryAtPath:path withIntermediateDirectories:YES attributes:nil error:nil]
       &&[NSWorkspace.sharedWorkspace openURL:[NSURL fileURLWithPath:path isDirectory:YES]])return;
    NSAlert *a=[NSAlert new];
    a.messageText=@"Could not open the frame logs";
    a.informativeText=path?:@"The user Library folder is unavailable.";
    [a runModal];
}
#endif
-(void)applicationDidFinishLaunching:(NSNotification*)note {
    NSMenu* menu=[NSMenu new];NSMenuItem* item=[NSMenuItem new];[menu addItem:item];
    NSMenu* appMenu=[NSMenu new];item.submenu=appMenu;
    [appMenu addItemWithTitle:@"About Open Sky Atlas" action:@selector(about:) keyEquivalent:@""].target=self;
    [appMenu addItemWithTitle:@"Flying controls" action:@selector(showControls:) keyEquivalent:@"?"].target=self;
#ifdef DOWNS_FLIGHT_TEST
    [appMenu addItemWithTitle:@"Run flight tests (reset flight)" action:@selector(runTests:) keyEquivalent:@""].target=self;
    [appMenu addItemWithTitle:@"Run ridge and Ditchling checks (reset flight)" action:@selector(shortTests:) keyEquivalent:@""].target=self;
    [appMenu addItemWithTitle:@"Start or save manual recording" action:@selector(toggleRecording:) keyEquivalent:@"l"].target=self;
    [appMenu addItemWithTitle:@"Show flight test results" action:@selector(showResults:) keyEquivalent:@"e"].target=self;
#endif
#ifdef DOWNS_JOLT_LOG
    [appMenu addItemWithTitle:@"Show frame logs in Finder" action:@selector(showJolts:) keyEquivalent:@"e"].target=self;
#endif
    [appMenu addItem:NSMenuItem.separatorItem];
    [appMenu addItemWithTitle:@"Hide Open Sky Atlas" action:@selector(hide:) keyEquivalent:@"h"];
    [appMenu addItemWithTitle:@"Quit Open Sky Atlas" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenuItem *starts=[NSMenuItem new];[menu addItem:starts];
    NSMenu *flights=[[NSMenu alloc]initWithTitle:@"Flight"];starts.submenu=flights;
    NSMenu *weather=[[NSMenu alloc]initWithTitle:@"Weather"];
    [menu addItemWithTitle:@"Weather" action:nil keyEquivalent:@""].submenu=weather;
    NSMenuItem *graphics=[NSMenuItem new];[menu addItem:graphics];
    NSMenu *render=[[NSMenu alloc]initWithTitle:@"Display"];graphics.submenu=render;
    NSMenuItem *wi=[NSMenuItem new];[menu addItem:wi];NSMenu*wm=[[NSMenu alloc]initWithTitle:@"Window"];wi.submenu=wm;
    [wm addItemWithTitle:@"Minimise" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [wm addItemWithTitle:@"Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"].keyEquivalentModifierMask=NSEventModifierFlagCommand|NSEventModifierFlagControl;
    [wm addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    NSApp.mainMenu=menu;
    NSRect area=NSScreen.mainScreen.visibleFrame;
#ifdef DOWNS_FLIGHT_TEST
    if([[NSBundle.mainBundle objectForInfoDictionaryKey:@"SDTestMonitor"] boolValue]){
        // Present the full-size Metal layer in a small non-activating panel.
        // Comparing two monitor runs holds the compositor path constant.
        NSRect small=NSMakeRect(NSMinX(area)+6,NSMinY(area)+6,140,80);
        NSPanel* panel=[[NSPanel alloc]initWithContentRect:small
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskNonactivatingPanel
            backing:NSBackingStoreBuffered defer:NO];
        panel.hidesOnDeactivate=NO;panel.level=NSFloatingWindowLevel;
        panel.becomesKeyOnlyIfNeeded=YES;
        panel.releasedWhenClosed=NO;panel.delegate=self;
        _window=panel;
        _window.title=@"South Downs flight tests";
        // Same aspect and pixel dimensions as the 1920 x 1098 MacBook run.
        panel.contentView.bounds=NSMakeRect(0,0,1200,686.25);
        _root=[[FlightView alloc]initWithFrame:panel.contentView.bounds];
        [panel.contentView addSubview:_root];
        [panel orderFrontRegardless];
        [_root begin];
        return;
    }
#endif
    // Start at 16:9 for the native 1080p pilot. Resizing remains free.
    double units=std::floor(std::min({area.size.width*.94/16.,(area.size.height-40)/9.,1480./16.}));
    NSRect r=NSMakeRect(0,0,16*units,9*units);
    _window=[[NSWindow alloc]initWithContentRect:r styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
    _window.title=[NSString stringWithFormat:@"South Downs %@     /     Ridge flight",downsVersion];_window.releasedWhenClosed=NO;
    _window.delegate=self;_window.acceptsMouseMovedEvents=YES;_window.contentMinSize=NSMakeSize(820,500);
    _window.collectionBehavior=NSWindowCollectionBehaviorFullScreenPrimary;
    _root=[[FlightView alloc]initWithFrame:r];_window.contentView=_root;
    auto group=[](NSMenu* parent,NSString* name){
        auto sub=[[NSMenu alloc]initWithTitle:name];
        [parent addItemWithTitle:name action:nil keyEquivalent:@""].submenu=sub;
        return sub;
    };
    auto setting=[&](NSMenu* parent,int tag,NSString* key){
        auto item=[parent addItemWithTitle:[_root renderLabel:tag] action:@selector(renderAction:) keyEquivalent:key];
        item.target=_root;item.tag=tag;
        if(tag==26)item.keyEquivalentModifierMask=NSEventModifierFlagOption;
    };
    [render addItemWithTitle:@"Display settings…" action:@selector(quickDetail:) keyEquivalent:@","].target=_root;
    [render addItem:NSMenuItem.separatorItem];
    setting(render,27,@"\\");setting(render,17,@"");
    [render addItem:NSMenuItem.separatorItem];
    auto presets=group(render,@"Detail presets");
    for(int j:{20,21,22,23})setting(presets,j,@"");
    auto models=group(render,@"Scenery & aircraft");
    for(int j:{14,15,16,18,19,26})setting(models,j,j==26?@"p":@"");
    auto scale=group(render,@"Range & resolution");
    setting(scale,0,@"d");setting(scale,1,@"[");setting(scale,2,@"]");setting(scale,3,@"u");
    [render addItem:NSMenuItem.separatorItem];
#ifdef DOWNS_FLIGHT_TEST
    setting(render,9,@"");
#else
    setting(render,9,@"l");
#endif
    auto colour=group(render,@"Camera presets & effects");
    setting(colour,24,@"");setting(colour,25,@"");
    [colour addItem:NSMenuItem.separatorItem];
    setting(colour,5,@"b");setting(colour,6,@"j");setting(colour,4,@"k");setting(colour,7,@"");
    auto exposure=group(render,@"Exposure");
    for(int i=0;i<4;i++)setting(exposure,10+i,@[@"",@"-",@"=",@"0"][i]);
    [render addItem:NSMenuItem.separatorItem];
    setting(render,8,@"");
    auto command=[&](NSMenu* m,NSString* title,int n){
        auto node=[m addItemWithTitle:title action:@selector(deckAction:) keyEquivalent:@""];
        node.target=_root;node.tag=n;
    };
    command(weather,@"Weather visualiser…    W",uiOpenLab);
    command(weather,@"Cloud base…",uiCloudBase);
    command(flights,@"Aircraft…",uiHangar);
    command(flights,@"Flight choices…",uiChoices);
    auto touring=group(flights,@"Grob G 109 B   ·   G-CHIG");
    command(touring,@"Lasham   ·   Ready for take-off…",uiGrobStart);
    command(touring,@"Lasham   ·   Cold start…",uiGrobParked);
    command(touring,@"Powered cruise…",uiGrobCruise);
    command(touring,@"Glide with engine off…",uiGrobSail);
    [touring addItem:NSMenuItem.separatorItem];
    command(touring,@"Start or stop and feather    K",uiMotor);
    command(touring,@"Climb or cruise pitch    \\",uiPitch);
    command(touring,@"Parking brake    ⇧B",uiParking);
    command(flights,@"LAK-17B FES    ·    G-LAKB…",uiSailplane);
    command(flights,@"Engine controls    E",uiElectric);
    [flights addItem:NSMenuItem.separatorItem];
    NSMenu *startsMenu=[[NSMenu alloc]initWithTitle:@"Cloud flights"];
    [flights addItemWithTitle:@"Cloud flights" action:nil keyEquivalent:@""].submenu=startsMenu;
    for(int i=0;i<cloudflights::count;++i){
        if(i==6)[startsMenu addItem:NSMenuItem.separatorItem];
        NSString *name=[NSString stringWithUTF8String:cloudflights::starts[i].label];
        NSMenuItem *item=[startsMenu addItemWithTitle:name action:@selector(cloudStart:) keyEquivalent:@""];
        item.target=_root;item.tag=i;
    }
    command(flights,@"Lasham · Local aerotow",uiLashamLocal);
    command(flights,@"Lasham · Southbound",uiLashamDowns);
    command(flights,@"Flight setup…",uiSetup);
#ifdef SOUTH_DOWNS_PILOT
    command(flights,@"Task planner…",uiPlanner);
    [flights addItemWithTitle:@"Airspace map…" action:@selector(airspaceMap:) keyEquivalent:@""].target=_root;
    [flights addItemWithTitle:@"UK airspace data…" action:@selector(airspaceSource:) keyEquivalent:@""].target=_root;
    NSMenuItem *ridges=[flights addItemWithTitle:@"Ridges and coasts tour" action:@selector(lowLevelTour:) keyEquivalent:@""];
    ridges.target=_root;ridges.tag=2;
    NSMenuItem *britain=[flights addItemWithTitle:@"Britain scenery tour" action:@selector(lowLevelTour:) keyEquivalent:@""];
    britain.target=_root;britain.tag=1;
    [flights addItemWithTitle:@"Low-level scenery tour" action:@selector(lowLevelTour:) keyEquivalent:@""].target=_root;
#endif
    [flights addItem:NSMenuItem.separatorItem];
    command(flights,@"Pause flight",uiPlay);
    command(flights,@"Replay or return",uiReplay);
    command(flights,@"Tow release    ⇧J",uiTow);
    [flights addItem:NSMenuItem.separatorItem];
    command(flights,@"Flying controls…    H",uiHelp);
    NSMenuItem *help=[NSApp.mainMenu addItemWithTitle:@"Help" action:nil keyEquivalent:@""];
    NSMenu *books=[[NSMenu alloc]initWithTitle:@"Help"];help.submenu=books;
    NSApp.helpMenu=books;
    [books addItemWithTitle:@"Atlas flying notes" action:@selector(readXC:) keyEquivalent:@""].target=self;
    NSMenuItem *chartGuide=[books addItemWithTitle:@"UK airspace notes" action:@selector(readXC:) keyEquivalent:@""];
    chartGuide.target=self;chartGuide.tag=1;
    [books addItemWithTitle:@"South Downs Pilot Guide" action:@selector(readBook:) keyEquivalent:@""].target=self;
    [books addItemWithTitle:@"Flying controls…" action:@selector(showControls:) keyEquivalent:@""].target=self;
    [books addItem:NSMenuItem.separatorItem];
    NSMenuItem *study=[books addItemWithTitle:@"How the flights compare" action:@selector(readBook:) keyEquivalent:@""];
    study.target=self;study.tag=1;
    [_window center];[_window makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
    [_root begin];
}
@end
int main(int argc,char**argv){
 @autoreleasepool {
    NSApplication*application=[NSApplication sharedApplication];
#ifdef DOWNS_FLIGHT_TEST
    if([[NSBundle.mainBundle objectForInfoDictionaryKey:@"SDTestMonitor"] boolValue])
        [application setActivationPolicy:NSApplicationActivationPolicyAccessory];
    else
#endif
        [application setActivationPolicy:NSApplicationActivationPolicyRegular];
    App* delegate=[App new];application.delegate=delegate;[application run];(void)delegate;
 }
 return 0;
}
