#pragma once
#include "FlightSheet.hpp"
#include "Overlay.h"
#include "FlightDay.hpp"
#include "GrobCommands.hpp"

// A choice belongs to a new flight. Closing the window restores the
// existing flight and track, without changing even the selected fuel.
namespace airframeDesk {
inline Weather familiar(){
    Weather w;w.day=soaring::Fair;w.from=265.*grob::rad;w.speed=3.8;w.seed=17;
    w.turbulence=.22;w.moisture=-.00031;w.fieldSources=2;
    w.ordinal=161;w.epoch=3600.;return w;
}
inline double cross(const Weather& w){return w.speed*std::sin(w.from-airdrome::line::plan(w).bearing());}
inline bool freshLasham(const Session& s){
    return s.setup.active&&(s.aircraft.onStrip(s.setup.release)||s.setup.release.tow.destination!=towing::None);
}
inline NSString* startName(const Session& s){
    if(freshLasham(s))return @"Over Lasham";
    if(s.setup.active)return [NSString stringWithUTF8String:s.setup.name.c_str()];
    if(isSurvey(s.route))return [NSString stringWithUTF8String:surveys[s.route-surveyFirst].name];
    return s.route<7?@[@"Chanctonbury east",@"Home ridge west",@"Three bowls",@"Steyning high",@"High release",@"High release",@"Crest pass"][std::max(s.route,0)]:@"Current release";
}
}
@interface SDAircraftDesk:NSView
-(instancetype)initWithFlight:(const Session&)s initial:(int)pick;
-(int)choice;
-(grob::Load)payload;
-(BOOL)useCurrentWeather;
-(void)setAcceptButton:(NSButton*)button;
@end
@implementation SDAircraftDesk {
    NSSegmentedControl *_types,*_crew,*_air;
    NSPopUpButton *_start,*_sailStart;
    NSImageView *_photo;
    NSSlider *_fuel;
    NSTextField *_model,*_detail,*_kind,*_status,*_fuelRead,*_mass,*_runway,*_hint,*_place,*_loadHeading;
    NSButton *_accept;
    NSString *_site;
    NSArray<NSView*> *_onlyGrob;
    Weather _weather;
    BOOL _advanced;
}
-(instancetype)initWithFlight:(const Session&)s initial:(int)pick{
    if(!(self=[super initWithFrame:NSMakeRect(0,0,818,426)]))return nil;
    _weather=s.air;_advanced=s.advanced;_site=airframeDesk::startName(s);
    auto segment=[&](NSArray<NSString*>* names,double x,double y,double w){
        auto view=[NSSegmentedControl segmentedControlWithLabels:names trackingMode:NSSegmentSwitchTrackingSelectOne
          target:self action:@selector(refresh:)];
        view.frame=NSMakeRect(x,y,w,31);
        view.segmentDistribution=NSSegmentDistributionFillEqually;
        view.selectedSegment=0;
        [self addSubview:view];return view;
    };
    _types=segment(@[@"LAK-17B FES    ·    G-LAKB",@"Grob G 109 B    ·    G-CHIG"],0,389,818);
    _types.selectedSegment=(pick==uiHangar?s.f.isGrob():pick!=uiSailplane)?1:0;
    [_types setAccessibilityLabel:@"Aircraft"];
    _photo=[[NSImageView alloc]initWithFrame:NSMakeRect(0,132,422,237)];
    _photo.wantsLayer=YES;_photo.layer.cornerRadius=11;_photo.layer.masksToBounds=YES;
    _photo.layer.backgroundColor=[deck::mint() colorWithAlphaComponent:.05].CGColor;
    _photo.imageScaling=NSImageScaleProportionallyUpOrDown;
    [self addSubview:_photo];
    _kind=deck::label(self,@"",1,102,411,11.5,deck::mint(),NSFontWeightSemibold);
    _model=deck::label(self,@"",0,68,421,24,nil,NSFontWeightSemibold);
    _detail=deck::label(self,@"",1,46,413,13.5,NSColor.secondaryLabelColor);
    _status=deck::label(self,_advanced?@"A new flight replaces your current track.":@"Starts paused. Press Return when you’re ready.",1,9,424,13,
                        _advanced?deck::amber():NSColor.secondaryLabelColor,NSFontWeightMedium);
    deck::label(self,@"Start",451,350,360,15,nil,NSFontWeightSemibold);
    auto menu=[&](NSArray<NSString*>* data){
        NSPopUpButton *p=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(447,313,372,30) pullsDown:NO];
        [p addItemsWithTitles:data];p.target=self;p.action=@selector(refresh:);
        [p setAccessibilityLabel:@"Departure"];[self addSubview:p];return p;
    };
    _start=menu(@[@"Lasham   ·   Warm engine on the runway",@"Lasham   ·   Cold start, brake set",
                  @"Airborne   ·   Powered cruise",@"Airborne   ·   Propeller feathered"]);
    _sailStart=menu(@[@"Airborne   ·   Current release",@"Lasham   ·   Local aerotow",@"Lasham   ·   Tow south"]);
    if(pick==uiGrobParked)[_start selectItemAtIndex:1];
    else if(pick==uiGrobCruise)[_start selectItemAtIndex:2];
    else if(pick==uiGrobSail)[_start selectItemAtIndex:3];
    else if(s.f.isGrob()&&pick==uiHangar){
        auto mode=s.f.tourer.origin;
        [_start selectItemAtIndex:mode==grob::Start::Parked?1:mode==grob::Start::Runway?0:mode==grob::Start::Cruise?2:3];
    }
    _place=deck::label(self,@"",451,278,360,15,deck::mint(),NSFontWeightMedium);
    _air=segment(@[@"Light westerly",@"Current weather"],448,272,370);
    [_air setAccessibilityLabel:@"Runway weather"];
    _air.selectedSegment=pick==uiHangar&&s.aircraft.onStrip(s.f)?1:0;
    _runway=deck::label(self,@"",451,245,362,13.5,NSColor.secondaryLabelColor,NSFontWeightMedium);
    auto first=self.subviews.count;
    deck::rule(self,NSMakeRect(451,236,363,1));
    _loadHeading=deck::label(self,@"Occupants and fuel",451,201,355,15,nil,NSFontWeightSemibold);
    _crew=segment(@[@"Solo   ·   85 kg",@"Two up   ·   160 kg"],448,165,370);
    [_crew setAccessibilityLabel:@"Occupants"];
    _crew.selectedSegment=s.aircraft.payload.two()?1:0;
    deck::label(self,@"Usable fuel",451,132,105,13,NSColor.secondaryLabelColor);
    _fuel=[NSSlider sliderWithValue:s.aircraft.payload.litres minValue:0 maxValue:grob::usable target:self action:@selector(refresh:)];
    _fuel.frame=NSMakeRect(543,130,205,26);[_fuel setAccessibilityLabel:@"Usable fuel in litres"];[self addSubview:_fuel];
    _fuelRead=deck::label(self,@"",751,132,62,14,nil,NSFontWeightSemibold);_fuelRead.alignment=NSTextAlignmentRight;
    _mass=deck::label(self,@"",451,104,370,13.5,deck::mint(),NSFontWeightMedium);
    _onlyGrob=[self.subviews subarrayWithRange:NSMakeRange(first,self.subviews.count-first)];
    _hint=[NSTextField wrappingLabelWithString:@""];
    _hint.font=[NSFont systemFontOfSize:13.5];_hint.textColor=NSColor.secondaryLabelColor;
    [self addSubview:_hint];[self refresh:_types];return self;
}
-(int)choice{
    if(!_types.selectedSegment)return _sailStart.indexOfSelectedItem==1?uiLashamLocal:
        _sailStart.indexOfSelectedItem==2?uiLashamDowns:uiSailplane;
    constexpr int options[]={uiGrobStart,uiGrobParked,uiGrobCruise,uiGrobSail};
    return options[std::clamp(int(_start.indexOfSelectedItem),0,3)];
}
-(grob::Load)payload{return grob::Load{_crew.selectedSegment?160.:85.,std::round(_fuel.doubleValue)};}
-(BOOL)useCurrentWeather{return _air.selectedSegment!=0;}
-(void)setAcceptButton:(NSButton*)button{_accept=button;[self refresh:button];}
-(void)refresh:(id)sender{
    bool motor=_types.selectedSegment==1;
    _start.hidden=!motor;_sailStart.hidden=motor;
    bool ground=motor?_start.indexOfSelectedItem<2:_sailStart.indexOfSelectedItem!=0;
    for(NSView* part in _onlyGrob)part.hidden=!motor;
    _air.hidden=!motor||!ground;_place.hidden=!_air.hidden;
    _place.stringValue=ground?@"Lasham   ·   EGHL":_site;
    const auto payload=[self payload];
    _fuelRead.stringValue=[NSString stringWithFormat:@"%.0f L",payload.litres];
    _mass.stringValue=[NSString stringWithFormat:@"%.1f / 850 kg      ·      CG %.0f mm     ·     %.1f m span",
           payload.mass(),1000*payload.arm(),grob::span];
    _mass.textColor=payload.valid()?deck::mint():deck::amber();
    bool dry=payload.litres==0.&&self.choice!=uiGrobSail&&self.choice!=uiGrobParked;
    _accept.enabled=!motor||(payload.valid()&&!dry);
    _accept.title=_advanced?@"Replace flight":@"Use aircraft";
    if(sender==_types||!_photo.image){
        auto path=[NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:motor?@"Tourer.jpg":@"Sailplane.jpg"];
        _photo.image=[[NSImage alloc]initWithContentsOfFile:path];
        [_photo setAccessibilityLabel:motor?@"G-CHIG in flight":@"G-LAKB in flight"];
    }
    _kind.stringValue=motor?@"TOURING MOTOR GLIDER    /    G-CHIG":@"SELF-SUSTAINING SAILPLANE    /    G-LAKB";
    _model.stringValue=motor?@"Grob G 109 B":@"LAK-17B FES";
    _detail.stringValue=motor?@"Two seats    ·    70 kW piston engine    ·    Fixed gear":@"Single seat    ·    18 m span    ·    Electric sustainer";
    _hint.frame=NSMakeRect(451,motor?3:34,361,motor?88:176);
    _hint.textColor=NSColor.secondaryLabelColor;_runway.textColor=NSColor.secondaryLabelColor;
    if(!motor){
        _runway.stringValue=ground?@"Robin DR400/180R":@"Current flight conditions";
        _hint.stringValue=ground?@"Centre the controls to follow the tug. Press Shift J to release.":@"Use A and Z to select the flaps and G for the retractable wheel. E opens the electric sustainer controls.\n\nUse Flight setup to choose the airfield or release position and weather.";
        return;
    }
    if(ground){
        Weather w=[self useCurrentWeather]?_weather:airframeDesk::familiar();
        auto plan=airdrome::line::plan(w);double cross=airframeDesk::cross(w);
        _runway.stringValue=[NSString stringWithFormat:@"Runway %02d    ·    %.1f kt crosswind    ·    Lasham",plan.number(),british::knots(fabs(cross))];
        if(fabs(cross)>20./3.6)_runway.textColor=deck::amber();
    }else _runway.stringValue=@"Uses the current release and weather";
    NSString *note;
    switch(self.choice){
    case uiGrobParked:note=@"K starts the engine. Release the parking brake with Shift B. Hold ] for power and G for the wheel brakes.";break;
    case uiGrobStart:note=@"Hold ] for take-off power. Centre the controls for assistance or use F to fly manually. E opens engine controls.";break;
    case uiGrobCruise:note=@"Already in cruise. Hold [ or ] for power. Use K to stop and feather the propeller, then use K again for a restart.";break;
    default:note=@"Engine off, propeller feathered. The computer shows glide-only range. K starts the engine. E opens engine controls.";break;
    }
    if(!payload.valid()){note=@"Over the weight limit. Reduce fuel to 83 litres or less with two occupants.";_hint.textColor=deck::amber();}
    else if(dry){note=@"Add usable fuel for a running engine.";_hint.textColor=deck::amber();}
    else if(ground&&[self useCurrentWeather]&&fabs(airframeDesk::cross(_weather))>20./3.6){
        note=@"Crosswind exceeds the simulator’s 10.8 kt reference. Use Light westerly for a gentler first take-off.";
        _hint.textColor=deck::amber();
    }
    _hint.stringValue=note;
}
@end
