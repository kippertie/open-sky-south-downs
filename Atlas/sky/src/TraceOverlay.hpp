#pragma once
// A north-up repeat of the recorded vario trace. The panel itself always
// shows GPS positions. Only this inset can translate them with sampled wind.
NSRect traceBox(NSSize a,const Session& s,const Scene& scene) {
    double top=a.height-(scene.rig.mode==ViewMode::Pilot?16.:88.);
    double reserved=s.review?160.*scaler(a)+12.:115.;
    double k=std::min({1.16,std::max(.8,scaler(a)),(top-reserved)/265.});
    k=std::max(.62,k);
    if(a.height>a.width*1.2&&a.width>=390.)
        k=std::min({1.20,(a.width-32.)/412.,(top-reserved)/265.});
    return NSMakeRect(a.width-16.-228.*k,top-265.*k,228.*k,265.*k);
}
void drawTrace(NSRect frame,const Session& s) {
    auto path=flighttrace::make(s,s.driftTrace);
    const auto& points=path.points;
    auto ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx,frame.origin.x,frame.origin.y);
    CGContextScaleCTM(ctx,frame.size.width/228.,frame.size.height/265.);
    box(0,0,228,265,0x091922,.895,14);
    text(s.driftTrace?@"Wind drift":@"Ground track",14,238,13,white,NSFontWeightSemibold);
    text(@"⇧ T",212,239,11.5,grey,NSFontWeightSemibold,false,1.);
    box(11,230,206,1,0x638592,.42);
    // Range rings remain at exact, marked distances as the scale changes.
    // Half a minute of straight flight or several complete turns will fit.
    double metres=4.55-2.25*path.zoom;
    double cx=114,cy=138;
    auto line=[&](double x1,double y1,double x2,double y2,int colour,double width,double alpha=1.){
        CGContextSetRGBStrokeColor(ctx,(colour>>16&255)/255.,(colour>>8&255)/255.,(colour&255)/255.,alpha);
        CGContextSetLineWidth(ctx,width);
        CGContextMoveToPoint(ctx,x1,y1);CGContextAddLineToPoint(ctx,x2,y2);
        CGContextStrokePath(ctx);
    };
    CGContextSaveGState(ctx);
    CGContextClipToRect(ctx,CGRectMake(6,47,216,182));
    line(cx,51,cx,222,0xb9d9e1,.65,.23);
    line(10,cy,218,cy,0xb9d9e1,.65,.23);
    for(double r:{100.,200.,300.,400.,500.}){
        double pixels=r/metres;
        if(pixels>117)continue;
        CGContextSetRGBStrokeColor(ctx,.72,.87,.92,r==200?.38:.22);
        CGContextSetLineWidth(ctx,r==200?1.:.7);
        CGContextStrokeEllipseInRect(ctx,CGRectMake(cx-pixels,cy-pixels,2*pixels,2*pixels));
    }
    CGContextSetLineCap(ctx,kCGLineCapRound);
    CGContextSetLineJoin(ctx,kCGLineJoinRound);
    auto at=[&](const flighttrace::Sample& p){return CGPointMake(cx+p.east/metres,cy+p.north/metres);};
    if(points.size()>1){
        static thread_local flighttrace::Raster tile;
        tile.reset(228,190);
        CGPoint b=at(points.back());
        for(size_t i=points.size()-1;i>0;--i){
            const auto& p=points[i];
            CGPoint a=at(points[i-1]);
            double f=1-std::min(1.,p.age/120.);
            float radius=1.45+.725*f;
            tile.line(a.x,a.y-43,b.x,b.y-43,radius,radius+1.25f,
                      flighttrace::rgb(.5*(points[i-1].vario+p.vario)),.52+.48*f);
            b=a;
        }
        flighttrace::composite(tile,ctx,0,43);
    }
    // Silhouette is the actual heading, distinct from over-ground movement.
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx,cx,cy);
    CGContextRotateCTM(ctx,-s.f.hdg);
    for(int pass=0;pass<2;++pass){
        int ink=pass?0xfffdfa:0x00121a;
        double b=pass?2.5:5.;
        line(0,-8,0,9,ink,b);line(-12,1.2,12,1.2,ink,b);
        line(-4,-7,4,-7,ink,b*.86);
    }
    CGContextRestoreGState(ctx);
    CGContextRestoreGState(ctx);
    // Wind arrow points downwind. Always use the observed component mean.
    double speed=std::hypot(path.eastWind,path.northWind);
    if(speed>.2){
        CGContextSaveGState(ctx);
        CGContextTranslateCTM(ctx,23,215);
        CGContextRotateCTM(ctx,-std::atan2(path.eastWind,path.northWind));
        line(0,-7,0,7,sea,1.65);line(0,7,-4,1,sea,1.65);line(0,7,4,1,sea,1.65);
        CGContextRestoreGState(ctx);
        text([NSString stringWithFormat:@"%.0f kt",speed*1.943844],34,208,10.7,sea,NSFontWeightMedium,true);
    }
    text(@"N",211,208,11,grey,NSFontWeightBold,false,1.);
    double scale=100./metres;
    double start=212-scale;
    line(start,57,212,57,white,1.1,.82);
    line(start,57,start,60,white,1.1,.82);line(212,57,212,60,white,1.1,.82);
    text(@"100 m",212,61,10,white,NSFontWeightMedium,false,1.);
    box(11,45,206,1,0x638592,.46);
    text(@"TE   kt",13,26,10.5,grey,NSFontWeightMedium);
    for(int i=0;i<38;i++)box(14+i*2,18,2.2,4,flighttrace::rgb(british::mps(-4.+10.*i/37.)));
    text(@"−4",13,3.5,10,grey,NSFontWeightRegular,true);
    text(@"0",44,3.5,10,grey,NSFontWeightRegular,true,.5);
    text(@"+6",90,3.5,10,grey,NSFontWeightRegular,true,1.);
    text([NSString stringWithFormat:@"%.0f s mean",path.period],213,26,10.5,grey,NSFontWeightMedium,true,1.);
    text(path.period<.5?@"—":[NSString stringWithFormat:@"%+.1f kt",british::knots(path.mean)],
        214,4.5,16,path.period<.5?white:flighttrace::rgb(path.mean),NSFontWeightSemibold,true,1.);
    CGContextRestoreGState(ctx);
}
