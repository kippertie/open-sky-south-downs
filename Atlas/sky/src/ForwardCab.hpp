// The windscreen is confined to the front and the two doors. Most of
// the sleeper is solid metal. In side view the rise above the screen is
// split into the integral roof and a set-back aerodynamic deflector.
void forwardCab(const Chassis& layout,Model kind,int style){
    bool tractor=kind==Semi,crew=kind==Pump,municipal=kind==Rigid&&style==refuse;
    bool shortCab=kind==Rigid&&(style==aggregateTipper||style==concrete||municipal);
    double x=layout.front,w=layout.w-(tractor?.004:.021);
    double rear=x-(tractor?2.454:crew?3.395:municipal?2.561:2.234);
    double waist=tractor?2.085:crew?1.826:municipal?1.617:1.94;
    double top=waist+(tractor?1.016:crew?.923:municipal?1.053:.959);
    double crown=tractor?3.47:crew?2.969:municipal?2.911:3.106;
    bool deflector=!crew&&!shortCab&&layout.high>crown+.225;
    double fairing=std::min(tractor?layout.high-.046:layout.high-.123,4.02);
    const auto& axle=layout.first();
    double bottom=shortCab&&!municipal?.451:.36;
    if(!lod){
        box({(rear+x)*.5,0.,(bottom+crown)*.5},{(x-rear)*.5,w,(crown-bottom)*.5},body);
        end(x+.012,-w*.822,w*.822,waist,top,glazing,glass);
        for(double s:{-1.,1.})side((w+.012)*s,x-1.672,x-.25,waist,top,glazing,glass);
        end(x+.021,-.77,.77,.593,waist-.19,coal,blacktop);
        if(deflector)box({rear+.804,0.,(fairing+crown)*.5},{.802,w-.079,(fairing-crown)*.5},body);
        return;
    }
    double join=axle.r*2.+.147;
    double front=x-.059;
    double lip=x-.231;
    Rib lower{rear,front,w,join,.158},belt{rear,x-.074,w,waist,.169};
    Rib high{rear+.021,lip,w-.036,top,.194},ceiling{rear+.056,lip-.067,w-.083,crown-.048,.201};
    // Lower cab and sill are hollow at the wheels. The forward access
    // steps clear the front tyre at full bump.
    box({(rear+x)*.5-.048,0.,(bottom+join)*.5},{(x-rear)*.5-.151,w-.319,.5*(join-bottom)},bump,blacktop,true);
    end(front,-w+.158,w-.158,bottom,join,body);
    end(rear,w-.158,-w+.158,bottom,join,body);
    skirts(layout,rear+.158,front-.158,w,bottom,join,body,0,0);
    for(double s:{-1.,1.}){
        polygon({front,s*(w-.158),bottom},{front-.158,s*w,bottom},
                {front-.158,s*w,join},{front,s*(w-.158),join},body);
        polygon({rear,s*(w-.158),bottom},{rear+.158,s*w,bottom},
                {rear+.158,s*w,join},{rear,s*(w-.158),join},body);
    }
    skin(lower,belt,body);
    skin(belt,high,body);
    skin(high,ceiling,body);
    if(lod>1)skin(ceiling,{rear+.094,lip-.153,w-.161,crown,.205},body,paint,true);
    else cap(ceiling,body);
    // Flared side extenders sit within the fifth-wheel sweep. The
    // higher cab follows the height of the box or the tanker it tows.
    if(deflector){
        Rib k{rear+.043,lip-.096,w-.119,crown-.059,.204};
        Rib h{rear+.12,lip-.96,w-.176,fairing-.009,.197};
        if(lod==1)skin(k,h,body,paint,true);
        else{
            Rib q{rear+.065,lip-.426,w-.131,crown+.68*(fairing-crown),.214};
            skin(k,q,body);skin(q,h,body,paint,true);
            for(double s:{-1.,1.}){
                double y=s*(w-.144);
                V a{rear+.069,y,crown-.316},b{rear+.066,y,crown+.049},d{rear+.141,y,fairing-.067};
                V v{-.263,s*.101,0.};
                polygon(a,b,b+v,a+v,body);
                polygon(b,d,d+v,b+v,body);
                if(tractor)polygon(a,a+v,{rear-.179,y+v.y,1.412},{rear+.176,y,1.412},body);
            }
        }
    }
    windshield(x-.056,lip+.018,waist+.016,top-.01,w-.191,.055,false,true);
    for(double s:{-1.,1.}){
        double y=s*(w+.007);
        double door=x-(municipal?1.777:1.721),corner=x-.276;
        doorPane(s,w+.008,{door,0,waist+.034},{corner,0,waist-.133},
                 {corner-.184,0,top-.104},{door+.036,0,top-.082},!tractor);
        // The back of the sleeper remains painted. A crew door has its
        // own aperture, handle and step aft of the wheel.
        if(crew)doorPane(s,w+.007,{rear+.14,0,waist+.024},{door-.147,0,waist},
                {door-.152,0,top-.058},{rear+.142,0,top-.079});
        if(lod<2)continue;
        double step=corner-.045;
        double stop=axle.x+axle.r+.156;
        side(y,door-.021,door+.011,join,top-.11,rimPaint,blacktop);
        side(y,door+.014,corner-.019,waist-.242,waist-.194,tint(body,.754));
        side(y+.008*s,door+.078,door+.358,waist-.166,waist-.096,coal,blacktop);
        side(y+.013*s,door+.112,door+.331,waist-.148,waist-.112,hubTone,blacktop);
        if(step>stop){
            side(y,stop,step,bottom+.024,join-.087,ink,blacktop);
            for(int k=0;k<3;k++){
                double z=bottom+.047+k*(join-bottom-.181)*.5;
                box({.5*(stop+step),y+.026*s,z},{.495*(step-stop),.061,.029},rail,steel,true);
                if(lod==3)side(y+.093*s,stop+.022,step-.022,z-.019,z+.01,bump,blacktop);
            }
        }
        if(crew){
            side(y,rear+.054,rear+.084,.618,top-.028,bump,blacktop);
            side(y,rear+.17,rear+.423,waist-.157,waist-.091,coal,blacktop);
            box({rear+.598,y,.517},{.514,.045,.078},rail,steel);
        }
        side(y+.011*s,corner-.168,corner,join+.059,join+.124,amber,lens);
        if(lod==3){
            rod({door+.441,y,waist-.101},{corner,y,waist-.158},.013,hubTone,steel,4);
            for(int k=0;k<(tractor?3:2);k++){
                double h=waist-.057+k*.063;
                side(y,rear+.158,rear+.316,h,h+.026,coal,blacktop);
            }
            box({rear+.15,y-.066*s,1.057},{.046,.046,.618},rimPaint,blacktop);
        }
    }
    blindSpots(x-.416,w,waist+.532);
    grille(x,w,waist,tractor,style);
    if(lod>=2){
        double offset=top+.065;
        box({lip-.023,0,offset},{.148,w-.183,.066},tint(body,.748),paint,true);
        for(double s:{-1.,1.}){
            end(lip+.128,s*(w-.372),s*(w-.219),offset-.017,offset+.034,pale,lens);
            if(lod==3){
                double start=rear+.288,stop=lip-.261;
                if(stop>start)rod({start,.879*s,crown-.006},{stop,.879*s,crown-.006},.019,rimPaint,blacktop,4);
                if(tractor)rod({lip-.278,.894*s,crown-.025},{lip-.384,.913*s,crown+.262},.007,coal,blacktop,3);
            }
        }
        if(!deflector&&!crew){
            box({x-1.27,0,crown+.006},{.472,.472,.039},tint(body,.75));
            upper(x-1.684,x-.856,-.407,.407,crown+.052,hubTone,blacktop);
        }
    }
}

void grille(double x,double w,double waist,bool high,int style){
    double lower=high?.976:.921;
    double hi=waist-.121,span=w-(high?.372:.406);
    double sideW=span-.159;
    double offset=(style%3==1?.061:0.);
    auto layer=[&](double z,double y,double d){
        return V{x+d,y,z};
    };
    auto face=[&](double z,double z2,double a,double b,double k,P c,float m){
        polygon(layer(z,-a,k),layer(z,a,k),layer(z2,b,k),layer(z2,-b,k),c,m);
    };
    // Pressed bumper and a lower intake. Above the bumper, changing
    // grille width and bar spacing separate the day and sleeper faces.
    box({x-.073,0.,.544},{.084,w-.169,.21},tint(body,.837),paint);
    face(.359,.634,sideW-.141,sideW-.013,.018,coal,blacktop);
    face(.663,lower-.03,sideW-.083,sideW,.02,ink,blacktop);
    face(lower,hi,sideW+offset,span,.005,ink,blacktop);
    if(lod>=2){
        int slats=high?6:4;
        for(int j=0;j<slats;j++){
            double t=(j+.39)/slats;
            double z=lower+t*(hi-lower);
            double width=sideW+offset+t*(span-sideW-offset);
            face(z,z+.048,width-.022,width-.011,.017,j+1==slats?rail:hubTone,steel);
        }
        face(.641,.681,sideW+.018,sideW+.036,.025,hubTone,blacktop);
        face(hi-.189,hi-.052,span*.986,span,.028,tint(body,.716),paint);
        box({x+.034,0.,.563},{.017,.263,.066},chalk);
        if(lod==3)for(int j=-3;j<=3;j++)
            end(x+.053,j*.059-.016,j*.059+.017,.543,.595,ink);
    }
    for(double s:{-1.,1.}){
        double a=(w-.497)*s,b=(w-.171)*s;
        auto lamp=[&](double z,double h,double d,P c,float mat){
            polygon({x+d,a,z},{x+d,b,z+.024},{x+d,b,h+.033},{x+d,a+.093*s,h},c,mat);
        };
        lamp(.471,lower+.054,.024,hubTone,blacktop);
        lamp(.571,lower-.084,.032,pale,lens);
        if(lod>=2){
            lamp(.481,.563,.035,coal,blacktop);
            lamp(lower-.067,lower-.026,.035,lumen,lens);
            end(x+.034,b-.079*s,b,.597,lower-.089,amber,lens);
            end(x+.023,b-.133*s,b-.026*s,lower+.054,waist-.267,tint(body,.785));
            if(lod==3){
                end(x+.034,a+.021*s,b-.104*s,.667,.698,bump,blacktop);
                for(double rel:{.177,.239,.301})end(x+.027,b-.137*s,b-.026*s,1.+rel,1.023+rel,hubTone,blacktop);
            }
        }
        V v{x-.011,s*1.073,.31};
        if(lod>=2)rod(v,v-V{0,s*.796,0},.04,coal,blacktop,4);
    }
}
