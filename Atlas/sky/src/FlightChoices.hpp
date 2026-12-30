#pragma once
#include "FlightSheet.hpp"
#include "Overlay.h"
#include "SoaringDays.hpp"
namespace deck {
struct Pick {int action;const char *title,*note,*preview;};
inline std::vector<Pick> catalogue(int group){
    switch(group){
    case 0:return {
        {uiFlyFair,"April over the Downs","Find a climb under broken cumulus over Chanctonbury. Use Shift H for a guide to the lift.","Local"},
        {uiGrobStart,"G-CHIG · Touring motor glider","Choose crew, fuel and starting conditions for the Grob G 109 B. Take off at Lasham or join a flight in the air.","Tourer"},
        {uiLashamLocal,"Lasham · Local aerotow","A Robin DR400 takes you towards a working thermal. Keep the stick centred for assistance and pull Shift J to release.","Tow"},
        {uiLashamDowns,"Lasham · Southbound","A longer aerotow towards Butser Hill in April. Release on Shift J for the glide to the South Downs.","Lasham"},
        {uiShower,"Sunlit shower","Fly east in June with the sun behind you. Watch the bow in the rain and the water on the canopy.","Shower"},
        {uiSunset,"Into the sun","Track west below the late afternoon sun as long shadows fall across the ridge.","Sunset"},
        {uiGlory,"Above the cloud","Look down towards your shadow on the cloud top. Press 0 to return to the cockpit.","Glory"},
        {uiFlySingle,"Catch a thermal","Practise centring a single cell. Try the first turn by sound, then use Shift H to check your line.","Thermal"}};
    case 1:return {
        {uiRouteFirst,"Chanctonbury east","Join the home ridge flying east, just west of the Ring.","Local"},
        {uiRouteFirst+1,"Home ridge west","A lower westbound release over the home slope.","Valley"},
        {uiRouteFirst+2,"Three bowls","Follow the short succession of bowls towards Steyning.","Local"},
        {uiRouteFirst+3,"Steyning high","Begin higher up for a broader view of the valley and ridge.","Ridge"},
        {uiRouteFirst+6,"Crest pass","A low westbound pass by Chanctonbury Ring.","Valley"},
        {uiRouteFirst+4,"5,000 ft at 54 kt","A still-air release for exploring the glide and handling.","Glory"},
        {uiRouteFirst+5,"5,000 ft at 100 kt","A fast high release in still air. Listen to the airflow as you slow down.","Glory"}};
    case 2:return {
        {uiRouteFirst+7,"Butser Hill","Start at the western end of the Downs and head east towards Harting.","Ridge"},
        {uiRouteFirst+8,"Harting","Follow the folds of the escarpment east towards Duncton.","Ridge"},
        {uiRouteFirst+9,"Duncton","Head east from the wooded slopes above the Rother valley.","Ridge"},
        {uiRouteFirst+10,"Devil’s Dyke","An eastbound run along the scarp above the Weald.","Ridge"},
        {uiRouteFirst+11,"Ditchling","Follow the eastern ridge towards the Ouse valley.","Ridge"},
        {uiRouteFirst+12,"Firle Beacon","Start on the open chalk ridge above Firle.","Ridge"},
        {uiRouteFirst+13,"Eastbourne","Start near the coast and fly back towards Firle Beacon.","Ridge"}};
    case 3:return {
        {uiGrass,"Grass pasture","Begin on a short final with the wheel down. Adjust the airbrakes in steps and hold B on rollout.","Grass"},
        {uiShortCrop,"Low crop","Start with the gear down over a field of short crops. Expect a quicker stop than on grass.","LowCrop"},
        {uiPloughed,"Ploughed field","A rougher rollout across the furrows. Keep the wings clear of the margins as speed falls away.","Ploughed"}};
    case 4:return {
        {uiAirFirst,"North-north-east","Ridge wind from the north-north-east at about 16 kt.","Ridge"},
        {uiAirFirst+1,"North-east","Explore how a north-easterly wind changes the useful face of each spur.","Valley"},
        {uiAirFirst+2,"North-west","Try the opposite end of the bowls with a north-westerly wind.","Valley"},
        {uiAirFirst+3,"Still air","An undisturbed descent without ridge lift or convection.","Local"},
        {uiAirFirst+4,"Ridge and thermals","A light breeze with repeating practice thermals.","Thermal"},
        {uiAirFirst+6,"Blue thermals","Search for lift on a dry day with few visible cloud clues.","Local"},
        {uiAirFirst+8,"Wind shear","Explore the changing drift and lift with height in a stronger wind.","Ridge"}};
    case 5:{
        std::vector<Pick> list;
        for(int i=0;i<outings::Count;i++){
            const auto& c=outings::cards[i];list.push_back({uiDayFirst+i,c.name,c.detail,c.image});
        }
        return list;
    }
    case 6:return {
        {uiOpenLab,"Explore the weather","Move across the map, change the time and inspect the lift. Fly a temporary flight at the probe.","Thermal"},
        {uiScenery,"Scenery tour","Browse the landscape with the arrow keys. Space holds the view and Esc takes you back.","Ridge"},
        {uiWatch,"Chanctonbury Ring","Watch a recorded pass over the Ring from the pilot’s seat.","Valley"},
        {uiThermal,"Thermal turn","Watch the pilot centre a climb, or take control from the replay bar.","Thermal"},
        {uiPilot,"Pilot and controls","Follow the pilot’s use of the pedals, stick, release and airbrakes.","Local"},
        {uiReplay,"Replay your flight","Review the last two minutes of your flight. The replay bar lets you take control at an earlier point.","Local"},
        {uiFlightTests,"More demonstrations…","Browse six short manoeuvres, from slow flight to a high-speed dive.","Glory"}};
    default:return {
        {uiSlow,"Slow flight","Watch the changes in pitch and airflow on a slow approach to the stall.","Local"},
        {uiBreak,"Nose drop","See the nose drop and recovery from an external viewpoint.","Ridge"},
        {uiRudder,"Full rudder","Follow the effect of a full pedal input on the flight path.","Local"},
        {uiLoop,"Loop","Watch a complete loop in still air.","Glory"},
        {uiConfig,"Gear and airbrakes","Compare the effect of the gear and airbrakes on the glide.","Grass"},
        {uiDive,"High-speed dive","Watch the fast descent at half speed.","Glory"}};
    }
}
}
@interface SDChoiceRow : NSButton
@property BOOL selected;
@end
@implementation SDChoiceRow
-(void)drawRect:(NSRect)dirty{
    NSRect b=NSInsetRect(self.bounds,0,2);
    auto tone=self.highlighted?.22:_selected?.14:.05;
    [(_selected?[deck::mint() colorWithAlphaComponent:tone]:[NSColor colorWithWhite:1 alpha:tone])setFill];
    [[NSBezierPath bezierPathWithRoundedRect:b xRadius:7 yRadius:7]fill];
    NSColor *ink=_selected?deck::mint():NSColor.labelColor;
    double y=(NSHeight(b)-14.)*.5;
    [self.title drawAtPoint:NSMakePoint(14,y) withAttributes:@{NSFontAttributeName:[NSFont systemFontOfSize:14 weight:NSFontWeightMedium],NSForegroundColorAttributeName:ink}];
    [(_selected?@"✓":@"›") drawAtPoint:NSMakePoint(NSWidth(b)-29,y-2) withAttributes:@{NSFontAttributeName:[NSFont systemFontOfSize:16 weight:NSFontWeightSemibold],NSForegroundColorAttributeName:ink}];
}
@end
@interface SDFlightChoices : NSView
@property(nonatomic,weak) NSButton *acceptButton;
@property(nonatomic,readonly) NSInteger choice;
-(instancetype)initWithGroup:(NSInteger)group advanced:(BOOL)advanced assets:(NSString*)path;
@end
@implementation SDFlightChoices {
    NSSegmentedControl *_groups;
    NSImageView *_picture;
    NSTextField *_name,*_note,*_warning;
    NSMutableArray<SDChoiceRow*> *_rows;
    NSString *_path;
    bool _advanced;
    NSInteger _page,_selected;
    std::vector<deck::Pick> _choices;
}
-(instancetype)initWithGroup:(NSInteger)group advanced:(BOOL)advanced assets:(NSString*)path{
    if(!(self=[super initWithFrame:NSMakeRect(0,0,818,425)]))return nil;
    _path=path;_advanced=advanced;
    _groups=[NSSegmentedControl segmentedControlWithLabels:@[@"Featured",@"Local flights",@"Ridge",@"Landings",@"Wind",@"Flying days",@"Explore"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(group:)];
    _groups.frame=NSMakeRect(0,382,818,31);_groups.segmentDistribution=NSSegmentDistributionFillEqually;
    [self addSubview:_groups];_groups.selectedSegment=group;
    _picture=[[NSImageView alloc]initWithFrame:NSMakeRect(0,146,407,218)];
    _picture.wantsLayer=YES;_picture.layer.cornerRadius=10;_picture.layer.masksToBounds=YES;
    _picture.layer.backgroundColor=[deck::mint() colorWithAlphaComponent:.10].CGColor;
    _picture.imageScaling=NSImageScaleProportionallyUpOrDown;[self addSubview:_picture];
    _name=deck::label(self,@"",0,100,410,22,nil,NSFontWeightSemibold);
    _note=[NSTextField wrappingLabelWithString:@""];
    _note.frame=NSMakeRect(0,30,406,65);_note.font=[NSFont systemFontOfSize:14];_note.textColor=NSColor.secondaryLabelColor;
    [self addSubview:_note];
    _warning=deck::label(self,@"",0,7,811,12.5,deck::amber(),NSFontWeightMedium);
    _rows=[NSMutableArray array];
    for(int j=0;j<8;j++){
        SDChoiceRow *row=[[SDChoiceRow alloc]initWithFrame:NSMakeRect(430,324-41*j,388,41)];
        row.tag=j;row.target=self;row.action=@selector(pick:);row.bordered=NO;
        [row setButtonType:NSButtonTypeMomentaryPushIn];
        [self addSubview:row];[_rows addObject:row];
    }
    [self group:nil];return self;
}
-(void)setAcceptButton:(NSButton*)button{_acceptButton=button;[self update];}
-(NSInteger)choice{return _choices.at(_selected).action;}
-(void)update{
    const auto& p=_choices.at(_selected);
    for(NSUInteger i=0;i<_rows.count;i++){
        auto row=_rows[i];row.hidden=i>=_choices.size();
        if(row.hidden)continue;
        double pitch=_choices.size()>7?41.:47.;
        row.frame=NSMakeRect(430,365-pitch*(i+1),388,pitch);
        row.selected=int(i)==_selected;
        row.title=@(_choices[i].title);row.enabled=_choices[i].action!=uiReplay||_advanced;
        row.alphaValue=row.enabled?1.:.4;row.needsDisplay=YES;
        [row setAccessibilityLabel:row.title];
    }
    NSString *file=[@((const char*)p.preview) stringByAppendingPathExtension:@"png"];
    NSString* path=p.action==uiGrobStart?[_path.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"Tourer.jpg"]:
        [_path stringByAppendingPathComponent:file];
    _picture.image=[[NSImage alloc]initWithContentsOfFile:path];
    _name.stringValue=@(p.title);_note.stringValue=@(p.note);
    _warning.stringValue=_page>=6?@"Your current flight stays paused while you explore.":
        _advanced?@"Starting this flight replaces your current flight and track.":@"Choose a flight, then start when you’re ready.";
    _acceptButton.title=_page>=6?(p.action==uiScenery||p.action==uiOpenLab?@"Explore":@"Watch flight"):
        p.action==uiRestart?@"Restart flight":_advanced?@"Replace flight":@"Start flight";
    if(p.action==uiFlightTests)_acceptButton.title=@"More flights";
    if(p.action==uiGrobStart){
        _acceptButton.title=@"Choose aircraft…";
        _warning.stringValue=@"Review your load and starting position before the flight begins.";
    }
    _acceptButton.enabled=p.action!=uiReplay||_advanced;
}
-(void)group:(id)sender{
    _page=_groups.selectedSegment;_selected=0;_choices=deck::catalogue(int(_page));[self update];
}
-(void)pick:(NSButton*)row{
    _selected=row.tag;
    if(self.choice==uiFlightTests){_groups.selectedSegment=-1;_page=7;_selected=0;_choices=deck::catalogue(7);}
    [self update];
}
@end
