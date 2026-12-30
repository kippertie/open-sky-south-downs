#pragma once
// Included inside Overlay's draw pass. Keep the horizon and the central
// panel clear while the left-hand controls are reachable by the pointer.
{
    const auto& e=s.ctrl.electrical;
    const auto& m=f.motor;
    card(22*k,a.height*.5-240.*k,372,480);
    box(20,450,18,2,gold);text(@"G-LAKB    /    FES",47,444,11,gold,NSFontWeightSemibold);
    text(@"Sustainer",19,402,27,white,NSFontWeightSemibold);
    button(uiElectric,269,421,83,33,@"Done   E");
    text([NSString stringWithUTF8String:fes::stage(m)],20,381,13,
         m.ready?sea:grey,NSFontWeightMedium);
    text([NSString stringWithFormat:@"%.0f kt    ·    %.0f ft AGL",british::knots(f.ias),
          british::feet(f.z-s.ground)],352,381,12.5,grey,NSFontWeightMedium,true,1.);
    box(19,109,221,258,0x040a10,1,14);
    box(21,111,217,254,0x22323a,1,13);
    box(23,113,213,250,0x182226,1,12);
    auto disc=[](double x,double y,double r,int ink,double alpha=1.){
        [col(ink,alpha) setFill];
        [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x-r,y-r,2*r,2*r)] fill];
    };
    auto mark=[](double x,double y,double X,double Y,int ink,double width,double alpha=1.){
        auto p=[NSBezierPath bezierPath];
        [p moveToPoint:{x,y}];[p lineToPoint:{X,Y}];
        p.lineWidth=width;[col(ink,alpha) setStroke];[p stroke];
    };
    for(double u:{34.,225.})for(double y:{123.,352.}){
        disc(u,y,4.6,0x0b1014);disc(u,y,3.3,0x565e61);
        mark(u-2,y-1,u+2,y+1,0x101820,1.4);
    }
    box(32,191,195,152,0x040710,.99,6);
    fcuscreen::draw(m,f.time,NSMakeRect(32,191,195,152));
    if(!e.display){
        text(@"FCU",130,266,25,0x36434b,NSFontWeightBold,false,.5);
        text(@"Instrument off",130,247,12,0x69767e,NSFontWeightMedium,false,.5);
    }
    bool failed=fes::danger(m.status());
    auto led=[&](double x,double y,bool lit,bool error=false){
        int ink=error?0xff5744:0xc5f853;
        if(m.display&&!m.lit()){ink=m.boot<.63?0xff5744:0xc5f853;lit=true;}
        disc(x,y,6,0x05090a);
        if(lit)disc(x,y,9,ink,.12);
        disc(x,y,4.4,lit?ink:0x3b4345);
        disc(x-1,y+1.6,1.2,white,lit?.97:.32);
    };
    led(66,352,m.display&&failed,true);
    text(@"ALARM",78,346,10,grey,NSFontWeightSemibold);
    text(@"% CHARGE",164,346,9,grey,NSFontWeightMedium);
    if(m.lit())text([NSString stringWithFormat:@"%.0f",100.*m.fraction()],158,345,12,white,NSFontWeightSemibold,true,1.);
    led(49,177,m.ready);
    text(@"OK",61,171,10,grey,NSFontWeightMedium);
    text(@"ERROR",196,171,10,grey,NSFontWeightMedium,false,1.);
    led(209,177,m.display&&failed,true);
    const double cx=130,cy=150;
    disc(cx,cy-3,37,0x060c0d);
    disc(cx,cy,34.5,0x516169);
    double turn=m.knob;
    for(int i=0;i<32;i++){
        double a=2*M_PI*i/32.+turn,dx=sin(a),dy=cos(a);
        mark(cx+dx*28,cy+dy*28,cx+dx*34,cy+dy*34,0x151d22,2.8);
    }
    disc(cx,cy,29,0x13191d);
    disc(cx,cy+.75,26,0x253139);
    mark(cx+sin(turn)*16,cy+cos(turn)*16,cx+sin(turn)*26,cy+cos(turn)*26,gold,3);
    text(@"PUSH",cx,cy-6,10,grey,NSFontWeightMedium,false,.5);
    hit(cx-37,cy-37,74,74,uiEncoder);
    _encoder=NSMakePoint(ox+k*cx,oy+k*cy);
    for(int i:{-1,1}){
        double x=cx+72*i;
        box(x-21,127,42,32,0x34434c,.95,7);
        text(i>0?@"+":@"−",x,130,22,white,NSFontWeightMedium,false,.5);
        hit(x-25,120,50,44,i*uiThrottle);
    }
    auto toggle=[&](int i,int action,NSString *name,NSString *state,bool on,bool enabled){
        double y=309.-i*66.;
        int fill=on?0x1d4947:blue;
        box(250,y,103,58,enabled?fill:0x162731,1,8);
        text(name,258,y+32,12.5,enabled?white:grey,NSFontWeightMedium);
        text(state,259,y+10,12.5,on?sea:grey,NSFontWeightSemibold);
        box(317,y+10,26,13,on?sea:0x647985,1,6.5);
        disc(on?336:324,y+16.5,5.,on?0x0d3031:0xeaf0ed);
        hit(250,y,103,58,action);
    };
    toggle(0,uiFCU,@"1   FCU",e.display?@"On":@"Off",e.display,true);
    toggle(1,uiCooling,@"2   Vent",s.ctrl.nozzle?(f.pilot.nozzle<.98?@"Moving":@"Open"):@"Shut",s.ctrl.nozzle,true);
    toggle(2,uiGuard,@"3   Guard",e.guard?@"Lifted":@"Shut",false,true);
    box(317,187,26,13,0xc33738,1,4);
    box(318,e.guard?196:187,24,4,0xff7667,1,2);
    toggle(3,uiPower,@"4   Power",e.power?@"On":e.guard?@"Off":@"Locked",e.power,e.guard);
    box(20,95,332,1,white,.14);
    NSString* hint=nil;
    if(!e.display)hint=@"Switch the FCU on to start its checks.";
    else if(!m.display)hint=@"Reaching for the instrument switch…";
    else if(!m.lit())hint=@"Instrument check in progress…";
    else if(m.relay<0.)hint=@"Turn power off before starting the FCU.";
    else if(f.tow.engaged())hint=@"Motor inhibited during tow.";
    else if(m.mode==fes::Rotor::Coast)hint=@"Re-arm, then turn left to brake the prop.";
    else if(m.braking())hint=@"Keep power on until the propeller parks.";
    else if(m.status()==fes::Advice::Parked)hint=@"Parked. Switch off power and close the guard.";
    else if(fes::danger(m.status()))hint=[NSString stringWithUTF8String:fes::caption(m.status())];
    else if(!s.ctrl.nozzle)hint=@"Open the vent for motor cooling.";
    else if(!e.guard)hint=@"Lift the red guard to unlock motor power.";
    else if(!e.power)hint=@"Switch on motor power. Wait for green OK.";
    else if(!m.guard)hint=@"Lifting the red guard…";
    else if(!m.power)hint=@"Reaching for the motor power switch…";
    else if(!m.ready)hint=@"Connecting the controller…";
    else if(!m.braking()&&e.clicks!=m.dial)hint=@"Adjusting the power setting…";
    else if(m.mode==fes::Rotor::Idle)hint=@"Turn one more step left for the brake.";
    else if(m.active())hint=@"Turn left past minimum to brake and park.";
    else if(f.ias*3.6<80.||f.ias*3.6>160.)hint=@"Starting range in the sim is 43–86 kt.";
    else if(f.z-s.ground<150.)hint=@"Motor start needs 490 ft above the terrain.";
    else hint=@"Ready. Turn right to start the propeller.";
    text(hint,20,68,13.5,failed?gold:sea,NSFontWeightSemibold);
    text(@"Drag the dial, scroll or tap − / = to adjust power.",20,44,12.4,white);
    text(@"Hold Shift for 0.1 kW steps. Press to acknowledge.",20,23,12.4,grey);
    CGContextRestoreGState(c);
}
