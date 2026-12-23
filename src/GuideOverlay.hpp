#pragma once
// Included inside the AppKit overlay's private drawing namespace.
void drawGuide(const liftguide::Guide& g,const Session& s,const Scene& scene,NSSize a){
    if(a.width<2||a.height<2||!g.enabled||scene.rig.navFocus||scene.rig.navMix>.25||scene.rig.cutaway)return;
    auto ctx=NSGraphicsContext.currentContext.CGContext;
    const double k=std::clamp(scaler(a),.78,1.18);
    const double top=a.height-16.-((s.stats||s.losses||scene.diagnostics)?284.:0.);
    NSRect card=NSMakeRect(16.,top-112.*k,276.*k,112.*k);
    NSRect inset=s.showTrace()?traceBox(a,s,scene):NSZeroRect;
    auto line=[&](double x1,double y1,double x2,double y2,int ink,double width,double alpha=1.){
        [col(ink,alpha) setStroke];CGContextSetLineWidth(ctx,width);
        CGContextMoveToPoint(ctx,x1,y1);CGContextAddLineToPoint(ctx,x2,y2);CGContextStrokePath(ctx);
    };
    auto circle=[&](double x,double y,double radius,int ink,double width,double opacity){
        [col(ink,opacity) setStroke];CGContextSetLineWidth(ctx,width);
        CGContextStrokeEllipseInRect(ctx,CGRectMake(x-radius,y-radius,radius*2,radius*2));
    };
    auto tint=[](const liftguide::Cue& c){return c.p.remaining<=0.?0xb8c1cd:c.climb<.18?0x9abab9:sea;};
    auto length=[](double m){return m<995.?[NSString stringWithFormat:@"%.0f m",m]:
        [NSString stringWithFormat:@"%.2f km",m*.001];};
    CGContextSaveGState(ctx);
    CGContextSetLineCap(ctx,kCGLineCapRound);
    // Reconstruct the projected volume in a small, transparent image. Each
    // pair of live samples defines a tapered capsule. A maximum instead of
    // a sum avoids bright seams at joints and overdraw at banked angles.
    // Store only this overlay at reduced resolution. All text stays native.
    const int W=int(std::clamp(a.width*.42,300.,596.)),H=int(std::ceil(W*a.height/a.width));
    const bool pilot=scene.cockpit&&scene.rig.mode==ViewMode::Pilot;
    struct Particle {float x,y,r,strength;};
    auto smooth=[](float t){t=std::clamp(t,0.f,1.f);return t*t*(3.f-2.f*t);};
    auto buffer=[NSMutableData dataWithLength:size_t(W)*H*4];
    auto pixels=(unsigned char*)buffer.mutableBytes;
    std::vector<uint32_t> shown;
    // Fade other columns into the background when entering a climb.
    float priority=g.cues.empty()?0.f:smooth(float((890.-g.cues[g.target].distance)/570.));
    for(auto& tube:g.tubes){
        const bool selected=!g.cues.empty()&&tube.id==g.cues[g.target].p.id;
        if(shown.size()>=8&&!selected)break;
        if(!selected&&tube.slices[9].lift<.48)continue;
        Particle last{};bool touched=false;
        for(size_t i=0;i<tube.slices.size();i++){
            const auto& m=tube.slices[i];
            auto& cam=scene.cam;
            double dx=m.x-cam.eye.x,dy=m.y-cam.eye.y,dz=m.z-cam.eye.z;
            double d=std::hypot(dx,dy),depth=dx*cam.front.x+dy*cam.front.y+dz*cam.front.z;
            if(m.radius<2.||m.lift<.05||depth<.52*m.radius){last={};continue;}
            auto p=liftguide::project({m},cam,W,H);
            float fade=smooth(float((d/m.radius-.4)/1.6));
            float strength=std::clamp(float(m.lift*.48+.28),.26f,1.f);
            strength*=fade*(selected?87.f:57.f-33.f*priority)*std::clamp(float((5550.-d)/2300.),.36f,1.f);
            strength*=smooth(float(std::min(i+.6,tube.slices.size()-i-.4)/2.));
            Particle b{float(p.x),float(H-p.y),float(std::min(p.span*.99,W*.36)),strength};
            Particle m0=last;last=b;
            if(m0.r<1.f||b.r<1.f)continue;
            int x0=std::max(0,int(std::floor(std::min(m0.x-m0.r,b.x-b.r))));
            int x1=std::min(W,int(std::ceil(std::max(m0.x+m0.r,b.x+b.r))));
            int y0=std::max(0,int(std::floor(std::min(m0.y-m0.r,b.y-b.r))));
            int y1=std::min(H,int(std::ceil(std::max(m0.y+m0.r,b.y+b.r))));
            if(x0>=x1||y0>=y1)continue;
            float vx=b.x-m0.x,vy=b.y-m0.y,inv=1.f/std::max(.02f,vx*vx+vy*vy);
            for(int y=y0;y<y1;y++){
                // Fade over the lower panel rather than painting the dials.
                float glass=pilot?smooth((.721f-float(y)/H)/.242f):1.f;
                if(glass<=0)break;
                for(int x=x0;x<x1;++x){
                    float u=x+.5f-m0.x,v=y+.5f-m0.y;
                    float t=std::clamp((u*vx+v*vy)*inv,0.f,1.f);
                    u-=vx*t;v-=vy*t;
                    float radius=m0.r+(b.r-m0.r)*t;
                    float cross=1.f-(u*u+v*v)/(radius*radius);
                    if(cross<=0.f)continue;
                    float density=m0.strength+(b.strength-m0.strength)*t;
                    int alpha=int(glass*density*cross*cross);
                    auto q=pixels+(size_t(y)*W+x)*4;
                    // Keep independent maxima so two crossing volumes
                    // cannot produce a sudden amber / teal boundary.
                    int channel=selected?0:1;
                    if(alpha<=q[channel])continue;
                    touched=true;
                    q[channel]=alpha;
                }
            }
        }
        if(touched)shown.push_back(tube.id);
    }
    if(!shown.empty()){
        for(int j=0;j<W*H;j++){
            auto q=pixels+j*4;
            int a=q[0],b=q[1];
            if(!(a|b))continue;
            int other=b*(99-a)/99;
            q[0]=a+other*9/25;
            q[1]=a*20/25+other;
            q[2]=a*9/25+other*23/25;
            q[3]=a+other;
        }
        auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto provider=CGDataProviderCreateWithCFData((__bridge CFDataRef)buffer);
        auto image=CGImageCreate(W,H,8,32,W*4,cs,kCGImageAlphaPremultipliedLast,provider,nullptr,true,kCGRenderingIntentDefault);
        CGContextSetInterpolationQuality(ctx,kCGInterpolationMedium);
        if(image){CGContextDrawImage(ctx,CGRectMake(0,0,a.width,a.height),image);CGImageRelease(image);}
        CGDataProviderRelease(provider);CGColorSpaceRelease(cs);
    }
    // Show the exact axis. Suppress overlapping secondary labels and
    // leave centre view open. These cues intentionally work through cloud.
    std::vector<NSRect> used{card,inset};
    for(size_t j=0;j<g.cues.size()&&used.size()<9;++j){
        size_t i=j==0?g.target:(j<=g.target?j-1:j);
        const auto& c=g.cues[i];
        auto p=liftguide::project(c,scene.cam,a.width,a.height);
        if(!p.visible){
            // A small bearing cue stays in the view while looking to the side.
            // Direction is camera-relative, unlike the heading-up inset.
            if(!j&&pilot&&c.distance>c.p.radius){
                const auto& cam=scene.cam;
                auto projectAxis=[&](Vec3 v){return (c.p.x-cam.eye.x)*v.x+(c.p.y-cam.eye.y)*v.y+(c.p.z-cam.eye.z)*v.z;};
                double u=projectAxis(cam.right),v=projectAxis(cam.up);
                if(projectAxis(cam.front)<0.){
                    u=std::copysign(std::max(std::abs(u),c.distance*.7),u);
                    v*=.22;
                }
                double norm=std::hypot(u,v);
                if(norm>1.&&a.width>160&&a.height>160){
                    u/=norm;v/=norm;
                    double d=std::min((a.width*.5-28*k)/std::max(.001,std::abs(u)),
                                      (a.height*.5-34*k)/std::max(.001,std::abs(v)));
                    double x=a.width*.5+d*u,y=a.height*.5+d*v;
                    NSRect b=NSMakeRect(x-16*k,y-16*k,32*k,32*k);
                    if(!NSIntersectsRect(card,b)&&!NSIntersectsRect(inset,b)){
                        box(b.origin.x,b.origin.y,b.size.width,b.size.height,black,.74,16*k);
                        for(double side:{-1.,1.})
                            line(x+6*k*u,y+6*k*v,x-k*(3*u+side*7*v),y-k*(3*v-side*7*u),gold,2.4*k);
                        used.push_back(b);
                    }
                }
            }
            continue;
        }
        if(j&&priority>.74f&&(c.climb<.4||c.distance>2300.))continue;
        if(j&&std::find(shown.begin(),shown.end(),c.p.id)==shown.end())continue;
        const bool primary=!j;
        double x=p.x,y=p.y,r=primary?8.*k:5.*k;
        NSRect bound=NSMakeRect(x-17*k,y-14*k,34*k,28*k);
        bool blocked=false;
        for(auto b:used)if(NSIntersectsRect(b,bound))blocked=true;
        if(!primary){
            NSRect above=NSMakeRect(x-37*k,y+r+10*k,74*k,24*k);
            for(auto b:used)if(NSIntersectsRect(b,above))blocked=true;
        }
        if(blocked)continue;
        int ink=primary?gold:tint(c);
        if(primary){
            double span=std::clamp(p.span,12.*k,62.*k);
            for(double d:{-1.,1.})for(int pass=0;pass<2;pass++){
                double xx=x+span*d;
                line(xx,y-4*k,xx,y+4*k,pass?ink:black,pass?1.7:4.2,pass?.95:.7);
            }
        }
        for(int pass=0;pass<2;pass++){
            auto colour=pass?ink:black;
            double lw=(pass?1.9:4.6)*k;
            circle(x,y,r,colour,lw,pass?.98:.80);
            line(x,y+r+2,x,y+r+11*k,colour,lw);
        }
        double w=(primary?146:74)*k,h=24*k,l=std::clamp(x-w/2.,8.,a.width-w-8.),y0=y+r+10*k;
        NSRect label=NSMakeRect(l,y0,w,h);
        for(auto b:used)if(NSIntersectsRect(b,label))blocked=true;
        if(!blocked&&y0+h<a.height-12.){
            box(l,y0,w,h,black,.86,6*k);
            NSString* title=primary?[NSString stringWithFormat:@"%@    %+.1f kt",length(c.distance),british::knots(c.climb)]:
                [NSString stringWithFormat:@"%+.1f kt",british::knots(c.climb)];
            text(title,l+w/2,y0+4.7*k,11.8*k,ink,NSFontWeightSemibold,true,.5);
            used.push_back(label);
        }
        used.push_back(bound);
    }
    CGContextTranslateCTM(ctx,card.origin.x,card.origin.y);
    CGContextScaleCTM(ctx,k,k);
    box(0,0,276,112,black,.90,12);
    // A heading-up scope keeps a core locatable behind a shoulder.
    constexpr double x=54,y=59,r=41;
    // Enlarge the last half-kilometre smoothly. A dashed ring shows
    // the reference orbit. The white pip shows the centre of the actual
    // coordinated turn, so a missed entry has a direction as well as a rate.
    double range=liftguide::range;
    if(!g.cues.empty())range=500.+(range-500.)*fronts::fade((g.cues[g.target].distance-360.)/660.);
    circle(x,y,r,0x9fcad7,1,.55);
    circle(x,y,r*.5,0x9fcad7,.85,.28);
    line(x-r,y,x+r,y,grey,.75,.36);line(x,y-r,x,y+r,grey,.75,.36);
    double miss=-1.;
    for(size_t j=g.cues.size();j>0;--j){
        size_t i=(j-1+g.target)%g.cues.size();
        auto& c=g.cues[i];
        if(c.distance>range)continue;
        double dist=r*c.distance/range,u=x+dist*std::sin(c.angle),v=y+dist*std::cos(c.angle);
        if(i==g.target){
            if(range<1150.){
                const double fade=std::clamp((1150.-range)/520.,0.,1.);
                CGContextSaveGState(ctx);
                CGContextAddEllipseInRect(ctx,CGRectMake(x-r,y-r,2*r,2*r));
                CGContextClip(ctx);
                const CGFloat dash[]={2.2,2.4};
                CGContextSetLineDash(ctx,0,dash,2);
                circle(u,v,g.turnRadius*r/range,gold,1.35,.78*fade);
                CGContextRestoreGState(ctx);
                if(std::abs(s.f.bank)>.23&&std::abs(s.f.bank)<1.32){
                    double centre=s.f.tas*s.f.tas/(9.80665*std::tan(s.f.bank));
                    if(std::abs(centre)<range*.90){
                        double px=x+centre*r/range;
                        line(x,y,px,y,white,1.,.68*fade);
                        miss=std::hypot(c.distance*std::sin(c.angle)-centre,c.distance*std::cos(c.angle));
                        circle(px,y,3.2,black,3.7,.88*fade);
                        circle(px,y,3.2,white,1.6,fade);
                    }
                }
            }
            line(x,y,u,v,gold,1.5,.85);
        }
        [col(i==g.target?gold:tint(c)) setFill];double d=i==g.target?3.5:1.7;
        CGContextFillEllipseInRect(ctx,CGRectMake(u-d,v-d,2*d,2*d));
        if(i==g.target)circle(u,v,d+2,gold,1.1,.8);
    }
    line(x-4,y-4,x,y+4,white,2);line(x+4,y-4,x,y+4,white,2);
    text(length(range),x,3,9.5,grey,NSFontWeightMedium,true,.5);
    text(@"THERMALS   ·   33°",106,88,11,gold,NSFontWeightBold);
    text(@"⇧ H",264,88,11,grey,NSFontWeightSemibold,false,1.);
    if(!g.cues.empty()){
        const auto& c=g.cues[g.target];
        double lead=liftguide::intercept(c,s.f,s.air);
        int turn=int(std::lround(std::abs(lead)*180./M_PI));
        if(c.distance>c.p.radius*.85)line(x+(r-4)*sin(lead),y+(r-4)*cos(lead),x+(r+3)*sin(lead),y+(r+3)*cos(lead),gold,3.,.95);
        NSString* relative=c.distance<c.p.radius*.7?@"In core":turn<3?@"Ahead":
            [NSString stringWithFormat:@"%@ %d°",lead<0?@"Left":@"Right",turn];
        text([NSString stringWithFormat:@"%@    %@",relative,length(c.distance)],106,61,15.5,white,NSFontWeightSemibold,true);
        text([NSString stringWithFormat:@"Est. %+.1f kt",british::knots(c.climb)],106,38,14,
             c.climb>.05?sea:grey,NSFontWeightSemibold,true);
        NSString* state=c.p.remaining<std::max(0.,c.distance-160.)/28.+22.?@"Fading":c.climb<.18?@"Weak":@"Active";
        text(state,260,39,12,grey,NSFontWeightMedium,false,1.);
        NSString* line2=[NSString stringWithFormat:@"%zu in 5 km",g.cues.size()];
        if(miss>=0.&&range<810.){
            line2=miss<25.?@"Centred":[NSString stringWithFormat:@"Offset %.0f m",10.*std::round(miss*.1)];
        }
        text(line2,106,12,11.4,grey,NSFontWeightMedium,true);
        text(@"⇧ K  Next",260,12,11.4,grey,NSFontWeightMedium,true,1.);
    }else{
        bool active=s.air.day||s.air.thermal>0;
        text(active?@"None at this height":@"No convection",106,55,15,white,NSFontWeightSemibold);
        text(active?@"5 km search radius":@"Choose a cumulus day",106,25,12,grey);
    }
    CGContextRestoreGState(ctx);
}
