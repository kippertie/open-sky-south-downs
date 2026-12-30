// Film exactly what FlightView, its setup pane, weather observer, and
// task sheet draw. Drive the controls in test windows which never take
// focus. Only the application's pixels reach the recorder.
#define main flightApplicationMain
#include "../src/Main.mm"
#undef main
#include "FilmPanels.h"
#include <cassert>

struct FilmStage {
    NSPanel* window=nil;
    FlightView* view=nil;
    SDFlightSheet* sheet=nil;
    SDTaskPlanner* planner=nil;
    NSBitmapImageRep* surface=nil;
    FilmPlan story{};
    Overlay *flight=nil;
    int event=-1;
    double t=0,pulse=-1.;
    NSPoint pointer{};
    static double move(double u,double begin,double end){
        double v=std::clamp((u-begin)/(end-begin),0.,1.);
        return v*v*(3.-2.*v);
    }
    void point(NSPoint from,NSPoint to,double begin,double end,double u,bool click=true){
        if(u<begin)return;
        double r=move(u,begin,end);
        pointer={from.x+(to.x-from.x)*r,from.y+(to.y-from.y)*r};
        if(click&&u>=end)pulse=(u-end)*32.;
    }
};
#include "FilmPage.hpp"
@implementation FlightView (FilmPanels)
-(Scene*)pictureScene {return &_scene;}
-(void)filmClose{
    if(_lab.active)[self closeWeatherLab];
    if(_weatherQueue)dispatch_sync(_weatherQueue,^{});
    [_overlay removeFromSuperview];_overlay=nil;
}
-(void)stageFilm:(FilmStage&)stage {
    using namespace weatherlab;
    auto& plan=stage.story;
    if(plan.mode=='P'){
        auto rect=self.bounds;
        if(plan.gate<1.){
            const double points=plan.name=="Depart"?720.:540.;
            rect=NSMakeRect(0,0,points,points/plan.gate);
        }
        _overlay=[[Overlay alloc]initWithFrame:rect];[self addSubview:_overlay];
        if(plan.name=="TurnTrace"||plan.name=="LiftTrace")[_overlay trial:9];
        else if(plan.name=="Levers"||plan.name=="Pedals"||plan.name=="Linkages")[_overlay trial:8];
        stage.flight=_overlay;
        return;
    }
    _overlay=[[Overlay alloc]initWithFrame:self.bounds];[self addSubview:_overlay];
    auto f=startFlight(0,plan.weather);
    f.x=plan.x;f.y=plan.y;f.z=plan.z;
    f.hdg=plan.heading;f.tas=f.ias/std::sqrt(ship::sigma(f.z));f.setAxes();
    _session.setup={true,plan.weather,f,"Lasham",0};
    _session.route=0;_session.reset();_session.setPaused(true);
    if(plan.mode=='T'){
        _computer.task={};
        NSString* resource=[NSBundle.mainBundle pathForResource:@"Places" ofType:@"tsv"];
        auto p=[[SDTaskPlanner alloc]initWithLand:_scene.land flight:_session.f controls:_computer places:resource];
        [p forecastFor:_session.air];
        stage.planner=p;
        stage.sheet=[SDFlightSheet sheetWithPage:p title:@"Task planner" accept:@"Set task"
            note:@"Add points in order. Drag the map to pan or scroll to zoom."];
        [p->chart centre:NSMakePoint(f.x-15200.,f.y+18300.) scale:281.];
        return;
    }
    [self action:uiOpenLab];
    auto& o=_lab;
    o.setupVisible=plan.name!="Haze"&&plan.name!="Lift"&&plan.name!="Section"&&plan.name!="Layers";
    o.heading=plan.heading;o.elevation=-plan.pitch;
    o.distance=plan.distance;o.fov=plan.fov;
    o.clearHaze=plan.name=="Briefing";
    if(plan.name=="Lift")o.change(showLift);
    else if(plan.name=="Section")o.change(showSlice);
    else if(plan.name=="Layers")o.change(showLayers);
    else o.change(showSky);
    if(plan.name=="Setup")[_draft showPage:1];
    [self refreshPanels];
    _forecastStart=1.;
    [self prepareObserver:0];
    dispatch_sync(_weatherQueue,^{});
    fprintf(stderr,"Observation %s   %d bins   position %.0f %.0f %.0f\n",
        plan.name.c_str(),_forecast->available.load(),o.x,o.y,o.alt);
}
-(void)filmForecast:(FilmStage&)stage progress:(double)u {
    auto& plan=stage.story;
    auto& o=_lab;
    o.heading=plan.heading+plan.sweep*(u-.5);
    double time=plan.clock+plan.span*(u-.5);
    if(plan.name=="Haze"){
        using namespace weatherlab;
        double k=panelScale(1280.,720.),W=1280./k,H=720./k;
        NSPoint off={((W-1180.)*.5+294.+404.)*k,(H-41.)*k};
        stage.pointer={798,463};stage.pulse=-1.;
        stage.point(stage.pointer,off,.03,.218,u);
        stage.point(off,{877,576},.268,.386,u,false);
        stage.point({877,576},off,.593,.744,u);
        stage.point(off,{851,544},.78,.922,u,false);
        if(u>=.218&&stage.event<1){o.change(toggleHaze);stage.event=1;}
        if(u>=.744&&stage.event<2){o.change(toggleHaze);stage.event=2;}
    }
    if(plan.name=="Briefing"){
        using namespace weatherlab;
        double k=panelScale(1280.,720.),W=1280./k,H=720./k;
        double nav=(W-1180.)*.5+294.;
        auto frame=o.layout(W,H).rect[DayPane];
        auto control=[&](double x){return NSMakePoint(x*k,(H-41.)*k);};
        auto graph=[&](double utc){
            return NSMakePoint((frame.x+173.+utc/86400.*(frame.w-200.))*k,(frame.y+140.)*k);
        };
        auto start=control(67),lift=control(nav+86),slice=control(nav+154);
        double f=plan.clock-.5*plan.span;
        time=f+plan.span*FilmStage::move(u,.099,.301);
        stage.pointer={266.,378.};stage.pulse=-1.;
        stage.point(stage.pointer,graph(f),.05,.099,u);
        if(u>=.099)stage.pointer=graph(time);
        stage.point(graph(f+plan.span),start,.328,.406,u);
        stage.point(start,lift,.426,.495,u);
        auto card=o.layout(W,H).rect[ProfilePane];
        if(stage.event==2){
            double z=card.w/WeatherLayout::profileW;
            NSPoint core={(card.x+z*160)*k,(card.y+z*65)*k};
            stage.point(lift,core,.523,.602,u);
            if(u>=.602&&!o.following)o.nearest();
            stage.point(core,slice,.682,.78,u);
        }else stage.point(lift,slice,.732,.78,u);
        stage.point(slice,{691.,418.},.822,.926,u,false);
        if(u>=.406&&stage.event<1){o.setupVisible=false;[self refreshPanels];stage.event=1;}
        if(u>=.495&&stage.event<2){o.change(showLift);stage.event=2;}
        if(u>=.78&&stage.event<3){o.change(showSlice);stage.event=3;}
    }
    if(std::abs(o.utc-time)>.0001)o.setTime(time);
    _dirty=YES;
    if(![self prepareObserver:0]){fprintf(stderr,"Forecast pending %.0f.\n",time);std::exit(43);}
    o.present(_scene,plan.gate);
    // Lift labels still draw into a screen in landscape points. The portrait
    // compositor projects that screen onto the centre of the taller gate.
    o.aspect=NSWidth(self.bounds)/NSHeight(self.bounds);
    _overlay.needsDisplay=YES;
}
@end

Scene* filmScene(FilmStage*& stage){
    stage=new FilmStage();
    stage->view=[[FlightView alloc]initWithFrame:NSMakeRect(0,0,1280,720)];
    auto panel=[[NSPanel alloc]initWithContentRect:stage->view.bounds
        styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    panel.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    panel.opaque=NO;panel.backgroundColor=NSColor.clearColor;
    panel.contentView=stage->view;stage->window=panel;
    return [stage->view pictureScene];
}
void startFilmScene(FilmStage& stage,const FilmPlan& plan){
    stage.event=-1;stage.pointer={};stage.story=plan;
    [stage.view stageFilm:stage];
}
void filmWeather(FilmStage& stage,double u){
    [stage.view filmForecast:stage progress:u];
}
void filmFlight(FilmStage& stage,Session& session){
    [stage.flight update:&session scene:[stage.view pictureScene] metal:YES];
    stage.flight.needsDisplay=YES;
}
static void taskFrame(FilmStage& stage,double u){
    auto planner=stage.planner;
    auto chart=planner->chart;
    auto& route=xc::circuits[2].points;
    auto pin=[&](int index){
        auto p=route[index];
        return [chart convertPoint:[chart screenX:p.x y:p.y] toView:stage.sheet.contentView];
    };
    NSPoint close={740.,161.},layer={344.,168.},hour={535.,168.},apply={904.,26.};
    stage.pointer={274,347};stage.pulse=-1.;
    int event=0;
    // The same callback used by a map selection, with named waypoints
    // from the built-in Lasham, Berkshire and Chilterns circuit.
    for(int i=0;i<6;++i){
        double t=.106+i*.079;
        stage.point(i?pin(i-1):stage.pointer,pin(i),t-.055,t,u);
        if(u>=t&&stage.event<=i){
            chart.addPoint(route[i]);
            stage.event=i+1;
        }
    }
    stage.point(pin(5),close,.515,.578,u);
    if(u>=.578&&stage.event<7){[planner closeCourse:nil];stage.event=7;}
    stage.point(close,layer,.605,.685,u);
    stage.point(layer,hour,.775,.831,u);
    stage.point(hour,apply,.897,.958,u);
    event=u>=.958?10:u>=.831?9:u>=.685?8:stage.event;
    if(event<=stage.event)return;
    if(event==8||event==9){
        if(event==8){
            NSPopUpButton* menu=[planner valueForKey:@"mapLayer"];
            [menu selectItemWithTitle:@"Thermal areas"];[planner updateForecast:menu];
        }else{
            NSSegmentedControl* at=[planner valueForKey:@"hour"];
            at.selectedSegment=1;[planner updateForecast:at];
        }
        double start=CACurrentMediaTime();
        while(!chart->forecast&&CACurrentMediaTime()-start<165.)
            [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.01]];
        if(!chart->forecast)std::exit(53);
    }else if(event==10){
        instrument::Controls nav;[planner apply:nav];
        for(NSView* view in stage.sheet.contentView.subviews)if([view isKindOfClass:NSButton.class]&&
            [((NSButton*)view).title isEqualToString:@"Set task"])[(NSButton*)view highlight:YES];
        if(nav.task.points.size()!=7)std::exit(54);
    }
    fprintf(stderr,"Task %d, %zu points\n",event,chart->task.points.size());
    stage.event=event;
}
// Draw in AppKit points with a full 2x backing at master resolution.
// Composite premultiplied colour only once after the camera shutter closes.
void filmOverlay(FilmStage& stage,double u,uint8_t* pixels,int w,int h){
    auto map=stage.story.mode=='T';
    if(map)taskFrame(stage,u);
    auto v=stage.flight?(NSView*)stage.flight:(map?stage.sheet.contentView:(NSView*)stage.view);
    NSRect bounds=v.bounds;
    int width=std::lround((h>w?2.:w/1280.)*NSWidth(bounds)),
        height=std::lround((h>w?2.:h/720.)*NSHeight(bounds));
    if(stage.flight){width=w;height=h;}
    if(!stage.surface||stage.surface.pixelsWide!=width||stage.surface.pixelsHigh!=height){
        stage.surface=[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:nullptr pixelsWide:width pixelsHigh:height
            bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
            bytesPerRow:width*4 bitsPerPixel:32];
        stage.surface.size=bounds.size;
    }
    auto src=stage.surface.bitmapData;
    std::memset(src,0,4*width*height);
    [v layoutSubtreeIfNeeded];
    [v cacheDisplayInRect:bounds toBitmapImageRep:stage.surface];
    if(stage.pointer.x>0){
        [NSGraphicsContext saveGraphicsState];
        [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:stage.surface]];
        NSPoint p=stage.pointer;
        if(stage.pulse>=0.&&stage.pulse<1.){
            double r=7.+stage.pulse*14.;
            auto ring=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(p.x-r,p.y-r,2*r,2*r)];
            ring.lineWidth=2.4;
            [[deck::amber() colorWithAlphaComponent:.91*(1.-stage.pulse)]setStroke];[ring stroke];
        }
        auto cursor=NSCursor.arrowCursor;
        auto size=cursor.image.size;
        auto hot=cursor.hotSpot;
        double scale=1.24;
        [cursor.image drawInRect:NSMakeRect(p.x-hot.x*scale,p.y+(hot.y-size.height)*scale,
                                            size.width*scale,size.height*scale)];
        [NSGraphicsContext restoreGraphicsState];
    }
    if(h>w&&!stage.flight){
        filmPage::Sheet layer{src,pixels,width,height,w,h};
        if(map)layer.task();else layer.forecast(stage,u);
        return;
    }
    int left=(w-width)/2,top=(h-height)/2;
    for(int j=0;j<height;++j)for(int i=0;i<width;++i){
        const auto q=src+4*(j*width+i);
        auto d=pixels+4*((j+top)*w+i+left);
        int a=255-q[3];
        if(map){
            int x=std::max(0,std::max(15-i,i-width+16)),y=std::max(0,std::max(15-j,j-height+16));
            if(x*x+y*y>225)continue;
            d[0]=32;d[1]=24;d[2]=12;
        }
        for(int c=0;c<3;++c)d[c]=std::min(255,q[2-c]+(d[c]*a+127)/255);
    }
}
void closeFilmScene(FilmStage& stage){
    [stage.view filmClose];stage.sheet=nil;stage.planner=nil;stage.flight=nil;stage.surface=nil;
}
