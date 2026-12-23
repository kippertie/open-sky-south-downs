#pragma once
// LAK-17B FES 210. The LX remote, gaiter and upholstery are built once.
// Positions and travel other than those in the measured panel are estimates
// from the owner's open-canopy photographs and closed-canopy flight clips.
inline void controlColumn(Part& p){
    P a=stickFoot;
    // Shaft and collet under the bell of the remote.
    p.rod(a,a+Z*.241,.0095,steel*.71,14);
    p.rod(a+Z*.186,a+Z*.213,.012,nylon,14,.011);
    p.rod(a+Z*.218,a+Z*.233,.012,black,14,.016);
    p.rod(a+Z*.221,a+Z*.224,.0123,alloy*.71,14,.0127);
    // Palm side tapers inward at the index finger and widens to the heel.
    // The front cap is distinct from the rubber grip.
    constexpr double h[]={.225,.228,.232,.236,.24,.249,.255,.261,.269,.276,.282,.288,.297,.304,.312,.320,.33,.342};
    constexpr double r[]={.012,.016,.018,.018,.017,.016,.016,.015,.016,.016,.015,.016,.017,.016,.018,.021,.022,.021};
    constexpr double d[]={.014,.017,.018,.018,.017,.016,.017,.017,.016,.018,.018,.017,.019,.018,.020,.021,.022,.021};
    auto wall=[&](int k,double t){
        double top=std::clamp((k-10)/7.,0.,1.);
        double side=sin(t),fore=cos(t);
        double x=r[k]*side-.004*top*std::pow(std::max(0.,-side),3);
        double y=d[k]*fore+.002+.014*top;
        P n=P{side,fore,.15}.unit();
        double shade=.65+.13*sin(t-.5)+.18*std::pow(std::max(0.,sin(t+2.95)),6)+.10*sin(1.7*k);
        return Part::solid(a+P{x,y,h[k]},rgb(0x292b32)*shade,n);
    };
    for(int j=0;j<20;j++){
        double t=j*pi*.1,u=t+pi*.1;
        for(int i=0;i<17;i++)p.quad(wall(i,t),wall(i,u),wall(i+1,u),wall(i+1,t));
        p.tri(wall(17,t),wall(17,u),Part::solid(a+P{0,.016,.342},seal));
    }
    // Speed-to-fly button recessed into the noseward shoulder, above
    // the index crook. Twin rows of stitching follow the leather seam.
    P press=a+P{.005,.028,.3065};
    p.rod(press-Y*.005,press+Y*.0016,.0042,black,16,.0039);
    p.rod(press+Y*.0016,press+Y*.0024,.0033,nylon,14,.0029);
    for(double side:{-1.,1.})for(int j=3;j<14;j++){
        P a=point(wall(j,side*1.74).p),b=point(wall(j+1,side*1.74).p);
        p.rod(a,b,.00048,seal,4,-1,false);
        P d=(b-a)*.5, lift=X*(side*.00042);
        for(int k=0;k<2;k++){
            P start=a+d*k+lift;
            p.rod(start-Y*.0007,start+d*.76+Y*.00065,.00028,rgb(0x50535a),4);
        }
    }
    // Slightly asymmetric oval face, thick heel, soft chamfer and inset cap.
    P n=P{0,-.796,.605}.unit(),up=n.cross(X).unit();
    P center=a+P{0,.001,.341};
    auto xy=[&](double x,double y,double depth=0.){
        return center+X*x+up*y+n*depth;
    };
    auto contour=[&](double t,double r,double depth,P c,double blend){
        auto curve=[](double v){return copysign(pow(fabs(v),.82),v);};
        double x=curve(sin(t)),y=curve(cos(t));
        auto normal=(n*blend+(X*x+up*y)*(1-blend)).unit();
        P pt=xy(.028*x*r*(1+.056*y),.036*y*r,depth);
        double light=.76+.17*y+.09*x+.30*pow(std::max(0.,.54*x+.8*y),8);
        return Part::solid(pt,c*light,normal);
    };
    const double radii[]={.53,.74,.94,.998,1.,.98,.949,.91};
    const double depths[]={-.040,-.034,-.020,-.009,-.004,-.001,0.,.0005};
    const int color[]={0x202228,0x262a2f,0x343539,0x1b1c23,0x3f454d,0x797d84,0x17191f,0x363b40};
    for(int j=0;j<36;j++){
        double t=2*pi*j/36,u=2*pi*(j+1)/36;
        auto q=[&](int i,double a){return contour(a,radii[i],depths[i],rgb(color[i]),i<4?0.0:i==4?.3:.7);};
        for(int k=0;k<7;k++)p.quad(q(k,t),q(k,u),q(k+1,u),q(k+1,t));
        p.tri(q(0,t),q(0,u),Part::solid(xy(0,0,-.040),black,n*-1));
        auto tex=[&](double a){
            auto v=point(q(7,a).p);
            return Part::tex(v,gripMarks.x+gripMarks.w*(.5+(v-center).x/.053),
                            gripMarks.y+gripMarks.h*(.5+(v-center).dot(up)/.068));
        };
        p.tri(tex(t),tex(u),Part::tex(xy(0,0,.0005),gripMarks.x+gripMarks.w*.5,gripMarks.y+gripMarks.h*.5));
    }
    auto key=[&](double x,double y,double r){
        P b=xy(x,y,.00054);
        p.rod(b,b+n*.0006,r+.0011,rgb(0x16191d),16,r+.0007);
        p.rod(b+n*.00061,b+n*.0024,r,seal,16,r-.0002,false);
        p.rod(b+n*.0024,b+n*.0030,r-.0002,rgb(0x6b7078),16,r-.0008,false);
        p.rod(b+n*.003,b+n*.0033,r-.0008,rgb(0x53545b),16,r-.0011);
    };
    key(0,.0203,.0065);
    for(double s:{-1.,1.}){
        key(s*.0157,.0088,.00625);
        key(s*.0094,-.0168,.0063);
    }
    P centerKey=xy(0,.0001,.0007);
    p.rod(centerKey,centerKey+n*.00085,.0089,black,20,.0081);
    p.rod(centerKey+n*.00084,centerKey+n*.005,.006,nylon,16,.0051);
    p.rod(centerKey+n*.005,centerKey+n*.008,.0051,rgb(0x313842),18,.0067,false);
    p.rod(centerKey+n*.008,centerKey+n*.0089,.0067,rgb(0x64666e),18,.006);
    for(int i=0;i<4;i++){
        double t=i*pi*.5;
        P normal=X*cos(t)+up*sin(t),cross=X*sin(t)-up*cos(t);
        P b=centerKey+normal*.0084+n*.0002;
        p.tri(Part::solid(b-cross*.0012,gelcoat),Part::solid(b+cross*.0012,gelcoat),Part::solid(b+normal*.0019,gelcoat));
    }
    for(double side:{-1.,1.}){
        for(double high:{-1.,1.}){
        P loc=xy(.0188*side,high>0?.0192:-.007,.00065);
        p.rod(loc,loc+n*.0005,.00196,black,8,.00163);
        p.rod(loc+n*.0005,loc+n*.00058,.0012,alloy*.73,8,.001);
        p.rod(loc+n*.00058,loc+n*.00066,.00065,black,6);
        }
    }
}
inline void gaiter(Part& p){
    // The light blue fabric gathers tightly at the tube. Non-concentric
    // rings break up the folds where they bunch above the padded seat pan.
    p.box(stickFoot-X*.062-Y*.074-Z*.008,{.124,.148,.011},rgb(0x19314b));
    auto v=[&](int i,double t,double lift=0.){
        double u=i/14.,phi=t*pi*2;
        double fold=sin(5*phi+1.8*u+.7*sin(7*u))+ .52*cos(3*phi-3*u)+.28*sin(8*phi+4*u);
        double w=.005*(1.-u)*fold+.0055*sin(7.3*u+2*phi)*sin(pi*u);
        double radius=(1-u)*.044+.014+w;
        P pos=stickFoot+P{(radius+lift)*sin(phi),(radius*(1.22-.22*u)+lift)*cos(phi),.002+.183*u+(i==0||i==14?0:.003*fold)};
        double shade=.68+.22*u+.16*fold+.125*sin(phi-.8)+.085*cos(4.2*u+5*phi);
        return Part::tex(pos,denim.x+(.01+.98*t)*denim.w,denim.y+(.015+.97*u)*denim.h,
                         rgb(0xaebfd6)*std::clamp(shade,.38,1.4));
    };
    for(int j=0;j<28;j++){
        double t=j/28.,u=(j+1.)/28;
        for(int i=0;i<14;i++)p.quad(v(i,t),v(i,u),v(i+1,u),v(i+1,t));
    }
    for(int i=0;i<14;i++)for(double u:{.49,.51}){
        P a=point(v(i,u,.001).p),b=point(v(i+1,u,.001).p);
        p.rod(a,b,.00063,rgb(0x99b0cf),4,-1,false);
    }
    p.rod(stickFoot+Z*.182,stickFoot+Z*.189,.0146,rgb(0x5e7287),16,.012);
}
inline void headrest(Part& p){
    // A softly crowned headrest and a broader shoulder roll on a recessed
    // rear bulkhead. A stitched welt follows the perimeter, including corners.
    for(int pad=0;pad<2;pad++){
        double w=pad?.208:.106,h=pad?.124:.134;
        double y0=pad?-.304:-.170,z0=pad?-.251:-.109;
        auto at=[&](double t,double r){
            auto s=[](double q){return std::copysign(std::pow(std::abs(q),.58),q);};
            double x=w*s(sin(t))*r,z=h*s(cos(t))*r;
            return P{x,y0-.020*r*r-.060*std::max(.0,r-.92)*10+.11*z,z0+z};
        };
        auto v=[&](double t,double r){
            P a=at(t,r);
            P color=rgb(pad?0x3e6291:0x7e93b0)*(.97-.32*r*r+.13*cos(t)*r);
            return Part::tex(a,denim.x+denim.w*(.5+.46*a.x/w),denim.y+denim.h*(.5+.46*(a.z-z0)/h),color);
        };
        for(int j=0;j<36;j++){
            double t=j*pi/18,u=t+pi/18;
            p.tri(v(t,0),v(t,.54),v(u,.54));
            constexpr double radii[]={.54,.80,.90,.926,.952,.974,1.};
            for(int k=0;k<6;k++)p.quad(v(t,radii[k]),v(t,radii[k+1]),v(u,radii[k+1]),v(u,radii[k]));
            P a=at(t,.90),b=at(u,.90);
            p.rod(a,b,.0016,seal,5,-1,false);
            P c=at(t,.855)+Y*.001,d=at(u,.855)+Y*.001;
            int count=std::max(1,int((d-c).length()/.007));
            for(int i=0;i<count;i++){
                P e=c+(d-c)*((i+.09)/count),f=c+(d-c)*((i+.63)/count);
                P g=P{sin(t),0,cos(t)}*.0009;
                p.plate(e,f,f+g,e+g,alloy*.58);
            }
            if(!pad){
                P q=at(t,1),r=at(u,1);
                p.strip(q,r,r-Y*.101,q-Y*.101,nylon*.68,seal);
            }
        }
    }
    for(double s:{-1.,1.}){
        P a{s*.159,-.354,-.144},b{s*.161,-.264,-.163},c{s*.148,-.192,-.376},d=X*.024;
        p.strip(a-d,a+d,b+d,b-d,black,nylon);
        p.strip(b-d,b+d,c+d,c-d,rgb(0x252c34),seal);
        for(double k:{-1.,1.})p.rod(b+d*k,c+d*k,.0015,rgb(0x49515a),5,-1,false);
        p.rod(a-d,a+d,.008,alloy,12);
        p.box(a-P{.041,.012,.022},{.082,.018,.048},seal);
        p.screw(a+X*(s*.032)+Y*.007,Y,X-Z*.65,.004);
    }
}
