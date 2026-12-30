#pragma once
// Draw in the same coordinates as the flight and replay cards.
{
    const auto& state=f.tourer;
    const auto& e=state.engine;
    const auto& d=s.ctrl.piston;
    card(20*k,a.height*.5-278*k,376,556);
    box(20,527,17,2,gold);
    text(@"G-CHIG     /     GROB 2500",45,521,11,gold,NSFontWeightSemibold);
    text(@"Engine",18,480,29,white,NSFontWeightSemibold);
    button(uiElectric,274,494,82,35,@"Done   E");
    NSString* run=e.startTime>.01&&!e.firing?@"Starting":grobhud::engine(e);
    text(run,20,459,14,e.firing?sea:grey,NSFontWeightMedium);
    text(grobhud::prop(e),356,459,14,grey,NSFontWeightMedium,true,1.);
    box(18,322,340,126,0x132631,.95,12);
    const bool amberRPM=e.rpm>3000;
    text([NSString stringWithFormat:@"%.0f",e.rpm],32,394,31,amberRPM?gold:white,NSFontWeightSemibold,true);
    text(@"RPM",116,400,12,grey,NSFontWeightSemibold);
    text([NSString stringWithFormat:@"%.1f kW",e.watts/1000.],343,399,20,white,NSFontWeightMedium,true,1.);
    box(32,382,311,4,white,.13,2);
    box(32,382,311.*std::clamp(e.rpm/3500.,0.,1.),4,amberRPM?gold:sea,.98,2);
    box(298,380,2,8,gold);box(334,380,2,8,0xf66e52);
    auto reading=[&](double x,NSString* title,NSString* value,int ink){
        text(title,x,358,11,grey,NSFontWeightMedium);
        text(value,x,334,15,ink,NSFontWeightMedium,true);
    };
    reading(32,@"Fuel",[NSString stringWithFormat:@"%.0f L",state.load.litres],state.load.litres<10.?gold:white);
    reading(107,@"Flow",[NSString stringWithFormat:@"%.1f L/h",e.litresHour],white);
    reading(196,@"Oil",[NSString stringWithFormat:@"%.1f bar",e.oilBar],e.firing&&e.oilBar<1.1?gold:white);
    reading(280,@"CHT",[NSString stringWithFormat:@"%.0f °C",e.head],e.head>215?gold:white);
    text(@"Throttle",20,290,15,white,NSFontWeightMedium);
    text([NSString stringWithFormat:@"%.0f%%",100*d.throttle],356,290,15,sea,NSFontWeightSemibold,true,1.);
    box(23,271,330,5,white,.16,2.5);
    box(23,271,330*d.throttle,5,sea,1.,2.5);
    box(16+330*d.throttle,266,14,15,white,.99,7);
    box(22+330*e.throttle,262,2,4,sea);
    _seek=region(23,258,330,30);hit(15,258,346,30,uiGrobSlider);
    button(uiIdle,20,222,82,31,@"Idle");
    button(uiLess,107,222,79,31,@"− 5%");
    button(uiMore,191,222,79,31,@"+ 5%");
    button(uiFull,275,222,81,31,@"Full");
    text(@"Propeller",20,191,15,white,NSFontWeightMedium);
    button(uiFine,20,150,108,33,@"Climb",e.selected==grob::Pitch::Fine);
    button(uiCoarse,134,150,108,33,@"Cruise",e.selected==grob::Pitch::Cruise);
    button(uiFeather,248,150,108,33,@"Feather",e.selected==grob::Pitch::Feather);
    button(uiMagneto,20,108,108,33,d.ignition?@"Mag on":@"Mag off",d.ignition);
    button(uiStarter,134,108,108,33,@"Starter",e.cranking);
    button(uiHeat,248,108,108,33,@"Carb heat",d.heat);
    button(uiMotor,20,60,211,37,e.firing||e.startTime>0.?@"Stop and feather   K":@"Start engine   K",!e.firing&&e.startTime<=0.);
    button(uiParking,237,60,119,37,@"Park brake",d.parking);
    text([NSString stringWithFormat:@"Oil %.0f °C    ·    %.1f V    ·    %+.1f A",e.oil,e.volts,e.amps],20,33,12,grey,NSFontWeightMedium,true);
    NSString* footer=d.parking?@"Release the parking brake with Shift B":
        !state.gear.departed?@"Hold G to brake. Add rudder for differential braking.":
        e.firing?@"Hold [ or ] to change power. Press K for soaring.":@"Glide computer assumes the propeller is feathered.";
    text(footer,20,13,12,d.parking?gold:grey,NSFontWeightMedium);
    CGContextRestoreGState(c);
}
