// Included by the window that owns the active flight and its controls.
-(void)chooseAircraft:(int)initial{
    if(_tour||_lab.active||_live||_parked||_session.review)return;
    auto& s=_session;
    if(_colourLab.visible)[_colourLab close];
    BOOL resume=!s.paused;
    [self pauseForBlur];
    auto sheet=[[SDAircraftDesk alloc]initWithFlight:s initial:initial];
    BOOL go=[SDFlightSheet present:sheet title:@"Aircraft" accept:@"Use aircraft"
           note:@"Choose the aircraft and how to begin. Flight setup lets you change the location and weather."
           parent:self.window];
    [self.window makeKeyAndOrderFront:nil];[self.window makeFirstResponder:self];
    _dirty=YES;_last=CACurrentMediaTime();
    if(!go){if(resume)[self resumeFlight];return;}
    [self applyAircraft:sheet];
}
// Only commit the chosen airframe and load after the user has accepted.
// Cancelling the sheet above leaves the current sortie untouched.
-(void)applyAircraft:(SDAircraftDesk*)sheet{
    auto& s=_session;
    int n=sheet.choice;
    if(n==uiLashamLocal||n==uiLashamDowns){
        [self action:n];[self pauseForBlur];return;
    }
    const bool launch=n==uiGrobStart||n==uiGrobParked;
    const bool lasham=launch||airframeDesk::freshLasham(s);
    if(lasham&&!_scene.land.within(-34220.,35580.)){
        [_overlay toast:@"Lasham terrain unavailable"];return;
    }
    auto load=[sheet payload];
    if(n!=uiSailplane&&!load.valid())return;
    [self endNavigator];
    _scene.rig=ViewRig{};_scene.cockpit=true;_scene.diagnostics=0;
    _scene.rig.mode=ViewMode::Pilot;_clean=_cleanPaused=NO;
    _computer.overview=false;
    s.aircraft.selected=n!=uiSailplane;
    if(s.aircraft.selected){
        s.aircraft.air=n==uiGrobSail?grob::Start::Sail:grob::Start::Cruise;
        s.aircraft.payload=load;
    }
    if(lasham){
        Weather w=(launch&&![sheet useCurrentWeather])?airframeDesk::familiar():s.air;
        _light={w.ordinal,w.epoch,w.holdSun};_customDay=YES;
        s.fieldSources=w.fieldSources;s.weatherSeed=w.seed;s.route=0;
        s.wind=_ridgeWind=w.day?Session::dayWind(soaring::Day(w.day)):w.thermal>0?4:0;
        _computer.target=instrument::lashamIndex;
        auto mode=n==uiGrobParked?grob::Start::Parked:grob::Start::Runway;
        auto plan=airdrome::line::plan(w);
        std::string name;
        Flight f;
        if(launch){
            Controls c;f=grob::runway(_scene.land,w,c,mode,load);
            name=std::string("Lasham RW")+(plan.west()?"27":"09")+
                (mode==grob::Start::Parked?"  ·  Cold start":"  ·  Ready");
        }else{
            f.x=-34220.;f.y=35580.;
            f.z=_scene.land.height(f.x,f.y)+762.;f.hdg=plan.bearing();f.setAxes();
            name="Over Lasham";
        }
        s.setup={true,w,f,name,0};
    }
    [self resetFlight];
    _frame.panel.invalidate();_previousWork=0;_detail.suspend();
    _overlay.needsDisplay=YES;
}
-(void)tourerAction:(int)n {
    auto& s=_session;
    if(!s.f.isGrob()||s.ended||s.review||_live||_lab.active||_tour)return;
    static_assert(int(grob::Command::Full)==uiFull-uiMotor);
    if(n<uiMotor||n>uiFull)return;
    if(s.paused&&![self.window isKeyWindow])return;
    auto message=grob::action(s.f,s.ctrl,grob::Command(n-uiMotor));
    if(*message)[_overlay toast:[NSString stringWithUTF8String:message]];
    _dialTime=-1;_dirty=YES;_overlay.needsDisplay=YES;
}
-(void)tourerPower:(NSEvent*)e{
    if(!_session.f.isGrob()||!_session.electricalPanel||_session.paused||_session.review)return;
    auto p=[self convertPoint:e.locationInWindow fromView:nil];
    _session.ctrl.piston.throttle=std::clamp([_overlay fraction:p],0.,1.);
    _dirty=YES;_dialTime=-1;_overlay.needsDisplay=YES;
}

