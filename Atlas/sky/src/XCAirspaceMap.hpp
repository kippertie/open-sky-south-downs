#pragma once
#include "XCSection.hpp"
#include "FlightSheet.hpp"
@interface SDXCAirspaceMap:NSView{
@public
    SDPlanningChart *chart;
    SDXCSection *section;
    NSPopUpButton *slice;
    NSButton *overlay;
}
-(instancetype)initWithLand:(const Land&)land flight:(const Flight&)f controls:(const instrument::Controls&)nav places:(NSString*)path;
-(void)selectPin:(NSPoint)point;
-(void)filter:(id)sender;
@end
@implementation SDXCAirspaceMap {
    NSMutableArray<NSButton*> *_switches;
    int _height;
    NSScrollView *_scroll;
    NSTextField *_position,*_count,*_sectionLabel,*_edition,*_publisher;
    const Land *_ground;
}
-(instancetype)initWithLand:(const Land&)land flight:(const Flight&)f controls:(const instrument::Controls&)nav places:(NSString*)path{
    if(!(self=[super initWithFrame:NSMakeRect(0,0,948,474)]))return nil;
    _height=skychart::sliceFeet(british::feet(f.z));_ground=&land;
    chart=[[SDPlanningChart alloc]initWithFrame:NSMakeRect(0,140,645,293)];
    chart->aircraftX=f.x;chart->aircraftY=f.y;chart->bearing=f.hdg;
    chart->task=nav.task;
    [chart prepare:land places:path];[chart loadAirspace:path];
    chart->airLayer=chart->inspectMode=true;chart->entries=planning::catalogue(land,path);
    [chart setAccessibilityLabel:@"Simulation airspace. Click to inspect the column. Drag to pan."];
    [self addSubview:chart];
    __weak SDXCAirspaceMap *weak=self;
    chart.inspect=^(NSPoint p){[weak selectPin:p];};
    slice=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(-3,440,191,30) pullsDown:NO];
    [slice addItemsWithTitles:skychart::levels(_height)];
    [slice setAccessibilityLabel:@"Airspace height filter"];
    slice.target=self;slice.action=@selector(filter:);[self addSubview:slice];
    auto button=[&](NSString *title,int tag,double x,double w){
        auto btn=[NSButton buttonWithTitle:title target:self action:@selector(focus:)];
        btn.frame=NSMakeRect(x,440,w,30);btn.tag=tag;[self addSubview:btn];return btn;
    };
    button(@"＋",1,194,35);button(@"−",2,235,35);button(@"Full map",3,276,87);
    button(@"Fit task",4,369,83).enabled=nav.task.points.size()>1;
    button(@"Lasham",5,458,88);button(@"Glider",6,552,96);
    section=[[SDXCSection alloc]initWithFrame:NSMakeRect(0,5,645,101)];
    section->map=chart;section->terrain=&land;
    for(auto& p:nav.task.points)section->nodes.push_back({p.x,p.y});
    BOOL route=section.length>10.;
    chart->showTransect=!route;chart->transect={f.x,f.y};
    if(!route)section->nodes={{f.x-40000.,f.y},{f.x+40000.,f.y}};
    [self addSubview:section];
    _sectionLabel=deck::label(self,route?@"Task profile":@"West to east  ·  dashed line through glider",1,111,328,13,deck::mint(),NSFontWeightSemibold);
    auto note=deck::label(self,@"ft MSL  /  km      ·      Click the profile to inspect",300,111,345,12,NSColor.secondaryLabelColor);
    note.alignment=NSTextAlignmentRight;
    deck::rule(self,NSMakeRect(659,6,1,462));
    _switches=[NSMutableArray array];
    int index=0;
    for(NSString *name in @[@"Controlled",@"Danger & restricted",@"ATZ",@"TMZ & RMZ"]){
        NSButton *box=[NSButton checkboxWithTitle:name target:self action:@selector(filter:)];
        box.state=NSControlStateValueOn;
        box.frame=NSMakeRect(index<2?673:830,index%2?419:445,index<2?157:124,23);
        box.font=[NSFont systemFontOfSize:12 weight:NSFontWeightMedium];
        box.contentTintColor=skychart::rgb(std::array<unsigned,4>{0x89d4ff,0xff8987,0xffc070,0xdab1ff}[index]);
        box.attributedTitle=[[NSAttributedString alloc]initWithString:name attributes:@{NSFontAttributeName:box.font,NSForegroundColorAttributeName:box.contentTintColor}];
        [self addSubview:box];[_switches addObject:box];index++;
    }
    deck::rule(self,NSMakeRect(675,412,273,1));
    _count=deck::label(self,@"",675,382,274,16,NSColor.whiteColor,NSFontWeightSemibold);
    _position=deck::label(self,@"",675,361,274,11.5,NSColor.secondaryLabelColor);
    _scroll=[[NSScrollView alloc]initWithFrame:NSMakeRect(674,122,274,231)];
    _scroll.hasVerticalScroller=YES;_scroll.autohidesScrollers=YES;_scroll.drawsBackground=NO;
    [self addSubview:_scroll];
    deck::rule(self,NSMakeRect(675,113,273,1));
    overlay=[NSButton checkboxWithTitle:@"Show airspace on the N1 map" target:nil action:nil];
    overlay.frame=NSMakeRect(673,84,275,24);overlay.enabled=chart->atlas&&!chart->atlas->zones.empty();
    overlay.state=overlay.enabled&&nav.airspace?NSControlStateValueOn:NSControlStateValueOff;
    [self addSubview:overlay];
    auto data=chart->atlas;
    _edition=deck::label(self,data->zones.empty()?@"No current UK AIP":skychart::dates(data->effective),675,63,275,12.,deck::mint(),NSFontWeightMedium);
    deck::label(self,@"No NOTAMs, live times or MATZ. FL nominal.",675,39,275,11.5,deck::amber());
    _publisher=deck::label(self,[NSString stringWithFormat:@"NATS UK AIP   ·   %zu layers   ·   Sim only",data->zones.size()],675,16,275,11.5,NSColor.secondaryLabelColor);
    [chart centre:{f.x,f.y} scale:145.];
    [self selectPin:{f.x,f.y}];
    if(!route)section->cursor=.5;
    return self;
}
-(void)recenterSection:(NSPoint)p name:(NSString*)name{
    if(!chart->showTransect)return;
    chart->transect=p;
    section->nodes={{p.x-40000.,p.y},{p.x+40000.,p.y}};
    _sectionLabel.stringValue=[@"West to east  ·  " stringByAppendingString:name];
    section->cursor=.5;section.needsDisplay=YES;
}
-(void)focus:(NSButton*)button{
    switch(button.tag){
        case 1:case 2:[chart zoom:button.tag==1?.63:1.59 anchor:{NSMidX(chart.bounds),NSMidY(chart.bounds)}];break;
        case 3:case 4:[chart fit:button.tag==4];break;
        default:{
            NSPoint p=button.tag==5?NSMakePoint(-34225.,35582.):NSMakePoint(chart->aircraftX,chart->aircraftY);
            [chart centre:p scale:145.];[self selectPin:p];[self recenterSection:p name:button.tag==5?@"Lasham":@"glider"];break;
        }
    }
}
-(void)filter:(id)sender{
    chart->groups=0;
    for(int i=0;i<int(_switches.count);++i)if(_switches[i].state==NSControlStateValueOn)chart->groups|=1<<i;
    chart->altitude=skychart::level(int(slice.indexOfSelectedItem),_height);
    double prior=section->cursor;
    [self selectPin:chart->pin];section->cursor=prior;
}
-(void)selectPin:(NSPoint)point{
    chart->pin=point;chart.needsDisplay=YES;
    section->cursor=-1.;section.needsDisplay=YES;
    bool outside=!_ground->within(point.x,point.y);
    bool empty=!chart->atlas||!chart->atlas->current(time(nullptr));
    if(empty){
        _edition.stringValue=@"No current UK AIP";
        _publisher.stringValue=@"Reopen Airspace map to update.";
        overlay.state=NSControlStateValueOff;overlay.enabled=NO;
    }
    std::vector<const skychart::Volume*> hits;
    double ground=outside?0.:british::feet(_ground->height(point.x,point.y));
    if(!outside&&!empty)for(auto& v:chart->atlas->zones)
        if(skychart::atGround(v,chart->altitude,chart->groups,ground)&&v.contains(point))hits.push_back(&v);
    std::stable_sort(hits.begin(),hits.end(),[&](auto a,auto b){
        return a->floorAt(ground)<b->floorAt(ground);
    });
    _count.stringValue=empty?@"Airspace layer unavailable":outside?@"Outside scenery":!chart->groups?@"Layers hidden":
      [NSString stringWithFormat:@"%zu %@ at the pin",hits.size(),hits.size()==1?@"layer":@"layers"];
    _position.stringValue=outside?@"Choose a point over the terrain":[NSString stringWithFormat:@"E %.0f   N %.0f    ·    Ground %.0f ft",point.x+502000.,point.y+108000.,british::feet(_ground->height(point.x,point.y))];
    double h=std::max(231.,hits.size()*72.),w=NSWidth(_scroll.contentView.bounds)-3.;
    auto v=[[NSView alloc]initWithFrame:NSMakeRect(0,0,w,h)];
    if(hits.empty()){
        deck::label(v,empty?@"Reopen the map to load the UK AIP.":@"Click the map or the section below it.",1,h-34,w,12.5,deck::mint());
        deck::label(v,empty?@"The previous cycle has ended.":@"Only layers matching the filters appear.",1,h-56,w,12,NSColor.secondaryLabelColor);
        deck::label(v,@"An empty list does not imply clearance.",1,h-78,w,12,NSColor.secondaryLabelColor);
    }
    int i=0;
    for(auto z:hits){
        auto col=skychart::rgb(z->colour());double top=h-(i++)*72.;
        auto title=deck::label(v,z->name,1,top-22,w-6,13.,col,NSFontWeightSemibold);title.toolTip=z->title();
        deck::label(v,z->limits(),1,top-42,w-6,13,NSColor.whiteColor,NSFontWeightMedium);
        NSString *kind=z->category.length?[NSString stringWithFormat:@"%@  ·  Class %@",z->kind,z->category]:z->kind;
        NSString *info=z->flags.length?[NSString stringWithFormat:@"%@  ·  %@",kind,z->flags]:kind;
        deck::label(v,info,1,top-60,w-6,11.5,NSColor.secondaryLabelColor);
        deck::rule(v,NSMakeRect(1,top-67,w-8,1));
    }
    _scroll.documentView=v;[v scrollPoint:NSMakePoint(0,h-NSHeight(_scroll.contentView.bounds))];
}
@end
