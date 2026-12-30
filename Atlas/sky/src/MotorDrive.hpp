// The motor fills the cradle below the tank. Keep room for the
// header pipes and for the front wheel as the fork compresses.
inline void Pair::driveCase(double width,V pivot,V neck){
    int n=quality(4,5,4,8);
    bool classic=type==Classic,small=type==Commuter;
    double r=small?.095:classic?.132:.156;
    double z=a.saddleZ;
    mould({{-.316,.477,width*.541,.096},{-.197,.464,width*.887,.174},{-.058,.467,width,.183},
           {.134,.488,width,.192},{.226,.562,width*.819,.132}},classic?rail:bump,steel,n,0.,.719);
    mould({{-.066,.638,width*.816,.128},{.088,.652,width*.91,.167},
           {.209,.669,width*.89,.15},{.254,.706,width*.76,.104}},classic?tin:hub,steel,n,0.,.49);
    mould({{-.51,z-.123,.088,.055},{-.311,z-.144,.139,.127},
           {-.108,z-.157,.161,.14},{.029,z-.139,.139,.087}},lining,blacktop,n,0.,.669);
    if(lod<3)return;
    // Ribbed sump and lower drive case, cylinder fins on the exposed
    // twins, a front cooler and a short compression spring under the seat.
    box({-.057,0.,.311},{.144,r*.797,.052},hub,steel,true);
    if(!classic){
        V top{.336,0.,.815},base{.274,0.,.611};
        for(double s:{-1.,1.})link(top+V{0,s*r,0},base+V{0,s*r,0},.017,hub);
        polygon(base+V{0,-r,0},base+V{0,r,0},top+V{0,r,0},top+V{0,-r,0},bump,steel);
        if(lod==3)for(int k=0;k<6;k++){
            V v=axisMix(top,base,(k+.5)/6)+V{.006,0.,0.};
            link(v-V{0.,r,0.},v+V{0.,r,0.},.005,hub,steel,3);
        }
    }
    for(double s:{-1.,1.}){
        V centre{.052,s*.01,.421};
        V face=centre+V{0,s*(width+.015),0};
        rod(centre+V{0,s*width*.71,0},face,r*.82,classic?tin:hub,steel,n,true);
        if(lod==3){
            rod(face,face+V{0,s*.011,0},r*.55,bump,steel,n,true);
            V gear{-.167,s*width*.69,.424};
            rod(gear,gear+V{0,s*.062,0},r*.63,hub,steel,7,true);
            if(!classic)for(int k=0;k<3;k++){
                V start{.128,s*.91*width,.583+k*.04};
                link(start,start+V{.069,0.,.007},.008,rim,steel,3);
            }
        }
        if(classic||type==Tourer){
            for(int i=0;i<(lod==3?6:3);i++){
                double level=.59+.023*i;
                box({.14,s*width*.802,level},{.092,.066,.006},tin,steel);
            }
        }
        if(!classic&&!small){
            V low=pivot+V{-.139,.096*s,-.046};
            V high{-.232,.103*s,z-.079};
            link(low,high,.028,rim);
            link(axisMix(low,high,.18),axisMix(low,high,.8),.043,red);
            if(lod==3)for(int k=0;k<5;k++){
                double t=.2+.125*k;
                link(axisMix(low,high,t),axisMix(low,high,t+.054),.047,bump,steel,6);
            }
        }
        V upper{-.403,.106*s,z-.085};
        link(upper,pivot+V{-.034,.142*s,.031},.027,hub);
        if(lod==3)link(upper,{-0.345,.188*s,.533},.014,rim);
        if(type!=Sports)link(neck,neck+V{.023,.111*s,.03},.042,hub,blacktop);
    }
}

inline void Pair::bodykit(double w,double base,double tip){
    const bool sport=type==Sports;
    const bool tall=type==Adventure;
    for(double s:{-1.,1.}){
        // Fairings taper back to the tank and wrap both shoulders of the
        // cooler. Keep a wheel-shaped cut behind the front tyre.
        V a{-.043,.164*s,sport?.538:tall?.768:.677},b{.161,.208*s,sport?.375:tall?.698:.461},
          c{.334,.215*s,sport?.446:tall?.753:.587},d{.403,.227*s,.694},
          e{.572,w*s,base+.019},f{.21,(w-.026)*s,base+.005};
        V corner{.189,(w+.004)*s,base-.177};
        V nose{tip-.065,.14*s,base-.004};
        polygon(a,b,corner,f,body);
        polygon(b,c,d,corner,tint(body,.93));
        polygon(corner,d,e,f,body);
        polygon(d,nose,e,corner,body);
        if(lod>=2){
            auto lip=V{0,s*.009,0};
            V lower=axisMix(b,c,.592),upper=axisMix(corner,e,.491);
            polygon(axisMix(corner,b,.19)+lip,lower+lip,axisMix(c,d,.65)+lip,upper+lip,lining,blacktop);
            link(corner+lip,axisMix(f,e,.631)+lip,.014,pale,paint,4);
            if(lod==3){
                link(a,corner,.009,rim,steel,4);
                link(upper+lip,lower+lip,.012,hub,steel,4);
            }
        }
    }
    if(sport||type==Tourer){
        mould({{-.27,.28,.105,.048},{-.169,.32,.176,.111},{.173,.344,.191,.147},
               {.289,.381,.152,.133},{.324,.445,.119,.068}},sport?body:lining,paint,lod==1?4:7,0.,.613);
    }
}
