// Private AppKit drawing routines for the original N1 map.
// Uses the existing glass, atlas region, compass and terrain shading.
void navPage(const MapView& map,const instrument::Display& display){
    const auto& r=display.r;
    const auto& c=display.prefs;
    const auto& sites=*map.sites;
    const int siteCount=int(sites.size());
    constexpr unsigned ink=0x0a1821,pale=0xeaf4ed,sea=0x9adad8,gold=0xffd576;
    const double left=nav.x,bottom=nav.y,x=map.x,y=map.y;
    auto row=[&](double u,double v,NSString* message,double size,unsigned colour){
        text(left+u,bottom+v,message,size,colour,true);
    };
    auto deg=[](double v){return (int(std::lround(v))%360+360)%360;};
    auto fmt=[](double mps){double value=british::knots(mps);return [NSString stringWithFormat:@"%+.1f",std::abs(value)<.045?0.:value];};
    [NSGraphicsContext saveGraphicsState];
    [rect(left,bottom,nav.w,nav.h) addClip];
    fill(rect(left,bottom+pageTop,nav.w,nav.h-pageTop),ink);
    fill(rect(left,bottom,nav.w,pageBottom),ink);
    [NSGraphicsContext saveGraphicsState];
    [rect(left,bottom+pageBottom,nav.w,pageTop-pageBottom) addClip];
    [NSGraphicsContext saveGraphicsState];
    auto ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextTranslateCTM(ctx,x,0.);
    CGContextScaleCTM(ctx,map.xStretch,1.);
    CGContextTranslateCTM(ctx,-x,0.);
    double metres=50;
    for(double d:{50.,100.,200.,500.,1000.,2000.,5000.,10000.,20000.,50000.,100000.})
        if(d/map.mpp<=112.)metres=d;
    double radius=metres/map.mpp;
    for(double rad=radius;rad<217.;rad+=radius)stroke(circle(x,y,rad),0xc9e6dd,1.2,.37);
    auto localChart=skychart::local();
    bool drawAir=c.airspace&&localChart&&!localChart->zones.empty();
    if(drawAir){
        [NSGraphicsContext saveGraphicsState];
        CGContextTranslateCTM(ctx,x-235.,y-235.);
        skychart::Plot{display.x,display.y,map.mpp,470.,470.}.paint(
            *localChart,skychart::sliceFeet(display.msl),15,nullptr,true);
        [NSGraphicsContext restoreGraphicsState];
    }
    const auto& task=c.task;
    if(task.active()){
        auto here=[&](const instrument::Site& p){
            return Pt{x+(p.x-display.x)/map.mpp,y+(p.y-display.y)/map.mpp};
        };
        for(size_t j=1;j<task.points.size();j++){
            auto a=here(task.points[j-1]),b=here(task.points[j]);
            stroke(line(a,b),ink,4,.7);
            stroke(line(a,b),j<task.visits.size()?0x90baaa:0xffaad6,2,.85);
        }
        for(size_t j=0;j<task.points.size();j++){
            auto t=here(task.points[j]);
            fill(circle(t.x,t.y,5),ink);
            stroke(circle(t.x,t.y,4),j<task.visits.size()?sea:0xffaad6,2);
            if(j==task.index())stroke(circle(t.x,t.y,instrument::Task::radius/map.mpp),0xffaad6,1.5,.9);
        }
    }
    if(!r.thermal&&r.distance>25.&&!task.finished()){
        Pt dest=point(x,y,std::min(126.,r.distance/map.mpp),r.direction);
        stroke(line({x,y},dest),ink,6,.94);
        stroke(line({x,y},dest),0xff8ad0,3.3);
        if(r.distance/map.mpp<=126.){
            fill(circle(dest.x,dest.y,7),ink);
            stroke(circle(dest.x,dest.y,6),0xffaad6,3);
        }else{
            for(double a:{-33.,33.})stroke(line(dest,point(dest.x,dest.y,-13,r.direction+a)),0xff9dd1,3.5);
        }
    }
    if(r.trackValid){
        Pt ahead=point(x,y,117,r.track);
        stroke(line({x,y},ahead),ink,3.8,.85);
        stroke(line({x,y},ahead),pale,1.6);
    }
    flightPath(map,r.thermal&&!c.overview);
    auto dots=instrument::driftDots(r,display.path,map.mpp);
    for(auto& dot:dots.points){
        auto p=map.at(dot.east,dot.north);
        double size=2.1+1.9*std::clamp(dot.vario/1.8,0.,1.);
        fill(circle(p.x,p.y,size+.98),ink,.85);
        fill(circle(p.x,p.y,size),flighttrace::rgb(dot.vario),.93);
    }
    // Labels stay upright, in LCD pixels, independent of map scaling.
    [NSGraphicsContext restoreGraphicsState];
    std::vector<NSRect> occupied={NSMakeRect(x-23,y-23,46,46),
        NSMakeRect(left,bottom+330,57,63),NSMakeRect(left+240,bottom+329,66,63),
        NSMakeRect(left+94,bottom+360,118,33)};
    struct Marker {double x,y; const char* code; unsigned colour;};
    std::vector<Marker> visible;
    for(int i=0;i<siteCount;++i){
        // Give the selected waypoint first choice of label position.
        int index=(i+c.target)%siteCount;
        auto& tp=sites[index];
        if(!*tp.code)continue;
        double px=x+map.xStretch*(tp.x-display.x)/map.mpp;
        double py=y+(tp.y-display.y)/map.mpp;
        if(px<left+4||px>left+nav.w-4||py<bottom+131||py>bottom+pageTop-4)continue;
        unsigned hue=task.active()?(strcmp(tp.code,task.goal().code)==0?0xffaad6:gold):(i?gold:0xffaad6);
        if(std::any_of(visible.begin(),visible.end(),[&](const Marker& m){
            return std::hypot(px-m.x,py-m.y)<7.;
        }))continue;
        visible.push_back({px,py,tp.code,hue});
        occupied.push_back(NSMakeRect(px-5,py-5,10,10));
        fill(circle(px,py,5.3),ink);stroke(circle(px,py,3.8),hue,2.1);
    }
    // Nearby traffic comes from the terrain-masked local receiver, even
    // when the pilot is looking away. Relative labels use hundreds of feet.
    for(unsigned k=0;k<display.nearby.count;++k){
        const auto& mark=display.nearby.points[k];
        double px=x+map.xStretch*mark.east/map.mpp,py=y+mark.north/map.mpp;
        if(px<left+9.||px>left+nav.w-9.||py<bottom+136.||py>bottom+pageTop-11.)continue;
        NSRect dot=NSMakeRect(px-8.,py-8.,16.,16.);
        if(std::any_of(occupied.begin(),occupied.end(),[&](NSRect r){return NSIntersectsRect(dot,r);}))continue;
        occupied.push_back(dot);
        unsigned colour=mark.range<720.&&std::abs(mark.vertical)<110.?0xffa555:0x7efffd;
        double a=mark.track*180./M_PI;
        auto nose=point(px,py,9.,a),port=point(px,py,7.,a-139.),star=point(px,py,7.,a+139.);
        auto shape=[Path bezierPath];
        [shape moveToPoint:nose];[shape lineToPoint:port];[shape lineToPoint:Pt{px,py}];
        [shape lineToPoint:star];[shape closePath];
        stroke(shape,ink,3.7);fill(shape,colour);
        if(mark.powered)stroke(line(point(px,py,-7.,a-90.),point(px,py,7.,a-90.)),colour,1.6);
        if(k>=4||map.mpp>54.)continue;
        int relative=int(std::round(british::feet(mark.vertical)*.01));
        for(double delta:{-15.,15.}){
            NSRect spot=NSMakeRect(px-15.,py+delta-7.,30.,14.);
            if(NSMinX(spot)<left||NSMaxX(spot)>left+nav.w||NSMinY(spot)<bottom+133.||NSMaxY(spot)>bottom+pageTop)continue;
            if(std::any_of(occupied.begin(),occupied.end(),[&](NSRect r){return NSIntersectsRect(spot,r);}))continue;
            occupied.push_back(spot);
            fill(rect(spot.origin.x,spot.origin.y,30.,14.,3),ink,.89);
            text(px,py+delta,relative?[NSString stringWithFormat:@"%+d",relative]:@"0",12,colour,true);
            break;
        }
    }
    for(auto [px,py,code,hue]:visible){
        for(auto offset:{Pt{0.,15.},Pt{0.,-15.},Pt{26.,0.},Pt{-26.,0.}}){
            double tx=px+offset.x,ty=py+offset.y;
            NSRect r=NSMakeRect(tx-19,ty-9,38,18);
            if(tx<left+21||tx>left+nav.w-21||ty<bottom+140||ty>bottom+pageTop-11)continue;
            if(std::any_of(occupied.begin(),occupied.end(),[&](NSRect b){return NSIntersectsRect(r,b);}))continue;
            occupied.push_back(NSInsetRect(r,-2,-2));
            fill(rect(tx-19,ty-9,38,18,3),ink,.88);
            text(tx,ty,[NSString stringWithUTF8String:code],13,hue,true);
            break;
        }
    }
    [NSGraphicsContext saveGraphicsState];
    CGContextTranslateCTM(ctx,x,0.);
    CGContextScaleCTM(ctx,map.xStretch,1.);
    CGContextTranslateCTM(ctx,-x,0.);
    // The symbol is aligned with ground track. It has no access to the
    // simulated aircraft's true yaw or to any unobserved thermal position.
    if(r.trackValid){
        for(bool shadow:{true,false}){
            double w=shadow?8.:4.;unsigned colour=shadow?ink:pale;
            stroke(line(point(x,y,-15,r.track),point(x,y,14,r.track)),colour,w);
            stroke(line(point(x,y,20,r.track-82),point(x,y,20,r.track+82)),colour,w);
            stroke(line(point(x,y,15,r.track-153),point(x,y,15,r.track+153)),colour,w*.86);
        }
    }else{
        fill(circle(x,y,7),ink);fill(circle(x,y,4),pale);
    }
    [NSGraphicsContext restoreGraphicsState];
    if(r.air.valid&&r.air.speed()>.25){
        double a=r.air.fromDegrees()+180.;
        Pt tail=point(left+31,bottom+359,-14,a),head=point(left+31,bottom+359,14,a);
        fill(circle(left+31,bottom+359,22),ink,.72);
        stroke(line(tail,head),sea,3.3);
        for(double k:{-34.,34.})stroke(line(head,point(head.x,head.y,-10,a+k)),sea,3.);
    }
    fill(rect(left+245,bottom+332,52,55,5),ink,.76);
    row(271,374,@"N",17,pale);
    row(271,349,metres<1000?[NSString stringWithFormat:@"%.0f m",metres]:
        [NSString stringWithFormat:@"%.0f km",metres/1000.],14,pale);
    fill(rect(left+6,bottom+102,91,26,3),ink,.87);
    row(26,115,@"TRK",13,sea);
    row(70,115,r.trackValid?[NSString stringWithFormat:@"%03d°",deg(r.track)]:@"—",18,pale);
    fill(rect(left+92,bottom+361,122,25,4),ink,.92);
    if(task.active())row(153,373,task.finished()?@"FINISHED":[NSString stringWithFormat:@"POINT  %zu / %zu",task.index()+1,task.points.size()],15,gold);
    else row(153,373,[NSString stringWithFormat:@"OLC  %.1f km",display.score.weighted*.001],16,gold);
    if(!r.thermal){
        fill(rect(left+111,bottom+102,187,26,3),ink,.89);
        row(204,115,r.xcSeconds>=5.?[NSString stringWithFormat:@"XC %.0fs   %.0f km/h",r.xcSeconds, british::kmh(r.xcSpeed)]:@"XC  —  km/h",15,pale);
    }
    // Track-relative twelve o'clock warning. Keep the map and own-
    // aircraft marker visible, even at the smallest scale or in a turn.
    if(r.trackValid){
        const auto alarm=display.nearby.warning(r.track,r.groundSpeed);
        if(alarm.level){
            unsigned band=alarm.level==3?0xc32222:alarm.level==2?0xab3a12:0x8a5210;
            fill(rect(left+5,bottom+313,296,77,8),ink);
            fill(rect(left+8,bottom+316,290,71,6),band);
            double ax=left+50,ay=bottom+351;
            fill(circle(ax,ay,30.),ink);stroke(circle(ax,ay,29.),0xffffff,1.7);
            for(int k=0;k<12;k++){
                bool here=(k==alarm.clock%12);
                stroke(line(point(ax,ay,here?14.:21.,30*k),point(ax,ay,26.,30*k)),
                       here?0xff683e:0xaac1bf,here?8.:1.5);
            }
            stroke(line({ax-9,ay},{ax+9,ay}),pale,3.);
            stroke(line({ax,ay-9},{ax,ay+8}),pale,2.8);
            row(190,366,[NSString stringWithFormat:@"FLARM   %02d h",alarm.clock],25,0xffffff);
            const int feet=int(std::round(british::feet(alarm.vertical)*.1))*10;
            row(190,336,[NSString stringWithFormat:@"%.0f m   %+.0f ft",alarm.range,double(feet)],20,pale);
        }
    }
    [NSGraphicsContext restoreGraphicsState];

    bool autoPage=c.page==instrument::Page::Auto;
    const bool glidePlan=r.touring&&!r.thermal;
    NSString* name=r.thermal?@"THERMAL":glidePlan?@"GLIDE ONLY":@"CRUISE";
    row(56,438,name,glidePlan?15:17,sea);
    if(glidePlan)
        row(56,412,drawAir?@"FEATHER · AIP":c.airspace?@"FEATHER · NO AIP":@"IF FEATHERED",11,drawAir?sea:pale);
    else
        row(56,412,drawAir?(autoPage?@"AUTO · AIP":@"MAN · AIP"):c.airspace?@"NO AIP":autoPage?@"AUTO":@"MANUAL",13,drawAir?sea:pale);
    stroke(line({left+111,bottom+404},{left+111,bottom+446}),0x375963,1.2);
    if(r.thermal){
        row(208,437,c.overview?@"FULL FLIGHT":dots.points.empty()?@"GROUND":@"DRIFT DOTS",18,gold);
        row(208,412,r.air.valid&&r.age<=1.?
            [NSString stringWithFormat:@"CIRCLE    %.1f s",r.air.seconds]:
            !r.air.valid?@"LEARNING WIND":@"GROUND TRACK",15,pale);
    }else{
        NSString* title=[NSString stringWithUTF8String:task.active()?task.goal().name:sites[std::clamp(c.target,0,siteCount-1)].name];
        if(title.length>23)title=[[title substringToIndex:22] stringByAppendingString:@"…"];
        row(208,438,title,title.length>18?12:title.length>13?16:19,pale);
        row(208,412,r.distance>25.?[NSString stringWithFormat:@"%03d°    %.2f km",deg(r.direction),r.distance/1000.]:@"AT POINT",17,gold);
    }
    fill(rect(left,bottom+65,nav.w,31),0x193440);
    if(r.air.valid){
        row(85,80,r.air.speed()<=.25?@"CALM":[NSString stringWithFormat:@"%03d°  %.1f kt",deg(r.air.fromDegrees()),r.air.speed()*1.943844],19,sea);
        row(230,80,r.age>=1.?[NSString stringWithFormat:@"HELD  %.0f s",r.age]:
             r.air.residual<.65?@"WIND  GOOD":@"WIND  FAIR",14,r.age>=1.?gold:pale);
    }else row(153,80,r.thermal?@"WIND    —    NEED A TURN":@"WIND    —    STILL-AIR PLAN",16,gold);
    auto cell=[&](int i,NSString* label,NSString* value,unsigned colour){
        double u=51+102*i;
        if(i)stroke(line({left+u-51,bottom+5},{left+u-51,bottom+59}),0x36505e,1.3);
        row(u,49,label,14,sea);row(u,21,value,value.length>5?22:28,colour);
    };
    if(r.thermal){
        cell(0,@"TE  kt",fmt(display.path.points.back().vario),pale);
        cell(1,@"20 s  kt",r.seconds>=19.9?fmt(r.mean):@"—",pale);
        cell(2,@"TURN  kt",r.air.valid&&r.age<1.?fmt(r.air.climb):@"—",gold);
    }else{
        cell(0,@"MC  kt",[NSString stringWithFormat:@"%.1f",british::knots(c.mc)],gold);
        cell(1,@"STF  kt",r.leg.valid?[NSString stringWithFormat:@"%.0f",r.leg.eas*1.943844]:@"—",pale);
        cell(2,@"MARGIN ft",r.leg.valid?[NSString stringWithFormat:@"%+.0f",r.arrival/.3048]:@"—",
             r.leg.valid?(r.arrival<0.?0xff8c78:0xa2edab):pale);
    }
    [NSGraphicsContext restoreGraphicsState];
}
