#pragma once
#include "FlightSheet.hpp"
// The same grouped descriptions drive the in-app keyboard guide and the
// printable reference. Physical key positions are for an English Mac layout.
namespace deck {
struct Command {const char *section,*key,*action;};
constexpr Command commands[]={
    {"Flying","Return  /  Esc","Start or resume  /  Pause and release the mouse"},
    {"Flying","Mouse","Move the stick. Pull towards you for nose up."},
    {"Flying","←  →   /   ↑  ↓","Roll left or right  /  Pitch down or up"},
    {"Flying","Space  /  J","Centre the stick  /  Toggle gentle return"},
    {"Flying","Option ←  →   /   F","Rudder left or right  /  Cycle assistance"},
    {"Flying","S  X   /   Q","Hold for nose-down or nose-up trim  /  Neutral trim"},
    {"Flying","M   /   V","Master sound  /  Vario sound"},
    {"Flying","Shift −  /  Shift =","Vario volume down or up"},
    {"Flying","Shift J   /   E","LAK tow release   /   Open or close engine controls"},
    {"Flying","A  Z   /   D  C","LAK flaps or Grob power  /  Airbrakes close or open"},
    {"Flying","H   /   U","Keyboard guide  /  Hide or show the overlay"},
    {"G-CHIG","Aircraft…","Choose Grob G 109 B in the Flight menu or on the pause card."},
    {"G-CHIG","Lasham","Choose a warm engine or a cold start. Return begins the flight."},
    {"G-CHIG","K   /   E","Start or stop and feather  /  Open or close engine controls"},
    {"G-CHIG","[   ]   or   Z  A","Hold for less or more power. The propeller starts in climb pitch."},
    {"G-CHIG","Shift B   /   G","Toggle parking brake  /  Hold for both wheel brakes"},
    {"G-CHIG","G + Option ←  →","Brake more on one side. Use rudder alone to steer gently."},
    {"G-CHIG","At take-off","Centre the controls for assistance. F cycles down to manual."},
    {"G-CHIG","Backslash","Climb or cruise pitch when speed and RPM permit. Exit map focus first."},
    {"G-CHIG","Engine panel","Click or drag the throttle. Scroll to adjust. Hold Shift for fine steps."},
    {"G-CHIG","1   2   3   4  in panel","Ignition  /  Starter  /  Carburettor heat  /  Parking brake"},
    {"G-CHIG","Glide","The computer assumes the engine is off with the propeller feathered."},
    {"Tow & FES","Lasham","Choose either Robin tow in Flight choices. For manual tow, use Flight setup."},
    {"Tow & FES","Wing runner","The wing comes up, the tug takes up slack, then the pair starts rolling."},
    {"Tow & FES","Assist on tow","Centre the controls to follow the tug. Stick input overrides the assistance."},
    {"Tow & FES","Shift J","Pull once to release. The destination cue leaves the decision to you."},
    {"Tow & FES","E","Open or close the electric controls. The flight continues."},
    {"Tow & FES","1   /   2","Start the FCU and open the panel vent. Wait for the instrument check."},
    {"Tow & FES","3   /   4","Lift the red guard, then switch on power. Wait for the green OK."},
    {"Tow & FES","Drag  /  Scroll  /  −  =","Turn the dial. Hold Shift for 0.1 kW steps. Press Return to acknowledge."},
    {"Tow & FES","Starting in the sim","After release, above 490 ft AGL and between 43 and 86 kt."},
    {"Tow & FES","Brake and park","Turn left one step past minimum. Wait for the blades to park."},
    {"Tow & FES","4   /   3","Switch off motor power, then close the guard. Use E to return to the stick."},
    {"Landing","G","LAK wheel up or down. On G-CHIG, hold G for wheel brakes."},
    {"Landing","D  C   or   ;  '","Close or open airbrakes in 10% steps. Hold to repeat."},
    {"Landing","Hold B","Full airbrakes. Release to return to your selected step."},
    {"Landing","A  Z   or   [  ]","LAK flaps only. The Grob uses these keys for power."},
    {"Landing","Airfield circuit","Choose from seven airfields in Flight setup under Start point."},
    {"Landing","Shift M","Slide the DV window open or closed"},
    {"Landing","Option Shift M","Open or close the DV scoop"},
    {"Landing","Control Shift M","Pull the panel vent out or push it in"},
    {"Landing","Flight choices","Select Landings for grass, low crops and ploughed soil."},
    {"Landing","On rollout","The wheel brake comes in above 76% actual airbrake travel."},
    {"Landing","Terrain","Watch for field margins, furrows, tall crops and wingtip strikes."},
    {"Views","Shift + move  /  Right drag","Look around with flight stabilisation. Scroll to change view."},
    {"Views","Tab  /  Shift Tab","Next or previous camera"},
    {"Views","0   /   O","Reset pilot view  /  Orbit"},
    {"Views","Option C   /   Shift C","Toggle cockpit  /  Control cutaway"},
    {"Views",".   /   Hold slash","Instruments  /  Look up through the canopy"},
    {"Views","N   /   Backtick  `","Head movement  /  Cycle zoom. Shift + backtick reverses."},
    {"Views","−   /   =   /   Shift F","Narrow or widen view  /  Fit physical display"},
    {"Views","Comma  /  Option `","Focus or leave navigation  /  Switch map while focused."},
    {"Views","P   /   Slash","In navigation, change page or task point. Shift reverses order."},
    {"Views","−   /   =","In navigation view, change MacCready by 0.5 kt"},
    {"Views","Backslash   /   0","In navigation view, whole flight or automatic map scale"},
    {"Conditions","Flight setup","Set the launch, weather and UTC start time together in the 3D preview."},
    {"Conditions","Flight choices","Pick a scenic start, ridge, approach or demonstration."},
    {"Conditions","Task planner","Search by place or BGA code. Map layers show lift and rain up to 1 hr ahead."},
    {"Conditions","Drag   /   Scroll","In the planner, pan or zoom. Option-click to place a pin."},
    {"Conditions","Shift H   /   Shift K","Estimate climb at 33°  /  Next thermal"},
    {"Conditions","Shift T","Cycle ground trace, drift correction and hidden"},
    {"Conditions","W","Preview the 3D sky. Drag the soaring day chart to seek. H shows controls."},
    {"Conditions","Try at probe","Try a temporary flight. W returns to the weather view."},
    {"Conditions","Shift R","Slope wind at 120 m AGL. Amber rises, blue sinks."},
    {"Conditions","Wet wings","Water adds drag. The glide computer accounts for it."},
    {"Conditions","Apply weather","Keep your position and track. New flight starts at the chosen launch."},
    {"Camera","Y   /   ⌘,   /   Middle click","Display settings. Choose 1, 2 or 3 for a preset. Y or Esc closes the panel."},
    {"Camera","⌘L","Sensor range, exposure, adaptation time, colour and lens"},
    {"Camera","⌘−   /   ⌘=","Darken or brighten the scene by one third of a stop"},
    {"Camera","⌘0","Reset scene compensation to zero stops"},
    {"Camera","⌘D","Cycle automatic range at 30 or 60 fps and full range"},
    {"Camera","⌘[   /   ⌘]","Lower or raise render resolution"},
    {"Camera","⌘U","Cycle bilinear, Catmull-Rom and MetalFX scaling"},
    {"Camera","⌘K   /   ⌘B   /   ⌘J","Colour LUT  /  Lens flare  /  Haze"},
    {"Camera","Option P   /   Shift G","Ground relief  /  Switch renderer"},
    {"Camera","I   /   Shift I   /   L","Flight data  /  Energy losses  /  Wing data"},
    {"Camera","Scenery tour","Choose Explore in Flight choices. Use the arrows and Esc."},
    {"Replay","Replay flight","Open from pause. Press T or Esc to return to your flight."},
    {"Replay","Space","Play or pause the recording"},
    {"Replay","Robin  /  Glider","On aerotow recordings, follow the tug or return to the glider."},
    {"Replay","←   /   →","Step one second. Hold Shift to step one simulation tick."},
    {"Replay","↑   /   ↓","Change playback speed"},
    {"Replay","Re-fly  /  Take over","Use the replay bar to repeat inputs or take control."},
    {"Replay","Shift O   /   F","Ground camera  /  Hold viewpoint"},
    {"Replay","Drag   /   Scroll","Reframe  /  Change lens"},
    {"Replay","Option ←  /  Option →","Previous or next ground viewpoint"},
    {"Replay","Option X   /   Shift X","Export CSV (also X in replay)  /  Save whole flight as simulated IGC"},
    {"Replay","Flight choices","Open Explore, then More demonstrations for manoeuvres."}
};
}
@interface SDFlyingKeys : NSView
@end
@implementation SDFlyingKeys {
    NSSegmentedControl *_sections;
    NSMutableArray<NSTextField*> *_labels;
}
-(instancetype)init {
    if(!(self=[super initWithFrame:NSMakeRect(0,0,706,419)]))return nil;
    _sections=[NSSegmentedControl segmentedControlWithLabels:@[@"Flying",@"Landing",@"Tow & FES",@"G-CHIG",@"Views",@"Conditions",@"Camera",@"Replay"]
        trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(refresh:)];
    _sections.frame=NSMakeRect(0,382,706,31);
    _sections.segmentDistribution=NSSegmentDistributionFillEqually;
    _sections.selectedSegment=0;[self addSubview:_sections];
    _labels=[NSMutableArray array];
    for(int i=0;i<11;i++){
        double y=346.-33*i;
        [_labels addObject:deck::label(self,@"",3,y,181,13.,deck::amber(),NSFontWeightSemibold)];
        [_labels addObject:deck::label(self,@"",187,y,519,13.)];
        if(i<10)deck::rule(self,NSMakeRect(0,y-7,706,1));
    }
    [self refresh:nil];return self;
}
-(void)showGrob{_sections.selectedSegment=3;[self refresh:nil];}
-(void)refresh:(id)sender {
    NSString* section=[_sections labelForSegment:_sections.selectedSegment];
    NSUInteger i=0;
    for(auto& command:deck::commands){
        if(![section isEqualToString:@(command.section)])continue;
        _labels[i++].stringValue=@(command.key);_labels[i++].stringValue=@(command.action);
    }
    while(i<_labels.count)_labels[i++].stringValue=@"";
}
@end
