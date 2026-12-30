#pragma once
// The refitted JM panel. Included in namespace cockpit after Part and Rigid.
// Local coordinates follow the flat panel in mm, positive right/up, positive
// depth noseward. The original cockpit photo was taken with the canopy up.
// The stowed assembly instead follows the sightlines in the flying footage.
inline P jm(double x,double z,double d=0){return face(.001*x,lxCentre+(.001*faceCos)*z,.001*d);}
constexpr P jmUp{0,.19*faceCos,faceCos},jmN{0,-faceCos,.19*faceCos};
inline P hub(int i){auto g=gauges[i];return face(g.x,g.z,-.004);}
inline void fascia(Part& p){
    // Knee arches close around a narrow Trig stalk. This is a continuous
    // shell with a turned lip and a rounded edge rather than a flat cutout.
    struct Row{double z,w;};
    constexpr Row rows[]={{92,99},{91,111},{89,119},{86,124},{83,126.6},{78,128.4},
        {70,129.5},{53,131},{20,134.6},{-7,136.4},{-15,136.2},{-22,135},{-29,132},
        {-35,128},{-46,119},{-61,105},{-78,88},{-92,74},{-104,64},{-113,58.7},
        {-122,56.2},{-130,55.8},{-166,53.5},{-219,50.5},{-235,49},{-261,44},
        {-269,43},{-273,41},{-275,36}};
    constexpr int end=sizeof(rows)/sizeof(*rows)-1;
    auto skin=[](double x,double z){
        // Rough-surfaced charcoal paint. AO from the instruments is baked
        // once into the atlas in these same panel coordinates.
        return Part::tex(jm(x,z),twill.x+twill.w*(x+147)/294,twill.y+twill.h*(z+280)/380,
             rgb(0x42454c)*(.86+.16*x/140+.11*std::clamp((z+260)/220.,0.,1.)));
    };
    for(int i=0;i<end;i++){
        Row a=rows[i],b=rows[i+1];
        p.quad(skin(-a.w,a.z),skin(-b.w,b.z),skin(b.w,b.z),skin(a.w,a.z));
    }
    // Straight lip, shoulder roll and dorsal fairing. The lower shell returns into
    // the footwell. Its top follows the canopy right up to the front seal.
    struct Station{double d,scale,lift,dome,drop;int c;};
    constexpr Station st[]={{0,1,0,0,0,0x1c2027},{-1,1.021,2,0,0,0x292d31},
        {-8,1.052,4,0,0,0x151920},{-21,1.074,6,0,0,0x1c2027},
        {-31,1.081,8,0,0,0x282d33},{-33,1.080,9.4,0,0,0x565b60},
        {-32,1.084,10,0,0,0x676969},{-30,1.088,11,0,0,0x55575a},
        {-22,1.086,11.5,2,0,0x4f5154},{1,1.073,10,10,0,0x504f51},
        {38,1.013,6,20,0,0x484749},{76,.955,3,31,0,0x4b4a4c},
        {102,.884,2,33,0,0x525153},{135,.829,1,37,0,0x4e4c4b},
        {160,.78,0,37,4,0x424345},{195,.73,-2,30,11,0x3b4046},
        {230,.69,-3,25,21,0x333841},{278,.65,-5,15,45,0x232a34},
        {318,.6,-8,4,75,0x17202b},{349,.54,-11,2,102,0x111823}};
    constexpr int last=sizeof(st)/sizeof(*st)-1;
    auto inner=[&](int k,int line,double t){
        auto a=st[k];auto r=rows[line];
        double u=r.w*t/136, shoulder=std::clamp((r.z+58)/147.,0.,1.);
        double f=std::clamp((r.z+130)/210.,0.,1.);
        double w=1+(a.scale-1)*(.35+.65*f);
        double z=r.z+(a.lift-6*u*u*(k?1:0))*shoulder+a.dome*std::sqrt(std::max(0.,1-t*t))*shoulder*shoulder;
        double d=a.d*(a.d<0?.05+f*(.95-.39*u*u):1.);
        P v=jm(r.w*t*w,z-a.drop*f,d);
        // The stalk has a deeper return below the panel.
        v.y+=.017*std::clamp((-r.z-233)/45.,0.,1.)*std::min(1.,k/3.);
        return v;
    };
    // The old instrument case ended behind the compass. The upper
    // moulding bridges it to the windscreen. Sample the same seal as
    // canopyFrame (16 sectors from centre to each shoulder), fitting a
    // tangent at both ends without moving the instrument face or pedals.
    constexpr int start=10;
    auto deck=[&](int k,double t){
        const double theta=t*pi/3.;
        const double y=shell18::frontCut(theta)-.001;
        P back=inner(start,0,t),lip=canopy(y,theta,.004);
        P slope=(canopy(y,theta,.004)-canopy(y-.002,theta,.004))*500.;
        P lead=back-inner(start-1,0,t);
        double u=(k-start)/double(last-start),v=1.-u;
        double span=lip.y-back.y;
        P a=back+lead*(.27*span/lead.y),b=lip-slope*(.33*span);
        return back*(v*v*v)+a*(3*v*v*u)+b*(3*v*u*u)+lip*(u*u*u);
    };
    auto shell=[&](int k,int line,double t){
        P v=inner(k,line,t);
        if(k<=start)return v;
        // Carry the shoulders out to the sill. Ease the extra width and
        // length to zero down the sides ahead of the knee arches.
        if(line==0)return deck(k,t);
        double z=std::clamp((rows[line].z+96.)/188.,0.,1.);
        return v+(deck(k,t)-inner(k,0,t))*(z*z*(3.-2.*z));
    };
    auto satin=[&](int k){
        if(k<=start)return rgb(st[k].c);
        double u=(k-start)/double(last-start);
        return rgb(0x484749)*(1.-.17*u-.24*u*u*u*u);
    };
    for(int k=0;k<last;k++){
        for(int j=0;j<32;j++){
            double l=j/16.-1.,r=(j+1)/16.-1.;
            auto top=[&](int k,double t){
                P v=shell(k,0,t);
                double m=.91+.17*std::pow(1-t*t,2.)-.16*t+.072*std::sin(6.1*t);
                double h=std::max(0.,1-std::abs(t+.57)*6.);
                if(k>7)m+=.16*h*h;
                if(k>6){
                    // The owner's flight view shows catches of light on
                    // either shoulder outside the deeply shaded compass.
                    m+=.24*std::exp(-std::pow((t-.64)/.19,2.));
                    m+=.14*std::exp(-std::pow((t+.50)/.32,2.));
                }
                if(k>8)m*=1-.50*std::exp(-t*t*9.-.115*(k-11)*(k-11));
                return Part::solid(v,satin(k)*m);
            };
            p.quad(top(k,l),top(k,r),top(k+1,r),top(k+1,l));
        }
        for(double s:{-1.,1.}){
            for(int i=0;i<end;i++){
                double w=.58+.05*s+.21*std::clamp((rows[i].z+48)/136.,0.,1.);
                p.strip(shell(k,i,s),shell(k,i+1,s),shell(k+1,i+1,s),shell(k+1,i,s),
                        satin(k)*w,satin(k+1)*w);
            }
        }
        p.strip(shell(k,end,-1),shell(k,end,1),shell(k+1,end,1),shell(k+1,end,-1),seal,black);
    }
    for(int j=0;j<32;j++){
        double u=j/16.-1.,v=(j+1)/16.-1.;
        // Fan down to the straight closing bulkhead from the curved rim.
        auto lower=[&](double t){
            double f=.5+.5*t;
            return shell(last,1,-1)*(1.-f)+shell(last,1,1)*f;
        };
        p.plate(shell(last,0,u),shell(last,0,v),lower(v),lower(u),seal);
    }
    for(int i=1;i<end;i++)p.plate(shell(last,i,-1),shell(last,i,1),shell(last,i+1,1),shell(last,i+1,-1),seal);
    // Hinge bracket and central post behind the breaker panel.
    p.rod(jm(0,-256,28),jm(0,-356,69),.011,rgb(0x303437),12);
    p.rod(jm(0,-277,38),jm(0,-320,55),.013,nylon,12);
    for(double s:{-1.,1.}){
        p.rod(jm(0,-276,34),jm(86*s,-276,34),.007,black,10);
        p.rod(jm(68*s,-276,34),jm(44*s,-312,135),.005,alloy,10);
        p.rod(jm(125*s,13,18),jm(146*s,13,18),.009,seal,12);
        p.rod(jm(146*s,13,18),jm(150*s,13,18),.010,nylon,16);
    }
}
inline void jmLabel(Part& p,double x,double z,double w,double h,double d,Rect r,P tint=white){
    p.label(jm(x-w/2,z-h/2,d),jm(x+w/2,z-h/2,d),
            jm(x+w/2,z+h/2,d),jm(x-w/2,z+h/2,d),r,tint);
}
inline void jmBox(Part& p,double x,double z,double w,double h,double from,double to,double radius,P tone,int n=3){
    // Rounded injection moulding with a small highlight on the edge.
    double bevel=std::min({.85,(from-to)*.36,radius*.6});
    auto pt=[&](int i,double inset,double d){
        int k=(i/(n+1))%4;double a=(k+(i%(n+1))/double(n))*(pi*.5);
        return jm(x+(k==0||k==3?1:-1)*(w*.5-radius)+(radius-inset)*cos(a),
                  z+(k<2?1:-1)*(h*.5-radius)+(radius-inset)*sin(a),d);
    };
    for(int i=0;i<4*(n+1);++i){
        double v=.76+.33*sin((i+.5)*pi*.5/(n+1));
        P a=pt(i,0,to+bevel),b=pt(i+1,0,to+bevel),u=pt(i,bevel,to),v1=pt(i+1,bevel,to);
        p.strip(pt(i,0,from),pt(i+1,0,from),b,a,tone*.39,tone*v);
        p.strip(a,b,v1,u,tone*(v*1.5)+P{.02,.02,.021},tone);
        p.tri(Part::solid(jm(x,z,to),tone),Part::solid(u,tone),Part::solid(v1,tone));
    }
}
inline void jmStud(Part& p,P q,double r,double phase){
    // Chemically blackened cross heads. The highlight stays on one side.
    p.rod(q,q+jmN*(r*.23),r*1.09,black,8,r,false);
    p.rod(q+jmN*(r*.23),q+jmN*(r*.47),r,rgb(0x323538),8,r*.79);
    P t=q+jmN*(r*.52);
    for(int k=0;k<2;k++){
        double a=phase+pi*.5*k;P u=(X*cos(a)+jmUp*sin(a))*(r*.65),v=jmN.cross(u)*.2;
        p.plate(t-u-v,t-u+v,t+u+v,t+u-v,black*.6);
    }
}
inline void instrument(Part& p,int id){
    Gauge g=gauges[id];
    auto pt=[&](double r,double a,double depth){return face(g.x+g.r*r*cos(a),g.z+faceCos*g.r*r*sin(a),depth);};
    constexpr double radius[]={1.,.985,.972,.956,.928,.911,.895,.887};
    constexpr double depth[]={-.0003,-.001,-.003,-.006,-.0066,-.0062,-.005,-.0016};
    constexpr int tone[]={0x151b20,0x080b0d,0x292d32,0x48494c,0x141a20,0x0a1015,0x3a4149,0x10171b};
    constexpr int seg=40;
    for(int j=0;j<seg;j++){
        double a=2*pi*j/seg,b=2*pi*(j+1)/seg;
        auto edge=[&](int k,double u){
            double ramp=sin(u+.45);
            P c=rgb(tone[k])*(.88+(k>5?-.59:.62)*ramp+.72*std::pow(std::max(0.,ramp),18.));
            return Part::solid(pt(radius[k],u,depth[k]),c);
        };
        for(int k=0;k<7;k++)p.quad(edge(k,a),edge(k,b),edge(k+1,b),edge(k+1,a));
        auto dial=[&](double t,double u){
            auto v=Part::tex(pt(.889*t,u,-.0017),dialX(id)+dialRadius(id)*t*cos(u),dialY(id)+dialRadius(id)*t*sin(u));
            v.kind=(id==1||id==3)?3.625f:3.75f;
            return v;
        };
        p.tri(dial(0,0),dial(1,a),dial(1,b));
    }
    for(double sx:{-1.,1.})for(double sz:{-1.,1.}){
        double t=21*g.x+4.5*sz+1.1*sx;
        double r=.0335/std::sqrt(2.);
        jmStud(p,face(g.x+sx*r,g.z+sz*r*faceCos,-.0003),.00335,t);
    }
    if(id==3||id==1)return;
    P at=hub(id),n=jmN;
    p.rod(at+Y*.003,at+n*.0038,.082*g.r,black,16);
    p.rod(at+n*.0038,at+n*.0046,.079*g.r,nylon,16,.06*g.r);
    p.rod(at+n*.0046,at+n*.0049,.055*g.r,black,16);
    p.rod(at+n*.0049,at+n*.0052,.021*g.r,alloy*.66,12);
}
inline void hand(Part& p,int id,bool shortHand=false){
    P at=hub(id),n=jmN,up=jmUp;
    double r=gauges[id].r,len=shortHand?.40:id==1?.774:.827;
    for(bool shadow:{true,false}){
        P a=at+n*(shadow?-.00177:shortHand?-.00028:.0016);
        auto v=[&](double x,double z){return a+X*(x*r)+up*(z*r);};
        P c=shadow?rgb(0x080b0d):id==1?rgb(0xf8fbff):shortHand?rgb(0xd4d7d0):rgb(0xfffef2);
        double b=shortHand?.071:.028;
        p.plate(v(-b,.01),v(b,.01),v(b*.62,len*.72),v(-b*.62,len*.72),c);
        p.tri(Part::solid(v(-b*.62,len*.72),c),Part::solid(v(b*.62,len*.72),c),Part::solid(v(0,len),c));
        if(!shortHand){
            p.plate(v(-.025,-.015),v(.025,-.015),v(.042,-.19),v(-.042,-.19),c*.87);
            p.plate(v(-.046,-.19),v(.046,-.19),v(.042,-.226),v(-.042,-.226),c*.78);
        }
    }
}
inline void jmKnob(Part& p,P a,double r,double h){
    P n=jmN;
    p.rod(a,a+n*(h*.19),r*1.11,black,14,r,false);
    p.rod(a+n*(h*.19),a+n*(h*.91),r,nylon,14,r*.94,false);
    for(int j=0;j<14;j++){
        double angle=j*pi/7;
        P d=(X*cos(angle)+jmUp*sin(angle))*(r*.965);
        P e=jmN.cross(d)*.075;
        p.plate(a+n*(h*.21)+d-e,a+n*(h*.93)+d-e,a+n*(h*.93)+d+e,a+n*(h*.21)+d+e,seal*.88);
    }
    p.rod(a+n*(h*.91),a+n*h,r*.94,rgb(0x44484c),14,r*.84);
}
// Pull-to-open panel ventilation. Keep the tube in the fixed housing
// and the whole spindle in the travelling part, including the printed cap.
constexpr double ventTravel=.026;
inline P ventSeat(){return jm(-110,100,-48.33);}
inline P ventCap(){return ventSeat()+jmN*.049;}
inline void fcuParts(Part& p){
    auto q=p.pivot;
    if(p.joint==fcuSwitch)
        p.rod(q,q+jmN*.009-jmUp*.0035,.00096,steel,8,.00145);
    else if(p.joint==fcuMain)
        p.rod(q,q+jmN*.006-jmUp*.0034,.00155,alloy,10,.0021);
    else if(p.joint==fcuCover){
        for(double side:{-1.,1.})
            jmBox(p,-37.9+side*7.2,-119.5,2.2,41.,-3.5,-12.,.6,rgb(0x9c252c));
        jmBox(p,-37.9,-119.5,16.4,40.,-11.8,-14.1,1.6,rgb(0xbd383d));
        jmBox(p,-37.9,-139,16.1,2.,-4.2,-14.4,.75,rgb(0x9f2428));
        jmBox(p,-37.9,-137,10.5,1.6,-14.1,-14.25,.45,rgb(0xf3d7be));
    }else{
        jmKnob(p,q,.0062,.011);
        P space=X*.00052,tip=q+jmN*.01123+jmUp*.0049;
        p.plate(tip-space,tip+space,tip+space-jmUp*.003,tip-space-jmUp*.003,rgb(0xf4edcd));
    }
}
inline void avionics(Part& p){
    auto label=[&](double x,double z,double w,double h,double d,Rect r){jmLabel(p,x,z,w,h,d,r);};
    for(int i=0;i<4;i++)instrument(p,i);
    jmKnob(p,jm(69,-24,-4),.0056,.013);
    // Recessed display glass, four rotary encoders and eight softkeys.
    jmBox(p,0,0,113.5,180.7,1,-4,9,rgb(0x101519),5);
    jmBox(p,0,0,111.5,179.1,-3.9,-9,8.2,rgb(0x2b2e33),5);
    jmBox(p,0,0,95.9,154.5,-8,-9.75,3,rgb(0x0a0d12));
    jmBox(p,0,0,92.5,152,-9.2,-10,2.1,rgb(0x070a0b));
    auto screenStart=p.mesh.size();
    label(0,0,90,149,-10.26,nav);
    for(auto i=screenStart;i<p.mesh.size();i++)p.mesh[i].kind=3.5f;
    label(-51.5,0,5.8,32,-9.17,legendLX);
    jmBox(p,51.2,4,2.9,27,-8.9,-9.6,1.2,black);
    for(double s:{-1.,1.}){
        for(double r:{-1.,1.}){
            jmKnob(p,jm(s*43,84*r,-8.3),.00465,.0105);
            jmStud(p,jm(s*53.5,r*87.35,-3.0),.0020,s+1.45*r);
        }
        for(int j=0;j<4;j++){
            double x=17.3*(j-1.5);
            jmBox(p,x,83*s,11.6,4.8,-8.9,-10.7,1.9,black,1);
            jmBox(p,x,83*s,10.8,4.1,-10.6,-11.2,1.75,nylon*.80,1);
        }
    }
    // The bezel stays fixed. Its small toggle and encoder move independently.
    p.rod(jm(-81,17,-3.9),jm(-81,17,-6.3),.0031,alloy,8);
    // Four small black buttons recessed to the right of the V8 glass.
    for(int j=0;j<3;j++){
        double z=55.2+12*(j-1);
        jmBox(p,j==1?110:107.5,z,7.5,9.3,-1.9,-4.2,2,seal,1);
    }
    label(90.4,-41,34.5,9.6,-.46,badge);
    label(-95.5,-44.1,25.5,5.8,-.48,fireSign);
    label(-71.2,-44.0,20.8,8.6,-.48,testSign);
    auto lamp=[&](double x,double z,bool button){
        P q=jm(x,z,-.3);double r=button?.0041:.0062;
        p.rod(q,q+jmN*.0033,r*1.22,button?steel:black,button?6:14,r*1.07);
        p.rod(q+jmN*.0033,q+jmN*.004,r,button?alloy:nylon,12,r*.82);
        p.rod(q+jmN*.004,q+jmN*.007,r*.81,button?rgb(0xda3332):rgb(0x741015),14,r*.60);
        p.rod(q+jmN*.007,q+jmN*.0075,r*.61,button?rgb(0xcd4542):rgb(0x9a1724),14,r*.48);
        P t=q+jmN*.00755+jmUp*(r*.22)-X*(r*.12);
        p.rod(t,t+jmN*.00014,r*.125,rgb(0xf2a59d),7);
    };
    lamp(-92.4,-53.6,false);lamp(-71.2,-53,true);
    P main=jm(72.9,-61,-1.1);
    p.rod(main+Y*.003,main+jmN*.003,.0076,steel,6);
    p.rod(main+jmN*.003,main+jmN*.004,.0055,alloy,12,.004);
    p.rod(main+jmN*.004,main+jmN*.006,.004,nylon,12,.003);
    p.rod(main+jmN*.006,main+jmN*.018+jmUp*.006,.0016,steel,8,.00215);
    label(72.9,-51,10,4.4,-.46,onSign);
    label(72.9,-74.5,18,9.2,-.46,mainSign);
    // The guarded FES power switch sits to the left of the radio.
    jmBox(p,-37.9,-119.5,18.5,43,.5,-3.6,2.6,black);
    p.rod(jm(-37.9,-121,-3.4),jm(-37.9,-121,-6),.0054,steel,6,.0045);
    for(double r:{-1.,1.})p.rod(jm(-37.9+8*r,-101,-5),jm(-37.9+9.5*r,-101,-5),.0023,nylon,8);
    label(-37.9,-150,17.5,9.7,-.4,powerSign);
    for(int i=0;i<2;i++){
        double x=i?9.1:9.0,z=i?-172.1:-120.6;
        jmBox(p,x,z,59,43,.5,-4.0,10,black);
        jmBox(p,x,z,57.6,41.8,-3.7,-7.2,9.6,rgb(0x272a30));
        label(x,z,53,34.4,-7.45,i?xpdr:vhf);
        for(double sx:{-1.,1.}){
            for(double sy:{-1.,1.})
                jmStud(p,jm(x+27.6*sx,z+18*sy,-.2),.0025,sx*sy+.25);
            double w=x+sx*17.25;
            jmKnob(p,jm(w,z-10,-7.5),.0064,sx>0?.013:.0097);
            P q=jm(w,z-10,-7.5)+jmN*(sx>0?.0132:.0099);
            P dir=jmUp*.0035-X*.0012;
            p.plate(q+dir*.5-X*.0004,q+dir*.5+X*.0004,q+dir*1.32+X*.0004,q+dir*1.32-X*.0004,white);
        }
    }
    label(-2,-204.2,89.4,7.7,-.4,breaker);
    constexpr double bx[]={-35.9,-13.3,9.3,31.8},bz[]={-213.8,-213.6,-213.5,-213.3};
    for(int j=0;j<4;j++){
        P a=jm(bx[j],bz[j],-.4);
        p.rod(a,a+jmN*.002,.0075,rgb(0xbcb295),6);
        p.rod(a+jmN*.002,a+jmN*.008,.0064,black,12);
        p.rod(a+jmN*.008,a+jmN*.010,.0057,nylon,14,.0054);
        Rect r=ampSign;r.w*=.25;r.x+=r.w*j;
        label(bx[j],bz[j]+2.,6.9,7.1,-10.8,r);
    }
    label(0,-249,75,22,-.65,dataCard);
    p.rod(jm(31,-267,-1),jm(31,-267,-10),.0055,rgb(0xbaac6e),6,.0048);
    p.rod(jm(31,-267,-10),jm(31,-267,-21),.003,alloy,12,.00255);
    // Short rail and red jettison handle straddling the screen.
    for(double s:{-1.,1.}){
        p.rod(jm(53*s,92,1),jm(53*s,99,-34),.0038,nylon,8);
        p.rod(jm(55*s,95,-33),jm(55*s,107,-33),.0031,black,8);
    }
    jmBox(p,0,101.5,117.5,23,-22,-36,4.5,rgb(0x321b20));
    jmBox(p,0,101.5,115.5,21.5,-35.8,-40.5,3.6,rgb(0xc22b33));
    label(0,101.5,111.6,17.5,-40.76,canopySign);
    // Compass pod on its saddle. Its apparent height is a particularly
    // sensitive sightline in the forward cockpit clips.
    jmBox(p,0,117,57,8,99,46,2.1,seal);
    jmBox(p,0,145,54.5,53,102,47,8.3,rgb(0x292c31),5);
    P c=jm(0,145,47);
    p.rod(c,c+jmN*.003,.0242,black,36,.023);
    p.rod(c+jmN*.003,c+jmN*.004,.0228,nylon,36,.0217);
    p.rod(c+jmN*.004,c+jmN*.005,.0217,seal*.65,36,.020);
    label(0,146,33,15.5,41.4,compass);
    for(double s:{-1.,1.})for(double t:{-1.,1.})jmStud(p,jm(s*21.8,145+t*19.6,46.4),.0021,1.1*s+.43*t);
    // Starboard device housing, port ventilation control and short aerial.
    jmBox(p,84,105,31,13,23,-9,3,rgb(0x25292f));
    p.rod(jm(-106,98,35),jm(-110,100,-42),.0048,nylon,14,.0059);
    p.rod(ventSeat()-jmN*.015,ventSeat(),.0074,nylon,18,.0079);
    p.rod(ventSeat(),ventSeat()+jmN*.001,.0066,steel,18);
    p.rod(ventSeat()+jmN*.001,ventSeat()+jmN*.002,.0045,seal,18);
    p.rod(jm(-111,90,54),jm(-111,117,54),.0039,seal,12,.0028);
    p.rod(jm(-111,117,54),jm(-111,134,54),.0025,steel,8);
    p.rod(jm(-111,134,54),jm(-111,140,54),.0032,seal,8);
}
inline void freshAirControl(Part& p){
    P cap=ventCap(),vent=cap+jmN*.0035;
    p.rod(ventSeat()-jmN*(ventTravel+.003),cap-jmN*.016,.00275,steel,16);
    p.rod(cap-jmN*.017,cap-jmN*.003,.0056,nylon,18,.0065);
    p.rod(cap-jmN*.004,cap,.0077,black,24,.0136,false);
    p.rod(cap,cap+jmN*.0026,.0136,nylon,24,.0136,false);
    p.rod(cap+jmN*.0026,vent-jmN*.00015,.0136,steel,24,.0125);
    for(int i=0;i<24;i++){
        auto sample=[&](double a,double f){
            double u=cos(a)*f,v=sin(a)*f;
            return Part::tex(vent+X*(.0122*u)+jmUp*(.0122*v),ventRose.x+ventRose.w*.5*(1+u),ventRose.y+ventRose.h*.5*(1+v));
        };
        p.tri(sample(0,0),sample(i*pi/12,1),sample((i+1)*pi/12,1));
    }
}
