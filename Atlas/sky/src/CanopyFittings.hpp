#pragma once
// Included inside cockpit after the shared blown-canopy and rim helpers.
// See Research/Canopy.md for measured features, estimates and assumptions.
namespace dv {
// Station of the port DV panel when shut. The pane is bent across its
// short dimension. The two guides, springs and pane share a straight
// longitudinal travel axis, while the canopy behind them is double curved.
constexpr double centre=.220,theta=1.262,curve=.352;
constexpr double halfY=.0821,halfZ=.0585,cutY=.074,cutZ=.0485;
constexpr double scoopY=.028,scoopHalf=.025;
inline double thetaAt(double h){return theta-h/curve;}
inline P normal(double h){
    const double t=thetaAt(h);
    return P{std::sin(t),-.008*std::sin(t)-.144*std::cos(t),-std::cos(t)}.unit();
}
inline P sheet(double u,double h,double in=0.){
    // Inset includes canopy thickness plus clearance under the guides.
    constexpr double reference=.142;
    return canopy(reference,-thetaAt(h),.008)+slideAxis*(u+centre-reference)+normal(h)*in;
}
inline P shell(double u,double h,double in=0.){
    return canopy(centre+u,-thetaAt(h),in);
}
// Integer glass class 4 is shared with the software renderer. Distinguish
// the main sheet and slider faces from bevels, runners and clear hardware.
inline Vertex transparent(P q,P n,double tone=1.,float kind=4.f){
    return {packed(q),packed(n.unit()),packed(P{.80,.86,.91}*tone),kind};
}
inline void clearQuad(Part& part,P a,P b,P c,P d,double tone=1.){
    P normal=(b-a).cross(d-a).unit();
    part.quad(transparent(a,normal,tone),transparent(b,normal,tone),
              transparent(c,normal,tone),transparent(d,normal,tone));
}
// Offset of the rounded corner in a horizontal section.
inline double fillet(double h,double halfHeight,double r){
    const double t=std::clamp((std::abs(h)-halfHeight+r)/r,0.,1.);
    return r*(1.-std::sqrt(std::max(0.,1.-t*t)));
}
template<class F>
inline void rounded(double halfLength,double halfHeight,double r,F edge){
    for(double s:{-1.,1.}){
        // The straight sides also carry curvature through the panel.
        auto pt=[&](double a){return P{s*(halfLength-r+r*cos(a)),s*(halfHeight-r+r*sin(a)),0};};
        auto corner=[&](double a){P p=pt(a);return P{-p.x,p.y,0};};
        for(int j=0;j<5;++j){
            double a=pi*j/10,b=a+pi/10;
            edge(pt(a),pt(b));edge(corner(a),corner(b));
        }
        edge(pt(pi/2),corner(pi/2));
        for(int i=-3;i<3;++i){
            auto v=[&](double k){return P{halfLength*s,(halfHeight-r)*k/3,0};};
            edge(v(i),v(i+1));
        }
    }
}
inline void runners(Part& p){
    constexpr P chrome=rgb(0xa3abb2),shadow=rgb(0x526674),edge=rgb(0xbecbd0);
    for(double s:{1.,-1.}){
        double h=s*.0588;
        P n=normal(h);
        // A polished lip on the inboard edge of each partly transparent
        // dovetail. The shadow and bright edge are kept deliberately fine.
        for(int i=0;i<4;i++){
            double y=.310-i*.113;
            P b=sheet(y-centre,h,.005);
            p.rod(b-n*.008,b,.00155,chrome*.73,10);
            p.screw(b,n,slideAxis+Z*(.44-i*.32),.00275);
        }
        for(int i=0;i<12;++i){
            double y=-.255+i*.0295;
            auto rail=[&](double rise,double d,double width,P c){
                p.rod(sheet(y,h+s*rise,d),sheet(y+.0295,h+s*rise,d),width,c,4,-1,false);
            };
            rail(.0061,-.002,.00037,shadow);
            rail(.0049,.0045,.00048,edge);
            rail(.0021,.0049,.00031,chrome);
            rail(-.006,.005,.00056,edge);
            rail(-.0054,.0033,.00025,shadow);
        }
        for(double u:{-.250,.094}){
            P a=sheet(u,h,.0002);
            p.rod(a-n*.0015,a+n*.0031,.0027,alloy*.79,8);
        }
    }
    rounded(cutY,cutZ,.012,[&](P a,P b){
        p.rod(shell(a.x,a.y,.001),shell(b.x,b.y,.001),.00034,rgb(0x9aa7ae),4,-1,false);
    });
}
inline void fixedGlass(Part& p){
    // Split each transverse row into three runs. The physically absent
    // centre run leaves a real clear aperture in external and pilot views.
    // The outer two runs share samples with the solid part of the hood.
    auto vertex=[](double y,double t){
        P dy=canopy(y+.001,t)-canopy(y-.001,t);
        P dt=canopy(y,t+.001)-canopy(y,t-.001);
        return Vertex{packed(canopy(y,t)),packed(dt.cross(dy).unit()),{.28f,.38f,.46f},4.125f};
    };
    auto at=[&](double t,int i){
        double h=std::clamp((t+theta)*curve,-cutZ,cutZ);
        double w=cutY-fillet(h,cutZ,.012);
        double a=centre-w,b=centre+w;
        double y=i<=4?shell18::rearCut(t)+(a-shell18::rearCut(t))*i/4.:
                 i<=7?a+(b-a)*(i-4)/3.:b+(shell18::frontCut(t)-b)*(i-7)/13.;
        return vertex(y,t);
    };
    std::vector<double> rows;
    for(int k=0;k<=48;k++)rows.push_back(pi*(k/48.-.5));
    for(int s:{-1,1})for(int i=0;i<=5;++i)rows.push_back(-thetaAt(s*(cutZ-.012+.012*std::sin(i*pi/10))));
    std::sort(rows.begin(),rows.end());
    for(size_t j=1;j<rows.size();++j){
        double a=rows[j-1],b=rows[j];
        const bool across=std::abs((.5*(a+b)+theta)*curve)<cutZ;
        auto l=at(a,0),r=at(b,0);
        for(int k=1;k<=20;++k){
            auto u=at(a,k),v=at(b,k);
            if(!across||k<=4||k>7)p.quad(l,u,v,r);
            l=u;r=v;
        }
    }
    rounded(cutY,cutZ,.012,[&](P a,P b){
        clearQuad(p,shell(a.x,a.y),shell(b.x,b.y),shell(b.x,b.y,.003),shell(a.x,a.y,.003));
    });
    // Moulded stepped channels over the springs, bonded to the curved shell.
    for(double s:{1.,-1.}){
        auto profile=[&](double u,int k){
            constexpr double heights[]={.0525,.0525,.060,.060,.065,.065,.063,.058};
            constexpr double inset[]={.0035,.005,.005,.006,.005,-.002,-.003,-.003};
            if(k==7)return shell(u,s*heights[k],.002);
            return sheet(u,s*heights[k],inset[k]);
        };
        for(int i=0;i<12;++i){
            double a=-.255+i*.0295,b=a+.0295;
            for(int j=0;j<7;++j)clearQuad(p,profile(a,j),profile(b,j),profile(b,j+1),profile(a,j+1));
        }
    }
}
inline void hardware(Part& p,Part& leafPanel){
    constexpr P gleam=rgb(0xb1bec5),faint=rgb(0x82959d),bronze=rgb(0xc4a57c);
    // A pair of spring strips bow gently into their channels. The fixing
    // pins move with the pane. They are not part of the guide rail.
    for(double s:{1.,-1.}){
        auto leaf=[&](double u,double side){
            return sheet(u,s*(.0535+side*.00265),.0009+.00215*std::pow(u/.055,2));
        };
        for(int i=-6;i<6;++i){
            double a=.055*i/6.,b=.055*(i+1)/6.;
            P c=rgb(0x686c6b)*(.9+.075*i*s);
            p.strip(leaf(a,-1),leaf(b,-1),leaf(b,1),leaf(a,1),c,c*1.45,normal(s*.053),normal(s*.053));
            p.rod(leaf(a,-1),leaf(b,-1),.00033,gleam,4,-1,false);
        }
        for(double u:{-.010,.010}){
            P n=normal(.054*s),q=leaf(u,0.);
            p.rod(q,q+n*.002,.0016,alloy,9,.0012);
            p.rod(q+n*.002,q+n*.00225,.0006,seal,7);
        }
    }
    // Screw bosses and the vertical hinge spindle of the separate scoop.
    constexpr double pivot=-.007;
    P n=normal(0),base=sheet(pivot,0,.008);
    P up=(sheet(pivot,.027)-sheet(pivot,-.027)).unit();
    p.rod(base-up*.029,base+up*.029,.00086,steel,7);
    for(double s:{1.,-1.}){
        P station=base+up*(s*.0245),nut=station+up*(s*.0023);
        p.rod(station,nut,.003,bronze*.78,10);
        p.rod(nut,nut+up*(s*.0018),.0026,steel*.66,6,.0024);
        p.rod(nut+up*(s*.0018),nut+up*(s*.00225),.0014,nylon,6);
        P a=sheet(-.003,s*.015,.008);
        p.rod(a-n*.010,a,.0013,alloy,8);
        p.screw(a,n,Y+Z*(s*.35),.00235);
        P corner=sheet(.002,s*.024,.006);
        leafPanel.rod(corner,sheet(.052,s*.024,.006),.00056,gleam,5,-1,false);
        leafPanel.rod(corner,station,.00065,gleam,6,-1,false);
        leafPanel.rod(station,sheet(-.014,s*.020,.001),.00042,faint,6,-1,false);
        leafPanel.rod(sheet(.004,s*.024,.004),sheet(.051,s*.024,.004),.00039,gleam,5,-1,false);
    }
    // Fine discontinuities on the bevels of the panel and vent.
    auto shine=[&](Part& out,double u,double h,double r,double offset,P col){
        rounded(u,h,r,[&](P a,P b){
            out.rod(sheet(offset+a.x,a.y,.0002),sheet(offset+b.x,b.y,.0002),.00030,col,4,-1,false);
        });
    };
    shine(p,halfY,halfZ,.009,0.,rgb(0xc9d5d9));
    // Glints pick out the faces of the clear hinge and the turned
    // pull, especially when the background is dark against woodland.
    for(double u:{-.014,.002}){
        for(int i=-2;i<2;i++){
            double a=i*.010,b=a+.010;
            p.rod(sheet(u,a,.010),sheet(u,b,.010),.00059,u<0?gleam:faint,6,-1,false);
        }
    }
    for(double s:{-1.,1.}){
        p.rod(sheet(-.014,s*.020,.010),sheet(.002,s*.020,.010),.00054,gleam,6,-1,false);
        leafPanel.rod(sheet(.052,s*.024,.006),sheet(.052,s*.024),.00056,gleam,5,-1,false);
    }
    shine(p,scoopHalf,.025,.004,scoopY,faint);
    shine(leafPanel,.0237,.0237,.003,scoopY,gleam);
    // Short inboard lever lets the pilot move the scoop from either side.
    leafPanel.rod(sheet(-.007,0,.008),sheet(-.010,0,.028),.0033,steel,12);
    leafPanel.rod(sheet(-.010,0,.024),sheet(-.010,0,.034),.009,nylon,18,.0087);
    leafPanel.rod(sheet(-.010,0,.034),sheet(-.010,0,.0345),.0066,steel,18);
    auto at=[&](int j,double r,double d){
        return sheet(-.067,0,d)+(up*std::sin(j*pi/11)+slideAxis*std::cos(j*pi/11))*r;
    };
    for(int i=0;i<22;i++){
        auto ring=[&](double r,double d,double radius,P tint){
            p.rod(at(i,r,d),at(i+1,r,d),radius,tint,4,-1,false);
        };
        ring(.0087,.030,.00053,i<12?rgb(0xe1e9e6):faint);
        ring(.0044,.030,.00032,i<12?faint:gleam);
        ring(.0057,.003,.00037,i<12?gleam:faint);
    }
    for(int i:{5,9,16,19})p.rod(at(i,.0056,.003),at(i,.0056,.018),.00040,i<12?gleam:faint,5,-1,false);
}
inline void sliderGlass(Part& p,Part& leafPanel){
    // Develop the curved panel in horizontal strips around the square
    // vent cut-out. At neutral the hinged scoop sits flush in its rebate.
    auto front=[&](double u,double h){return transparent(sheet(u,h),normal(h)*-1,.65,4.25f);};
    constexpr double rows[]={-.0585,-.056,-.053,-.0495,-.037,-.025,-.024,-.023,-.021,-.012,0.,
                             .012,.021,.023,.024,.025,.037,.0495,.053,.056,.0585};
    for(size_t i=1;i<sizeof(rows)/sizeof(*rows);i++){
        double a=rows[i-1],b=rows[i];
        auto run=[&](double h,int k){
            double x=halfY-fillet(h,halfZ,.009);
            double w=scoopHalf-fillet(std::clamp(h,-.025,.025),.025,.004);
            return front(k==0?-x:k==1?scoopY-w:k==2?scoopY+w:x,h);
        };
        for(int k=0;k<3;k++){
            if(k==1&&a>=-.025&&b<=.025)continue;
            p.quad(run(a,k),run(a,k+1),run(b,k+1),run(b,k));
        }
        if(a>=-.025&&b<=.025){
            // Rigid transparent leaf with its own thickness and hinge.
            auto vent=[](double h,double side,double d=.0006){
                double w=scoopHalf-fillet(h,scoopHalf,.004);
                return transparent(sheet(scoopY+side*w,h,d),normal(h)*-1,.69,4.375f);
            };
            leafPanel.quad(vent(a,-1),vent(a,1),vent(b,1),vent(b,-1));
            for(double side:{-1.,1.})
                leafPanel.quad(vent(a,side,-.0014),vent(b,side,-.0014),vent(b,side),vent(a,side));
            for(double h:{a,b})if(std::abs(h)==.025)
                leafPanel.quad(vent(h,-1,-.0014),vent(h,1,-.0014),vent(h,1),vent(h,-1));
        }
    }
    for(double u:{-1.,1.}){
        auto edge=[&](double x,double y,double z){return sheet(x,u*y,z);};
        clearQuad(leafPanel,edge(.002,.024,0.),edge(.052,.024,0.),edge(.052,.024,.006),edge(.002,.024,.006));
        clearQuad(leafPanel,edge(.002,.024,.006),edge(.052,.024,.006),edge(.052,.022,.006),edge(.002,.022,.006));
        P a=edge(-.014,.020,.001),b=edge(.003,.020,.001),q=edge(-.006,.020,.012);
        P n=(b-a).cross(q-a).unit();
        p.tri(transparent(a,n),transparent(b,n),transparent(q,n));
    }
    rounded(halfY,halfZ,.009,[&](P a,P b){
        clearQuad(p,sheet(a.x,a.y),sheet(b.x,b.y),sheet(b.x,b.y,-.004),sheet(a.x,a.y,-.004));
    });
    rounded(scoopHalf,.025,.004,[&](P a,P b){
        clearQuad(p,sheet(scoopY+a.x,a.y),sheet(scoopY+b.x,b.y),
                    sheet(scoopY+b.x,b.y,-.003),sheet(scoopY+a.x,a.y,-.003));
    });
    for(double u:{-.014,.002}){
        for(int i=-2;i<2;i++){
            double a=i*.010,b=a+.010;
            clearQuad(p,sheet(u,a),sheet(u,b),sheet(u,b,.010),sheet(u,a,.010));
        }
    }
    clearQuad(p,sheet(-.014,-.020,.010),sheet(.002,-.020,.010),sheet(.002,.020,.010),sheet(-.014,.020,.010));
    // Clear turned pull, with a lip and a recessed bore catching sky light.
    auto grip=[&](int i,double radius,double h){
        P up=(sheet(0,.03)-sheet(0,-.03)).unit();
        return sheet(-.067,0,h)+(up*sin(i*pi/11)+slideAxis*cos(i*pi/11))*radius;
    };
    constexpr double r[]={.009,.007,.0056,.0056,.009,.009,.0087,.0044,.0044};
    constexpr double z[]={.000,.002,.003,.017,.020,.029,.030,.030,.023};
    for(int i=0;i<22;i++)for(int j=0;j<8;j++){
        auto v=[&](int i,int j){return grip(i,r[j],z[j]);};
        clearQuad(p,v(i,j),v(i+1,j),v(i+1,j+1),v(i,j+1));
    }
}

inline void latch(Part& p,double s){
    // Mirrored forward-facing black levers and the polished over-centre
    // links on JM. Fixed shut in flight, independent of the DV panel.
    constexpr double stop=.609;
    constexpr P enamel=rgb(0x15171b),edge=rgb(0x474d54);
    P in=X*(-s);
    auto pos=[&](double y,double d,double h){return rim(s,y,d,h);};
    auto bracket=[&](double y,double w,double d,double h,P col){
        auto v=[&](double j,double k,double z){return pos(y+w*j,.020+d*k,z);};
        for(double k:{-1.,1.}){
            p.plate(v(-1,k,0),v(1,k,0),v(1,k,h),v(-1,k,h),col*.71,in*k);
            p.plate(v(k,-1,0),v(k,1,0),v(k,1,h),v(k,-1,h),col*.84,Y*k);
        }
        p.plate(v(-1,-1,h),v(1,-1,h),v(1,1,h),v(-1,1,h),col,Z);
    };
    bracket(stop,.023,.011,.007,nylon);
    for(double j:{1.,-1.})p.screw(pos(stop+j*.018,.021,.007),Z,Y+X*(j*.6),.0028);
    P pivot=pos(stop,.020,.013);
    // Toggle folded forward over centre. The handle settles in its
    // keeper just above the sill, leaving the sliding DV panel unimpeded.
    P knee=pos(stop+.030,.020,.0138),nose=pos(stop+.083,.022,.0096);
    bracket(stop+.081,.0075,.008,.0032,nylon);
    p.rod(pos(stop+.080,.014,.0038),pos(stop+.080,.029,.0038),.0016,seal,8);
    p.rod(pos(stop+.091,.017,.003),pos(stop+.091,.017,.010),.0015,alloy*.66,7);
    for(double j:{-1.,1.}){
        P f=pivot+in*(.007*j);
        p.rod(f+in*(-.0015),f+in*.0015,.009,enamel,12);
        p.plate(f-Y*.014-Z*.007,f+Y*.014-Z*.007,f+Y*.005+Z*.006,f-Y*.005+Z*.006,seal,in*j);
    }
    p.rod(pivot-in*.010,pivot+in*.010,.0044,alloy,10);
    p.screw(pivot+in*.010,in,Y-Z*.28,.0037);
    // Thin forged arm with a rolled edge tapering to the T grip.
    auto arm=[&](P a,P b,double r,double t){
        P top=in.cross((b-a).unit())*(-s);
        P f=a+top*r,g=b+top*t,h=a-top*r,i=b-top*t;
        for(double j:{-1.,1.}){
            P offset=in*(j*.0037);
            p.strip(h+offset,i+offset,g+offset,f+offset,black,nylon*.66,in*j,in*j);
            p.rod(f+offset,g+offset,.00068,edge,5,-1,false);
        }
        P offset=in*.0037;
        p.plate(f-offset,f+offset,g+offset,g-offset,seal,top);
        p.plate(h-offset,h+offset,i+offset,i-offset,black,top*-1);
    };
    arm(pivot,knee,.007,.005);arm(knee,nose,.005,.004);
    P end=nose+in*.027;
    P lip=(Z+Y*.07).unit();
    p.rod(nose-in*.004,nose+in*.004,.007,enamel,9,.006);
    p.rod(nose,end,.0062,enamel,8,.0054);
    for(double j:{-1.,1.}){
        P d=lip*(j*.0037);
        p.plate(nose-Y*.006+d,nose+Y*.006+d,end+Y*.005+d,end-Y*.005+d,j>0?nylon:seal,lip*j);
        p.rod(nose+Y*(j*.0055),end+Y*(j*.0055),.0039,enamel,8,.0037);
    }
    p.rod(end-Y*.005,end+Y*.005,.0042,black,9);
    // Fork, pin and threaded adjustment barrel. The pushrod follows
    // the rail's curvature through three low guides aft of the pivot.
    P pin=knee+in*.0052;
    p.rod(knee-in*.007,pin+in*.003,.0049,alloy,10);
    p.screw(pin+in*.003,in,Y+Z*.4,.003);
    P seat=pos(.456,.025,.013),dir=(seat-pin).unit();
    p.rod(pin,pin+dir*.024,.0037,steel*.72,8,.0032);
    p.rod(pin+dir*.024,pin+dir*.038,.0036,steel*.85,6);
    p.rod(pin+dir*.038,pin+dir*.041,.0039,alloy*.79,6);
    P prev=pin+dir*.041;
    for(double y:{.456,.350,.235,.115,-.008,-.133}){
        P base=pos(y,.025,.013);
        p.rod(prev,base,.00225,alloy*.73,8,-1,false);
        if(y==.456||y==.235||y==-.008){
            bracket(y,.008,.011,.011,seal);
            P fore=(prev-base).unit();
            p.rod(base-fore*.007,base+fore*.007,.0049,nylon*.8,10);
            p.rod(base+fore*.007,base+fore*.008,.0044,alloy,9);
            p.screw(pos(y,.014,.011),Z,Y-X*.75,.00225);
        }
        prev=base;
    }
    // The pale separate lifting tab is visible behind the lever.
    P foot=pos(.506,.032,.002),tip=foot+in*.014+Z*.022;
    p.rod(foot-Y*.012,foot+Y*.012,.005,alloy,8);
    P across=Y*.011,normal=(tip-foot).cross(Y).unit()*s;
    for(double j:{1.,-1.}){
        P v=normal*(j*.0021);
        p.strip(foot-across+v,foot+across+v,tip+across+v,tip-across+v,steel,gelcoat,normal*j,normal*j);
        p.rod(foot+across*j,tip+across*j,.0022,gelcoat,7);
    }
    p.rod(tip-across,tip+across,.0023,gelcoat,8);
    auto at=[&](double l,double h){return pos(stop-.073-s*l,.0352,-.023+h*.013);};
    p.label(at(-.016,0),at(.016,0),at(.016,1),at(-.016,1),release);
}
} // namespace dv
