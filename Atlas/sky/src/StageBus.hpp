// A low-floor British service bus, two decks on a shared wheelbase,
// or a high-floor touring coach with baggage lockers. The pavement is
// on the left and the driver sits on the right.
void bus(Model type,int style){
    const bool tour=type==Coach,two=type==DoubleDecker;
    const auto layout=dimensions(type,style);
    const double f=layout.front,b=layout.back,w=layout.w;
    const double sill=tour?1.703:two?1.057:1.113;
    const double lintel=tour?3.203:two?2.179:2.333;
    const double crown=two?4.167:tour?3.439:2.741;
    const double cap=two?4.25:tour?3.515:2.857;
    const double door=f-(tour?1.508:1.53),forward=f-(tour?.665:.329);
    const double rearVent=b+(tour?1.253:1.472);
    const bool centre=!tour&&!style;
    const double step=-1.534;
    const double join=std::max(sill,layout.first().r*2.+.173);
    const double nose=f-.077;
    for(auto& axle:layout)commercialWheel(axle,&axle==&layout.first(),w);
    if(!lod){
        box({0,0,.5*(join+.278)},{f-.041,w,.5*(join-.278)},body);
        box({-.089,0,.5*(lintel+sill)},{f-.179,w-.023,.5*(lintel-sill)},glazing,glass);
        if(two){
            box({-.073,0.,2.412},{f-.112,w,.244},body);
            box({-.084,0.,3.237},{f-.177,w-.036,.587},glazing,glass);
        }
        double z=two?3.804:lintel;
        box({-.137,0.,.5*(z+cap)},{f-.218,w-.027,.5*(cap-z)},body);
        end(f+.012,-1.,1.,.867,lintel,glazing,glass);
        side(w+.013,door,forward,.289,lintel,glazing,glass);
        if(centre)side(w+.013,step,step+1.25,.289,lintel,glazing,glass);
        return;
    }
    // Cross-section narrows above the cantrail. Front corners roll
    // around the windscreen and the steel skirt is cut at every tyre.
    double frontGlass=f-(tour?.537:.249);
    double topGlass=two?f-.376:frontGlass;
    Rib waist{b+.057,nose,w,join,.186};
    Rib shoulder{b+.067,frontGlass,w-.009,lintel,.19};
    Rib eave{b+.143,topGlass-.136,w-.066,crown,.242};
    Rib roof{b+.252,topGlass-.216,w-.183,cap,.231};
    skin(waist,shoulder,body);
    if(two){
        Rib railLine{b+.08,frontGlass-.019,w-.019,2.648,.214};
        Rib railTop{b+.124,topGlass,w-.047,3.882,.226};
        skin(shoulder,railLine,body);
        skin(railLine,railTop,body);
        skin(railTop,eave,body);
    }else skin(shoulder,eave,body);
    skin(eave,roof,body,paint,true);
    skirts(layout,b+.243,nose-.186,w,.243,join,body);
    box({.0,0.,.5*(join+.253)},{f-.299,w-.41,.5*(join-.253)},bump,blacktop,true);
    end(nose,-w+.186,w-.186,.264,join,body);
    end(b+.053,w-.186,-w+.186,.265,join,body);
    for(double s:{-1.,1.}){
        polygon({nose-.186,w*s,.242},{nose,(w-.186)*s,.264},
                {nose,(w-.186)*s,join},{nose-.186,w*s,join},body);
        polygon({b+.243,w*s,.242},{b+.057,(w-.186)*s,.265},
                {b+.057,(w-.186)*s,join},{b+.243,w*s,join},body);
    }
    // Slightly proud, arched, wraparound windscreen. The high-floor
    // coach has a deep one-piece screen and more rake at the top.
    windshield(nose+.024,frontGlass+.042,tour?1.247:.876,lintel+.027,w-.173,.099,!tour,true);
    if(two)windshield(frontGlass+.017,topGlass+.022,2.695,3.917,w-.203,.079,false,false,false);
    if(!tour){
        box({frontGlass-.049,0.,lintel+.19},{.087,w-.218,.163},ink,blacktop,true);
        destination(frontGlass+.043,w-.226,lintel+.038,two,style);
    }
    if(tour&&lod>=2){
        end(nose+.014,-.929,.929,.82,1.247,ink,blacktop);
        end(nose+.016,-.862,.862,.973,1.228,glazing,glass);
    }
    for(double s:{1.,-1.}){
        // Door pockets are separate surfaces so handrails and the lower
        // vision panels remain visible, even on a dark fleet colour.
        double edge=s*(w+.014),frame=rearVent;
        if(centre&&s>0.){
            saloon(s,w,frame,step,sill,lintel,2,false,false,style);
            saloon(s,w,step+1.238,door,sill,lintel,4,false,false,style);
        }else saloon(s,w,frame,door,sill,lintel,tour?8:7,tour,false,style);
        if(two)saloon(s,w-.024,b+.421,f-.589,2.681,3.83,8,false,true,style);
        if(s<0){
            double aft=door-.018;
            doorPane(s,w+.018,{aft,0,tour?1.224:.952},{forward-.039,0,.984},
                     {frontGlass-.246,0,lintel-.045},{aft+.024,0,lintel-.037},true);
        }
        // Large but restrained paint areas survive a banking view.
        double w0=b+.237;
        side(edge,w0,door-.087,sill-(two?.081:.146),sill-(two?.011:.05),band);
        if(two){
            side(edge-.017*s,b+.316,frontGlass-.217,2.248,2.458,tint(body,.946));
            side(edge-.017*s,b+.308,frontGlass-.236,2.449,2.519,band);
        }
        if(tour){
            double start=layout.wheel[1].x+.67,stop=layout.first().x-.73;
            polygon({start,edge,.472},{start+.453,edge,.472},{stop,edge,1.534},{stop-.713,edge,1.534},band);
            polygon({start+.548,edge,.481},{start+.735,edge,.481},{stop+.287,edge,1.527},{stop+.092,edge,1.527},pane);
            if(lod>=2){
                for(int k=0;k<5;k++){
                    double x=start+(stop-start)*.25*k;
                    side(edge+.006*s,x-.011,x+.011,.374,sill-.182,hubTone,blacktop);
                    if(k<4)side(edge+.009*s,x+.379,x+.543,1.217,1.276,coal,blacktop);
                }
                side(edge+.006*s,start,stop,.36,.389,tint(body,.617),blacktop);
            }
        }else{
            double a=rearVent+.026;
            polygon({a,edge+.018*s,sill-.181},{a+.231,edge+.018*s,sill-.105},
                    {a-.314,edge+.018*s,lintel+.196},{a-.603,edge+.018*s,lintel+.196},band);
        }
        if(lod>=2){
            double rear=rearVent-.069;
            side(edge+.014*s,b+.249,rear,sill+.146,lintel-.104,tint(body,.836));
            for(int j=0;j<(lod==3?10:4);++j){
                double z=sill+.234+j*(lintel-sill-.456)/(lod==3?10:4);
                side(edge+.027*s,b+.34,rear-.082,z,z+.037,bump,blacktop);
            }
            // Openings on the side of the engine pack and access panels.
            side(edge+.012*s,b+.28,b+.947,.433,.806,tint(body,.842));
            for(double x:{b+.387,-.207,f-1.734})
                side(edge+.009*s,x,x+.096,.621,.674,amber,lens);
            if(lod==3){
                for(int j=0;j<5;j++){
                    double z=.481+.055*j;
                    side(edge+.017*s,b+.328,b+.886,z,z+.021,hubTone,steel);
                }
                for(int j=0;j<5;j++){
                    double x=b+.584+j*(layout.front-layout.back-1.585)/4.;
                    side(s*(w-.022),x,x+.116,crown-.103,crown-.049,amber,lens);
                }
                side(edge+.019*s,b+.314,b+.719,lintel+.028,lintel+.129,ink,blacktop);
            }
        }
    }
    platform(door,forward,lintel-.012,w,tour);
    if(centre)platform(step,step+1.238,lintel-.019,w,false);
    if(lod>=2){
        blindSpots(f-.22,w,tour?1.879:1.891,false,true);
        if(!tour){
            end(b+.034,.87,-.842,1.369,2.257,ink,blacktop);
            end(b+.028,.83,-.793,1.422,2.174,glazing,glass);
            if(two){
                end(b+.034,.99,-.99,2.706,3.76,ink,blacktop);
                end(b+.021,.947,-.947,2.761,3.714,glazing,glass);
            }
        }
        end(b+.027,.506,-.482,2.313,2.544,ink,blacktop);
        end(b+.019,.19,-.119,2.357,2.467,gold,lens);
        for(int k=0;k<6;k++)end(b+.026,.754,-.754,.85+.067*k,.878+.067*k,bump,blacktop);
        end(b+.014,.259,-.259,.562,.686,plate);
        box({b+.136,0.,.356},{.119,w-.161,.089},tint(body,.758),paint,true);
        if(!two){
            // Shallow climate unit, emergency escape hatches and fans.
            box({tour?-.832:-2.787,0.,cap+.061},{tour?2.279:1.497,.748,.078},tin,steel);
            for(int j=0;j<2;j++){
                double x=tour?-2.187+j*1.267:-3.273+j*.911;
                rod({x,0.,cap+.129},{x,0.,cap+.154},.396,rimPaint,blacktop,lod==2?6:12,true);
                if(lod==3)for(int k=0;k<5;k++){
                    V dir{.316*std::sin(k*1.25664),.316*std::cos(k*1.25664),0.};
                    V p{x,0.,cap+.157};
                    tri(p,p+dir,p+dir*.83+V{dir.y,-dir.x,0}*.322,hubTone,steel);
                }
            }
        }
        for(double x:{tour?3.522:.221,tour?-4.606:3.265}){
            box({x,0.,cap+.022},{.461,.426,.036},hubTone,blacktop);
            upper(x-.414,x+.416,-.371,.371,cap+.069,tint(pale,.92));
        }
    }
    // Lampholders and a lower grille across the front crash structure.
    box({f-.081,0.,.368},{.081,w-.165,.098},tint(body,.819),paint,true);
    end(f+.011,-.553,.553,.399,.51,ink,blacktop);
    end(f+.017,-.256,.256,.461,.577,chalk);
    for(double s:{1.,-1.}){
        V a{f-.026,.638*s,.545},c{f-.065,1.055*s,.841};
        polygon(a,{c.x,c.y,.488},c,{a.x,a.y,.726},ink,blacktop);
        if(lod>=2){
            for(int k=0;k<2;k++){
                V p{f-.054,.766*s+.157*k*s,.615+.02*k};
                rod(p,p+V{.043,0.,0.},.078,tin,steel,7,true);
                rod(p+V{.04,0.,0.},p+V{.051,0.,0.},.056,lumen,lens,7,true);
            }
            end(f-.024,.989*s,1.051*s,.679,.766,amber,lens);
            end(b-.018,1.067*s,.88*s,.498,1.304,ink,blacktop);
            for(int k=0;k<3;k++){
                double z=.649+.205*k;
                end(b-.025,1.033*s,.911*s,z,z+.126,k==2?amber:k?red:cherry,lens);
            }
        }
    }
}
