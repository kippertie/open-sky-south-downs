// The limbs share the frame's actual contact points. The knee and
// elbow solutions are isotropic in world units and are recomputed at
// the pedal phase used in this frame, including the far silhouette.
inline V hinge(V p,V q,V pole,double a,double b){
    V line=q-p,dir=line.unit();
    double span=std::max(.0001,line.length());
    double reach=(span*span+a*a-b*b)/(2.*span);
    V bend=(pole-dir*pole.dot(dir)).unit();
    return p+dir*reach+bend*std::sqrt(std::max(.000001,a*a-reach*reach));
}
inline Pair::Leg Pair::leg(double angle,double s)const{
    const double c=.17*std::cos(angle),v=-.17*std::sin(angle);
    const V pivot=hip+V{0.,s*.094*frame,0.};
    const V contact=cycle?crank+V{c*s,.119*s,v*s}:peg(s);
    // Pad the boot around the pedal, using the same pitched sole plane
    // for the ankle target, the shoe and the little heel reflector.
    const double pitch=cycle?(.042+.137*s*std::sin(angle)):-.071;
    const V toe{std::cos(pitch),0.,std::sin(pitch)},up{-toe.z,0.,toe.x};
    const V heel=contact+toe*(-.082)+up*.086+V{0,.003*s,0};
    const V knee=hinge(pivot,heel,{1.,s*(cycle?.027:scoot?.096:.205),.057},.438,.421);
    return {pivot,knee,heel,contact,toe,up};
}
inline void Pair::legs(double angle){
    const bool shorts=type==RoadCycle||type==TouringCycle||type==Mountain;
    const P trousers=cycle?(shorts?P{32,39,48}:P{53,73,86}):
        (type==Classic||type==Commuter||type==Scooter)?P{51,66,81}:textile;
    for(double s:{-1.,1.}){
        const auto k=leg(angle,s);
        const auto a=k.hip,b=k.knee,c=k.ankle,p=k.contact;
        const auto shin=shorts?skin[faceId]:trousers;
        if(lod<=1){
            const auto hem=axisMix(a,b,shorts?.682:1.);
            taper(a,hem,(cycle?.087:.098)*frame,shorts?.066:.062,trousers,blacktop,4);
            if(shorts)taper(hem,b,.067,.049,shin,blacktop,4);
            taper(b,c,cycle?.056:.069,cycle?.036:.046,shin,blacktop,4);
            link(p-k.fore*.129+k.up*.061,p+k.fore*.088+k.up*.039,.045,drop?rim:lining,blacktop);
            if(cycle)link(crank+V{0.,s*.094,.0},p,.013,rim);
            continue;
        }
        const int n=quality(3,4,5,7);
        const auto sock=cycle?(drop?P{184,186,180}:textile):sole;
        const double mass=1.+(frame-1.)*.61;
        const double thick=(cycle?.088:.100)*mass;
        const double lower=(cycle?.052:.066)*mass;
        // Successive sections meet through the knee. Shape the calf
        // higher on the back and taper the ankle below the sock cuff.
        struct Ring {V p;double w,h;P material;};
        const auto u=(b-a).unit(),v=(c-b).unit();
        const Ring rings[]={
            {a-u*.029,thick*.85,thick,trousers},
            {axisMix(a,b,.292),thick*.909,thick*1.119,trousers},
            {axisMix(a,b,.626),thick*.756,thick*.871,trousers},
            {axisMix(a,b,.668),thick*.767,thick*.858,shorts?band:trousers},
            {b-u*.052,lower*1.029,lower*1.071,shin},
            {b,lower*1.005,lower*1.102,shin},
            {b+v*.059,lower*.948,lower*1.019,shin},
            {axisMix(b,c,.336)-V{.013,0,0},lower*1.106,lower*1.2,shin},
            {axisMix(b,c,.617)-V{.009,0,0},lower*.873,lower*.949,shin},
            {axisMix(b,c,cycle?.742:.662),lower*.810,lower*.907,shin},
            {axisMix(b,c,cycle?.778:.701),lower*.831,lower*.918,shorts?band:hub},
            {c+v*.022,cycle?.037:.044,cycle?.042:.048,sock}
        };
        constexpr int last=std::size(rings)-1;
        constexpr int near[]={0,1,2,3,4,5,6,7,8,9,10,11},mid[]={0,3,5,7,11};
        std::array<Point,7> front,previous;
        for(int i=0;i<(lod==3?int(std::size(near)):int(std::size(mid)));++i){
            int j=lod==3?near[i]:mid[i];
            const auto joint=rings[j];
            const auto one=rings[std::max(j-1,0)],two=rings[std::min(last,j+1)];
            const V t=(two.p-one.p).unit(),f=t.cross({0,1,0}).unit(),y=f.cross(t);
            const double delta=std::max(.0001,(two.p-one.p).length());
            for(int h=0;h<n;h++){
                const auto theta=h*(2.*M_PI/n);
                const double x=std::cos(theta),z=std::sin(theta);
                const double slope=(x*x*(two.h-one.h)+z*z*(two.w-one.w))/delta;
                front[h]={joint.p+f*(joint.h*x)+y*(joint.w*z),
                          (f*x+y*(z*joint.h/joint.w)-t*slope).unit()};
            }
            if(i)for(int h=0;h<n;h++){
                const int m=(h+1)%n;
                auto dye=joint.material;
                if(!cycle&&j>=5&&j<=6&&(h==0||h==n-1))dye=lining;
                if(lod!=3&&j==3)dye=trousers;
                if(lod!=3&&j==last)dye=shin;
                smooth(previous[h],front[h],front[m],previous[m],dye,blacktop);
            }
            std::swap(previous,front);
        }
        if(!cycle&&lod==3)link(p,{p.x,s*.079,p.z},.018,rim);
        if(cycle){
            const auto bearing=crank+V{0.,s*.094,.0};
            link(bearing,p,.013,rim);
            link(p+V{0.,s*.044,.0},p-V{0.,s*.052,.0},.012,coal);
            link(crank,bearing,.020,hub);
        }
        const auto lastColour=drop?P{185,188,184}:cycle?textile:sole;
        if(lod==2){
            taper(p-k.fore*.122+k.up*.067,p+k.fore*.079+k.up*.038,.053,.037,lastColour,blacktop,5,true);
            continue;
        }
        struct Sole {double along,width,base,rise;};
        const Sole boot[]={{-.161,.024,.024,.072},{-.139,.042,.012,.118},
            {-.075,.044,.013,.141},{-.014,.052,.011,.083},
            {.061,.049,.014,.064},{.097,.031,.022,.050},{.109,.006,.030,.038}};
        auto pos=[&](double x,double y,double z){return p+k.fore*x+V{0.,y,0.}+k.up*z;};
        const auto pad=cycle?lining:hub;
        auto next=[](int i){return (i+1)%6;};
        for(size_t i=0;i<std::size(boot);++i){
            const auto q=boot[i];
            const auto top=q.rise*(cycle?1.:1.089);
            constexpr double side[]={-.848,.848,1.,.671,-.671,-1.};
            constexpr double level[]={0.,0.,.319,1.,1.,.319};
            for(int h=0;h<6;h++){
                const auto z=q.base+(top-q.base)*level[h];
                const double angle=(h-3.5)*M_PI/3.;
                front[h]={pos(q.along,side[h]*q.width,z),
                    (k.up*std::cos(angle)+V{0.,-std::sin(angle),0.}+k.fore*(i==0?-.43:i>4?.54:0.)).unit()};
            }
            if(i)for(int h=0;h<6;h++){
                const auto m=next(h);
                smooth(previous[h],front[h],front[m],previous[m],h==0||h==1||h==5?pad:lastColour,blacktop);
            }
            if(i==0||i+1==std::size(boot)){
                for(int j=1;j<5;++j){
                    const auto point=[&](int h){return front[h].p;};
                    if(i)tri(point(0),point(j),point(j+1),lastColour,blacktop);
                    else tri(point(0),point(j+1),point(j),pad,blacktop);
                }
            }
            std::swap(previous,front);
        }
        for(auto q:{boot[2],boot[3]}){
            const auto a=pos(q.along+.009,-q.width*.756,q.rise*.909);
            link(a,a+V{0.,q.width*1.512,0.},.0065,cycle?hub:rim,blacktop,4);
        }
        link(pos(-.161,-.018,.043),pos(-.161,.018,.043),.008,cycle?rim:lining,blacktop,3);
    }
}

inline void Pair::helmet(){
    int n=quality(4,5,6,12),skinId=faceId;
    if(!lod){
        if(cycle){
            dome(head,{.111,.089,.128},skin[skinId],blacktop,5,3);
            dome(head+V{-.019,0,.064},{.149,.104,.073},pane,paint,4,2,-.117,-.11,.5);
        }else{
            dome(head,{.157,.128,.148},pane,paint,7,4,.096);
            taper(head+V{.103,-.101,.008},head+V{.103,.101,.008},.044,.044,glazing,glass,4);
        }
        return;
    }
    if(cycle){
        if(lod==3){
            // Use the same reduced adult faces as the airfield crew.
            const auto& face=crewparts::far[skinId];
            for(unsigned i=0;i<face.count;i++){
                auto& p=face.corners[face.index[i]];
                V q=head+V{p.y*.0001,-p.x*.0001,p.z*.0001};
                V nn=V{double(p.ny),-double(p.nx),double(p.nz)}.unit();
                if(nn.dot(nn)<.5)nn={1,0,0};
                P col{p.r/255.f,p.g/255.f,p.b/255.f};
                parts.push_back({floats(q),floats(nn),col,1.02734375f});
            }
        }else dome(head,{.104,.084,.122},skin[skinId],blacktop,n,3,.082);
        dome(head+V{-.019,0,.067},{.144,.109,.076},pane,paint,n,lod==1?2:4,-.118,-.153,.5);
        if(lod>=3){
            // Helmet ribs run fore-aft, above side straps and temple arms.
            for(double s:{-1.,1.}){
                V jaw=head+V{.043,.054*s,-.099};
                link(head+V{.018,s*.097,.064},jaw,.007,sole,blacktop,3);
                link(head+V{-.079,s*.081,.043},jaw,.007,sole,blacktop,3);
                V g=head+V{.091,.047*s,.015};
                dome(g,{.024,.046,.026},lining,glass,6,3,.12);
                if(lod>=3){
                    link(g,head+V{.008,.091*s,.023},.006,coal,blacktop);
                    for(int j=0;j<2;j++){
                        V p=head+V{-.019,s*(.026+j*.041),.136-j*.016};
                        dome(p,{.074-j*.011,.009,.013},hub,blacktop,6,2,-.052);
                    }
                }
            }
            link(head+V{.104,-.017,.014},head+V{.104,.017,.014},.005,coal,blacktop,4);
        }
        return;
    }
    double lean=type==Sports?.198:.064;
    V c=head+V{-.004,0.,.009};
    // Full-face shell with integral chin bar, neck roll and a tinted
    // shield. A shallow rubber seal traces the perimeter of the visor.
    dome(c,{.149,.125,.143},pane,paint,n,quality(2,4,5,7),lean,-.382,.5);
    dome(c+V{.004,0,-.101},{.102,.098,.041},lining,blacktop,n,3);
    if(lod>=2)mould({{c.x-.047,c.z-.063,.096,.057},{c.x+.053,c.z-.076,.112,.056},
            {c.x+.129,c.z-.07,.073,.052},{c.x+.164,c.z-.063,.036,.03}},pane,paint,n);
    auto visor=[&](double t,double v){
        double a=(t-.5)*2.598,g=(v-.46)*.644;
        V m{std::cos(g)*std::cos(a),std::cos(g)*std::sin(a),std::sin(g)};
        double lift=.022*std::pow(2.*t-1.,2.);
        auto p=c+V{.16*m.x,.132*m.y,.154*m.z-.003+lift};
        return Point{p,V{m.x,m.y*1.18,m.z}.unit()};
    };
    surface(visor,n,lod>=3?4:2,glazing,glass);
    if(lod>=3)for(double s:{-1.,1.}){
        V hinge=c+V{.016,.127*s,.018};
        rod(hinge,hinge+V{0,s*.011,0},.025,hub,steel,6,true);
        if(lod==3){
            V q=c+V{.096,0,.092};
            link(q+V{0,.038*s,0},q+V{.018,.009*s,0},.009,lining,blacktop,4);
            for(double v:{.003,.995})for(int j=0;j<5;j++)
                link(visor(.5+s*.1*j,v).p,visor(.5+s*.1*(j+1),v).p,.004,lining,blacktop,3);
            link(c+V{.15,s*.044,-.059},c+V{.168,s*.006,-.077},.009,lining,blacktop);
        }
    }
}


inline Pair::Arm Pair::arm(double s)const{
    // Locate the wrist on top of the brake hood or behind a flat grip.
    // Solve once in metres. Reuse the same joint centres at all four ranges.
    const V root=shoulder+V{0.,s*frame*(cycle?.151:.162),0.};
    const V hand=grip(s)+V{0.,0.,.014};
    const V wrist=hand+V{drop?-.038:-.048,-.004*s,drop?.028:.027};
    const auto pole=V{-.83,s*(drop?.117:cycle?.132:type==Sports?.243:.142),-.884};
    return {root,hinge(root,wrist,pole,(cycle?.298:.302)*scale,(cycle?.262:.269)*scale),wrist,hand};
}

// The same shoulder cap continues into the sleeve. Armour lives on
// the outer panel rather than adding a second volume over the joint.
inline void Pair::sleeve(double side,const Arm& arm){
    const auto a=arm.shoulder,b=arm.elbow,c=arm.wrist,d=arm.hand;
    const bool shortSleeve=cycle&&(drop||type==Mountain);
    const P cloth=shortSleeve?skin[faceId]:band;
    const int n=quality(3,4,6,8);
    if(lod<2){
        const auto end=axisMix(a,b,shortSleeve?.579:1.);
        taper(a,end,frame*(cycle?.062:.073),cycle?.049:.057,band,blacktop,n);
        if(shortSleeve)link(end,b,.047,cloth,blacktop);
        taper(b,c,cycle?.052:.058,cycle?.031:.043,cloth,blacktop,n);
        link(c,d,cycle?.037:.042,lining,blacktop);
        return;
    }
    struct Section {V joint;double r,depth;};
    const V u=(b-a).unit(),v=(c-b).unit();
    const double half=(cycle?.056:.069)*frame;
    const double wrist=cycle?.030:.045,elb=shortSleeve?.043:cycle?.049:.058;
    const Section rings[]={
        {a-u*.029+V{0,-.043*side,-.002},half*.457,half*.712},
        {a-u*.015+V{0,-.018*side,-.002},half*.859,half*.976},
        {a+u*.024,half*.988,half*1.086},
        {axisMix(a,b,.244),half*.961,half*1.048},
        {axisMix(a,b,.523),half*.899,half*.975},
        {axisMix(a,b,.566),half*.911,half*.94},
        {axisMix(a,b,.712),elb*1.099,elb*1.194},
        {b-u*.044,elb,elb*1.067},
        {b,elb*1.037,elb*1.11},
        {b+v*.038,elb*1.054,elb*1.083},
        {axisMix(b,c,.324),elb*1.117,elb*1.181},
        {axisMix(b,c,.717),wrist*1.176,wrist*1.287},
        {c-v*.022,wrist*1.107,wrist*1.112},
        {c+v*.013,wrist,wrist*.924},
    };
    constexpr int end=std::size(rings)-1;
    auto bend=[&](int i){return (rings[std::min(i+1,end)].joint-rings[std::max(i-1,0)].joint).unit();};
    auto sample=[&](int i,double angle,double extra=0.){
        const auto q=rings[i];const V t=bend(i);
        const V left=(V{0.,side,0.}-t*(t.y*side)).unit(),over=left.cross(t);
        const double x=std::cos(angle),z=std::sin(angle);
        const V normal=(left*(x/q.r)+over*(z/q.depth)).unit();
        const auto p=q.joint+left*(x*q.r)+over*(z*q.depth)+normal*extra;
        return Point{p,normal};
    };
    constexpr int near[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13};
    constexpr int mid[]={0,2,5,7,8,10,13};
    const int* ids=lod==3?near:mid;
    const int count=int(lod==3?std::size(near):std::size(mid));
    std::array<Point,9> old,next;
    for(int r=0;r<count;r++){
        const int i=ids[r],prev=ids[std::max(r-1,0)];
        for(int j=0;j<n;j++){
            const double angle=j*(2.*M_PI/n);
            auto q=sample(i,angle);
            // Vary the normal with both the curve and taper. Near the
            // sleeve cap the first ring points up into the collar.
            auto diff=sample(std::min(end,i+1),angle).p-sample(std::max(0,i-1),angle).p;
            auto across=sample(i,angle+.025).p-sample(i,angle-.025).p;
            auto normal=diff.cross(across).unit();
            q.n=normal.dot(q.n)<0.?normal*(-1.):normal;
            next[j]=q;
        }
        if(r)for(int j=0;j<n;j++){
            const int h=(j+1)%n;
            P dye=prev>=5?cloth:band;
            const double outer=std::cos((j+.5)*2.*M_PI/n);
            if(!cycle&&outer>.453&&((prev<4&&i>=2)||(prev>=7&&i<=10)))dye=textile;
            if(lod==3&&prev==4&&(!cycle||shortSleeve))dye=cycle?pale:hub;
            if(lod==3&&i==end)dye=lining;
            smooth(old[j],next[j],next[h],old[h],dye,blacktop);
        }
        old=next;
    }
    if(lod==3&&!cycle){
        auto prior=sample(2,-.54,.002).p;
        for(int i=1;i<=4;++i){
            const auto now=sample(2,-.54+.27*i,.002).p;
            link(prior,now,.004,rim,blacktop,3);
            prior=now;
        }
    }
    // Small fingers curl over the lever, with the thumb under the grip.
    const auto cuff=axisMix(c,b,cycle?.055:.162);
    taper(cuff,d,cycle?.034:.046,cycle?.031:.037,lining,blacktop,n);
    dome(d,{cycle?.05:.056,cycle?.037:.043,.032},lining,blacktop,n,lod==3?3:2,.434);
    if(lod==3){
        const auto tip=d+V{.037,side*.004,-.007};
        taper(tip,tip+V{-.007,0,-.032},.019,.013,cycle?skin[faceId]:lining,blacktop,5,false,1.614);
        link(d+V{.01,-side*.024,-.005},d+V{-.024,-side*.025,-.033},.012,hub,blacktop,4);
    }
}

inline void Pair::trunk(){
    const V axis=(shoulder-hip).unit(),back{-axis.z,0.,axis.x};
    const int n=quality(5,6,8,12);
    const auto waist=hip+axis*.044;
    const auto cover=cycle?1.:1.075;
    const auto bodyWidth=frame*cover;
    struct Line {double h,width,depth,arc;};
    const Line lines[]={
        {-.011,.135,.109,.002},{.047,.141,.107,.005},
        {.198,.138,.103,.019},{.419,.142,.104,.033},
        {.636,.157,.118,.035},{.817,.168,.119,.024},
        {.936,.169,.108,.009},{1.023,.157,.092,-.004},
        {1.071,.105,.073,-.007},{1.107,.060,.059,-.011}
    };
    auto at=[&](double ang,int i,double over=0.){
        const auto line=lines[i];
        auto y=line.width*bodyWidth,x=line.depth*cover;
        auto c=axisMix(waist,shoulder,line.h)+back*(line.arc*(cycle?1.:.73));
        auto p=c+V{0.,(y+over)*std::sin(ang),0.}+back*((x+over)*std::cos(ang));
        if(i>=6)p=p-axis*(.007*std::sin(ang)*std::sin(ang));
        return p;
    };
    auto point=[&](double u,double v){
        const double theta=u*2.*M_PI;
        const int i=int(std::round(v*9.));
        const auto tangent=at(theta+.055,i)-at(theta-.055,i);
        const auto up=at(theta,std::min(9,i+1))-at(theta,std::max(0,i-1));
        return Point{at(theta,i),up.cross(tangent).unit()};
    };
    dome(hip,{.129,.152*frame,.115},textile,blacktop,n,lod==3?4:3,lean);
    surface(point,n,quality(3,4,6,9),band,blacktop);
    taper(shoulder+axis*.017,head-V{.011,0,.052},.068,.054,cycle?skin[faceId]:lining,blacktop,n);
    if(lod>=2){
        auto piping=[&](double start,double finish,int layer,double r,P dye,int m){
            auto p=at(start,layer,.001);
            for(int i=1;i<=m;i++){
                auto q=at(start+(finish-start)*i/m,layer,.001);
                link(p,q,r,dye,blacktop,4);p=q;
            }
        };
        const int m=lod==3?10:5;
        piping(-M_PI,M_PI,1,.008,textile,m);
        piping(-1.404,1.404,5,cycle?.006:.009,cycle?pale:rim,m);
        if(lod==3){
            for(int i=1;i<9;i++)link(at(M_PI,i,.001),at(M_PI,i+1,.001),.0041,textile,blacktop,3);
            piping(-M_PI,M_PI,8,.009,lining,10);
            // Jersey pockets or the strip of reflective cloth at the waist.
            if(cycle&&type!=Messenger&&type!=Mountain){
                piping(-.91,.91,2,.007,hub,7);
                for(double v:{-.879,-.309,.309,.879})link(at(v,1,.004),at(v,2,.004),.004,textile,blacktop,4);
            }
        }
    }
    if(type==Mountain||type==Messenger||type==Commuter){
        V mid=hip+axis*.303+back*(type==Messenger?.254:.208);
        if(type==Messenger){
            mould({{mid.x-.156,mid.z,.17,.126},{mid.x-.132,mid.z,.193,.164},
                    {mid.x+.136,mid.z,.196,.164},{mid.x+.157,mid.z-.014,.17,.122}},
                    band,blacktop,8,0.,.335);
            if(lod>=2){
                box(mid+V{0.,0.,.139},{.154,.19,.027},lining,blacktop);
                box(mid-V{.154,0.,.068},{.006,.149,.019},pale,blacktop);
            }
        }else dome(mid,{.104,.157,.214},hub,blacktop,n,4,lean);
        if(lod>=2)for(double s:{-1.,1.}){
            auto p=mid+V{0,s*.101,0}+axis*.064;
            for(auto t:{at(s*.721,6,.006),at(s*1.31,7,.006),at(s*1.81,7,.014),
                    at(s*2.39,6,.009),at(s*2.42,5,.008),at(s*2.34,4,.003),at(s*1.861,2,.004),
                    at(s*1.186,2,.004),mid+V{0,s*.106,0}-axis*.112}){
                link(p,t,.0159,coal,blacktop,4);p=t;
            }
        }
    }
}
inline void Pair::rider(){
    trunk();
    for(double s:{-1.,1.})sleeve(s,arm(s));
    helmet();
}
inline void Pair::distantFrame(){
    V front=wheel(1),rear=wheel(-1);
    V bar{a.gripX,0,a.gripZ},saddle{a.saddleX,0,a.saddleZ};
    if(cycle){
        V tube=type==RoadCycle?crank+V{.377,0.,.591}:V{ax-(drop?.249:type==Mountain?.207:.211),0.,type==Mountain?.795:.854};
        V crown=tube+V{.054,0.,drop?-.166:-.138};
        V support=axisMix(crank,saddle,.706);
        V stem=tube+V{0.,0.,bar.z-tube.z};
        bool battery=type==ElectricCycle;
        link(crank,crown,battery?.053:.025,body);
        link(front,crown,type==Mountain?.035:.023,hub);
        link(crown,tube,.023,body);
        link(tube,stem,.019,rim);link(stem,bar,.019,hub);
        link(rear,crank,.016,hub);
        link(crank,saddle,.020,body);
        link(rear,support,.015,body);
        if(!battery)link(support,tube,.021,body);
        if(type==TouringCycle||battery){
            for(double s:{-1.,1.}){
                if(battery&&s>0.)continue;
                box(rear+V{-.058,.171*s,rear.z-.068},{.144,.088,.144},
                    battery?textile:P{175,65,43},blacktop);
            }
        }
        if(drop)for(double s:{-1.,1.})link(grip(s),grip(s)-V{.073,0.,.102},.019,lining,blacktop);
    }else{
        V end{-.793,0,a.saddleZ+.025};
        V bottom{-.052,0,.312};
        link(front,bar,.038,rim);
        link(rear,bottom,.062,hub);
        link(end,saddle,.098,body,paint);
        if(!scoot){
            mould({{-.292,.497,.128,.132},{.059,.536,.193,.267},{.29,.693,.144,.161}},hub,steel,4);
            link({-.087,0,.791},{.351,0,.896},.183,body,paint);
        }else{
            link(saddle,bottom,.149,body);link({.269,0,.312},{.54,0.,.805},.193,body,paint);
            link({-.736,0,.653},{-.191,0,.561},.19,body,paint);
            link({.533,0,.815},bar,.05,coal);
        }
        if(bagged||type==Courier)box({-.659,0.,type==Courier?1.085:.728},
            {.232,type==Courier?.234:.366,.154},type==Courier?body:hub,blacktop);
        if(type==Tourer||type==Courier)link({-.671,0,.77},{-.752,0,.985},.095,hub);
        if(type==Tourer)box({-.762,0.,1.116},{.197,.218,.168},lining,blacktop);
        if(type==Tourer||type==Adventure)link({.665,0,1.03},{.487,0.,1.31},.106,screen,glass);
        if(type==Tourer||type==Sports||type==Adventure)link({.424,0,.851},{.759,0,.987},.156,body);
    }
    for(double s:{-1.,1.})link(grip(s),bar,.023,hub,steel);
}
inline void Pair::distant(){
    auto axis=(shoulder-hip).unit();
    taper(hip-axis*.034,hip+axis*.129,.125,.135,textile,blacktop,4,true,1.222*frame);
    taper(hip+axis*.068,shoulder+axis*.032,.12,.127,band,blacktop,5,true,(cycle?1.28:1.364)*frame);
    link(shoulder,head,.061,cycle?skin[faceId]:lining,blacktop);
    if(type==Mountain||type==Messenger||type==Commuter){
        const V back{-axis.z,0,axis.x};
        const V mid=hip+axis*.303+back*(type==Messenger?.254:.208);
        box(mid,type==Messenger?V{.142,.178,.166}:V{.132,.139,.173},type==Messenger?band:hub,blacktop);
    }
    for(double s:{-1.,1.}){
        const auto pose=arm(s);
        const auto col=cycle&&(drop||type==Mountain)?skin[faceId]:band;
        taper(pose.shoulder,pose.elbow,cycle?.066:.077,cycle?.049:.059,band,blacktop,3);
        taper(pose.elbow,pose.hand,cycle?.049:.059,cycle?.035:.043,col,blacktop,3);
    }
    helmet();
}
