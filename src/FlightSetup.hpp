#include "DayPicker.hpp"
#include "TowStart.hpp"
namespace deck {
struct ClubOption {const char *name;double x,y,hdg;};
inline constexpr ClubOption airfields[]={
    {"Lasham", -34220.,35580.,265.},{"Parham",5350.,6984.,39.},{"Ringmer",46089.,6049.,62.},
    {"Bognor Regis", -7412.,-6944.,36.},{"Odiham",-28085.,40865.,92.},
    {"Goodwood",-14579.,-626.,138.},{"Shoreham",17998.,-2612.,20.}};
#ifdef SOUTH_DOWNS_PILOT
static_assert(sizeof(airfields)/sizeof(*airfields)==instrument::baseCount-instrument::ridgeCount);
#endif
}
// Native controls edit a draft. Only Apply replaces the current flight.
@interface SDFlightSetup : NSView
#ifdef SOUTH_DOWNS_PILOT
@property(nonatomic,copy) void (^onPointsChanged)(void);
#endif
-(instancetype)initWithSession:(const Session&)s terrain:(const Land&)land;
-(void)applyTo:(Session&)s;
-(NSInteger)airfieldIndex;
@end

@implementation SDFlightSetup {
    NSPopUpButton *_location,*_weather,*_launch;
    NSArray<NSView*> *_airborne,*_frontRow,*_depthRow;
    NSTextField *_towDetail,*_runway,*_windNote;
    NSButton *_autoTow;
    NSSlider *_height,*_direction,*_speed,*_rough,*_heat,*_humidity,*_heading,*_airTemp,*_amount,*_front,*_depth;
    NSTextField *_clearance,*_limit,*_system,*_amountLabel;
    NSMutableDictionary<NSNumber*,NSTextField*> *_readouts;
#ifdef SOUTH_DOWNS_PILOT
    NSButton *_clear;
    NSTextField *_count;
#endif
    SDDayPicker *_daylight;
    NSButton *_gear;

    const Land *_land;
    Flight _original;
    std::string _originalName;
}
-(NSTextField*)caption:(NSString*)title x:(double)x y:(double)y width:(double)w {
    NSTextField *text=[NSTextField labelWithString:title];
    text.frame=NSMakeRect(x,y,w,19);
    text.font=[NSFont systemFontOfSize:13];
    [self addSubview:text];
    return text;
}
-(NSPopUpButton*)menu:(NSString*)name y:(double)y {
    [self caption:name x:0 y:y width:111];
    NSPopUpButton *menu=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(111,y-5,233,27) pullsDown:NO];
    [menu setAccessibilityLabel:name];menu.target=self;menu.action=@selector(refresh:);
    [self addSubview:menu];return menu;
}
-(NSSlider*)slider:(NSString*)name y:(double)y low:(double)a high:(double)b value:(double)v {
    [self caption:name x:0 y:y width:111];
    NSSlider *slider=[NSSlider sliderWithValue:v minValue:a maxValue:b target:self action:@selector(refresh:)];
    slider.frame=NSMakeRect(114,y-2,147,24);slider.continuous=YES;
    slider.tag=_readouts.count;
    [slider setAccessibilityLabel:name];
    NSTextField *reading=[self caption:@"" x:263 y:y width:78];
    reading.alignment=NSTextAlignmentRight;
    reading.font=[NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightMedium];
    _readouts[@(slider.tag)]=reading;
    [self addSubview:slider];return slider;
}
-(NSSlider*)rightSlider:(NSString*)name y:(double)y low:(double)a high:(double)b value:(double)v {
    NSUInteger from=self.subviews.count;
    NSSlider *control=[self slider:name y:y low:a high:b value:v];
    for(NSUInteger i=from;i<self.subviews.count;i++){
        auto view=self.subviews[i];view.frame=NSOffsetRect(view.frame,386,0);
    }
    return control;
}
-(instancetype)initWithSession:(const Session&)s terrain:(const Land&)land {
    if(!(self=[super initWithFrame:NSMakeRect(0,0,726,494)]))return nil;
    deck::rule(self,NSMakeRect(362,10,1,479));
    deck::label(self,@"Launch",0,470,344,16,nil,NSFontWeightSemibold);
    deck::label(self,@"Flying conditions",0,229,344,16,nil,NSFontWeightSemibold);
    _daylight=[[SDDayPicker alloc]initWithWeather:s.air];[_daylight setFrameOrigin:NSMakePoint(388,206)];
    [self addSubview:_daylight];
    deck::rule(self,NSMakeRect(388,201,338,1));
    _system=deck::label(self,@"Local conditions",388,172,338,15,nil,NSFontWeightSemibold);
    deck::rule(self,NSMakeRect(388,70,338,1));
    NSUInteger from=self.subviews.count;
    _gear=[NSButton checkboxWithTitle:@"Release with wheel down" target:self action:nil];
    _gear.frame=NSMakeRect(112,258,230,22);[self addSubview:_gear];
    _land=&land;_readouts=[NSMutableDictionary dictionary];
    _original=s.setup.active?s.setup.release:startFlight(s.route,s.air);
    _originalName=s.setup.active?s.setup.name:(isSurvey(s.route)?surveys[s.route-surveyFirst].name:
        s.route==0?"Chanctonbury east":s.route==1?"Home ridge west":s.route==2?"Three bowls":
        s.route==3?"Steyning high":s.route==6?"Crest pass":"High release");
    auto takeoff=_original.tow;
    if(takeoff.destination!=towing::None){
        _original=Flight{};_originalName="Over Lasham";
        _original.x=-34220.;_original.y=35580.;_original.z=takeoff.field+762.;
        _original.hdg=takeoff.bearing;_original.setAxes();
    }
    _gear.state=_original.surfaces.gear>.5?NSControlStateValueOn:NSControlStateValueOff;
    _location=[self menu:@"Start point" y:396];
    _height=[self slider:@"Altitude MSL" y:359 low:0 high:12000 value:british::feet(_original.z)];
    auto bearing=[](double a){return std::fmod(360.+a/ship::rad,360.);};
    _heading=[self slider:@"Heading" y:300 low:0 high:359 value:bearing(_original.hdg)];
    _airborne=[self.subviews subarrayWithRange:NSMakeRange(from,self.subviews.count-from)];
    _launch=[self menu:@"Launch type" y:433];
    [_launch addItemsWithTitles:@[@"Airborne release",@"Lasham · Local aerotow",@"Lasham · Southbound"]];
    _launch.enabled=land.within(-34220.,35580.);
    if(_launch.enabled)[_launch selectItemAtIndex:takeoff.destination];
    _runway=[self caption:@"" x:1 y:396 width:344];_runway.textColor=deck::mint();
    _runway.font=[NSFont systemFontOfSize:13 weight:NSFontWeightSemibold];
    _towDetail=[NSTextField wrappingLabelWithString:@""];
    _towDetail.frame=NSMakeRect(1,293,338,68);
    _towDetail.font=[NSFont systemFontOfSize:13];_towDetail.textColor=NSColor.secondaryLabelColor;
    [self addSubview:_towDetail];
    _windNote=[self caption:@"" x:1 y:372 width:344];
    _windNote.font=[NSFont systemFontOfSize:12 weight:NSFontWeightMedium];
    _windNote.textColor=NSColor.secondaryLabelColor;
    _autoTow=[NSButton checkboxWithTitle:@"Assist on tow" target:self action:@selector(refresh:)];
    _autoTow.state=takeoff.assist?NSControlStateValueOn:NSControlStateValueOff;
    _autoTow.frame=NSMakeRect(0,266,327,23);[self addSubview:_autoTow];
#ifdef SOUTH_DOWNS_PILOT
    NSButton *load=[NSButton buttonWithTitle:@"Import turnpoints…" target:self action:@selector(loadPoints:)];
    load.frame=NSMakeRect(382,34,183,30);[self addSubview:load];
    _count=[self caption:@"" x:388 y:8 width:328];
    _clear=[NSButton buttonWithTitle:@"Clear import" target:self action:@selector(clearPoints:)];
    _clear.frame=NSMakeRect(590,34,140,30);[self addSubview:_clear];
    _count.font=[NSFont systemFontOfSize:11.5];_count.textColor=NSColor.secondaryLabelColor;
#endif
    [self populateLocations];
    _clearance=[self caption:@"" x:114 y:454 width:230];
    _clearance.font=[NSFont systemFontOfSize:11];_clearance.textColor=NSColor.secondaryLabelColor;
    _weather=[self menu:@"Weather" y:195];
    [_weather addItemsWithTitles:sdConditions()];
    [_weather selectItemAtIndex:fronts::menuIndex(s.air)];
    _direction=[self slider:@"Wind from" y:161 low:0 high:359 value:bearing(s.air.from)];
    _speed=[self slider:@"Wind speed" y:132 low:0 high:35 value:british::knots(s.air.speed)];
    _rough=[self slider:@"Turbulence" y:103 low:0 high:100 value:s.air.turbulence*100.];
    _heat=[self slider:@"Ground heating" y:74 low:30 high:160 value:s.air.heating*100.];
    _humidity=[self slider:@"Moisture" y:33 low:-25 high:15 value:s.air.moisture*10000.];
    _airTemp=[self rightSlider:@"Temp. offset" y:142 low:-14 high:12 value:s.air.temperatureBias];
    _airTemp.toolTip=@"Warmer or cooler than the seasonal air mass. Also affects canopy misting.";
    auto amountIndex=self.subviews.count;
    _amount=[self rightSlider:@"Development" y:112 low:0 high:100 value:s.air.development*100.];
    _amountLabel=(NSTextField*)self.subviews[amountIndex];
    auto rowIndex=self.subviews.count;
    _front=[self rightSlider:@"Front inland" y:82 low:0 high:26 value:s.air.frontKm];
    _front.toolTip=@"Sea-breeze distance from the local coastline when the flight starts.";
    _frontRow=[self.subviews subarrayWithRange:NSMakeRange(rowIndex,self.subviews.count-rowIndex)];
    rowIndex=self.subviews.count;
    _depth=[self rightSlider:@"Thermal depth" y:82 low:70 high:150 value:s.air.mixingDepth*100.];
    _depth.toolTip=@"Change the stability and height of the convective layer. The cloud base still depends on heat and moisture.";
    _depthRow=[self.subviews subarrayWithRange:NSMakeRange(rowIndex,self.subviews.count-rowIndex)];
    _limit=[self caption:@"" x:0 y:11 width:345];
    _limit.font=[NSFont systemFontOfSize:11.5];_limit.textColor=NSColor.secondaryLabelColor;
    [self refresh:nil];return self;
}
-(void)populateLocations {
    NSInteger previous=_location.selectedItem.tag;
    [_location removeAllItems];
    [_location addItemWithTitle:[NSString stringWithUTF8String:_originalName.c_str()]];
    [_location.menu addItem:[NSMenuItem separatorItem]];
    for(int k=0;k<int(sizeof(deck::airfields)/sizeof(*deck::airfields));k++){
        auto q=deck::airfields[k];if(!_land->within(q.x,q.y))continue;
        auto item=[[NSMenuItem alloc]initWithTitle:[NSString stringWithFormat:@"Airfield    ·    %s",q.name] action:nil keyEquivalent:@""];
        item.tag=-100-k;[_location.menu addItem:item];
    }
    [_location.menu addItem:[NSMenuItem separatorItem]];
    // Keep every named ridge pose available from the same panel.
    for(int j=0;j<surveyCount;++j){
        const auto& location=surveys[j];
        if(!_land->within(location.x,location.y))continue;
        NSMenuItem *item=[[NSMenuItem alloc]initWithTitle:[NSString stringWithFormat:@"Ridge    ·    %s",location.name] action:nil keyEquivalent:@""];
        item.tag=-1-j;[_location.menu addItem:item];
    }
    [_location.menu addItem:[NSMenuItem separatorItem]];
    for(int i=0;i<instrument::siteCount;++i){
#ifdef SOUTH_DOWNS_PILOT
        if(i>0&&i<instrument::baseCount)continue; // Already listed above as ridge or airfield releases.
#endif
        auto& p=instrument::sites[i];
        if(!_land->within(p.x,p.y))continue;
        NSString *label=i?[NSString stringWithFormat:@"%s    ·    %s",p.code,p.name]:@"Chanctonbury Ring";
        NSMenuItem *item=[[NSMenuItem alloc]initWithTitle:label action:nil keyEquivalent:@""];
        item.tag=i+1;[_location.menu addItem:item];
    }
    if(previous<=0)[_location selectItemWithTag:previous];
#ifdef SOUTH_DOWNS_PILOT
    int n=int(cup::personal.size());
    _count.stringValue=[NSString stringWithFormat:@"%@    ·    %d personal",cup::report(),n];_clear.enabled=n>0;
#endif
}
#ifdef SOUTH_DOWNS_PILOT
-(void)pointsChanged {
    [self populateLocations];[self refresh:nil];
    if(self.onPointsChanged)self.onPointsChanged();
}
-(void)loadPoints:(id)sender {
    if(cup::choose(*_land))[self pointsChanged];
}
-(void)clearPoints:(id)sender {
    NSAlert *a=[NSAlert new];a.messageText=@"Clear your personal turnpoints?";
    a.informativeText=@"The BGA list and your original file will stay in place.";
    [a addButtonWithTitle:@"Clear import"];[a addButtonWithTitle:@"Cancel"];
    if([a runModal]==NSAlertFirstButtonReturn){
        [NSUserDefaults.standardUserDefaults removeObjectForKey:cup::key];
        cup::install({});[self pointsChanged];
    }
}
#endif
-(Flight)releasePose {
    Flight f=_original;
    int index=(int)_location.selectedItem.tag-1;
    if(index<=-101){
        auto q=deck::airfields[-index-101];f.x=q.x;f.y=q.y;
    }else if(index< -1){
        const auto& location=surveys[-index-2];f.x=location.x;f.y=location.y;
    }else if(index>=0){
        const auto& p=instrument::sites[index];f.x=p.x;f.y=p.y;
    }
    double minFeet=50.*ceil((british::feet(_land->height(f.x,f.y))+200.)/50.);
    // A prepared low final may start below the normal free release minimum.
    // Retain that exact height only at the original point with no slider edit.
    if(index!=-1||std::abs(_height.doubleValue-british::feet(f.z))>.001)
        f.z=british::metres(std::max(minFeet,50.*round(_height.doubleValue/50.)));
    f.surfaces.gear=_gear.state==NSControlStateValueOn?1.:0.;
    f.pilot.gear=float(f.surfaces.gear);
    f.hdg=round(_heading.doubleValue)*ship::rad;
    f.tas=f.ias/std::sqrt(ship::sigma(f.z));f.setAxes();
    return f;
}
-(void)refresh:(id)sender {
    if(sender==_location && _location.selectedItem.tag<0)
        _heading.doubleValue=_location.selectedItem.tag<=-100?deck::airfields[-_location.selectedItem.tag-100].hdg:surveys[-_location.selectedItem.tag-1].heading;
    Flight f=[self releasePose];
    double ground=british::feet(_land->height(f.x,f.y));
    _height.doubleValue=british::feet(f.z);
    _clearance.stringValue=[NSString stringWithFormat:@"%.0f ft AGL     ·     Terrain %.0f ft MSL",_height.doubleValue-ground,ground];
    auto display=[&](NSSlider *s,NSString *unit){
        _readouts[@(s.tag)].stringValue=s.enabled?[NSString stringWithFormat:@"%.0f%@",round(s.doubleValue),unit]:@"—";
    };
    int day=(int)_weather.indexOfSelectedItem;
    auto pattern=day>4?fronts::Pattern(day-4):fronts::Ordinary;
    if(sender==_weather){
        auto r=fronts::choices[pattern];
        _depth.doubleValue=100;
        _heat.doubleValue=100*r.heating;_humidity.doubleValue=1.e4*r.moisture;
        _rough.doubleValue=100*r.rough;_amount.doubleValue=100*r.amount;_airTemp.doubleValue=r.celsius;
        if(day>=5){
            _direction.doubleValue=r.bearing;_speed.doubleValue=r.knots;
        }
        if(day==0&&_speed.doubleValue<4){_speed.doubleValue=16;_direction.doubleValue=24;}
    }
    if(pattern==fronts::HighBases&&(sender==_weather||sender==_amount)){
        auto a=fronts::mixedLayer(round(_amount.doubleValue)*.01);
        _depth.doubleValue=a.depth*100;
        _heat.doubleValue=a.heating*100;
        _humidity.doubleValue=1.e4*a.moisture;
    }
    bool groundStart=_launch.indexOfSelectedItem>0;
    for(NSView *v in _airborne)v.hidden=groundStart;
    _autoTow.hidden=_runway.hidden=_windNote.hidden=_towDetail.hidden=!groundStart;
    if(groundStart){
        Weather w;w.from=round(_direction.doubleValue)*ship::rad;
        int number=towing::runwayFor(w);
        _clearance.stringValue=@"Lasham   ·   EGHL";
        _runway.stringValue=[NSString stringWithFormat:@"Runway %02d    ·    Robin DR400/180R",number];
        double cross=round(_speed.doubleValue)*std::sin(w.from-towing::headingFor(w));
        double head=round(_speed.doubleValue)*std::cos(w.from-towing::headingFor(w));
        NSString *side=fabs(cross)<.5?@"No crosswind":
            [NSString stringWithFormat:@"Crosswind %.0f kt from %@",fabs(cross),cross>0?@"right":@"left"];
        _windNote.stringValue=[NSString stringWithFormat:@"Headwind %.0f kt   ·   %@",std::max(0.,head),side];
        _windNote.textColor=fabs(cross)>11.5?NSColor.systemOrangeColor:NSColor.secondaryLabelColor;
        NSString *flight=_launch.indexOfSelectedItem==1?
            @"Tow towards a local climb. If the air is quiet, the tug offers a release near the field.":
            @"Climb south towards Butser Hill. Leave the tow over the Weald and glide on to the ridge.";
        if(fronts::dense(pattern))flight=@"Low visibility at Lasham. The tug may level off or offer an early release.";
        NSString *help=_autoTow.state?@"Centre the stick to follow.":@"Fly the glider on the line.";
        _towDetail.stringValue=[NSString stringWithFormat:@"%@\n%@ Release with ⇧ J.",flight,help];
    }
    _amount.enabled=day>4;_front.enabled=pattern==fronts::SeaBreeze;
    _amountLabel.stringValue=pattern==fronts::HighBases?@"Air dryness":@"Development";
    [_amount setAccessibilityLabel:_amountLabel.stringValue];
    _amount.toolTip=pattern==fronts::HighBases?
        @"Adjust heating, moisture and depth together. You can then fine-tune each slider.":
        @"Adjust cloud growth, precipitation, fog density or convergence strength.";
    for(NSView *v in _frontRow)v.hidden=!_front.enabled;
    for(NSView *v in _depthRow)v.hidden=_front.enabled;
    _depth.enabled=day!=0&&day!=soaring::Single&&!_front.enabled;
    _system.stringValue=day>4?@"Weather detail":@"Local conditions";
    _readouts[@(_airTemp.tag)].stringValue=[NSString stringWithFormat:@"%+.0f °C",round(_airTemp.doubleValue)];
    display(_amount,@"%");display(_front,@" km");display(_depth,@"%");
    [_daylight setSingle:day==soaring::Single];
    _heat.enabled=_humidity.enabled=day!=0&&day!=soaring::Single;
    display(_height,@" ft");display(_heading,@"°");display(_direction,@"°");
    display(_speed,@" kt");display(_rough,@"%");display(_heat,@"%");
    if(_humidity.enabled)_readouts[@(_humidity.tag)].stringValue=[NSString stringWithFormat:@"%+.1f g/kg",round(_humidity.doubleValue)*.1];
    else _readouts[@(_humidity.tag)].stringValue=@"—";
    if(day>4){
        _limit.stringValue=@[@"",@"Spreading cumulus shades the fields below.",
            @"Low cloud reduces contrast and surface heating.",
            @"Hilltops disappear first. Valleys can stay clearer.",
            @"Fog collects in low ground and leaves the tops clear.",
            @"Reduced visibility below a shallow inversion.",
            @"Fine rain. Open the vent to clear the canopy.",
            @"Rain shafts drift downwind with their parent cloud.",
            @"Heavy cores and turbulent outflow. Expect strong sink.",
            @"Strong climbs, deeper clouds and sharper cores.",
            @"Marine air moves inland beneath a growing cloud line.",
            @"Dryness sets heat, moisture and depth together."][pattern];
        return;
    }
    _limit.stringValue=day==soaring::Single?@"Practice cell near Chanctonbury.":
        (day==soaring::Fair||day==soaring::Shear)?(_humidity.doubleValue>=10?@"Moist air favours showers under deep cloud.":@"Increase moisture for a chance of local showers."):
        @"Wind direction is measured clockwise from north.";
}
-(NSInteger)airfieldIndex {
    NSInteger tag=_location.selectedItem.tag;
    return tag<=-100?(-tag-100):-1;
}
-(void)applyTo:(Session&)s {
    int day=(int)_weather.indexOfSelectedItem;
    s.setup.active=true;s.setup.lighting=0;
    s.setup.name=_location.selectedItem.title.UTF8String;
    s.setup.release=[self releasePose];
    s.wind=Session::dayWind(day>4?soaring::Fair:soaring::Day(day));
    s.applyWeather();
    auto& w=s.setup.weather;
    w=s.air;
    w.pattern=day>4?fronts::Pattern(day-4):fronts::Ordinary;
    w.temperatureBias=round(_airTemp.doubleValue);
    w.mixingDepth=_depth.enabled?.01*round(_depth.doubleValue):1.;
    w.development=.01*round(_amount.doubleValue);w.frontKm=round(_front.doubleValue);
    auto date=[_daylight selection];date.apply(w);w.from=round(_direction.doubleValue)*ship::rad;
    w.speed=british::mps(round(_speed.doubleValue));
    w.turbulence=round(_rough.doubleValue)*.01;
    if(_heat.enabled){
        w.heating=round(_heat.doubleValue)*.01;
        w.moisture=round(_humidity.doubleValue)*.0001;
    }
    if(_launch.indexOfSelectedItem>0){
        s.setup.release=towing::start(*_land,w,towing::Destination(_launch.indexOfSelectedItem),_autoTow.state==NSControlStateValueOn);
        s.setup.name=_launch.selectedItem.title.UTF8String;
    }
}
@end
