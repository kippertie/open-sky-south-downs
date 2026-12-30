#include "DayPicker.hpp"
#include "CloudBase.hpp"
#include "TowStart.hpp"
#include "AtlasFlights.hpp"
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
// One draft sits over the live 3D preview. No changes reach the parked
// session until the pilot applies the weather or chooses a new launch.
@interface SDFlightSetup : NSView
@property(nonatomic,copy) void (^onPointsChanged)(void);
@property(nonatomic,copy) void (^onEdit)(BOOL locationChanged);
@property(nonatomic,copy) void (^onFinish)(BOOL newFlight);
-(instancetype)initWithSession:(const Session&)s terrain:(const Land&)land;
-(void)applyTo:(Session&)s;
-(NSInteger)airfieldIndex;
-(Weather)draftWeather;
-(Flight)releasePose;
-(Flight)previewPose;
-(void)showPage:(NSInteger)i;
-(void)clock:(int)ordinal seconds:(double)utc;
-(void)busy:(BOOL)busy;
@end

@implementation SDFlightSetup {
    Weather _air;
    grob::Load _tourLoad;
    NSButton *_apply,*_start,*_autoShear,*_resetTrend;
    NSSlider *_shear,*_variation;
    NSPopUpButton *_donors;
    NSArray<NSView*> *_pages[5];
    BOOL _syncing, _headingChanged, _ended;
    NSTextField *_footer;
    NSPopUpButton *_location,*_weather,*_launch;
    NSArray<NSView*> *_airborne,*_liveAir;
    NSTextField *_towDetail,*_runway,*_windNote;
    NSButton *_autoTow;
    NSSlider *_height,*_direction,*_speed,*_rough,*_heat,*_humidity,*_heading,*_airTemp,*_front,*_depth;
    NSSlider *_lapse,*_uplift,*_contrast;
    NSSlider *_trendHour,*_trendHours,*_trendTemp,*_trendMoisture,*_trendLapse,*_trendUplift,*_trendHeating;
    NSTextField *_clearance,*_skyNow,*_skyHint,*_diagnosis,*_airNow,*_liftNow;
    NSMutableDictionary<NSNumber*,NSTextField*> *_readouts;
#ifdef SOUTH_DOWNS_PILOT
    NSButton *_clear;
    NSTextField *_count;
#endif
    SDDayPicker *_daylight;
    NSButton *_gear;
    SDCloudBase *_base;
    NSSegmentedControl *_page;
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
-(NSTextField*)note:(NSString*)value y:(double)y height:(double)height {
    auto f=[NSTextField wrappingLabelWithString:value];
    f.frame=NSMakeRect(0,y,341,height);f.textColor=NSColor.secondaryLabelColor;
    f.font=[NSFont systemFontOfSize:12.5];[self addSubview:f];return f;
}
-(instancetype)initWithSession:(const Session&)s terrain:(const Land&)land {
    if(!(self=[super initWithFrame:NSMakeRect(0,0,342,570)]))return nil;
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    _land=&land;_air=s.air;_ended=s.ended;
    if(!_air.ordinal)_air.ordinal=100;
    _air.epoch+=s.f.time;_air.sunAnchor=0.;
    if(_air.epoch>=43200.){
        _air.ordinal=soaring::ordinalDay(_air.ordinal+int((_air.epoch+43200.)/86400.));
        _air.epoch=fmod(_air.epoch+43200.,86400.)-43200.;
    }
    _readouts=[NSMutableDictionary dictionary];
    _page=[NSSegmentedControl segmentedControlWithLabels:@[@"Sky",@"Air",@"Date",@"Launch",@"Trend"]
        trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(refresh:)];
    _page.segmentDistribution=NSSegmentDistributionFillEqually;
    _page.frame=NSMakeRect(-3,536,348,32);_page.selectedSegment=0;
    [_page setAccessibilityLabel:@"Flight setup"];[self addSubview:_page];
    __weak SDFlightSetup *weak=self;
    auto group=[&](int page,NSUInteger i){
        _pages[page]=[self.subviews subarrayWithRange:NSMakeRange(i,self.subviews.count-i)];
    };
    auto bearing=[](double a){return std::fmod(360.+a/ship::rad,360.);};
    NSUInteger from=self.subviews.count;
    _weather=[self menu:@"Start from" y:496];
    _weather.toolTip=@"Load starting air and wind. This clears changes on the Trend tab.";
    [_weather addItemsWithTitles:sdConditions()];[_weather selectItemAtIndex:fronts::menuIndex(_air)];
    _skyNow=deck::label(self,@"",0,465,341,14,deck::mint(),NSFontWeightSemibold);
    _skyHint=[self note:@"" y:429 height:35];
    _base=[[SDCloudBase alloc]initWithBase:_air.cloudBaseMSL];
    [_base setFrameOrigin:NSMakePoint(0,331)];[self addSubview:_base];
    _base.onEdit=^{SDFlightSetup* v=weak;if(v)[v refresh:v->_base];};
    deck::rule(self,NSMakeRect(0,317,341,1));
    deck::label(self,@"Wind profile",0,280,320,16,nil,NSFontWeightSemibold);
    _direction=[self slider:@"Wind from" y:245 low:0 high:359 value:bearing(_air.from)];
    _speed=[self slider:@"Wind speed" y:209 low:0 high:35 value:british::knots(_air.speed)];
    _rough=[self slider:@"Turbulence" y:173 low:0 high:100 value:_air.turbulence*100.];
    _shear=[self slider:@"Shear" y:137 low:0 high:25 value:0];
    _autoShear=[NSButton checkboxWithTitle:@"Auto" target:self action:@selector(refresh:)];
    _autoShear.frame=NSMakeRect(46,136,64,22);[self addSubview:_autoShear];
    [self note:@"Shear is the wind change over 4,900 ft. Higher shear can bend and break up rising air." y:80 height:42];
    group(0,from);
    from=self.subviews.count;
    deck::label(self,@"Starting air",0,495,165,16,nil,NSFontWeightSemibold);
    deck::label(self,@"Set changes on Trend",155,496,186,12.5,NSColor.secondaryLabelColor).alignment=NSTextAlignmentRight;
    _airTemp=[self slider:@"Temp. offset" y:463 low:-14 high:12 value:_air.temperatureBias];
    _airTemp.toolTip=@"Air temperature relative to the seasonal model.";
    _humidity=[self slider:@"Moisture" y:433 low:-40 high:25 value:_air.moisture*10000.];
    _humidity.toolTip=@"Water vapour added to the starting air. Moisture affects rain even with a manual cloud base.";
    _lapse=[self slider:@"Lapse rate" y:403 low:3 high:9 value:_air.lapse];
    _lapse.toolTip=@"How fast the air cools with height. A steeper lapse rate favours deeper convection.";
    _uplift=[self slider:@"Ascent" y:373 low:-5 high:15 value:_air.uplift];
    _uplift.toolTip=@"Large-scale vertical motion of the air mass. Negative values mean sinking air.";
    _heat=[self slider:@"Ground heating" y:343 low:30 high:160 value:_air.heating*100.];
    _depth=[self slider:@"Mixing depth" y:313 low:70 high:150 value:_air.mixingDepth*100.];
    _depth.toolTip=@"Depth of the layer in which thermals can develop, relative to the daily model.";
    deck::rule(self,NSMakeRect(0,299,341,1));
    _contrast=[self slider:@"Land − sea" y:268 low:0 high:12 value:_air.contrast];
    _contrast.toolTip=@"How much warmer the land is than the sea. A strong contrast can drive a sea breeze.";
    _front=[self slider:@"Front at noon" y:238 low:0 high:26 value:_air.frontKm];
    _front.toolTip=@"Distance inland at 12 UTC if a sea-breeze front develops.";
    _donors=[self menu:@"Field bubbles" y:204];
    [_donors addItemsWithTitles:@[@"Off",@"Scattered",@"Widespread"]];
    [_donors selectItemAtIndex:_air.fieldSources];
    _donors.toolTip=@"Small local sources of lift. The day chart counts only the main thermals.";
    _variation=[self slider:@"Variation" y:171 low:1 high:99 value:_air.seed];
    _variation.toolTip=@"Change the pattern of thermal sources while keeping the same air mass.";
    group(1,from);
    from=self.subviews.count;
    _daylight=[[SDDayPicker alloc]initWithWeather:_air];
    [_daylight setFrameOrigin:NSMakePoint(0,226)];[self addSubview:_daylight];
    _daylight.onEdit=^{SDFlightSetup* v=weak;if(v)[v refresh:v->_daylight];};
    [self note:@"Drag across the day chart to set the time. Space runs the clock. The sun lock takes effect when you fly." y:130 height:72];
    group(2,from);
    from=self.subviews.count;
    deck::label(self,@"New flight",0,493,340,16,nil,NSFontWeightSemibold);
    NSUInteger startAir=self.subviews.count;
    _gear=[NSButton checkboxWithTitle:@"Release with wheel down" target:self action:nil];
    _gear.frame=NSMakeRect(112,258,230,22);[self addSubview:_gear];

    _original=s.setup.active?s.setup.release:startFlight(s.route,s.air);
    _originalName=s.setup.active?s.setup.name:(isSurvey(s.route)?surveys[s.route-surveyFirst].name:
        s.route==0?"Chanctonbury east":s.route==1?"Home ridge west":s.route==2?"Three bowls":
        s.route==3?"Steyning high":s.route==6?"Crest pass":"High release");
    auto takeoff=_original.tow;
    _tourLoad=s.aircraft.payload;
    const bool runway=s.aircraft.onStrip(_original);
    const bool cold=runway&&_original.tourer.origin==grob::Start::Parked;
    if(takeoff.destination!=towing::None){
        _original=Flight{};_originalName="Over Lasham";
        _original.x=-34220.;_original.y=35580.;_original.z=takeoff.field+762.;
        _original.hdg=takeoff.bearing;_original.setAxes();
    }
    if(runway){
        auto start=_original;
        _original=Flight{};_originalName="Over Lasham";
        _original.x=start.x;_original.y=start.y;_original.z=start.z+762.;
        _original.hdg=start.hdg;_original.setAxes();
    }
    _gear.state=_original.surfaces.gear>.5?NSControlStateValueOn:NSControlStateValueOff;
    _location=[self menu:@"Start point" y:396];
    _height=[self slider:@"Altitude MSL" y:359 low:0 high:12000 value:british::feet(_original.z)];

    _heading=[self slider:@"Heading" y:300 low:0 high:359 value:bearing(_original.hdg)];
    _airborne=[self.subviews subarrayWithRange:NSMakeRange(startAir,self.subviews.count-startAir)];
    _launch=[self menu:@"Launch type" y:433];
    [_launch addItemsWithTitles:@[@"LAK · Airborne",@"LAK · Local aerotow",@"LAK · Southbound tow",
        @"G-CHIG · Lasham runway",@"G-CHIG · Cold start",@"G-CHIG · Cruise",@"G-CHIG · Soaring"]];
    _launch.autoenablesItems=NO;
    for(int j=1;j<=4;++j)[_launch itemAtIndex:j].enabled=land.within(-34220.,35580.);
    NSInteger selection=runway?(cold?4:3):s.aircraft.selected?
        (s.aircraft.air==grob::Start::Cruise?5:6):int(takeoff.destination);
    [_launch selectItemAtIndex:[_launch itemAtIndex:selection].enabled?selection:0];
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
    load.frame=NSMakeRect(-5,156,183,30);[self addSubview:load];
    _count=[self caption:@"" x:0 y:130 width:328];
    _clear=[NSButton buttonWithTitle:@"Clear import" target:self action:@selector(clearPoints:)];
    _clear.frame=NSMakeRect(205,156,140,30);[self addSubview:_clear];
    _count.font=[NSFont systemFontOfSize:11.5];_count.textColor=NSColor.secondaryLabelColor;
#endif
    [self populateLocations];
    _clearance=[self caption:@"" x:114 y:454 width:230];
    _clearance.font=[NSFont systemFontOfSize:11];_clearance.textColor=NSColor.secondaryLabelColor;
    deck::rule(self,NSMakeRect(0,227,341,1));
    deck::label(self,@"Turnpoints",0,193,330,15,nil,NSFontWeightSemibold);
    group(3,from);
    from=self.subviews.count;
    deck::label(self,@"Air mass change",0,495,205,16,nil,NSFontWeightSemibold);
    _resetTrend=[NSButton buttonWithTitle:@"Clear trend" target:self action:@selector(refresh:)];
    _resetTrend.frame=NSMakeRect(229,491,116,30);[self addSubview:_resetTrend];
    [self note:@"These changes build gradually from the Air settings. Drag the day chart to see the result." y:442 height:41];
    _trendHour=[self slider:@"Midpoint" y:411 low:0 high:24 value:_air.trend.hour];
    _trendHours=[self slider:@"Duration" y:378 low:1 high:10 value:_air.trend.hours];
    deck::rule(self,NSMakeRect(0,362,341,1));
    _trendTemp=[self slider:@"Temperature" y:330 low:-10 high:10 value:_air.trend.temperature];
    _trendMoisture=[self slider:@"Moisture" y:298 low:-40 high:40 value:_air.trend.moisture*10000.];
    _trendLapse=[self slider:@"Lapse rate" y:266 low:-3 high:3 value:_air.trend.lapse];
    _trendUplift=[self slider:@"Ascent" y:234 low:-15 high:15 value:_air.trend.uplift];
    _trendHeating=[self slider:@"Ground heating" y:202 low:-100 high:100 value:_air.trend.heating*100.];
    [self note:@"Heating changes by percentage points." y:166 height:21];
    group(4,from);
    from=self.subviews.count;
    deck::rule(self,NSMakeRect(0,153,341,1));
    _diagnosis=deck::label(self,@"",0,125,341,14,deck::mint(),NSFontWeightSemibold);
    _airNow=deck::label(self,@"",0,104,341,12.5,NSColor.secondaryLabelColor);
    _liftNow=deck::label(self,@"",0,84,341,12.5,NSColor.secondaryLabelColor);
    _liveAir=[self.subviews subarrayWithRange:NSMakeRange(from,self.subviews.count-from)];
    deck::rule(self,NSMakeRect(0,76,341,1));
    _footer=deck::label(self,@"",0,48,342,12,deck::mint());
    _apply=[NSButton buttonWithTitle:@"Apply weather" target:self action:@selector(finish:)];
    _start=[NSButton buttonWithTitle:@"New flight…" target:self action:@selector(finish:)];
    _apply.frame=NSMakeRect(-5,2,173,36);_start.frame=NSMakeRect(172,2,174,36);
    _apply.bezelColor=[NSColor colorWithSRGBRed:.07 green:.39 blue:.38 alpha:1];
    [self addSubview:_apply];[self addSubview:_start];
    [self refresh:nil];return self;
}
-(void)busy:(BOOL)busy {
    _apply.enabled=!busy&&!_ended;_start.enabled=!busy||_page.selectedSegment!=3;
}
-(void)finish:(NSButton*)button{
    if(button==_start&&_page.selectedSegment!=3){[self showPage:3];return;}
    if(self.onFinish)self.onFinish(button==_start);
}
// The sliders hold the starting air. Scrubbing shows a snapshot without
// feeding its deltas back into the inputs or restarting the forecast.
-(void)updateSky {
    fronts::diagnose(_air);
    [_base allowTarget:fronts::adjustableBase(_air.day,_air.pattern)];
    // The solver ignores a target while fog is present. Keep the input
    // through a transient fog bank when scrubbing a changing day.
    _air.cloudBaseMSL=_air.trend.active()?_base.chosenMetres:_base.metres;
    auto now=fronts::at(_air,0.);
    int minute=int((43200.+_air.epoch)/60.);
    _skyNow.stringValue=_diagnosis.stringValue=[NSString stringWithFormat:@"%02d:%02d UTC   ·   %s",
        minute/60,minute%60,fronts::description(now)];
    _airNow.stringValue=[NSString stringWithFormat:@"Temp. offset %+.1f °C    ·    Moisture %+.1f g/kg",
        now.temperatureBias,now.moisture*1000.];
    _liftNow.stringValue=[NSString stringWithFormat:@"Lapse %.1f °C/km    ·    Ascent %+.0f cm/s    ·    Heat %.0f%%",
        now.lapse,now.uplift,now.heating*100.];
    NSString *hint=@"Moist air and a steep lapse rate favour deeper cloud. Use Trend for changes during the day.";
    if(!now.day)hint=@"Ridge wind has no daily thermals. Choose a soaring day to explore thermal development.";
    else if(now.day==soaring::Single)hint=@"Practice cell near Chanctonbury.";
    else if(fronts::convectiveRain(now.pattern))hint=@"Watch for rain beneath deep cloud. Drier air or a gentler lapse rate can limit cloud growth.";
    else if(fronts::dense(now.pattern))hint=@"Watch for reduced visibility. Try less moisture or more ground heating on Air.";
    else if(now.pattern==fronts::SeaBreeze)hint=@"Warm land draws in cooler marine air. Set the land–sea contrast and front distance on Air.";
    else if(_air.cloudBaseMSL)hint=@"Even with a manual base, the moisture setting on Air affects the chance of rain.";
    _skyHint.stringValue=hint;
    if(!now.day||now.day==soaring::Single){
        _airNow.stringValue=@"This flight uses fixed thermal conditions.";
        _liftNow.stringValue=@"Choose Broken cumulus on Sky to edit the air mass.";
    }
    if(_launch.indexOfSelectedItem==3||_launch.indexOfSelectedItem==4){
        _towDetail.stringValue=_launch.indexOfSelectedItem==4?
            @"G-CHIG is parked. Use K to start the engine and Shift B to release the parking brake. Hold G for the wheel brakes.":
            @"Engine warm and idling. Hold ] for more power. Keep the stick centred for take-off assistance or use F to fly manually.";
    }else if(_launch.indexOfSelectedItem>0&&_launch.indexOfSelectedItem<=2){
        NSString *flight=_launch.indexOfSelectedItem==1?
            @"Tow towards a local climb. If the air is quiet, the tug offers a release near the field.":
            @"Climb south towards Butser Hill. Leave the tow over the Weald and glide on to the ridge.";
        if(fronts::dense(_air.pattern))flight=@"Low visibility at Lasham. The tug may level off or offer an early release.";
        NSString *help=_autoTow.state?@"Centre the stick to follow.":@"Fly the glider on the line.";
        _towDetail.stringValue=[NSString stringWithFormat:@"%@\n%@ Release with ⇧ J.",flight,help];
    }
}
-(void)clock:(int)ordinal seconds:(double)utc {
    if(_air.ordinal==ordinal&&fabs(_air.epoch+43200.-utc)<.0001)return;
    _air.ordinal=ordinal;_air.epoch=utc-43200.;
    [self updateSky];
    if(_page.selectedSegment==2)[_daylight choose:{ordinal,_air.epoch,_air.holdSun}];
}
-(void)showPage:(NSInteger)i{_page.selectedSegment=i;[self refresh:_page];}
-(Weather)draftWeather{return _air;}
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
#ifdef SOUTH_DOWNS_PILOT
    int added=0;
    for(int j=0;j<atlasflights::count;j++){
        auto& p=atlasflights::starts[j];
        if(!_land->within(p.e-502000,p.n-108000))continue;
        auto item=[[NSMenuItem alloc]initWithTitle:[NSString stringWithFormat:@"Soaring   ·   %s",p.label] action:nil keyEquivalent:@""];
        item.tag=atlasflights::tag-j;[_location.menu addItem:item];added++;
    }
    if(added)[_location.menu addItem:[NSMenuItem separatorItem]];
#endif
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
-(Flight)previewPose {
    if(_launch.indexOfSelectedItem==3||_launch.indexOfSelectedItem==4){
        Controls c;
        return grob::runway(*_land,_air,c,_launch.indexOfSelectedItem==3?grob::Start::Runway:grob::Start::Parked,_tourLoad);
    }
    if(_launch.indexOfSelectedItem>0&&_launch.indexOfSelectedItem<3)
        return towing::start(*_land,_air,towing::Destination(_launch.indexOfSelectedItem),_autoTow.state==NSControlStateValueOn);
    return [self releasePose];
}
-(Flight)releasePose {
    Flight f=_original;
    int index=(int)_location.selectedItem.tag-1;
    if(const auto *start=atlasflights::lookup(index+1)){
        f.x=start->e-502000;f.y=start->n-108000;
    }else if(index<=-101&&index>-101-int(sizeof(deck::airfields)/sizeof(*deck::airfields))){
        auto q=deck::airfields[-index-101];f.x=q.x;f.y=q.y;
    }else if(index< -1 && index>=-1-surveyCount){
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
    if(_headingChanged||index!=-1)f.hdg=round(_heading.doubleValue)*ship::rad;
    f.tas=f.ias/std::sqrt(ship::sigma(f.z));f.setAxes();
    return f;
}
-(void)refresh:(id)sender {
    if(_syncing)return;
    _syncing=YES;
    if(sender==_heading)_headingChanged=YES;
    if(sender==_location && _location.selectedItem.tag<0){
        NSInteger tag=_location.selectedItem.tag;
        if(const auto *start=atlasflights::lookup(tag)){
            _heading.doubleValue=start->heading;
            _height.doubleValue=british::feet(_land->height(start->e-502000,start->n-108000)+start->agl);
        }else if([self airfieldIndex]>=0)_heading.doubleValue=deck::airfields[(-tag-100)].hdg;
        else if(tag>=-surveyCount)_heading.doubleValue=surveys[-tag-1].heading;
    }
    Flight f=[self releasePose];
    double ground=british::feet(_land->height(f.x,f.y));
    _height.doubleValue=british::feet(f.z);
    _clearance.stringValue=[NSString stringWithFormat:@"%.0f ft AGL     ·     Terrain %.0f ft MSL",_height.doubleValue-ground,ground];
    auto display=[&](NSSlider *s,NSString *unit){
        _readouts[@(s.tag)].stringValue=s.enabled?[NSString stringWithFormat:@"%.0f%@",round(s.doubleValue),unit]:@"—";
    };
    if(sender==_weather){
        fronts::loadPreset(_air,int(_weather.indexOfSelectedItem));
        _heat.doubleValue=100*_air.heating;_humidity.doubleValue=1.e4*_air.moisture;
        _depth.doubleValue=100*_air.mixingDepth;_airTemp.doubleValue=_air.temperatureBias;
        _lapse.doubleValue=_air.lapse;_uplift.doubleValue=_air.uplift;
        _contrast.doubleValue=_air.contrast;_front.doubleValue=_air.frontKm;
        _rough.doubleValue=100*_air.turbulence;
        _direction.doubleValue=fmod(360.+_air.from/ship::rad,360.);_speed.doubleValue=british::knots(_air.speed);
        _variation.doubleValue=_air.seed;[_donors selectItemAtIndex:_air.fieldSources];
    }
    auto& trend=_air.trend;
    if(sender==_resetTrend)trend={};
    if(sender==_weather||sender==_resetTrend){
        _trendHour.doubleValue=trend.hour;_trendHours.doubleValue=trend.hours;
        _trendTemp.doubleValue=trend.temperature;_trendMoisture.doubleValue=1.e4*trend.moisture;
        _trendLapse.doubleValue=trend.lapse;_trendUplift.doubleValue=trend.uplift;
        _trendHeating.doubleValue=100.*trend.heating;
    }
    if(sender==_trendHour)trend.hour=.25*round(4.*_trendHour.doubleValue);
    if(sender==_trendHours)trend.hours=.5*round(2.*_trendHours.doubleValue);
    if(sender==_trendTemp)trend.temperature=round(_trendTemp.doubleValue);
    if(sender==_trendMoisture)trend.moisture=.0001*round(_trendMoisture.doubleValue);
    if(sender==_trendLapse)trend.lapse=.1*round(10.*_trendLapse.doubleValue);
    if(sender==_trendUplift)trend.uplift=round(_trendUplift.doubleValue);
    if(sender==_trendHeating)trend.heating=.01*round(_trendHeating.doubleValue);
    if(sender==_daylight){
        auto date=[_daylight selection];date.apply(_air);
    }
    if(sender==_lapse)_air.lapse=.1*round(10.*_lapse.doubleValue);
    if(sender==_uplift)_air.uplift=round(_uplift.doubleValue);
    if(sender==_contrast)_air.contrast=round(_contrast.doubleValue);
    if(sender==_direction)_air.from=round(_direction.doubleValue)*ship::rad;
    if(sender==_speed)_air.speed=british::mps(round(_speed.doubleValue));
    if(sender==_rough)_air.turbulence=.01*round(_rough.doubleValue);
    if(sender==_airTemp)_air.temperatureBias=round(_airTemp.doubleValue);
    if(sender==_depth)_air.mixingDepth=.01*round(_depth.doubleValue);
    if(sender==_heat)_air.heating=.01*round(_heat.doubleValue);
    if(sender==_humidity)_air.moisture=.0001*round(_humidity.doubleValue);
    if(sender==_front)_air.frontKm=round(_front.doubleValue);
    if(sender==_variation)_air.seed=uint32_t(round(_variation.doubleValue));
    if(sender==_donors)_air.fieldSources=int(_donors.indexOfSelectedItem);
    if(sender==_shear||sender==_autoShear)
        _air.shearMS=sender==_autoShear&&_autoShear.state?-1.:british::mps(round(_shear.doubleValue));
    [self updateSky];
    int day=_air.day;
    _autoShear.state=_air.shearMS<0;
    auto wind=soaring::convection::Profile(_air);
    _shear.doubleValue=british::knots(std::hypot(wind.shiftX,wind.shiftY));
    bool editable=day&&day!=soaring::Single;
    _autoShear.enabled=_shear.enabled=_donors.enabled=_variation.enabled=editable;
    _heat.enabled=_depth.enabled=_humidity.enabled=_lapse.enabled=_uplift.enabled=editable;
    _contrast.enabled=_front.enabled=editable;
    _trendHour.enabled=_trendHours.enabled=_trendTemp.enabled=_trendMoisture.enabled=editable;
    _trendLapse.enabled=_trendUplift.enabled=_trendHeating.enabled=_resetTrend.enabled=editable;
    display(_shear,@" kt");display(_variation,@"");
    [_daylight setSingle:day==soaring::Single];
    if(sender==_page||sender==_weather)[_daylight choose:{_air.ordinal,_air.epoch,_air.holdSun}];
    int tab=int(_page.selectedSegment);
    for(int i=0;i<5;++i)for(NSView *v in _pages[i])v.hidden=i!=tab;
    for(NSView *v in _liveAir)v.hidden=tab!=1&&tab!=4;
    _start.title=tab==3?@"Start paused":@"New flight…";
    _footer.stringValue=tab==3?@"Starting a new flight clears the current track.":@"Apply keeps your position and track. Esc cancels.";
    bool groundStart=_launch.indexOfSelectedItem>0&&_launch.indexOfSelectedItem<=4;
    bool touring=_launch.indexOfSelectedItem>=3;
    for(NSView *v in _airborne)v.hidden=tab!=3||groundStart;
    _autoTow.hidden=_runway.hidden=_windNote.hidden=_towDetail.hidden=tab!=3||!groundStart;
    if(touring)_autoTow.hidden=_gear.hidden=YES;
    if(groundStart){
        Weather w;w.from=round(_direction.doubleValue)*ship::rad;
        int number=towing::runwayFor(w);
        _clearance.stringValue=@"Lasham   ·   EGHL";
        _runway.stringValue=[NSString stringWithFormat:@"Runway %02d    ·    %@",number,touring?@"Grob G 109 B":@"Robin DR400/180R"];
        double cross=round(_speed.doubleValue)*std::sin(w.from-towing::headingFor(w));
        double head=round(_speed.doubleValue)*std::cos(w.from-towing::headingFor(w));
        NSString *side=fabs(cross)<.5?@"No crosswind":
            [NSString stringWithFormat:@"Crosswind %.0f kt from %@",fabs(cross),cross>0?@"right":@"left"];
        _windNote.stringValue=[NSString stringWithFormat:@"Headwind %.0f kt   ·   %@",std::max(0.,head),side];
        bool strong=fabs(cross)>(touring?10.8:11.5);
        _windNote.textColor=strong?NSColor.systemOrangeColor:NSColor.secondaryLabelColor;
        if(touring&&strong)_towDetail.stringValue=@"Above the model’s 10.8 kt crosswind reference. Expect a challenging ground run. Adjust the wind on Air for an easier start.";
    }
    display(_height,@" ft");display(_heading,@"°");display(_direction,@"°");
    display(_speed,@" kt");display(_rough,@"%");display(_heat,@"%");
    display(_front,@" km");display(_depth,@"%");display(_contrast,@" °C");
    auto reading=[&](NSSlider *slider,NSString *format,double value){
        _readouts[@(slider.tag)].stringValue=slider.enabled?[NSString stringWithFormat:format,value==0.?0.:value]:@"—";
    };
    reading(_airTemp,@"%+.0f °C",_air.temperatureBias);
    reading(_humidity,@"%+.1f g/kg",_air.moisture*1000.);
    reading(_lapse,@"%.1f °C/km",_air.lapse);
    reading(_uplift,@"%+.0f cm/s",_air.uplift);
    int t=int(round(trend.hour*60.));
    _readouts[@(_trendHour.tag)].stringValue=editable?[NSString stringWithFormat:@"%02d:%02d UTC",t/60,t%60]:@"—";
    reading(_trendHours,@"%.1f h",trend.hours);
    reading(_trendTemp,@"%+.0f °C",trend.temperature);
    reading(_trendMoisture,@"%+.1f g/kg",trend.moisture*1000.);
    reading(_trendLapse,@"%+.1f °C/km",trend.lapse);
    reading(_trendUplift,@"%+.0f cm/s",trend.uplift);
    reading(_trendHeating,@"%+.0f pp",trend.heating*100.);
    _syncing=NO;
    if(sender&&self.onEdit)self.onEdit(sender==_location||sender==_launch||sender==_height||(sender==_page&&tab==3));
}
-(NSInteger)airfieldIndex {
    NSInteger tag=_location.selectedItem.tag;
    NSInteger index=-tag-100;
    return index>=0&&index<NSInteger(sizeof(deck::airfields)/sizeof(*deck::airfields))?index:-1;
}
-(void)applyTo:(Session&)s {

    s.setup.active=true;s.setup.lighting=0;
    s.setup.name=_location.selectedItem.title.UTF8String;
    s.setup.release=[self releasePose];
    s.wind=_air.day?Session::dayWind(soaring::Day(_air.day)):_air.thermal>0?4:0;
    s.weatherSeed=_air.seed;s.fieldSources=_air.fieldSources;
    auto& w=s.setup.weather;w=_air;
    auto selection=_launch.indexOfSelectedItem;
    s.aircraft.selected=selection>=3;
    if(selection==5||selection==6)s.aircraft.air=selection==5?grob::Start::Cruise:grob::Start::Sail;
    if(selection==3||selection==4){
        s.setup.release=[self previewPose];
        s.setup.name=_launch.selectedItem.title.UTF8String;
    }else if(selection==1||selection==2){
        s.setup.release=towing::start(*_land,w,towing::Destination(_launch.indexOfSelectedItem),_autoTow.state==NSControlStateValueOn);
        s.setup.name=_launch.selectedItem.title.UTF8String;
    }
}
@end
