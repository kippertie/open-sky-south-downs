#pragma once
// Store only arrangements for the preview. Camera, aircraft, weather and
// rendering choices (including haze) are deliberately outside this record.
namespace weatherlab {
inline NSString* const panelKey=@"WeatherPanelLayout1";
inline NSDictionary* panelRecord(const Observer& o){
    NSMutableArray* panes=[NSMutableArray array];
    for(int i=0;i<paneCount;i++){
        const auto& p=o.panels.prefs[i];
        [panes addObject:@[@(p.placed),@(p.u),@(p.v),@(p.width),@(p.height),@(o.folded(i))]];
    }
    return @{@"panels":panes,@"compact":@(o.compact)};
}
inline void readPanels(Observer& o,NSDictionary* saved){
    NSArray* entries=saved[@"panels"];
    if(![entries isKindOfClass:NSArray.class]||entries.count!=paneCount)return;
    PanelSettings data{};
    for(int i=0;i<paneCount;i++){
        NSArray* a=entries[i];
        if(![a isKindOfClass:NSArray.class]||a.count!=6)return;
        for(id v in a)if(![v isKindOfClass:NSNumber.class])return;
        auto& p=data.prefs[i];
        p={ [a[1] doubleValue],[a[2] doubleValue],[a[3] doubleValue],[a[4] doubleValue],
            bool([a[0] boolValue]),bool([a[5] boolValue]) };
        if(!std::isfinite(p.u+p.v+p.width+p.height)||p.u<0||p.v<0||p.u>1||p.v>1||
           (p.placed&&(p.width<1||p.height<1)))return;
    }
    if(![saved[@"compact"] isKindOfClass:NSNumber.class])return;
    o.compact=[saved[@"compact"] boolValue];o.setupVisible=!data.prefs[SetupPane].folded;
    data.prefs[SetupPane].folded=false;
    o.panels=data;
}
inline void positionDraft(NSView* view,const Observer& o,NSSize size){
    double k=panelScale(size.width,size.height);
    if(k<=0||!view)return;
    auto r=o.layout(size.width/k,size.height/k).nativeSetup();
    NSRect frame=NSMakeRect(k*r.x,k*r.y,k*r.w,k*r.h);
    if(!NSEqualRects(frame,view.frame)){
        view.frame=frame;view.bounds=NSMakeRect(0,0,342,570);
    }
    view.hidden=o.clean||o.help||!o.setupVisible;
}
}
