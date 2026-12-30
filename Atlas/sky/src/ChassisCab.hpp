// Long-wheelbase chassis cabs have a short bonnet ahead of the cowl.
// The passenger door continues below the mirror, behind the wheel arch.
void chassisCab(const Chassis& spec,bool response){
    double x=spec.front,w=1.013,rear=x-2.544;
    double cowl=x-.856,cap=x-1.569;
    if(!lod){
        box({x-1.312,0,.809},{1.263,w,.503},body);
        box({x-1.975,0.,1.741},{.55,w-.069,.51},body);
        windshield(cowl,cap,1.321,2.103,.841,.042);
        end(x-.036,-.651,.651,.456,1.021,coal,blacktop);
        for(double s:{1.,-1.})side(.956*s,rear+.19,cap+.164,1.33,2.072,glazing,glass);
        return;
    }
    const auto& tyre=spec.first();
    double join=.874;
    // Wing tapers only on the short forward section. Pillars slope
    // independently of the flatter bonnet and the rake of the roof.
    Rib rim{rear,x-.038,w,join,.169};
    Rib lip{rear,x-.158,w-.011,1.087,.181};
    Rib belt{rear,cowl-.018,w-.021,1.323,.136};
    Rib high{rear+.021,cap-.022,w-.068,2.112,.125};
    Rib eave{rear+.073,cap-.151,w-.117,2.253,.145};
    box({.5*(rear+x),0.,.585},{1.211,w-.269,.294},bump,blacktop,true);
    skirts(spec,rear,x-.204,w,.28,join,body,0,0);
    end(x-.042,-w+.161,w-.161,.288,join,body);
    for(double s:{-1.,1.}){
        polygon({x-.042,s*(w-.161),.288},{x-.204,s*w,.28},{x-.207,s*w,join},{x-.038,s*(w-.169),join},body);
        side(s*(w+.004),rear+.036,tyre.x-.459,.288,.391,bump,blacktop);
        if(lod==3){
            box({x-1.988,s*.928,.291},{.397,.119,.036},hubTone,steel,true);
            side(s*(w+.013),rear+.074,tyre.x-.536,.492,.577,rubber,blacktop);
            side(s*(w+.017),rear+.117,rear+.141,.329,1.062,hubTone,blacktop);
        }
    }
    skin(rim,lip,body);skin(lip,belt,body);
    skin(belt,high,body);skin(high,eave,body,paint,true);
    windshield(cowl-.01,cap-.016,1.323,2.112,.833,.026,false,true);
    if(lod>=2){
        // The cowl meets the base of the windshield across its width.
        for(int j=-4;j<4;j++){
            auto edge=[&](double u){return V{cowl-.01+.026*(1.-u*u),.833*u,1.323};};
            double a=j*.25,b=a+.25;
            polygon(edge(a),edge(b),{cowl-.031,.833*b,1.302},{cowl-.031,.833*a,1.302},coal,blacktop);
            polygon({cap-.019,.798*a,2.109},{cap-.019,.798*b,2.109},
                    {cap-.079,.794*b,2.165},{cap-.079,.794*a,2.165},body);
        }
    }
    for(double s:{-1.,1.}){
        doorPane(s,w-.009,{rear+.128,0.,1.292},{cowl-.133,0.,1.321},
                         {cap-.181,0.,2.044},{rear+.155,0.,2.043},true);
        if(lod>=2){
            side(s*(w-.005),rear+.168,rear+.442,1.114,1.189,coal,blacktop);
            side(s*(w-.002),rear+.182,rear+.39,1.151,1.167,rail,steel);
            V p{x-1.337,s*(w-.017),1.447},q{x-1.316,s*1.132,1.543};
            rod(p,q,.043,coal,blacktop,4);
            if(lod==3)rod({rear+.099,s*(w-.019),1.213},{rear+.126,s*.962,2.104},.011,hubTone,steel,4);
        }
        // Swept headlamps wrap onto the wing and clear the air intake.
        auto corner=[&](double t,double depth){
            return V{x-.014-.04*t-.147*t*t, s*(.563+.404*t+depth),.803+.151*t};
        };
        V a=corner(0,0),b=corner(.52,0),c=corner(1.,.023);
        V u{-.019,0,.132},v{-.058,.006*s,.107};
        polygon(a,b,b+u,a+u,pale,lens);
        polygon(b,c,c+v,b+u,pale,lens);
        if(lod>=2){
            V low{0,0,-.044};
            polygon(a+low,b+low,b,a,rubber,blacktop);
            polygon(b+low,c+low,c,b,rubber,blacktop);
            polygon(corner(.742,0),c,c+v,corner(.742,0)+v,amber,lens);
            end(x-.011,s*.691,s*.88,.427,.509,ink);
            end(x-.008,s*.728,s*.826,.449,.488,pale,lens);
            V t{x-.799,s*(w+.008),.94};
            box(t,{.069,.011,.023},amber,lens);
        }
    }
    blindSpots(x-1.362,w,1.551,true);
    if(lod>=2)for(double s:{-1.,1.}){
        rod({x-.154,s*.651,1.091},{x-.869,s*.744,1.325},.006,tint(body,.612),paint,4);
        box({x-.122,s*.758,.577},{.083,.196,.072},tint(body,.753),paint);
        box({x-.046,s*.776,.576},{.023,.138,.048},ink,blacktop);
        if(lod==3)box({x-.026,s*.756,.578},{.012,.071,.025},pale,lens);
    }
    box({x-.074,0.,.355},{.079,.873,.096},rubber,blacktop,true);
    box({x-.013,0.,.467},{.027,.599,.096},coal,blacktop);
    box({x+.022,0.,.542},{.016,.254,.064},chalk,paint);
    auto face=[&](double l,double r,double a,double b,double extra){
        auto at=[&](double width,double z){return V{x+.022-(z-.674)*.335+extra,width,z};};
        polygon(at(-l,a),at(l,a),at(r,b),at(-r,b),ink,blacktop);
    };
    face(.416,.583,.632,1.016,.024);
    if(lod>=2){
        for(int k=0;k<4;k++){
            double z=.68+.092*k,width=.417+.039*k;
            double d=x+.054-(z-.674)*.335;
            end(d,-width,width,z,z+.022,k==3?tin:hubTone,steel);
        }
        if(lod==3)for(int k=-3;k<=3;k++)
            end(x+.039,k*.058-.017,k*.058+.017,.512,.577,bump,blacktop);
    }
    if(response){
        blueBar(x-1.997,2.247,.838);
        for(double s:{1.,-1.}){
            end(x+.003,s*.231,s*.429,.812,.887,s<0?beacon0:beacon1,lens);
            side(s*(w+.015),rear+.017,x-.935,.9,1.157,kelly);
            for(int i=0;i<3;i++){
                double start=rear+.053+i*.716;
                if(i!=2)side(s*(w+.024),start,start+.699,1.093,1.254,i==1?kelly:jacket);
                side(s*(w+.021),start,start+.698,.897,1.072,i==1?jacket:kelly);
            }
        }
    }
}

void ambulanceBody(const Chassis& spec,double c){
    double w=spec.w,a=spec.back;
    double line=.941;
    auto low=Rib{a,c,w,line,.084},edge=Rib{a,c,w,2.647,.084};
    skin(low,edge,body);
    skin(edge,{a+.071,c-.071,w-.058,2.752,.084},body,paint,true);
    skirts(spec,a+.041,c-.044,w,.467,line,body,1,1);
    end(a,w-.041,-w+.041,.491,line,body);
    safety(a+.073,c-.083,w+.018,.987,.724,6,false);
    blueBar(a+.257,2.691,.761);
    if(lod<1)return;
    box({(c+a)*.5,0.,.629},{(c-a)*.492,.689,.254},hubTone,blacktop);
    box({c-.96,0.,2.784},{.541,.468,.096},chalk);
    box({a+.126,0.,2.759},{.136,.926,.073},body);
    end(a-.014,-.024,.024,.611,2.704,ink);
    box({a-.11,0.,.391},{.171,w-.074,.084},rubber,blacktop,true);
    for(double s:{-.999,.999}){
        double y=s*(w+.025);
        end(a-.02,s*.151,s*.818,1.856,2.461,ink,blacktop);
        end(a-.024,s*.184,s*.793,1.886,2.428,glazing,glass);
        side(y,a+.279,a+1.46,1.887,2.48,ink,blacktop);
        side(y+.008*s,a+.309,a+1.424,1.918,2.449,glazing,glass);
        if(lod>=2){
            end(a-.032,s*.881,s*.97,1.849,2.413,rubber,blacktop);
            end(a-.038,s*.894,s*.958,1.926,2.14,cherry,lens);
            end(a-.038,s*.894,s*.958,2.148,2.227,amber,lens);
            end(a-.038,s*.894,s*.958,2.249,2.351,s<0.?beacon0:beacon1,lens);
            box({a-.067,s*.197,1.673},{.041,.136,.031},bump);
            end(a-.023,s*.061,s*.857,2.529,2.593,kelly);
            side(y,c-1.098,c-.201,1.923,2.465,kelly);
            for(double z:{.711,.785})side(y,a+.201,a+.926,z,z+.018,hubTone,blacktop);
            for(double u:{c-1.273,c-.143})side(y,u,u+.021,.593,2.537,hubTone,steel);
            side(y,c-1.15,c-.916,1.726,1.795,ink,blacktop);
            if(lod==3){
                box({c-.715,s*1.046,.441},{.518,.139,.041},rail,steel);
                for(int i=0;i<3;i++)side(y+.009*s,c-.883,c-.317-i*.081,
                                2.092+i*.067,2.129+i*.067,pale,paint);
            }
        }
    }
    for(double s:{-1.,1.}){
        for(int k=0;k<4;k++){
            double z=.78+k*.262;
            polygon({a-.047,.037*s,z},{a-.047,.938*s,z-.167},
                {a-.047,.938*s,z-.038},{a-.047,.037*s,z+.126},cherry);
        }
    }
    end(a-.055,-.246,.246,.728,.861,plate);
    if(lod>=2){
        upper(a+.718,c-1.704,-.637,.637,2.765,kelly);
        for(int j=0;j<5;j++)
            upper(c-1.255+j*.156,c-1.207+j*.156,-.382,.382,2.889,bump,blacktop);
    }
}
