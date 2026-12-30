// Methods of FlightView. The simulation and observer share a GPU scene.
// A trial launched at the probe has its own tape, controls and weather.
-(void)scheduleForecast:(BOOL)recentre{
    using Job=weatherlab::ForecastJob;
    auto& o=_lab;
    if(recentre||!_forecast){o.areaX=o.x;o.areaY=o.y;}
    if(_forecast&&Job::key(_forecast->air)==Job::key(o.air)&&
       _forecast->east==o.areaX&&_forecast->north==o.areaY)return;
    if(_forecast)_forecast->stop=true;
    _forecast=std::make_shared<Job>(o.air,o.areaX,o.areaY);
    _forecastStart=CACurrentMediaTime()+.16;
    o.available=0;o.pending=true;_dirty=YES;
    [_draft busy:YES];_overlay.needsDisplay=YES;
}
-(void)draftChanged:(BOOL)location{
    if(!_lab.active||!_draft)return;
    auto w=[_draft draftWeather];
    bool solitary=w.day==soaring::Single&&_lab.air.day!=soaring::Single;
    _lab.setAir(w,w.epoch+43200.);
    if(location){
        auto f=[_draft previewPose];
        _lab.x=f.x;_lab.y=f.y;_lab.alt=std::max(f.z,350.);
        _lab.limit();
    }else if(solitary){
        _lab.home();_lab.x=11350;_lab.y=4400;_lab.distance=2950;
    }
    [self scheduleForecast:location||solitary];
    _dirty=YES;[self.window makeFirstResponder:self];
}
-(void)finishWeather:(BOOL)newFlight {
    if(!_lab.active||_lab.pending||!_draft)return;
    auto& s=_session;
    if(!newFlight&&s.ended)return;
    if(newFlight&&s.advanced){
        NSAlert *a=[NSAlert new];a.messageText=@"Start a new flight?";
        a.informativeText=@"This clears your current flight and its track.";
        [a addButtonWithTitle:@"Start paused"];[a addButtonWithTitle:@"Cancel"];
        if([a runModal]!=NSAlertFirstButtonReturn)return;
    }
    auto draft=_draft;
    [self closeWeatherLab];
    if(newFlight){
        [draft applyTo:s];
        auto& f=s.setup.release;
        s.setup.weather=_lab.atFlightTime(f.time);
        const auto launch=f.tow.destination;
        if(s.aircraft.onStrip(f)){
            _computer.target=instrument::lashamIndex;
            _scene.rig=ViewRig{};_scene.cockpit=true;_scene.diagnostics=0;
        }else if(launch!=towing::None){
            _computer.target=launch==towing::Local?instrument::lashamIndex:instrument::butserIndex();
            _scene.rig=ViewRig{};_scene.cockpit=true;_scene.diagnostics=0;
        }else if([draft airfieldIndex]>=0)_computer.target=instrument::lashamIndex+(int)[draft airfieldIndex];
        _computer.overview=false;_ridgeWind=s.wind;
        [self resetFlight];
    }else{
        // Each tape frame owns its weather. Do not round the launch pose,
        // alter the current controls, or clear the running task and track.
        auto w=_lab.atFlightTime(s.f.time);
        if(!s.setup.active){
            s.setup={true,s.air,startFlight(s.route,s.air),"Current release",0};
        }
        s.air=w;s.fieldSources=w.fieldSources;s.weatherSeed=int(w.seed);
        s.wind=w.day?Session::dayWind(soaring::Day(w.day)):w.thermal>0?4:0;
        _ridgeWind=s.wind;s.setup.weather=w;
        [_overlay resetGuide];
    }
    _customDay=YES;_light={s.air.ordinal,s.air.epoch,s.air.holdSun};
    _previousWork=0;_detail.suspend();_dialTime=-1;_dirty=YES;
    _last=CACurrentMediaTime();[self.window makeFirstResponder:self];
}
-(void)openWeatherLab{
    if(_lab.active||_tour||_session.review)return;
    if(_colourLab.visible)[_colourLab close];
    [self pauseForBlur];[self endNavigator];
    _lab.active=true;_lab.clean=_lab.help=false;_lab.clearKeys();
    _labDrag=_labScrub=NO;_panelDrag.end();_seekReady=0;
    if(!_panelsLoaded){
        _panelsLoaded=YES;
        if([NSBundle.mainBundle.bundleIdentifier isEqualToString:@"uk.southdowns.treelab.opensky.local"])
            weatherlab::readPanels(_lab,[NSUserDefaults.standardUserDefaults dictionaryForKey:weatherlab::panelKey]);
    }
    if(_parked){
        // Finish the temporary trial, including any replay it was showing.
        _session=std::move(_parked->session);_live=std::move(_parked->live);
        _scene.rig=_parked->rig;_liveRig=_parked->liveRig;
        _scene.diagnostics=_parked->diagnostic;_scene.cockpit=_parked->cockpit;
        _liveDiagnostic=_parked->liveDiagnostic;_liveCockpit=_parked->liveCockpit;
        _ridgeWind=_parked->ridge;_wasFlying=_parked->wasFlying;
        [_overlay trial:_parked->trial];_parked.reset();
        _lab.paused=true;
    }else{
        _draft=[[SDFlightSetup alloc]initWithSession:_session terrain:_scene.land];
        __weak FlightView *weak=self;
        _draft.onPointsChanged=^{
            FlightView* v=weak;if(!v)return;
            v->_computer.target=instrument::siteCount>instrument::baseCount?instrument::baseCount:0;
            v->_dialTime=-1;v->_dirty=YES;
        };
        _draft.onEdit=^(BOOL location){[weak draftChanged:location];};
        _draft.onFinish=^(BOOL launch){[weak finishWeather:launch];};
        auto w=[_draft draftWeather];
        _lab.setAir(w,43200.+w.epoch);
        _lab.x=_session.f.x;_lab.y=_session.f.y;_lab.alt=std::max(320.,_session.f.z);
        _lab.extentFor(_scene.land);_lab.limit();
    }
    [self addSubview:_draft];[self layoutWeather];
    [self scheduleForecast:YES];
    _overlay.hidden=NO;[_overlay observer:&_lab];
    _dialTime=-1;_nextTitle=0;_dirty=YES;_last=CACurrentMediaTime();
}
-(void)closeWeatherLab{
    [self savePanels];_panelDrag.end();_scene.clearHaze=false;
    if(_forecast)_forecast->stop=true;
    _forecast.reset();_forecastStart=0;
    [_draft removeFromSuperview];
    _draft=nil;
    [self.window makeFirstResponder:self];
    _lab.active=false;_lab.clearKeys();_labScrub=_labDrag=NO;
    _clean=_cleanPaused=NO;
    [_overlay observer:nullptr];
    _last=CACurrentMediaTime();_nextTitle=0;_dialTime=-1;_dirty=YES;
    [self capture:NO];
}
-(void)flyAtProbe{
    if(_lab.pending)return;
    auto save=_draft;
    [self closeWeatherLab];_draft=save;
    _parked=std::make_unique<ParkedFlight>();
    auto& p=*_parked;
    p.session=std::move(_session);p.live=std::move(_live);
    p.rig=_scene.rig;p.liveRig=_liveRig;
    p.diagnostic=_scene.diagnostics;p.cockpit=_scene.cockpit;
    p.liveDiagnostic=_liveDiagnostic;p.liveCockpit=_liveCockpit;
    p.ridge=_ridgeWind;p.wasFlying=_wasFlying;p.trial=[_overlay trialNumber];
    _session=Session{};_session.muted=p.session.muted;_session.vario=p.session.vario;
    _session.assist=p.session.assist;_session.spring=p.session.spring;
    _lab.launch(_session,_scene.land);
    _scene.rig=ViewRig{};_scene.cockpit=true;_scene.diagnostics=0;
    _ridgeWind=_session.wind;
    [_overlay trial:0];
    [_overlay toast:@"Temporary flight    ·    Pause and choose Return to weather"];
    [self resumeFlight];
}
-(void)savePanels{
    if([NSBundle.mainBundle.bundleIdentifier isEqualToString:@"uk.southdowns.treelab.opensky.local"])
        [NSUserDefaults.standardUserDefaults setObject:weatherlab::panelRecord(_lab) forKey:weatherlab::panelKey];
}
-(void)layoutWeather{
    weatherlab::positionDraft(_draft,_lab,self.bounds.size);
}
-(void)refreshPanels{
    [self layoutWeather];_overlay.needsDisplay=YES;
}
-(void)layout{
    [super layout];
    if(_lab.active)[self refreshPanels];
}
-(BOOL)prepareObserver:(double)dt{
    auto& o=_lab;
    double now=CACurrentMediaTime();
    if(!_forecast)return NO;
    [self layoutWeather];
    if(_forecastStart&&now>=_forecastStart){
        _forecastStart=0;
        if(!_weatherQueue)_weatherQueue=dispatch_queue_create("uk.southdowns.nimbus.day",DISPATCH_QUEUE_SERIAL);
        auto job=_forecast;
        dispatch_async(_weatherQueue,^{
            // Hold the view for read-only terrain access until cancellation.
            if(!job->stop)job->run(self->_scene.land);
        });
    }
    int n=_forecast->available.load(std::memory_order_acquire);
    if(n>o.available){
        for(int i=o.available;i<n;i++)o.chart.hours[i]=_forecast->forecast.hours[i];
        o.available=n;_overlay.needsDisplay=YES;
    }
    if(o.paused&&!o.pending&&!_dirty&&!o.travelling()&&![_terrain refiningTrees])return NO;
    BOOL changed=_dirty;_dirty=NO;
    int ordinal=o.air.ordinal;
    o.tick(_labScrub||o.help||o.pending||dt>1.?0.:dt);
    if(o.air.ordinal!=ordinal)[self scheduleForecast:NO];
    [_draft clock:o.air.ordinal seconds:o.utc];
    if(now<_seekReady||!_forecast->prepare(_scene.land,o.seconds())){
        [_draft busy:YES];
        if(changed||!o.pending)_overlay.needsDisplay=YES;
        o.pending=true;return NO;
    }
    o.pending=false;[_draft busy:NO];return YES;
}
-(void)observerTick:(double)dt{
    if(![self prepareObserver:dt])return;
    auto& o=_lab;
    auto size=self.bounds.size;
    o.present(_scene,size.width/std::max(1.,size.height));
    [_terrain presentScene:_scene weather:o.air];
    _overlay.needsDisplay=YES;
    self.window.title=@"Open Sky Nimbus    ·    Weather & flight setup";
}
-(void)saveWeatherSection{
    _lab.paused=true;_lab.clearKeys();_dirty=YES;
    NSSavePanel* save=[NSSavePanel savePanel];
    save.title=@"Export vertical air and cloud water";
    save.nameFieldStringValue=[NSString stringWithFormat:@"Downs-section-d%03d-%05d.csv",_lab.air.ordinal,int(_lab.utc)];
    if([save runModal]==NSModalResponseOK&&!_lab.exportSection(_scene.land,save.URL.fileSystemRepresentation)){
        NSAlert* a=[NSAlert new];a.messageText=@"Could not write this weather section.";[a runModal];
    }
    [self.window makeFirstResponder:self];
}
-(void)observerKey:(NSEvent*)e{
    using namespace weatherlab;
    unsigned n=e.keyCode;
    bool shift=(e.modifierFlags&NSEventModifierFlagShift)!=0;
    auto& o=_lab;
    _dirty=YES;o.fast=shift;
    if(_panelDrag.active()){_panelDrag.end();[self refreshPanels];}
    if(o.help){if(n==53||n==4||n==36)o.change(closeHelp);return;}
    if(n==53){[self closeWeatherLab];return;}
    if(n==0||n==2||n==13||n==1||n==12||n==14){o.held[n]=true;return;}
    if(e.isARepeat&&n!=123&&n!=124&&n!=125&&n!=126)return;
    switch(n){
        case 36:return;
        case 49:o.change(play);break;
        case 33:case 27:o.change(speedStep,-1);break;
        case 30:case 24:o.change(speedStep);break;
        case 123:case 124:o.paused=true;o.change(n==123?backMinute:aheadMinute,shift?15:1);break;
        case 125:case 126:o.change(probeHeight,n==125?-1:1);break;
        case 48:o.change(toggleTop);break;
        case 29:o.change(homeView);break;
        case 4:o.change(toggleHelp);break;
        case 3:o.change(toggleFollow);break;
        case 45:o.change(nextCore);break;
        case 37:o.change(toggleSlice,shift?-1:1);break;
        case 35:o.change(togglePlumes);break;
        case 5:if(shift)[_terrain toggleRenderer];else o.change(toggleShade);break;
        case 8:o.change(toggleClouds);break;
        case 9:o.change(toggleChart);break;
        case 7:if(shift)[self saveWeatherSection];else o.change(toggleSection);break;
        case 32:o.change(hide);break;
        case 15:o.setTime(43200);break;
    }
}
-(void)observerMouse:(NSEvent*)e{
    using namespace weatherlab;
    NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
    int n=_lab.clean?0:[_overlay action:p];
    _labOrigin=p;_labMotion=0;_labDrag=_labScrub=NO;_panelDrag.end();
    auto size=self.bounds.size;
    double k=panelScale(size.width,size.height);
    if(k<=0)return;
    auto layout=_lab.layout(size.width/k,size.height/k);
    _dayClick=n==collapseDay;
    if(_panelDrag.begin(_dayClick?panelMove+DayPane:n,p.x/k,p.y/k,layout,_lab.panels)){
        if(e.clickCount==2&&!_dayClick){
            _lab.panels.prefs[_panelDrag.id]={};
            _panelDrag.end();[self savePanels];
        }
        [self refreshPanels];return;
    }
    if((n>=panelFold&&n<panelFold+paneCount)||(n>=panelRestore&&n<panelRestore+paneCount)){
        bool fold=n<panelRestore;
        _lab.fold(n-(fold?panelFold:panelRestore),fold);
        [self refreshPanels];[self savePanels];return;
    }
    if(n==panelsMenu){
        NSMenu *menu=[[NSMenu alloc]initWithTitle:@"Panels"];menu.autoenablesItems=NO;
        auto add=[&](NSString* title,int tag){
            auto item=[menu addItemWithTitle:title action:@selector(panelChoice:) keyEquivalent:@""];
            item.target=self;item.tag=tag;
        };
        add(@"Minimise all panels",minimisePanels);
        add(@"Restore panels",restorePanels);
        add(_lab.compact?@"Full day chart":@"Compact timeline",collapseDay);
        [menu addItem:NSMenuItem.separatorItem];
        add(@"Reset panel layout",resetPanels);
        [menu popUpMenuPositioningItem:nil atLocation:p inView:self];return;
    }
    if(n==showSetup){_lab.change(n);[self refreshPanels];[self savePanels];return;}
    _dirty=YES;
    if(n==findFront){
        if(_lab.locateFront(_scene.land))[self scheduleForecast:YES];
        else [_overlay toast:@"Front outside this part of the map"];
        return;
    }
    if(n==centreDay){[self scheduleForecast:YES];return;}
    if(n==showLayers){
        NSMenu *m=[[NSMenu alloc]initWithTitle:@"Layers"];m.autoenablesItems=NO;
        auto add=[&](NSString* title,int tag,bool state){
            auto item=[m addItemWithTitle:title action:@selector(weatherLayer:) keyEquivalent:@""];
            item.target=self;item.tag=tag;item.state=state;
        };
        add(@"Clouds    C",toggleClouds,_lab.clouds);
        add(_lab.fields?@"All plumes    P":@"Thermal plumes    P",togglePlumes,_lab.plumes);
        add(@"Heat sources    G",toggleShade,_lab.heat);
        add(@"Probe profile    V",toggleChart,_lab.profile);
        add(@[@"Horizontal slice    L",@"Thermal slice    L",@"All lift slice    L"][_lab.slice],toggleSlice,_lab.slice);
        add(fronts::at(_lab.air,_lab.seconds()).pattern==fronts::SeaBreeze?@"Front section    X":@"Wind section    X",toggleSection,_lab.sectionOn);
        add(@"Hide controls    U",hide,false);
        [m popUpMenuPositioningItem:nil atLocation:p inView:self];return;
    }
    if(n==backToPlane){[self closeWeatherLab];return;}
    if(n==launchProbe){[self flyAtProbe];return;}
    if(n==jump){
        _lab.paused=true;_labScrub=YES;_lab.seek([_overlay fraction:p]);return;
    }
    if(_lab.pending&&n>=coreTag)return;
    if(n>=coreTag){
        size_t i=n-coreTag;
        if(i<_lab.columns.size())_lab.focus(_lab.columns[i].id);
        return;
    }
    if(n==block)return;
    if(n){_lab.change(std::abs(n),n<0?-1:1);return;}
    _labDrag=YES;
}
-(void)panelChoice:(NSMenuItem*)item{
    _lab.change(int(item.tag));[self refreshPanels];[self savePanels];
}
-(void)weatherLayer:(NSMenuItem*)item{
    _lab.change(int(item.tag));_dirty=YES;
}
