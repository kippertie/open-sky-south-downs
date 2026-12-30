#pragma once
// Heading-up plan view. The colours on the hills show the same sample
// plane. The signed number is the ridge component at the glider itself.
inline void windRose(const RidgeGuide& g,const Flight& f,const Scene& scene,NSSize size){
    if(!g.active()||size.width<500||size.height<350)return;
    auto ctx=NSGraphicsContext.currentContext.CGContext;
    double k=std::clamp(scaler(size),.72,1.14);
    double top=size.height-(scene.rig.mode==ViewMode::Pilot?16.:86.);
    CGContextSaveGState(ctx);CGContextTranslateCTM(ctx,size.width-16.-k*188.,top-k*207.);
    CGContextScaleCTM(ctx,k,k);
    box(0,0,188,207,black,.86,12);
    text(@"RIDGE",12,181,11,grey,NSFontWeightSemibold);
    int amber=0xffb54d,cool=0x69c5ff;
    text([NSString stringWithFormat:@"%+.1f kt",british::knots(g.here)],176,179,15,
         g.here>.12?amber:g.here<-.12?cool:white,NSFontWeightSemibold,true,1.);
    text(@"↑ Rise",13,10,12,amber,NSFontWeightMedium);
    text(@"120 m AGL",94,10,11.5,grey,NSFontWeightMedium,false,.5);
    text(@"↓ Sink",175,10,12,cool,NSFontWeightMedium,false,1.);
    constexpr int n=RidgeGuide::n;
    auto data=[NSMutableData dataWithLength:size_t(n)*n*4];
    auto p=static_cast<uint8_t*>(data.mutableBytes);
    for(int j=n-1;j>=0;--j)for(int i=0;i<n;++i){
        int q=g.image.rates[j*n+i],ink=q>=0?amber:0x349afa;
        double a=std::clamp((std::abs(q)-4.)/79.,0.,1.);
        for(int k=2;k>=0;--k)*p++=uint8_t((1.-a)*double(22+(2-k)*14)+a*((ink>>(k*8))&255));
        *p++=255;
    }
    auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto provider=CGDataProviderCreateWithCFData((__bridge CFDataRef)data);
    auto image=CGImageCreate(n,n,8,32,n*4,cs,kCGImageAlphaPremultipliedLast,provider,nullptr,true,kCGRenderingIntentDefault);
    CGContextTranslateCTM(ctx,94,102);
    auto disk=NSMakeRect(-69,-69,138,138);
    double scale=.031;
    CGContextSaveGState(ctx);
    CGContextAddEllipseInRect(ctx,disk);CGContextClip(ctx);
    CGContextRotateCTM(ctx,f.hdg);
    double dx=g.image.x-f.x-.5*RidgeGuide::pitch,dy=g.image.y-f.y-.5*RidgeGuide::pitch;
    CGContextDrawImage(ctx,NSMakeRect(dx*scale,dy*scale,n*RidgeGuide::pitch*scale,n*RidgeGuide::pitch*scale),image);
    CGContextRestoreGState(ctx);
    CGImageRelease(image);CGDataProviderRelease(provider);CGColorSpaceRelease(cs);
    [col(white,.37) setStroke];CGContextSetLineWidth(ctx,.8);
    for(int r:{31,62,69})CGContextStrokeEllipseInRect(ctx,NSMakeRect(-r,-r,2*r,2*r));
    text(@"N",-59.*sin(f.hdg),59.*cos(f.hdg)-6.,10,white,NSFontWeightBold,false,.5);
    [col(white,1) setStroke];CGContextSetLineWidth(ctx,2.);
    CGContextSetLineCap(ctx,kCGLineCapRound);
    CGContextMoveToPoint(ctx,-10,2);CGContextAddLineToPoint(ctx,10,2);
    CGContextMoveToPoint(ctx,0,7);CGContextAddLineToPoint(ctx,0,-7);
    CGContextMoveToPoint(ctx,-3,-6);CGContextAddLineToPoint(ctx,3,-6);
    CGContextStrokePath(ctx);CGContextRestoreGState(ctx);
}
