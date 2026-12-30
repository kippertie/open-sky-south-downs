// Details that depend on how the vehicle was built. The fixed
// side glass on a forward-control camper and a separate wing on a
// utility truck have little in common with a modern monocoque.
inline void Car::quarterLights(double s){
    const bool camper=a.has(Forward),util=expedition(),round=a.has(Round);
    const P shell=camper?enamel:round?roofPaint():body;
    const P rubberEdge=round?ceramic:seal;
    const V view{0.,s,0.};
    const double length=nose-tail;
    auto surface=[&](double u,double t){return post(s,u,t);};
    // Contiguous side panels. Split each window across its curved
    // corners and run a seal through the same points as the aperture.
    double d=door(0.),e=door(1.);
    auto light=[&](double l,double r,double L,double R,int kind){
        double x=std::min({(r-l)*.129,(R-L)*.12,(util?.055:camper?.039:.034)/length});
        double p=round&&kind==0?.066:util&&kind==0?.148:camper?.101:.094;
        double q=util?.843:camper?.864:.896;
        double inset=.019/length;
        double corner=round?.071:util?.051:camper?.054:.037;
        double z=corner/std::max(.32,rv-edge);
        double radius=std::min(.139*(r-l),corner/length);
        int strips=fine()?5:1,columns=fine()?3:1;
        auto at=[&](double t,double h){return surface(mix(mix(l,L,h),mix(r,R,h),t),h);};
        panel(at,0.,0.,1.,p,columns,1,view,shell);
        panel(at,0.,q,1.,1.,columns,1,view,camper?enamel:round?roofPaint():shell);
        double u[]={p,p+z*.314,p+z,q-z,q-z*.314,q};
        double b[]={radius,radius*.197,0.,0.,radius*.197,radius};
        for(int i=0;i<strips;i++){
            int j=i==0&&!fine()?5:i+1;
            double h0=u[i],h1=u[j];
            double u0=mix(l,L,h0),u1=mix(l,L,h1),v0=mix(r,R,h0),v1=mix(r,R,h1);
            double x0=u0+x+b[i],x1=u1+x+b[j],y0=v0-x-b[i],y1=v1-x-b[j];
            auto piece=[&](double p,double t,double P0,double T,int n,P colour,float k=paint){
                ribbon(surface,p,h0,t,h0,T,h1,P0,h1,n,1,view,colour,k);
            };
            piece(u0,x0,u1,x1,1,shell);
            piece(y0,v0,y1,v1,1,shell);
            P tint=kind==2?glazing:privacy;
            if(fine()){
                piece(x0,x0+inset,x1,x1+inset,1,rubberEdge,blacktop);
                piece(y0-inset,y0,y1-inset,y1,1,rubberEdge,blacktop);
                bool surround=(i==0||i==4);
                piece(x0+inset,y0-inset,x1+inset,y1-inset,columns,surround?rubberEdge:tint,
                      surround?blacktop:glass);
            }else piece(x0,y0,x1,y1,1,tint,glass);
        }
        if(fine()&&((kind==2&&!round)||(kind==0&&util)||(kind==1&&camper))){
            auto bar=[&](double t,double h){return post(s,mix(mix(l,L,h),mix(r,R,h),t),h,.009);};
            double k=kind==2?.773:.522;
            double w=.012/length/(r-l);
            ribbon(bar,k-w,p,k+w,p,k+.048+w,q,k+.048-w,q,1,5,view,camper?tin:rubberEdge,steel);
        }
    };
    if((util&&!flatbed)||camper){
        double f=camper?.502:.472;
        // Keep the intermediate sliding pane nearly vertical.
        double split=mix(tail,nose,d*f);
        double y=std::clamp((split-rr)/(rf-rr),.187,e-.163);
        light(0.,d*f,0.,y,0);light(d*f,d,y,e,1);
    }else light(0.,d,0.,e,0);
    light(d,1.,e,1.,2);
    if(fine()){
        auto railLine=[&](double u,double t){return post(s,u,t,.006);};
        panel(railLine,0.,.004,1.,.04,10,1,view,util||round?rubberEdge:tin,steel);
        panel(railLine,0.,.956,1.,.996,10,1,view,camper?enamel:rail,steel);
    }
}

inline void Car::classicFront(){
    bool camper=a.has(Forward),util=expedition(),round=a.has(Round),bubble=a.has(Bubble);
    double height=belt(toe)-chine;
    auto face=[&](double y,double t,double depth){return endPanel(1.,y,t,depth);};
    auto slice=[&](double x,double z,double y,double h,double inset,P c,float m=paint,int n=4){
        auto f=[&](double u,double v){return face(u,v,inset);};
        panel(f,x,z,y,h,fine()?n:2,1,{1,0,0},c,m);
    };
    auto badge=[&](double x,double t,double rx,double rz,double depth,P c,float m){
        int n=fine()?14:7;
        V centre=face(x,t,depth+.006);
        auto point=[&](int i){
            return face(x+rx*std::cos(2.*M_PI*i/n),t+rz*std::sin(2.*M_PI*i/n),depth);
        };
        for(int i=0;i<n;++i)tri(centre,point(i),point(i+1),c,m);
    };
    if(camper){
        // Rear engine. The small intake below the screen is for cabin
        // air. Split the two colours at the actual window pressing.
        slice(-1.,.954,1.,1.,.009,enamel,paint,14);
        slice(-.552,.797,.552,.923,.012,slate,blacktop,7);
        if(fine()){
            for(int j=0;j<4;j++){
                double h=.796+.031*j;
                slice(-.549,h,.549,h+.012,.021,body,paint,6);
            }
            for(double s:{-1.,1.})slice(s*.072,.798,s*.085,.922,.024,body);
            badge(0.,.585,.095,.095*w/height,.023,aluminium,steel);
            badge(0.,.585,.064,.064*w/height,.033,pane,paint);
        }
    }else if(util){
        slice(-.553,.211,.553,.884,.021,coal,blacktop,6);
        slice(-.46,.847,.46,.916,.023,slate,blacktop);
        if(fine()){
            for(int i=0;i<8;i++){
                double t=.313+i*.067;
                slice(-.512,t,.512,t+.019,.034,bump,steel,6);
            }
            slice(-.497,.876,.497,.913,.032,rail,steel,6);
            slice(-.271,.732,-.146,.779,.045,P{38,67,48},steel);
        }
    }else if(round||bubble||swift){
        // A curved lower mouth or a chrome-trimmed upper inlet.
        double v=swift?.318:round?.611:.326;
        double width=swift?.632:round?.468:.5;
        double h=round?.173:swift?.193:.151;
        auto surround=[&](double inset,double depth,P c,float m){
            auto unit=[&](double x,double t){
                double u=x*2.-1.;
                double half=(1.-.283*std::pow(u,4.))*(h-inset);
                return face(u*(width-inset)*(.867+.133*t),v+(2.*t-1.)*half+.035*u*u,depth);
            };
            skin(unit,fine()?8:4,fine()?3:1,{1,0,0},c,m);
        };
        surround(-.026,.012,round?tin:slate,steel);
        surround(0.,.026,vent,blacktop);
        if(round){
            for(int k=0;k<4&&fine();k++)
                slice(-.382,.522+.058*k,.382,.537+.058*k,.036,rail,steel);
            slice(-.437,.13,.437,.301,.012,vent,blacktop);
        }else if(bubble){
            slice(-.381,.756,.381,.792,.017,rail,steel);
            badge(0,.764,.067,.072,.025,red,paint);
        }
    }else{
        slice(-.578,.416,.578,.874,.017,tin,steel,7);
        slice(-.544,.447,.544,.837,.025,vent,blacktop,7);
        if(fine()){
            for(int i=-8;i<=8;i++)slice(.061*i-.009,.465,.061*i+.009,.822,.037,rail,steel,1);
            slice(-.561,.646,.561,.677,.042,aluminium,steel,7);
        }
    }
    for(double s:{-1.,1.}){
        double x=s*(camper?.729:util?.706:swift?.692:round?.694:.733);
        double y=camper?.463:util?.576:round?.685:bubble?.718:.679;
        double radius=camper?.115:util?.099:round?.122:bubble?.108:swift?.097:.102;
        if(util){
            slice(s*.581,.309,s*.966,.866,.019,bump,blacktop,4);
            slice(s*.599,.334,s*.941,.836,.026,slate,blacktop,4);
        }
        // A recessed reflective bowl has a dark top, a bright lower
        // reflector and a small off-axis emitter. Build the rings on one
        // continuous lens so they do not become a stack of white discs.
        double base=util?.029:.004;
        double rx=radius/w*(swift?1.576:1.),rz=radius/height*(round?1.129:swift?.842:1.);
        auto lensPoint=[&](double angle,double extent,double t){
            double u=extent*std::cos(angle),v=extent*std::sin(angle);
            double sweep=swift?.24:round?.095:.021;
            return face(x+rx*(u+s*sweep*v),y+rz*(v+s*sweep*u),base+t);
        };
        auto bezel=[&](double a,double z,double b,double h,P c,float m,bool reflective=false){
            int steps=fine()?14:8;
            for(int j=0;j<steps;j++){
                double t=2*M_PI*j/steps,q=2*M_PI*(j+1)/steps;
                double shadow=.5-.5*std::sin((q+t)*.5);
                P paint=reflective?tint(c,.485+.563*shadow):c;
                V A=lensPoint(t,a,z),B=lensPoint(q,a,z),C=lensPoint(q,b,h),D=lensPoint(t,b,h);
                if(b<.001)tri(A,B,C,paint,m);
                else polygon(A,B,C,D,paint,m);
            }
        };
        bezel(1.115,0.,1.01,.016,util||round?coal:body,paint);
        bezel(1.01,.016,.847,.024,util?slate:tin,steel,true);
        bezel(.847,.024,0.,.034,pale,lens,true);
        if(fine()){
            if(round||bubble||swift){
                double shift=-s*.157;
                badge(x+rx*shift,y+.089*rz,rx*.522,rz*.512,base+.037,slate,glass);
                badge(x+rx*(shift-.074),y-.047*rz,rx*.314,rz*.28,base+.041,aluminium,glass);
            }else badge(x-s*.101*rx,y-.003,.194*rx,.217*rz,base+.039,pale,lens);
            if(camper){
                slice(s*.711,.796,s*.925,.907,.025,enamel,steel,4);
                slice(s*.736,.81,s*.917,.893,.036,amber,lens,4);
            }else if(util){
                badge(s*.874,.738,.046,.045*w/height,.037,amber,lens);
                badge(s*.874,.456,.044,.044*w/height,.035,pale,lens);
            }else if(!swift)badge(s*.774,.419,.054,.051*w/height,.031,amber,lens);
        }
    }
}


// Separate bumpers and over-riders, wing trims, sliding windows and
// steel hub caps. Work in actual distances from the existing pressed faces.
inline void Car::brightwork(){
    const bool camper=a.has(Forward),util=expedition(),round=a.has(Round);
    P enamelled=camper?enamel:util||round?rubber:tin;
    const float mat=camper?paint:util||round?blacktop:steel;
    for(double s:{-1.,1.}){
        double z=chine+(camper?.124:util?.167:round?.104:.136);
        double h=camper?.115:util?.164:round?.071:.085;
        double p=s>0.?toe:base;
        double H=belt(p)-chine;
        auto ring=[&](double u,double t){
            double width=2.*u-1.;
            V q=endPanel(s,width,(z+h*(t-.5)-chine)/H,.011);
            q.x+=s*((util?.081:camper?.064:.04)+.018*std::sin(M_PI*t));
            q.y+=width*.031;
            return q;
        };
        skin(ring,fine()?11:5,fine()?3:1,{s,0,0},enamelled,mat);
        if(!fine())continue;
        auto lip=[&](double u,double v){
            V p=ring(u,1.);
            return p-V{s*(util?.137:.103)*v,0.,.007*v};
        };
        skin(lip,11,1,{0.,0.,1.},enamelled,mat);
        for(double side:{-1.,1.}){
            auto f=ring(.5*side+.5,0.);
            V q=flank(side,p-s*.179,z-h*.5,.014);
            polygon(f,q,q+V{0.,0.,h},ring(.5*side+.5,1.),enamelled,mat);
            V mark=ring(.5+side*.284,.5);
            if(!util&&!round)box(mark,{.039,.022,h*.81},coal,blacktop);
        }
    }
    for(double s:{-1.,1.}){
        if((util||camper)&&fine()){
            auto off=[&](double x,double t){return flank(s,x,belt(x)+t,.018);};
            panel(off,base+.035,-.048,toe-.021,-.013,16,1,{0,s,0},util?pane:enamel,paint);
            if(util){
                auto line=[&](double t,double z){return flank(s,t,z,.027);};
                // Bolt-on door hinges and the external rain gutter.
                for(double x:{nose-.132,awning-.057}){
                    if(flatbed&&x<nose-.3)continue;
                    for(double z:{edge-.218,edge-.596})if(z>low(x,.068))
                        panel(line,x-.057,z,x+.031,z+.053,2,1,{0,s,0},rail,steel);
                }
                auto skylight=[&](double p,double y){return roofAt(p,y*s,.008);};
                if(!flatbed)panel(skylight,.038,.667,.401,.857,6,2,{0,0,1},privacy,glass);
            }else{
                // Air inlet above the engine and wheel arch.
                for(int j=0;j<8;j++){
                    double x=base+.152+j*.037;
                    panel(off,x,-.26,x+.017,-.09,1,2,{0,s,0},pane,blacktop);
                }
                auto hatch=[&](double u,double v){return endPanel(-1.,u,v,.021);};
                panel(hatch,-.638,.249,.638,.265,8,1,{-1,0,0},pane,blacktop);
                panel(hatch,-.631,.666,.631,.68,8,1,{-1,0,0},pane,blacktop);
            }
        }
        if(fine()&&(util||round)){
            // Tread plate / plastic flare follows the wing around the tyre.
            for(double x:{-ax,ax}){
                auto wing=[&](double t,double u){
                    double theta=M_PI*t;
                    double d=arch+.006+u*(util?.065:.038);
                    return flank(s,x+d*std::cos(theta),r+d*std::sin(theta),
                        .006+.022*(1.-u)+.011*std::sin(M_PI*u));
                };
                skin(wing,14,2,{0.,s,0.},rubber,blacktop);
            }
        }
        if(!round&&!util&&fine())for(double x:{-ax,ax}){
            double y=flank(1.,x,r).y-.012;
            ellipsoid({x,s*(y+.011),r},{r*.413,.039,r*.413},tin,steel,10,4);
            ellipsoid({x,s*(y+.049),r},{r*.084,.005,r*.084},rail,steel,6,3);
        }
    }
}

