#pragma once
#include "PlannerData.hpp"
#include "FlightDay.hpp"
#include "Outlook.hpp"
#include <memory>
@interface SDPlanningChart : NSView {
@public
    std::vector<planning::Entry> entries;
    instrument::Task task;
    int filter,selected;
    planning::outlook::Layer forecastLayer;
    Weather air;
    double horizon;
    std::shared_ptr<const planning::outlook::Grid> forecast;
    NSImage *wash;
    double aircraftX,aircraftY,bearing;
}
@property(nonatomic,copy) void (^readout)(NSString*);
@property(nonatomic,copy) void (^addPoint)(const instrument::Site&);
-(void)prepare:(const Land&)land;
-(void)zoom:(double)factor anchor:(NSPoint)point;
-(void)fit:(BOOL)route;
-(void)focus:(const instrument::Site&)point;
@end

@implementation SDPlanningChart {
    const Land *_land;
    NSImage *_base;
    double _east,_north,_mpp;
    NSPoint _down,_previous;
    bool _moved;
    NSTrackingArea *_tracking;
    std::vector<std::pair<NSRect,int>> _hits;
}
-(void)prepare:(const Land&)land{
    _land=&land;_base=planning::relief(land);selected=-1;[self fit:NO];
    [self setAccessibilityLabel:@"Task map. Select a waypoint or click open ground to add a point."];
}
-(NSPoint)screenX:(double)x y:(double)y{
    return NSMakePoint(NSMidX(self.bounds)+(x-_east)/_mpp,NSMidY(self.bounds)+(y-_north)/_mpp);
}
-(NSPoint)position:(NSPoint)p{
    return NSMakePoint(_east+(p.x-NSMidX(self.bounds))*_mpp,_north+(p.y-NSMidY(self.bounds))*_mpp);
}
-(void)clampView{
    double mx=.5*NSWidth(self.bounds)*_mpp,my=.5*NSHeight(self.bounds)*_mpp;
    _east=mx>54000?12000:std::clamp(_east,RangeGrid::west+mx,RangeGrid::east-mx);
    _north=my>30200?14200:std::clamp(_north,RangeGrid::south+my,RangeGrid::north-my);
    self.needsDisplay=YES;
}
-(void)fit:(BOOL)route{
    _east=12000;_north=14200;_mpp=std::max(108000./NSWidth(self.bounds),60400./NSHeight(self.bounds));
    if(route&&!task.points.empty()){
        double l=task.points[0].x,r=l,b=task.points[0].y,t=b;
        for(auto& p:task.points){l=std::min(l,p.x);r=std::max(r,p.x);b=std::min(b,p.y);t=std::max(t,p.y);}
        _east=.5*(l+r);_north=.5*(t+b);
        _mpp=std::clamp(std::max((r-l)/(NSWidth(self.bounds)-116.),(t-b)/(NSHeight(self.bounds)-100.)),18.,_mpp);
    }
    [self clampView];
}
-(void)focus:(const instrument::Site&)point{
    _east=point.x;_north=point.y;_mpp=std::min(60.,_mpp);[self clampView];
}
-(void)zoom:(double)factor anchor:(NSPoint)p{
    auto before=[self position:p];
    _mpp=std::clamp(_mpp*factor,7.,std::max(108000./NSWidth(self.bounds),60400./NSHeight(self.bounds)));
    auto after=[self position:p];_east+=before.x-after.x;_north+=before.y-after.y;
    [self clampView];
}
-(void)updateTrackingAreas{
    [super updateTrackingAreas];
    if(_tracking)[self removeTrackingArea:_tracking];
    _tracking=[[NSTrackingArea alloc]initWithRect:NSZeroRect
        options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_tracking];
}
-(void)mouseExited:(NSEvent*)event{if(forecast&&_readout)_readout(nil);}
-(void)mouseMoved:(NSEvent*)event{
    if(!forecast||!_readout)return;
    auto p=[self position:[self convertPoint:event.locationInWindow fromView:nil]];
    _readout([self reading:p]);
}
-(NSString*)reading:(NSPoint)p{
    using namespace planning::outlook;
    if(!forecast||!_land->within(p.x,p.y))return nil;
    auto& g=*forecast;int k=Grid::address(p.x,p.y);
    if(forecastLayer==Slope)return [NSString stringWithFormat:@"Terrain lift    %+.2f m/s    ·    120 m above ground    ·    Wind from %03d° at %.0f kt",
        g.value[k],(int(lround(air.from*180./M_PI))+720)%360,air.speed*3600./1852.];
    if(forecastLayer==Climb){
        double best=.55,distance=0.;
        for(auto& c:g.cores){
            if(c.lift<=best)continue;
            double d=(c.x-p.x)*(c.x-p.x)+(c.y-p.y)*(c.y-p.y);
            if(d<=1000000.){best=c.lift;distance=sqrt(d);}
        }
        if(best<=.55)return @"No distinct thermal within 1 km at 2,000 ft above sea level.";
        return [NSString stringWithFormat:@"Strongest core within 1 km    +%.1f m/s    ·    %.0f m away    ·    2,000 ft above sea level",best,10.*round(distance*.1)];
    }
    if(forecastLayer!=Sky)return nil;
    auto c=g.sky[k];
    NSString *body=c.cloud>.32?@"Thick cloud":c.cloud>.03?@"Cloud":@"Clear of low cloud";
    NSString *fog=c.fog>.60?@"    ·    Fog":c.fog>.04?@"    ·    Mist":@"";
    NSString *rain=c.rain>.01?[NSString stringWithFormat:@"%.1f mm/h at 120 m above ground",c.rain]:@"No rain at 120 m above ground";
    return [NSString stringWithFormat:@"%@%@    ·    %@",body,fog,rain];
}
-(void)scrollWheel:(NSEvent*)e{
    double speed=e.hasPreciseScrollingDeltas?.008:.13;
    [self zoom:exp(-speed*e.scrollingDeltaY) anchor:[self convertPoint:e.locationInWindow fromView:nil]];
}
-(void)magnifyWithEvent:(NSEvent*)e{[self zoom:exp(-e.magnification) anchor:[self convertPoint:e.locationInWindow fromView:nil]];}
-(void)mouseDown:(NSEvent*)e{
    _down=_previous=[self convertPoint:e.locationInWindow fromView:nil];_moved=false;
}
-(void)mouseDragged:(NSEvent*)e{
    NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
    if(!_moved&&std::hypot(p.x-_down.x,p.y-_down.y)<3.)return;
    _moved=true;_east-=(p.x-_previous.x)*_mpp;_north-=(p.y-_previous.y)*_mpp;_previous=p;
    [self clampView];
}
-(void)mouseUp:(NSEvent*)e{
    if(_moved||!self.addPoint)return;
    auto pos=[self position:_down];
    if(!(e.modifierFlags&NSEventModifierFlagOption)){
        for(int i=int(task.points.size())-1;i>=0;--i){
            auto& p=task.points[i];
            if(std::hypot(p.x-pos.x,p.y-pos.y)<12*_mpp){self.addPoint(p);return;}
        }
        for(auto& h:_hits)if(NSPointInRect(_down,h.first)){self.addPoint(entries[h.second].p);return;}
    }
    if(!_land->within(pos.x,pos.y))return;
    instrument::Site p{};p.x=pos.x;p.y=pos.y;
    int i=1;
    do{snprintf(p.code,sizeof p.code,"P%02d",i++);}
    while(std::any_of(task.points.begin(),task.points.end(),[&](const auto& q){return strcmp(p.code,q.code)==0;}));
    snprintf(p.name,sizeof p.name,"Map point %d",i-1);
    self.addPoint(p);
}
-(void)drawRect:(NSRect)dirty{
    using namespace planning;
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:self.bounds xRadius:10 yRadius:10]addClip];
    const double W=NSWidth(self.bounds),H=NSHeight(self.bounds);
    [rgb(0x142d3b) setFill];NSRectFill(self.bounds);
    NSPoint sw=[self screenX:RangeGrid::west y:RangeGrid::south];
    NSRect area=NSMakeRect(sw.x,sw.y,108000./_mpp,60400./_mpp);
    [_base drawInRect:area fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1.];
    [rgb(0x071c26,wash?.28:.14) setFill];NSRectFillUsingOperation(self.bounds,NSCompositingOperationSourceOver);
    if(wash){
        [wash drawInRect:area fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1.];
        if(forecast&&forecastLayer==outlook::Climb&&_mpp<40.){
            // On a local view, resolve the actual cores behind the broad
            // areas. Outline weakening centres, fill well-fed ones.
            double opacity=fronts::fade((40.-_mpp)/17.);
            for(auto& c:forecast->cores){
                if(c.lift<1.05)continue;
                auto p=[self screenX:c.x y:c.y];
                if(!NSPointInRect(p,self.bounds))continue;
                double r=2.+std::min(3.,.73*c.lift);
                dot(p,r+1.,rgb(0x081c23,.86*opacity));
                dot(p,r,rgb(c.lift>2.?0xffed9a:0xff9c44,opacity));
                if(c.remaining<30.)dot(p,r-1.,rgb(0x162f3c,opacity));
            }
        }
        if(fronts::at(air,horizon).pattern==fronts::SeaBreeze&&forecastLayer!=outlook::Slope){
            auto path=[NSBezierPath bezierPath];
            bool connected=false;
            for(double x=RangeGrid::west;x<=RangeGrid::east;x+=300.){
                double y=fronts::front(fronts::at(air,horizon),x,horizon);
                if(!_land->within(x,y)){connected=false;continue;}
                auto q=[self screenX:x y:y];
                if(connected)[path lineToPoint:q];else [path moveToPoint:q];
                connected=true;
            }
            [rgb(0x061723,.75) setStroke];path.lineWidth=3.5;[path stroke];
            CGFloat dash[]={7.,3.};[path setLineDash:dash count:2 phase:0.];
            [rgb(0x50f0d0) setStroke];path.lineWidth=2.;[path stroke];
        }
    }
    auto ink=rgb(0x081922),pale=rgb(0xe4f1f0),accent=deck::amber(),mint=deck::mint();
    auto destination=[&](const Site& s){return [self screenX:s.x y:s.y];};
    auto rect=[](NSPoint z,double w){return NSMakeRect(z.x-w,z.y-w,2*w,2*w);};
    auto chip=[](NSRect r,NSColor* c){[c setFill];[[NSBezierPath bezierPathWithRoundedRect:r xRadius:4 yRadius:4] fill];};
    auto& route=task.points;
    std::vector<NSRect> used={NSMakeRect(7,6,114,31),NSMakeRect(W-37,H-61,32,55)};
    if(forecastLayer!=outlook::Terrain&&_mpp>188.){
        // Use only the empty area above the eastern end of the Downs.
        // The panel disappears on zoom so it never hides a turnpoint.
        double x=W-330.;
        auto box=NSMakeRect(x,H-55.,286.,47.);
        used.push_back(box);chip(box,rgb(0x081e29,.9));
        int d,m,t=flightday::clock(air.ordinal?air.ordinal:100,air.epoch+horizon,d,m);
        NSString *time=[NSString stringWithFormat:@"%02d:%02d UTC",t/3600,t/60%60];
        bool sea=fronts::at(air,horizon).pattern==fronts::SeaBreeze&&forecastLayer!=outlook::Slope;
        NSString *caption=[NSString stringWithFormat:@"%@    ·    %03d°  %.0f kt%@",time,(int(lround(air.from*180./M_PI))+720)%360,air.speed*3600./1852.,sea?@"    ·    Sea front":@""];
        label(caption,{x+12,H-29},12.,sea?mint:pale,false,NSFontWeightSemibold);
        auto key=[&](int offset,int tint,NSString *word){
            dot({x+offset,H-41},4.,rgb(tint));label(word,{x+offset+9,H-48},11.,pale);
        };
        if(!wash)label(@"Calculating…",{x+12,H-48},11.,mint);
        else if(forecastLayer==outlook::Slope){
            key(16,0xffb247,@"Lift");key(70,0x50c7ff,@"Sink");label(@"120 m above ground",{x+142,H-48},11.,pale);
        }else if(forecastLayer==outlook::Climb){
            key(16,0xff962e,@"Lift");key(70,0xffef86,@"Stronger");label(@"2,000 ft MSL",{x+177,H-48},11.,pale);
        }else{
            key(16,0xf4f6f8,@"Cloud");key(84,0xd8c0fc,@"Fog");key(143,0x36b9fa,@"Rain");key(207,0xff965e,@"Heavy");
        }
    }
    NSPoint aircraft=[self screenX:aircraftX y:aircraftY];
    used.push_back(rect(aircraft,12));
    for(size_t i=0;i<route.size();i++){
        auto b=destination(route[i]);used.push_back(rect(b,12));
        if(i){
            auto a=destination(route[i-1]);
            stroke(a,b,rgb(0x0d1a25,.79),5.);stroke(a,b,accent,2.5);
            double dx=b.x-a.x,dy=b.y-a.y,len=std::hypot(dx,dy);
            if(len>62){
                NSPoint m=NSMakePoint(a.x+dx*.56,a.y+dy*.56);
                for(double sign:{-1.,1.})stroke(m,{m.x-(8*dx+sign*5*dy)/len,m.y-(8*dy-sign*5*dx)/len},accent,2.4);
            }
        }
    }
    _hits.clear();
    // Give BGA codes a distinct diamond. Avoid collisions with route
    // numbers, reserve room for coastal towns, then fill in local names.
    auto allowed=[&](NSRect box){
        if(!NSContainsRect(NSInsetRect(self.bounds,2,2),box))return false;
        for(auto r:used)if(NSIntersectsRect(r,box))return false;
        return true;
    };
    for(int pass=-1;pass<4;pass++)for(size_t i=0;i<entries.size();i++){
        auto& entry=entries[i];if(!show(entry,filter))continue;
        auto& p=entry.p;
        bool tp=entry.type==bga||entry.type==personal;
        bool airport=entry.type==planning::airfield;
        int priority=airport?-1:tp?0:entry.pop>=18000?1:entry.type==planning::ridge?2:3;
        if(priority!=pass)continue;
        if(wash&&_mpp>70.&&priority>=2)continue;
        if(priority==3&&_mpp>95&&entry.pop<3000)continue;
        if(priority==3&&_mpp>50&&entry.pop<1000&&entry.type!=hill)continue;
        if(priority==3&&_mpp>28&&entry.pop==0&&entry.type!=hill)continue;
        auto u=destination(p);
        if(!NSPointInRect(u,self.bounds))continue;
        NSRect marker=rect(u,airport?6.:tp?4.5:2.);
        if(!allowed(marker))continue;
        if(airport){
            dot(u,6,ink);dot(u,4.5,accent);
            auto runway=[NSBezierPath bezierPath];
            double hdg=strcmp(p.code,"PARHAM")==0?39.:strcmp(p.code,"RINGMER")==0?62.:
                strcmp(p.code,"EGKC")==0?36.:strcmp(p.code,"EGVO")==0?92.:
                strcmp(p.code,"EGHR")==0?138.:strcmp(p.code,"EGKA")==0?20.:84.67;
            NSPoint axis=NSMakePoint(3.5*sin(hdg*M_PI/180.),3.5*cos(hdg*M_PI/180.));
            [runway moveToPoint:{u.x-axis.x,u.y-axis.y}];[runway lineToPoint:{u.x+axis.x,u.y+axis.y}];
            [ink setStroke];runway.lineWidth=1.9;[runway stroke];
        }else if(tp){
            auto path=[NSBezierPath bezierPath];
            [path moveToPoint:{u.x,u.y+4.}];[path lineToPoint:{u.x+4.,u.y}];
            [path lineToPoint:{u.x,u.y-4.}];[path lineToPoint:{u.x-4.,u.y}];[path closePath];
            [ink setStroke];path.lineWidth=2;[path stroke];[mint setFill];[path fill];
        }else{
            dot(u,3.5,ink);dot(u,2.3,entry.type==planning::ridge?accent:pale);
        }
        _hits.emplace_back(rect(u,7.),int(i));used.push_back(marker);
        NSString *title=airport?[[name(p) componentsSeparatedByString:@" "] firstObject]:(tp&&_mpp>37?code(p):name(p));
        double size=tp?10.5:entry.pop>=18000?12.:10.8;
        auto font=[NSFont systemFontOfSize:size weight:NSFontWeightMedium];
        double width=ceil([title sizeWithAttributes:@{NSFontAttributeName:font}].width)+8.;
        for(int a=0;a<4;a++){
            NSRect r=NSMakeRect(a==0?u.x+7.:a==1?u.x-width-7.:u.x-.5*width,a==2?u.y+6.:a==3?u.y-22.:u.y-8.,width,16.);
            if(!allowed(r))continue;
            used.push_back(NSInsetRect(r,-2,-2));_hits.emplace_back(r,int(i));
            chip(r,rgb(0x0a1b26,tp?.77:.56));
            label(title,{NSMidX(r),r.origin.y+1.},size,airport?accent:tp?mint:pale,true);break;
        }
    }
    // A ring is the 500 m turn sector. The numbered badge stays legible
    // at regional scales, where the ring itself is smaller than a pixel.
    for(size_t i=0;i<route.size();i++){
        bool sel=int(i)==selected;
        auto p=destination(route[i]);if(!NSPointInRect(p,self.bounds))continue;
        if(Task::radius/_mpp>12.){
            auto path=[NSBezierPath bezierPathWithOvalInRect:rect(p,Task::radius/_mpp)];
            [rgb(0xffcc78,.09) setFill];[path fill];[accent setStroke];path.lineWidth=1.3;[path stroke];
        }
        if(i&&Task::distance(route.front(),route[i])<2.)continue;
        dot(p,12.,ink);dot(p,10.,sel?NSColor.whiteColor:accent);
        label([NSString stringWithFormat:@"%zu",i+1],{p.x,p.y-7},11.5,ink,true,NSFontWeightBold);
    }
    if(NSPointInRect(aircraft,self.bounds)){
        auto local=[&](double l,double f){return NSMakePoint(aircraft.x+l*cos(bearing)+f*sin(bearing),aircraft.y+f*cos(bearing)-l*sin(bearing));};
        for(bool bg:{true,false}){
            double w=bg?4.2:2.2;auto c=bg?ink:NSColor.whiteColor;
            stroke(local(-11,2),local(11,2),c,w);stroke(local(0,-8),local(0,7),c,w);stroke(local(-4,-7),local(4,-7),c,w);
        }
    }
    chip(NSMakeRect(9,8,104,24),rgb(0x091923,.89));
    double length=500.;for(double m:{1000.,2000.,5000.,10000.,20000.})if(m/_mpp<56)length=m;
    stroke({17,19},{17+length/_mpp,19},pale,1.7);
    for(double x:{17.,17.+length/_mpp})stroke({x,16},{x,23},pale,1.2);
    label(length<1000?@"500 m":[NSString stringWithFormat:@"%.0f km",length*.001],{88,13},10,pale,true);
    chip(NSMakeRect(W-35,H-52,25,44),rgb(0x091923,.82));
    label(@"N",{W-22.5,H-27},12,pale,true,NSFontWeightBold);
    stroke({W-22.5,H-45},{W-22.5,H-29},pale,1.6);
    for(double d:{-1.,1.})stroke({W-22.5,H-28},{W-22.5+4.*d,H-36},pale,1.6);
    [NSGraphicsContext restoreGraphicsState];
}
@end
