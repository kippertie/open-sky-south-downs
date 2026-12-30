#import "Overlay.h"
#include "AppVersion.h"
#include "FCUScreen.hpp"
#include "FlightDay.hpp"
#include "FlowColour.hpp"
#include "WingReadout.hpp"
#include "Trials.hpp"
#include "FlightTrace.hpp"
#include "TraceImage.hpp"
#include "ThermalGuide.hpp"
namespace {
NSColor* col(int c,double a=1){return [NSColor colorWithSRGBRed:(c>>16&255)/255. green:(c>>8&255)/255. blue:(c&255)/255. alpha:a];}
constexpr int white=0xfafbf8,grey=0xb1c4ce,gold=0xffcb79,black=0x0b1820,blue=0x213641,sea=0x76dfd5;
double text(NSString*s,double x,double y,double size,int ink=white,CGFloat weight=NSFontWeightRegular,bool mono=false,double align=0){
    auto font=mono?[NSFont monospacedDigitSystemFontOfSize:size weight:weight]:[NSFont systemFontOfSize:size weight:weight];
    NSDictionary *a=@{NSFontAttributeName:font,NSForegroundColorAttributeName:col(ink)};
    double w=[s sizeWithAttributes:a].width;
    [s drawAtPoint:NSMakePoint(x-align*w,y) withAttributes:a];return w;
}
void box(double x,double y,double w,double h,int colour,double opacity=1,double r=0){
    [col(colour,opacity) setFill];
    if(r)[[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x,y,w,h) xRadius:r yRadius:r] fill];
    else NSRectFillUsingOperation(NSMakeRect(x,y,w,h),NSCompositingOperationSourceOver);
}
double clockNow(){return NSProcessInfo.processInfo.systemUptime;}
double scaler(NSSize a){return std::min({a.height/610.,a.width/990.,1.21});}
NSString* route(int i){if(isSurvey(i))return [NSString stringWithUTF8String:surveys[i-surveyFirst].name];return @[@"Chanctonbury  ·  East",@"Home ridge  ·  West",@"Three bowls  ·  East",@"Steyning  ·  High",@"5,000 ft   /   54 kt",@"5,000 ft   /   100 kt",@"Crest pass   ·   West"][i];}
NSString* assist(int i){return @[@"Coordinated",@"Reduced",@"Manual"][i];}
NSString* diagnostic(int i){return @[@"Off",@"Separation",@"Section lift",@"Section AoA",@"Vertical air",@"Section drag"][i];}
NSString* camera(const Scene&s){return [NSString stringWithUTF8String:ViewRig::label(s.rig.mode)];}
#include "GrobOverlay.hpp"
#include "TraceOverlay.hpp"
#include "GuideOverlay.hpp"
#include "SlopeOverlay.hpp"
struct Target { NSRect rect; int action; };
#include "WeatherPanel.hpp"
}
NSString* airLabel(int i){
    return @[@"NNE   16 kt",@"NE   16 kt",@"NW   16 kt",@"Still air",@"NNE   10 kt + thermals",
             @"Cumulus  ·  NNE 10 kt",@"Blue  ·  NNE 10 kt",@"Single cell  ·  NNE 10 kt",@"Shear  ·  NNE 16 kt"][i];
}
@implementation Overlay {
    liftguide::Guide _guide;
    Session* _p;
    weatherlab::Observer* _observer;
    Scene* _scene;
    int _settings,_trial;
    BOOL _hardware,_lastPaused,_lastReview,_dot;
    double _until,_infoTime,_x,_y;
    int _oldDiagnostic,_oldMode;
    BOOL _oldSlope,_oldStats,_oldLosses,_oldTrace,_oldDrift;
    BOOL _oldGrob,_oldGrobStatus,_grobCaution;
    NSString *_message,*_lastToast;
    std::vector<Target> _hits;
    NSRect _seek;
    NSPoint _encoder;
}
- (NSPoint)encoder{return _encoder;}
- (int)trialNumber{return _trial;}
- (BOOL)guideEnabled{return _guide.enabled;}
- (void)resetGuide{_guide.clear();}
- (void)toggleGuide{_guide.toggle();self.needsDisplay=YES;}
- (void)nextCore{_guide.next();self.needsDisplay=YES;}
- (void)observer:(weatherlab::Observer*)p{_observer=p;_hits.clear();self.needsDisplay=YES;}
- (BOOL)isOpaque{return NO;}
- (NSView*)hitTest:(NSPoint)p{return nil;}
- (void)update:(Session*)p scene:(Scene*)scene metal:(BOOL)hardware{
    _p=p;_scene=scene;_hardware=hardware;
    const double now=clockNow();NSSize a=self.bounds.size;
    BOOL dot=p->quiet<1.7||std::abs(p->ctrl.pull)+std::abs(p->ctrl.stick)>.001;
    NSString* say=nil;
    const auto &airframe=p->f.structure;
    const bool touring=p->f.isGrob();
    bool caution=touring&&(airframe.failure!=Structure::None||airframe.warning!=Structure::None);
    if(airframe.failure!=Structure::None)say=[NSString stringWithFormat:@"%s  ·  Flight ended",Structure::label(airframe.failure)];
    else if(touring&&airframe.warning==Structure::Speed)
        say=[NSString stringWithFormat:@"Overspeed   ·   %.0f kt IAS   /   %.0f kt limit",british::knots(p->f.ias),
             british::knots(grobhud::speedLimit(p->f))];
    else if(airframe.warning!=Structure::None)say=[NSString stringWithFormat:@"%s  ·  %.0f kt  /  %+.1f g",Structure::label(airframe.warning),p->f.ias*1.943844,p->f.g];
    else if(touring){
        if((say=grobhud::caution(*p)))caution=true;
        else if(_message&&_until>now)say=_message;
        else say=grobhud::hint(*p,*scene);
    }
    else if(_message&&_until>now)say=_message;
    else if(p->f.tow.engaged()){
        auto& f=p->f;auto& t=f.tow;
        if(t.warning>1.5)say=@"Airbrakes open    ·    Close or release   ⇧ J";
        else if(t.signal>=0.){
            if(f.time-t.signal>15.)say=@"Tug waving off    ·    Release now   ⇧ J";
            else if(t.shortTow)say=t.found?@"Lift below cloud    ·    Release   ⇧ J":@"Low cloud ahead    ·    Early release   ⇧ J";
            else say=t.destination==towing::Downs?@"South Downs ahead    ·    Release   ⇧ J":
                     t.found?@"In lift    ·    Release   ⇧ J":@"Over Lasham    ·    Release   ⇧ J";
        }else if(t.onWheel){
            NSString *stage=t.raised<.97?@"Wing up":t.rolling?@"All out":t.tension>26.?@"Rope tight":@"Take up slack";
            say=[NSString stringWithFormat:@"Lasham   %02d    ·    %@    ·    Release   ⇧ J",t.runway,stage];
        }else if(t.tugGround)say=@"Hold low behind the Robin    ·    Release   ⇧ J";
        else if(t.range<51.30)say=@"Slack line    ·    Release   ⇧ J";
        else if(t.vertical< -4.)say=@"High on tow    ·    Release   ⇧ J";
        else if(t.vertical>5.)say=@"Low on tow    ·    Release   ⇧ J";
        else if(f.time<38.||!t.assist)say=t.assist?@"Tow assist    ·    Centre the stick to follow    ·    ⇧ J releases":@"Manual tow    ·    Release   ⇧ J";
        else if(t.lowered>1.)say=@"Levelling below cloud    ·    Release   ⇧ J";
        else if(t.destination==towing::Downs)
            say=[NSString stringWithFormat:@"Southbound    ·    %.1f km to release    ·    ⇧ J",std::hypot(t.aim.x-f.x,t.aim.y-f.y)*.001];
        else say=t.found?@"Approaching lift    ·    Release   ⇧ J":@"Local aerotow    ·    Release   ⇧ J";
    }
    else if(p->f.tow.destination!=towing::None&&p->f.time-p->f.tow.detached<4.6){
        auto& t=p->f.tow;
        say=t.end==towing::Released?(p->f.surfaces.gear>.5?@"Released    ·    G raises the wheel":@"Released"):
            t.end==towing::Parted?@"Weak link parted":t.end==towing::Aborted?@"Launch stopped":
            t.end==towing::Upset?@"Out of position    ·    Tug released":@"Tug released";
    }
    else if(!p->electricalPanel&&p->f.motor.lit()&&p->f.motor.status()!=fes::Advice::None&&
            (p->f.motor.active()||p->f.motor.rotating()||p->f.motor.alert>0.)){
        auto msg=fes::caption(p->f.motor.status());
        say=[NSString stringWithFormat:@"FES    ·    %s    ·    E",msg];
    }
    else if((p->f.surfaces.brake>.005||p->ctrl.brake>.005)&&!p->losses){
        int actual=int(lround(p->f.surfaces.brake*100));
        int requested=int(lround(p->ctrl.brake*100));
        if(p->keys[11]&&!p->review)
            say=[NSString stringWithFormat:@"Airbrakes  %d%%    ·    B held    ·    Return to %d%%",actual,10*p->brakeSteps];
        else if(actual!=requested)
            say=[NSString stringWithFormat:@"Airbrakes  %d%%    →    %d%% selected",actual,requested];
        else say=[NSString stringWithFormat:@"Airbrakes  %d%%",actual];
    }
    else if(!p->review&&!p->paused&&p->f.time<4)
        say=p->showTrace()?@"Comma   Nav computer      ·      Shift H   Thermals      ·      Esc   Pause":
            @"Shift   Look around      ·      Esc   Pause      ·      H   Controls";
    const bool show=p->showTrace()&&!scene->rig.navFocus&&scene->rig.navMix<.25;
    const bool grobStatus=touring&&grobhud::showsStatus(*p,*scene,show);
    if(_guide.enabled&&(!p->paused||p->review)&&!scene->rig.navFocus)_guide.update(*p,scene->land,&scene->cam);
    bool full=_oldSlope!=p->ridgeGuide||_guide.enabled||_oldTrace!=show||_oldDrift!=p->driftTrace||p->paused||_lastPaused||p->review!=_lastReview||p->stats!=_oldStats||p->losses!=_oldLosses||scene->diagnostics!=_oldDiagnostic||int(scene->rig.mode)!=_oldMode;
    if(full||_oldGrob!=touring||_oldGrobStatus!=grobStatus)self.needsDisplay=YES;
    else {
        if(now>_infoTime){
            if(p->electricalPanel)[self setNeedsDisplayInRect:NSMakeRect(0,0,400*scaler(a),a.height)];
            if(p->ridgeGuide)[self setNeedsDisplayInRect:NSMakeRect(a.width-248,a.height-348,248,348)];
            if(p->losses||p->stats||scene->diagnostics)[self setNeedsDisplayInRect:NSMakeRect(0,a.height-305,312,305)];
            if(grobStatus)[self setNeedsDisplayInRect:grobhud::statusRect(a)];
            else if(!touring&&scene->rig.mode!=ViewMode::Pilot)
                [self setNeedsDisplayInRect:NSMakeRect(a.width-234,a.height-92,234,92)];
            if(show)[self setNeedsDisplayInRect:NSInsetRect(traceBox(a,*p,*scene),-2,-2)];
            _infoTime=now+.075;
        }
        if(p->review)[self setNeedsDisplayInRect:NSMakeRect(0,0,a.width,195)];
        else if(dot!=_dot||(dot&&(_x!=p->ctrl.stick||_y!=p->ctrl.pull)))
            [self setNeedsDisplayInRect:NSMakeRect(a.width-105,8,105,112)];
        const bool toastChanged=say!=_lastToast&&![say isEqualToString:_lastToast];
        if(touring){
            if(toastChanged||caution!=_grobCaution)
                [self setNeedsDisplayInRect:NSMakeRect(0,a.height-122,a.width,122)];
        }else if(toastChanged)[self setNeedsDisplayInRect:NSMakeRect(a.width*.5-265,a.height-72,530,72)];
    }
    _oldSlope=p->ridgeGuide;_oldTrace=show;_oldDrift=p->driftTrace;
    _oldGrob=touring;_oldGrobStatus=grobStatus;_grobCaution=caution;
    _lastPaused=p->paused;_lastReview=p->review;_oldStats=p->stats;_oldLosses=p->losses;
    _oldDiagnostic=scene->diagnostics;_oldMode=int(scene->rig.mode);
    _dot=dot;_x=p->ctrl.stick;_y=p->ctrl.pull;_lastToast=say;
}
- (void)trial:(int)n{_trial=n;self.needsDisplay=YES;}
- (void)toast:(NSString*)m{
    _message=m;_until=clockNow()+1.9;
    __weak Overlay *weak=self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(1.98*NSEC_PER_SEC)),dispatch_get_main_queue(),^{
        Overlay *v=weak;if(v&&v->_until<=clockNow()){v->_lastToast=nil;v.needsDisplay=YES;}
    });
}
- (int)action:(NSPoint)pt{
    for(auto i=_hits.rbegin();i!=_hits.rend();i++){
        if(!NSPointInRect(pt,i->rect))continue;
        int n=i->action;
        if(abs(n)==uiScreen||n==uiLandPage||n==uiPilotPage||n==uiWeather){
            _settings=n==uiWeather?3:n==uiLandPage?4:n==uiPilotPage?5:int(n<0);
            self.needsDisplay=YES;return uiScreen;
        }
        return n;
    }
    return 0;
}
- (double)fraction:(NSPoint)pt{return std::clamp((pt.x-_seek.origin.x)/std::max(1.,_seek.size.width),0.,1.);}
- (void)drawRect:(NSRect)dirty{
    CGContextRef c=NSGraphicsContext.currentContext.CGContext;
    CGContextClearRect(c,NSRectToCGRect(dirty));
    if(_observer&&_observer->active){
        _hits.clear();weatherPanel(*_observer,self.bounds.size,_hits,_seek);return;
    }
    if(!_p||!_scene)return;
    const Session&s=*_p;const Scene&scene=*_scene;const Flight &f=s.f;
    NSSize a=self.bounds.size;
    const bool touring=f.isGrob();
    const bool showTrace=s.showTrace()&&!scene.rig.navFocus&&scene.rig.navMix<.25;
    const bool grobStatus=touring&&grobhud::showsStatus(s,scene,showTrace);
    _hits.clear();
    // A narrow window has room for a full-size flying exercise panel
    // below the stick, including the live thermal trace exercise.
    const bool portraitLesson=a.height>a.width*1.2&&s.review&&(_trial==8||_trial==9)
                          &&!s.paused&&!s.reflying;
    const double k=portraitLesson?std::min(1.16,(a.width-24.)/452.):scaler(a);
    double ox=0,oy=0;
    auto region=[&](double x,double y,double w,double h){return NSMakeRect(ox+x*k,oy+y*k,w*k,h*k);};
    auto hit=[&](double x,double y,double w,double h,int n){_hits.push_back({region(x,y,w,h),n});};
    auto card=[&](double x,double y,double w,double h){
        ox=x;oy=y;
        CGContextSaveGState(c);
        CGContextTranslateCTM(c,ox,oy);CGContextScaleCTM(c,k,k);
        box(0,0,w,h,black,.94,17);
        hit(0,0,w,h,uiBlock);
    };
    auto button=[&](int n,double x,double y,double w,double h,NSString*title,bool hot=false){
        box(x,y,w,h,hot?gold:blue,1,7);hit(x,y,w,h,n);
        text(title,x+w*.5,y+(h-16)*.5,13,hot?black:white,NSFontWeightMedium,false,.5);
    };
    if(s.paused&&!s.review){
        if(touring){
            #include "GrobOverlayPause.hpp"
        }else{
            #include "PauseCard.hpp"
        }
        // The visible credit also appears in About, the source and the film.
        box(a.width-425,9,414,22,black,.73,6);
        text(@"Map features © OpenStreetMap contributors · openstreetmap.org/copyright",a.width-20,14,10.8,white,NSFontWeightMedium,false,1.);
    }else{
        drawGuide(_guide,s,scene,a);
        if(s.ridgeGuide&&NSMaxX(dirty)>a.width-250.)windRose(scene.ridgeGuide,f,scene,a);
        if(s.losses){
            // Local positive drag-axis components do not, by themselves,
            // equal energy loss. Display true energy and vertical descent
            // alongside the breakdown, from stored position and TAS.
            double top=a.height-16;
            box(16,top-273,266,273,black,.87,11);
            const auto& old=s.trailAgo(3*ReplayTape::hz);
            double dt=std::max(f.time-old.time,.000001);
            double descent=(old.z-f.z)/dt;
            double te=descent+(old.tas*old.tas-f.tas*f.tas)/(2.*9.80665*dt);
            double values[]={f.profileDrag,f.inducedDrag,f.surfaceDrag,f.detachedDrag,f.bodyDrag,f.tailDrag,f.gearDrag,f.brakeDrag};
            NSArray *names=@[@"Wing profile",@"Induced",@"Controls",@"Separation",@"Fuselage",
                             @"Tail & fin",touring?@"Fixed gear":@"Gear",@"Airbrakes"];
            double total=0.,peak=10.;
            for(auto v:values){total+=v;peak=std::max(peak,v);}
            text(@"DRAG    /    LOCAL AXES",29,top-26,11,gold,NSFontWeightSemibold);
            text([NSString stringWithFormat:@"%.1f N",total],267,top-28,15,white,NSFontWeightMedium,true,1.);
            for(int i=0;i<8;++i){
                double y=top-51-18*i;
                int ink=i==3?gold:sea;
                text(names[i],29,y,12,white);
                box(115,y+5,93,4,white,.13);
                if(values[i]>.01)box(115,y+5,93*values[i]/peak,4,ink);
                text([NSString stringWithFormat:@"%.1f N",values[i]],267,y,12,ink,NSFontWeightMedium,true,1.);
            }
            box(29,top-187,238,1,white,.19);
            text([NSString stringWithFormat:@"%.1f s    /    Sink %+.2f     TE loss %+.2f kt",dt,british::knots(descent),british::knots(te)],29,top-210,12,white,NSFontWeightMedium,true);
            if(touring){
                const auto& g=f.tourer.gear;
                text([NSString stringWithFormat:@"Airbrakes %.0f%%    Toe L/R %.0f / %.0f%%",
                      f.surfaces.brake*100,g.toe[0]*100,g.toe[1]*100],29,top-233,12,grey,NSFontWeightMedium,true);
            }else text([NSString stringWithFormat:@"Gear %.0f%%     Brake %.0f%%     Flap %+.0f°",f.surfaces.gear*100,f.surfaces.brake*100,f.surfaces.flap/ship::rad],29,top-233,12,grey,NSFontWeightMedium,true);
            text([NSString stringWithFormat:@"⇧ I   Hide      ·     L   %@",diagnostic(scene.diagnostics)],29,top-256,12,gold,NSFontWeightMedium);
        }else if(!s.stats&&(scene.diagnostics==1||scene.diagnostics==2)){
            const int mode=scene.diagnostics;
            const double top=a.height-16.;
            WingReadout span(f);
            box(16,top-273,266,273,black,.89,12);
            auto pair=[&](double down,NSString* left,NSString* right,int tint=white){
                text(left,30,top-down,12.4,tint,NSFontWeightMedium,true);
                text(right,267,top-down,12.4,tint,NSFontWeightMedium,true,1.);
            };
            pair(29,mode==1?@"Flow separation":@"Section lift",
                 [NSString stringWithFormat:@"%.0f kt   ·   %+.1f g",british::knots(f.ias),f.g],gold);
            pair(52,[NSString stringWithFormat:@"Left    %.2f kN",.001*span.newtons[0]],
                    [NSString stringWithFormat:@"Right    %.2f kN",.001*span.newtons[1]]);
            double base=top-125;
            box(30,base-.5,237,1,white,.49);
            box(148,base-8,1,73,white,.23);
            for(int i=0;i<2*span.count;i++){
                const auto& bar=span.span[i];
                double rise=std::clamp(bar.lift/span.scale,-.16,1.)*61.;
                auto v=flowColour(bar.tone(mode));
                int ink=int(v.x*255)*65536+int(v.y*255)*256+int(v.z*255);
                double x=30+i*7.4;
                box(x,base+std::min(0.,rise),6.4,std::max(.5,std::abs(rise)),ink);
                box(x,base+rise-.48,6.4,1.15,white,.82);
                if(bar.lift/span.scale<-.16)box(x,base-11.,6.4,1.64,gold);
            }
            const double spanScale=touring?span.scale*ship::halfSpan/grob::halfSpan:span.scale;
            pair(155,@"Lift per metre",[NSString stringWithFormat:@"Scale   %.0f N/m",spanScale],grey);
            pair(176,[NSString stringWithFormat:@"Separation   L %.0f%%    R %.0f%%",100.*f.sepL,100.*f.sepR],
                 [NSString stringWithFormat:@"α  %+.1f°",f.alpha/ship::rad],sea);
            box(30,top-188,237,1,white,.22);
            for(int i=0;i<78;i++){
                auto v=flowColour(i/77.);
                box(30+i*3,top-206,3.1,5,int(v.x*255)*65536+int(v.y*255)*256+int(v.z*255));
            }
            pair(226,mode==1?@"Attached":@"0 N/m",mode==1?@"Separated":
                 touring?[NSString stringWithFormat:@"%.0f N/m",spanScale]:@"550 N/m");
            text(scene.rig.mode==ViewMode::Pilot?@"Tab for exterior   ·   L for next view":
                     (mode==1?@"Cyan lift   ·   Pink tail force   ·   L next":@"Cyan lift   ·   Orange drag ×10   ·   L next"),
                 30,top-254,11.4,grey);
        }else if(s.stats||scene.diagnostics){
            int mode=scene.diagnostics;
            double top=a.height-16,h=mode?266:279;
            box(16,top-h,266,h,black,.84,11);
            auto row=[&](int i,NSString*label,int colour=white){
                if(touring)label=grobhud::fit(label,238.,12.6,NSFontWeightMedium,true);
                text(label,30,top-26-i*21,12.6,colour,NSFontWeightMedium,true);
            };
            int seconds=int(f.time+1e-6);
            NSString *rate=s.fps>0?[NSString stringWithFormat:@"%.0f fps",s.fps]:touring?@"G-CHIG":@"G-LAKB";
            if(touring)
                row(0,[NSString stringWithFormat:@"%@   %@   %02d:%02d   %.0f ft AGL",_hardware?@"METAL":@"CPU",
                       rate,seconds/60,seconds%60,british::feet(f.z-s.ground)],gold);
            else row(0,[NSString stringWithFormat:@"%@     %@      %02d:%02d     %.0f ft AGL",_hardware?@"METAL":@"CPU",rate,seconds/60,seconds%60,(f.z-s.ground)*3.28084],gold);
            row(1,[NSString stringWithFormat:@"IAS  %.1f kt      TAS  %.1f kt",f.ias*1.943844,f.tas*1.943844]);
            row(2,[NSString stringWithFormat:@"%+.2f g       α  %+.1f°       β  %+.1f°",f.g,f.alpha/ship::rad,f.beta/ship::rad]);
            row(3,[NSString stringWithFormat:@"Roll  %+.1f°/s       Yaw  %+.1f°/s",f.rollRate/ship::rad,f.yawRate/ship::rad],grey);
            if(touring){
                const auto& t=f.tourer;
                row(4,[NSString stringWithFormat:@"Trim %+.0f%%     %@     CG %+.0f mm",t.tab/.355*100.,
                       grobhud::prop(t.engine),f.cgShift*1e3],grey);
                row(5,[NSString stringWithFormat:@"Climb %+.0f fpm     Vario %+.1f kt",british::feet(f.climb)*60.,
                       british::knots(f.needle)],grey);
                if(mode)row(6,[NSString stringWithFormat:@"Separated    L %.0f%%      R %.0f%%",f.sepL*100,f.sepR*100],sea);
                else row(6,[NSString stringWithFormat:@"%.0f rpm    Throttle %.0f%%    Fuel %.0f L",
                            t.engine.rpm,t.commanded*100.,t.load.litres],sea);
            }else{
                row(4,[NSString stringWithFormat:@"Trim %+.0f%%      Flap %+.0f°      CG %+.0f mm",s.ctrl.trim*100,f.surfaces.flap/ship::rad,f.cgShift*1e3],grey);
                row(5,[NSString stringWithFormat:@"Air  %+.1f kt      TE  %+.1f kt",british::knots(f.airLift),british::knots(f.vario)],grey);
                row(6,[NSString stringWithFormat:@"Separated    L %.0f%%      R %.0f%%",f.sepL*100,f.sepR*100],sea);
            }
            if(mode){
                box(30,top-166,237,1,white,.19);
                row(7+1,[NSString stringWithFormat:@"L    %@     /    %d of 5",diagnostic(mode),mode],gold);
                for(int i=0;i<78;i++){
                    Vec3 v=flowColour(i/77.);
                    box(30+i*3,top-208,3.1,6,int(v.x*255)*65536+int(v.y*255)*256+int(v.z*255));
                }
                NSString *lo=@[@"",@"Attached",@"0 N/m",@"−4°",@"−6 kt",@"0 N"][mode];
                NSString *hi=@[@"",@"Separated",@"550 N/m",@"+20°",@"+6 kt",@"16 N per section"][mode];
                text(lo,30,top-227,11.5);text(hi,264,top-227,11.5,white,NSFontWeightRegular,false,1);
                text(scene.rig.mode==ViewMode::Pilot?@"Tab for the exterior view":@[@"",@"Cyan lift    •    Pink tail force",@"Cyan lift    •    Orange drag ×10",@"Orange arrows show local flow",@"Vertical wind   •   Cyan up, pink down",@"Orange arrows show local drag"][mode],30,top-251,11.4,grey);
            }else{
                const auto& a=f.structure;
                if(touring){
                    row(7,[NSString stringWithFormat:@"VNE %.0f kt      Stress %.0f%%",
                           british::knots(grobhud::speedLimit(f)),100*a.load],a.load>1||f.ias>grobhud::speedLimit(f)?gold:grey);
                    row(8,[NSString stringWithFormat:@"%.1f / +%.1f g     Damage %.1f%%",
                           a.gMin,a.gMax,100*a.damage],a.damage>.001?gold:grey);
                }else{
                    row(7,[NSString stringWithFormat:@"Limit %.1f kt      Stress %.0f%%",a.vmax*1.943844,100*a.load],a.load>1?gold:grey);
                    row(8,[NSString stringWithFormat:@"Flutter %.0f%%     Damage %.1f%%",100*a.flutter,100*a.damage],(a.flutter>.10||a.damage>.001)?gold:grey);
                }
                const auto q=scene.quality;
                NSString* target=q.automatic?[NSString stringWithFormat:@"Auto %d",q.target]:@"Fixed";
                NSString *scale=scene.look.percent()==100?@"Native":@[@"Linear",@"Cubic",@"MetalFX"][scene.look.scaler];
                row(9,[NSString stringWithFormat:@"%@   Range %.0f%%   %d%% %@",target,100*q.range,scene.look.percent(),scale],sea);
                auto& t=scene.timing;
                if(t.frames){
                    NSString *gpu=t.gpu>0?[NSString stringWithFormat:@"GPU %.1f ms",t.gpu]:@"";
                    row(10,[NSString stringWithFormat:@"Prep %.1f ms      %@",t.prep,gpu],grey);
                    row(11,[NSString stringWithFormat:@"Late frames   ·   %d Hz     %d / %d",q.automatic?q.target:60,t.late,t.frames],t.late?gold:grey);
                }
            }
        }
        if(touring){
            if(grobStatus&&NSIntersectsRect(dirty,grobhud::statusRect(a)))grobhud::status(a,s,scene);
        }else if(scene.rig.mode!=ViewMode::Pilot){
            box(a.width-209,a.height-78,193,62,black,.78,11);
            text([NSString stringWithFormat:@"TAB     /     %@",camera(scene)],a.width-195,a.height-41,12.5,gold,NSFontWeightSemibold);
            if(scene.rig.mode==ViewMode::Robin){
                const auto& t=f.tow;
                NSString* status=t.engaged()?@"On tow":t.home.stopped>=0.?@"Stopped":t.tugGround?@"Rolling":t.home.missed&&f.time<t.home.when+22.?@"Go-around":t.home.r&&t.home.remaining()<t.home.join?@"Final":@"Returning";
                text([NSString stringWithFormat:@"%@   ·   %.0f ft",status,t.tug.z*3.28084],a.width-195,a.height-64,12,white,NSFontWeightMedium,true);
            }else text([NSString stringWithFormat:@"%.1f kt     %+.2f g     %.0f ft",f.ias*1.943844,f.g,f.z*3.28084],a.width-195,a.height-64,12,white,NSFontWeightMedium,true);
        }
        if(showTrace){
            auto frame=traceBox(a,s,scene);
            if(NSIntersectsRect(dirty,frame))drawTrace(frame,s);
        }
        if(s.review&&(_trial==7||_trial==8||portraitLesson||scene.rig.navFocus)&&!s.paused&&!s.reflying){
            card(a.width*.5-226*k,15*k,452,48);
            NSString* focus=scene.rig.navFocus?@"NAV   ,":_trial==9?@"THERMAL":@"RING PASS";
            if(_trial==8){
                const auto& p=f.pilot;
                focus=f.time<4.2?@"PEDALS":@"STICK";
                if(p.task==PilotMotion::Gear)
                    focus=p.phase==PilotMotion::Pass||p.phase==PilotMotion::Recover?@"HANDOVER":@"GEAR";
                if(p.task==PilotMotion::Flaps)focus=@"FLAPS";
                if(p.task==PilotMotion::Tow)focus=@"TOW RELEASE";
                if(p.task==PilotMotion::Brake)focus=@"AIRBRAKES";
            }
            text(focus,16,16,11,sea,NSFontWeightBold);
            button(uiPlay,98,7,108,34,@"Pause   Space");
            button(uiTakeOver,212,7,145,34,@"Take over",true);
            button(uiReplay,363,7,81,34,@"Back   T");
            CGContextRestoreGState(c);
        }else if(s.review){
            card(a.width*.5-469*k,16*k,938,137);
            text(s.reflying?@"RE-FLY":@"REPLAY",17,107,12,gold,NSFontWeightBold);
            text([NSString stringWithFormat:@"%6.2f   /   %.2f s",s.replayPosition(),s.replayDuration()],99,106,13,white,NSFontWeightMedium,true);
            text([NSString stringWithFormat:@"%.1f kt IAS",f.ias*1.943844],264,106,13,sea,NSFontWeightMedium,true);
            text([NSString stringWithFormat:@"%+.2f g",f.g],361,106,13,gold,NSFontWeightMedium,true);
            NSString* detail=s.reflying?[NSString stringWithFormat:@"Position error    %.6f m",s.driftMetres]:@"Drag to scrub     ·     ← →  1 s     ·     Shift + ← →  1 tick";
            if(_trial&&!s.reflying)detail=[NSString stringWithFormat:@"%s      ·      Drag to scrub",trials::title(_trial)];
            if(scene.rig.roadside()){
                const auto& shot=scene.rig.stand;
                detail=[NSString stringWithFormat:@"%d/%d   ·   %.0f°   Drag  /  Scroll  /  0",shot.cut+1,shot.count,shot.angle()];
                button(uiHoldStand,703,102,98,28,shot.held?@"Release  F":@"Hold   F",shot.held);
            }
            bool robin=f.tow.destination!=towing::None;
            if(robin&&!scene.rig.roadside()){
                bool watching=scene.rig.mode==ViewMode::Robin;
                if(!s.reflying)detail=watching?@"Drag to orbit   ·   Scroll for distance":@"Scrub or step    ←  →     ·     Shift for fine steps";
                button(uiTugCamera,703,102,98,28,watching?@"Glider":@"Robin",watching);
            }
            text(detail,(robin||scene.rig.roadside())?693:797,107,11.5,grey,NSFontWeightMedium,true,1.);
            button(uiGround,809,102,111,28,@"Ground   ⇧O",scene.rig.roadside()||scene.rig.mode==ViewMode::Ground);
            box(18,58,902,40,0x071217,.96,4);
            size_t count=size_t(llround(s.replayDuration()*ReplayTape::hz));
            auto plot=[&](bool speed){
                auto path=[NSBezierPath bezierPath];
                path.lineWidth=1.5;
                for(int i=0;i<=600;i++){
                    double t=i/600.;
                    auto &state=s.recorded(size_t(t*count+.5));
                    double val=speed?state.ias*1.943844/140.:(state.g+2)/9.;
                    auto p=NSMakePoint(18+t*902,60+36*std::clamp(val,0.,1.));
                    if(i==0)[path moveToPoint:p];else[path lineToPoint:p];
                }
                [col(speed?sea:gold) setStroke];[path stroke];
            };
            plot(true);plot(false);
            double ratio=s.replayPosition()/std::max(.0001,s.replayDuration());
            box(18+902*ratio,58,902*(1-ratio),40,black,.4);
            if(scene.rig.roadside()&&!scene.rig.stand.held)for(int i=1;i<scene.rig.stand.count;++i){
                double mark=18+902.*i/scene.rig.stand.count;
                box(mark-.5,58,1,40,gold,.58);
                box(mark-2,95,4,3,gold);
            }
            box(17+902*ratio,55,2,46,white);
            _seek=region(18,53,902,50);hit(10,53,918,50,uiSeek);
            button(uiPlay,17,14,80,33,s.paused?@"Play":@"Pause",true);
            button(uiBack,103,14,49,33,@"−1 s");button(uiNext,157,14,49,33,@"+1 s");
            button(uiSpeed,212,14,64,33,[NSString stringWithFormat:@"%g×",s.replaySpeed]);
            button(uiCamera,282,14,136,33,camera(scene));
            button(uiAnalyse,424,14,83,33,@"Wing   L");
            button(uiRecord,513,14,91,33,@"Re-fly");
            button(uiSave,610,14,70,33,@"CSV");
            if(!s.f.crashed&&!s.f.landing.stopped&&!s.outside)button(uiTakeOver,686,14,126,33,@"Take over");
            else text(@"Rewind to fly",749,23,12,grey,NSFontWeightMedium,false,.5);
            button(uiReplay,818,14,103,33,_trial?@"Back   T":@"Live   T");
            CGContextRestoreGState(c);
        }else if(_dot){
            double xx=a.width-61,yy=68;
            box(xx-34,yy-34,68,68,black,.45,34);
            box(xx-29,yy-.5,58,1,white,.48);box(xx-.5,yy-29,1,58,white,.48);
            box(xx+s.ctrl.stick*28-4,yy-s.ctrl.pull*28-4,8,8,gold,.98,4);
        }
    }
    if(s.electricalPanel&&!s.ended&&!s.paused&&!s.review){
        if(touring){
            #include "GrobEnginePanel.hpp"
        }else{
            #include "ElectricPanel.hpp"
        }
    }
    if(touring){
        const bool running=!s.paused||s.review;
        const bool urgent=running&&_grobCaution;
        NSString* say=urgent?_lastToast:_until>clockNow()?_message:running?_lastToast:nil;
        grobhud::toast(a,s,scene,say,urgent,grobStatus);
        return;
    }
    NSString*say=(_until>clockNow())?_message:((s.paused&&!s.review)?nil:_lastToast);
    bool warning=(f.structure.warning||f.structure.failure)&&!(s.paused&&!s.review);
    if(!s.paused&&f.landing.rolling&&!f.landing.stopped){
        NSString *status=f.landing.loop?@"Ground loop":f.landing.tip<0?@"Left tip drag":f.landing.tip>0?@"Right tip drag":@"Rollout";
        say=[NSString stringWithFormat:@"%@   ·   %.0f kt   ·   %.0f m   ·   %@",status,f.landing.speed*1.94384,f.landing.distance,
            f.surfaces.brake>.76?@"Wheel brake":@"Hold B to brake"];
    }
    if(warning)say=_lastToast;
    if(say){
        auto font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
        double width=[say sizeWithAttributes:@{NSFontAttributeName:font}].width;
        double x=(a.width-width)*.5;
        if((s.losses||s.stats||scene.diagnostics)&&x<288)x=288;
        if((s.paused&&!s.review)||s.electricalPanel)x=std::max(x,432*k);
        if(x+width<a.width-((scene.rig.mode!=ViewMode::Pilot&&!s.paused)?225:16)){
            box(x-13,a.height-56,width+26,34,black,.75,16);
            text(say,x,a.height-47,13,warning?gold:white,NSFontWeightMedium);
        }
    }
}
@end
