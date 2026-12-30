// Distinct commercial bodies. Lengths reference the same underframe
// and the tyres used for the fitted road plane.
void serviceTanks(const Chassis& spec){
    if(lod<1)return;
    double start=spec.wheel[spec.count>2?spec.count-2:1].x+.74;
    double end=spec.wheel[spec.count==4?1:0].x-.79;
    if(end-start<.34)return;
    for(double s:{-1.,1.}){
        double x=.5*(start+end),y=spec.w-.203;
        double len=(end-start)*.46;
        if(s<0.){
            auto colour=lod>=2?rail:hubTone;
            mould({{x-len,.757,.176,.242},{x-len+.074,.755,.218,.328},
                {x+len-.092,.755,.216,.328},{x+len,.756,.164,.251}},colour,steel,lod==3?8:4,y*s,.433);
            if(lod==3){
                for(double v:{-.637,.637})box({x+v*len,-y,.756},{.032,.228,.334},hubTone,steel);
                V q{x+.157,-y-.116,1.057};
                rod(q,q+V{0.,0.,.052},.066,coal,blacktop,7,true);
            }
        }else{
            box({x,s*y,.76},{len,.167,.284},bump,blacktop);
            for(double z:{.537,.838})box({x,s*(y+.181),z},{len,.026,.051},tin,steel);
            if(lod==3){
                for(double v:{-.779,.779})box({x+v*len,y+.151,.751},{.04,.046,.332},rail,steel);
                side(y+.218,x-.075,x+.075,.817,.852,amber,lens);
            }
        }
    }
}
void stoneBed(const Chassis& spec){
    double aft=spec.back+.121,front=spec.front-2.642,w=spec.w-.053;
    double z=2.834;
    // The bed tapers to its hinge at the rear. Recess the aggregate
    // behind the top rails, with a low asymmetric heap above them.
    Rib floor{aft+.05,front,w-.173,1.229,.066},railTop{aft,front,w,z,.057};
    skin(floor,railTop,band);
    if(lod<1)cap(railTop,P{149,140,124});
    else{
        double a=aft+.045,b=front-.047,h=w-.044;
        P stone{146,137,122};
        V backRidge{aft+1.849,.072,z+.043},peak{front-2.649,-.093,z+.179};
        tri({a,-h,z-.003},{a,h,z-.003},backRidge,tint(stone,.907));
        tri({b,h,z-.003},{b,-h,z-.003},peak,tint(stone,.88));
        for(double s:{1.,-1.}){
            V c1{a,s*h,z-.005},c2{b,s*h,z-.005},d{a+(b-a)*.538,s*h*.655,z+.026};
            tri(c1,d,backRidge,stone);
            tri(backRidge,d,peak,tint(stone,.954));
            tri(c1,c2,d,tint(stone,.886));
            tri(c2,peak,d,tint(stone,1.04));
            box({.5*(aft+front),s*w,z},{(front-aft)*.5,.046,.064},pane);
            if(lod>=2)for(int j=0;j<6;j++){
                double x=aft+.24+(front-aft-.474)*j/5;
                double y=w-.168;
                polygon({x-.045,s*y,1.234},{x+.044,s*y,1.234},
                        {x+.065,s*(w+.031),z},{x-.064,s*(w+.031),z},pane);
            }
        }
    }
    box({front,0.,2.294},{.066,w,1.074},band);
    box({front+.278,0.,3.343},{.344,w,.062},band,paint,true);
    if(lod>=2){
        for(double sy:{-1.,1.}){
            V p{aft-.027,sy*.727,1.358};
            rod(p,p+V{-.025,0,1.35},.046,pane,paint,4);
            box({aft-.026,sy*.532,1.368},{.101,.089,.13},rail,steel);
        }
        box({aft-.042,0,2.173},{.033,.846,.044},tint(band,.87));
    }
}
void mixer(const Chassis& spec){
    V origin{1.696,0,1.911},top{-3.889,0,3.047};
    V axis=(top-origin).unit(),across{0.,1.,0.},vertical=across.cross(axis);
    auto at=[&](double t){return origin+(top-origin)*t;};
    int n=quality(6,9,12,18);
    auto sleeve=[&](double a,double ra,double b,double rb,P col){
        taper(at(a),at(b),ra,rb,col,paint,n);
    };
    sleeve(0.,.232,.083,.731,hubTone);
    sleeve(.083,.731,.296,1.138,band);
    sleeve(.296,1.138,.539,1.138,pale);
    sleeve(.539,1.138,.782,.838,band);
    sleeve(.782,.838,.969,.485,pale);
    sleeve(.969,.485,1.,.49,rail);
    if(lod>0){
        sleeve(.841,.741,.86,.706,hubTone);
        sleeve(.186,.939,.204,.967,tint(band,.696));
        rod(top,top+axis*.012,.436,bump,steel,8,true);
    }
    box({1.843,0,1.557},{.292,.69,.437},pane);
    box({-3.347,0,1.254},{.419,1.077,.117},bump,steel);
    for(double s:{1.,-1.}){
        V base{-3.465,s*.909,1.341};
        V roller=at(.84)+vertical*(-.638)+across*(s*.442);
        rod(base,roller,.137,pane,steel,lod==3?6:4);
        if(lod>=2)rod(roller-axis*.126,roller+axis*.113,.165,hubTone,steel,7,true);
    }
    if(!lod){
        taper({-4.154,0,2.911},{-4.196,0,3.76},.244,.539,tint(band,.836),paint,5,true,1.17);
        rod({-4.176,0.,2.784},{-4.634,.792,1.649},.167,hubTone,steel,4);
    }else{
        V neck{-4.176,0.,2.784},end{-4.634,.792,1.649};
        taper({-4.154,0,2.911},{-4.196,0,3.76},.244,.539,tint(band,.836),paint,8,true,1.17);
        rod(neck,end,.167,hubTone,steel,5);
        if(lod>=2){
            rod({1.872,-.916,2.586},{1.872,.916,2.586},.366,tin,steel,10,true);
            for(double y:{.656,1.057})rod({-4.349,y,1.013},{-3.949,y,3.323},.032,rail,steel,4);
            for(int k=0;k<8;k++){
                V v=V{-4.334,.644,1.107}+V{.048,0.,.276}*k;
                rod(v,v+V{0.,.436,0.},.022,tin,steel,4);
            }
            for(double s:{-1.,1.})
                rod({-3.446,s*.962,1.161},{-4.187,s*.487,3.437},.037,rail,steel,4);
        }
    }
}
void wasteBody(const Chassis& spec){
    double aft=spec.back,w=spec.w-.06;
    Rib low{aft+1.733,1.873,w-.046,1.097,.17},high{aft+.784,1.879,w,3.247,.155};
    skin(low,high,band);
    skin(high,{aft+.867,1.861,w-.14,3.536,.149},band,paint,true);
    // Sloping bin hoist, hopper and split tailboard.
    box({aft+.662,0,1.127},{.634,w-.092,.407},bump,blacktop);
    for(double s:{-1.,1.}){
        double y=w*s;
        polygon({aft,y,.864},{aft+1.818,y,1.045},{aft+.894,y,3.456},{aft+.113,y,2.425},body);
        if(!lod)continue;
        side((w+.027)*s,aft+1.754,1.593,1.594,3.077,tint(band,.94));
        side((w+.034)*s,aft+1.733,1.621,1.511,1.587,pale);
        box({aft+.033,.991*s,1.847},{.088,.12,.623},body);
        rod({aft+.076,.871*s,2.367},{aft+.84,.884*s,3.37},.109,body,paint,5);
        if(lod>=2){
            rod({aft+.471,y,2.591},{aft+1.158,y,1.205},.087,hubTone,steel,6);
            rod({aft+.937,y,1.668},{aft+1.21,y,1.084},.041,tin,steel,6);
            box({aft-.085,.898*s,.538},{.226,.254,.061},rubber,blacktop,true);
            rod({aft-.137,.993*s,.769},{aft-.167,.993*s,1.925},.022,gold,paint,4);
            box({aft+.838,.859*s,3.48},{.111,.13,.095},gold,lens);
        }
    }
    polygon({aft+.113,-w,2.425},{aft+.113,w,2.425},{aft+.894,w,3.456},{aft+.894,-w,3.456},body);
    if(lod>=1)for(double s:{-1.,1.}){
        box({aft+.075,.422*s,1.048},{.145,.391,.464},rubber,blacktop);
        box({aft-.011,.422*s,1.242},{.086,.332,.152},gold,paint);
    }
}
void merchantBed(double a,double b,double w,double z,bool crane){
    box({.5*(a+b),0,z},{(b-a)*.5,w,.105},band,paint,true);
    double end=b-.117;
    if(crane){
        end-=.886;
        V low{b-.533,.746,z+.192},pivot=low+V{0,0.,1.879};
        V knuckle{b-.614,-.957,z+2.047},hook{b-.397,.392,z+1.077};
        box({b-.556,0,z+.312},{.363,w,.214},bump,blacktop);
        for(auto t:{std::make_pair(low,pivot),std::make_pair(pivot,knuckle),std::make_pair(knuckle,hook)})
            rod(t.first,t.second,.179,red,paint,5,true);
        if(lod>1){
            rod(low+V{0,0.,.363},pivot+V{0.,-.886,0},.087,tin,steel,5);
            rod(knuckle,hook+V{.057,.323,0.},.042,hubTone,steel,4);
        }
    }
    bool small=w<1.06;
    int stacks=small?3:crane?4:8;
    double pitch=(end-a-.303)/stacks;
    for(double side:{1.,-1.}){
        auto x0=a+.103;
        box({(a+end)*.5,w*side,z+.363},{(end-a)*.5,.046,.331},band);
        for(int k=0;k<stacks;k++){
            double x=x0+pitch*(k+.5),y=(small?.456:.539)*side;
            double half=small?.424:.496;
            double h=(k%3?1.:.692)*(small?.51:crane?.742:.871);
            P clay=k%2?P{149,86,55}:P{157,146,121};
            box({x,y,z+h+.178},{pitch*.461,half,h},clay);
            if(lod==3){
                for(int n=1;n<4;n++){
                    double u=x+(n-2)*pitch*.258;
                    upper(u-.013,u+.013,y-half+.012,y+half-.012,z+h*2+.191,coal,blacktop);
                    this->side(y+(half+.009)*side,u-.013,u+.013,z+.48,z+2*h+.188,coal,blacktop);
                }
            }
            if(lod>=2){
                box({x-pitch*.485,(w+.042)*side,z+.42},{.029,.03,.31},tin,steel);
                upper(x-pitch*.474,x+pitch*.474,y-half-.026,y+half+.026,z+.137,tint(clay,.735));
            }
        }
    }
    box({a,0,z+.35},{.037,w,.34},band);
    double height=small?.688:.963;
    box({end,0,z+height},{.079,w,height},body);
}
