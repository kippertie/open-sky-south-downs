// Time-height section in the same coordinate system as the 3D observer.
// Dark cells are quiet air. Saturated colours carry lift and pale cloud
// overlays it. The five strips share the same time scale and cursor.
{
    const double L=0.,R=frame.w,width=R;
    const double rise=frame.h-270.;
    const double x0=L+173.,x1=R-27.,len=x1-x0;
    const bool daily=o.air.day&&!isolated;
    const int selected=std::clamp(int(std::round(o.utc/1800.)),0,48);
    const auto& hours=o.chart.hours;
    const auto& current=hours[selected];
    const bool valid=daily&&selected<o.available;
    auto timeX=[&](double seconds){
        return x0+len*std::clamp(isolated?(seconds-42900.)/1110.:seconds/86400.,0.,1.);
    };
    auto fx=[&](double i){return x0+len*i/48.;};
    double Y=132,h=104+rise,dh=h/DayForecast::levels;
    auto fy=[&](double z){return Y+h*std::clamp(z/3000.,0.,1.);};
    if(o.compact){
        button(collapseDay,L+31,31,115,30,@"Soaring day  ↑");
        double end=R-265,range=end-x0;
        box(x0,48,range,2,muted,.7);
        int a=isolated?42900:0,b=isolated?44010:86400;
        for(int i=0;i<=6;++i){
            int seconds=a+(b-a)*i/6;
            text([NSString stringWithFormat:@"%02d:%02d",seconds/3600,seconds/60%60],x0+range*i/6.,26,10.7,muted,NSFontWeightMedium,true,.5);
        }
        dot(x0+range*(o.utc-a)/(b-a),49,5,teal);
        hit(jump,x0-5,18,range+10,56);
        seek=localRect(x0,18,range,56);
        button(play,R-238,31,70,30,o.paused?@"Play":@"Pause",true,o.paused?amber:teal);
        arrows(speedStep,R-158,33,111,[NSString stringWithFormat:@"%d×",o.rates[o.speed]]);
    }else{
    double offset=std::hypot(o.areaX-o.x,o.areaY-o.y);
    bool away=offset>450.;
    text(@"Soaring day  ↓",L+32,252+rise,15,light,NSFontWeightSemibold);
    hit(collapseDay,L+29,243+rise,114,38);
    if(away)button(centreDay,L+149,248+rise,113,27,@"Re-centre here");
    else text(@"8 km radius",L+149,254+rise,12.3,muted,NSFontWeightMedium);
    if(o.available<DayForecast::count&&daily){
        text([NSString stringWithFormat:@"Sampling  %d%%",100*o.available/DayForecast::count],
            L+274,253+rise,12.4,teal,NSFontWeightSemibold,true);
        box(x0,240+rise,len,2,slate);box(x0,240+rise,len*o.available/DayForecast::count,2,teal);
    }else if(daily){
        double gx=L+276;
        if(width>=805){
            for(int i=0;i<4;i++)box(gx+9*i,257+rise,9,10,std::array<int,4>{0x278987,0xffce62,0xf48d45,0xdc5141}[i]);
            text(@"Lift  1–7+ kt",gx+43,254+rise,11.6,light,NSFontWeightMedium);
            box(gx+128,257+rise,10,10,0xdeeffb,1,2);text(@"Cloud",gx+145,254+rise,11.6,light);
            line(gx+191,262+rise,gx+207,262+rise,teal,1.7);text(@"Lid",gx+214,254+rise,11.6,light);
            box(gx+239,257+rise,9,9,0x328fff,1,2);text(@"Rain",gx+253,254+rise,11.6,light);
        }else{
            text(@"Lift",gx,254+rise,11.6,amber,NSFontWeightSemibold);
            text(@"Cloud",gx+31,254+rise,11.6,light);
            text(@"Lid",gx+73,254+rise,11.6,teal);
            text(@"Rain",gx+98,254+rise,11.6,ice);
        }
    }
    button(play,R-238,246+rise,70,30,o.paused?@"Play":@"Pause",true,o.paused?amber:teal);
    arrows(speedStep,R-158,248+rise,111,[NSString stringWithFormat:@"%d×",o.rates[o.speed]]);
    auto timeTag=[&](int seconds,double x){
        text([NSString stringWithFormat:@"%02d:%02d",seconds/3600,(seconds/60)%60],
             x,112,10.6,muted,NSFontWeightMedium,true,.5);
    };
    box(x0,Y,len,h,0x102735);
    if(daily){
        hit(chartInfo,L+6,18,x0-L-12,219+rise);
        text(@"ⓘ",L+15,137+.19*rise,13,teal);
        text(@"Details",L+34,137+.19*rise,11.5,teal,NSFontWeightMedium);
        text(@"ft MSL",L+16,218+rise,11.5,muted,NSFontWeightSemibold);
        text(@"Cloud base",L+16,183+.72*rise,12,muted);
        NSString* z=valid?(current.base?[NSString stringWithFormat:@"%.0f ft",british::feet(current.base)]:@"Clear"):@"—";
        text(z,L+16,160+.45*rise,16.5,light,NSFontWeightSemibold,true);
        text(@"UTC",L+16,112,11,muted,NSFontWeightSemibold);
        for(int i=0;i<o.available;++i){
            auto& a=hours[i];
            double left=std::max(x0,fx(i-.5)),right=std::min(x1,fx(i+.5));
            if(sunlight(o.air.ordinal,a.utc-43200.).z<0.)box(left,Y,right-left,h,0x06131e,.72);
            for(int j=0;j<DayForecast::levels;++j){
                double speed=british::knots(a.lift[j]),cover=a.cloud[j];
                if(speed>0.){
                    int ink=speed<2.?0x278987:speed<4.?0xffce62:speed<6.?0xf48d45:0xdc5141;
                    box(left,Y+dh*j,right-left,dh+.08,ink,.90);
                }
                if(cover>0.)box(left,Y+dh*j,right-left,dh+.08,0xe3f3ff,std::min(1.,.29+1.26*std::sqrt(cover)));
            }
            if(a.rain>0.)box(left,Y,right-left-.5,3.+9.*std::sqrt(a.rain),0x328fff,.92);
            if(i&&a.cap>0&&hours[i-1].cap>0)
                line(fx(i-1),fy(hours[i-1].cap),fx(i),fy(a.cap),teal,1.5,.97);
        }
        for(int feet:{0,3000,6000,9000}){
            double y=fy(british::metres(feet));
            line(x0,y,x1,y,0x9ab3bf,.7,.28);
            text([NSString stringWithFormat:@"%d",feet],x0-10,y-5.5,10.8,muted,NSFontWeightMedium,true,1.);
        }
        for(int j=0;j<=8;++j)timeTag(j*10800,fx(j*6));
        // A fixed scale for each row makes successive days comparable.
        auto strip=[&](int index,NSString *title,NSString *suffix,double Hour::*field,double mult,double limit,int ink,bool decimals,bool needsLift=false){
            double y=94.-17.5*index;
            text(title,L+16,y,11.4,light,NSFontWeightMedium);
            double value=current.*field*mult;
            NSString* number=!valid||(needsLift&&current.density<=0)?@"—":
                [NSString stringWithFormat:decimals?@"%.1f%@":@"%.0f%@",value,suffix];
            text(number,x0-9,y,11.5,ink,NSFontWeightSemibold,true,1.);
            box(x0,y+1,len,12,slate,.64,2);
            for(int i=0;i<o.available;i++){
                const auto& a=hours[i];
                double fill=std::clamp(a.*field*mult/limit,0.,1.);
                if(fill<=0.||(needsLift&&a.density<=0.))continue;
                double left=std::max(x0,fx(i-.5)),right=std::min(x1,fx(i+.5));
                double height=2.+10.*fill;
                box(left,y+1,right-left-.6,height,ink,.46+.52*fill);
            }
        };
        strip(0,@"Core lift",@" kt",&Hour::strength,1.943844,8.,amber,true);
        strip(1,@"Active / 100 km²",@"",&Hour::density,1.,30.,teal,true);
        strip(2,@"New / 100 km²",@"/h",&Hour::frequency,1.,180.,ice,false);
        strip(3,@"Brokenness",@"%",&Hour::brokenness,100.,100.,0xff9875,false,true);
        strip(4,@"Buoyancy / shear",@"",&Hour::ratio,1.,6.,0xcdb3ff,true,true);
        for(int i=0;i<=8;++i){
            double u=fx(i*6);
            line(u,Y,u,Y+h,muted,.6,.35);line(u,24,u,109,muted,.6,.20);
        }
    }else{
        text(isolated?@"Single-cell exercise":@"Ridge wind",L+18,206+rise,13,light,NSFontWeightSemibold);
        text(isolated?@"Short practice window around noon":@"Choose a convective preset to see a thermal day.",
             L+width*.5,75,14,muted,NSFontWeightMedium,false,.5);
        auto sunY=[&](double t){return Y+10.+(h-20.)*std::max(0.f,sunlight(o.air.ordinal,t-43200.).z);};
        int start=isolated?42900:0,end=isolated?44010:86400;
        for(int i=0;i<96;++i){
            double a=start+(end-start)*i/96.,b=start+(end-start)*(i+1)/96.;
            line(timeX(a),sunY(a),timeX(b),sunY(b),amber,1.6);
        }
        for(int i=0;i<=(isolated?6:8);++i){
            int t=isolated?start+i*180:10800*i;timeTag(t,timeX(t));
        }
    }
    double cursor=timeX(o.utc);
    line(cursor,Y,cursor,Y+h,light,1.6);
    if(daily)line(cursor,24,cursor,109,light,1.3,.9);
    dot(cursor,Y+h,4,teal);
    hit(jump,x0-5,23,len+10,217+rise);seek=localRect(x0,23,len,217+rise);
    }
}
