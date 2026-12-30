#pragma once
#import <Cocoa/Cocoa.h>
#include "DetailPreset.hpp"
#include "FlightSheet.hpp"

// A child view keeps the flight window key. No sheet, modal run loop or
// separate display link. All changes go through FlightView's menu handlers.
@interface SDQuickDetail : NSView
-(instancetype)initWithEdit:(void(^)(NSInteger action,NSInteger selection))edit;
-(void)read:(const Scene&)scene presets:(const graphics::DetailPreset&)presets metal:(BOOL)metal;
-(void)rate:(double)fps paused:(BOOL)paused;
@end

@implementation SDQuickDetail {
    void (^_edit)(NSInteger,NSInteger);
    NSTextField *_rate,*_caption,*_sizeNote;
    NSSegmentedControl *_preset,*_range,*_size,*_scale;
    NSButton *_detail[graphics::DetailPreset::options.size()],*_previous,*_nimbus;
    int _frames;
}
-(instancetype)initWithEdit:(void(^)(NSInteger,NSInteger))edit {
    if(!(self=[super initWithFrame:NSMakeRect(0,0,370,468)]))return nil;
    _edit=[edit copy];_frames=-3;
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    self.autoresizingMask=NSViewMinXMargin|NSViewMinYMargin;
    self.wantsLayer=YES;
    self.layer.backgroundColor=[deck::navy() colorWithAlphaComponent:.976].CGColor;
    self.layer.cornerRadius=17;
    self.layer.borderWidth=1;
    self.layer.borderColor=[NSColor colorWithWhite:1 alpha:.15].CGColor;
    self.layer.shadowOpacity=.30;
    self.layer.shadowRadius=15;
    self.layer.shadowOffset=CGSizeMake(0,-3);
    CGPathRef outline=CGPathCreateWithRoundedRect(self.bounds,17,17,nullptr);
    self.layer.shadowPath=outline;CGPathRelease(outline);
    auto accent=[NSColor colorWithSRGBRed:.07 green:.39 blue:.38 alpha:1];
    auto grey=[NSColor colorWithSRGBRed:.72 green:.79 blue:.81 alpha:1];
    auto segments=[&](NSString* name,NSArray<NSString*>* labels,NSInteger action,NSRect frame) {
        auto s=[NSSegmentedControl segmentedControlWithLabels:labels
            trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(adjust:)];
        s.frame=frame;s.tag=action;s.segmentDistribution=NSSegmentDistributionFillEqually;
        s.selectedSegmentBezelColor=accent;
        [s setAccessibilityLabel:name];[self addSubview:s];return s;
    };
    deck::label(self,@"Display",20,422,210,21,nil,NSFontWeightSemibold);
    _rate=deck::label(self,@"",230,428,120,13,deck::mint());
    _rate.alignment=NSTextAlignmentRight;
    _rate.font=[NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightSemibold];
    _rate.toolTip=@"Recent frames per second during flight or replay";
    _preset=segments(@"Scene detail",@[@"Light",@"Balanced",@"High"],20,NSMakeRect(17,391,336,31));
    _preset.toolTip=@"Press 1 for Light, 2 for Balanced or 3 for High.";
    _caption=deck::label(self,@"",20,364,215,12,grey);

    // Keep indexes in DetailPreset::options order, even when regrouped here.
    NSArray *labels=@[@"Crew detail",@"Fine shadows",@"Pilot detail",@"Fine clouds",
                      @"Traffic detail",@"Glider gloss",@"Ground relief"];
    NSArray *tips=@[@"Show detailed launch crew, including the wing runner.",
        @"Use finer shadows around the glider and nearby objects.",
        @"Use the close-up pilot model in exterior views.",
        @"Use extra samples to resolve cloud edges. This costs more in busy skies.",
        @"Show finer detail on nearby vehicles, walkers and dogs.",
        @"Add gloss and reflections to the glider finish.",
        @"Add surface depth to fields and other ground textures."];
    _nimbus=[NSButton checkboxWithTitle:@"Nimbus clouds" target:self action:@selector(toggle:)];
    _nimbus.tag=27;_nimbus.frame=NSMakeRect(19,326,162,24);
    _nimbus.toolTip=@"Untick for the original Open Sky 0.28.1 clouds.";
    [self addSubview:_nimbus];
    deck::rule(self,NSMakeRect(20,356,330,1));
    deck::rule(self,NSMakeRect(20,319,330,1));
    constexpr int order[]={3,6,1,4,0,2,5};
    static_assert(std::size(order)==graphics::DetailPreset::options.size());
    for(int index=0;index<int(std::size(order));++index){
        int bit=order[index];
        auto b=[NSButton checkboxWithTitle:labels[bit] target:self action:@selector(toggle:)];
        b.tag=bit==6?26:14+bit;b.toolTip=tips[bit];
        b.frame=index==0?NSMakeRect(192,326,160,24):NSMakeRect(19+((index-1)%2)*173,283-((index-1)/2)*32,160,24);
        _detail[bit]=b;[self addSubview:b];
    }
    _previous=[NSButton buttonWithTitle:@"Previous" target:self action:@selector(toggle:)];
    _previous.frame=NSMakeRect(237,358,120,30);_previous.tag=23;
    _previous.toolTip=@"Swap the seven detail choices with the previous set. The draw distance, resolution and scaling stay as they are.";
    [self addSubview:_previous];
    deck::rule(self,NSMakeRect(20,203,330,1));
    deck::label(self,@"Draw distance",20,166,103,13);
    _range=segments(@"Draw distance",@[@"Full",@"Auto 30",@"Auto 60"],0,NSMakeRect(121,160,232,31));
    _range.toolTip=@"Full keeps maximum range. Auto adjusts range to aim for 30 or 60 frames per second.";
    deck::label(self,@"Resolution",20,132,102,13);
    _sizeNote=deck::label(self,@"",120,132,230,12,grey);
    _sizeNote.alignment=NSTextAlignmentRight;
    NSMutableArray *sizes=[NSMutableArray array];
    for(int p:graphics::resolutions)[sizes addObject:[NSString stringWithFormat:@"%d%%",p]];
    _size=segments(@"Render resolution",sizes,1,NSMakeRect(17,96,336,31));
    _size.toolTip=@"Lower resolution reduces the number of pixels drawn before upscaling.";
    deck::label(self,@"Upscaling",20,64,78,13);
    _scale=segments(@"Upscaling",@[@"Bilinear",@"Catmull-Rom",@"MetalFX"],3,NSMakeRect(98,58,255,31));
    _scale.segmentDistribution=NSSegmentDistributionFill;
    _scale.toolTip=@"MetalFX Spatial uses Catmull-Rom on unsupported hardware.";
    deck::rule(self,NSMakeRect(20,48,330,1));
    deck::label(self,@"1–3  Presets     ·     Y or Esc  Close",20,16,222,12,grey);
    auto done=[NSButton buttonWithTitle:@"Done" target:self action:@selector(toggle:)];
    done.frame=NSMakeRect(241,8,115,32);done.tag=-1;done.bezelColor=accent;[self addSubview:done];
    return self;
}
-(void)adjust:(NSSegmentedControl*)sender {
    NSInteger i=sender.selectedSegment;
    if(i>=0)_edit(sender==_preset?20+i:sender.tag,i);
}
-(void)toggle:(NSButton*)sender {_edit(sender.tag,-1);}
-(void)rate:(double)fps paused:(BOOL)paused {
    int now=paused?-1:std::isfinite(fps)?int(std::round(fps)):0;
    if(now==_frames)return;
    _frames=now;
    _rate.textColor=paused?deck::amber():deck::mint();
    _rate.stringValue=paused?@"Paused":now?[NSString stringWithFormat:@"%d fps",now]:@"Measuring…";
}
-(void)read:(const Scene&)s presets:(const graphics::DetailPreset&)presets metal:(BOOL)metal {
    using D=graphics::DetailPreset;
    int value=D::read(s),mode=D::mode(s);
    _preset.selectedSegment=mode;
    _nimbus.state=s.nimbusClouds?NSControlStateValueOn:NSControlStateValueOff;
    _nimbus.enabled=metal;
    _caption.stringValue=!metal?@"Shift G switches renderer.":
        mode<0?@"Custom detail":
        @[@"Light scenery · Standard clouds",@"Full scenery · Standard clouds",@"Full scenery · Fine clouds"][mode];
    _previous.enabled=metal&&presets.previous>=0&&presets.previous!=value;
    for(int i=0;i<int(D::options.size());i++){
        _detail[i].state=value&(1<<i)?NSControlStateValueOn:NSControlStateValueOff;
        _detail[i].enabled=metal;
    }
    _range.selectedSegment=!s.quality.automatic?0:s.quality.target==30?1:2;
    _size.selectedSegment=s.look.resolution;_scale.selectedSegment=s.look.scaler;
    _sizeNote.stringValue=!metal?@"Metal required":s.look.percent()==100?@"Native   ·   Upscaling off":@"Scaled to the display";
    _preset.enabled=_size.enabled=metal;_scale.enabled=metal&&s.look.percent()<100;
}
// Clicks on the gaps and captions must not operate controls underneath.
-(void)mouseDown:(NSEvent*)event {}
-(void)mouseDragged:(NSEvent*)event {}
-(void)scrollWheel:(NSEvent*)event {}
@end
