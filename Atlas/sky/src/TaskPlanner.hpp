#pragma once
#include "AtlasDownload.hpp"
#include "FlightSheet.hpp"
#include "PlanningChart.hpp"
#include "XCRoutes.hpp"
#include "OutlookWork.hpp"
@interface SDRouteRow : NSButton
@property(copy) NSString *caption,*detail,*number;
@property BOOL chosen;
@end
@implementation SDRouteRow
-(instancetype)initWithFrame:(NSRect)frame{
    if(!(self=[super initWithFrame:frame]))return nil;
    self.bordered=NO;self.title=@"";self.focusRingType=NSFocusRingTypeExterior;
    [self setButtonType:NSButtonTypeMomentaryPushIn];return self;
}
-(void)drawRect:(NSRect)dirty{
    using namespace planning;
    auto b=NSInsetRect(self.bounds,0,1);
    double w=NSWidth(b),h=NSHeight(self.bounds);
    [(self.highlighted?rgb(0x456572):_chosen?rgb(0x28505a):rgb(0x162f3c)) setFill];
    [[NSBezierPath bezierPathWithRoundedRect:b xRadius:6 yRadius:6]fill];
    double left=_number.length?36.:10.;
    if(_number.length){
        dot({17.,h*.5},10.,_chosen?deck::amber():rgb(0x32515b));
        label(_number,{17.,h*.5-7.},11.5,_chosen?deck::navy():NSColor.whiteColor,true,NSFontWeightSemibold);
    }
    NSString *title=_caption;
    auto font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    auto width=[&](NSString *s){return [s sizeWithAttributes:@{NSFontAttributeName:font}].width;};
    double max=w-left-24-width(_detail);
    if(width(title)>max){
        while(title.length&&width(title)>max-13.)title=[title substringToIndex:title.length-1];
        title=[title stringByAppendingString:@"…"];
    }
    label(title,{left,h*.5-8},13.,NSColor.whiteColor);
    label(_detail,{w-11-width(_detail),h*.5-8},13.,_chosen?deck::amber():deck::mint());
}
@end

@interface SDTaskPlanner : NSView<NSSearchFieldDelegate> {
@public SDPlanningChart *chart;
}
-(instancetype)initWithLand:(const Land&)land flight:(const Flight&)f controls:(instrument::Controls&)nav places:(NSString*)path;
-(void)forecastFor:(const Weather&)weather;
-(void)apply:(instrument::Controls&)nav;
-(BOOL)releaseAtStart;
@end

@implementation SDTaskPlanner {
    const Land *_land;
    instrument::Controls *_nav;
    NSString *_path;
    NSSearchField *_search;
    NSSegmentedControl *_filter;
    NSTextField *_count,*_total,*_status,*_hint,*_where;
    NSButton *_sync,*_circuit,*_clear,*_remove,*_up,*_down,*_launch;
    __weak NSButton *_accept;
    NSScrollView *_scroller;
    NSView *_rows,*_matches;
    NSMutableArray<SDRouteRow*> *_buttons;
    std::vector<int> _found;
    NSPopUpButton *_mapLayer,*_slice;
    int _flightMSL;
    NSSegmentedControl *_hour;
    NSTextField *_key;
    double _seconds;
    uint64_t _revision;
    BOOL _fromLaunch;
    std::unique_ptr<planning::outlook::Worker> _worker;
    std::array<std::shared_ptr<planning::outlook::Grid>,6*planning::outlook::Count> _grids;
}
-(NSButton*)button:(NSString*)title at:(NSRect)r action:(SEL)sel{
    NSButton *btn=[NSButton buttonWithTitle:title target:self action:sel];btn.frame=r;[self addSubview:btn];return btn;
}
-(instancetype)initWithLand:(const Land&)land flight:(const Flight&)f controls:(instrument::Controls&)nav places:(NSString*)path{
    if(!(self=[super initWithFrame:NSMakeRect(0,0,948,474)]))return nil;
    _land=&land;_nav=&nav;_path=path;_seconds=f.time;
    deck::rule(self,NSMakeRect(629,8,1,452));
    _search=[[NSSearchField alloc]initWithFrame:NSMakeRect(0,431,355,28)];
    _search.placeholderString=@"Search a place or BGA code";_search.delegate=self;
    _search.target=self;_search.action=@selector(searchAction:);
    _search.sendsWholeSearchString=YES;
    [self addSubview:_search];
    _filter=[NSSegmentedControl segmentedControlWithLabels:@[@"All",@"Turnpoints",@"Places"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(filter:)];
    _filter.frame=NSMakeRect(367,430,246,29);_filter.selectedSegment=0;[self addSubview:_filter];
    chart=[[SDPlanningChart alloc]initWithFrame:NSMakeRect(0,139,612,278)];
    chart->task=nav.task;chart->aircraftX=f.x;chart->aircraftY=f.y;chart->bearing=f.hdg;
    [chart prepare:land places:path];[chart loadAirspace:path];[self addSubview:chart];
    __weak SDTaskPlanner *weak=self;
    chart.addPoint=^(const instrument::Site& p){[weak append:p];};
    auto plus=[self button:@"+" at:NSMakeRect(-5,98,44,30) action:@selector(changeScale:)];
    plus.tag=1;plus.toolTip=@"Zoom in";
    auto minus=[self button:@"−" at:NSMakeRect(32,98,44,30) action:@selector(changeScale:)];
    minus.tag=-1;minus.toolTip=@"Zoom out";
    [self button:@"Full map" at:NSMakeRect(75,98,91,30) action:@selector(fit:)];
    [self button:@"Fit task" at:NSMakeRect(162,98,91,30) action:@selector(fit:)].tag=1;
    _mapLayer=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(257,98,145,30) pullsDown:NO];
    [_mapLayer addItemsWithTitles:@[@"Terrain",@"Thermal areas",@"Ridge lift",@"Cloud & rain",@"Airspace"]];
    _mapLayer.target=self;_mapLayer.action=@selector(updateForecast:);
    _mapLayer.toolTip=@"Terrain, simulated weather or current UK AIP layers";[_mapLayer setAccessibilityLabel:@"Map layer"];
    [self addSubview:_mapLayer];
    _hour=[NSSegmentedControl segmentedControlWithLabels:@[@"Now",@"+30 min",@"+1 hr"]
        trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(updateForecast:)];
    _hour.frame=NSMakeRect(409,98,205,30);_hour.selectedSegment=0;_hour.hidden=YES;
    [_hour setAccessibilityLabel:@"Forecast time"];[self addSubview:_hour];
    _key=deck::label(self,@"◆ BGA     ● Place     ✈ Glider",409,105,202,12,deck::mint(),NSFontWeightMedium);
    _key.alignment=NSTextAlignmentRight;
    _flightMSL=skychart::sliceFeet(british::feet(f.z));
    _slice=[[NSPopUpButton alloc]initWithFrame:_hour.frame pullsDown:NO];
    [_slice addItemsWithTitles:skychart::levels(_flightMSL)];
    [_slice setAccessibilityLabel:@"Airspace height filter"];
    _slice.target=self;_slice.action=@selector(updateForecast:);_slice.hidden=YES;
    [self addSubview:_slice];
    chart.readout=^(NSString *text){[weak showReading:text];};
    _hint=deck::label(self,@"",0,75,610,12.5,NSColor.labelColor,NSFontWeightMedium);
    deck::rule(self,NSMakeRect(0,64,611,1));
    _status=deck::label(self,@"",0,34,271,12.5,deck::mint(),NSFontWeightMedium);
    _sync=[self button:@"Update BGA" at:NSMakeRect(268,28,122,30) action:@selector(sync:)];
    _sync.toolTip=@"Check the Worldwide Soaring Turnpoint Exchange for a new regional BGA list";
    _where=deck::label(self,@"",404,34,210,12,NSColor.secondaryLabelColor);
    _where.alignment=NSTextAlignmentRight;
    deck::label(self,@"GeoNames  ·  CC BY 4.0      /      BGA via the Worldwide Soaring Turnpoint Exchange",0,7,614,11,NSColor.secondaryLabelColor);
    auto menu=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(642,423,175,29) pullsDown:YES];
    [menu addItemWithTitle:@"Routes & scenery"];
    menu.autoenablesItems=NO;
    int tag=1;
    auto choices=[&](NSString *title,const auto& list){
        [menu addItemWithTitle:title];menu.lastItem.enabled=NO;
        for(const auto& circuit:list){
            instrument::Task example;example.points=circuit.points;
            [menu addItemWithTitle:[NSString stringWithFormat:@"%s   ·   %.0f km",circuit.title,example.length()*.001]];
            menu.lastItem.tag=tag++;menu.lastItem.indentationLevel=1;
        }
    };
    choices(@"From Lasham",xc::circuits);
    [menu.menu addItem:NSMenuItem.separatorItem];
    choices(@"Scenic starts",xc::visits);
    menu.target=self;menu.action=@selector(xcRoute:);
    menu.toolTip=@"Choose a circuit or start near a landmark. Undo changes restores the current flight’s task.";
    [self addSubview:menu];
    _total=deck::label(self,@"",817,428,129,21,deck::amber(),NSFontWeightSemibold);_total.alignment=NSTextAlignmentRight;
    _count=deck::label(self,@"",648,404,300,12.5,NSColor.secondaryLabelColor);
    _scroller=[[NSScrollView alloc]initWithFrame:NSMakeRect(648,166,300,228)];
    _scroller.drawsBackground=NO;_scroller.hasVerticalScroller=YES;_scroller.autohidesScrollers=YES;
    _rows=[[NSView alloc]initWithFrame:_scroller.bounds];[_scroller setDocumentView:_rows];[self addSubview:_scroller];
    _buttons=[NSMutableArray array];
    _up=[self button:@"↑" at:NSMakeRect(642,128,44,31) action:@selector(shiftPoint:)];_up.tag=-1;_up.toolTip=@"Move point earlier";
    _down=[self button:@"↓" at:NSMakeRect(679,128,44,31) action:@selector(shiftPoint:)];_down.tag=1;_down.toolTip=@"Move point later";
    _remove=[self button:@"Remove" at:NSMakeRect(720,128,96,31) action:@selector(remove:)];
    _clear=[self button:@"Clear task" at:NSMakeRect(832,128,121,31) action:@selector(clear:)];
    _circuit=[self button:@"Return to start" at:NSMakeRect(642,91,159,31) action:@selector(closeCourse:)];
    [self button:@"Undo changes" at:NSMakeRect(803,91,150,31) action:@selector(undoAll:)];
    deck::rule(self,NSMakeRect(648,82,299,1));
    _launch=[NSButton checkboxWithTitle:@"New flight at start  ·  2,500 ft AGL" target:self action:@selector(launchChanged:)];
    _launch.frame=NSMakeRect(647,48,302,26);[self addSubview:_launch];
    deck::label(self,@"Unticked keeps the current flight and track.",648,28,302,12,NSColor.secondaryLabelColor);
    deck::label(self,@"Task points advance within 500 m.",648,7,302,12,NSColor.secondaryLabelColor);
    _matches=[[NSView alloc]initWithFrame:NSZeroRect];_matches.wantsLayer=YES;
    _matches.layer.backgroundColor=deck::navy().CGColor;_matches.layer.cornerRadius=8;
    _matches.layer.borderWidth=1.;_matches.layer.borderColor=planning::rgb(0x426071).CGColor;
    _matches.hidden=YES;[self addSubview:_matches];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(reload:) name:cup::update object:nil];
    [self reload:nil];
    chart->selected=chart->task.active()?int(chart->task.index()):-1;
    [self rebuild];return self;
}
-(void)showReading:(NSString*)text{
    using namespace planning::outlook;
    if(text)_hint.stringValue=text;
    else if(chart->airLayer)_hint.stringValue=!chart->atlas->current(time(nullptr))?@"Select Airspace again to load the current UK AIP.": [NSString stringWithFormat:@"UK AIP  ·  %@. Hover for limits. No live status. FL nominal.",skychart::dates(chart->atlas->effective)];
    else if(chart->forecastLayer==Terrain)_hint.stringValue=@"Click to add a point. Drag to pan, scroll to zoom or hold Option to drop an exact pin.";
    else if(!chart->forecast)_hint.stringValue=@"Calculating conditions for this flight… You can still pan, zoom and plan your route.";
    else if(chart->forecastLayer==Climb)
        _hint.stringValue=chart->forecast->sources?@"Warmer colours favour sustained lift at 2,000 ft MSL. Hover for nearby cores or zoom in.":@"No distinct thermals at 2,000 ft MSL. Try the ridge layer or a different time.";
    else if(chart->forecastLayer==Slope)
        _hint.stringValue=@"Amber rises, blue sinks. Lift at 120 m above the slope changes as lulls move through.";
    else _hint.stringValue=@"Hover for low cloud, surface mist and rain. Blue shows rain, orange to red shows heavy rain.";
}
-(void)forecastFor:(const Weather&)weather{
    chart->air=weather;_grids={};[self updateForecast:nil];
}
-(void)displayGrid:(const std::shared_ptr<planning::outlook::Grid>&)grid{
    using namespace planning::outlook;
    chart->forecast=grid;
    auto rep=[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:nil pixelsWide:Grid::width pixelsHigh:Grid::height
        bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
        bytesPerRow:4*Grid::width bitsPerPixel:32];
    memcpy(rep.bitmapData,grid->ink.data(),grid->ink.size()*sizeof(Pixel));
    chart->wash=[[NSImage alloc]initWithSize:NSMakeSize(Grid::width,Grid::height)];
    [chart->wash addRepresentation:rep];chart.needsDisplay=YES;
    [self showReading:nil];
}
-(void)updateForecast:(id)sender{
    using namespace planning::outlook;
    _fromLaunch=self.releaseAtStart;
    bool showAir=_mapLayer.indexOfSelectedItem==4;
    if(showAir&&(!chart->airLayer||!chart->atlas->current(time(nullptr)))){
        if(!chart->atlas->current(time(nullptr))){
            if(skychart::manage())[chart loadAirspace:nil];
            else{[_mapLayer selectItemAtIndex:0];[self updateForecast:nil];return;}
        }
        if(chart->task.points.size()>1)[chart fit:YES];
        else [chart centre:{chart->aircraftX,chart->aircraftY} scale:134.];
    }
    chart->airLayer=showAir;
    chart->altitude=skychart::level(int(_slice.indexOfSelectedItem),_flightMSL);
    _slice.hidden=!showAir;
    auto kind=showAir?Terrain:Layer(_mapLayer.indexOfSelectedItem);chart->forecastLayer=kind;
    _hour.hidden=kind==Terrain;
    [_hour setLabel:(_fromLaunch?@"Start":@"Now") forSegment:0];
    _key.hidden=showAir||!_hour.hidden;
    _key.stringValue=@"◆ BGA     ● Place     ✈ Glider";
    auto revision=++_revision;
    chart->wash=nil;chart->forecast.reset();chart.needsDisplay=YES;
    if(sender)[self dismissMatches];
    [self showReading:nil];
    if(kind==Terrain)return;
    int delta=_hour.hidden?0:int(_hour.selectedSegment);
    double t=(_fromLaunch?0.:_seconds)+delta*1800.;
    chart->horizon=t;
    int slot=6*kind+delta+(_fromLaunch&&_seconds>0.?3:0);
    if(_grids[slot]){[self displayGrid:_grids[slot]];return;}
    if(!_worker)_worker=std::make_unique<Worker>();
    auto result=std::make_shared<Grid>();
    __weak SDTaskPlanner *weak=self;
    void (^finish)(void)=^{
        SDTaskPlanner *page=weak;
        if(!page||revision!=page->_revision)return;
        page->_grids[slot]=result;
        [page displayGrid:result];
    };
    _worker->submit([result,land=_land,w=chart->air,t,kind,finish]{
        result->calculate(*land,w,t,kind);
        dispatch_async(dispatch_get_main_queue(),finish);
    });
}
-(void)reload:(id)sender{
    cup::publish(*_nav);chart->entries=planning::catalogue(*_land,_path);
    _status.stringValue=cup::report();_sync.enabled=!cup::fetching;
    _where.stringValue=[NSString stringWithFormat:@"%zu locations on this map",chart->entries.size()];
    chart.needsDisplay=YES;[self results];
}
-(void)sync:(id)sender{
    cup::refresh(*_land,true);_sync.enabled=NO;_status.stringValue=cup::report();
}
-(void)setAcceptButton:(NSButton*)button{
    // Return belongs to search while planning. Setting a route, especially
    // starting a new flight, requires the pilot to click the action.
    _accept=button;
    [self launchChanged:nil];
}
-(void)launchChanged:(id)sender{
    _accept.title=self.releaseAtStart?@"Replace flight":@"Set task";
    if(_fromLaunch!=self.releaseAtStart)[self updateForecast:nil];
}
-(void)filter:(id)sender{
    chart->filter=int(_filter.selectedSegment);chart.needsDisplay=YES;[self results];
}
-(void)fit:(NSButton*)sender{[chart fit:sender.tag!=0];[self dismissMatches];}
-(void)changeScale:(NSButton*)sender{[chart zoom:sender.tag==1?.62:1.62 anchor:NSMakePoint(NSMidX(chart.bounds),NSMidY(chart.bounds))];}
-(void)controlTextDidChange:(NSNotification*)note{[self results];}
-(void)searchAction:(id)sender{if(_search.stringValue.length)[self acceptFirst];else [self results];}
-(BOOL)control:(NSControl*)control textView:(NSTextView*)view doCommandBySelector:(SEL)sel{
    if(sel==@selector(insertNewline:)&&_search.stringValue.length){[self acceptFirst];return YES;}
    if(sel==@selector(cancelOperation:)&&_search.stringValue.length){[self dismissMatches];return YES;}
    return NO;
}
-(void)acceptFirst{
    [self results];if(!_found.empty())[self chooseIndex:_found.front()];
}
-(void)dismissMatches{_search.stringValue=@"";_matches.hidden=YES;_found.clear();}
-(void)results{
    _found=planning::search(chart->entries,_search.stringValue,chart->filter);
    for(NSView *v in _matches.subviews.copy)[v removeFromSuperview];
    _matches.hidden=!cup::trim(_search.stringValue).length;
    if(_matches.hidden)return;
    int n=std::min(7,int(_found.size())),h=std::max(1,n)*33+12;
    _matches.frame=NSMakeRect(0,427-h,400,h);
    if(!n)deck::label(_matches,@"No matches. Try a shorter name or select All.",12,12,375,13);
    for(int i=0;i<n;i++){
        auto& e=chart->entries[_found[i]];
        SDRouteRow *row=[[SDRouteRow alloc]initWithFrame:NSMakeRect(6,h-39-i*33,388,33)];
        row.caption=planning::name(e.p);row.chosen=i==0;
        row.detail=e.type==planning::town||e.type==planning::hill?planning::kind(e.type):
            [NSString stringWithFormat:@"%@   ·   %s",planning::kind(e.type),e.p.code];
        [row setAccessibilityLabel:[NSString stringWithFormat:@"Add %@, %@",row.caption,row.detail]];
        row.tag=_found[i];row.target=self;row.action=@selector(choose:);[_matches addSubview:row];
    }
}
-(void)choose:(NSButton*)sender{[self chooseIndex:int(sender.tag)];}
-(void)chooseIndex:(int)i{
    if(i<0||i>=int(chart->entries.size()))return;
    auto p=chart->entries[i].p;[self append:p];[chart fit:YES];[self.window makeFirstResponder:_search];
}
-(void)rebuild{
    using namespace planning;
    for(NSView *v in _rows.subviews.copy)[v removeFromSuperview];
    [_buttons removeAllObjects];
    auto& route=chart->task.points;
    int n=int(route.size()),k=chart->selected;
    _total.stringValue=[NSString stringWithFormat:@"%.1f km",chart->task.length()*.001];
    _count.stringValue=n==1?@"Direct to one point":n==2?@"2 points   ·   1 leg   ·   500 m radius":n?[NSString stringWithFormat:@"%d points   ·   %d legs   ·   500 m radius",n,std::max(0,n-1)]:@"Choose your first point";
    _clear.enabled=n>0;_remove.enabled=k>=0&&k<n;
    _up.enabled=k>0;_down.enabled=k>=0&&k+1<n;
    _launch.enabled=n>0;if(!n)_launch.state=NSControlStateValueOff;
    [self launchChanged:nil];
    _circuit.enabled=n>1&&n<int(Task::capacity)&&Task::distance(route.front(),route.back())>2.;
    [self showReading:nil];
    int height=std::max(228,38*n);
    _rows.frame=NSMakeRect(0,0,NSWidth(_scroller.contentView.bounds),height);
    if(!n){
        deck::label(_rows,@"Plan a cross-country flight",0,168,286,16,deck::mint(),NSFontWeightMedium);
        deck::label(_rows,@"Search for a name or tap the map.",0,135,292,13);
        deck::label(_rows,@"Add more points to build your legs.",0,111,292,13);
        deck::label(_rows,@"Return to start closes the circuit.",0,87,292,13);
        auto here=[NSButton buttonWithTitle:@"Start here" target:self action:@selector(useGlider:)];
        here.frame=NSMakeRect(-5,24,118,32);here.toolTip=@"Use the glider’s current position as the first point";
        [_rows addSubview:here];
        auto sample=[NSButton buttonWithTitle:@"Example circuit" target:self action:@selector(example:)];
        sample.frame=NSMakeRect(116,24,166,32);sample.toolTip=@"Chanctonbury Ring to Petworth and Ditchling, then home";
        sample.enabled=chart->entries.size()>100;[_rows addSubview:sample];
    }
    for(int i=0;i<n;i++){
        auto& p=route[i];
        auto b=[[SDRouteRow alloc]initWithFrame:NSMakeRect(0,height-38*(i+1),NSWidth(_rows.bounds)-10,38)];
        b.number=[NSString stringWithFormat:@"%d",i+1];
        b.caption=name(p);b.detail=i?[NSString stringWithFormat:@"%.1f km",Task::distance(p,route[i-1])*.001]:@"Start";
        b.chosen=i==k;b.tag=i;b.target=self;b.action=@selector(select:);
        b.toolTip=[NSString stringWithFormat:@"%@    ·    %.0f ft MSL",name(p),british::feet(_land->height(p.x,p.y))];
        [b setAccessibilityLabel:[NSString stringWithFormat:@"%@  %@  %@",b.number,b.caption,b.detail]];
        [_buttons addObject:b];[_rows addSubview:b];
    }
    if(k>=0&&k<n){
        [_rows scrollRectToVisible:_buttons[k].frame];
        const auto& p=route[k];
        auto pos=simtrack::position(p.x,p.y);
        _hint.stringValue=[NSString stringWithFormat:@"%@     ·     %.4f° N   %.4f° %@     ·     %.0f ft MSL",name(p),pos.lat,fabs(pos.lon),pos.lon<0?@"W":@"E",british::feet(_land->height(p.x,p.y))];
    }
    chart.needsDisplay=YES;
}
-(void)useGlider:(id)sender{
    instrument::Site p{"Departure",chart->aircraftX,chart->aircraftY,"HOME"};
    if(!_land->within(p.x,p.y)){_hint.stringValue=@"Your glider is beyond the edge of the map.";return;}
    [self append:p];[chart focus:p];
}
-(void)xcRoute:(NSPopUpButton*)sender{
    auto index=sender.selectedTag-1;
    if(index<0||size_t(index)>=xc::circuits.size()+xc::visits.size())return;
    const auto& route=xc::example(index);
    for(const auto& p:route.points)if(!_land->within(p.x,p.y)){
        _hint.stringValue=@"This circuit needs the complete Atlas scenery.";return;
    }
    chart->task={};chart->task.points=route.points;chart->selected=0;
    [self dismissMatches];[self rebuild];[chart fit:YES];
}
-(void)example:(id)sender{
    std::vector<instrument::Site> draft;
    for(NSString *name in @[@"Chanctonbury Ring",@"Petworth",@"Ditchling"]){
        auto found=planning::search(chart->entries,name,2);
        if(found.empty()){_hint.stringValue=@"Example points are outside this map.";return;}
        draft.push_back(chart->entries[found.front()].p);
    }
    draft.push_back(draft.front());
    chart->task.points=std::move(draft);chart->selected=0;
    [self dismissMatches];[self rebuild];[chart fit:YES];
}
-(void)append:(const instrument::Site&)p{
    auto q=p;
    [self dismissMatches];
    auto& t=chart->task;
    if(t.points.size()>=instrument::Task::capacity){_hint.stringValue=@"This task already has 16 points. Remove a point before adding another.";return;}
    if(t.active()&&instrument::Task::distance(t.points.back(),q)<2.){
        _hint.stringValue=@"That point is already the last point in the task.";return;
    }
    t.points.push_back(q);chart->selected=int(t.points.size())-1;
    [self rebuild];
}
-(void)select:(NSButton*)b{
    chart->selected=int(b.tag);[self dismissMatches];[self rebuild];[chart focus:chart->task.points.at(b.tag)];
}
-(void)shiftPoint:(NSButton*)b{
    int i=chart->selected,j=i+int(b.tag);
    if(i<0||j<0||j>=int(chart->task.points.size()))return;
    std::swap(chart->task.points[i],chart->task.points[j]);chart->selected=j;[self rebuild];
}
-(void)remove:(id)sender{
    int i=chart->selected;auto& v=chart->task.points;if(i<0||i>=int(v.size()))return;
    v.erase(v.begin()+i);chart->selected=std::min(i,int(v.size())-1);[self rebuild];
}
-(void)closeCourse:(id)sender{
    if(chart->task.active()){[self append:chart->task.points.front()];[chart fit:YES];}
}
-(void)clear:(id)sender{chart->task={};chart->selected=-1;[self rebuild];}
-(void)undoAll:(id)sender{
    chart->task=_nav->task;chart->selected=chart->task.active()?int(chart->task.index()):-1;
    [self dismissMatches];[self rebuild];[chart fit:YES];
}
-(BOOL)releaseAtStart{return chart->task.active()&&_launch.state==NSControlStateValueOn;}
-(void)apply:(instrument::Controls&)nav{
    // Keep all previously achieved points when only future legs changed.
    auto& t=chart->task;size_t done=0;
    while(done<nav.task.visits.size()&&done<t.points.size()&&
          instrument::Task::distance(t.points[done],nav.task.points[done])<2.)done++;
    t.visits=nav.task.visits;t.visits.resize(done);t.lastTime=-1;
    nav.task=t;nav.enabled=true;nav.overview=false;nav.zoom=1.;
    planning::save(nav.task);
}
@end
