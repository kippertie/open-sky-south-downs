#pragma once
// G-LAKB side consoles, based on the port-side assembly in IMG_7285,
// the 2025 refit photographs and canopy-closed footage. Axis conventions
// are those of CockpitAsset. The trim and wheel-handle strokes follow the AMM.
// The locations and other movements are estimates.
constexpr P brakeRunner{-.261,.485,-.361},flapRunner{-.261,gateCentre,-.331};
constexpr P trimStation{-.232,.199,-.432};
constexpr P gearStation{.255,.286,-.334};
inline P handleAxis(Joint j){
    return (j==gear?P{-.40,0,-.916}:j==airbrake?P{.32,0,-.948}:P{.53,0,.848}).unit();
}
inline P station(Joint j){
    return j==gear?gearStation:j==airbrake?brakeRunner:j==flap?flapRunner:stickFoot;
}
inline P handCentre(Joint j){
    return station(j)+handleAxis(j)*(j==gear?.061:j==airbrake?.047:.054);
}
inline void lever(Part& p){
    bool brake=p.joint==airbrake;
    P a=p.pivot;
    // Bearing, keeper and short transverse shaft. The two collars are
    // stacked vertically and slide independently, both on the left.
    for(double s:{-1.,1.}){
        p.rod(a,a+Y*(s*.018),.009,alloy,10,.009,false);
        p.rod(a+Y*(s*.018),a+Y*(s*.022),.009,steel,10,.0078);
        p.rod(a+Y*(s*.012),a+Y*(s*.0127),.0092,seal,10,-1,false);
    }
    P d=handleAxis(p.joint);
    if(!brake){
        // Index pin in the lower lip of the selector plate. The stem
        // turns inboard around the upper slide to free the pin.
        p.rod(a+Z*.007-X*.002,a+Z*.014-X*.002,.0031,alloy,10);
        p.rod(a+Z*.014-X*.002,a+Z*.014-X*.009,.00156,steel,10);
    }
    p.rod(a,a+d*.028,.0055,steel,10,.0065,false);
    // Thumb and finger scallop down to the blue brake,
    // opposed by the blade of the black flap grip.
    P col=brake?rgb(0x215990):rgb(0x24272b);
    double span=brake?.046:.059;
    P b=a+d*.021,c=b+d*span;
    p.rod(b-d*.003,b,.007,alloy*.6,12,.0085,false);
    p.rod(b,b+d*.004,.0085,col*.88,14,.010,false);
    p.rod(b+d*.004,c-d*.012,.010,col,14,.009,false);
    p.rod(c-d*.012,c-d*.005,.009,col*.92,14,.0116,false);
    p.rod(c-d*.005,c,.0116,col,14,.0111,false);
    p.rod(c,c+d*.003,.0111,col*1.37,14,.0083);
    // Mould seam and the diagonal knurl on the worn end ring.
    P u=Y.cross(d).unit();
    p.rod(b+u*.0097,c-d*.011+u*.0092,.00039,col*1.58,5);
    for(int j=0;j<22;j++){
        auto ridge=[&](double i){double t=i*pi/11;return (u*cos(t)+Y*sin(t))*.01148;};
        for(double k:{-1.,1.})p.rod(c-d*.005+ridge(j),c-d*.00055+ridge(j+k),.00038,col*(k>0?1.34:.84),5);
    }
    if(!brake){
        // Small polished patches on the worn end of the flap handle.
        for(int i=0;i<7;i++){
            double u=i*.8;
            P a=c+d*.0031+X*(.005*sin(u))+Y*(.004*cos(u));
            p.plate(a,a+Y*.0017,a+Y*.0014+X*.002,a+X*.0016,rgb(0x6d6c67));
        }
    }
}
inline void trimHandle(Part& p){
    P a=p.pivot;
    p.rod(a-Y*.007,a+Y*.007,.005,alloy,8);
    P d=P{.49,0.,.87}.unit();
    p.rod(a,a+d*.024,.0032,steel,9,.0029);
    double u[]={.018,.021,.026,.031,.035,.037,.038};
    double r[]={.004,.005,.0068,.0079,.0066,.0048,.0026};
    for(int j=0;j<6;j++)p.rod(a+d*u[j],a+d*u[j+1],r[j],rgb(0x19805b),11,r[j+1],j==5);
}
inline P towSocket(){return rim(-1,.641,.051,.003);}
inline P towCap(double k){return towSocket()+towAxis*.041+cableOffset(k);}
inline void towRelease(Part& p){
    constexpr P yellow=rgb(0xf3ce0e);
    P b=towSocket(), d=towAxis;
    // Sliding cable terminates inside the fixed white sheath. The two
    // endpoints coincide at full travel. No stray line across the cabin.
    p.rod(b-d*.059,b+d*.011,.00122,steel,9,-1,false);
    p.rod(b+d*.006,b+d*.017,.0049,alloy,12,.0058);
    for(int i=0;i<4;i++)
        p.rod(b+d*(.009+i*.0016),b+d*(.00945+i*.0016),.00555,steel,14,-1,false);
    p.rod(b+d*.015,b+d*.039,.0071,yellow,16,.0075);
    P c=b+d*.041;
    p.rod(c-d*.004,c,.010,yellow*.87,24,.018,false);
    p.rod(c,c+d*.002,.018,yellow*1.1,24,.018,false);
    p.rod(c+d*.002,c+d*.003,.018,rgb(0xffdf36),24,.017);
    p.rod(c+d*.003,c+d*.0032,.016,black,24);
    p.rod(c+d*.0032,c+d*.0035,.0151,yellow,24,-1,false);
    P u=Z.cross(d).unit(),v=d.cross(u);
    // Map the entire pressed face. Retain the narrow black return around
    // the rim and a slightly crowned surface under the screen print.
    auto stamp=[&](int side,double r){
        double a=side*pi/12,x=cos(a)*r,y=sin(a)*r;
        P h=c+d*(.0035+.00053*(1-r*r))+(u*x+v*y)*.0151;
        double shade=1.017+.048*y-.092*r*r+.014*x;
        return Part::tex(h,towMark.x+62+61*x,towMark.y+62+61*y,white*shade);
    };
    for(int i=0;i<24;++i){
        p.tri(stamp(0,0),stamp(i,.79),stamp(i+1,.79));
        p.quad(stamp(i,.79),stamp(i,1),stamp(i+1,1),stamp(i+1,.79));
    }
}
inline void quadrants(Part& p){
    // Port control tracks. The guides nest under the canopy's lower edge.
    for(P a:{flapRunner,brakeRunner}){
        double z=a.z;
        p.rod({a.x,.220,z},{a.x,.568,z},.0049,alloy*.81,10);
        for(double y:{.25,.544}){
            P c{a.x,y,z};
            p.rod(c-Y*.007,c+Y*.007,.0077,gelcoat*.83,10);
            p.rod(c-X*.027,c,.0063,alloy,7,-1,false);
        }
    }
    // The black cuts in the owner's photo are open in the lower
    // return of the metal gate. Keep even the unused end slots visible.
    p.box({-.276,.353,-.314},{.009,.171,.014},alloy*.92);
    double first=.353;
    for(double gap:gateCuts){
        double y=gateCentre+gap;
        p.box({-.276,first,-.321},{.009,y-.00172-first,.007},alloy*.88);
        p.rod({-.267,first,-.318},{-.267,y-.00172,-.318},.0016,steel*.76,7);
        first=y+.00172;
    }
    p.box({-.276,first,-.321},{.009,.524-first,.007},alloy*.87);
    p.rod({-.266,.355,-.2997},{-.266,.523,-.2997},.00055,steel,6);
    auto railText=[&](P c,Rect tag,double width,double h){
        P u=Y*(width*.5),v=Z*(h*.5);
        p.label(c-u-v,c+u-v,c+u+v,c-u+v,tag);
    };
    railText({-.2651,.438,-.307},flapScale,.127,.014);
    for(double y:{.330,.547}){
        p.box({-.277,y-.021,-.320},{.012,.042,.022},nylon);
        railText({-.2648,y,-.308},flapTag,.038,.013);
    }
    railText({-.264,.362,-.387},seatMark,.116,.027);
    for(int row=0;row<3;row++)for(int i=0;i<10;i++){
        P a{-.2635,.332+row*.018+i*.00136,-.416};
        p.rod(a,a+Z*.013+Y*.001,.00060,rgb(row==0?0xbda543:row==1?0x417d63:0xa24942),4);
    }
    for(int i=0;i<34;i++){
        P a{-.264,.301+i*.006,-.370};
        p.rod(a,a+Y*.0039,.00038,rgb(0x788ca8),4);
    }
    for(double y:{.364,.418,.512})p.screw({-.265,y,-.308},X,Y+Z*.4,.0037);
    // Green trim on the port plinth. AMM section 2.3.3 specifies an
    // 80 mm stroke. Its centre is close to the pilot's hip.
    P a=trimStation;
    p.box(a-P{.011,.057,.004},{.022,.114,.008},seal);
    p.rod(a-Y*.055,a+Y*.055,.0036,alloy,8);
    for(int i=0;i<20;i++){
        P pos=a-X*.009+Y*((i-10)*.005)+Z*.004;
        p.box(pos,{.003,.0022,.0018},alloy*.66);
    }
    auto raised=[&](P c,Rect tag,double w){
        P u=Y*w,v=X*(-.0065);
        p.label(c-u-v,c+u-v,c+u+v,c-u+v,tag);
    };
    raised(a-X*.020+Z*.0022,trimScale,.049);
    raised(a+Y*.077+Z*.0022,trimTag,.017);
    // The small dark sliders on the starboard console are visible in
    // the refit still. They are visual details, not a ballast simulation.
    P b{.233,.210,trimStation.z};
    p.box(b-P{.012,.062,.003},{.024,.124,.005},seal);
    for(double y:{.155,.253}){
        P c{b.x,y,b.z+.003};
        p.rod(c,c+P{-.008,.0067,.021},.0033,alloy,7);
        p.rod(c+P{-.008,.0067,.018},c+P{-.012,.010,.027},.005,black,8,.006);
        p.rod(c+P{-.012,.010,.027},c+P{-.013,.011,.031},.006,nylon,8,.0045);
        p.box(c+P{-.007,-.015,-.001},{.014,.007,.0012},gelcoat);
    }
    P f=towSocket();
    // White Bowden ferrule and recessed bush. Mount on the tapered liner.
    p.rod(f-towAxis*.066,f-towAxis*.010,.0049,gelcoat*.88,12,.0056);
    p.rod(f-towAxis*.011,f,.0069,steel,16,.0054);
    p.rod(f,f+towAxis*.001,.0031,seal,12,.0028);
    p.rod(f-towAxis*.033,f-towAxis*.030,.0062,alloy,14);
    p.rod(f-towAxis*.032,rim(-1,.671,.007,-.015),.0047,alloy,8);
}
