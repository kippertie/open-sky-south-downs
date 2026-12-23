// Shared pause surface. All coordinates relative to the one scaled panel.
// The target builder is shared with replay and Weather Lab.
card(28*k,a.height*.5-281*k,380,562);
auto clipped=[](NSString *s,double limit,double size){
    auto font=[NSFont systemFontOfSize:size weight:NSFontWeightSemibold];
    NSDictionary *attributes=@{NSFontAttributeName:font};
    if([s sizeWithAttributes:attributes].width<=limit)return s;
    while(s.length>0&&[s sizeWithAttributes:attributes].width>limit-16)s=[s substringToIndex:s.length-1];
    return [s stringByAppendingString:@"…"];
};
auto start=s.setup.active?[NSString stringWithUTF8String:s.setup.name.c_str()]:route(s.route);
const auto& touch=f.landing;
NSString* result=s.advanced?@"Paused":@"South Downs";
NSString* desc=[NSString stringWithFormat:@"%@    ·    %.0f ft MSL",clipped(start,213,14),british::feet(f.z)];
if(s.ended){
    result=touch.stopped?(touch.loop?@"Ground loop":touch.tip?@"Wingtip drag":@"Landed"):f.crashed?@"Crash":@"Flight ended";
    NSString *side=touch.hitSide<0?@"Left wing":touch.hitSide>0?@"Right wing":@"Airframe";
    NSString *surface=@[@"Grass",@"Rough ground",@"Standing crop",@"Road or rail",@"Water",@"Woodland",@"Buildings",@"Low crop",@"Ploughed soil",@"Paved runway"][int(touch.surface)];
    desc=s.outside?@"Edge of the map":[NSString stringWithFormat:@"%@   ·   %.0f m roll   ·   %.1f m/s sink",surface,touch.distance,touch.sink];
    switch(touch.impact){
        case Contact::Tree:desc=[side stringByAppendingString:@" struck a tree or hedge"];break;
        case Contact::Building:desc=[side stringByAppendingString:@" struck a building"];break;
        case Contact::Obstacle:desc=[side stringByAppendingString:@" struck a fence post"];break;
        case Contact::Gear:desc=@"Wheel was not fully down";break;
        case Contact::Surface:desc=[surface stringByAppendingString:@"   ·   Surface or slope"];break;
        case Contact::Hard:desc=[NSString stringWithFormat:@"Hard contact   ·   %.1f m/s   ·   %.0f kt",touch.sink,touch.speed*1.94384];break;
        case Contact::Terrain:desc=[side stringByAppendingString:@" struck the ground"];break;
        default:break;
    }
    if(f.structure.failure!=Structure::None)
        desc=[NSString stringWithFormat:@"%s at %.1f kt    /    %+.1f g",Structure::label(f.structure.failure),f.ias*1.943844,f.g];
}
box(22,530,22,2,gold);
text(@"G-LAKB    /    LAK-17B FES    ·    18 m",53,525,11,gold,NSFontWeightSemibold);
button(uiDetail,267,517,91,28,@"Detail    Y");
text(result,21,476,34,white,NSFontWeightSemibold);
text(clipped(desc,336,14),23,455,14,s.ended?gold:grey);
auto tab=[&](int idx,int action,double x,double w,NSString*title){
    bool on=_settings==idx||(_settings==3&&idx==0);
    if(on)box(x,403,w,34,0x29444f,1,7);
    hit(x,403,w,34,action);
    text(title,x+w*.5,412,13.5,on?white:grey,NSFontWeightSemibold,false,.5);
};
box(20,401,340,38,0x162a35,.95,8);
tab(0,uiScreen,22,79,@"Flight");tab(4,uiLandPage,101,90,@"Landing");
tab(5,uiPilotPage,191,79,@"Pilot");tab(1,-uiScreen,270,88,@"Camera");
auto heading=[&](double y,NSString*title){text(title,23,y,11,sea,NSFontWeightSemibold);};
auto selector=[&](int n,int y,NSString*label,NSString*v){
    text(label,23,y,13,grey);
    text(clipped(v,167,13),119,y,13,white,NSFontWeightMedium,true);
    text(@"‹",298,y-5,20,gold);text(@"›",337,y-5,20,gold);
    hit(18,y-8,265,34,n);hit(284,y-8,37,34,-n);hit(321,y-8,37,34,n);
};
auto item=[&](int n,double y,NSString*title,NSString*key){
    box(22,y,336,38,blue,.87,7);hit(22,y,336,38,n);
    text(title,36,y+11,13.5,white,NSFontWeightMedium);
    text(key,343,y+11,13,gold,NSFontWeightMedium,true,1.);
};
if(_settings==4){
    heading(376,@"FIELD LANDINGS");
    item(uiApproaches,330,@"Choose a practice approach…",@"›");
    text(@"Grass, low crop or ploughed ground.",23,303,13,grey);
    text(@"Start with the wheel down. Hold B on rollout.",23,280,13,grey);
    box(22,258,336,1,white,.13);
    if(s.ended){
        text(@"Choose an approach or review the landing.",23,164,13,white);
    }else{
        heading(230,@"LANDING CONTROLS");
        text(@"Airbrakes     ;   /   '",23,175,13,grey);
        text([NSString stringWithFormat:@"%d%% selected",s.brakeSteps*10],160,175,13,white,NSFontWeightMedium,true);
        button(-uiStepBrake,285,166,34,30,@"−");button(uiStepBrake,324,166,34,30,@"+");
        item(uiGear,120,s.ctrl.gear>.5?@"Gear down selected":@"Gear up selected",@"G");
    }
}else if(_settings==1){
    auto& v=scene.rig;
    selector(uiCamera,364,@"View",camera(scene));
    selector(uiHead,330,@"Head motion",[NSString stringWithFormat:@"%.0f%%",v.headScale*100]);
    selector(uiField,296,@"Pilot FOV",[NSString stringWithFormat:@"%.1f°%@",v.fov,v.screenWidth>0?@"   ·   Matched":@""]);
    selector(uiHeight,262,@"Eye height",[NSString stringWithFormat:@"%+.0f mm",v.height*1000]);
    selector(uiFore,228,@"Eye forward",[NSString stringWithFormat:@"%+.0f mm",v.fore*1000]);
    button(uiScale,22,173,163,34,@"Fit screen   ⇧F");
    button(uiResetView,193,173,165,34,@"Reset view   0");
    item(uiColour,124,@"Camera range, colour & lens",@"⌘L");
}else if(_settings==5){
    selector(uiAssist,365,@"Rudder",assist(s.assist));
    selector(uiStick,331,@"Stick",s.spring?@"Gentle return":@"Hold position");
    selector(uiVarioGain,297,@"Vario gain",s.vario?[NSString stringWithFormat:@"%d%%",s.varioLevel]:@"Off");
    button(uiVarioSwitch,22,247,163,33,s.vario?@"Vario on    V":@"Vario off    V");
    button(uiSound,193,247,165,33,s.muted?@"Muted    M":@"Sound on    M");
    button(uiTow,22,203,163,33,s.ctrl.releaseSerial!=f.pilot.releaseSeen?@"Release queued":@"Tow release   ⇧ J");
    if(!s.ended)button(uiElectric,193,203,165,33,@"Fly with FES   E");
    heading(178,@"LOAD CHANGES RESTART THE FLIGHT");
    selector(uiBallast,148,@"Ballast",[NSString stringWithFormat:@"%.0f kg   ·   %.0f kg all-up",s.ballast,s.ballast+ship::dryMass]);
    selector(uiCG,116,@"CG shift",s.cgShift==0?@"Reference":[NSString stringWithFormat:@"%.0f mm %@",fabs(s.cgShift)*1e3,s.cgShift>0?@"aft":@"forward"]);
}else if(_settings==3){
    item(uiSetup,351,@"Edit date, time & air…",@"›");
    item(uiOpenLab,306,@"Explore the weather…",@"›");
    button(uiGuide,22,261,163,38,_guide.enabled?@"Hide thermals  ⇧H":@"Thermals  ⇧H");
    button(uiRidgeGuide,193,261,165,38,s.ridgeGuide?@"Hide ridge  ⇧R":@"Ridge wind  ⇧R");
    selector(uiTraffic,226,@"Air traffic",@[@"Local off",@"Quiet",@"Typical",@"Busy"][scene.trafficLevel]);
    if(s.air.day&&s.air.day!=soaring::Single&&!s.fromLab){
        selector(uiSeed,191,@"Variation",[NSString stringWithFormat:@"%02d",s.weatherSeed]);
        selector(uiSources,157,@"Thermals",@[@"Main climbs",@"Scattered",@"Widespread"][s.fieldSources]);
        text(@"Changing the lift pattern restarts the flight.",23,124,12,grey);
    }
}else{
    auto w=s.air;
    NSString *air=w.day?sdConditions()[fronts::menuIndex(w)]:(w.thermal>0?@"Ridge + thermals":w.speed<.1?@"Still air":@"Ridge wind");
    box(22,295,336,90,0x15383d,.96,9);hit(22,295,336,90,s.fromLab?uiOpenLab:uiSetup);
    text(s.fromLab?@"Temporary flight":@"Flight setup",36,356,16,white,NSFontWeightSemibold);
    text(s.fromLab?@"Return   ›":@"Edit   ›",343,356,13,sea,NSFontWeightSemibold,false,1.);
    text(sdDate(w,f.time),36,330,14,sea,NSFontWeightMedium,true);
    text([NSString stringWithFormat:@"%@   ·   %03d°   %.0f kt",air,int(round(w.from/ship::rad)+360)%360,british::knots(w.speed)],36,307,13,white);
    if(s.fromLab){
        item(uiOpenLab,246,@"Return to weather",@"›");
        text(@"Your original flight is waiting there.",23,213,13,grey);
        item(uiGuide,150,_guide.enabled?@"Hide thermal guide":@"Show thermal guide",@"⇧H");
    }else{
        item(uiChoices,247,@"Flight choices…",@"›");
#ifdef SOUTH_DOWNS_PILOT
        item(uiPlanner,203,@"Task planner…",self.taskLabel?clipped(self.taskLabel,156,13):@"Map   ›");
#else
        item(uiWeather,203,@"Date & conditions",@"›");
#endif
        button(uiWeather,22,162,163,34,@"Weather & lift");
        button(uiGuide,193,162,165,34,_guide.enabled?@"Hide guide   ⇧H":@"Lift guide   ⇧H");
        if(s.advanced){
            auto score=s.log.at(f.time);
            text([NSString stringWithFormat:@"Flown   %.2f km      ·      OLC   %.2f km",score.metres*.001,score.weighted*.001],23,127,13,grey,NSFontWeightMedium,true);
        }else text(@"Choose a start or fly the current setup.",23,127,13,grey);
    }
}
box(22,108,336,1,white,.16);
button(uiHelp,22,69,163,30,@"Flying controls   H");
if(_settings==3)button(uiScreen,193,69,165,30,@"Back to flight");
else if(s.replayDuration()>0)button(uiReplay,193,69,165,30,@"Replay flight");
else if(_settings==5)button(uiScreen,193,69,165,30,@"Back to flight");
else button(uiTow,193,69,165,30,s.ctrl.releaseSerial!=f.pilot.releaseSeen?@"Release queued":@"Tow release   ⇧J");
box(22,15,336,46,gold,1,9);hit(22,15,336,46,s.ended?uiChoices:uiPlay);
text(s.ended?(s.fromLab?@"Return to weather":@"Choose another flight"):s.advanced?@"Resume flight":@"Start flight",38,29,16,black,NSFontWeightSemibold);
text(s.ended?@"›":@"Return  ↵",339,31,12,black,NSFontWeightMedium,false,1.);
CGContextRestoreGState(c);
