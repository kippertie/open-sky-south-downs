// AppKit overlay for the independent observer. All sampling is in
// WeatherLab.hpp. Retain the same hit regions for native and offscreen use.
void weatherPanel(const weatherlab::Observer& o,NSSize size,std::vector<Target>& hits,NSRect& seek){
    using namespace weatherlab;
    if(o.clean)return;
    if(size.width<=0||size.height<=0)return;
    auto ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    double k=panelScale(size.width,size.height);
    double W=size.width/k,H=size.height/k;
    CGContextScaleCTM(ctx,k,k);
    constexpr int base=0x091a23,light=0xe9f2f5,teal=0x6ce8d5,amber=0xffc467,muted=0x9fb6c1,slate=0x1b3441,orange=0xff8145,ice=0x52c9ff;
    const auto layout=o.layout(W,H);
    const bool probe=!o.pending&&(o.profile||o.slice||o.sectionOn);
    const bool marine=!o.pending&&fronts::at(o.air,o.seconds()).pattern==fronts::SeaBreeze;
    const auto tools=layout.instruments(probe?(marine?394:278):106);
    double ox=0,oy=0,scale=1;
    auto localRect=[&](double x,double y,double w,double h){
        return NSMakeRect(k*(ox+scale*x),k*(oy+scale*y),k*scale*w,k*scale*h);
    };
    auto hit=[&](int action,double x,double y,double w,double h){
        hits.push_back({localRect(x,y,w,h),action});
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
    if(o.slice&&!o.pending){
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
    if(o.heat&&!o.pending){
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
        if(NSMinX(r)<0||NSMaxX(r)>W||NSMinY(r)<42||NSMaxY(r)>H-78)return true;
        for(int i=0;i<paneCount;i++)
            if(layout.visible[i]&&layout.rect[i].covers(r.origin.x,r.origin.y,111,26))return true;
        if((marine||probe)&&tools.covers(r.origin.x,r.origin.y,111,26))return true;
        for(auto box:labels)if(NSIntersectsRect(r,NSInsetRect(box,-6,-6)))return true;
        return false;
    };
    if(o.plumes&&!o.pending){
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
    button(showSetup,27,H-56,83,30,o.setupVisible?@"‹  Setup":@"Setup  ›",o.setupVisible);
    int d,m=monthOf(o.air.ordinal,d),sec=int(o.utc);
    text([NSString stringWithFormat:@"%02d %@   %02d:%02d UTC",d,[sdMonths()[m] substringToIndex:3],sec/3600,sec/60%60],126,H-51,14,light,NSFontWeightSemibold,true);
    bool sky=!o.profile&&!o.plumes&&!o.sectionOn&&!o.slice&&!o.heat;
    double nav=(W-1180.)*.5+294.;
    button(showSky,nav,H-56,54,30,@"Sky",sky);
    button(showLift,nav+59,H-56,54,30,@"Lift",o.plumes&&!o.sectionOn);
    button(showSlice,nav+118,H-56,74,30,@"Section",o.sectionOn);
    button(showLayers,nav+197,H-56,77,30,@"Layers ▾");
    button(toggleTop,nav+279,H-56,76,30,o.plan?@"Oblique":@"Plan  ⇥",o.plan);
    button(toggleHaze,nav+365,H-56,79,30,o.clearHaze?@"Haze off":@"Haze on",o.clearHaze);
    button(panelsMenu,nav+449,H-56,83,30,@"Panels ▾");
    button(toggleHelp,W-337,H-56,63,30,@"Help  H",o.help);
    button(launchProbe,W-268,H-56,130,30,@"Try at probe",!o.pending,amber);
    button(backToPlane,W-132,H-56,104,30,@"Exit   Esc");
    bool isolated=o.air.day==Single;
    auto label=[&](NSString* title,double u,double v){text(title,u,v,10.7,muted,NSFontWeightBold);};
    auto arrows=[&](int cmd,double x,double y,double w,NSString* label,bool enabled=true){
        box(x,y,w,26,slate,enabled?1:.4,5);
        text(@"−",x+14,y+3.1,15,enabled?teal:muted,NSFontWeightSemibold,false,.5);
        text(@"+",x+w-14,y+3.1,15,enabled?teal:muted,NSFontWeightSemibold,false,.5);
        text(label,x+w/2,y+5,12.4,enabled?light:muted,NSFontWeightSemibold,true,.5);
        if(enabled){hit(-cmd,x,y,w/2,26);hit(cmd,x+w/2,y,w/2,26);}
    };
    for(int id:o.panels.order){
        if(!layout.visible[id])continue;
        const auto& frame=layout.rect[id];
        panel(frame.x,frame.y,frame.w,frame.h);
        // Native and drawn content share a transform, including the seek
        // rectangle. Hits use the same painter order as the panels.
        scale=id==SetupPane?frame.w/WeatherLayout::setupW:
              id==ProfilePane?frame.w/WeatherLayout::profileW:1.;
        ox=frame.x;oy=frame.y-(id==DayPane?16.:0.);
        CGContextSaveGState(ctx);
        CGContextTranslateCTM(ctx,ox,oy);CGContextScaleCTM(ctx,scale,scale);
        double w=frame.w/scale,head=frame.h/scale+(id==DayPane?16.:0.);
        double titleY=head-(id==DayPane?(o.compact?30:26):18);
        hit(panelMove+id,0,titleY-16,w,32);
        for(int i=0;i<2;i++)for(int j=-1;j<=1;j++)dot(15+5*i,titleY+5*j,1.35,muted);
        if(id==SetupPane){
            text(@"Flight setup",32,titleY-8,13.5,light,NSFontWeightSemibold);
            text(@"Drag to move",w-46,titleY-7,11.5,muted,NSFontWeightRegular,false,1.);
        }else if(id==ProfilePane){
            const double rx=5,ry=36,top=336;
            label(o.following?@"FOLLOWING CORE":@"AIR AT PROBE",rx+26,head-25);
            dot(rx+155,titleY,3.5,o.following?teal:muted);
            bool above=o.alt>o.ground;
            text(above?[NSString stringWithFormat:@"%+.1f",british::knots(o.probe.z)]:@"—",rx+13,top-67,31,valueColour(o.probe.z),NSFontWeightSemibold,true);
            text(above?@"kt  vertical":@"Below ground",rx+191,top-56,12,muted,NSFontWeightMedium,false,1.);
            text([NSString stringWithFormat:@"Thermal   %+.1f kt",british::knots(o.thermal)],rx+15,top-87,12.4,light,NSFontWeightMedium,true);
            text([NSString stringWithFormat:@"Sun %.0f%%    %.1f hPa",o.transmission*100, british::hPa(soaring::convection::Profile::pressure(o.alt))],rx+15,top-106,12,muted,NSFontWeightMedium,true);
            double X=rx+88,Y=ry+79;
            line(X,Y,X,Y+106,0x4a6874);
            for(int z:{0,3000,6000}){
                auto y=Y+british::metres(z)*.046;
                text([NSString stringWithFormat:@"%d",z],rx+43,y-6,10,muted,NSFontWeightMedium,true,1.);
                line(rx+49,y,rx+192,y,muted,.6,.26);
            }
            auto px=[&](double w){return X+std::clamp(w,-2.,5.5)*18.;};
            for(int j=1;j<int(o.profileAir.size());j++){
                auto& a=o.profileAir[j-1];auto& b=o.profileAir[j];
                if(a.z<o.ground)continue;
                line(px(a.w),Y+a.z*.046,px(b.w),Y+b.z*.046,valueColour(b.w),2.);
            }
            line(rx+48,Y+o.alt*.046,rx+192,Y+o.alt*.046,teal,1.15,.88);
            dot(px(o.probe.z),Y+o.alt*.046,3.2,teal);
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
        }else if(id==SectionPane){
            const auto& cut=o.cut;
            double wide=frame.w,left=0.,low=0.,high=frame.h;
            double a=left+46,b=low+25,n=wide-60,h=high-57;
            label(cut.marine?@"SEA BREEZE    /    ft MSL":@"AIR  kt    /    ft MSL",left+31,low+high-24);
            if(cut.marine&&wide>=574)
                text(@"Arrows show airflow",left+182,low+high-23,11,muted);
            text(@"Cloud water",left+wide-143,low+high-23,11,muted,NSFontWeightMedium,false,1.);
            dot(left+wide-219,low+high-16,3.5,light);
            text(@"Shift X    CSV",left+wide-46,low+high-23,11,teal,NSFontWeightMedium,false,1.);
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
            if(cut.marine){
                // Project horizontal and vertical air motion into the section.
                // Shorten fast vectors so neighbours remain individually legible.
                CGContextSaveGState(ctx);
                CGContextClipToRect(ctx,CGRectMake(a,b,n,h));
                for(int j=3;j<nz;j+=5)for(int i=2;i<nx;i+=4){
                    const auto& c=cut.at(i,j);
                    double speed=std::hypot(c.along,c.total);
                    if(speed<.2)continue;
                    double u=c.along/speed,v=c.total/speed;
                    double length=std::min(15.,4.+2.*speed);
                    double X=a+n*(i+.5)/nx+.5*length*u,Y=b+h*(j+.5)/nz+.5*length*v;
                    for(bool outline:{true,false}){
                        CGContextBeginPath(ctx);
                        CGContextMoveToPoint(ctx,X-length*u,Y-length*v);
                        CGContextAddLineToPoint(ctx,X,Y);
                        CGContextMoveToPoint(ctx,X-3.4*u+2.1*v,Y-3.4*v-2.1*u);
                        CGContextAddLineToPoint(ctx,X,Y);
                        CGContextAddLineToPoint(ctx,X-3.4*u-2.1*v,Y-3.4*v+2.1*u);
                        [col(outline?base:light,outline?.68:.97)setStroke];
                        CGContextSetLineWidth(ctx,outline?2.9:1.15);CGContextStrokePath(ctx);
                    }
                }
                CGContextRestoreGState(ctx);
            }
            CGContextMoveToPoint(ctx,a,b);
            for(int i=0;i<nx;++i)CGContextAddLineToPoint(ctx,a+i*n/80.,b+cut.ground[i]*h/2200.);
            CGContextAddLineToPoint(ctx,a+n,b);
            CGContextClosePath(ctx);[col(0x659175)setFill];CGContextFillPath(ctx);
            double mid=a+n*.5,mark=b+h*o.alt/2200.;
            line(mid,b,mid,b+h,light,1,.65);line(a,mark,a+n,mark,teal,1,.78);
            dot(mid,mark,4,base);dot(mid,mark,2.5,teal);
            text(cut.marine?@"Sea side   ·   2 km":@"2 km upwind",a,low+7,11,muted);
            text(cut.marine&&o.alt>o.ground?[NSString stringWithFormat:@"Probe   %+.1f kt",british::knots(o.probe.z)]:@"Probe",mid,low+7,11,teal,NSFontWeightSemibold,false,.5);
            text(cut.marine?@"2 km   ·   Inland":@"2 km downwind   →",a+n-4,low+7,11,muted,NSFontWeightMedium,false,1.);
        }else if(id==DayPane){
            #include "DaySection.hpp"
        }
        box(w-35,titleY-11,24,22,slate,1.,5);
        line(w-28,titleY,w-18,titleY,teal,1.8);
        hit(panelFold+id,w-38,titleY-14,30,28);
        CGContextRestoreGState(ctx);
        ox=oy=0.;scale=1.;
        // Resize from any corner. Mark the corner with the most room.
        int grip=id==DayPane?3:id==ProfilePane?1:0;
        for(int i=0;i<4;i++){
            bool left=i&1,top=i&2;
            double x=left?frame.x:frame.right(),y=top?frame.top():frame.y;
            double dx=left?1:-1,dy=top?-1:1;
            bool marked=i==grip;
            double n=marked?17.:10.;
            hit(panelCorner+id*4+i,x-(left?4:n),y-(top?n:4),n+4,n+4);
            if(marked){
                for(double j:{9.,13.})line(x+dx*4,y+dy*j,x+dx*j,y+dy*4,muted,1.25,.90);
            }
        }
    }
    if(probe){
        box(tools.x,tools.y,278,40,base,.96,8);
        hit(block,tools.x,tools.y,278,40);
        text(@"Click to probe at",tools.x+12,tools.y+12,12.4,light,NSFontWeightMedium);
        arrows(probeHeight,tools.x+123,tools.y+7,147,[NSString stringWithFormat:@"%.0f ft MSL",british::feet(o.alt)]);
    }
    if(marine)button(findFront,tools.x+(probe?288:0),tools.y+5,106,30,@"Find front",true);
    if(o.pending){
        double mid=(layout.rect[DayPane].x+W)*.5;
        box(mid-116,H-136,232,38,base,.96,9);
        text(@"Updating the 3D sky…",mid,H-125,14,teal,NSFontWeightSemibold,false,.5);
    }
    // The restore tabs and attribution stay out of the working area.
    double dock=16;
    NSArray* titles=@[@"＋  Setup",@"＋  Soaring day",@"＋  Air at probe",@"＋  Section"];
    for(int i=0;i<paneCount;i++){
        if(!o.folded(i)||(i==ProfilePane&&!o.profile)||(i==SectionPane&&!o.sectionOn))continue;
        double w=i==SetupPane?103.:i==SectionPane?115.:141.;
        button(panelRestore+i,dock,7,w,28,titles[i]);dock+=w+6;
    }
    if((marine||probe)&&tools.y<WeatherLayout::bottom){
        box(W-230,3,214,36,base,.84,6);
        text(@"Map © OpenStreetMap contributors",W-123,21,10.7,light,NSFontWeightMedium,false,.5);
        text(@"openstreetmap.org/copyright",W-123,6,10.7,light,NSFontWeightMedium,false,.5);
    }else{
        box(W-414,10,398,21,base,.84,6);
        text(@"Map © OpenStreetMap contributors   ·   openstreetmap.org/copyright",W-215,14,10.7,light,NSFontWeightMedium,false,.5);
    }
    if(dock==16&&!o.profile&&!o.sectionOn){
        box(dock,10,323,22,base,.88,6);
        text(@"Drag to orbit    ·    Right drag to pan    ·    Scroll to zoom",dock+161,14,11.5,light,NSFontWeightMedium,false,.5);
    }
    if(o.help&&o.metrics){
        double x=W*.5-256,y=H*.5-197;
        box(0,0,W,H,0x001319,.55);hit(closeHelp,0,0,W,H);
        panel(x,y,512,394);
        text(@"Reading the day",x+22,y+343,22,light,NSFontWeightSemibold);
        button(closeHelp,x+408,y+346,82,30,@"Done",true);
        NSArray* notes=@[
          @[@"Area",@"Main thermals within 8 km of the selected point."],
          @[@"Time",@"Each column averages a 30-minute UTC window."],
          @[@"Cloud",@"Pale shading shows cover. Blue at ground level shows rain."],
          @[@"Cloud base",@"Median base of low clouds, in feet above sea level."],
          @[@"Lid",@"Top of the mixed layer. Lift can end below this line."],
          @[@"Core lift",@"Mean peak rising air per core, before glider sink."],
          @[@"Active",@"Cores giving at least 1 kt, per 100 km²."],
          @[@"New",@"New plumes rising 150 m or more, per 100 km² per hour."],
          @[@"Brokenness",@"Less overlap and coherence give a higher estimate."],
          @[@"Buoyancy / shear",@"Convective speed divided by wind change through the"],
          @[@"",@"mixed layer. High values favour buoyancy, up to 10."]];
        for(int i=0;i<(int)notes.count;i++){
            text(notes[i][0],x+22,y+304-i*26,12.8,teal,NSFontWeightSemibold);
            text(notes[i][1],x+147,y+304-i*26,12.6,light);
        }
    }else if(o.help){
        double x=.5*W-229,y=.5*H-230;
        box(0,0,W,H,0x001319,.48);hit(closeHelp,0,0,W,H);
        panel(x,y,458,460);
        text(@"Weather & flight setup",x+23,y+404,23,light,NSFontWeightSemibold);
        button(closeHelp,x+360,y+407,76,30,@"Done",true);
        NSArray* rows=@[
            @[@"Drag  /  Right drag",@"Orbit the probe  /  Pan across terrain"],
            @[@"Click  /  Scroll",@"Sample at the selected height  /  Dolly"],
            @[@"W A S D  /  Q E",@"Move  /  Change height. Shift speeds up."],
            @[@"Tab  /  0",@"Plan view  /  Reset camera"],
            @[@"F  /  N",@"Follow or release  /  Next core at this height"],
            @[@"Space  /  [  ]",@"Pause clock  /  Adjust speed"],
            @[@"←  →  /  Shift",@"Step time  /  Larger step"],
            @[@"C  /  P  /  G",@"Clouds  /  Main, all or off  /  Heat stores"],
            @[@"L  /  V  /  U",@"Slice  /  Profile  /  Hide instruments"],
            @[@"X  /  Shift X",@"Air section  /  Export section CSV"],
            @[@"Panels",@"Drag a heading or resize from a corner"],
            @[@"−  /  Haze",@"Minimise a panel  /  Clear preview haze"],
            @[@"Try at probe  /  Esc",@"Begin a temporary flight  /  Leave weather view"]];
        for(unsigned j=0;j<rows.count;++j){
            double v=y+365-25*j;
            text(rows[j][0],x+24,v,13,teal,NSFontWeightMedium);
            text(rows[j][1],x+165,v,12.8,light);
        }
        text(@"Drag the chart to seek. Click its row labels for definitions.",x+23,y+21,12.6,muted);
    }
    CGContextRestoreGState(ctx);
}
