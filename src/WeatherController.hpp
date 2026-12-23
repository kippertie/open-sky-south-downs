// Methods of FlightView. The simulation and observer share a GPU scene.
// A trial launched at the probe has its own tape, controls and weather.
-(void)openWeatherLab{
    if(_lab.active)return;
    [self pauseForBlur];[self endNavigator];
    _lab.active=true;_lab.clean=_lab.help=false;_lab.clearKeys();
    _labDrag=_labScrub=NO;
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
        _lab.air=_session.air;
        if(!_lab.air.ordinal)_lab.air.ordinal=100;
        double utc=43200.+_lab.air.epoch+_session.f.time;
        _lab.air.epoch=0;_lab.air.holdSun=false;
        if(utc>=86400.&&_lab.air.day!=soaring::Single){
            _lab.air.ordinal=soaring::ordinalDay(_lab.air.ordinal+int(utc/86400.));
            utc=fmod(utc,86400.);
        }
        _lab.release();_lab.setTime(utc);_lab.paused=true;
        _lab.x=_session.f.x;_lab.y=_session.f.y;_lab.alt=_session.f.z;
        _lab.limit();
    }
    if(_lab.air.fieldSources!=_session.fieldSources&&!_parked){
        _lab.air.fieldSources=_session.fieldSources;_lab.release();
    }
    _overlay.hidden=NO;[_overlay observer:&_lab];
    _dialTime=-1;_nextTitle=0;_dirty=YES;_last=CACurrentMediaTime();
}
-(void)closeWeatherLab{
    _lab.active=false;_lab.clearKeys();_labScrub=_labDrag=NO;
    _clean=_cleanPaused=NO;
    [_overlay observer:nullptr];
    _last=CACurrentMediaTime();_nextTitle=0;_dialTime=-1;_dirty=YES;
    [self capture:NO];
}
-(void)flyAtProbe{
    [self closeWeatherLab];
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
-(void)observerTick:(double)dt{
    auto& o=_lab;
    if(o.paused&&!_dirty&&!o.travelling()&&![_terrain refiningTrees])return;
    _dirty=NO;
    // A focus change, a cold day seek or a drag cannot run down the
    // weather clock behind the user's back.
    o.tick(_labScrub||o.help||dt>1.?0.:dt);
    auto size=self.bounds.size;
    o.present(_scene,size.width/std::max(1.,size.height));
    [_terrain presentScene:_scene weather:o.air];
    _overlay.needsDisplay=YES;
    double now=CACurrentMediaTime();
    if(now>_nextTitle||o.paused){
        self.window.title=@"South Downs Soaring    ·    Explore the weather";
        _nextTitle=now+.6;
    }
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
    _dirty=YES;_labOrigin=p;_labMotion=0;
    if(n==backToPlane){[self closeWeatherLab];return;}
    if(n==launchProbe){[self flyAtProbe];return;}
    if(n==jump){
        _labScrub=YES;_lab.seek([_overlay fraction:p]);return;
    }
    if(n>=coreTag){
        size_t i=n-coreTag;
        if(i<_lab.columns.size())_lab.focus(_lab.columns[i].id);
        return;
    }
    if(n){_lab.change(std::abs(n),n<0?-1:1);return;}
    _labDrag=YES;
}
