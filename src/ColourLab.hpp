#pragma once
#import <Cocoa/Cocoa.h>
#include "CameraLook.hpp"

// Sliders display familiar units. The stored values stay in renderer units.
namespace graphics {
struct Knob {
    const char *name;
    const char *key;
    float lo,hi,scale;
    float &(*value)(Look&);
};
inline constexpr Knob knobs[]={
    {"LUT gain","EV",-2,2,1,[](Look& l)->float&{return l.tone.exposure;}},
    {"Contrast","Contrast",50,165,100,[](Look& l)->float&{return l.tone.contrast;}},
    {"Shadows","Shadows",-20,20,100,[](Look& l)->float&{return l.tone.shadows;}},
    {"Highlights","Highlights",-35,35,100,[](Look& l)->float&{return l.tone.highlights;}},
    {"Saturation","Saturation",0,175,100,[](Look& l)->float&{return l.tone.saturation;}},
    {"Warmth","Warmth",-100,100,100,[](Look& l)->float&{return l.tone.warmth;}},
    {"Vignette","Vignette",0,45,100,[](Look& l)->float&{return l.vignette;}},
    {"Grain","Grain",0,100,1250,[](Look& l)->float&{return l.grain;}},
    {"Canopy wear","Canopy",0,200,100,[](Look& l)->float&{return l.canopy;}},
    {"Reflections","Reflections",0,300,100,[](Look& l)->float&{return l.reflections;}},
    {"Exposure","SceneEV",Look::minEV,Look::maxEV,1,[](Look& l)->float&{return l.sceneEV;}},
    {"Response","Response",.2f,2.5f,1,[](Look& l)->float&{return l.autoSpeed;}},
    {"Sensor range","SensorStops",Look::minStops,Look::maxStops,1,[](Look& l)->float&{return l.sensorStops;}}
};
constexpr int colourCount=6,knobCount=sizeof(knobs)/sizeof(Knob),sceneStops=10,response=11,sensorRange=12;
inline void saveColour(Look& look,NSUserDefaults *prefs){
    NSMutableDictionary *saved=[NSMutableDictionary dictionary];
    for(auto &k:knobs)saved[@(k.key)]=@(k.value(look));
    saved[@"AutoExposure"]=@(look.autoExposure);
    saved[@"OpenSkyPrint"]=@(look.grade==5);
    [prefs setObject:saved forKey:@"ColourControls"];
    [prefs setInteger:(look.grade==3||look.grade==5)?1:look.grade forKey:@"Look"];
    [prefs setInteger:look.lens forKey:@"Optics"];
}
inline void restoreColour(Look& look,NSUserDefaults *prefs){
    auto values=[prefs dictionaryForKey:@"ColourControls"];
    NSNumber *automatic=values[@"AutoExposure"];
    if([automatic isKindOfClass:NSNumber.class])look.autoExposure=automatic.boolValue;
    for(auto &k:knobs){
        NSNumber *v=values[@(k.key)];
        if([v isKindOfClass:NSNumber.class]&&std::isfinite(v.floatValue))
            k.value(look)=std::clamp(v.floatValue,k.lo/k.scale,k.hi/k.scale);
    }
    if([prefs integerForKey:@"Look"]==4)look.grade=4;
    if([values[@"OpenSkyPrint"] isKindOfClass:NSNumber.class]&&[values[@"OpenSkyPrint"] boolValue])look.grade=5;
}
}

// The flight owns this panel and its settings. Only the flight's display
// link submits frames, so tracking a slider never enters the renderer twice.
@interface SDColourLab : NSPanel
-(instancetype)initWithLook:(graphics::Look*)look onEdit:(void(^)(void))update;
-(void)refresh;
@end
@implementation SDColourLab {
    graphics::Look *_look;
    void (^_update)(void);
    NSSlider *_sliders[graphics::knobCount];
    NSTextField *_numbers[graphics::knobCount];
    NSPopUpButton *_base;
    NSSegmentedControl *_flare,*_exposure;
    NSButton *_export;
}
-(instancetype)initWithLook:(graphics::Look*)look onEdit:(void(^)(void))update {
    using namespace graphics;
    self=[super initWithContentRect:NSMakeRect(0,0,352,686)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
        backing:NSBackingStoreBuffered defer:NO];
    if(!self)return nil;
    _look=look;_update=[update copy];
    self.title=@"Camera, colour & lens";
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    self.backgroundColor=[NSColor colorWithSRGBRed:.046 green:.094 blue:.126 alpha:1.];
    self.releasedWhenClosed=NO;
    self.floatingPanel=YES;
    self.collectionBehavior=NSWindowCollectionBehaviorFullScreenAuxiliary;
    NSView *content=self.contentView;
    auto label=[&](NSString* name,NSRect frame,bool section=false){
        NSTextField *t=[NSTextField labelWithString:name];t.frame=frame;
        t.font=[NSFont systemFontOfSize:section?11:12 weight:section?NSFontWeightSemibold:NSFontWeightRegular];
        if(section)t.textColor=NSColor.secondaryLabelColor;
        [content addSubview:t];return t;
    };
    label(@"CAMERA",NSMakeRect(18,654,100,18),true);
    _exposure=[NSSegmentedControl segmentedControlWithLabels:@[@"Auto",@"Manual"]
        trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeExposure:)];
    _exposure.frame=NSMakeRect(109,650,226,26);
    _exposure.accessibilityLabel=@"Camera exposure";
    _exposure.toolTip=@"Auto responds to light as you fly. Manual holds your chosen exposure.";
    [content addSubview:_exposure];
    auto help=label(@"A wider range retains more shadow and highlight detail. Lower exposure to protect bright skies.",NSMakeRect(18,519,316,35));
    help.font=[NSFont systemFontOfSize:11.5];help.textColor=NSColor.secondaryLabelColor;
    help.usesSingleLineMode=NO;help.lineBreakMode=NSLineBreakByWordWrapping;help.maximumNumberOfLines=2;
    label(@"COLOUR LUT",NSMakeRect(18,483,100,18),true);
    _base=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(131,480,206,26) pullsDown:NO];
    for(NSString *title in @[@"Off",@"Daylight",@"Warm print",@"Imported",@"Neutral",@"Open Sky"])[_base addItemWithTitle:title];
    _base.autoenablesItems=NO;
    _base.target=self;_base.action=@selector(changeBase:);
    [content addSubview:_base];
    label(@"LENS & CANOPY",NSMakeRect(18,272,145,18),true);
    label(@"Flare",NSMakeRect(18,242,80,18));
    _flare=[NSSegmentedControl segmentedControlWithLabels:@[@"Off",@"Subtle",@"Strong"]
        trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeFlare:)];
    _flare.frame=NSMakeRect(109,239,226,26);
    [content addSubview:_flare];
    for(int i=0;i<knobCount;i++){
        auto& k=knobs[i];
        CGFloat y=i==sensorRange?623:i==sceneStops?595:i==response?567:i<colourCount?453-28*i:211-28*(i-colourCount);
        label(@(k.name),NSMakeRect(18,y,85,18));
        NSSlider *slider=[NSSlider sliderWithValue:0 minValue:k.lo maxValue:k.hi
                                     target:self action:@selector(edit:)];
        slider.frame=NSMakeRect(107,y-1,163,21);
        slider.tag=i;slider.continuous=YES;slider.accessibilityLabel=@(k.name);
        if(i==sensorRange)slider.toolTip=@"Dynamic range from black to saturation. Each stop doubles the range of light the sensor can record.";
        if(i==sceneStops)slider.toolTip=@"Shift the sensor window. In Auto this compensates the meter. ⌘− and ⌘+ adjust by a third of a stop. ⌘0 resets.";
        if(i==response)slider.toolTip=@"Time in seconds for the camera to adapt to shade. It reacts faster when facing bright sky.";
        if(i==0)slider.toolTip=@"Exposure adjustment baked into the exported colour table.";
        _sliders[i]=slider;
        [content addSubview:slider];
        auto t=label(@"",NSMakeRect(271,y,63,18));
        t.font=[NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightRegular];
        t.alignment=NSTextAlignmentRight;
        _numbers[i]=t;
    }
    for(int y:{509,301,111}){
        NSBox *line=[[NSBox alloc]initWithFrame:NSMakeRect(18,y,316,1)];
        line.boxType=NSBoxSeparator;[content addSubview:line];
    }
    auto note=label(@"Export saves colours, lens and canopy settings. Exposure and range stay with this camera.",NSMakeRect(18,62,316,36));
    note.font=[NSFont systemFontOfSize:11.5];note.textColor=NSColor.secondaryLabelColor;
    note.usesSingleLineMode=NO;note.lineBreakMode=NSLineBreakByWordWrapping;note.maximumNumberOfLines=2;
    auto button=[&](NSString *name,SEL action,int x,int width){
        auto b=[NSButton buttonWithTitle:name target:self action:action];
        b.frame=NSMakeRect(x,14,width,32);[content addSubview:b];return b;
    };
    button(@"Reset",@selector(resetColour:),12,78);
    _export=button(@"Export .cube…",@selector(saveLUT:),124,130);
    button(@"Done",@selector(performClose:),257,82).keyEquivalent=@"\r";
    [self refresh];
    return self;
}
-(void)showValue:(int)i {
    auto& k=graphics::knobs[i];
    float value=k.value(*_look)*k.scale;
    _numbers[i].stringValue=i==0||i==graphics::sceneStops?[NSString stringWithFormat:@"%+.2f EV",value]:
        i==graphics::response?[NSString stringWithFormat:@"%.2f s",value]:
        i==graphics::sensorRange?[NSString stringWithFormat:@"%.1f stops",value]:
        i==6?[NSString stringWithFormat:@"%.1f%%",value]:
        [NSString stringWithFormat:k.lo<0?@"%+.0f%%":@"%.0f%%",value];
}
-(void)refresh {
    [_base itemAtIndex:3].enabled=bool(_look->custom);
    [_base selectItemAtIndex:_look->grade];
    _flare.selectedSegment=_look->lens;
    _exposure.selectedSegment=_look->autoExposure?0:1;
    _export.enabled=_look->grade!=0;
    for(int i=0;i<graphics::knobCount;i++){
        auto& k=graphics::knobs[i];
        _sliders[i].floatValue=k.value(*_look)*k.scale;
        BOOL enabled=i==graphics::response?_look->autoExposure:(i>=graphics::colourCount||_look->grade!=0);
        _sliders[i].enabled=enabled;
        _numbers[i].textColor=enabled?NSColor.labelColor:NSColor.disabledControlTextColor;
        [self showValue:i];
    }
}
-(void)edit:(NSSlider*)sender {
    int i=int(sender.tag);
    auto& k=graphics::knobs[i];
    float precision=i==0||i==graphics::sceneStops?100.f:i==graphics::response?20.f:(i==6||i==graphics::sensorRange)?10.f:1.f;
    k.value(*_look)=std::round(sender.floatValue*precision)/(precision*k.scale);
    [self showValue:i];_update();
}
-(void)changeBase:(NSPopUpButton*)sender {
    _look->grade=int(sender.indexOfSelectedItem);
    [self refresh];_update();
}
-(void)changeFlare:(NSSegmentedControl*)sender {
    _look->lens=int(sender.selectedSegment);_update();
}
-(void)changeExposure:(NSSegmentedControl*)sender {
    _look->autoExposure=sender.selectedSegment==0;
    [self refresh];_update();
}
-(void)resetColour:(id)sender {
    _look->resetColour();[self refresh];_update();
}
-(void)saveLUT:(id)sender {
    auto panel=NSSavePanel.savePanel;
    panel.allowedFileTypes=@[@"cube"];
    panel.nameFieldStringValue=@"South Downs.cube";
    panel.message=@"Save an SDR colour LUT with simulator lens and canopy settings.";
    if([panel runModal]!=NSModalResponseOK)return;
    const auto data=_look->exportCube();
    NSError *error=nil;
    auto bytes=[NSData dataWithBytes:data.data() length:data.size()];
    if(![bytes writeToURL:panel.URL options:NSDataWritingAtomic error:&error])[NSApp presentError:error];
}
-(void)cancelOperation:(id)sender {[self performClose:sender];}
-(void)close {[super close];_update();}
@end
