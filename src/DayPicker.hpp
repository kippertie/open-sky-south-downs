#pragma once
#include "FlightDay.hpp"
#include "FlightSheet.hpp"
@interface SDSunTrack : NSView
@property(nonatomic) int ordinal,minute;
@end
@implementation SDSunTrack
-(void)drawRect:(NSRect)dirty{
    double w=NSWidth(self.bounds),h=NSHeight(self.bounds);
    auto x=[&](int t){return 9.+(w-18.)*t/1440.;};
    auto y=[&](int t){
        double elevation=soaring::sunlight(_ordinal,60.*t-43200.).elevation();
        return 11.+(h-20.)*std::max(0.,elevation)/68.;
    };
    [[NSColor colorWithWhite:1 alpha:.055] setFill];
    [[NSBezierPath bezierPathWithRoundedRect:self.bounds xRadius:7 yRadius:7] fill];
    NSBezierPath* curve=[NSBezierPath bezierPath];
    [curve moveToPoint:NSMakePoint(x(0),y(0))];
    for(int i=5;i<=1440;i+=5)[curve lineToPoint:NSMakePoint(x(i),y(i))];
    [NSColor.tertiaryLabelColor setStroke];
    for(int i=0;i<=1440;i+=360)[NSBezierPath strokeLineFromPoint:NSMakePoint(x(i),7) toPoint:NSMakePoint(x(i),h-7)];
    [deck::amber() setStroke];curve.lineWidth=1.6;[curve stroke];
    [deck::mint() setStroke];[NSBezierPath strokeLineFromPoint:NSMakePoint(x(_minute),7) toPoint:NSMakePoint(x(_minute),h-5)];
    [deck::mint() setFill];[[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x(_minute)-4,y(_minute)-4,8,8)] fill];
}
@end

@interface SDDayPicker : NSView
@property(nonatomic,copy) void (^onEdit)(void);
-(void)choose:(flightday::Start)day;
-(instancetype)initWithWeather:(const Weather&)weather;
-(void)setSingle:(BOOL)single;
-(flightday::Start)selection;
@end
@implementation SDDayPicker {
    NSPopUpButton *_month,*_day,*_hour,*_minute;
    NSSlider *_time;
    NSButton *_fixed;
    NSTextField *_sun,*_hint;
    SDSunTrack *_track;
    BOOL _single;
    int _lastFreeTime;
    double _seconds;
}
-(NSPopUpButton*)picker:(NSString*)name x:(double)x width:(double)width count:(int)count{
    auto p=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(x,170,width,26) pullsDown:NO];
    [p setAccessibilityLabel:name];p.target=self;p.action=@selector(refresh:);
    for(int i=0;i<count;i++)[p addItemWithTitle:[NSString stringWithFormat:@"%02d",i]];
    [self addSubview:p];return p;
}
-(instancetype)initWithWeather:(const Weather&)weather {
    if(!(self=[super initWithFrame:NSMakeRect(0,0,338,288)]))return nil;
    deck::label(self,@"Sun & season",0,264,328,16,nil,NSFontWeightSemibold);
    for(int i=0;i<4;i++){
        auto b=[NSButton buttonWithTitle:@[@"Spring",@"Summer",@"Autumn",@"Winter"][i] target:self action:@selector(season:)];
        b.frame=NSMakeRect(-5+i*85.,223,92,32);b.tag=i;
        auto day=flightday::seasons[i];
        Weather preview;day.apply(preview);b.toolTip=sdDate(preview);[self addSubview:b];
    }
    deck::label(self,@"Date",0,198,125,12,NSColor.secondaryLabelColor);
    deck::label(self,@"Start time  ·  UTC",200,198,138,12,NSColor.secondaryLabelColor);
    _day=[self picker:@"Day" x:-3 width:60 count:0];
    _month=[self picker:@"Month" x:57 width:126 count:0];[_month addItemsWithTitles:sdMonths()];
    _hour=[self picker:@"UTC hour" x:197 width:65 count:24];
    deck::label(self,@":",264,175,12,15);
    _minute=[self picker:@"UTC minute" x:275 width:65 count:60];
    _track=[[SDSunTrack alloc]initWithFrame:NSMakeRect(0,103,338,56)];[self addSubview:_track];
    _time=[NSSlider sliderWithValue:720 minValue:0 maxValue:1439 target:self action:@selector(refresh:)];
    [_time setAccessibilityLabel:@"Start time UTC in minutes"];_time.continuous=YES;
    _time.frame=NSMakeRect(0,77,338,24);[self addSubview:_time];
    _sun=deck::label(self,@"",0,57,338,13,deck::amber(),NSFontWeightMedium);
    _fixed=[NSButton checkboxWithTitle:@"Hold sun position during flight" target:self action:@selector(refresh:)];
    _fixed.frame=NSMakeRect(0,29,338,23);[self addSubview:_fixed];
    _hint=deck::label(self,@"",0,7,338,11.5,NSColor.secondaryLabelColor);
    [self choose:weather.ordinal?flightday::Start{weather.ordinal,weather.epoch,weather.holdSun}:flightday::spring];
    return self;
}
-(void)choose:(flightday::Start)day {
    int d,m,t=flightday::clock(day.ordinal,day.epoch,d,m);
    [_month selectItemAtIndex:m];[self days:d];
    _fixed.state=day.fixed?NSControlStateValueOn:NSControlStateValueOff;
    auto callback=self.onEdit;self.onEdit=nil;
    _seconds=t%60;_lastFreeTime=t/60;_time.integerValue=t/60;[self refresh:_time];
    _seconds=t%60;self.onEdit=callback;
}
-(void)days:(int)day{
    int days=soaring::monthLengths[_month.indexOfSelectedItem];
    if(days!=_day.numberOfItems){
        [_day removeAllItems];
        for(int i=1;i<=days;i++)[_day addItemWithTitle:[NSString stringWithFormat:@"%02d",i]];
    }
    [_day selectItemAtIndex:std::clamp(day,1,days)-1];
}
-(void)season:(NSButton*)b{[self choose:flightday::seasons[b.tag]];if(self.onEdit)self.onEdit();}
-(void)setSingle:(BOOL)single {
    if(_single==single)return;
    _single=single;
    if(single)_lastFreeTime=(int)_time.integerValue;
    else _time.integerValue=_lastFreeTime;
    [self refresh:_time];
}
-(flightday::Start)selection{
    int ord=flightday::date((int)_month.indexOfSelectedItem,(int)_day.indexOfSelectedItem+1);
    double epoch=(_time.integerValue-720)*60.+_seconds;
    if(_single)epoch=std::clamp(epoch,-300.,810.);
    return {ord,epoch,_fixed.state==NSControlStateValueOn};
}
-(void)refresh:(id)sender{
    if(sender==_month)[self days:int(_day.indexOfSelectedItem+1)];
    if(sender==_time||sender==_minute||sender==_hour)_seconds=0.;
    int t=sender==_time?int(lround(_time.doubleValue)):int(_hour.indexOfSelectedItem*60+_minute.indexOfSelectedItem);
    if(_single)t=std::clamp(t,715,733);
    _time.integerValue=t;[_hour selectItemAtIndex:t/60];[_minute selectItemAtIndex:t%60];
    auto start=[self selection];auto sun=soaring::sunlight(start.ordinal,start.epoch);
    _track.ordinal=start.ordinal;_track.minute=t;_track.needsDisplay=YES;
    _sun.stringValue=[NSString stringWithFormat:@"Sun   %+.1f° elevation      %03d° bearing",sun.elevation(),int(round(sun.azimuth()))%360];
    _hint.stringValue=_single?@"Single cell runs from 11:55 to 12:13 UTC.":
        sun.z<=0?@"Sun below the horizon. Night lighting is limited.":
        start.fixed?@"Clouds, lift and wind still evolve.":@"Sunlight advances with simulation time.";
    if(self.onEdit)self.onEdit();
}
@end
