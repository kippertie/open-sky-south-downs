// Exercise the actual FlightView controller and its serial worker, with
// an offscreen native panel and no display link, audio engine or GPU.
#define main simulator_main
#include "../src/Main.mm"
#undef main
#include <cassert>
@implementation FlightView (WeatherFlow)
-(void)awaitPreview {
    double start=CACurrentMediaTime();
    while(![self prepareObserver:0]){
        assert(CACurrentMediaTime()-start<60.);
        [NSThread sleepForTimeInterval:.018];
    }
    _lab.inspect(_scene.land);
    printf("3D ready %.3f s, %d columns, %zu plumes\n",CACurrentMediaTime()-start,_lab.available,_lab.columns.size());
    fflush(stdout);
}
-(void)verifyZoomKeys {
    auto press=[&](unsigned short key,NSString* glyph,NSEventModifierFlags flags=0,BOOL repeat=NO){
        [self keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:flags
            timestamp:0 windowNumber:0 context:nil characters:glyph charactersIgnoringModifiers:glyph isARepeat:repeat keyCode:key]];
    };
    auto& s=_session;
    int flap=s.ctrl.flap;
    press(10,@"`");assert(s.focusStep==1&&s.ctrl.flap==flap);
    press(10,@"`",0,YES);assert(s.focusStep==1);
    press(50,@"~",NSEventModifierFlagShift);assert(s.focusStep==0);
    _scene.rig.navFocus=true;
    bool old=_computer.enabled;
    press(50,@"`");assert(_computer.enabled==old&&s.focusStep==1);
    press(10,@"`",NSEventModifierFlagOption);assert(_computer.enabled!=old&&s.focusStep==1);
    press(10,@"`",NSEventModifierFlagOption);_scene.rig.navFocus=false;
    press(6,@"z");assert(s.ctrl.flap==flap+1&&s.focusStep==1);
    press(0,@"a");assert(s.ctrl.flap==flap);
    s.review=true;press(50,@"`");assert(s.focusStep==2);
    s.review=false;s.resetZoom();
    puts("ISO and ANSI zoom keys, reverse, auto-repeat, navigation and replay passed.");
}
-(void)verifyPanelEditing{
    using namespace weatherlab;
    const auto job=_forecast;
    const double x=_lab.x,y=_lab.y,h=_lab.heading,t=_lab.utc;
    auto draw=[&]{
        [self layoutWeather];
        auto rect=_overlay.bounds;
        auto bits=[_overlay bitmapImageRepForCachingDisplayInRect:rect];
        assert(bits);[_overlay cacheDisplayInRect:rect toBitmapImageRep:bits];
    };
    auto gesture=[&](double x,double y,double dx,double dy,int cmd){
        draw();
        auto p=NSMakePoint(x,y),q=NSMakePoint(x+dx,y+dy);
        int actual=[_overlay action:p];
        if(actual!=cmd)fprintf(stderr,"At %.1f, %.1f expected %d, got %d\n",x,y,cmd,actual);
        assert(actual==cmd);
        auto event=[&](NSEventType type,NSPoint a){
            return [NSEvent mouseEventWithType:type location:[self convertPoint:a toView:nil] modifierFlags:0 timestamp:0
                windowNumber:self.window.windowNumber context:nil eventNumber:1 clickCount:1 pressure:1];
        };
        [self mouseDown:event(NSEventTypeLeftMouseDown,p)];
        if(dx||dy)[self mouseDragged:event(NSEventTypeLeftMouseDragged,q)];
        [self mouseUp:event(NSEventTypeLeftMouseUp,q)];
        assert(!_panelDrag.active()&&!_labDrag&&!_labScrub);
    };
    auto rect=[&](int id){return _lab.layout(1240,710).rect[id];};
    auto a=rect(SetupPane);
    gesture(a.right()-7,a.y+7,-40.,80.,panelCorner+4*SetupPane);
    auto b=rect(SetupPane);assert(b.w<a.w-30&&b.h<a.h-55);
    gesture(b.x+60,b.top()-17,98.,-41.,panelMove+SetupPane);
    b=rect(SetupPane);assert(std::abs(b.x-a.x-98.)<.1);
    assert(std::abs(_draft.frame.origin.x-(b.x+16.*b.w/374.))<.1);
    gesture(b.right()-21,b.top()-16,0.,0.,panelFold+SetupPane);
    assert(_draft.hidden);
    gesture(54.,20.,0.,0.,panelRestore+SetupPane);
    assert(!_draft.hidden);
    _lab.change(resetPanels);
    gesture(729,670,0.,0.,toggleHaze);assert(_lab.clearHaze);
    _lab.present(_scene,1240./710.);
    assert(_scene.clearHaze);
    gesture(729,670,0.,0.,toggleHaze);assert(!_lab.clearHaze);
    auto d=rect(DayPane);
    gesture(d.x+6,d.top()-7,111,76,panelCorner+DayPane*4+3);
    auto r=rect(DayPane);
    assert(r.w==d.w-111&&r.h==d.h+76);
    gesture(r.x+85,r.top()-24,0,0,collapseDay);
    assert(_lab.compact&&rect(DayPane).h==60.);
    r=rect(DayPane);
    gesture(r.x+85,r.y+28,0,0,collapseDay);
    assert(!_lab.compact&&rect(DayPane).h==d.h+76);
    _lab.change(showSlice);
    auto slice=rect(SectionPane);
    gesture(slice.x+63,slice.top()-18,63,-25,panelMove+SectionPane);
    assert(rect(SectionPane).x==slice.x+63);
    _lab.change(showLift);
    auto pr=rect(ProfilePane);
    gesture(pr.x+70,pr.top()-18,-75,-30,panelMove+ProfilePane);
    assert(rect(ProfilePane).x==pr.x-75);
    assert(_lab.x==x&&_lab.y==y&&_lab.utc==t&&_lab.heading==h&&_forecast==job);
    r=rect(DayPane);
    double begin=r.x+173,end=r.right()-27;
    gesture(begin+.20*(end-begin),r.y+159,.13*(end-begin),0,jump);
    assert(std::abs(_lab.utc-.33*86400.)<.0001&&_forecast==job);
    _lab.setTime(t);_seekReady=0;
    _lab.change(resetPanels);_lab.change(showSky);[self refreshPanels];
    puts("Native drag, resize, minimise, restore, haze and transformed timeline hit testing passed.");
}
-(void)runFlow {
    assert(_scene.land.load("build/South Downs Open Sky.app/Contents/Resources/Downs.bin"));
    _overlay=[[Overlay alloc]initWithFrame:self.bounds];[self addSubview:_overlay];
    Session& s=_session;
    cloudflights::configure(s,cloudflights::starts[0]);s.reset();
    s.setPaused(false);s.advance(.1,_scene.land);
    auto pose=s.f;auto trail=s.trailCount();
    [self action:uiOpenLab];assert(s.paused&&_lab.active&&_draft);
    [self awaitPreview];
    [self verifyPanelEditing];
    auto change=[&](NSString* name,int value){
        NSSlider* slider=[_draft valueForKey:name];
        slider.integerValue=value;[slider sendAction:slider.action to:slider.target];
    };
    [_draft showPage:1];change(@"heat",110);
    auto old=_forecast;
    [NSThread sleepForTimeInterval:.18];
    [self prepareObserver:0];change(@"heat",120);assert(old->stop);
    change(@"shear",9);
    _lab.seek(.5);[self awaitPreview];
    assert(_lab.air.heating==1.20&&_lab.utc==43200.);
    auto sample=_lab.air;soaring::Field before,after;
    soaring::lowerClouds(_scene.land,sample,_lab.seconds(),pose.x,pose.y,13000.,before);
    auto clearPreview=[&]{
        _lab.clearHaze=true;
        _lab.present(_scene,1240./710.);
        assert(_scene.clearHaze);
    };
    clearPreview();
    [self finishWeather:NO];assert(!_lab.active&&!_draft&&!_scene.clearHaze);
    assert(s.paused&&s.advanced&&s.trailCount()==trail&&s.f.time==pose.time&&s.f.x==pose.x&&s.f.y==pose.y&&s.f.z==pose.z);
    assert(s.air.heating==1.20&&std::abs(s.air.epoch+s.f.time)<1.e-9);
    assert(std::abs(british::knots(s.air.shearMS)-9)<1.e-6);
    soaring::lowerClouds(_scene.land,s.air,s.f.time,s.f.x,s.f.y,13000.,after);
    assert(!after.empty()&&before.size()==after.size());
    for(size_t i=0;i<after.size();i++)assert(before[i].id==after[i].id&&before[i].base==after[i].base);
    s.setPaused(false);s.advance(.1,_scene.land);s.setPaused(true);
    assert(s.beginReplay(1.)&&s.air.shearMS==-1.);
    assert(s.returnLive()&&s.air.shearMS>0.);
    [self action:uiOpenLab];[_draft showPage:1];change(@"heat",60);[self closeWeatherLab];
    assert(s.air.heating==1.20);
    s.reset();[self action:uiSetup];
    [_draft showPage:2];_lab.seek(.5);[self awaitPreview];
    [_draft showPage:3];change(@"height",4500);[self awaitPreview];
    clearPreview();
    [self finishWeather:YES];assert(!_scene.clearHaze);
    assert(!_lab.active&&s.paused&&!s.advanced&&s.trailCount()==0&&std::abs(british::feet(s.f.z)-4500)<.1);
    assert(std::abs(s.air.epoch+s.f.time)<1.e-9);
    [self action:uiOpenLab];[self awaitPreview];
    Weather original=s.air;
    clearPreview();
    assert(!self.window.isKeyWindow);
    [self flyAtProbe];assert(_parked&&!_lab.active&&!_scene.clearHaze);
    [self openWeatherLab];[self awaitPreview];assert(!_parked&&_lab.active);
    auto menu=(NSPopUpButton*)[_draft valueForKey:@"weather"];
    [menu selectItemAtIndex:4+fronts::SeaBreeze];[menu sendAction:menu.action to:menu.target];
    auto w=_lab.atFlightTime(125.);
    assert(std::abs(fronts::front(w,10000,125.)-fronts::front(_lab.air,10000,_lab.seconds()))<1.e-6);
    clearPreview();
    [self closeWeatherLab];
    assert(s.air.pattern==original.pattern&&!_scene.clearHaze);
    puts("Preview haze override cleared on apply, launch, trial and escape.");
    if(_weatherQueue)dispatch_sync(_weatherQueue,^{});
    puts("FlightView preview, cancellation, apply, replay, new release, sea front and escape passed.");
}
@end
int main(){
    @autoreleasepool {
        [NSApplication sharedApplication];
        FlightView *view=[[FlightView alloc]initWithFrame:NSMakeRect(0,0,1240,710)];
        NSPanel* panel=[[NSPanel alloc]initWithContentRect:view.bounds styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
    panel.contentView=view;
    [view verifyZoomKeys];
        [view runFlow];
    }
}
