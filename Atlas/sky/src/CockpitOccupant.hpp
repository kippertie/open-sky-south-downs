#pragma once
// Section centres in the seated neutral pose. First thirteen stations also
// define the control-column clearance envelope in Tools/CheckCockpit.
struct LegRing {double y,x,z,width,height;};
constexpr LegRing leg[]={
    {-.122,.093,-.520,.092,.099},{-.010,.098,-.522,.087,.098},
    {.081,.106,-.516,.085,.090},{.123,.114,-.504,.079,.085},
    {.164,.119,-.484,.076,.081},{.231,.126,-.448,.069,.073},
    {.284,.130,-.416,.064,.072},{.323,.132,-.391,.061,.071},
    {.359,.134,-.370,.059,.070},{.394,.135,-.352,.056,.068},
    {.428,.134,-.336,.054,.066},{.452,.133,-.327,.053,.065},
    {.469,.132,-.324,.053,.064},{.489,.130,-.325,.053,.063},
    {.513,.130,-.330,.051,.060},{.539,.131,-.343,.050,.057},
    {.574,.131,-.368,.051,.056},{.601,.129,-.393,.054,.056},
    {.642,.125,-.429,.055,.056},{.690,.121,-.469,.050,.052},
    {.726,.118,-.497,.046,.048},{.770,.113,-.530,.043,.044},
    {.790,.111,-.542,.046,.045},{.809,.109,-.549,.046,.044},
    {.819,.108,-.553,.047,.046},{.823,.108,-.554,.046,.045},
    {.827,.108,-.555,.042,.040},{.838,.108,-.558,.035,.035}
};
namespace trousers {
constexpr int knee=12,divisions=42,cuffIndex=int(sizeof(leg)/sizeof(*leg))-1;
inline double fall(double a){return exp(-a*a);}
inline LegRing section(int i,double t){
    // Irregular section spacing calls for slopes in metres, not row index.
    auto a=leg[i],b=leg[i+1],l=leg[i?i-1:i],r=leg[std::min(cuffIndex,i+2)];
    auto sample=[&](double LegRing::*member){
        double d=b.y-a.y,m0=(b.*member-l.*member)*d/(b.y-l.y);
        double m1=(r.*member-a.*member)*d/(r.y-a.y);
        return a.*member + t*(m0+t*((3.-2.*t)*(b.*member-a.*member)
                                        +(t-2.)*m0+(t-1.)*m1));
    };
    return {a.y+(b.y-a.y)*t,sample(&LegRing::x),sample(&LegRing::z),
            sample(&LegRing::width),sample(&LegRing::height)};
}
// A handful of biased diagonal tucks. Keep the cloth taut over the
// convex kneecap and allow it to concertina behind and beside the joint.
inline Vertex sample(LegRing r,double s,int j){
    double t=j/double(divisions),a=2*pi*t,side=sin(a),top=cos(a);
    double y=r.y,front=std::max(0.,top),back=std::max(0.,-top);
    double outer=std::max(0.,side),inner=std::max(0.,-side);
    double kneecap=fall((y-.461)/.055)*fall((side+.08)/.57)*front;
    double vastus=fall((y-.382)/.069)*fall((side+.56)/.46)*front;
    double fold=0,shade=1;
    auto tuck=[&](double at,double width,double weight){
        double u=(y-at)/width;
        double crest=fall(u),undercut=fall((u+.98)*1.24);
        fold+=weight*(.0026*crest-.0018*undercut);
        shade+=weight*(.101*crest-.169*undercut);
    };
    tuck(.180+.069*side+.004*s,.017,outer+.30*front);
    tuck(.255-.047*side-.008*s,.015,inner+.52*front);
    tuck(.323+.059*side+.011*s,.014,.62*outer+.51*front);
    tuck(.394-.043*side-.009*s,.013,outer*outer+.42*inner+.24*front);
    tuck(.455+.032*side+.005*s,.012,inner*.81+.84*back);
    tuck(.502-.057*side-.009*s,.013,.89*back+.72*outer);
    tuck(.612+.028*side+.005*s,.018,.51+.33*inner);
    tuck(.749-.032*side-.007*s,.014,.86-.25*front);
    tuck(.784+.021*side+.003*s,.011,.78);
    // Short bias folds radiate from the stitching wherever the hip and
    // knee compress the denim. Keep the central knee under tension.
    double load=fall((y-.298)/.134),pull=fall((y-.455)/.057);
    double sideA=fall((side-.52)/.63)*front;
    double sideB=fall((side+.46)/.52)*front;
    tuck(.201-.051*side+.045*side*side-.019*s,.013,1.15*sideA*load);
    tuck(.252-.102*side-.011*s,.012,.91*sideA*load);
    tuck(.290+.063*side+.017*s,.015,1.36*sideB*load);
    tuck(.345+.018*side+.031*side*side-.015*s,.012,.93*sideB*load);
    tuck(.362+.033*side+.048*side*side+.010*s,.012,.88*sideA);
    tuck(.401-.049*side+.025*side*side+.016*s,.010,.79*sideB);
    tuck(.455+.014*side-.013*s,.010,.87*pull*outer*outer);
    tuck(.475+.043*side+.006*s,.011,.68*pull*inner*inner);
    // Two raised turned edges, with stress whitening on the exposed side.
    double seam=fall((side-.808)/.066)*front+fall((side+.808)/.068)*front;
    fold+=.00165*seam;
    shade*=.98+.13*seam;
    fold+=.0015*sin(5*a+y*12+s)*sin(2*a-8*y)*(.9-.55*kneecap);
    double x=r.x+side*(r.width+fold);
    double z=r.z+top*(r.height+fold)-.006*side*front+.004*kneecap+.003*vastus;
    P pos{s*x,y,z};
    // Shade tension and shadow around the inseam, forward footwell and
    // the opening either side of the instrument pod in garment space.
    double light=.712+.264*top-.118*side+.071*s*side;
    light*=.80+.20*std::clamp((x-.064)*14.,.0,1.);
    light*=1.-.27*fall((y-.58)/.09)*inner;
    light*=std::clamp(1.06-1.69*std::max(0.,y-.431)-.62*std::max(0.,.15-y),.48,1.);
    light*=shade*(.975+.040*cos(3.*a-10.*y+s)+.018*sin(7*a+y*27));
    if(y>.810)light*=.86+.13*fall((y-.819)/.004);
    double rub=.85*kneecap+.34*vastus+.29*front*fall((y-.337)/.16);
    rub+=.19*load*(1.+sin(5.*side+26*y+s))+.28*seam;
    P tint=(rgb(0x495b74)+P{.134,.121,.102}*rub)*std::max(.20,light);
    // UV progression follows the leg. Mirrored repeats meet at exact
    // section vertices so no triangle traverses a discontinuity.
    double u=y<=leg[knee].y?(y-leg[0].y)/(leg[knee].y-leg[0].y):
                              (leg[cuffIndex].y-y)/(leg[cuffIndex].y-leg[knee].y);
    if(s<0)u=1.-u;
    double v=std::abs(std::remainder(6*t,2.));
    return Part::tex(pos,denim.x+(.01+.98*u)*denim.w,denim.y+(.02+.96*v)*denim.h,tint);
}
}
inline void garment(Part& p,double s,bool calf){
    using namespace trousers;
    int first=calf?knee:0,last=calf?cuffIndex:knee;
    // Use the same sample on both sides of the part boundary, and derive
    // the seam from the emitted edge so it cannot bridge a trough.
    Vertex previous[divisions+1]{},current[divisions+1]{};
    auto row=[&](LegRing r,bool link){
        // Smooth the normal field inside the folds. Derivatives evaluated
        // from the same station on both sides keep the knee seam continuous.
        int i=0;
        while(i<cuffIndex-1&&leg[i+1].y<r.y)++i;
        auto around=[&](double y){
            int n=i;
            if(n>0&&y<leg[n].y)--n;
            if(n<cuffIndex-1&&y>leg[n+1].y)++n;
            return section(n,std::clamp((y-leg[n].y)/(leg[n+1].y-leg[n].y),0.,1.));
        };
        LegRing aft=around(r.y-.002),fore=around(r.y+.002);
        for(int k=0;k<divisions;k++)current[k]=sample(r,s,k);
        for(int k=0;k<divisions;k++){
            P across=point(current[(k+1)%divisions].p)-point(current[(k+divisions-1)%divisions].p);
            P along=point(sample(fore,s,k).p)-point(sample(aft,s,k).p);
            current[k].n.z=pilot::storeNormal(across.cross(along).unit()*s);
        }
        current[divisions]=current[0];
        if(link){
            for(int j=0;j<divisions;j++)
                p.quad(previous[j],current[j],current[j+1],previous[j+1]);
            for(int j:{6,36}){
                double a=j*2*pi/divisions;
                P lift=P{s*sin(a),0,cos(a)}*.00058;
                P u=point(previous[j].p)+lift,v=point(current[j].p)+lift;
                P r=(point(previous[j+1].p)-point(previous[j].p))*.49;
                P q=(point(current[j+1].p)-point(current[j].p))*.49;
                P thread=point(previous[j].c)*.62;
                p.strip(u,v,v+q,u+r,thread*.65,thread*1.23);
                p.strip(u-r*.23,v-q*.23,v,u,thread*.90,thread*.39);
                {
                    int count=std::max(1,int((v-u).length()/.005));
                    for(int k=0;k<count;k++){
                        P start=u+(v-u)*((k+.11)/count)+lift*.47;
                        P end=start+(v-u)*(.53/count);
                        for(double m:{.09,.68})
                            p.strip(start+r*m,end+q*m,end+q*(m+.14),start+r*(m+.14),
                              rgb(0x877451)*.43,rgb(0xc5ac85)*.54);
                    }
                }
            }
        }
        std::copy(current,current+divisions+1,previous);
    };
    row(leg[first],false);
    for(int i=first;i<last;i++){
        double pitch=leg[i].y>.10&&leg[i].y<.515?.0065:.0145;
        int count=std::clamp(int(ceil((leg[i+1].y-leg[i].y)/pitch)),1,11);
        for(int j=1;j<count;j++)row(section(i,j/double(count)),true);
        row(leg[i+1],true);
    }
    if(!calf){
        // Webbing over the hips, with a steel length adjuster on each strap.
        // Seat the webbing on the thigh. Its old high arch intercepted
        // the resting forearm well above the hip, forcing the elbow up.
        auto strapDrop=[](double t){
            double u=std::clamp((t-.15)/.57,0.,1.);
            return .022*u*u*(3.-2.*u);
        };
        for(int i=0;i<22;i++){
            double a=i/22.,b=(i+1)/22.;
            auto at=[&](double t,double dy){
                return P{s*(.020+.174*t),.091-.105*t+dy,-.401-.016*std::pow(2*t-1,2)-.061*std::pow(t,5)-strapDrop(t)};
            };
            p.strip(at(a,-.022),at(b,-.022),at(b,.022),at(a,.022),rgb(0x212930),rgb(0x363f45));
            for(double dy:{-.019,.018})
                p.strip(at(a,dy)+Z*.0009,at(b,dy)+Z*.0009,at(b,dy+.001)+Z*.0009,
                       at(a,dy+.001)+Z*.0009,seal,nylon);
        }
        P root{s*.077,.057,-.401-strapDrop(.328)};
        for(double k:{-1.,1.}){
            P along={.016,-s*.009,-s*.0028},out={.014*s,.024,0};
            p.rod(root+along*k-out,root+along*k+out,.0028,alloy,8);
            p.rod(root+out*k-along,root+out*k+along,.0028,alloy,8);
        }
        if(s<0){
            P b{0,.092,-.413};
            p.rod(b-Z*.009,b+Z*.006,.036,nylon,18,.033);
            p.rod(b+Z*.006,b+Z*.008,.031,alloy,18,.029);
            p.rod(b+Z*.008,b+Z*.010,.025,black,18,.023);
            p.rod(b+Z*.010-X*.020,b+Z*.010+X*.020,.005,rgb(0xccc144),10);
        }
    }
}
inline void shoe(Part& p,double s){
    // Suede trainers, graded from the heel to a broad toe. The rubber
    // tread is tangent to the pedal bar at local z=59 mm.
    P centre{s*.108,.88,-.55};
    constexpr double z[]={-.104,-.096,-.080,-.031,.008,.047,.060,.085,.104,.116,.120};
    constexpr double width[]={.023,.033,.039,.041,.043,.047,.047,.044,.037,.024,.010};
    constexpr double top[]={.010,-.014,-.040,-.062,-.052,-.032,-.023,-.017,-.013,-.003,.009};
    constexpr double sole[]={.046,.062,.069,.070,.070,.070,.070,.062,.054,.043,.026};
    constexpr int slices=24;
    auto vertex=[&](int k,double t){
        double a=2*pi*t,c=cos(a),x=sin(a);
        double y=top[k]+(sole[k]-top[k])*.5*(1.-c);
        P n{x,-c,std::max(.0,(k-6)*.25)};n=n.unit();
        double round=std::max(0.,(k-6.)*.25);
        P pos=centre+P{x*width[k]-.008*round*s,y,z[k]};
        P tint=rgb((k<=2||k>=8)?0x343a41:0x505766);
        if(k>=6&&c>0)tint=tint*(.89+.086*cos(9*a+1.02*k));
        if(k==8)tint=tint*.72;
        if(c<-.28)tint=rgb(c<-.59?0x24272b:0x9aa1a1);
        if(std::abs(x)<.48&&c>0&&k<7)tint=tint*.67;
        return Part::solid(pos,tint*(.68+.23*c+.11*n.z),n);
    };
    for(int i=0;i<10;i++)for(int j=0;j<slices;j++){
        double a=j/double(slices),b=(j+1.)/slices;
        p.quad(vertex(i,a),vertex(i,b),vertex(i+1,b),vertex(i+1,a));
        if(i==9)p.tri(vertex(10,a),vertex(10,b),Part::solid(centre+P{-.008*s,.018,.121},nylon,Z));
    }
    auto upper=[&](double dz,double x){
        int i=0;while(i<9&&z[i+1]<dz)++i;
        double k=(dz-z[i])/(z[i+1]-z[i]);
        auto at=[&](int j){return point(vertex(j,std::asin(std::clamp(x/width[j],-.999,.999))/(2*pi)).p);};
        return at(i)*(1-k)+at(i+1)*k;
    };
    // Contrasting leather eyestays, a stitched toe cap and a perforated
    // vamp above the laces. All details follow the tread rigidly.
    auto skin=[&](double z,double x){return upper(z,x)-Y*.00115;};
    for(int j=-10;j<10;j++){
        auto line=[&](int k,double dy){
            double x=k*.0036;
            return skin(.091-12*x*x+dy,x);
        };
        p.strip(line(j,0),line(j+1,0),line(j+1,.0019),line(j,.0019),
                rgb(0x27282e),rgb(0x75736c));
    }
    for(int i=0;i<3;i++)for(int j=-3;j<=3;j++){
        double x=j*.005+.001*(i&1),h=.061+.006*i-.00023*j*j;
        P at=skin(h,x);
        p.plate(at-X*.00086-Z*.00086,at+X*.00086-Z*.00086,
            at+X*.00086+Z*.00086,at-X*.00086+Z*.00086,seal);
    }
    for(int sign:{-1,1}){
        for(int j=3;j<8;j++){
            auto tab=[&](int k,double width){
                double h=z[k];
                return skin(h,sign*(.022+width+.003*std::sin(65*h)));
            };
            if(j<6)p.strip(tab(j,-.005),tab(j+1,-.005),tab(j+1,.006),tab(j,.006),
                            rgb(0x333642),rgb(0x535661));
            P a=upper(z[j],sign*.029),b=upper(z[j+1],sign*.029);
            p.rod(a,b,.0011,nylon*1.32,6);
        }
        for(int j=0;j<6;j++){
            double a=j*.013-.019;
            P left=upper(a,sign*.020),right=upper(a+.009,-sign*.020);
            P mid=upper(a+.0045,0)-Y*(sign<0?.004:.002);
            p.rod(left+Y*.002,left-Y*.002,.0037,rgb(0x797d86),8);
            p.rod(left-Y*.002,left-Y*.0023,.0026,seal,8);
            p.rod(left-Y*.002,mid,.0019,rgb(0x9a9589),7,-1,false);
            p.rod(mid,right-Y*.002,.0018,rgb(0x8b897f),7);
        }
    }
}
inline void gearTrack(Part& p){
    // Starboard sliding gear control, below the sill. Two end keepers,
    // 232 mm apart (AMM Fig. 2.2.5_01). Noseward is DOWN.
    P a=gearStation;
    p.rod(a-Y*.043,a+Y*.275,.0054,alloy,14);
    p.box(a+P{.017,-.034,-.021},{.005,.300,.021},seal);
    p.box(a+P{.012,-.034,-.020},{.006,.300,.004},steel*.69);
    for(double dy:{0.,.232}){
        P c=a+Y*dy;
        double s=dy==0?-1:1;
        p.rod(c+Y*(s*.031),c+Y*(s*.043),.009,steel,12);
        p.rod(c+Y*(s*.036),c+Y*(s*.036)+X*.024,.0063,alloy,10);
        for(double k:{-1.,1.}){
            p.box(c+P{.010,k*.009-.0045,-.014},{.008,.009,.009},alloy);
        }
        p.screw(c+P{.010,-s*.010,-.009},X*-1,Y,.0029);
    }
    // Read from the seat, DN at the forward stop, UP aft.
    P u=Y*(-.138),v=Z*.008,c=a+P{.010,.116,.014};
    p.box(c+P{.0005,-.141,-.009},{.004,.282,.018},black);
    p.label(c-u-v,c+u-v,c+u+v,c-u+v,wheelScale);
    c=c+Y*.176-X*.002;
    p.label(c+Y*.021-Z*.006,c-Y*.021-Z*.006,c-Y*.021+Z*.006,c+Y*.021+Z*.006,gearTag);
}
inline void gearHandle(Part& p){
    P a=p.pivot,d=handleAxis(gear);
    for(double k:{-1.,1.}){
        p.rod(a,a+Y*(k*.022),.0096,alloy,14,.0096,false);
        p.rod(a+Y*(k*.022),a+Y*(k*.027),.0096,steel,14,.0081);
        p.rod(a+Y*(k*.014),a+Y*(k*.0152),.0099,nylon,14,-1,false);
    }
    p.rod(a-Z*.010,a-Z*.010+X*.013,.0029,steel,12);
    p.rod(a,a+d*.028,.006,steel,12,.007);
    constexpr double t[]={.022,.026,.031,.041,.072,.085,.091,.094,.096};
    constexpr double r[]={.008,.010,.013,.013,.0115,.0125,.014,.013,.009};
    for(int i=0;i<8;i++)p.rod(a+d*t[i],a+d*t[i+1],r[i],
        i==0?alloy:i==1?black:rgb(0x26282b),16,r[i+1],i==7);
    for(int i=0;i<3;i++)p.rod(a+d*(.081+.003*i),a+d*(.082+.003*i),.013+i*.00037,seal,14,-1,false);
}
