// Included by Aircraft.cpp after the common builder and exposure model.
// The glass and the inside of the doors are shared with the pilot view.
namespace touringModel {
using namespace grob;
namespace shell=grob::mould;
constexpr A signal{.865,.046,.102},vermilion{.892,.072,.106},indigo{.043,.114,.207},
            sill{.727,.722,.662},seal{.097,.111,.128},carbon{.063,.069,.077},
            bright{.943,.953,.954},linen{.871,.855,.788},dusk{.177,.202,.237};
constexpr A fwd{1,0,0},stb{0,1,0},top{0,0,1};
inline double arc(double a,double b,double x){auto u=clamp01((x-a)/(b-a));return u*u*(3-2*u);}
void plank(Builder& b,A p,A d,A w,A h,A c) {
    auto cap=[&](A x,A y,A z){
        for(double s:{-1.,1.}){auto o=p+z*s;b.panel(o-x-y,o+x-y,o+x+y,o-x+y,z.unit()*s,c);}
    };
    cap(d,w,h);cap(w,h,d);cap(h,d,w);
}

// A cut across a wing, the horizontal stabiliser or the vertical fin. The
// same construction evaluates control surfaces, lettering and shadows.
enum class Part { Wing,Tail,Fin };
struct Rib {
    Part id;
    double station;
    int side;
    double chord,hinge,angle,thick;
    A centre,fore,up;
    double tab=0.;
    Rib(Part key,double distance,int s,const Flight& f,bool articulated=true):id(key),station(distance),side(s){
        const auto& t=f.surfaces;
        double y=distance;
        if(id==Part::Wing){
            double edge=arc(8.558,8.706,y);
            chord=grob::chord(y)-.161*edge;
            double flex=(s<0?f.flexLeft:f.flexRight);
            double z=grob::height(y)+flex*grob::flexShape(y);
            double h=incidence(y)+.15*f.structure.twist*Structure::shape(grob::eta(y));
            double slope=.058+(3.*eta(y)-1.5*eta(y)*eta(y))*flex/halfSpan;
            centre={quarter(y)-edge*.078,y*s,z};
            fore={cos(h),0,sin(h)};up=A{-sin(h),-s*slope,cos(h)}.unit();
            thick=1.-.48*edge;
            hinge=grob::hinge(y);
            angle=articulated?(s<0?t.left:t.right):0.;
        }else if(id==Part::Tail){
            chord=tailChord(y);hinge=tailHinge;thick=.122;
            centre={tailQuarter(y),y*s,tailHeight};
            fore=fwd;up=top;
            angle=t.elevator;
            if(s>0&&articulated)tab=f.tourer.tab;
        }else{
            chord=finChord(y);hinge=finHinge;thick=.126;
            centre={finQuarter(y),0,y};
            fore=fwd;up=stb;angle=-t.rudder;
        }
    }
    A point(double u,int face)const{
        double h=0.,axis=0.;
        if(id==Part::Wing){
            h=shell::section580(u,face)*thick;
            if(u>hinge)axis=(shell::section580(hinge,1)+shell::section580(hinge,-1))*.5;
        }else h=face*thick*(1.-u)*std::sqrt(u)*(1.084+.68*u-.83*u*u)+face*.0009*u;
        double x=.25-u;
        auto rotate=[&](double a,double pivot,double z){
            double x0=x-pivot,z0=h-z;
            x=pivot+x0*cos(a)-z0*sin(a);
            h=z+x0*sin(a)+z0*cos(a);
        };
        if(tab!=0.&&u>.902)rotate(tab,.25-.902,0.);
        if(u>hinge&&angle!=0.)rotate(angle*arc(hinge,hinge+.014,u),.25-hinge,axis);
        return centre+fore*(x*chord)+up*(h*chord);
    }
    A normal(double u,int face)const{
        if(u==0.)return fore;
        auto d=point(std::min(1.,u+.00045),face)-point(std::max(0.,u-.00045),face);
        A n=up*(-d.dot(fore))+fore*d.dot(up);
        // Spanwise slope is already built into the wing basis. The taper
        // of the fin thickness is small but noticeable at the fillet.
        if(id==Part::Fin)n.z+=face*n.length()*.025;
        return n.unit()*face;
    }
};
constexpr double stretches[]={.27,.47,.56,.67,.83,1.,1.22,1.62,2.,2.26,2.78,3.2,3.62,4.,4.40,4.66,5.06,5.48,5.92,6.34,6.86,7.35,7.86,8.18,8.375,8.401,8.455,8.472,8.490,8.53,8.581,8.632,8.67,8.692,8.7};
constexpr double stabiliser[]={.0,.082,.135,.344,.550,.770,.91,1.21,1.45,1.598,1.665,1.69};
constexpr double rudderZ[]={-.245,-.195,-.151,-.099,-.052,.032,.079,.137,.181,.232,.276,.324,.369,.414,.460,.504,.552,.604,.644,.700,.737,.794,.838,.886,.936,.977,1.028,1.076,1.116,1.167,1.211,1.226,1.264};
inline A colour(Builder& b,const Rib& rib,double u,int face){
    const double y=rib.station;
    if(rib.id==Part::Wing){
        if(b.diagnostics>0&&b.diagnostics<=5)return b.colourAt(y*ship::halfSpan/grob::halfSpan,rib.side);
        if(y>=8.49)return face<0&&y<8.67?indigo:signal;
        if(y>=8.455&&y<8.472&&face<0)return signal;
        if(y>=8.375&&y<8.401&&face<0)return indigo;
        if(y>aileronStart&&y<aileronEnd&&u>=rib.hinge){
            return u-rib.hinge<.0059?seam:bright;
        }
        if(y<.8)return gel*(.836+.164*arc(.40,.8,y));
    }else if(rib.id==Part::Fin&&u>=rib.hinge){
        if(u-rib.hinge<.006)return seam;
        // Eight bands across the movable surface. Wider last band wraps
        // the swept point at the bottom of the rudder.
        int k=int(std::floor((y+.194)*10.88));
        if(y<-.151||(k>=1&&k%2==1&&k<=13))return signal;
        return bright;
    }else if(rib.id==Part::Tail){
        if(u>rib.hinge&&u-rib.hinge<.0058)return seam;
        if(y>1.665)return signal;
        if(u>.902&&u<.91&&rib.side>0&&y>.135&&y<.91)return seam;
    }
    return gel;
}
template<size_t N>
void foil(Builder& b,Part type,int side,const double(&stations)[N]){
    using Row=std::array<Vertex,38>;
    Row last[2]{},row[2]{};
    bool oldMotion=false;
    for(size_t k=1;k<N;++k){
        const double low=stations[k-1],high=stations[k],mid=.5*(low+high);
        bool moves=type==Part::Wing?(mid>aileronStart&&mid<aileronEnd):
             type==Part::Tail?(mid>.135&&mid<.91):true;
        Rib a(type,low,side,b.f,moves),d(type,high,side,b.f,moves),w(type,mid,side,b.f,moves);
        auto profile=[&](const Rib& r,int face,Row& into){
            const double h=r.hinge;
            const double nodes[]={0.,.001,.003,.006,.011,.02,.034,.056,.084,.12,.162,.21,.262,.32,.38,.44,.50,.56,.62,
            .62+(h-.62)*.47,h-.012,h,h+.005,h+.016,h+.034,h+(.902-h)*.7,.902,.909,.937,.966,.988,1.};
            constexpr int length=sizeof(nodes)/sizeof(double);
            for(int i=0;i<length;++i){
                double u=nodes[i];
                auto p=r.point(u,face);
                into[i]=b.point(p,r.normal(u,face),white);
            }
            return length;
        };
        for(int j=0;j<2;++j){
            int face=j?-1:1;
            if(k==1||moves!=oldMotion)profile(a,face,last[j]);
            int size=profile(d,face,row[j]);
            for(int i=1;i<size;++i){
                const double code=i==22?w.hinge+.002:i>22?w.hinge+.022:0.;
                auto paint=colour(b,w,i==27?.905:code,face);
                b.paintedQuad(last[j][i-1],row[j][i-1],row[j][i],last[j][i],paint);
            }
            if(j){
                const int end=size-1;
                b.paintedQuad(last[0][end],row[0][end],row[1][end],last[1][end],colour(b,w,1.,face)*.77);
                auto tip=[&](const Rib& r,int normal){
                    A n=type==Part::Fin?top*normal:stb*(side*normal);
                    for(int l=0;l<24;++l){
                        double x=l/24.,y=(l+1)/24.;
                        b.panel(r.point(x,1),r.point(y,1),r.point(y,-1),r.point(x,-1),n,
                            colour(b,w,x,1)*.82);
                    }
                };
                if(k==1||moves!=oldMotion)tip(a,-1);
                if(k+1==N||((high==aileronStart||high==aileronEnd)&&type==Part::Wing))tip(d,1);
                if(type==Part::Wing&&(low==aileronStart||low==aileronEnd)){
                    for(int q:{-1,1})b.tube(a.point(a.hinge,q),a.point(.998,q),.0023,seam,5);
                }
            }
        }
        last[0]=row[0];last[1]=row[1];oldMotion=moves;
    }
}
void airbrake(Builder& b,int side){
    double travel=b.f.surfaces.brake;
    auto edge=[&](double y,double u){return Rib(Part::Wing,y,side,b.f,false).point(u,1)+top*.0025;};
    auto p=edge(brakeStart,.461),q=edge(brakeEnd,.461),span=q-p;
    auto vertical=(top-stb*span.z*(1./span.y)).unit();
    auto piece=[&](double lift,double height,double depth,A colour,double reach=1.){
        plank(b,(p+q)*.5+vertical*lift,span*(.5*reach),fwd*depth,vertical*height,colour);
    };
    piece(-.0024,.003,.039,seal);
    if(travel>.005){
        for(double u:{.122,.482,.878}){
            A foot=p+span*u,head=foot+vertical*(.183*travel);
            b.tube(foot,head,.009,steel,8);
            b.tube(foot+span*(.086*side),head,.005,midnight,6);
        }
        piece(.052*travel,.041*travel,.005,vermilion*.68,.964);
        piece(.139*travel,.042*travel,.005,vermilion,.98);
        piece(.096*travel,.003,.012,steel*.64,.955);
    }
    piece(.0002+.185*travel,.0024,.033,gel,.994);
    for(double v:{.034,.484,.966})
        b.oval(p+span*v+vertical*(.0023+.185*travel),{.004,.004,.0017},steel,6,3);
}


// Split a common grid at every window boundary so there is no opaque
// duplicate body under the windows. Each pillar moves along the length
// of the shell with height. The front pane runs continuously over the nose.
enum class Pass {Skin,Inside,Glass,Cast};
void hull(Builder& b,Pass pass){
    constexpr double sections[]={-4.71,-4.68,-4.61,-4.55,-4.46,-4.34,-4.21,-4.10,-3.94,-3.8,-3.65,-3.42,
      -3.23,-3.04,-2.86,-2.68,-2.47,-2.25,-2.08,-1.94,-1.76,-1.61,-1.48,-1.35,-1.23,-1.1,-1.,-.902,-.801,
      -.70,-.608,-.546,-.445,-.338,-.275,-.215,-.147,-.073,.026,.127,.226,.326,.424,.526,.554,.592,.654,.697,
      .787,.860,.933,1.,1.06,1.116,1.124,1.18,1.234,1.29,1.375,1.464,1.57,1.666,1.763,1.868,1.952,2.009,2.06,2.103,2.134,2.154,2.17,2.183,2.20};
    // -1 keel to 0 maximum breadth. Windscreen base at .068 and sliding
    // window crown at .785. Sills dip slightly at the aft glass.
    constexpr double levels[]={-1.,-.965,-.931,-.893,-.846,-.796,-.743,-.681,-.621,-.56,-.498,-.435,-.374,-.331,-.298,
       -.27,-.242,-.21,-.183,-.155,-.12,-.090,-.071,-.042,0.,.024,.042,.056,.068,.078,.102,.15,.204,.265,.328,
       .394,.458,.522,.58,.638,.692,.74,.764,.785,.812,.85,.888,.926,.964,1.};
    auto sweep=[](double x,double t){
        if(x<-.902||x>1.18)return x;
        double u=arc(.064,.82,t);
        // Lead side-light pillar sweeps aft and rear pillar gently forward.
        if(t>0.){
            double edge=arc(.068,.137,t)*(1.-arc(.715,.79,t));
            double corner=(1.-edge)*.033;
            auto ramp=[](double l,double h,double z){return clamp01((z-l)/(h-l));};
            double rear=ramp(-.902,-.608,x)*(1.-ramp(-.608,-.215,x));
            double pillar=ramp(-.546,-.215,x)*(1.-ramp(-.147,.226,x));
            double wind=ramp(.026,.526,x)*(1.-ramp(.654,1.124,x));
            double rail=ramp(1.,1.116,x)*(1.-ramp(1.124,1.18,x));
            double shift=rear*(-.239*u+.038*edge)+pillar*(.083*u)+wind*(-.139*u)-rail*(.025*u);
            if(x==-.215||x==.526)shift-=corner;
            if(x==-.147||x==-.608)shift+=corner;
            // Share the rounding with the adjacent paint line, without
            // collapsing the narrow jamb on the other side of the line.
            if(x==.654)shift+=.012*(1.-edge);
            return x+shift;
        }
        double c=.026*(1.-arc(-.298,-.241,t)+arc(-.119,-.071,t));
        if(x==.697)return x+c;
        if(x==1.06)return x-c;
        return x;
    };
    auto point=[&](double x,double t,int side,bool glass,A paint){
        auto s=shell::at(sweep(x,t));
        double a=t*pi*.5;
        // The cowl split and cockpit rail follow a level datum, tapering
        // out into the boom. Ease out the remapping at top and bottom.
        double level=arc(-1.25,-.55,x)*(1.-arc(1.92,2.165,x));
        if(t>=0.){
            double target=std::min(s.top-.01,.113-.028*arc(.65,1.13,x));
            a+=level*(shell::angle(s,target)-.068*pi*.5)*(t<.068?t/.068:(1.-t)/.932);
        }else{
            double lower=shell::angle(s,std::max(s.bottom+.005,-.258));
            double upper=shell::angle(s,std::min(s.waist-.005,-.052));
            double basic=t<-.298?lerp(-pi*.5,lower,(t+1.)/.702):
                         t<-.071?lerp(lower,upper,(t+.298)/.227):upper*(-t/.071);
            a=lerp(a,basic,level);
        }
        auto p=shell::section(s,a,side),n=shell::normal(s,a,side);
        if(pass==Pass::Inside){p=p-n*.014;n=n*-1.;}
        return b.point(p,n,paint,glass);
    };
    for(int side:{-1,1}){
        for(unsigned i=1;i<sizeof(sections)/sizeof(*sections);++i){
            const double x0=sections[i-1],x1=sections[i],mid=(x0+x1)*.5;
            if((pass==Pass::Glass||pass==Pass::Inside)&&(mid< -1.17||mid>1.22))continue;
            for(unsigned j=1;j<sizeof(levels)/sizeof(*levels);++j){
                double t0=levels[j-1],t1=levels[j],t=(t0+t1)*.5;
                const bool front=mid>.654&&mid<1.116&&t>.068;
                const bool door=mid>-.147&&mid<.526&&t>.068&&t<.785;
                const bool rear=mid>-.608&&mid<-.215&&t>.068&&t<.764;
                const bool lower=mid>.697&&mid<1.06&&t<-.071&&t>-.298;
                const bool opened=front||door||rear||lower;
                bool inside=pass==Pass::Inside;
                if(pass!=Pass::Cast&&opened!=(pass==Pass::Glass))continue;
                if(inside&&t<-.374)continue;
                bool hood=mid>1.124&&mid<2.103&&t>.068;
                const bool lowerSplit=mid>1.116&&mid<1.124;
                const bool dark=mid>-.70&&mid<1.124&&t>.056&&t<.068;
                A paint=inside?(t>0.?sill:dusk):(lowerSplit?seam:hood?vermilion:dark?seal:gel);
                if(inside)paint=paint*(.68+.26*std::abs(t));
                b.quad(point(x0,t0,side,opened,paint),point(x1,t0,side,opened,paint),
                       point(x1,t1,side,opened,paint),point(x0,t1,side,opened,paint));
            }
        }
        // Glazing rubber and the bevel from the outer skin to the lining.
        if(pass==Pass::Skin||pass==Pass::Inside){
            bool inside=pass==Pass::Inside;
            auto rail=[&](double x,double t,double u,double v,int n,double radius=.007){
                auto at=[&](double k){
                    Vertex h=point(lerp(x,u,k),lerp(t,v,k),side,false,sill);
                    A p{h.p.x,h.p.y,h.p.z};
                    return b.eye+A{p.dot(b.f.forward),p.dot(b.f.right),p.dot(b.f.up)};
                };
                A p=at(0.);
                for(int k=1;k<=n;k++){
                    auto q=at(double(k)/n);
                    b.tube(p,q,radius,inside?seal:carbon,7);p=q;
                }
            };
            for(double p:{-.608,-.215,-.147,.526,.654,1.116})
                rail(p,.068,p,p>=.654?1.:p<-.150?.764:.785,19,inside?.009:.0062);
            rail(-.608,.764,-.215,.764,10);
            rail(-.147,.785,.526,.785,11);
            rail(-.608,.068,-.215,.068,11);
            rail(-.147,.068,.526,.068,12);
            rail(.654,.068,1.116,.068,10);
            for(double p:{.697,1.06})rail(p,-.298,p,-.071,8);
            for(double h:{-.298,-.071})rail(.697,h,1.06,h,9);
            if(!inside){
                rail(.592,.010,.592,.887,17,.0022);
                rail(-.215,.010,-.215,.887,17,.0022);
                rail(-.215,.887,.592,.887,15,.0022);
                auto a=shell::skin(.044,.081,side,.009);
                b.oval(a,{.065,.011,.013},midnight,10,4);
                b.tube(a-fwd*.042+stb*(.011*side),a+fwd*.050+stb*(.011*side),.0065,steel,7);
            }
        }
    }
}

// Registration is built from strokes in a local, upright sans. Every
// stroke is bent onto the tapered shell, including the inner radii.
template<class F> void inscription(Builder& b,F place,A colour){
    auto line=[&](double x,double y,double u,double v,double w=.145){
        double l=std::hypot(u-x,v-y);
        if(l<1.e-6)return;
        double dx=(y-v)*w/(2.*l),dy=(u-x)*w/(2.*l);
        int n=std::max(1,int(std::ceil(l*7.)));
        auto at=[&](double t,double side){
            auto q=place(lerp(x,u,t)+side*dx,lerp(y,v,t)+side*dy);
            return b.point(q.first,q.second,colour);
        };
        for(int k=0;k<n;++k){
            double a=double(k)/n-.007,d=double(k+1)/n+.007;
            b.quad(at(a,-1.),at(d,-1.),at(d,1.),at(a,1.));
        }
    };
    auto open=[&](double x,bool g){
        for(int j=0;j<24;++j){
            double a=(.222+j*(1.59/24.))*pi,d=a+1.59*pi/24.;
            if(g&&j>=21)break;
            line(x+.34*cos(a),.50+.43*sin(a),x+.34*cos(d),.50+.43*sin(d),.151);
        }
        if(g){
            line(x+.318,.510,x+.318,.132);
            line(x+.39,.466,x+.018,.466);
            line(x+.318,.175,x+.038,.073);
        }
    };
    open(.423,true);line(.963,.414,1.299,.414);
    open(1.827,false);
    for(double x:{2.461,3.026,3.397})line(x,0.,x,1.);
    line(2.461,.525,3.026,.525);open(4.158,true);
}
void livery(Builder& b,int side){
    auto skin=[&](double x,double z){return shell::skin(x,z,side,.0028);};
    for(auto range:{std::pair<double,double>{-4.427,-3.230},{-2.184,2.116}}){
        for(int row:{-1,0,1}){
            auto edge=[&](double u,int q){
                double z=(.0380*row+.0007)+(row?.0057:.019)*q;
                double x=lerp(range.first,range.second,u);
                if(x<-4.18)x-=(z+.043)*.615*clamp01((-x-4.18)/.235);
                z+=.0025*x;
                return b.point(skin(x,z),shell::normal(x,z,side),row?signal:indigo);
            };
            for(int i=0;i<87;++i){
                double a=i/87.,c=(i+1)/87.;
                b.quad(edge(a,-1),edge(a,1),edge(c,1),edge(c,-1));
            }
        }
    }
    inscription(b,[&](double u,double v){
        double x=-2.706+side*.215*(u-2.29),z=.0025*x+.190*(v-.5);
        return std::make_pair(skin(x,z),shell::normal(x,z,side));
    },signal);
    // Fuel filler, aerial base, cowl fasteners and the exhaust shroud.
    for(double x:{1.155,1.279,1.412,1.56,1.716,1.865,1.995,2.064}){
        b.oval(skin(x,-.063),{.0058,.0026,.0058},steel,6,4);
        b.oval(skin(x,-.063)+stb*(side*.002),{.002,.002,.002},carbon,5,3);
    }
    if(side<0){
        A q=skin(-.741,.306),n=shell::normal(-.741,.306,side);
        b.tube(q,q+n*.012,.044,steel,14);
        b.oval(q+n*.011,{.044,.018,.029},dusk,12,5);
        b.tube({1.444,-.183,-.309},{1.365,-.242,-.462},.033,steel*.55,12);
        b.oval({1.364,-.242,-.460},{.027,.028,.014},soot,10,4);
    }
    for(int j=0;j<3;++j){
        auto p=skin(1.202+.069*j,-.254),q=skin(1.25+.069*j,-.156);
        b.tube(p,q,.011,midnight,7);
        b.tube(p+fwd*.013,q+fwd*.013,.0085,seam,6);
    }
    A n=A{1.,side*.50,.068}.unit();
    A h=n.cross(top).unit(),origin{2.138,.178*side,.064};
    auto aperture=[&](A o,double iw,double ih,A paint){
        auto p=[&](double a){
            double v=sin(a),u=cos(a);
            return o+h*(iw*std::copysign(std::pow(std::abs(u),.66),u))
                    +top*(ih*std::copysign(std::pow(std::abs(v),.68),v));
        };
        for(int j=0;j<22;++j)b.tri(b.point(o,n,paint),b.point(p(2*pi*j/22.),n,paint),b.point(p(2*pi*(j+1)/22.),n,paint));
    };
    aperture(origin+n*.041,.072,.083,bright);
    aperture(origin+n*.043,.066,.077,seal);
    aperture(origin+n*.045,.059,.068,carbon*.44);
    for(int j=-2;j<3;++j){
        A p=origin+n*.046+top*(.022*j);
        b.tube(p-h*.046,p+h*.046,.0029,steel*.35,5);
    }
}
void underwing(Builder& b){
    inscription(b,[&](double x,double z){
        double y=1.568+x*.530;
        Rib r(Part::Wing,y,-1,b.f,false);
        double u=.675-.437*z;
        auto n=r.normal(u,-1);
        return std::make_pair(r.point(u,-1)+n*.0028,n);
    },signal);
}


// The spinner and backplate are separate from the cowling. The two blades
// share shaft and pitch state with the engine and use the actual azimuth
// below starter speed. Above it the exposure integrates blade passage.
void spinner(Builder& b){
    struct Arc {double x,r;A c;};
    constexpr Arc arcs[]={{2.166,.115,dusk},{2.184,.133,dusk},{2.198,.137,seal},{2.202,.14,gel},
        {2.222,.141,gel},{2.269,.137,gel},{2.316,.129,gel},{2.358,.119,gel},{2.405,.103,gel},
        {2.441,.088,gel},{2.475,.071,gel},{2.502,.055,gel},{2.528,.036,gel},{2.542,.023,gel},{2.55,0,gel}};
    for(int k=1;k<int(sizeof(arcs)/sizeof(*arcs));++k){
        auto at=[&](int j,int p){
            const auto &cur=arcs[j],&lo=arcs[std::max(0,j-1)],&hi=arcs[std::min(j+1,int(sizeof(arcs)/sizeof(*arcs))-1)];
            double theta=2*pi*p/42.;
            A n{0,cos(theta),sin(theta)};
            return b.point(A{cur.x,0,propellerZ}+n*cur.r,
              (n*(hi.x-lo.x)+fwd*(lo.r-hi.r)).unit(),arcs[k].c);
        };
        for(int p=0;p<42;++p)b.quad(at(k-1,p),at(k-1,p+1),at(k,p+1),at(k,p));
    }
}
void screw(Builder& b,bool transparent){
    const auto& e=b.f.tourer.engine;
    constexpr int N=17;
    constexpr double r[N]={.122,.147,.18,.238,.315,.404,.506,.595,.667,.697,.728,.749,.766,.778,.792,.798,.8};
    constexpr double w[N]={.059,.065,.078,.097,.113,.124,.124,.111,.095,.088,.080,.074,.068,.063,.048,.023,0.};
    constexpr A root{propellerX,0.,propellerZ};
    auto twist=[&](int j){
        return lerp(std::atan2(.139+.050*e.coarse,r[j])+.034+.122*(1.-r[j]),1.53,e.feather);
    };
    if(transparent){
        if(e.rpm<480.)return;
        RotorExposure exposure(e.rpm);
        std::array<Vertex,N> last{},row{};
        for(int k=0;k<=100;++k){
            double a=2*pi*k/100.,cs=cos(a),sn=sin(a),d=exposure.at(a-e.azimuth);
            A normal{0,cs,sn},along{0,-sn,cs};
            for(int j=0;j<N;++j){
                double twistAngle=twist(j),radius=r[j];
                auto n=fwd*cos(twistAngle)-along*sin(twistAngle);
                A p=root+normal*radius;
                A ray=(p-b.eye).unit();
                double dot=ray.dot(n);
                double coverage=d*std::min(2.25,std::sqrt((dot*dot+.014)/(ray.x*ray.x+.021)))*w[j]/(pi*radius);
                row[j]={rgb(b.world(p-b.eye)),rgb(b.world(n)),{float(std::min(.92,coverage)),float(radius/.80),
                        float((j==9||j==10||j==12||j==13)?1:0)},5.25f};
                if(k&&j)b.quad(last[j-1],row[j-1],row[j],last[j]);
            }
            last=row;
        }
        return;
    }
    if(e.rpm>=480.)return;
    for(int side:{-1,1}){
        auto radial=A{0,cos(e.azimuth),sin(e.azimuth)}*side;
        auto u=A{0,-radial.z,radial.y};
        b.oval(root+radial*.125,{.048,.041,.041},seal,12,6);
        for(int q:{-1,1}){
            Vertex last[11]{};
            for(int j=0;j<N;++j){
                double t=twist(j);
                A fore=fwd*sin(t)+u*cos(t),n=fwd*cos(t)-u*sin(t);
                A p=root+radial*r[j]+u*(.008-.024*r[j]);
                A paint=j>=11?A{.987,.680,.106}:j<3?seal:j<6?gel:j==6?seal:A{.761,.782,.817};
                Vertex prev{},before{};
                for(int i=0;i<=10;++i){
                    const double a=pi*i/10.,x=.5*cos(a);
                    A v=p+fore*(x*w[j])+n*(w[j]*(.070*q*sin(a)+.012*(1.-x*x*4.)));
                    A normal=(fore*(.14*cos(a))+n*(q*sin(a))).unit();
                    auto now=b.point(v,normal,white);
                    if(j&&i)b.paintedQuad(before,last[i],now,prev,paint);
                    before=last[i];last[i]=prev=now;
                }
            }
        }
    }
}
void spat(Builder& b,A centre){
    struct Shoe {double x,w,t,z;};
    constexpr Shoe rows[]={{-.347,.001,.004,.030},{-.328,.027,.027,.031},{-.288,.052,.060,.034},
        {-.209,.079,.103,.048},{-.108,.096,.134,.061},{-.009,.106,.141,.072},{.082,.105,.134,.063},
        {.143,.099,.105,.039},{.184,.085,.077,.009},{.211,.054,.053,-.024},{.217,.002,.012,-.038}};
    constexpr int N=sizeof(rows)/sizeof(*rows);
    for(int side:{-1,1}){
        auto pt=[&](int i,int j){
            double a=j*pi*.5/10.;
            auto& r=rows[i];auto& low=rows[std::max(0,i-1)];auto& hi=rows[std::min(N-1,i+1)];
            double slope=((low.w-hi.w)*cos(a)+(low.z-hi.z+sin(a)*(low.t-hi.t))*sin(a))/(hi.x-low.x);
            A n=A{slope,side*cos(a),sin(a)}.unit();
            return b.point(centre+A{r.x,r.w*side*cos(a),r.z+r.t*sin(a)},n,white);
        };
        auto edge=[&](int i,double z){
            auto& r=rows[i];
            return b.point(centre+A{r.x,r.w*side,lerp(-.073+.083*arc(.12,.351,-r.x),r.z,z)},
                           A{0.,double(side),0.},white);
        };
        for(int j=1;j<N;++j){
            for(int i=0;i<10;++i)b.quad(pt(j-1,i),pt(j-1,i+1),pt(j,i+1),pt(j,i));
            for(int k=0;k<5;++k){
                constexpr double h[6]={0.,.09,.136,.205,.23,1.};
                A c=k==1?indigo:k==3?signal:gel;
                b.paintedQuad(edge(j-1,h[k]),edge(j,h[k]),edge(j,h[k+1]),edge(j-1,h[k+1]),c);
            }
            A q=centre+A{rows[j].x,0.,-.066+.083*arc(.12,.351,-rows[j].x)};
            A o=centre+A{rows[j-1].x,0.,-.066+.083*arc(.12,.351,-rows[j-1].x)};
            b.panel(o,q,q+stb*(side*rows[j].w),o+stb*(side*rows[j-1].w),top*-1.,seam);
        }
        b.oval(centre+A{0.,side*.107,-.001},{.029,.005,.029},bright,12,6);
        b.oval(centre+A{0.,side*.112,-.001},{.006,.004,.006},steel,9,5);
    }
}
void wheels(Builder& b){
    const auto& carriage=b.f.tourer.gear;
    for(int side:{-1,1}){
        double defl=std::min(.115,carriage.compression[side>0?1:0]);
        A hub{mainX,side*track*.5,mainZ+defl*.71};
        // Fair the cantilever legs into the spats. The contact solver
        // divides the compliance between tyre squash and the leaf spring.
        A low=hub+A{.016,-side*.020,.169},high{.306,.363*side,-.289};
        A n=(high-low).unit(),across=n.cross(fwd).unit();
        for(int k=0;k<14;++k){
            auto leg=[&](double u,int i){
                double a=2*pi*i/14.;
                A centre=high+(low-high)*u;
                A d=(fwd*cos(a)+across*(sin(a)*.45))*.087*(1.-u*.29);
                return b.point(centre+d,(fwd*(cos(a)*.45)+across*sin(a)).unit(),gel);
            };
            b.quad(leg(0,k),leg(1,k),leg(1,k+1),leg(0,k+1));
        }
        b.oval(high,{.132,.091,.068},gel,12,6);
        b.oval(low,{.078,.054,.043},gel,12,6);
        size_t from=b.m.size();
        wheel(b,hub,mainR,26,true);
        // Flatten just the loaded tyre crown at the ground, leaving
        // the wheel centre and the upper half exactly concentric.
        A origin=b.world(hub-b.eye);
        for(size_t k=from;defl>.0001&&k<b.m.size();++k){
            auto& p=b.m[k].p;
            A v{p.x,p.y,p.z};
            double up=(v-origin).dot(b.f.up);
            if(up< -mainR+.29*defl)p=rgb(v+b.f.up*(-mainR+.29*defl-up));
        }
        spat(b,hub);
    }
    A hub{rearX,0.,rearZ+std::min(.096,carriage.compression[2])};
    b.tube({-3.932,0,-.196},hub+A{.081,0,.128},.022,steel*.66,10);
    b.tube({-4.014,0,-.189},hub+A{.08,0,.126},.014,carbon,7);
    A rotation{cos(carriage.steer),sin(carriage.steer),0.};
    A cross{-rotation.y,rotation.x,0.};
    b.oval(hub+A{.080,0,.128},{.038,.031,.037},steel,10,5);
    auto first=b.m.size();
    wheel(b,hub,rearR,22,false);
    auto o=b.world(hub-b.eye);
    auto yaw=[&](A relative){
        return b.world(rotation*relative.dot(b.f.forward)+cross*relative.dot(b.f.right)+top*relative.dot(b.f.up));
    };
    for(auto k=first;k<b.m.size();++k){
        auto& v=b.m[k];
        v.p=rgb(o+yaw(A{v.p.x,v.p.y,v.p.z}-o));
        v.n=rgb(yaw({v.n.x,v.n.y,v.n.z}));
    }
    for(int side:{-1,1}){
        auto end=hub+cross*(side*.048);
        for(int j=0;j<5;++j){
            double a=carriage.angle[2]+j*2.*pi/5.;
            b.oval(hub+cross*(side*.032)+rotation*(.044*cos(a))+top*(.044*sin(a)),{.007,.004,.007},seal,6,3);
        }
        b.tube(hub+A{.082,0,.13}+cross*(side*.025),end,.011,steel,8);
        b.oval(end,{.016,.013,.016},dusk,9,4);
    }
}

void fittings(Builder& b){
    hull(b,Pass::Skin);spinner(b);
    b.oval({.347,0,.675},{.073,.039,.021},bright,12,5);
    plank(b,{.327,0,.718},{.028,0,0},{0,.009,0},{-.018,0,.049},gel);
    b.tube({.302,0,.758},{.279,0,.925},.0026,steel,6);
    for(int side:{-1,1}){
        livery(b,side);
        // Wing root fairing, following the camber line aft. The width
        // shrinks behind the spar and meets the curve of the tail cone.
        auto point=[&](double x,double v){
            auto rib=Rib(Part::Wing,.64,side,b.f,false);
            double u=clamp01((datum-x)/rib.chord);
            double h=rib.point(u,1).z-.006;
            double z=h+.084*v*v*arc(-1.16,-.78,x)*(1.-arc(.17,.33,x));
            auto inner=shell::skin(x,z,side);
            double bevel=arc(-1.17,-.76,x);
            return b.point(A{x,lerp(side*(.46+.222*bevel),inner.y*.97,v),z},A{0,side*.85*v,1}.unit(),gel*(1.-.09*v));
        };
        for(int i=0;i<27;++i)for(int j=0;j<7;++j){
            double a=lerp(-1.045,.304,i/27.),d=lerp(-1.045,.304,(i+1)/27.);
            b.quad(point(a,j/7.),point(d,j/7.),point(d,(j+1)/7.),point(a,(j+1)/7.));
        }
    }
    b.oval({-4.93,0,tailHeight-.055},{.296,.097,.092},gel,18,7);
    b.tube({-4.706,0,1.147},{-4.269,0,1.478},.0075,steel,8);
    b.tube({-4.268,0,1.478},{-4.105,0,1.478},.006,seal,8);
    b.oval({-4.697,0,1.153},{.037,.033,.032},seal);
    b.tube({-4.91,0,1.271},{-4.94,0,1.545},.0037,steel,6);
    b.oval({-5.21,0,1.252},{.079,.043,.038},gel,12,5);
    b.oval({-5.27,0,1.25},{.028,.027,.026},{.832,.246,.158},10,5);
    b.oval({-5.291,0,1.25},{.013,.019,.019},bright,9,4);
}


// Seats, headset and belt hardware are visible through the side lights.
// Only the right-hand occupant is present in the left-seat view.
void seat(Builder& b,int side){
    A p{.011,side*.252,-.284},cloth{.172,.222,.268},piping{.284,.331,.364};
    b.oval(p,{.288,.211,.069},cloth,15,7);
    b.oval(p+A{-.166,0,.282},{.092,.203,.335},cloth,15,9,-.22);
    b.oval(p+A{-.242,0,.603},{.084,.133,.132},cloth,13,7,-.19);
    for(int k:{-1,1}){
        b.oval(p+A{-.068,k*.186,.233},{.085,.033,.255},piping,12,7,-.23);
        b.tube(p+A{.231,k*.124,.034},p+A{-.138,k*.168,.039},.006,piping,6);
        b.tube(p+A{-.123,k*.145,.535},p+A{-.209,k*.095,.61},.017,seal,6);
    }
    for(int j=0;j<6;++j){
        A row=p+A{-.191+.016*j,0,.48-.067*j};
        b.tube(row-stb*.154,row+stb*.154,.004,piping,6);
    }
}
// Shoulder, chest and lap use the same cross-sections for the jumper
// and the two lengths of webbing. Rows run up the back, over the crest
// and down to the lap. A little relief at the edges avoids hard seams.
void clothedTorso(Builder& b,A p,A fabric){
    struct Row {double x,z,width,belt;};
    constexpr Row rows[]={
      {-.116,-.575,.155,0.},{-.139,-.402,.161,0.},{-.150,-.273,.165,.119},
      {-.145,-.206,.169,.119},{-.128,-.168,.171,.117},{-.098,-.147,.174,.114},
      {-.061,-.137,.176,.110},{-.025,-.137,.178,.107},{.009,-.145,.179,.105},
      {.040,-.164,.181,.101},{.062,-.191,.181,.098},{.076,-.223,.181,.094},
      {.091,-.264,.177,.086},{.099,-.303,.172,.078},{.104,-.352,.168,.069},
      {.112,-.393,.165,.059},{.120,-.444,.163,.048},{.123,-.488,.163,.033},
      {.124,-.521,.164,.022},{.122,-.580,.161,0.},{.002,-.607,.159,0.}};
    constexpr int count=std::size(rows),segments=28;
    auto shape=[](Row r,double u){
        const double s=std::sqrt(std::max(0.,1.-u*u));
        const double crest=arc(-.328,-.145,r.z);
        const double axis=-.018-.031*crest;
        const double fold=.0016*std::sin(36.*u+22.*r.z)*s;
        return A{axis+(r.x-axis)*std::pow(s,.71)+fold,u*r.width,
             r.z-crest*(.024*u*u+.064*(1.-s))-.007*(1.-s)};
    };
    auto surface=[&](int j,double u,double lift,A shade){
        int before=(j+count-1)%count,after=(j+1)%count;
        A along=shape(rows[after],u)-shape(rows[before],u);
        A across=shape(rows[j],std::min(u+.004,1.))-shape(rows[j],std::max(u-.004,-1.));
        A n=along.cross(across).unit();
        return b.point(p+shape(rows[j],u)+n*lift,n,shade);
    };
    auto knitted=[&](int j,int k){
        double u=sin(pi*(k/double(segments)-.5));
        double crease=.042*cos(17.*u+.52*j)+.025*sin(41.*u-.77*j);
        double edge=std::abs(std::abs(u*rows[j].width)-rows[j].belt);
        double shadow=j>=2&&j<=18?.26*std::exp(-sq(edge/.029)):0.;
        return surface(j,u,0.,fabric*(.86+crease-shadow-.14*sq(u)));
    };
    for(int i=0;i<count;i++){
        int j=(i+1)%count;
        for(int k=0;k<segments;k++)b.quad(knitted(i,k),knitted(j,k),knitted(j,k+1),knitted(i,k+1));
        for(int side:{-1,1}){
            A normal=stb*side;
            b.tri(b.point(p+normal*.165-top*.357,normal,fabric*.56),
                  b.point(p+shape(rows[i],side),normal,fabric*.69),
                  b.point(p+shape(rows[j],side),normal,fabric*.69));
        }
    }
    for(int side:{-1,1}){
        auto belt=[&](int j,double v,A shade,double lift){
            auto r=rows[j];
            return surface(j,(side*r.belt+v*.020)/r.width,lift,shade);
        };
        for(int j=2;j<18;j++)for(int k=-3;k<3;k++){
            double a=k/3.,d=(k+1)/3.;
            A shade=midnight*.92;
            if(k==-3||k==2){shade=seam*.48;a=k==-3?-1.:.925;d=k==-3?-.925:1.;}
            else {if(k==-2)a=-.925;if(k==1)d=.925;}
            auto pt=[&](int i,double v){return belt(i,v,shade,.0052-.0017*v*v);};
            b.quad(pt(j,a),pt(j+1,a),pt(j+1,d),pt(j,d));
        }
    }
    A buckle=p+A{.132,0.,-.520};
    plank(b,buckle,fwd*.0045,stb*.046,top*.024,steel*.68);
    b.oval(buckle+fwd*.006,{.009,.027,.027},seal,10,6);
    b.oval(buckle+fwd*.011,{.006,.017,.017},vermilion*.86,10,5);
}
void crew(Builder& b,int side,bool withPortrait=false,bool shortArms=false){
    A p{-0.006,side*.252,side<0?.412:.39};
    A fabric=side<0?A{.234,.348,.445}:A{.570,.548,.458};
    A flesh{.717,.501,.386},hair=side<0?A{.170,.129,.100}:A{.306,.270,.208};
    clothedTorso(b,p,fabric);
    if(!withPortrait){
    b.oval(p+A{-.018,0,-.103},{.056,.052,.080},flesh*.80,12,6);
    b.oval(p,{.098,.077,.114},flesh,18,11,-.108);
    b.oval(p+A{.030,0,-.056},{.062,.057,.059},flesh*.94,14,8,-.048);
    b.oval(p+A{.092,0,-.016},{.017,.012,.026},flesh,9,6,-.25);
    b.oval(p+A{-.033,0,.029},{.083,.085,.105},hair,14,9,.105);
    b.oval(p+A{.023,0,.085},{.078,.073,.047},hair,12,7);
    b.tube(p+A{.098,-.011,-.052},p+A{.098,.011,-.052},.002,hair,5);
    b.tube(p+A{.095,-.024,.006},p+A{.095,.024,.006},.004,seal,6);
    }
    for(int k:{-1,1}){
        if(!withPortrait){
        b.oval(p+A{.088,.036*k,.006},{.011,.034,.022},indigo*.74,12,6,-.13);
        b.tube(p+A{.089,.067*k,.012},p+A{-.005,.078*k,-.008},.0038,seal);
        A phones=p+A{-.015,k*.082,-.003};
        b.oval(phones,{.054,.022,.065},carbon,12,8,-.14);
        b.oval(phones+stb*(k*.019),{.047,.023,.057},{.148,.202,.173},11,7,-.14);
        b.oval(phones+stb*(k*.040),{.013,.006,.014},steel,8,5);
        b.tube(phones+stb*(k*.035),p+A{-.005,k*.077,.103},.0065,steel,7);
        }
        if(!shortArms)b.oval(p+A{.010,k*.175,-.301},{.061,.059,.133},fabric,13,6,-.19);
        if(!shortArms)b.oval(p+A{.161,k*.138,-.405},{.137,.041,.049},flesh,12,6);
    }
    if(withPortrait)return;
    A a=p+A{-.005,-.077,.103};
    for(int j=1;j<=12;j++){
        double theta=pi*(1.-j/12.);
        A d=p+A{-.005,.077*cos(theta),.102+.042*sin(theta)};
        b.tube(a,d,.011,seal,8);a=d;
    }
    b.tube(p+A{0,-.105,-.036},p+A{.109,-.055,-.06},.0036,carbon,6);
    b.oval(p+A{.105,-.046,-.060},{.012,.018,.012},seal,9,5);
}
void interior(Builder& b){
    hull(b,Pass::Inside);
    // Closed firewall and trim around the lower windscreen. Terminate
    // the view inside the shell before the actual powerplant, spinner
    // and intake recesses, even when inspecting below the glare shield.
    for(int s:{-1,1}){
        auto cross=[&](double height,int side){
            auto p=shell::section(shell::at(1.112),height,side);
            return A{p.x,p.y*.987,p.z-.004};
        };
        for(int j=0;j<38;++j){
            auto u=cross((double(j)/38.-.5)*pi,s),v=cross(((j+1.)/38.-.5)*pi,s);
            A centre{1.112,0,-.075};
            A n{-1.,0.,0.};
            b.tri(b.point(centre,n,dusk*.43),b.point(u,n,seal),b.point(v,n,seal));
        }
        // Trim follows the fuselage so daylight does not leak between
        // the pedal boxes and the lower observation windows.
        for(int k=0;k<22;++k)for(int j=0;j<14;++j){
            auto trim=[&](int i,int r){
                double x=lerp(-.163,1.12,i/22.);
                auto p=shell::section(shell::at(x),(-1.+r*.655/14.)*pi*.5,s);
                auto n=A{0,-p.y,-p.z}.unit();
                return b.point(p+n*.014,n,dusk*.53);
            };
            b.quad(trim(k,j),trim(k+1,j),trim(k+1,j+1),trim(k,j+1));
        }
    }
    // The back wall closes the taper behind the baggage shelf.
    b.oval({-.912,0,-.003},{.13,.432,.428},dusk,18,11);
    plank(b,{-.597,0,.017},fwd*.235,stb*.419,top*.027,dusk*.59);
    b.oval({.4,0,-.37},{.718,.377,.052},seal,18,6);
    for(int k:{-1,1})seat(b,k);
}
void remotePanel(Builder& b){
    // The full moving panel is installed in the pilot station. An
    // independent view from outside only needs its hood and binnacles.
    plank(b,{.853,0,.089},fwd*.139,stb*.431,top*.12,A{.35,.19,.14});
    plank(b,{.71,0,.112},fwd*.005,stb*.424,top*.099,A{.885,.802,.606});
    plank(b,{.685,-.013,.188},fwd*.008,stb*.064,top*.097,carbon);
    b.oval({.85,0,.205},{.201,.473,.045},A{.355,.192,.158},20,7);
    for(int i=0;i<9;++i)for(double z:{.033,.145}){
        auto o=A{.711,.096*(i-4),z};
        b.oval(o,{.020,.041,.041},carbon,9,5);
        b.oval(o-fwd*.018,{.004,.034,.034},dusk,10,5);
    }
}
struct Fixed {
    Mesh rigid,liner,glazing,left,right,torso,seated,deck,alternate;
    Fixed(){
        Flight f;f.hdg=0.;f.setAxes();
        auto compile=[&](Mesh& m,auto make){
            Builder b(m,f,{},-1);
            make(b);
            // Zero heading maps forward to north, right to east.
            for(auto& v:m){std::swap(v.p.x,v.p.y);std::swap(v.n.x,v.n.y);}
        };
        compile(rigid,fittings);
        compile(liner,interior);
        compile(glazing,[](Builder& b){hull(b,Pass::Glass);});
        compile(left,[](Builder& b){crew(b,-1);});
        compile(right,[](Builder& b){crew(b,1);});
        compile(torso,[](Builder& b){crew(b,1,true);});
        compile(seated,[](Builder& b){crew(b,1,true,true);});
        compile(alternate,[](Builder& b){crew(b,1,false,true);});
        compile(deck,remotePanel);
    }
    static void render(Builder& b,const Mesh& source,bool pilot=false){
        size_t start=b.m.size();
        b.m.resize(start+source.size());
        for(size_t i=0;i<source.size();++i){
            auto& v=source[i];
            auto dst=b.point({v.p.x,v.p.y,v.p.z},{v.n.x,v.n.y,v.n.z},{v.c.x,v.c.y,v.c.z},v.kind>=4.);
            if(pilot&&v.kind>=4.){
                dst.kind=4.125f;
                dst.c={.212f,.285f,.334f};
            }
            b.m[start+i]=dst;
        }
    }
};
inline const Fixed& parts(){static const Fixed cache;return cache;}
void canopy(Builder& b,bool pilot){
    screw(b,true);
    Fixed::render(b,parts().glazing,pilot);
}
void passenger(Builder& b,const FlightPortrait& face,Mesh& buffer){
    // Reuse the existing fictional pilot portrait for the other seat.
    // Unindex only the small head. The LAK index buffer belongs to the
    // single-seat mould and is deliberately left out of this draw call.
    buffer.resize(face.mesh.size());
    const double yaw=.084+.112*sin(b.f.time*.24)+.076*b.f.bank;
    const A x{cos(yaw),sin(yaw),0},y{-sin(yaw),cos(yaw),0};
    auto rotate=[&](A q){return x*q.x+y*q.y+top*q.z;};
    A pivot{.557,0.,.393},dst{.006,.252,.377};
    for(size_t k=0;k<face.mesh.size();++k){
        auto& v=face.mesh[k];
        A p{v.p.x,v.p.y,v.p.z},n{v.n.x,v.n.y,v.n.z};
        double t=arc(.26,.36,p.z);
        A point=p-pivot;
        point=point+(rotate(point)-point)*t;
        n=n+(rotate(n)-n)*t;
        buffer[k]={rgb(b.world(dst+point-b.eye)),rgb(b.world(n)),v.uv,2.0625f};
    }
    for(auto k:face.order)b.m.push_back(buffer[k]);
}
void draw(Builder& b,bool pilot,const FlightPortrait* portrait,Mesh& scratch){
    const auto& fixed=parts();
    if(b.m.capacity()<b.m.size()+150000)b.m.reserve(b.m.size()+196608);
    for(auto side:{-1,1}){
        foil(b,Part::Wing,side,stretches);
        airbrake(b,side);
        foil(b,Part::Tail,side,stabiliser);
        auto p=Rib(Part::Wing,8.655,side,b.f,false).point(.119,1);
        b.oval(p,{.090,.044,.018},side<0?signal:A{.12,.68,.39},12,6);
        b.oval(p+fwd*.034,{.028,.035,.019},bright,9,5);
        A tail=Rib(Part::Wing,8.560,side,b.f,false).point(.909,-1);
        b.oval(tail,{.039,.031,.024},seal,10,5);
    }
    foil(b,Part::Fin,1,rudderZ);
    Fixed::render(b,fixed.rigid);
    Fixed::render(b,fixed.liner);
    if(!pilot){
        Fixed::render(b,fixed.left);
        Fixed::render(b,fixed.deck);
    }
    if(b.f.tourer.load.two()){
        if(portrait&&portrait->available()&&b.diagnostics==0&&(pilot||b.eye.length()<21.)){
            Fixed::render(b,pilot?fixed.seated:fixed.torso);
            passenger(b,*portrait,scratch);
        }else Fixed::render(b,pilot?fixed.alternate:fixed.right);
    }
    if(b.diagnostics<=0)underwing(b);
    screw(b,false);
    wheels(b);
    if(!pilot)canopy(b,false);
}

void silhouette(std::vector<Vec3>& shape,const Flight& f){
    auto world=[&](A p){return rgb(f.forward*(p.x+f.cgShift)+f.right*p.y+f.up*p.z);};
    auto panel=[&](A a,A b,A c,A d){
        Vec3 p=world(a),q=world(b),v=world(c),w=world(d);
        shape.insert(shape.end(),{p,q,v,p,v,w});
    };
    auto wing=[&](Part id,int side,const auto& cuts){
        for(unsigned j=1;j<std::size(cuts);++j){
            double r=cuts[j-1],s=cuts[j];
            bool live=id!=Part::Wing||(r>=aileronStart&&s<=aileronEnd);
            Rib a(id,r,side,f,live),b(id,s,side,f,live);
            for(int h:{-1,1}){
                double x=0.;
                for(double y:{.085,.33,.625,.844,1.}){
                    panel(a.point(x,h),b.point(x,h),b.point(y,h),a.point(y,h));x=y;
                }
            }
        }
    };
    constexpr double spanCuts[]={.2,.7,1.34,2.35,3.6,4.66,5.93,7.28,8.455,8.636,8.7};
    constexpr double tailCuts[]={0.,.3,.88,1.65,1.69};
    constexpr double finCuts[]={finBottom,.116,.617,1.193,tailHeight};
    for(int s:{-1,1}){
        wing(Part::Wing,s,spanCuts);
        wing(Part::Tail,s,tailCuts);
        for(int k=1;k<shell::count;++k)for(int j=0;j<10;++j){
            double a=(j*.1-.5)*pi,b=(j*.1-.4)*pi;
            panel(shell::section(shell::body[k-1],a,s),shell::section(shell::body[k],a,s),
                  shell::section(shell::body[k],b,s),shell::section(shell::body[k-1],b,s));
        }
        auto gear=A{mainX,s*track*.5,mainZ+f.tourer.gear.compression[s>0]};
        A upper{mainX,.36*s,-.356};
        panel(upper-fwd*.075,gear-fwd*.075,gear+fwd*.075,upper+fwd*.075);
        panel(gear-fwd*.32,gear+top*.205,gear+fwd*.19,gear-top*.167);
        panel(gear-stb*.086,gear+top*.205,gear+stb*.086,gear-top*.167);
        if(f.surfaces.brake>.06){
            A dl=Rib(Part::Wing,brakeStart,s,f,false).point(.461,1),
              dr=Rib(Part::Wing,brakeEnd,s,f,false).point(.461,1),
              v=top*(.182*f.surfaces.brake);
            panel(dl,dr,dr+v,dl+v);
        }
    }
    wing(Part::Fin,1,finCuts);
    if(f.tourer.engine.rpm<480.){
        auto u=f.tourer.engine.azimuth;
        A p{propellerX,0.,propellerZ},v{0.,cos(u)*.798,sin(u)*.798};
        A cross=fwd.cross(v)*.059;
        panel(p-v-cross,p-v+cross,p+v+cross,p+v-cross);
    }
    A hub{propellerX,0.,propellerZ};
    panel(hub-fwd*.12-top*.13,hub-fwd*.12+top*.13,hub+fwd*.265,hub+fwd*.145-top*.10);
}
} // namespace touringModel
