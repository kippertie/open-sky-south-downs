#pragma once
// Drawn using the shared pause card's scale and hit targets.
card(28*k,a.height*.5-281*k,380,562);
auto clipped=[](NSString* value,double width,double size){
    return grobhud::fit(value,width,size,NSFontWeightSemibold);
};
const auto& t=f.tourer;
const auto& touch=f.landing;
NSString* result=s.ended?(f.crashed&&f.structure.failure==Structure::None?@"Impact":@"Flight ended"):
                             s.advanced?@"Paused":@"Flight setup";
NSString* desc=s.ended?(s.outside?@"Edge of the map":grobhud::result(f)):
    [NSString stringWithFormat:@"%@   ·   %.0f ft MSL",grobhud::startName(t.origin),british::feet(f.z)];
box(22,530,22,2,gold);
text(@"G-CHIG    /    GROB G 109 B",53,525,11,gold,NSFontWeightSemibold);
button(uiDetail,267,517,91,28,@"Display   Y");
text(result,21,476,34,white,NSFontWeightSemibold);
text(clipped(desc,336,14),23,455,14,s.ended?gold:grey,NSFontWeightSemibold);
auto tab=[&](int idx,int action,double x,double w,NSString* title){
    bool on=_settings==idx||(_settings==3&&idx==0);
    if(on)box(x,403,w,34,0x29444f,1,7);
    hit(x,403,w,34,action);
    text(title,x+w*.5,412,13.5,on?white:grey,NSFontWeightSemibold,false,.5);
};
box(20,401,340,38,0x162a35,.95,8);
tab(0,uiScreen,22,79,@"Flight");tab(4,uiLandPage,101,90,@"Landing");
tab(5,uiPilotPage,191,79,@"Pilot");tab(1,-uiScreen,270,88,@"Camera");
auto heading=[&](double y,NSString* title){text(title,23,y,11,sea,NSFontWeightSemibold);};
auto selector=[&](int n,int y,NSString* label,NSString* value){
    text(label,23,y,13,grey);
    text(clipped(value,167,13),119,y,13,white,NSFontWeightMedium,true);
    text(@"‹",298,y-5,20,gold);text(@"›",337,y-5,20,gold);
    hit(18,y-8,265,34,n);hit(284,y-8,37,34,-n);hit(321,y-8,37,34,n);
};
auto item=[&](int n,double y,NSString* title,NSString* key){
    box(22,y,336,38,blue,.87,7);hit(22,y,336,38,n);
    text(title,36,y+11,13.5,white,NSFontWeightMedium);
    text(key,343,y+11,13,gold,NSFontWeightMedium,true,1.);
};
if(_settings==4){
    heading(376,@"UNDERCARRIAGE");
    text(@"Fixed tailwheel gear with independent toe brakes",23,350,13,white);
    text([NSString stringWithFormat:@"%@   ·   %.0f kt ground   ·   %.0f m roll",
          grobhud::surfaceName(touch.surface),british::knots(grobhud::groundSpeed(f)),touch.distance],
         23,320,13,grey,NSFontWeightMedium,true);
    box(22,294,336,1,white,.13);
    if(s.ended){
        heading(266,@"LANDING RECORD");
        text(clipped(grobhud::result(f),336,13),23,241,13,white);
        if(touch.sink>.1)
            text([NSString stringWithFormat:@"Peak normal sink   %.1f m/s",touch.sink],23,215,13,grey,NSFontWeightMedium,true);
    }else{
        heading(266,@"LANDING CONTROLS");
        text(@"B    Hold airbrakes",23,238,13,white);
        text(@"G    Hold wheel brakes",23,213,13,white);
        text(@"⇧ B    Toggle parking brake",23,188,13,white);
        text([NSString stringWithFormat:@"Airbrakes   %d%% selected",s.brakeSteps*10],23,147,13,grey,NSFontWeightMedium,true);
        button(-uiStepBrake,285,137,34,30,@"−");button(uiStepBrake,324,137,34,30,@"+");
    }
}else if(_settings==1){
    auto& v=scene.rig;
    selector(uiCamera,364,@"View",camera(scene));
    selector(uiHead,330,@"Head motion",[NSString stringWithFormat:@"%.0f%%",v.headScale*100]);
    selector(uiField,296,@"Pilot FOV",[NSString stringWithFormat:@"%.1f°%@",v.fov,v.screenWidth>0?@"   ·   Matched":@""]);
    selector(uiHeight,262,@"Eye height",[NSString stringWithFormat:@"%+.0f mm",v.height*1000]);
    selector(uiFore,228,@"Eye forward",[NSString stringWithFormat:@"%+.0f mm",v.fore*1000]);
    button(uiScale,22,173,163,34,@"Fit screen   ⇧ F");
    button(uiResetView,193,173,165,34,@"Reset view   0");
    item(uiColour,124,@"Camera range, colour & lens",@"⌘ L");
}else if(_settings==5){
    selector(uiAssist,365,@"Rudder",assist(s.assist));
    selector(uiStick,331,@"Stick",s.spring?@"Gentle return":@"Hold position");
    selector(uiVarioGain,297,@"Vario gain",s.vario?[NSString stringWithFormat:@"%d%%",s.varioLevel]:@"Off");
    button(uiVarioSwitch,22,247,163,33,s.vario?@"Vario on   V":@"Vario off   V");
    button(uiSound,193,247,165,33,s.muted?@"Muted   M":@"Sound on   M");
    if(!s.ended)item(uiElectric,197,@"Engine controls",@"E");
    heading(170,@"AIRCRAFT LOAD");
    text([NSString stringWithFormat:@"%@   ·   %.0f kg all-up   ·   %.0f L",
          t.load.two()?@"Two occupants":@"Solo",t.load.mass(),t.load.litres],
         23,142,13,white,NSFontWeightMedium,true);
}else if(_settings==3){
    item(uiOpenLab,351,@"Weather visualiser…",@"W");
    item(uiGuide,306,_guide.enabled?@"Hide thermal guide":@"Thermal guide",@"⇧ H");
    item(uiRidgeGuide,261,s.ridgeGuide?@"Hide ridge wind":@"Ridge wind",@"⇧ R");
    selector(uiTraffic,214,@"Air traffic",@[@"Local off",@"Quiet",@"Typical",@"Busy"][scene.trafficLevel]);
    text(@"Edit thermal sources in the weather visualiser.",23,166,13,grey);
}else{
    const auto& w=s.air;
    NSString* air=w.day?[NSString stringWithUTF8String:fronts::description(fronts::at(w,f.time))]:
                         w.thermal>0?@"Ridge + thermals":w.speed<.1?@"Still air":@"Ridge wind";
    box(22,295,336,90,0x15383d,.96,9);
    hit(22,295,336,90,s.fromLab?uiOpenLab:uiSetup);
    text(s.fromLab?@"Temporary flight":@"Flight conditions",36,356,16,white,NSFontWeightSemibold);
    text(s.fromLab?@"Return   ›":@"Edit   ›",343,356,13,sea,NSFontWeightMedium,false,1.);
    text(sdDate(w,f.time),36,330,14,sea,NSFontWeightMedium,true);
    text(clipped([NSString stringWithFormat:@"%@   ·   %03d°   %.0f kt",
          air,int(std::round(w.from/ship::rad)+360)%360,british::knots(w.speed)],306,13),36,307,13,white);
    if(s.fromLab){
        item(uiOpenLab,246,@"Return to weather",@"›");
        item(uiGuide,197,_guide.enabled?@"Hide thermal guide":@"Thermal guide",@"⇧ H");
    }else{
        button(uiChoices,22,247,163,38,@"Flight choices…");
        button(uiHangar,193,247,165,38,@"Aircraft…");
#ifdef SOUTH_DOWNS_PILOT
        item(uiPlanner,203,@"Task planner…",self.taskLabel?clipped(self.taskLabel,156,13):@"Map   ›");
#else
        item(uiWeather,203,@"Date & conditions",@"›");
#endif
        button(uiOpenLab,22,162,163,34,@"Weather   W");
        button(uiWeather,193,162,165,34,@"Guides & traffic");
    }
    text([NSString stringWithFormat:@"%@   ·   %@   ·   %.0f L",
          grobhud::engine(t.engine),grobhud::prop(t.engine),t.load.litres],
         23,127,13,grey,NSFontWeightMedium,true);
}
box(22,108,336,1,white,.16);
button(uiHelp,22,69,163,30,@"Flying controls   H");
if(_settings==3)button(uiScreen,193,69,165,30,@"Back to flight");
else if(s.replayDuration()>0)button(uiReplay,193,69,165,30,@"Replay flight");
else if(!s.ended&&_settings!=5)button(uiElectric,193,69,165,30,@"Engine controls   E");
box(22,15,336,46,gold,1,9);hit(22,15,336,46,s.ended?uiChoices:uiPlay);
text(s.ended?(s.fromLab?@"Return to weather":@"Choose another flight"):s.advanced?@"Resume flight":@"Start flight",
     38,29,16,black,NSFontWeightSemibold);
text(s.ended?@"›":@"Return  ↵",339,31,12,black,NSFontWeightMedium,false,1.);
CGContextRestoreGState(c);
