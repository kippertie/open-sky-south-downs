// Offscreen native control regression. Build with the release Objective-C++
// flags and link the objects from the common Makefile target. The executable
// runs directly, or a test bundle can supply Tourer.jpg and Sailplane.jpg.
// Pass an existing output directory to save PNG captures.
#define main flightApplicationMain
#include "../src/Main.mm"
#undef main
#import <objc/runtime.h>
#include <cstdio>
#include <cstdlib>

@interface FlightView (GrobUITest)
-(void)installTestFlight;
-(Session&)testSession;
-(Overlay*)testOverlay;
-(void)updateTestOverlay;
-(void)advanceTestFlight:(int)steps;
@end

@implementation FlightView (GrobUITest)
-(void)installTestFlight{
    auto& land=_scene.land;
    land.nx=land.ny=2;
    land.cell=24000.;
    land.z.assign(4,100.f);
    land.field=[](double,double){return FieldSurface::Runway;};
    auto range=std::make_shared<RangeGrid>();
    range->tiles.resize(RangeGrid::tilesX*RangeGrid::tilesY);
    for(auto& tile:range->tiles)tile.fill(1000);
    range->limb.assign(RangeGrid::limbW*RangeGrid::limbH,1000);
    land.region=range;
    _overlay=[[Overlay alloc]initWithFrame:self.bounds];
    _overlay.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    [self addSubview:_overlay];
    Flight release;
    release.x=9500.;release.y=5400.;release.z=1410.;release.hdg=.71;
    release.setAxes();
    Weather air;
    air.speed=air.turbulence=air.thermal=0.;
    air.from=.51;air.ordinal=172;air.epoch=2200.;
    _session.setup={true,air,release,"Fixture release",0};
    _session.aircraft.payload={85.,45.};
    _session.reset(&land);
    _session.muted=true;
}
-(Session&)testSession{return _session;}
-(Overlay*)testOverlay{return _overlay;}
-(void)updateTestOverlay{[_overlay update:&_session scene:&_scene metal:NO];}
-(void)advanceTestFlight:(int)steps{
    for(int i=0;i<steps;++i)_session.advance(ReplayTape::step,_scene.land);
}
@end

// Leave the real FlightView event handlers in place. These three overrides
// replace only the global input capture, audio and live-renderer boundaries.
@interface GrobTestView : FlightView
@property(nonatomic) BOOL requestedCapture;
@end
@implementation GrobTestView
-(void)capture:(BOOL)on{self.requestedCapture=on;}
-(void)resumeFlight{[self testSession].setPaused(false);[self capture:![self testSession].review];}
-(void)pauseForBlur{[self testSession].setPaused(true);[self capture:NO];}
@end

@interface GrobTestPanel : NSPanel
@end
@implementation GrobTestPanel
-(BOOL)isKeyWindow{return YES;}
-(BOOL)makeFirstResponder:(NSResponder*)responder{return YES;}
-(void)makeKeyAndOrderFront:(id)sender{}
@end

namespace {
unsigned checks=0,failed=0;
void check(bool passed,const char* label){
    std::printf("%s %s\n",passed?"PASS":"FAIL",label);
    ++checks;
    if(!passed)++failed;
}
bool near(double a,double b,double limit=.00001){return std::abs(a-b)<limit;}

struct SheetFixture {
    NSView* page=nil;
    SDFlightSheet* sheet=nil;
    void (^modify)(NSView*,SDFlightSheet*)=nil;
    BOOL accept=NO;
    int calls=0;
};
SheetFixture* presenting=nullptr;

BOOL offscreenPresent(id,SEL,NSView* page,NSString* title,NSString* accept,NSString* note,NSWindow*){
    if(!presenting)std::abort();
    presenting->page=page;
    presenting->sheet=[SDFlightSheet sheetWithPage:page title:title accept:accept note:note];
    ++presenting->calls;
    if(presenting->modify)presenting->modify(page,presenting->sheet);
    return presenting->accept;
}
struct OffscreenSheets {
    Method method=class_getClassMethod(SDFlightSheet.class,@selector(present:title:accept:note:parent:));
    IMP previous;
    explicit OffscreenSheets(SheetFixture& fixture){
        presenting=&fixture;
        previous=method_setImplementation(method,(IMP)offscreenPresent);
    }
    ~OffscreenSheets(){method_setImplementation(method,previous);presenting=nullptr;}
};

id control(NSView* parent,Class type,NSString* label=nil,bool visible=true){
    for(NSView* view in parent.subviews){
        if(visible&&view.hidden)continue;
        if([view isKindOfClass:type]&&(!label||[view.accessibilityLabel isEqualToString:label]))return view;
        if(id found=control(view,type,label,visible))return found;
    }
    return nil;
}
bool hasText(NSView* parent,NSString* text){
    for(NSView* view in parent.subviews){
        if(view.hidden)continue;
        if([view isKindOfClass:NSTextField.class]&&[((NSTextField*)view).stringValue containsString:text])return true;
        if(hasText(view,text))return true;
    }
    return false;
}
NSButton* button(NSView* parent,NSString* title){
    for(NSView* view in parent.subviews){
        if([view isKindOfClass:NSButton.class]&&[((NSButton*)view).title isEqualToString:title])
            return (NSButton*)view;
        if(NSButton* found=button(view,title))return found;
    }
    return nil;
}
void changed(NSControl* field){[field sendAction:field.action to:field.target];}
void select(NSSegmentedControl* field,NSInteger index){field.selectedSegment=index;changed(field);}
void select(NSPopUpButton* field,NSInteger index){[field selectItemAtIndex:index];changed(field);}
void slider(NSSlider* field,double value){field.doubleValue=value;changed(field);}

void capture(NSView* view,NSString* output,NSString* name){
    if(!output||!view)return;
    [view layoutSubtreeIfNeeded];
    auto bitmap=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:bitmap];
    auto data=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    check([data writeToFile:[output stringByAppendingPathComponent:name] atomically:YES],"offscreen PNG written");
}
void key(FlightView* view,unsigned short code,NSString* chars,
         NSEventModifierFlags mods=0,bool repeat=false,bool up=false){
    auto event=[NSEvent keyEventWithType:up?NSEventTypeKeyUp:NSEventTypeKeyDown
        location:NSZeroPoint modifierFlags:mods timestamp:0 windowNumber:view.window.windowNumber
        context:nil characters:chars charactersIgnoringModifiers:chars isARepeat:repeat keyCode:code];
    if(up)[view keyUp:event];else [view keyDown:event];
}
void mouse(FlightView* view,NSEventType type,NSPoint p){
    auto event=[NSEvent mouseEventWithType:type location:[view convertPoint:p toView:nil]
        modifierFlags:0 timestamp:0 windowNumber:view.window.windowNumber context:nil eventNumber:1 clickCount:1 pressure:0.];
    if(type==NSEventTypeLeftMouseDown)[view mouseDown:event];
    else if(type==NSEventTypeLeftMouseDragged)[view mouseDragged:event];
    else [view mouseUp:event];
}
void click(FlightView* view,NSPoint p){
    mouse(view,NSEventTypeLeftMouseDown,p);mouse(view,NSEventTypeLeftMouseUp,p);
}
void drawOverlay(FlightView* view){
    [view updateTestOverlay];
    auto layer=[view testOverlay];
    auto bitmap=[layer bitmapImageRepForCachingDisplayInRect:layer.bounds];
    [layer cacheDisplayInRect:layer.bounds toBitmapImageRep:bitmap];
}
NSPoint pauseAircraftButton(Overlay* overlay){
    // Look on the flight-page row below the weather card, away from tabs
    // whose hit test changes the selected pause page.
    const auto bounds=overlay.bounds;
    const double scale=std::min({NSHeight(bounds)/610.,NSWidth(bounds)/990.,1.21});
    const NSPoint p{303.*scale,NSMidY(bounds)-15.*scale};
    return [overlay action:p]==uiHangar?p:NSZeroPoint;
}

void checkAircraft(GrobTestView* view,SheetFixture& modal,NSString* output){
    auto& s=[view testSession];
    double releaseHeight=s.f.z,releaseX=s.f.x;
    modal.modify=^(NSView* page,SDFlightSheet* frame){
        auto desk=(SDAircraftDesk*)page;
        auto types=(NSSegmentedControl*)control(page,NSSegmentedControl.class,@"Aircraft");
        auto crew=(NSSegmentedControl*)control(page,NSSegmentedControl.class,@"Occupants",false);
        auto fuel=(NSSlider*)control(page,NSSlider.class,@"Usable fuel in litres",false);
        check(types&&crew&&fuel&&desk.choice==uiSailplane,"Aircraft page opens on the active LAK");
        if(!types||!crew||!fuel)return;
        check(crew.hidden&&fuel.hidden&&hasText(page,@"LAK-17B FES"),"LAK choice hides Grob loading controls");
        select(types,1);
        auto menu=(NSPopUpButton*)control(page,NSPopUpButton.class,@"Departure");
        auto air=(NSSegmentedControl*)control(page,NSSegmentedControl.class,@"Runway weather");
        auto use=button(frame.contentView,@"Use aircraft");
        check(menu.numberOfItems==4&&air&&use.enabled&&desk.choice==uiGrobStart,
              "Grob page offers four departure choices and enables warm runway start");
        check(hasText(page,@"Runway")&&hasText(page,@"Lasham")&&hasText(page,@"45 L"),
              "Grob runway page shows airfield and current fuel");
        auto portrait=(NSImageView*)control(page,NSImageView.class);
        if([NSBundle.mainBundle pathForResource:@"Tourer" ofType:@"jpg"])
            check(portrait.image.valid,"G-CHIG aircraft portrait loads from the application bundle");
        select(air,1);
        check(desk.useCurrentWeather&&hasText(page,@"crosswind"),"Current weather updates the runway briefing");
        select(crew,1);slider(fuel,95.);
        check(!desk.payload.valid()&&!use.enabled&&hasText(page,@"Over the weight limit"),"Two-up excess fuel disables Use aircraft");
        slider(fuel,0.);
        check(!use.enabled&&hasText(page,@"Add usable fuel"),"Dry running-start choice cannot be accepted");
        select(menu,1);
        check(desk.choice==uiGrobParked&&use.enabled,"Dry cold start is allowed in the chooser");
        select(menu,3);
        check(desk.choice==uiGrobSail&&use.enabled&&air.hidden&&hasText(page,@"Fixture release"),
              "Dry feathered start uses current release and hides runway weather");
        slider(fuel,55.);select(menu,2);
        check(desk.choice==uiGrobCruise&&desk.payload.two()&&near(desk.payload.litres,55.)&&use.enabled,
              "Powered cruise accepts two occupants and rounded fuel");
        select(menu,0);select(air,0);
        capture(frame.contentView,output,@"aircraft.png");
        select(menu,2);
    };
    modal.accept=NO;
    drawOverlay(view);
    auto overlay=[view testOverlay];
    NSPoint chooser=pauseAircraftButton(overlay);
    check(chooser.x>0.,"LAK flight setup has an Aircraft hit target");
    if(chooser.x>0.)click(view,chooser);else [view action:uiHangar];
    check(modal.calls==1&&!s.f.isGrob()&&near(s.f.z,releaseHeight)&&near(s.aircraft.payload.litres,45.),
          "Cancelling an edited aircraft page preserves current flight and load");
    modal.accept=YES;
    modal.modify=^(NSView* page,SDFlightSheet*){
        select((NSSegmentedControl*)control(page,NSSegmentedControl.class,@"Aircraft"),1);
        select((NSPopUpButton*)control(page,NSPopUpButton.class,@"Departure"),2);
        select((NSSegmentedControl*)control(page,NSSegmentedControl.class,@"Occupants"),1);
        slider((NSSlider*)control(page,NSSlider.class,@"Usable fuel in litres"),55.);
    };
    [view action:uiHangar];
    check(modal.calls==2&&s.paused&&s.f.isGrob()&&s.f.tourer.engine.firing&&s.f.tourer.load.two()&&
          near(s.f.tourer.load.litres,55.)&&near(s.f.x,releaseX)&&near(s.f.z,releaseHeight),
          "Accepting powered cruise changes aircraft and load while keeping the release");

    const double strongWind=8.,windFrom=185.*grob::rad;
    s.air.speed=strongWind;s.air.from=windFrom;
    modal.modify=^(NSView* page,SDFlightSheet*){
        select((NSSegmentedControl*)control(page,NSSegmentedControl.class,@"Runway weather"),1);
        check(hasText(page,@"Crosswind exceeds"),"Strong current crosswind displays the runway advisory");
    };
    [view action:uiGrobStart];
    check(s.paused&&s.f.tourer.origin==grob::Start::Runway&&s.f.tourer.engine.firing&&s.f.tourer.gear.ground&&
          near(s.air.speed,strongWind)&&near(s.air.from,windFrom),
          "Warm runway accepts the selected current weather");
    key(view,42,@"\\");
    check(s.ctrl.piston.pitch==grob::Pitch::Cruise,"Backslash requests cruise pitch at an eligible idle RPM");

    modal.modify=^(NSView* page,SDFlightSheet* frame){
        auto desk=(SDAircraftDesk*)page;
        check(desk.choice==uiGrobParked,"Cold-start menu entry preselects parked Grob");
        check(button(frame.contentView,@"Use aircraft").enabled,"Parked aircraft can be accepted");
    };
    [view action:uiGrobParked];
    check(s.paused&&s.f.tourer.origin==grob::Start::Parked&&s.f.tourer.gear.ground&&
          !s.f.tourer.engine.firing&&s.ctrl.piston.parking&&s.setup.name.find("Cold start")!=std::string::npos,
          "Cold-start selection creates a paused parked Grob at Lasham");
    check(near(s.air.speed,airframeDesk::familiar().speed)&&near(s.air.from,airframeDesk::familiar().from),
          "Cold-start preset uses Light westerly instead of the previous runway conditions");
    drawOverlay(view);
    capture(view,output,@"pause.png");
    chooser=pauseAircraftButton(overlay);
    check(chooser.x>0.,"Grob pause card offers the Aircraft chooser");
    if(chooser.x>0.){
        const int before=modal.calls;
        modal.accept=NO;
        modal.modify=^(NSView* page,SDFlightSheet*){
            check(((SDAircraftDesk*)page).choice==uiGrobParked,"Aircraft chooser remembers the active parked Grob");
        };
        click(view,chooser);
        check(modal.calls==before+1&&s.f.isGrob()&&s.ctrl.piston.parking,
              "Clicking Aircraft and cancelling preserves the parked Grob");
    }
}
void checkHelp(GrobTestView* view,SheetFixture& modal,NSString* output){
    modal.accept=NO;
    modal.modify=^(NSView* page,SDFlightSheet* frame){
        auto tabs=(NSSegmentedControl*)control(page,NSSegmentedControl.class);
        check([page isKindOfClass:SDFlyingKeys.class]&&tabs.selectedSegment==3&&
              [[tabs labelForSegment:3] isEqualToString:@"G-CHIG"],"H opens Flying controls on the G-CHIG section");
        check(hasText(page,@"Shift B")&&hasText(page,@"Backslash")&&hasText(page,@"Carburettor heat")&&
              hasText(page,@"Click or drag the throttle"),"G-CHIG help includes brakes, propeller, engine keys and mouse controls");
        check([button(frame.contentView,@"Done").keyEquivalent isEqualToString:@"\r"],"Flying controls can be dismissed with Return");
        capture(frame.contentView,output,@"help.png");
        select(tabs,1);
        check(hasText(page,@"LAK wheel up or down")&&hasText(page,@"Hold B"),"Landing guide retains LAK and Grob control information");
    };
    const int before=modal.calls;
    key(view,4,@"h");
    check(modal.calls==before+1&&[view testSession].paused,"Help pauses the current flight and presents a single sheet");
    modal.modify=nil;
}

NSPoint findHit(Overlay* overlay,int action){
    // First find an interior scan line, then click midway across the region.
    const auto bounds=overlay.bounds;
    for(int y=4;y<NSHeight(bounds);y+=5){
        for(int x=4;x<NSWidth(bounds);x+=5){
            if([overlay action:NSMakePoint(x,y)]!=action)continue;
            int end=x;
            while(end<NSWidth(bounds)&&[overlay action:NSMakePoint(end,y)]==action)++end;
            return NSMakePoint((x+end-1)*.5,y);
        }
    }
    return NSZeroPoint;
}
void scroll(FlightView* view,int ticks,bool fine=false){
    // Use AppKit's event conversion so Shift axis remapping is under test.
    // This event is dispatched only to the test view.
    auto event=CGEventCreateScrollWheelEvent(nullptr,kCGScrollEventUnitLine,1,ticks);
    if(fine)CGEventSetFlags(event,kCGEventFlagMaskShift);
    [view scrollWheel:[NSEvent eventWithCGEvent:event]];
    CFRelease(event);
}
void checkInputs(GrobTestView* view,NSString* output){
    auto& s=[view testSession];
    auto& d=s.ctrl.piston;
    auto overlay=[view testOverlay];
    key(view,36,@"\r");
    check(!s.paused&&view.requestedCapture,"Return starts the paused Grob flight");
    key(view,11,@"B",NSEventModifierFlagShift);
    check(!d.parking,"Shift B releases the parking brake");
    key(view,11,@"B",NSEventModifierFlagShift,true);
    check(!d.parking,"Repeating Shift B leaves the released parking brake unchanged");
    key(view,11,@"B",NSEventModifierFlagShift,false,true);
    key(view,8,@"c");
    key(view,11,@"b");
    check(s.brakeSteps==1&&near(s.ctrl.brake,1.),"Holding B overrides the selected 10% airbrake step");
    key(view,11,@"b",0,false,true);
    check(near(s.ctrl.brake,.1),"Releasing B restores the selected airbrake step");
    key(view,5,@"g");key(view,124,@"→",NSEventModifierFlagOption);
    [view advanceTestFlight:30];
    check(d.portBrake>.2&&d.starboardBrake>d.portBrake&&s.ctrl.rudder>0.,
          "G and Option-Right apply differential toe brakes without toggling fixed gear");
    key(view,5,@"g",0,false,true);key(view,124,@"→",NSEventModifierFlagOption,false,true);
    [view advanceTestFlight:32];
    check(d.portBrake<.02&&d.starboardBrake<.02,"Releasing G lifts both toe brakes");
    key(view,40,@"k");
    check(d.ignition&&d.crank!=s.f.tourer.engine.cranked&&d.pitch==grob::Pitch::Fine,"K queues a start and selects climb pitch");
    key(view,40,@"k",0,true);
    check(d.ignition&&d.crank!=s.f.tourer.engine.cranked,"K autorepeat does not cancel a queued start");
    key(view,40,@"k");
    check(!d.ignition&&d.crank==s.f.tourer.engine.cranked&&d.pitch==grob::Pitch::Feather,"Second K cancels the pending start and feathers");
    key(view,30,@"]");[view advanceTestFlight:24];key(view,30,@"]",0,false,true);
    check(d.throttle>.09&&d.throttle<.13,"Holding right bracket progressively opens the throttle");
    key(view,33,@"[");[view advanceTestFlight:24];key(view,33,@"[",0,false,true);
    check(near(d.throttle,0.),"Holding left bracket progressively closes the throttle");

    key(view,14,@"e");
    check(s.electricalPanel&&!view.requestedCapture,"E opens the Grob engine panel and releases cursor capture");
    drawOverlay(view);
    capture(view,output,@"engine.png");
    NSPoint full=findHit(overlay,uiFull),idle=findHit(overlay,uiIdle),track=findHit(overlay,uiGrobSlider);
    check(full.x>0.&&idle.x>0.&&track.x>0.,"Engine panel has working hit regions for throttle buttons and slider");
    if(full.x>0.&&idle.x>0.&&track.x>0.){
        click(view,full);check(near(d.throttle,1.),"Mouse sets Full throttle");
        click(view,idle);check(near(d.throttle,0.),"Mouse sets Idle throttle");
        click(view,track);check(d.throttle>.36&&d.throttle<.63,"Mouse click sets throttle percentage along the slider");
        mouse(view,NSEventTypeLeftMouseDown,track);
        mouse(view,NSEventTypeLeftMouseDragged,NSMakePoint(NSWidth(overlay.bounds)-2,track.y));
        mouse(view,NSEventTypeLeftMouseUp,NSMakePoint(NSWidth(overlay.bounds)-2,track.y));
        check(near(d.throttle,1.),"Dragging right clamps the throttle at full");
        mouse(view,NSEventTypeLeftMouseDragged,NSMakePoint(0,track.y));
        check(near(d.throttle,1.),"Mouse-up ends engine slider tracking");
    }
    d.throttle=.5;
    scroll(view,2);
    check(near(d.throttle,.55),"Normal scroll moves the engine throttle 2.5% per detent");
    scroll(view,-2,true);
    check(near(d.throttle,.54),"Shift scroll moves the engine throttle 0.5% per detent");
    key(view,20,@"3");
    check(d.heat,"Engine panel key 3 toggles carburettor heat");
    key(view,18,@"1");
    check(d.ignition,"Engine panel key 1 selects ignition");
    key(view,19,@"2");
    check(d.crank!=s.f.tourer.engine.cranked,"Engine panel key 2 queues the starter");
    key(view,21,@"4");
    check(d.parking,"Engine panel key 4 applies the parking brake when stopped");
    key(view,53,@"\033");
    check(!s.electricalPanel&&!s.paused&&view.requestedCapture,"Escape closes the engine panel without pausing live flight");
    [view setFrameSize:NSMakeSize(880,520)];
    key(view,14,@"e");drawOverlay(view);
    auto done=findHit(overlay,uiElectric);
    check(done.x>0.&&findHit(overlay,uiGrobSlider).x>0.,"Engine buttons and throttle remain reachable at 880 × 520");
    if(done.x>0.)click(view,done);
    check(!s.electricalPanel&&!s.paused,"Clicking Done returns directly to flight");
}
void checkSailplane(FlightView* view,SheetFixture& modal){
    auto& s=[view testSession];
    const double time=s.f.time;
    const auto recorded=s.trailCount();
    modal.accept=NO;
    modal.modify=^(NSView* page,SDFlightSheet* frame){
        auto type=(NSSegmentedControl*)control(page,NSSegmentedControl.class,@"Aircraft");
        select(type,0);
        check(hasText(page,@"replaces your current track")&&button(frame.contentView,@"Replace flight").enabled,
              "Aircraft chooser warns before replacing a recorded flight");
    };
    [view action:uiHangar];
    check(s.f.isGrob()&&!s.paused&&s.trailCount()==recorded&&near(s.f.time,time),
          "Cancelling Aircraft during flight resumes the same live track");

    modal.accept=YES;
    modal.modify=^(NSView* page,SDFlightSheet*){
        auto controlType=(NSSegmentedControl*)control(page,NSSegmentedControl.class,@"Aircraft");
        select(controlType,0);
        check(((SDAircraftDesk*)page).choice==uiSailplane,"Switching to LAK restores the glider's airborne options");
    };
    [view action:uiHangar];
    check(!s.f.isGrob()&&s.paused&&!s.electricalPanel,"Accepting LAK returns to a paused sailplane session");
    key(view,36,@"\r");
    auto flap=s.ctrl.flap;
    key(view,6,@"z");
    check(s.ctrl.flap==flap+1,"LAK Z still operates the flaps");
    key(view,14,@"e");
    check(s.electricalPanel,"LAK E still opens its electric sustainer controls");
    key(view,18,@"1");
    check(s.ctrl.electrical.display,"LAK electric panel key 1 still switches its display");
    modal.accept=NO;
    modal.modify=^(NSView* page,SDFlightSheet*){
        auto tabs=(NSSegmentedControl*)control(page,NSSegmentedControl.class);
        check(tabs.selectedSegment==0&&[[tabs labelForSegment:0] isEqualToString:@"Flying"],
              "LAK help still opens on the Flying section");
    };
    key(view,4,@"h");
}
}

int main(int argc,char** argv){
    @autoreleasepool{
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        NSString* output=argc>1?@(argv[1]):nil;
        auto view=[[GrobTestView alloc]initWithFrame:NSMakeRect(0,0,1280,720)];
        auto panel=[[GrobTestPanel alloc]initWithContentRect:view.bounds
            styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel
            backing:NSBackingStoreBuffered defer:YES];
        panel.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        panel.contentView=view;
        [view installTestFlight];
        SheetFixture modal;
        OffscreenSheets sheets(modal);
        checkAircraft(view,modal,output);
        checkHelp(view,modal,output);
        checkInputs(view,output);
        checkSailplane(view,modal);
        check(!panel.visible&&!NSApp.active,"Host panel stayed invisible and the app stayed inactive");
        std::printf("%u native checks, %u failed\n",checks,failed);
        return failed?1:0;
    }
}
