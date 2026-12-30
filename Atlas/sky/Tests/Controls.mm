#define main simulator_main
#include "../src/Main.mm"
#undef main
#include <cassert>
static void capture(NSView* v,NSString* name){
    auto box=[[NSPanel alloc]initWithContentRect:v.bounds styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
    box.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    box.backgroundColor=deck::navy();
    box.contentView=v;
    [v layoutSubtreeIfNeeded];
    auto rect=v.bounds;
    auto bits=[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:nil pixelsWide:rect.size.width pixelsHigh:rect.size.height bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    auto ctx=[NSGraphicsContext graphicsContextWithBitmapImageRep:bits];
    [NSGraphicsContext saveGraphicsState];NSGraphicsContext.currentContext=ctx;
    [deck::navy() setFill];NSRectFill(NSInsetRect(rect,-32,-32));

    [v displayRectIgnoringOpacity:rect inContext:ctx];
    if([v.subviews.firstObject isKindOfClass:NSImageView.class]){
        auto background=(NSImageView*)v.subviews.firstObject;
        [background.image drawInRect:rect fromRect:NSZeroRect operation:NSCompositingOperationDestinationOver fraction:1.];
    }
    [NSGraphicsContext restoreGraphicsState];
    assert([[bits representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[@"build/tests/" stringByAppendingString:name] atomically:YES]);
    box.contentView=nil;
}
static void preview(const Land& land,bool trend,bool front) {
    Session s;cloudflights::configure(s,cloudflights::starts[0]);s.reset();
    if(front){
        s.air.epoch=1800.;
        fronts::loadPreset(s.air,4+fronts::SeaBreeze);
    }
    if(trend)fronts::loadPreset(s.air,4+fronts::Count);
    weatherlab::Observer o;o.active=true;o.paused=true;
    o.setAir(s.air,43200.+s.air.epoch);o.x=o.areaX=s.f.x;o.y=o.areaY=s.f.y;o.alt=s.f.z;
    o.aspect=16./9.;
    if(front){
        o.alt=600.;
        bool located=o.locateFront(land);
        assert(located&&o.x==12090.&&o.alt==600.&&o.sectionOn&&o.paused);
        o.areaX=o.x;o.areaY=o.y;
        printf("Front camera probe %.3f %.3f %.3f\n",o.x,o.y,o.alt);
    }
    auto job=std::make_shared<weatherlab::ForecastJob>(o.air,o.x,o.y);
    job->run(land);o.chart=job->forecast;o.available=job->available;
    assert(o.available==49);
    printf("Rewind storage %.1f MB\n",job->bytes/1.e6);
    if(!front)for(double t:{54000.,32400.,63000.,46800.,52200.}){
        o.setTime(t);assert(job->prepare(land,o.seconds()));o.inspect(land);
        auto flight=o.atFlightTime(135.);
        soaring::Field a,b;
        soaring::lowerClouds(land,o.air,o.seconds(),o.x,o.y,12000.,a);
        soaring::lowerClouds(land,flight,135.,o.x,o.y,12000.,b);
        assert(a.size()==b.size());
        for(size_t i=0;i<a.size();i++)assert(a[i].id==b[i].id&&a[i].base==b[i].base);
    }
    auto image=[[NSImage alloc]initWithContentsOfFile:front?@"build/shots/weather2807/front.png":trend?@"build/shots/trend2805/late.png":@"build/shots/weather2807/normal.png"];
    NSRect r=NSMakeRect(0,0,1280,720);
    auto view=[[NSView alloc]initWithFrame:r];
    auto overlay=[[Overlay alloc]initWithFrame:r];
    auto draft=[[SDFlightSetup alloc]initWithSession:s terrain:land];
    if(image){
        auto bg=[[NSImageView alloc]initWithFrame:r];
        bg.imageScaling=NSImageScaleAxesIndependently;bg.image=image;[view addSubview:bg];
    }
    [view addSubview:overlay];[overlay observer:&o];
    [view addSubview:draft];
    double k=weatherlab::panelScale(r.size.width,r.size.height);
    weatherlab::positionDraft(draft,o,r.size);
    if(front){
        [draft showPage:1];
        assert(job->prepare(land,o.seconds()));o.inspect(land);
        const auto& cut=o.cut;
        assert(cut.marine&&cut.dy>0.);
        for(int i=0;i<cut.nx;i+=4)for(int j=0;j<cut.nz;j+=3){
            if(j*50.<=cut.ground[i])continue;
            auto q=o.air.sample(land,cut.east[i],cut.north[i],j*50.,o.seconds());
            auto c=cut.at(i,j);
            assert(std::abs(c.total-q.z)<1.e-5);
            assert(std::abs(c.along-cut.dx*q.x-cut.dy*q.y)<1.e-5);
        }
        capture(view,@"Front.png");
        using namespace weatherlab;
        assert([overlay action:NSMakePoint(729,680)]==toggleHaze);
        auto bg=(NSImageView*)view.subviews.firstObject;
        assert([overlay action:NSMakePoint(740*k,r.size.height-96*k)]==findFront);
        o.change(toggleHaze);
        bg.image=[[NSImage alloc]initWithContentsOfFile:@"build/shots/weather2807/clear_front.png"];
        o.change(minimisePanels);
        positionDraft(draft,o,r.size);assert(draft.hidden);
        capture(view,@"Minimal.png");
        assert([overlay action:NSMakePoint(43,20)]==panelRestore+SetupPane);
        assert([overlay action:NSMakePoint(200,20)]==panelRestore+DayPane);
        o.fold(SectionPane,false);o.fold(DayPane,false);o.change(collapseDay);
        o.panels.prefs[SectionPane]={.0,.23,644,242,true,false};
        o.panels.prefs[DayPane]={1,0,712,270,true,false};
        capture(view,@"ClearSection.png");
        assert([overlay action:NSMakePoint(831,72)]==jump);
        o.change(resetPanels);o.clearHaze=false;
        bg.image=image;positionDraft(draft,o,r.size);
        capture(view,@"Restored.png");
        assert([overlay action:NSMakePoint(740*k,r.size.height-96*k)]==weatherlab::findFront);
        [overlay observer:nullptr];return;
    }
    if(trend){
        [draft showPage:4];
        auto bg=(NSImageView*)view.subviews.firstObject;
        for(auto entry:{std::pair{"early",9.},std::pair{"mid",12.25},std::pair{"late",14.5}}){
            auto field=[[NSImage alloc]initWithContentsOfFile:[NSString stringWithFormat:@"build/shots/trend2805/%s.png",entry.first]];
            assert(field);bg.image=field;
            o.setTime(entry.second*3600.);[draft clock:o.air.ordinal seconds:o.utc];
            assert(job->prepare(land,o.seconds()));o.inspect(land);
            capture(view,[NSString stringWithFormat:@"change-%s.png",entry.first]);
        }
        [overlay observer:nullptr];return;
    }
    for(int i=0;i<5;i++){
        [draft showPage:i];
        o.change(i==1?weatherlab::showLift:i==2?weatherlab::showSlice:weatherlab::showSky);
        o.inspect(land);
        capture(view,@[@"Preview.png",@"Lift.png",@"Date.png",@"Launch.png",@"Trend.png"][i]);
        assert([overlay action:NSMakePoint(700*k,172*k)]==weatherlab::jump);
        assert([overlay action:NSMakePoint(365*k,r.size.height-40*k)]==weatherlab::showSky);
    }
    [draft showPage:0];
    {
        using namespace weatherlab;
        o.change(showLift);o.inspect(land);
        o.panels.prefs[DayPane]={0.,.0,825.,276.,true,false};
        o.panels.prefs[SetupPane]={1.,.92,300.,492.,true,false};
        o.panels.prefs[ProfilePane]={.0,1.,193.,304.,true,false};
        positionDraft(draft,o,r.size);
        capture(view,@"Arranged.png");
        assert([overlay action:NSMakePoint(24,53)]==chartInfo);
        assert([overlay action:NSMakePoint(510,151)]==jump);
        double f=[overlay fraction:NSMakePoint(510,151)];
        assert(std::abs(f-(510.-16.-173.)/625.)<.0001);
        auto saved=panelRecord(o);
        o.change(resetPanels);readPanels(o,saved);assert(o.panels.prefs[DayPane].width==825.);
        assert([saved isEqual:panelRecord(o)]);
        o.change(resetPanels);o.change(showSky);positionDraft(draft,o,r.size);
    }
    if(image){
        auto bg=(NSImageView*)view.subviews.firstObject;
        for(auto entry:{std::pair{"morning",9.},std::pair{"noon",12.},std::pair{"evening",18.5}}){
            auto field=[[NSImage alloc]initWithContentsOfFile:[NSString stringWithFormat:@"build/shots/day2805/%s.png",entry.first]];
            if(!field)continue;
            o.setTime(entry.second*3600.);[draft clock:o.air.ordinal seconds:o.utc];
            assert(job->prepare(land,o.seconds()));o.inspect(land);
            bg.image=field;
            capture(view,[NSString stringWithFormat:@"%s.png",entry.first]);
        }
        o.setTime(52200.);[draft clock:o.air.ordinal seconds:o.utc];
        assert(job->prepare(land,o.seconds()));o.inspect(land);bg.image=image;
    }
    o.change(weatherlab::chartInfo);draft.hidden=YES;capture(view,@"Readings.png");
    o.change(weatherlab::closeHelp);o.change(weatherlab::collapseDay);
    assert(o.compact&&!o.help);draft.hidden=NO;
    capture(view,@"Compact.png");
    assert([overlay action:NSMakePoint(720*k,66*k)]==weatherlab::jump);
    o.change(weatherlab::collapseDay);o.change(weatherlab::showLift);o.inspect(land);
    r=NSMakeRect(0,0,820,500);view.frame=r;overlay.frame=r;
    k=weatherlab::panelScale(r.size.width,r.size.height);
    if(image)view.subviews.firstObject.frame=r;
    weatherlab::positionDraft(draft,o,r.size);
    capture(view,@"Small.png");
    assert([overlay action:NSMakePoint(720*k,172*k)]==weatherlab::jump);
    [overlay observer:nullptr];
}
int main(int argc,char** argv){
 @autoreleasepool {
    [NSApplication sharedApplication];
    auto land=std::make_unique<Land>();
    const char* env=std::getenv("SKY_RESOURCES");
    std::string root=env&&*env?env:"build/Open Sky Atlas.app/Contents/Resources";
    if(!env&&![[NSFileManager defaultManager]fileExistsAtPath:@(root.c_str())])
        root="build/South Downs Open Sky.app/Contents/Resources";
    assert(land->load((root+"/Downs.bin").c_str()));
    if(argc>1)preview(*land,std::string(argv[1])=="trend",std::string(argv[1])=="front");
    Session s;cloudflights::configure(s,cloudflights::starts[8]);s.reset();
    auto draft=[[SDFlightSetup alloc]initWithSession:s terrain:*land];
    SDCloudBase* base=[draft valueForKey:@"base"];
    NSSlider* slider=[base valueForKey:@"height"];
    slider.doubleValue=3030;[slider sendAction:slider.action to:slider.target];
    assert(std::abs(base.metres-british::metres(3000))<.01&&!s.air.cloudBaseMSL);
    [draft applyTo:s];s.reset();assert(s.air.cloudBaseMSL==base.metres);
    capture(draft,@"Weather.png");
    NSSegmentedControl* page=[draft valueForKey:@"page"];
    page.selectedSegment=1;[page sendAction:page.action to:page.target];
    capture(draft,@"Air.png");
    [draft showPage:2];capture(draft,@"Day.png");
    [draft showPage:3];capture(draft,@"LaunchTab.png");
    [draft showPage:4];capture(draft,@"TrendTab.png");
    NSSlider *shear=[draft valueForKey:@"shear"];
    shear.doubleValue=10;[shear sendAction:shear.action to:shear.target];
    assert(fabs(british::knots([draft draftWeather].shearMS)-10)<.01);
    [draft showPage:0];
    NSPopUpButton* menu=[draft valueForKey:@"weather"];
    for(int i=0;i<menu.numberOfItems;++i){
        [menu selectItemAtIndex:i];[menu sendAction:menu.action to:menu.target];
        [draft applyTo:s];s.reset();
        assert(fronts::menuIndex(s.air)==i);
        assert((s.air.cloudBaseMSL>0)==fronts::adjustableBase(s.air.day,s.air.pattern));
    }
    auto choose=[&](int i){[menu selectItemAtIndex:i];[menu sendAction:menu.action to:menu.target];};
    auto move=[&](NSString* key,double value){
        NSSlider* slide=[draft valueForKey:key];assert(slide.enabled);
        slide.doubleValue=value;[slide sendAction:slide.action to:slide.target];
    };
    choose(soaring::Fair);[draft clock:172 seconds:14*3600.];
    move(@"humidity",14);move(@"lapse",7.9);move(@"uplift",7);
    assert([draft draftWeather].pattern==fronts::Thunder);
    move(@"humidity",-20);assert(!fronts::convectiveRain([draft draftWeather].pattern));
    choose(soaring::Fair);move(@"trendHour",12.25);move(@"trendHours",4.5);
    move(@"trendMoisture",14);move(@"trendTemp",3);move(@"trendHeating",22);
    move(@"trendLapse",2.1);move(@"trendUplift",7);
    [draft clock:172 seconds:8*3600.];assert([draft draftWeather].pattern==fronts::Ordinary);
    [draft clock:172 seconds:15*3600.];assert([draft draftWeather].pattern==fronts::Thunder);
    [draft clock:172 seconds:8*3600.];assert([draft draftWeather].pattern==fronts::Ordinary);
    [(NSButton*)[draft valueForKey:@"resetTrend"] performClick:nil];
    assert(![draft draftWeather].trend.active());
    [[base valueForKey:@"autoBase"] performClick:nil];assert(!base.metres);
    __block int last=-1;
    auto detail=[[SDQuickDetail alloc]initWithEdit:^(NSInteger a,NSInteger b){last=int(a);}];
    auto scene=std::make_unique<Scene>();graphics::DetailPreset presets;
    scene->fineClouds=true;[detail read:*scene presets:presets metal:YES];[detail rate:0 paused:YES];
    capture(detail,@"Display.png");
    [[detail valueForKey:@"nimbus"] performClick:nil];assert(last==27);
    puts("All weather presets, base target, Auto and display controls passed.");
 }
}
