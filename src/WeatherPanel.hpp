// AppKit overlay for the independent observer. All sampling is in
// WeatherLab.hpp. Retain the same hit regions for native and offscreen use.
void weatherPanel(const weatherlab::Observer& o,NSSize size,std::vector<Target>& hits,NSRect& seek){
    using namespace weatherlab;
    if(o.clean)return;
    auto ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    double k=std::min({size.width/1050.,size.height/650.,1.27});
    double W=size.width/k,H=size.height/k;
    CGContextScaleCTM(ctx,k,k);
    constexpr int base=0x091a23,light=0xe9f2f5,teal=0x6ce8d5,amber=0xffc467,muted=0x9fb6c1,slate=0x1b3441,orange=0xff8145,ice=0x52c9ff;
    auto hit=[&](int action,double x,double y,double w,double h){
        hits.push_back({NSMakeRect(k*x,k*y,k*w,k*h),action});
    };
    auto line=[&](double x,double y,double X,double Y,int ink,double weight=1.,double a=1.){
        [col(ink,a)setStroke];CGContextSetLineWidth(ctx,weight);
        CGContextMoveToPoint(ctx,x,y);CGContextAddLineToPoint(ctx,X,Y);CGContextStrokePath(ctx);
    };
    auto dot=[&](double x,double y,double r,int ink,double a=1.){
        [col(ink,a)setFill];CGContextFillEllipseInRect(ctx,CGRectMake(x-r,y-r,2*r,2*r));
    };
    auto point=[&](double x,double y,double z){
        auto p=o.project(x,y,z);return p.visible?CGPointMake(p.u*W,p.v*H):CGPointMake(-1.e6,-1.e6);
    };
    auto valid=[&](CGPoint p){return p.x> -W&&p.x<W*2.&&p.y> -H&&p.y<H*2.;};
    auto ring=[&](double x,double y,double z,double r,int ink,double w,double alpha){
        CGPoint a=point(x+r,y,z);
        if(!valid(a))return;
        CGContextBeginPath(ctx);CGContextMoveToPoint(ctx,a.x,a.y);
        for(int i=1;i<=40;++i){
            auto b=point(x+r*cos(i*M_PI/20.),y+r*sin(i*M_PI/20.),z);
            if(!valid(b)){CGContextBeginPath(ctx);return;}
            CGContextAddLineToPoint(ctx,b.x,b.y);
        }
        [col(ink,alpha)setStroke];CGContextSetLineWidth(ctx,w);CGContextStrokePath(ctx);
    };
    auto button=[&](int action,double x,double y,double w,double h,NSString* label,bool on=false,int active=teal){
        box(x,y,w,h,on?active:slate,on?.98:.96,6);
        text(label,x+w*.5,y+h*.5-7.4,12.2,on?base:light,NSFontWeightSemibold,false,.5);
        hit(action,x,y,w,h);
    };
    auto panel=[&](double x,double y,double w,double h){
        box(x,y-2,w,h,0x001419,.20,12);box(x,y,w,h,base,.946,12);hit(block,x,y,w,h);
    };
    auto valueColour=[](double w){return w<-.12?0x57d0ff:w<.15?0xdce8ee:w<1.5?0xffdc74:w<3.?0xff994e:0xff674b;};
    CGContextSetLineCap(ctx,kCGLineCapRound);
    // Mark vertical velocity in a horizontal plane. The neutral band is
    // transparent. Keep the same spatial scale in plan and oblique views.
    if(o.slice){
        const auto& g=o.field;
        constexpr int N=Grid::size;
        // Inverse-project each scanline once. Filter the physical samples
        // in metres on the slice. No data beyond its edge is extrapolated.
        int nx=std::clamp(int(W*.58),480,1040),ny=std::max(2,int(nx*H/W));
        NSMutableData* pixels=[NSMutableData dataWithLength:size_t(nx)*ny*4];
        auto dst=static_cast<uint32_t*>(pixels.mutableBytes);
        auto& cam=o.camera;
        for(int j=0;j<ny;j++){
            double dv=(1.-(2.*j+1)/ny)*cam.tanH/o.aspect;
            double dz=cam.front.z+cam.up.z*dv;
            if(std::abs(dz)<1.e-7)continue;
            double depth=(o.alt-cam.eye.z)/dz;
            if(depth<=0||depth>18000.)continue;
            double du=(1./nx-1.)*cam.tanH;
            double x=(cam.eye.x-g.west+depth*(cam.front.x+dv*cam.up.x+du*cam.right.x))/g.step;
            double y=(cam.eye.y-g.south+depth*(cam.front.y+dv*cam.up.y+du*cam.right.y))/g.step;
            double dx=depth*cam.right.x*cam.tanH*2./(nx*g.step);
            double dy=depth*cam.right.y*cam.tanH*2./(nx*g.step);
            for(int i=0;i<nx;i++,x+=dx,y+=dy){
                if(x<0||x>=N-1||y<0||y>=N-1)continue;
                int ix=int(x),iy=int(y);
                double u=x-ix,v=y-iy;
                double w=(g.at(ix,iy)*(1-u)+g.at(ix+1,iy)*u)*(1-v)
                        +(g.at(ix,iy+1)*(1-u)+g.at(ix+1,iy+1)*u)*v;
                double a=std::clamp((fabs(w)-.036)*(w>0?.71:1.46),0.,.76);
                if(a<.015)continue;
                a*=std::min({1.,x,y,N-1.-x,N-1.-y});
                double ramp=std::min(1.,fabs(w)/2.5);
                double r=w<0?4.:255.,green=w<0?162.:207.-161.*ramp,b=w<0?255.:26.+11.*ramp;
                dst[j*nx+i]=(uint32_t(255*a)<<24)|(uint32_t(b*a)<<16)|(uint32_t(green*a)<<8)|uint32_t(r*a);
            }
        }
        auto provider=CGDataProviderCreateWithCFData((__bridge CFDataRef)pixels);
        auto space=CGColorSpaceCreateDeviceRGB();
        auto map=CGImageCreate(nx,ny,8,32,4*nx,space,kCGBitmapByteOrder32Big|kCGImageAlphaPremultipliedLast,provider,nullptr,true,kCGRenderingIntentDefault);
        CGContextDrawImage(ctx,CGRectMake(0,0,W,H),map);
        CGImageRelease(map);CGColorSpaceRelease(space);CGDataProviderRelease(provider);
        for(double r:{500.,1000.,2000.})if(r<o.distance*.94)ring(o.x,o.y,o.alt,r,light,.95,.48);
    }
    if(o.heat){
        double radius=std::clamp(12800./o.distance,1.2,3.5);
        for(auto& s:o.collectors){
            auto& a=s.position;
            auto p=point(a.x,a.y,a.z);
            if(p.x<0||p.y<95||p.x>W||p.y>H-10)continue;
            double fill=std::clamp(s.fraction,0.,1.);
            int ink=s.light<.8?ice:fill>.82?orange:fill>.36?amber:muted;
            dot(p.x,p.y,radius,ink,.52+.43*fill);
        }
        for(auto& s:o.sources){
            const auto& a=s.position;
            auto p=point(a.x,a.y,a.z);
            if(p.x<0||p.y<95||p.x>W||p.y>H-10)continue;
            double fill=std::clamp(s.fraction,0.,1.);
            int ink=fill>.8?orange:amber;
            ring(a.x,a.y,a.z,165.,ink,1.5,.73);
            dot(p.x,p.y,13,base,.87);
            CGContextSetLineWidth(ctx,2.8);[col(ink)setStroke];
            CGContextBeginPath(ctx);CGContextAddArc(ctx,p.x,p.y,11,M_PI*.5,M_PI*.5-2*M_PI*fill,1);CGContextStrokePath(ctx);
            text([NSString stringWithFormat:@"%.0f",100*fill],p.x,p.y-5.9,9.6,light,NSFontWeightSemibold,true,.5);
            if(s.light<.8)dot(p.x+10,p.y+10,3,ice);
        }
    }
    const Column* tracked=nullptr;
    std::vector<NSRect> labels;
    auto occluded=[&](NSRect r){
        if(NSMinX(r)<0||NSMaxX(r)>W||NSMinY(r)<130||NSMaxY(r)>H-78)return true;
        if(NSMinX(r)<248&&NSMaxY(r)>H-514)return true;
        if(o.profile&&NSMaxX(r)>W-232&&NSMaxY(r)>H-411)return true;
        for(auto box:labels)if(NSIntersectsRect(r,NSInsetRect(box,-6,-6)))return true;
        return false;
    };
    if(o.plumes){
        // Each path is made of actual active slices of one pulse. A gap
        // below a dying column therefore remains visible. X-ray overlay.
        for(auto j=o.columns.rbegin();j!=o.columns.rend();++j){
            auto& c=*j;
            bool chosen=o.following&&o.target==c.id;
            if(c.range>7800&&!chosen)continue;
            for(size_t i=1;i<c.path.size();++i){
                auto a=c.path[i-1],b=c.path[i];
                if(b.z-a.z>100)continue;
                auto u=point(a.x,a.y,a.z),v=point(b.x,b.y,b.z);
                if(!valid(u)||!valid(v))continue;
                int ink=valueColour(.5*(a.w+b.w));
                if(!c.local||chosen)line(u.x,u.y,v.x,v.y,ink,chosen?9:5.5,.27);
                line(u.x,u.y,v.x,v.y,ink,chosen?3.3:c.local?1.2:2.,c.local&&!chosen?.57:.95);
                double phase=fmod(c.age-a.arrival+64.*50.,64.);
                if(phase<b.arrival-a.arrival){
                    double blend=phase/(b.arrival-a.arrival);
                    dot(u.x+(v.x-u.x)*blend,u.y+(v.y-u.y)*blend,chosen?2.7:1.9,0xfff5ce,.96);
                }
            }
            if(c.slice.w>.08){
                auto a=c.slice;
                ring(a.x,a.y,a.z,a.r,valueColour(a.w),chosen?2.4:c.local?1.1:1.6,c.local&&!chosen?.60:.91);
                auto p=point(a.x,a.y,a.z);
                if(valid(p)){
                    if(!c.local||chosen)dot(p.x,p.y,4,base);
                    dot(p.x,p.y,c.local&&!chosen?1.6:2.5,valueColour(a.w));
                }
            }
        }
        for(size_t i=0;i<o.columns.size();++i){
            auto& c=o.columns[i];
            bool chosen=o.following&&o.target==c.id;
            if(!chosen&&(c.range>6300||labels.size()>=5||c.slice.w<.2))continue;
            auto m=c.slice;
            auto p=point(m.x,m.y,m.z);
            if(!valid(p))continue;
            NSRect r=NSMakeRect(p.x+20,p.y+22,111,26);
            if(occluded(r))continue;
            int ink=valueColour(m.w);
            if(c.wet&&m.w<=.12)ink=muted;
            labels.push_back(r);
            double x=r.origin.x,y=r.origin.y;
            line(p.x+4,p.y+4,x+5,y+5,light,1,.86);
            box(x,y,111,26,base,.91,6);
            text([NSString stringWithFormat:@"%+.1f",british::knots(m.w)],x+9,y+5,13,ink,NSFontWeightBold,true);
            text([NSString stringWithUTF8String:c.stage],x+102,y+5.5,11.5,light,NSFontWeightMedium,false,1);
            hit(coreTag+int(i),x,y,111,26);
        }
    }
    for(auto& c:o.columns)if(o.following&&o.target==c.id)tracked=&c;
    double cx=.5*W,cy=.5*H;
    int cross=o.following?teal:light;
    for(int i:{-1,1}){
        for(double w:{3.2,1.55}){
            line(cx+i*6,cy,cx+i*14,cy,w>2?base:cross,w,.93);
            line(cx,cy+i*6,cx,cy+i*14,w>2?base:cross,w,.93);
        }
    }
    // The top strip is common to all inspection modes.
    panel(16,H-67,W-32,51);
    for(int j=0;j<3;++j){
        double u=35+j*6,v=H-49+abs(j-1)*2;
        line(u,v,u+5,v+15-abs(j-1)*4,teal,2.4);
    }
    text(@"Weather",66,H-52,18.5,light,NSFontWeightSemibold);
    line(193,H-53,193,H-30,slate);
    int d,m=monthOf(o.air.ordinal,d);
    NSString* month=@[@"January",@"February",@"March",@"April",@"May",@"June",@"July",@"August",@"September",@"October",@"November",@"December"][m];
    auto arrows=[&](int cmd,double x,double y,double w,NSString* label,bool enabled=true){
        box(x,y,w,26,slate,enabled?1:.4,5);
        text(@"−",x+14,y+3.1,15,enabled?teal:muted,NSFontWeightSemibold,false,.5);
        text(@"+",x+w-14,y+3.1,15,enabled?teal:muted,NSFontWeightSemibold,false,.5);
        text(label,x+w/2,y+5,12.4,enabled?light:muted,NSFontWeightSemibold,true,.5);
        if(enabled){hit(-cmd,x,y,w/2,26);hit(cmd,x+w/2,y,w/2,26);}
    };
    arrows(monthStep,208,H-54,119,month);
    int sec=int(o.utc);
    text([NSString stringWithFormat:@"%02d:%02d:%02d",sec/3600,(sec/60)%60,sec%60],345,H-54,20.5,light,NSFontWeightMedium,true);
    text(@"UTC",442,H-49,11,muted,NSFontWeightBold);
    double sx=494,sy=H-41;
    dot(sx,sy,5,amber);
    for(int i=0;i<8;i++){double a=i*M_PI/4.;line(sx+7*cos(a),sy+7*sin(a),sx+9*cos(a),sy+9*sin(a),amber,1.4);}
    text([NSString stringWithFormat:@"%+.0f°   /   %03d°",o.sun.elevation(),int(round(o.sun.azimuth()))%360],sx+17,H-50,13,light,NSFontWeightMedium,true);
    if(W>1160)text([NSString stringWithFormat:@"Camera  %.0f ft",british::feet(o.camera.eye.z)],631,H-49,12,muted,NSFontWeightMedium,true);
    button(toggleHelp,W-376,H-56,66,30,@"Keys  H",o.help);
    button(toggleTop,W-303,H-56,82,30,o.plan?@"Oblique":@"Plan  ⇥",o.plan);
    button(launchProbe,W-214,H-56,92,30,@"Fly here",true,amber);
    button(backToPlane,W-115,H-56,86,30,@"Exit   Esc");
    const double top=H-78;
    panel(16,top-421,216,421);
    auto label=[&](NSString* title,double u,double v){text(title,u,v,10.7,muted,NSFontWeightBold);};
    label(@"CONDITIONS",30,top-26);
    NSString* dayName=@[o.air.thermal>0?@"Practice lift":o.air.speed>0?@"Ridge wind":@"Still air",@"Broken cumulus",@"Blue thermals",@"Single cell",@"Wind shear"][o.air.day];
    arrows(preset,29,top-62,190,dayName);
    bool isolated=o.air.day==Single;
    auto row=[&](int cmd,int index,NSString* name,NSString* value,bool enabled){
        double y=top-92-29*index;
        text(name,30,y+5,12.4,enabled?light:muted,NSFontWeightMedium);
        arrows(cmd,109,y,110,value,enabled);
    };
    row(dayStep,0,@"Day",[NSString stringWithFormat:@"%02d",d],true);
    row(seed,1,@"Seed",[NSString stringWithFormat:@"%02d",o.air.seed],!isolated);
    row(wind,2,@"Wind",[NSString stringWithFormat:@"%.1f kt",o.air.speed*1.943844],!isolated);
    row(angle,3,@"From",[NSString stringWithFormat:@"%03d°",int(round(o.air.from*180/M_PI))%360],!isolated);
    row(gain,4,@"Heating",[NSString stringWithFormat:@"%.0f%%",o.air.heating*100],!isolated);
    row(humidity,5,@"Δ H₂O g/kg",[NSString stringWithFormat:@"%+.2f",o.air.moisture*1000],!isolated);
    line(30,top-244,218,top-244,slate);
    label(@"SHOW",30,top-263);
    auto layer=[&](int action,double x,double y,double w,NSString* name,bool on){
        box(x,y,w,28,on?0x144644:slate,.97,5);dot(x+12,y+14,3.1,on?teal:0x6c828b);
        text(name,x+21,y+6,12,on?teal:light,NSFontWeightMedium);hit(action,x,y,w,28);
    };
    layer(toggleClouds,29,top-296,91,@"Clouds",o.clouds);
    layer(togglePlumes,126,top-296,93,o.fields&&!isolated?@"All plumes":@"Plumes",o.plumes);
    layer(toggleShade,29,top-330,91,@"Sources",o.heat);
    layer(toggleChart,126,top-330,93,@"Profile",o.profile);
    layer(toggleSlice,29,top-364,190,@[@"Slice off",@"Slice   /   Thermal lift",@"Slice   /   All vertical air"][o.slice],o.slice);
    text(@"Probe MSL",30,top-396,12.2,light,NSFontWeightMedium);
    arrows(probeHeight,109,top-402,110,[NSString stringWithFormat:@"%.0f ft",british::feet(o.alt)]);
    double rx=W-222,ry=top-317;
    if(o.profile){
        panel(rx,ry,206,317);
        label(o.following?@"FOLLOWING CORE":@"AIR AT PROBE",rx+14,top-26);
        dot(rx+184,top-19,4,o.following?teal:muted);
        bool above=o.alt>o.ground;
        text(above?[NSString stringWithFormat:@"%+.1f",british::knots(o.probe.z)]:@"—",rx+13,top-67,31,valueColour(o.probe.z),NSFontWeightSemibold,true);
        text(above?@"kt  vertical":@"Below ground",rx+191,top-56,12,muted,NSFontWeightMedium,false,1.);
        text([NSString stringWithFormat:@"Thermal   %+.1f kt",british::knots(o.thermal)],rx+15,top-87,12.4,light,NSFontWeightMedium,true);
        text([NSString stringWithFormat:@"Sun %.0f%%    %.1f hPa",o.transmission*100, british::hPa(soaring::convection::Profile::pressure(o.alt))],rx+15,top-106,12,muted,NSFontWeightMedium,true);
        double X=rx+88,Y=ry+85;
        line(X,Y,X,Y+111,0x4a6874);
        for(int z:{0,3000,6000}){
            auto y=Y+british::metres(z)*.051;
            text([NSString stringWithFormat:@"%d",z],rx+43,y-6,10,muted,NSFontWeightMedium,true,1.);
            line(rx+49,y,rx+192,y,muted,.6,.26);
        }
        auto px=[&](double w){return X+std::clamp(w,-2.,5.5)*18.;};
        for(int j=1;j<int(o.profileAir.size());j++){
            auto& a=o.profileAir[j-1];auto& b=o.profileAir[j];
            if(a.z<o.ground)continue;
            line(px(a.w),Y+a.z*.051,px(b.w),Y+b.z*.051,valueColour(b.w),2.);
        }
        line(rx+48,Y+o.alt*.051,rx+192,Y+o.alt*.051,teal,1.15,.88);
        dot(px(o.probe.z),Y+o.alt*.051,3.2,teal);
        if(tracked)text([NSString stringWithFormat:@"%s   ·   %d:%02d old",tracked->stage,int(tracked->age/60),int(tracked->age)%60],rx+14,ry+56,12,teal,NSFontWeightMedium,true);
        else text(o.releaseFollow?@"Pulse ended":[NSString stringWithFormat:@"Wind   %.1f kt",std::hypot(o.probe.x,o.probe.y)*1.943844],rx+14,ry+56,12,muted,NSFontWeightMedium,true);
        button(toggleFollow,rx+12,ry+13,99,32,o.following?@"Release   F":@"Follow   F",o.following);
        button(nextCore,rx+117,ry+13,77,32,@"Next   N");
        box(rx,ry-32,206,26,base,.92,7);
        if(tracked&&tracked->wet){
            text([NSString stringWithFormat:@"Cu  %.0f – %.0f ft MSL",british::feet(tracked->base),british::feet(tracked->top)],rx+103,ry-26,11.9,light,NSFontWeightMedium,true,.5);
        }else{
            NSString* cu=o.baseLevel?[NSString stringWithFormat:@"Cu %.0f",british::feet(o.baseLevel)]:@"No Cu";
            text([NSString stringWithFormat:@"%@  ·  Lid %.0f ft MSL",cu,british::feet(o.mixedCap)],rx+103,ry-26,11.9,light,NSFontWeightMedium,true,.5);
        }
    }
    double actionY=o.profile?ry-71.:top-33;
    button(toggleSection,rx,actionY,206,31,@"Wind section    X",o.sectionOn);
    if(o.sectionOn){
        const auto& cut=o.cut;
        double wide=std::min(620.,W-494.),left=(W-wide)*.5;
        double low=143,high=std::min(220.,H*.5-low-22);
        panel(left,low,wide,high);
        double a=left+46,b=low+25,n=wide-60,h=high-57;
        label(@"AIR  kt    /    ft MSL",left+15,low+high-23);
        text(@"Cloud water",left+wide-122,low+high-23,11,muted,NSFontWeightMedium,false,1.);
        dot(left+wide-201,low+high-16,3.5,light);
        text(@"Shift X    CSV",left+wide-14,low+high-23,11,teal,NSFontWeightMedium,false,1.);
        constexpr int nx=Section::nx,nz=Section::nz;
        std::array<uint32_t,nx*nz> pixels{};
        for(int i=0;i<nx;i++)for(int j=0;j<nz;j++){
            const auto& sample=cut.at(i,j);
            double w=sample.total;
            double water=std::min(1.,std::sqrt(sample.water)*1.3);
            double t=std::min(1.,fabs(w)*(w<0?1.4:.75));
            int ink=w<0?0x21a2e6:valueColour(w);
            auto channel=[&](int shift,int off){
                double fog=off+(222-off)*water;
                return int(fog+t*(((ink>>shift)&255)-fog)*(1.-.25*water));
            };
            pixels[(nz-1-j)*nx+i]=0xff000000u|(channel(0,52)<<16)|(channel(8,36)<<8)|channel(16,19);
        }
        auto data=[NSData dataWithBytes:pixels.data() length:sizeof pixels];
        auto provider=CGDataProviderCreateWithCFData((__bridge CFDataRef)data);
        auto rgb=CGColorSpaceCreateDeviceRGB();
        auto img=CGImageCreate(nx,nz,8,32,4*nx,rgb,kCGBitmapByteOrder32Big|kCGImageAlphaPremultipliedLast,provider,nullptr,true,kCGRenderingIntentDefault);
        CGContextDrawImage(ctx,CGRectMake(a,b,n,h),img);
        CGImageRelease(img);CGColorSpaceRelease(rgb);CGDataProviderRelease(provider);
        for(int z:{0,3000,6000}){
            double y0=b+british::metres(z)*h/2200.;
            text([NSString stringWithFormat:@"%d",z],a-6,y0-5,10,muted,NSFontWeightMedium,true,1.);
            line(a,y0,a+n,y0,muted,.65,.32);
        }
        CGContextMoveToPoint(ctx,a,b);
        for(int i=0;i<nx;++i)CGContextAddLineToPoint(ctx,a+i*n/80.,b+cut.ground[i]*h/2200.);
        CGContextAddLineToPoint(ctx,a+n,b);
        CGContextClosePath(ctx);[col(0x659175)setFill];CGContextFillPath(ctx);
        double mid=a+n*.5,mark=b+h*o.alt/2200.;
        line(mid,b,mid,b+h,light,1,.65);line(a,mark,a+n,mark,teal,1,.78);
        dot(mid,mark,4,base);dot(mid,mark,2.5,teal);
        text(@"2 km upwind",a,low+7,11,muted);
        text(@"Probe",mid,low+7,11,teal,NSFontWeightSemibold,false,.5);
        text(@"2 km downwind   →",a+n,low+7,11,muted,NSFontWeightMedium,false,1.);
    }
    // Playback and sun path. Every point on the ribbon is independently
    // seekable. The short single-cell timeline is clearly distinguished.
    panel(16,16,W-32,78);
    button(play,30,36,78,37,o.paused?@"Play":@"Pause",true,o.paused?amber:teal);
    arrows(speedStep,118,41,100,[NSString stringWithFormat:@"%d×",o.rates[o.speed]]);
    double x0=241,x1=W-45,len=x1-x0;
    auto timeX=[&](double t){return x0+len*(isolated?(t-42900.)/1110.:t/86400.);};
    auto solarY=[&](double t){return 53.+22.*std::max(-.25f,sunlight(o.air.ordinal,t-43200.).z);};
    box(x0,50,len,3,0x345364,1,1);
    int start=isolated?42900:0,end=isolated?44010:86400;
    for(int i=0;i<96;i++){
        double a=start+(end-start)*(i/96.),b=start+(end-start)*((i+1)/96.);
        double u=solarY(a),v=solarY(b);
        line(timeX(a),u,timeX(b),v,v>53?amber:muted,1.75,v>53?.95:.54);
    }
    for(int i=0;i<=(isolated?6:8);i++){
        int t=isolated?start+180*i:10800*i;
        double p=timeX(t);
        line(p,43,p,48,muted,1);
        text([NSString stringWithFormat:@"%02d:%02d",t/3600,(t/60)%60],p,26,10.5,muted,NSFontWeightMedium,true,.5);
    }
    double pos=timeX(o.utc);
    line(pos,42,pos,79,teal,1.6);dot(pos,solarY(o.utc),5,teal);dot(pos,solarY(o.utc),2,base);
    hit(jump,x0-9,23,len+18,63);
    seek=NSMakeRect(x0*k,23*k,len*k,63*k);
    NSString* legend=o.slice?@"Sink      0      Lift    ·    0.5 km rings":o.heat?(o.fields?@"Field charge   ·   Blue dots in shade":@"Heat pools %   ·   Blue dots in shade"):o.plumes?@"Core lift  kt   ·   Click a tag to follow":@"Drag to orbit   ·   Right drag to move";
    box(16,103,257,28,base,.90,7);
    if(o.slice){
        dot(30,117,4,ice);dot(109,117,4,orange);
        text(@"Sink",40,110,11.5,light);text(@"Lift",119,110,11.5,light);text(@"0.5 / 1 / 2 km",160,110,11.5,muted);
    }else text(legend,144,110,11.55,light,NSFontWeightMedium,false,.5);
    box(W-455,104,439,24,base,.80,7);
    text(@"Map © OpenStreetMap contributors   ·   openstreetmap.org/copyright",W-235,110,10.7,light,NSFontWeightMedium,false,.5);
    if(o.help){
        double x=.5*W-229,y=.5*H-202;
        box(0,0,W,H,0x001319,.48);hit(closeHelp,0,0,W,H);
        panel(x,y,458,404);
        text(@"Weather Lab",x+23,y+350,23,light,NSFontWeightSemibold);
        button(closeHelp,x+360,y+353,76,30,@"Done",true);
        NSArray* rows=@[
            @[@"Drag  /  Right drag",@"Orbit the probe  /  Pan across terrain"],
            @[@"Click  /  Scroll",@"Place probe on slice  /  Dolly"],
            @[@"W A S D  /  Q E",@"Move  /  Change height. Shift speeds up."],
            @[@"Tab  /  0",@"Plan view  /  Reset camera"],
            @[@"F  /  N",@"Follow or release a core  /  Next core"],
            @[@"Space  /  [  ]",@"Pause clock  /  Adjust speed"],
            @[@"←  →  /  Shift",@"Step time  /  Larger step"],
            @[@"C  /  P  /  G",@"Clouds  /  Main, all or off  /  Heat stores"],
            @[@"L  /  V  /  U",@"Slice  /  Profile  /  Hide instruments"],
            @[@"X  /  Shift X",@"Wind section  /  Export section CSV"],
            @[@"Fly here  /  Esc",@"Begin a temporary flight  /  Leave weather view"]];
        for(unsigned j=0;j<rows.count;++j){
            double v=y+311-25*j;
            text(rows[j][0],x+24,v,13,teal,NSFontWeightMedium);
            text(rows[j][1],x+165,v,12.8,light);
        }
        text(@"Open weather through Flight choices. The clock uses UTC.",x+23,y+21,12.6,muted);
    }
    CGContextRestoreGState(ctx);
}
