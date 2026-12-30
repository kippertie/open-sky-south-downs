#pragma once

namespace grobhud {
constexpr double cardWidth=234.,cardHeight=64.;

inline NSString* startName(grob::Start start){
    switch(start){
        case grob::Start::Sail:return @"Engine-off flight";
        case grob::Start::Cruise:return @"Powered cruise";
        case grob::Start::Runway:return @"Runway start";
        case grob::Start::Parked:return @"Cold start on the runway";
    }
    return @"Grob G 109 B";
}
inline NSString* surfaceName(FieldSurface s){
    switch(s){
        case FieldSurface::Grass:return @"Grass";
        case FieldSurface::Rough:return @"Rough ground";
        case FieldSurface::Crop:return @"Standing crop";
        case FieldSurface::Road:return @"Road or rail";
        case FieldSurface::Water:return @"Water";
        case FieldSurface::Wood:return @"Woodland";
        case FieldSurface::Built:return @"Buildings";
        case FieldSurface::LowCrop:return @"Low crop";
        case FieldSurface::Ploughed:return @"Ploughed soil";
        case FieldSurface::Runway:return @"Paved runway";
    }
    return @"Unknown surface";
}
inline NSString* prop(const grob::Engine& e,bool compact=false){
    if(e.selected==grob::Pitch::Feather)return e.feather<.96?@"Feathering":@"Feathered";
    if(e.feather>.05)return @"Unfeathering";
    if(e.selected==grob::Pitch::Cruise)return e.coarse<.93?@"To cruise":compact?@"Cruise":@"Cruise pitch";
    return e.coarse>.07?@"To climb":compact?@"Climb":@"Climb pitch";
}
inline NSString* engine(const grob::Engine& e){
    if(e.cranking||(e.startTime>.01&&!e.firing))return @"Starting";
    if(e.firing)return e.throttle<.055?@"Idle":@"Running";
    if(e.rpm>110.)return @"Windmilling";
    return e.ignition?@"Ignition on":@"Engine off";
}
inline double speedLimit(const Flight& f){
    return std::min(f.structure.vmax,grob::speedLimit(f.z));
}
inline double groundSpeed(const Flight& f){
    return std::hypot(f.extra[0],f.extra[1]);
}
inline NSString* fit(NSString* value,double width,double size,CGFloat weight,bool mono=false){
    auto font=mono?[NSFont monospacedDigitSystemFontOfSize:size weight:weight]:
                   [NSFont systemFontOfSize:size weight:weight];
    NSDictionary *style=@{NSFontAttributeName:font};
    if([value sizeWithAttributes:style].width<=width)return value;
    while(value.length>1){
        value=[value substringToIndex:value.length-1];
        NSString* clipped=[value stringByAppendingString:@"…"];
        if([clipped sizeWithAttributes:style].width<=width)return clipped;
    }
    return @"";
}
inline NSRect statusRect(NSSize a){return NSMakeRect(a.width-cardWidth-16.,a.height-cardHeight-16.,cardWidth,cardHeight);}
inline bool showsStatus(const Session& s,const Scene& scene,bool trace){
    if(s.paused&&!s.review)return false;
    if(scene.rig.mode!=ViewMode::Pilot)return true;
    if(s.review||s.electricalPanel||trace||s.ridgeGuide||scene.rig.navFocus||scene.rig.navMix>=.25||scene.rig.cutaway)return false;
    const auto& state=s.f.tourer;
    return state.gear.ground||state.engine.firing||state.engine.cranking||state.engine.startTime>.01;
}
inline void status(NSSize a,const Session& s,const Scene& scene){
    const auto& f=s.f;
    const auto& t=f.tourer;
    const bool ground=t.gear.ground,exterior=scene.rig.mode!=ViewMode::Pilot;
    const double left=NSMinX(statusRect(a)),base=NSMinY(statusRect(a)),right=left+cardWidth-12.;
    box(left,base,cardWidth,cardHeight,black,.79,11);
    const double speed=groundSpeed(f);
    NSString* phase=t.gear.parked?@"Parking brake":
        t.gear.departed&&speed>4.8?@"Rollout":speed>.55?@"Taxi":@"On ground";
    NSString* title=exterior?[NSString stringWithFormat:@"TAB   /   %@",camera(scene)]:ground?phase:@"Engine";
    text(title,left+12.,base+44.,11.5,t.gear.parked&&ground?gold:grey,NSFontWeightSemibold);
    text(@"G-CHIG",right,base+44.,11.,gold,NSFontWeightSemibold,false,1.);
    if(exterior&&!ground){
        text([NSString stringWithFormat:@"%.0f kt IAS",british::knots(f.ias)],left+12.,base+24.,12.2,
             f.ias>=grob::va?gold:white,NSFontWeightMedium,true);
        text([NSString stringWithFormat:@"%.0f ft MSL",british::feet(f.z)],left+91.,base+24.,11.7,
             white,NSFontWeightMedium,true);
        text([NSString stringWithFormat:@"%+.1f g",f.g],right,base+24.,11.7,
             white,NSFontWeightMedium,true,1.);
    }else{
        NSString* upper=ground?[NSString stringWithFormat:@"%.0f kt ground   ·   %.0f m roll",
                                british::knots(speed),f.landing.distance]:
                               [NSString stringWithFormat:@"%@   ·   %.0f%% throttle",engine(t.engine),t.commanded*100.];
        text(fit(upper,cardWidth-24.,12.5,NSFontWeightMedium,true),
             left+12.,base+24.,12.5,white,NSFontWeightMedium,true);
    }
    NSString* lower=nil;
    if(ground||exterior){
        if(t.engine.firing||t.engine.cranking||t.engine.rpm>110.)
            lower=[NSString stringWithFormat:@"%.0f rpm  ·  %.0f%% throttle  ·  %@",
                   t.engine.rpm,t.commanded*100.,prop(t.engine,true)];
        else lower=[NSString stringWithFormat:@"%@   ·   %@   ·   %.0f L",
                    engine(t.engine),prop(t.engine),t.load.litres];
    }else{
        lower=[NSString stringWithFormat:@"%.0f rpm   ·   %@   ·   %.0f L",
               t.engine.rpm,prop(t.engine),t.load.litres];
    }
    text(fit(lower,cardWidth-24.,11.2,NSFontWeightMedium,true),
         left+12.,base+7.,11.2,t.engine.rpm>3400.?gold:sea,NSFontWeightMedium,true);
}
inline NSString* caution(const Session& s){
    const auto& f=s.f;
    const auto& t=f.tourer;
    const auto& e=t.engine;
    if(f.crashed)return nil;
    if(f.ias>speedLimit(f))return [NSString stringWithFormat:@"Above VNE   ·   %.0f kt IAS   /   %.0f kt limit",
                                  british::knots(f.ias),british::knots(speedLimit(f))];
    if(!t.gear.ground&&t.gear.airTime>.30&&f.tas>12.&&f.rootSep>.52&&f.stall>.37)
        return @"Stall   ·   Reduce angle of attack";
    if(t.tipClearance>.0&&t.tipClearance<.24&&groundSpeed(f)>2.)
        return [NSString stringWithFormat:@"Wingtip clearance   ·   %.0f cm",100.*t.tipClearance];
    if(t.propClearance>.0&&t.propClearance<.19&&groundSpeed(f)>2.)
        return [NSString stringWithFormat:@"Propeller clearance   ·   %.0f cm",100.*t.propClearance];
    if(e.rpm>3400.)return [NSString stringWithFormat:@"Engine overspeed   ·   %.0f rpm",e.rpm];
    if(e.oil>120.)return [NSString stringWithFormat:@"Oil temperature high   ·   %.0f °C",e.oil];
    if(e.head>250.)return [NSString stringWithFormat:@"Cylinder head temperature high   ·   %.0f °C",e.head];
    if(e.firing&&e.runTime>6.&&((e.rpm>2450.&&e.oilBar<2.9)||(e.rpm>650.&&e.oilBar<.92)))
        return [NSString stringWithFormat:@"Oil pressure low   ·   %.1f bar",e.oilBar];
    if(t.gear.parked&&!t.gear.ground&&t.wingClearance<15.&&groundSpeed(f)>9.)
        return @"Parking brake set   ·   ⇧ B releases";
    if(t.gear.ground&&!t.gear.departed&&!t.gear.parked&&t.commanded>.45&&
       f.surfaces.brake>.16&&groundSpeed(f)>3.)
        return @"Airbrakes open during takeoff";
    if(!e.cranking&&t.gear.ground&&e.charge<.075)return @"Battery low   ·   Starter unavailable";
    if(t.load.litres<1.)return @"Fuel almost empty";
    if(t.load.litres<6.&&e.firing)return [NSString stringWithFormat:@"Fuel low   ·   %.1f L",t.load.litres];
    return nil;
}
inline NSString* hint(const Session& s,const Scene& scene){
    if(s.review||s.paused||s.ended||s.electricalPanel||s.losses||scene.rig.navFocus||scene.rig.navMix>=.25)
        return nil;
    const auto& f=s.f;
    const auto& t=f.tourer;
    const auto& e=t.engine;
    const double speed=groundSpeed(f);
    if(e.cranking)return @"Starter engaged";
    if(e.startTime>.01&&!e.firing)return @"Starting engine";
    if(t.gear.parked&&t.gear.ground){
        return e.firing?@"Parking brake set   ·   ⇧ B releases":
                        @"Parking brake set   ·   K starts engine";
    }
    if(t.gear.ground&&std::max(t.gear.toe[0],t.gear.toe[1])>.08)
        return f.surfaces.brake>.12?@"Wheel brakes + airbrakes":@"Wheel brakes applied";
    if(f.surfaces.brake>.025||s.ctrl.brake>.025){
        const int actual=int(std::lround(f.surfaces.brake*100.));
        if(s.keys[11])
            return [NSString stringWithFormat:@"Airbrakes  %d%%   ·   B held",actual];
        const int demand=int(std::lround(s.ctrl.brake*100.));
        if(actual!=demand)return [NSString stringWithFormat:@"Airbrakes  %d%%   →   %d%%",actual,demand];
        return [NSString stringWithFormat:@"Airbrakes  %d%%",actual];
    }
    if(t.launchHelp&&t.commanded>.35&&!t.gear.parked){
        const double height=f.z-t.fieldLevel;
        if(!t.gear.ground&&height>=24.&&height<48.)return @"Runway assistance fading";
        if(height<24.&&std::abs(t.rudderAssist)+std::abs(t.pullAssist)+std::abs(t.stickAssist)>.06)
            return @"Runway assistance active";
    }
    if(t.gear.ground){
        if(t.gear.departed&&t.gear.groundTime<5.&&speed>2.)
            return @"Rollout   ·   G wheel brakes";
        if(!e.firing&&speed<.8&&f.time<10.)return @"K starts engine   ·   E engine controls";
        if(f.time<7.)return @"[ / ] throttle   ·   G wheel brakes   ·   B airbrakes";
    }else if(f.time<5.)return e.firing?@"[ / ] throttle   ·   E engine controls":@"Esc  Pause   ·   H  Controls";
    return nil;
}
inline NSString* result(const Flight& f){
    const auto& l=f.landing;
    if(f.structure.failure!=Structure::None)
        return [NSString stringWithFormat:@"%s at %.0f kt IAS",Structure::label(f.structure.failure),british::knots(f.ias)];
    switch(l.impact){
        case Contact::Terrain:
            if(l.hitSide<0)return @"Left wing struck terrain";
            if(l.hitSide>0)return @"Right wing struck terrain";
            return f.tourer.propClearance<=0.?@"Propeller struck terrain":@"Airframe struck terrain";
        case Contact::Hard:
            return l.sink>.1?[NSString stringWithFormat:@"Hard contact   ·   %.1f m/s sink",l.sink]:
                             [NSString stringWithFormat:@"Hard contact   ·   %.0f kt ground",british::knots(l.speed)];
        case Contact::Surface:return [surfaceName(l.surface) stringByAppendingString:@"   ·   Surface or slope"];
        case Contact::Tree:return @"Tree or hedge strike";
        case Contact::Building:return @"Building strike";
        case Contact::Obstacle:return @"Obstacle strike";
        case Contact::Gear:return @"Undercarriage strike";
        default:return @"Flight ended";
    }
}
inline void toast(NSSize a,const Session& s,const Scene& scene,NSString* say,bool alert,bool card){
    if(!say||!say.length)return;
    const double margin=16.;
    double left=s.losses||s.stats||scene.diagnostics?298.:margin;
    if((s.paused&&!s.review)||s.electricalPanel)
        left=std::max(left,427.*scaler(a));
    double right=card?NSMinX(statusRect(a))-10.:a.width-margin;
    double top=a.height-21.;
    if(right-left<205.&&card){
        top=NSMinY(statusRect(a))-8.;
        right=a.width-margin;
    }
    if(right-left<95.)return;
    constexpr double size=12.5;
    say=fit(say,right-left-24.,size,NSFontWeightMedium);
    if(!say.length)return;
    auto font=[NSFont systemFontOfSize:size weight:NSFontWeightMedium];
    const double w=[say sizeWithAttributes:@{NSFontAttributeName:font}].width;
    const double x=std::clamp((a.width-w)*.5,left+11.,right-w-11.);
    box(x-11.,top-31.,w+22.,31.,black,alert?.92:.76,12);
    text(say,x,top-22.,size,alert?gold:white,NSFontWeightMedium);
}
}
