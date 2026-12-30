#pragma once
#include "FlightSheet.hpp"

// Shared draft control. The weather cache only rebuilds once, on Apply.
@interface SDCloudBase : NSView
@property(nonatomic,copy) void (^onEdit)(void);
-(instancetype)initWithBase:(double)metres;
-(void)allowTarget:(BOOL)available;
-(double)metres;
-(double)chosenMetres;
@end
@implementation SDCloudBase {
    NSSlider *_height;
    NSStepper *_step;
    NSButton *_autoBase;
    NSTextField *_reading,*_hint;
}
-(instancetype)initWithBase:(double)metres {
    if(!(self=[super initWithFrame:NSMakeRect(0,0,341,99)]))return nil;
    deck::label(self,@"Cloud base",0,74,107,15,nil,NSFontWeightSemibold);
    _autoBase=[NSButton checkboxWithTitle:@"Auto" target:self action:@selector(change:)];
    _autoBase.frame=NSMakeRect(114,73,69,24);[self addSubview:_autoBase];
    _autoBase.state=metres>0?NSControlStateValueOff:NSControlStateValueOn;
    _reading=deck::label(self,@"",182,74,157,14,deck::mint());
    _reading.font=[NSFont monospacedDigitSystemFontOfSize:14 weight:NSFontWeightSemibold];
    _reading.alignment=NSTextAlignmentRight;
    _height=[NSSlider sliderWithValue:metres>0?british::feet(metres):3500 minValue:500 maxValue:7000 target:self action:@selector(change:)];
    _height.frame=NSMakeRect(-2,41,307,26);_height.continuous=YES;
    [_height setAccessibilityLabel:@"Target cloud base in feet above sea level"];
    [self addSubview:_height];
    _step=[[NSStepper alloc]initWithFrame:NSMakeRect(318,39,19,28)];
    _step.target=self;_step.action=@selector(change:);_step.minValue=500;_step.maxValue=7000;
    _step.increment=100;_step.valueWraps=NO;[_step setAccessibilityLabel:@"Adjust cloud base by 100 feet"];
    [self addSubview:_step];
    _hint=[NSTextField wrappingLabelWithString:@""];
    _hint.font=[NSFont systemFontOfSize:12];_hint.textColor=NSColor.secondaryLabelColor;
    _hint.frame=NSMakeRect(0,0,341,36);[self addSubview:_hint];
    [self allowTarget:YES];
    return self;
}
-(double)metres{
    return _height.enabled?self.chosenMetres:0.;
}
-(double)chosenMetres{
    return !_autoBase.state?british::metres(_height.doubleValue):0.;
}
-(void)allowTarget:(BOOL)available{
    _height.enabled=_step.enabled=_autoBase.enabled=available;
    [self change:nil];
}
-(void)change:(id)sender{
    if(sender==_step)_height.doubleValue=_step.doubleValue;
    if(sender==_step||sender==_height)_autoBase.state=NSControlStateValueOff;
    _height.doubleValue=100.*round(_height.doubleValue/100.);
    _step.doubleValue=_height.doubleValue;
    _reading.stringValue=(!_height.enabled||_autoBase.state)?@"From weather":
        [NSString stringWithFormat:@"%.0f ft MSL",_height.doubleValue];
    _hint.stringValue=!_height.enabled?@"Choose cumulus, showers or a cloud layer to set a base.":_autoBase.state?
        @"Drag to set a target in feet above sea level. Auto follows the weather and time of day.":
        @"Bases vary locally. If thermals stop below the target, cumulus may disappear.";
    if(sender&&self.onEdit)self.onEdit();
}
@end
