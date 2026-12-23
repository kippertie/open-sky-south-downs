#pragma once
// FES cabin, viewed from the normal seating position. The side shells are
// blue trimmed above the tapering grey consoles on this particular machine.
// The edge of the sill is shared with the exterior master sections.
inline void tub(Part& p){
    auto pointOnShell=[](double s,double y,int k){
        auto st=shell18::at(y);
        double w=st.halfWidth;
        double floor=-.693+.29*std::max(0.,y-.906);
        double drop=st.rim-floor;
        double x[]={1.,.95,.941,.93,.92,.91,.89,.80,.66,.47,0.};
        double z[]={0.,.05,.09,.16,.25,.48,.70,.83,.93,1.,1.};
        return P{s*w*x[k],y,st.rim-z[k]*drop};
    };
    constexpr int cloth[]={0x151921,0x0e1217,0x132844,0x213856,0x284564,0x324762,0x485162,0x333946,0x1b2331,0x131b25,0x262d36};
    constexpr int count=sizeof(shell18::canopy)/sizeof(shell18::canopy[0]);
    for(double s:{-1.,1.}){
        for(int j=0;j<count-1;j++){
            double a=shell18::canopy[j].x,b=shell18::canopy[j+1].x;
            auto shellAt=[&](double y,int k,double u){
                P pos=pointOnShell(s,y,k);
                double shade=.98+.09*s-.5*std::max(0.,y-.45);
                P color=rgb(cloth[k])*shade;
                if(k>=2&&k<=6){
                    return Part::tex(pos,denim.x+denim.w*u,denim.y+denim.h*(k-2)/4.,color*1.21);
                }
                return Part::solid(pos,color);
            };
            for(int k=0;k<10;k++){
                if(k>=2 && k<6)p.quad(shellAt(a,k,.01),shellAt(b,k,.99),shellAt(b,k+1,.99),shellAt(a,k+1,.01));
                else p.strip(pointOnShell(s,a,k),pointOnShell(s,b,k),pointOnShell(s,b,k+1),
                             pointOnShell(s,a,k+1),rgb(cloth[k])*.87,rgb(cloth[k+1])*.87);
            }
        }
        for(double y:{shell18::canopy[0].x,shell18::canopy[count-1].x}){
            for(int k=0;k<9;k++){
                P a=pointOnShell(s,y,k),b=pointOnShell(s,y,k+1);
                p.plate(a,b,b-X*b.x,a-X*a.x,black);
            }
        }
        // Smoothly radiused console returns to the floor at each end.
        // The black ballast controls sit on the right, trim on the left.
        constexpr double rows[]={-.235,-.176,-.095,.023,.114,.219,.287,.363,.444,.512,.565,.612,.69,.76};
        constexpr double x[]={.165,.172,.176,.180,.185,.19,.20,.218,.247,.262,.278,.285};
        constexpr double z[]={-.592,-.515,-.472,-.452,-.443,-.438,-.434,-.433,-.433,-.435,-.441,-.454};
        constexpr double l[]={.26,.41,.58,.65,.78,.86,.83,.76,.73,.66,.56,.36};
        auto deck=[&](int i,int j){
            double y=rows[i];
            double roll=std::max(0.,y-.57)+std::max(0.,-.136-y);
            double h=std::clamp(roll/.19,0.,1.);
            double w=x[j]-.019*h;
            double light=l[j]*(1.-.46*h)*(.93+.13*s);
            // A soft darkening beneath the rail and a highlight where
            // the gelcoat turns away from the open cockpit.
            return Part::solid({s*w,y,z[j]-.153*h*h},rgb(0x838e9e)*light,P{-.13*s,0,1}.unit());
        };
        for(int i=0;i<13;i++)for(int j=0;j<11;j++)p.quad(deck(i,j),deck(i+1,j),deck(i+1,j+1),deck(i,j+1));
        for(double y:{.085,.313,.556}){
            auto v=[&](double dz,int j){return P{s*x[j],y+dz,z[j]+.00035};};
            for(int j=1;j<11;j++){
                p.strip(v(-.0006,j),v(.0006,j),v(.0006,j+1),v(-.0006,j+1),nylon,seal);
            }
            p.screw({s*.201,y-.010,-.434},Z,Y+X*(y*3),.0035);
        }
        // Woven blue seat with twin edge piping, inboard pads and fitted
        // centre insert. The seams follow the seat around the column.
        auto pad=[&](double a,double y){
            double z=-.620+.046*std::pow(a,3)+std::max(0.,-.075-y)*.74+
                      .0027*cos(6*a)+.0026*cos(12*y);
            return P{s*(.18*a),y,z};
        };
        auto fabric=[&](double u,double v){
            return Part::tex(pad(u,v),denim.x+denim.w*(v+.335),denim.y+denim.h*u,
                             rgb(u<.66?0x416192:0x325383)*(.68+.42*u));
        };
        constexpr double ys[]={-.334,-.075,.06,.19,.226,.365,.505};
        for(int i=0;i<10;i++){
            double u=i/10.,v=(i+1)/10.;
            for(int j=0;j<6;j++){
                double a=ys[j],b=ys[j+1];
                p.quad(fabric(u,a),fabric(u,b),fabric(v,b),fabric(v,a));
                if(j==2||j==4)p.rod(pad(u,a),pad(v,a),.0013,rgb(0x253951),5,-1,false);
            }
        }
        for(double x:{.59,.62,.956})for(int j=0;j<6;j++){
            P a=pad(x,ys[j]),b=pad(x,ys[j+1]);
            p.rod(a,b,x>.9?.0024:.00075,x>.9?seal:rgb(0x768fab),5,-1,false);
        }
    }
    p.box({-.071,.270,-.67},{.142,.39,.052},rgb(0x333b42));
    p.box({-.061,.297,-.620},{.122,.15,.026},rgb(0x345278));
    // The centre adjuster and moving foot controls are in PilotLegs.
    headrest(p);
}

inline void pocket(Part& p,double s){
    // The liner and loose map pocket have distinct depths. The top seam
    // puckers around the elastic and is turned under at the ends.
    auto side=[&](double t,double v){
        double y=-.134+.409*t;
        double z=-.43+.086*v+.044*std::max(0.,.8-t)*v-.016*sin(t*pi)*v;
        double x=.278-.012*t-.018*sin(pi*t)*sin(pi*v*.66)+(.0017*sin(59*t)+.0011*sin(104*t+.83*v))*v;
        return P{s*x,y,z};
    };
    for(int i=0;i<36;i++){
        double u=i/36.,v=(i+1)/36.;
        auto tex=[&](double t,double h){
            P col=rgb(0x375a83)*(.88+.21*sin(59*t+.76*h)+.12*sin(106*t-.57*h)+.08*h);
            return Part::tex(side(t,h),canvas.x+t*canvas.w,canvas.y+h*canvas.h,col);
        };
        for(int j=0;j<4;j++)p.quad(tex(u,j*.25),tex(v,j*.25),tex(v,j*.25+.25),tex(u,j*.25+.25));
        P a=side(u,1),b=side(v,1);
        p.strip(a,b,b+X*(s*.030),a+X*(s*.030),rgb(0x0c192f),black);
        p.rod(a,b,.0022,rgb(0x4b668e),5,-1,false);
        for(int j=0;j<2;j++){
            P delta=b-a;
            P c=a+delta*(j/2.)-Z*.005-X*(s*.0019),d=c+delta*.31;
            p.strip(c,d,d+Z*.00065,c+Z*.00065,rgb(0x8293aa),rgb(0x63799b));
        }
    }
    for(double t:{0.,1.}){
        P a=side(t,0),b=side(t,1);
        p.strip(a,b,b+X*(s*.024),a+X*(s*.024),rgb(0x324f80),seal);
        p.rod(a,b,.0019,seal,5);
        p.screw(b-Z*.011,X*(-s),Y-Z*.55,.0032);
    }
}
