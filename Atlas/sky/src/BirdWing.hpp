// Members of FlightBird. Smooth the elbow and wrist while allowing
// the hand to flex behind the leading edge during the recovery stroke.
Paint feather(double t,double v,bool top)const{
    Paint c=top?m.top:m.belly;
    double wrist=ease((t-.388)*9.)*ease((.716-t)*9.);
    double primaries=ease((t-.652)*6.);
    double secondaries=ease((v-.501)*4.7);
    if(role>=originalSpecies)c=wingPaint(role,m,a,t,v,top);
    switch(role){
        case Kite:{
            if(top){
                c=blend(m.top,ochre,.34*ease((v-.111)*3.6));
                c=blend(c,m.primary,std::max(.716*secondaries,primaries));
                if(v<.374)c=blend(c,m.mark,.586*wrist);
            }else{
                c=blend(m.belly,soot,.824*secondaries);
                c=blend(c,{232,222,204},ease((t-.416)*8.)*ease((.855-t)*17.)*ease((v-.129)*5.1));
                c=blend(c,m.primary,std::max(.94*ease((t-.769)*11.),.779*ease((v-.827)*9.)));
            }
            break;
        }
        case Buzzard:{
            if(top)c=blend(m.top,m.primary,.441*secondaries+.422*primaries);
            else{
                c=blend(m.mark,m.primary,.4*bars(v,t,3.,.2));
                c=blend(c,m.top,std::max(1.-ease((v-.218)*6.),wrist*ease((.66-v)*4.1)));
                c=blend(c,m.primary,std::max(ease((t-.795)*8.5),ease((v-.782)*7.)));
            }
            break;
        }
        case Raven:case Rook:case Jackdaw:
            c=blend(m.top,m.primary,.36*primaries+.57*secondaries);
            if(top)c=blend(c,{46,56,79},.34*wrist);
            break;
        case Kestrel:
            c=blend(top?m.top:m.belly,m.primary,std::max(.837*primaries,.629*secondaries));
            if(!top)c=blend(c,burnt,.33*bars(t,v,7.,.1));
            break;
        case Gull:case Gannet:
            c=blend(c,m.primary,ease((t-(role==Gannet?.714:.789)+.089*v)*16.8));
            if(role==Gull&&t>.928&&v>.57)c=blend(c,ivory,a.young?.32:.892);
            break;
        case Pinkfoot:case Brent:
            if(role==Pinkfoot)c=blend(c,{185,177,162},.691*wrist);
            c=blend(c,m.primary,std::max(primaries,secondaries));
            break;
        case Starling:
            c=blend(m.primary,m.top,1.-.421*secondaries-.419*primaries);
            if(top)c=blend(c,{75,91,77},.33*wrist);
            break;
        case Pigeon:{
            double bar=ease((t-.322)*16.)*ease((.755-t)*22.)*ease((.26-v)*9.3);
            c=blend(c,m.primary,std::max(.442*secondaries,.889*primaries));
            c=blend(c,m.mark,bar);
            break;
        }
        case Swallow:c=blend(top?m.top:Paint{104,108,121},m.primary,.271+.685*primaries);break;
        case Oystercatcher:
            c=top?blend(m.top,m.primary,.673*primaries):m.belly;
            if(top&&v>.508&&t>.088&&t<.814-.072*v)c=m.mark;
            if(!top)c=blend(c,m.primary,std::max(ease((t-.76)*14.),ease((.33-v)*7.)));
            break;
        case Osprey:
            if(!top){
                c=blend(ivory,m.primary,(.112+.34*bars(v,t,3.7,.23))*secondaries);
                c=blend(c,m.primary,std::max(.947*wrist*ease((.567-v)*8.36),ease((t-.792)*8.61)));
            }
            break;
        case Mallard:
            if(tier<2&&top){
                // A coarse section can land entirely on the white piping.
                // Integrate the narrow blue panel and both borders instead.
                double lit=ease((t-.177)*8.17)*ease((.867-t)*9.4);
                c=blend(blend(m.top,m.primary,.411),blend(m.mark,ivory,.182),
                        lit*(tier==1?.964*ease((v-.294)*2.81):.371));
            }
            break;
        case Lapwing:if(t>.83&&v<.426)c=ivory;break;
        case Puffin:case Guillemot:
            if(!top)c=blend(m.belly,m.primary,std::max(.81*primaries,.82*ease((v-.415)*4.7)));
            if(v>.89&&t<.53)c=blend(c,chalk,role==Guillemot?.92:.39);
            break;
        case Tern:if(t<.905)c=blend(top?m.top:m.belly,m.primary,.157*secondaries+.19*primaries);break;
        case Kittiwake:if(t<.807&&!a.young)c=top?m.top:m.belly;break;
        default:break;
    }
    return c;
}

struct Arm {
    V elbow,hand,normal;
    double twist,heave,camber,sign;
    // Integrate the change of direction over a short wrist region.
    V point(double t,double y,double height,double fraction)const{
        double w=std::clamp((t-.413)/.173,0.,1.);
        double handLength=std::max(.0,t-.586)+.0865*w*w;
        double armLength=t-handLength;
        double z=heave*(1.-t)+camber*t*(1.-t);
        double tilt=twist*(.183+.817*t)*(.238-fraction);
        return elbow*(.5*armLength)+hand*(.5*handLength)+forward*y+normal*(height+tilt+z);
    }
};
Arm movement(double sign)const{
    double drive=g.effort*(1.-g.fold*.771);
    double beat=std::sin(g.phase)*drive;
    double lift=std::sin(g.phase-.684)*drive;
    double recover=std::max(.0,std::cos(g.phase-.345))*drive;
    double tilt=m.dihedral;
    if(role==Lapwing)tilt=.046;
    if(role==Gull||role==Kittiwake)tilt=.192;
    if(role==Eagle)tilt=.091;
    if(role==Kite)tilt=.064;
    double roll=sign*g.bank;
    double arm=tilt+beat*(auk?.739:goose?.778:heron?.69:.848)-.104*roll;
    double wrist=arm-(role==Osprey?.329:role==Gull||role==Kittiwake?.245:.127)+.579*lift-.164*roll;
    double pull=std::min(1.31,.886*recover+g.fold*1.28);
    double swing=std::min(.391,.168*recover+g.fold*.266);
    V elbow{sign*std::cos(arm)*std::cos(swing),-std::sin(swing),std::sin(arm)*std::cos(swing)};
    V hand{sign*std::cos(wrist)*std::cos(pull),-std::sin(pull),std::sin(wrist)*std::cos(pull)};
    V normal=V{-sign*std::sin(arm),0.,std::cos(arm)};
    double twist=.054*drive*std::sin(g.phase-.393)+.032*g.pitch-.006;
    return {elbow,hand,normal,twist,b.half*.246,.019+.045*recover,sign};
}
static double smoothSection(const double* v,double t){
    double u=sat(t)*5.;
    int k=std::min(4,int(u));
    double x=u-k;
    double p=v[std::max(0,k-1)],q=v[k],r=v[k+1],s=v[std::min(5,k+2)];
    return q+.5*x*(r-p+x*(2.*p-5.*q+4.*r-s+x*(3.*q-3.*r+s-p)));
}
struct Cover {V mid,n;double thickness,t,v;};
static constexpr int maxRibs=24,maxBands=9;
void wing(double sign){
    const WingSections& line=spanSections[int(b.plan)];
    const bool left=sign<0.;
    const bool slotted=line.slots!=0;
    Arm arm=movement(sign);
    int sections=tier==3?(slotted?16:19):tier==2?(slotted?9:11):tier==1?(slotted?8:6):slotted?5:4;
    int bands=tier==3?(slotted?line.slots:6):tier==2?4:tier?2:1;
    double open=raptor?.97:heron?.705:goose?.285:corvid?.619:.537;
    double end=slotted&&tier>=2?.833-.088*open:1.;
    Cover skin[maxRibs][maxBands];
    double inner=b.half*.632;
    for(int i=0;i<=sections;i++){
        double x=i/double(sections);
        double t=mix(inner,end,x);
        double leading=smoothSection(line.edge,t);
        double width=std::max(.002,smoothSection(line.width,t));
        // Blend the inner trailing edge under the scapulars.
        double root=1.-ease((t-inner)/.153);
        leading*=1.-.478*root;
        width*=1.-.296*root;
        if(role==Magpie||role==Jay)width*=1.079;
        if(tier<2&&slotted){
            double tip=ease((t-.778)*5.);
            leading+=tip*.024;
            width+=tip*line.width[4]*(.287+.141*open);
        }
        if(role==Kestrel)width*=.947;
        if(role==Osprey&&t>.49)leading-=.009*ease((t-.49)*6.);
        // A few edges of secondary feathers interrupt the trailing
        // outline. Keep the leading contour smooth in every pose.
        for(int j=0;j<=bands;j++){
            double v=j/double(bands);
            if(bands>=4)v+=.041*std::sin((v-1.)*pi);
            double depth=width*std::pow(std::max(.0,std::sin(pi*v)),.763);
            double fold=(1.-t)*.61+.39;
            double amp=.047+.0061*std::cos(2.31*i+a.pattern);
            double height=depth*amp*fold;
            double shift=std::sin(pi*x)*(.021-.042*v)*std::sin(t*turn);
            double rib=t+shift;
            if(tier>=2){
                double sweep=ease((t-.442)*3.73);
                rib+=(v-.454)*std::sin(pi*x)*(.082*sweep+.012);
            }
            double y=leading-v*width;
            if(j==bands&&tier>=2){
                y+=.0028*(i%2)*std::sin(x*pi);
                height+=.001*std::sin(i*turn*.7);
            }
            // Scale twist with chord. At the point of a swift's hand the
            // leading and trailing edges converge even at full effort.
            V p=arm.point(rib,y,height,mix(.238,v,std::min(1.,width/.129)));
            if(root>.0){
                // The inner row turns into the torso. Hold it below
                // the mantle as the upper arm rises past horizontal.
                p.z=mix(p.z,b.half*(.116-.187*v),root*.82);
            }
            double thick=depth*(tier<2?.146:tier==2?.097:.085)*(.996-.581*t)*(.879-.448*v);
            thick*=1.-.33*root;
            if(tier==1)thick=std::max(thick,.00012);
            skin[i][j]={p,{},thick,rib,v};
        }
    }
    // Smooth normals are evaluated on the middle skin and turned over
    // the leading edge. Upper and lower colours meet at the perimeter.
    auto node=[&](int i,int j,bool low){
        const auto& z=skin[i][j];
        double f=low?-1.:1.;
        double t=z.t,v=z.v;
        Paint c=feather(t,v,!low);
        double groove=tier<2?.0:(.015+.021*v)*std::cos(1.031*pi*i+.44);
        V direction=z.n*f;
        if(!j&&tier>=2)direction=(direction*.49+forward).unit();
        double depth=((low?.913:1.)+groove)*(.991-.085*v);
        return Point{z.mid+z.n*(z.thickness*f),direction,shade(c,depth)};
    };
    for(int i=0;i<=sections;i++)for(int j=0;j<=bands;j++){
        V across=skin[std::min(i+1,sections)][j].mid-skin[std::max(0,i-1)][j].mid;
        V ahead=skin[i][std::max(0,j-1)].mid-skin[i][std::min(j+1,bands)].mid;
        V n=across.cross(ahead)*sign;
        skin[i][j].n=n.dot(n)>1.e-18?n.unit():arm.normal;
    }
    for(int lower=0;lower<=(tier>0);lower++){
        Point row[2][maxBands];
        for(int i=0;i<=sections;i++){
            auto cur=row[i&1],prev=row[1-(i&1)];
            for(int j=0;j<=bands;j++){
                cur[j]=node(i,j,lower);
                if(i&&j){
                    Point p=prev[j-1],q=prev[j],r=cur[j],v=cur[j-1];
                    if(tier>=2){
                        const Cover& a=skin[i-1][j-1];
                        const Cover& d=skin[i][j];
                        double u=.5*(a.t+d.t);
                        double w=.5*(a.v+d.v);
                        Paint c=feather(u,w,!lower);
                        double gate=role==Goldfinch||role==Jay||role==Mallard||role==Pigeon||
                                    role==Oystercatcher||role==Lapwing||role==Magpie?.521:.379;
                        // Rachis and vane. The primary field, wing bars and
                        // tracts of coverts follow the moving wing surface.
                        double vane=.982+.067*unit(377u*i+107u*j+role);
                        double amount=ease((w-.188)*2.647);
                        double light=(lower?.907:.997)*vane;
                        double low=1.-.116*amount,high=1.+.041*amount;
                        p.c=shade(blend(p.c,shade(c,light),gate),low);
                        q.c=shade(blend(q.c,shade(c,light),gate),low);
                        r.c=shade(blend(r.c,shade(c,light),gate),high);
                        v.c=shade(blend(v.c,shade(c,light),gate),high);
                        if(w>.327&&w<.582){
                            q.c=shade(q.c,.922);r.c=shade(r.c,.954);
                        }
                    }
                    if(!lower&&tier>=2&&role==Jay){
                        const Cover& a=skin[i-1][j-1];const Cover& d=skin[i][j];
                        double u=.5*(a.t+d.t),w=.5*(a.v+d.v);
                        if(u>.254&&u<.599&&w<.641){
                            // Fine black bars cross the blue coverts.
                            auto mark=[&](Point a,Point b,double x){
                                return Point{between(a.p,b.p,x),between(a.n,b.n,x).unit(),soot};
                            };
                            double t=.312+.209*unit(i*799);
                            Point A=mark(p,v,t),B=mark(q,r,t+.068);
                            Point C=mark(p,v,t+.175),D=mark(q,r,t+.222);
                            patch(A,B,D,C);
                            A.c=p.c;B.c=q.c;C.c=v.c;D.c=r.c;
                            patch(p,q,B,A);patch(C,D,r,v);
                            continue;
                        }
                    }
                    if(left==bool(lower))patch(p,q,r,v);
                    else patch(p,v,r,q);
                }
            }
        }
    }
    if(slotted&&tier>=2){
        auto root=skin[sections];
        // Each primary starts on a complete edge of the outer wing.
        // It only separates near its tip. A loaded tip twists and curves
        // vertically with the hand, including during an upstroke.
        int steps=tier==3?5:3;
        for(int j=0;j<bands;j++){
            double t=(j+.5)/bands;
            double peak=role==Osprey?.201:role==Kite?.279:goose?.14:.317;
            double x=t-peak;
            double length=1.-(.231*x*x+.054*std::max(0.,x))*(.421+.531*open)+.0028*std::cos(j*4.17);
            if(t<peak)length-=.149*(peak-t);
            double fore=line.edge[4]-(goose?.023:.004);
            double width=line.width[4]*(.796+.373*open);
            double y=fore-t*width-.016*std::sin(pi*t);
            if(role==Kite||role==Eagle)y+=.009*(1.-t);
            double rise=(.009+.019*std::sin(pi*t))*open;
            V tip=arm.point(length,y,rise*(1.-g.effort*.55),mix(.238,t,.766));
            V centre=(root[j].mid+root[j+1].mid)*.5;
            V bridge=root[j].mid-root[j+1].mid;
            V delta=tip-centre;
            V dir=delta.unit();
            V n=(root[j].n+root[j+1].n).unit();
            V cross=dir.cross(n).unit()*(-sign);
            double depth=bridge.length();
            for(int lower=0;lower<2;lower++){
                auto a=node(sections,j,lower),d=node(sections,j+1,lower);
                double side=lower?-1.:1.;
                for(int k=1;k<=steps;k++){
                    double u=k/double(steps),bend=std::sin(pi*u);
                    double shrink=1.164+.05*bend-.243*open*ease((u-.42)*3.)-(.582+.131*open)*std::pow(u,4.);
                    if(j+1==bands||j==0)shrink*=1.-.229*u;
                    V offset=between(bridge,cross*depth,ease(u*.67)*.75)*(.501*shrink);
                    V p=between(centre,tip,u)+n*(.0029*bend)+forward*(.0041*bend);
                    V local=(n+forward*((.24-t)*.215*u)+dir*(bend*.138)).unit();
                    p=p+local*(.00217*side*(1.-u));
                    Paint ink=feather(mix(end,length,u),t,!lower);
                    ink=blend(ink,m.primary,ease((u-.22)*2.)*(role==Egret?.16:.641));
                    double tone=(lower?.869:.978)*(.96+.07*unit(j+293));
                    Point h{p+offset,local*side,shade(ink,tone)},l{p-offset,local*side,shade(ink,tone*.947)};
                    if(left==bool(lower))patch(a,d,l,h);
                    else patch(a,h,l,d);
                    a=h;d=l;
                }
            }
        }
    }
}


// On a standing bird the elbow is drawn into the scapulars, and the
// hand lies above the tail. Lay the coverts along the flank. Their
// lateral curve varies with the depth and taper of the ribcage.
void mantle(double sign){
    int steps=tier==3?15:tier==2?9:tier?6:3;
    int bands=tier==3?7:tier==2?5:tier?3:2;
    double end=std::min(b.aft*.982,b.rump*(family==Form::Game?1.12:role==Swift?2.07:1.382));
    double root=.851*b.half,w=b.half;
    auto at=[&](double u,double q){
        double t=sat(u),v=sat(q);
        double band=std::sin(pi*v);
        double y=mix(root,-end,t)+.369*w*band*std::sin(t*turn)+.251*w*band*(1.-t);
        double r=y/b.rump;
        double waist=std::sqrt(std::max(.0001,1.-std::pow(std::min(1.,std::abs(r)*.917),1.51)));
        double start=ease((t+.067)*4.329),finish=1.-ease((t-.673)*2.812);
        double swell=std::pow(std::max(.0,std::sin(pi*t)),.531);
        double yoke=.821*waist+.227*swell;
        double cap=.146*(1.-t)+.093;
        double theta=1.187-1.986*v;
        double thickness=.146*band*start;
        double x=(yoke*std::cos(theta)+thickness)*finish+cap*(1.-finish);
        double z=1.055*std::sin(theta)*(.826*waist+.233*band)*finish-.17*(1.-t)+.209*(1.-finish);
        x+=.071*ease((t-.59)*2.2)*std::sin(pi*v);
        z+=.079*(v-.5)*ease((t-.59)*2.2);
        // Rounded shoulder blends into the breast. Folded primaries
        // draw together into pointed tips just above the tail root.
        x*=.41+.628*start;
        z=mix(.196,z,.357+.643*start);
        return V{sign*x*w,y,z*w};
    };
    Point row[2][maxBands];
    for(int i=0;i<=steps;i++){
        double u=i/double(steps);
        auto cur=row[i%2],last=row[(i+1)%2];
        for(int j=0;j<=bands;j++){
            double q=j/double(bands);
            V pos=at(u,q);
            V out=(at(u+.002,q)-at(u-.002,q)).cross(at(u,q+.002)-at(u,q-.002))*sign;
            if(out.x*sign<0.)out=out*(-1.);
            Paint c=feather(u,.19+.79*q,true);
            if(u>.774)c=blend(c,m.primary,ease((u-.774)*4.)*.717);
            // Fold the front coverts into the breast, leaving the tip
            // of the closed wing visible above the base of the tail.
            double sleeve=ease((.37-u)*4.2);
            Paint neck=blend(m.top,m.belly,ease((q-.404)*2.54));
            c=blend(c,neck,.397*sleeve);
            cur[j]={pos,out.dot(out)>1.e-19?out.unit():right*sign,shade(c,.989+.044*std::cos(2.64*i)-.109*q)};
            if(i&&j)patch(last[j-1],cur[j-1],cur[j],last[j]);
        }
    }
}

