// Included in activity::birds, after the shared pose and paint routines.
//
// One rail from tail root to forehead. In the reference flight pose the
// breast-to-bill reach is about half the bird's length. When resting on
// the water the same vertebral lengths form the familiar S. Each radius,
// chord and offset below is a fraction of the unfolded span.
struct MuteSwan {
    Shape s;
    const Morph& m;
    Appearance a;
    Gesture g;
    int level;
    V head{};
    Paint dark{32,32,34};
    struct Section { V p;double b,h; };
    struct Sample { V p,n;Paint c; };
    static V between(V a,V b,double t){return a+(b-a)*t;}
    static double ease(double f){f=std::clamp(f,0.,1.);return f*f*(3.-2.*f);}
    void vertex(const Sample& x){s.v(x.p,s.basis.rotate(x.n).unit(),x.c);}
    void tri(const Sample& a,const Sample& b,const Sample& c){
        vertex(a);vertex(b);vertex(c);
    }
    // Normals come from the curved surface, not an average across the
    // inside and outside bends of the throat.
    void contour(const Section* section,int count,int n,bool beak=false){
        Sample rows[2][20];
        V lateral{1.,0.,0.};
        for(int j=0;j<count;++j){
            int k=std::max(0,j-1),l=std::min(count-1,j+1);
            V tangent=section[l].p-section[k].p;
            V up=lateral.cross(tangent).unit();
            V side=tangent.cross(up).unit();
            const auto& r=section[j];
            auto line=rows[j%2],last=rows[(j+1)%2];
            for(int i=0;i<n;i++){
                double u=std::cos(turn*i/n),v=std::sin(turn*i/n);
                V axis=tangent+side*(u*(section[l].b-section[k].b))+up*(v*(section[l].h-section[k].h));
                V arc=up*(u*r.h)-side*(v*r.b);
                V p=r.p+side*(u*r.b)+up*(v*r.h);
                V normal=axis.cross(arc).unit();
                Paint colour;
                if(!beak){
                    double neck=ease((r.p.y-.069)*15.);
                    colour=blend(blend(m.belly,m.top,.5+.5*v),m.nape,neck);
                    double cheek=ease((r.p-head).y*25.+1.24);
                    if(!a.young)colour=blend(colour,{241,229,205},.21*cheek);
                    colour=shade(colour,.965+.022*v+.015*std::sin(i*3.527+.52*j));
                }else{
                    double f=j/double(count-1);
                    colour=(f<.203||v<-.531||f>.926)?dark:m.beak;
                    if(!a.young&&f>.55&&v>=-.531)colour=blend(colour,{241,148,77},.28);
                }
                line[i]={p,normal,colour};
            }
            if(!j)continue;
            for(int i=0,t=n-1;i<n;t=i++){
                tri(last[t],line[i],last[i]);tri(last[t],line[t],line[i]);
            }
        }
    }
    void body(){
        double pulse=std::sin(g.phase)*g.effort;
        double folded=g.fold;
        double bow=.0039*pulse;
        double width=m.breast;
        Section row[39];
        int n=0;
        auto add=[&](V p,double w,double h){row[n++]={p,w,h};};
        add({0.,-.172,-.018},.005,.005);
        if(level>=2) add({0.,-.147,-.017},.032,.019);
        add({0.,-.109,-.018},width*.814,.039);
        if(level>=2)add({0.,-.078,-.014},width*.971,.054);
        add({0.,-.036,-.011},width,.062);
        if(level>=2)add({0.,.004,-.008+bow},width*.953,.061);
        add({0.,.038,-.005+bow},width*.819,.055);
        if(level)add({0.,.065,-.001+bow},width*.614,.044);
        V start{0.,.083,.002+bow};
        add(start,.032,.034);
        // Blend joint angles, not neck endpoints. This preserves the
        // length from throat to crown through a lift-off.
        V p=start;
        // Spend sections along the deep S rather than around the
        // circumference. A straight flying neck needs fewer stations.
        // Integrate at the same resolution at every distance. A change of
        // mesh can then never move the head or bill relative to the body.
        constexpr int steps=24;
        const int rings=folded>.16?(level>=3?20:level==2?16:level?12:9):
                                  (level>=3?9:level==2?7:level?5:4);
        double length=m.neck-start.y-.034;
        for(int j=0;j<steps;++j){
            double t=(j+.5)/steps;
            double side=.36*g.look*(.16+1.28*t);
            double levelAngle=.010+.139*std::cos(3.558*t-.43)-.039*std::sin(g.phase-.65)*g.effort;
            double arc=.554+1.614*ease(t/.424)-2.001*ease((t-.506)/.494);
            double tilt=(1.-folded)*levelAngle+folded*arc;
            p=p+V{std::sin(side),std::cos(side)*std::cos(tilt),std::cos(side)*std::sin(tilt)}*(length/steps);
            double w=.0125+.016*std::exp(-8.64*t)+.0027*ease((t-.65)*3.);
            if(((j+1)*rings+steps/2)/steps!=(j*rings+steps/2)/steps)add(p,w,w*1.08);
        }
        // The crown rises gently before the bill falls away. At more
        // oblique angles the near side of the skull still masks the eye.
        head=p+V{.007*g.look,.034,.003-.001*g.fold};
        auto place=[&](double y,double z){return head+V{.35*y*g.look,y,z};};
        if(level)add(place(-.022,-.001),.017,.017);
        add(place(-.009,.001),.0186,.0192);
        if(level)add(place(.004,.000),.0188,.0182);
        add(place(.014,-.004),.016,.0143);
        add(place(.021,-.007),.010,.008);
        contour(row,n,level>=3?12:level==2?8:level==1?5:4);

        V billBase=place(.012,-.005);
        V end=place(.012+m.bill,-.023);
        if(level<=1){
            auto root=place(.024,-.009);
            s.beam(billBase,root,.014,.012,dark,4);
            s.beam(root,end,.011,.005,m.beak,4);
            if(level&&!a.young)s.beam(place(.019,.004),place(.028,.003),.0095,.006,dark,4,true);
            return;
        }
        const Section plate[]={
            {place(.009,-.002),.011,.011},{place(.017,-.006),.0138,.0151},
            {place(.023,-.009),.0122,.0138},{place(.033,-.014),.0112,.0104},
            {place(.042,-.017),.0104,.0071},{place(.051,-.019),.0092,.0049},
            {place(.054,-.021),.0064,.0044},{end,.001,.001}
        };
        contour(plate,int(std::size(plate)),level>=3?8:level==2?6:4,true);
        // Basal black knob, larger in a mature male.
        if(!a.young){
            double b=a.female?.0076:.0102;
            V q=place(.019,.004);
            s.beam(q,place(.024,.004),b*.86,b,dark,level>=3?7:5);
            s.beam(place(.024,.004),place(.032,.001),b,.0034,dark,level>=3?7:5,true);
        }
        for(double k:{-1.,1.}){
            V side{k,0.,0.};
            V eye=place(.0042,.004)+side*.018;
            V bridge=place(.021,.007)+side*.0096;
            V corner=place(.017,-.015)+side*.0128;
            V mask=eye+side*.00085;
            s.tri(mask+V{0.,-.004,.0037},bridge,corner,dark,side);
            s.tri(mask+V{0.,-.004,.0037},corner,mask+V{0.,.003,-.004},dark,side);
            s.beam(eye-side*.002,eye+side*.002,.0036,.0031,dark,5,true);
            if(level>=3){
                s.beam(eye+side*.002,eye+side*.0026,.0024,.002,{20,16,12},7,true);
                V dot=eye+side*.0028+V{0.,.0007,.001};
                s.beam(dot,dot+side*.001,.00068,.00029,ivory,4);
                s.beam(place(.027,-.005)+side*.0113,place(.034,-.01)+side*.0106,.0017,.0012,dark,6);
                s.beam(corner,place(.049,-.023)+side*.0088,.0015,.001,dark,5);
            }
        }
    }

    void paddles(){
        double deploy=std::max(g.legs,g.fold);
        for(double sign:{-1.,1.}){
            V hip{sign*.039,-.078,-.043};
            V ankle{sign*(.044+.009*deploy),-.133-.005*std::sin(g.phase)+.015*deploy,-.043-.054*deploy};
            V heel{sign*(.032+.029*deploy),-.157+.071*deploy,-.036-.111*deploy};
            V toes{sign*(.021+.041*deploy),-.206+.194*deploy,-.028-.131*deploy};
            double c=.004+.008*deploy;
            if(level){
                int n=level>=3?5:4;
                s.beam(hip,ankle,.011,.007,m.feet,n);
                s.beam(ankle,heel,.0073,.006,m.feet,n);
            }else{
                V delta{.009,0.,0.};
                s.face(hip-delta,hip+delta,heel+delta,heel-delta,m.feet,{0.,0.,1.});
            }
            V far=toes+V{c,0.,.0028},near=toes-V{c,.006,.003};
            V high=heel+V{.004,0.,0.};
            s.tri(high,far,near,m.feet,{0.,0.,1.});
            s.tri(heel-V{.004,0.,0.},near,high,m.feet,{0.,0.,1.});
            if(level>=2)for(int j=-1;j<=1;j++)s.beam(heel,between(near,far,.5+.5*j),
                                       .0029,.0015,shade(m.feet,1.15),4);
        }
    }

    struct Wing{
        double sign,inner,outer,flex,twist,fold;
        V point(double t,double u,double layer=0.)const{
            double d=.5*t-.24;
            double hand=d<-.046?0.:d>.046?d:(d+.046)*(d+.046)/.184;
            double arm=.5*t-hand;
            double slope=outer+.119*flex*t*t;
            double out=.017+arm*std::cos(inner)+hand*std::cos(slope)-.017*t;
            double front=.065+.043*std::sin(t*pi*1.292)
                       -.084*t*t-.054*flex*std::max(0.,t-.434);
            double chord=(.167+.042*std::sin(t*pi))*(1.-.981*std::pow(t,4.58));
            double fall=chord*(.54-u)*twist*t;
            double high=.012+arm*std::sin(inner)+hand*std::sin(slope)
                      +fall+.019*std::sin(pi*u)*(1.-.74*t)+layer;
            double y=front-u*chord;
            if(fold>.0){
                // Shoulder on the back, primaries carried over the tail.
                double cover=std::sin(pi*t);
                double restY=.057-.253*t-(.065+.051*cover)*(1.-t)*u;
                double restZ=.012+.046*cover-(.042+.036*cover)*u*(.98-.72*t)+layer;
                double restX=.009+.019*(1.-t)+.008*cover+.056*std::sin(pi*u*.66)*cover;
                y+=(restY-y)*fold;
                high+=(restZ-high)*fold;
                out+=(restX-out)*fold;
            }
            return {out*sign,y,high};
        }
    };

    void flightFeathers(const Wing& w){
        // Put the distal ends of the primaries on the actual hand, in
        // order from the longest pair to the shorter inner feathers.
        // A shared surface and a rounded cap on each vane stay closed
        // through wrist flexion and under large changes in bank.
        const int strips=level>=3?(g.fold>.998?15:22):level==2?(g.fold>.998?11:15):level?7:4;
        const int chords=level>=3?4:level==2?3:level?2:1;
        const double thick=level>=2?.009:level?.011:.013;
        V grid[28][6],normals[28][6];
        for(int i=0;i<=strips;++i){
            double u=double(i)/strips;
            for(int j=0;j<=chords;++j){
                double v=double(j)/chords;
                double t=u;
                double sweep=std::sin(pi*u)*ease((u-.234)/.435);
                double curve=ease((u-.59)/.39);
                t+=sweep*.168*(v-.83)-std::sin(pi*u)*.023*(1.-v);
                double y=v*(level<2?1.:.953);
                V p=w.point(t,y,0.);
                // A flexible primary has a slight outwards curl under load.
                double curl=.016*curve*v*(1.-g.fold);
                p=p+V{w.sign*curl*std::cos(w.outer),-.011*curve*v,curl*std::sin(w.outer)};
                grid[i][j]=p;
            }
        }
        for(int i=0;i<=strips;++i)for(int j=0;j<=chords;++j){
            V span=grid[std::min(i+1,strips)][j]-grid[std::max(0,i-1)][j];
            V back=grid[i][std::min(j+1,chords)]-grid[i][std::max(0,j-1)];
            V n=back.cross(span).unit()*w.sign;
            normals[i][j]=n.length()>.98?n:V{0.,0.,1.};
        }
        for(int i=0;i<strips;++i){
            double extent=(i+.5)/strips;
            double primary=ease((extent-.582)/.395);
            double scallop=std::sin(3.9726*i+.37*a.pattern);
            Paint vane=blend(m.top,m.primary,.58+.34*primary);
            vane=shade(vane,1.012+.028*scallop);
            auto node=[&](int k,int j,bool low,Paint colour){
                V p=grid[k][j],n=normals[k][j];
                double u=double(j)/chords;
                if(low)p=p-n*(thick*(1.-.891*u)*(1.-.737*extent*extent));
                return Sample{p,low?n*(-1.):n,colour};
            };
            for(bool low:{false,true}){
                for(int j=0;j<chords;++j){
                    double u=(j+.5)/chords;
                    double row=.95+.046*std::cos(4.951*i+.267*j);
                    Paint colour=blend(m.top,vane,ease((u-.085)*1.849));
                    double depth=.994-.074*std::sin(u*2.*pi)*u;
                    if(low)colour=blend(colour,m.belly,.31);
                    Paint start=shade(colour,depth*(1.-(1.-row)*u*.747));
                    Paint end=shade(colour,depth);
                    Sample p=node(i,j,low,start),q=node(i+1,j,low,end);
                    Sample r=node(i+1,j+1,low,end),t=node(i,j+1,low,start);
                    if(low==(w.sign>0.)){tri(p,q,r);tri(p,r,t);}
                    else{tri(p,t,r);tri(p,r,q);}
                }
                if(level>=2&&(w.fold<.94||i>strips*.56)){
                    auto u=node(i,chords,low,vane),v=node(i+1,chords,low,vane);
                    V dir=(u.p+v.p-grid[i][chords-1]-grid[i+1][chords-1]).unit();
                    V offset=dir*(.011+.004*primary+.001*scallop)*(1.-.648*g.fold);
                    V mid=between(u.p,v.p,.534)+offset;
                    auto n=between(u.n,v.n,.49).unit();
                    Sample a0{between(u.p,v.p,.151)+offset*.69,n,vane};
                    Sample b0{between(u.p,v.p,.827)+offset*.766,n,vane};
                    if(level==2||extent<.27)tri(u,v,{mid,n,shade(vane,.978)});
                    else{tri(u,v,a0);tri(a0,v,b0);tri(a0,b0,{mid,n,shade(vane,.962)});}
                }
            }
            if(w.fold>.998){
                // A swimming bird's mantle rises between the closed wings.
                // Match the actual edge of each folded leading row to
                // avoid seeing a slit of water ahead of the tail.
                auto crown=[&](int j){
                    V p=grid[j][0];
                    double u=double(j)/strips;
                    // The outer edges have a narrow upward curl. Draw
                    // the rounded, continuous cap between them.
                    double loft=.003+.0115*std::sin(pi*u);
                    V edge=p-normals[j][0]*(thick*(1.-.737*u*u));
                    double h=std::max(p.z,edge.z);
                    V centre{0.,p.y,h+loft};
                    V inside{p.x*.619,p.y,h+loft*.857};
                    V border{p.x,p.y,h};
                    V root{p.x*.989,p.y-.0001,h-.011};
                    std::array<Sample,4> line{
                        Sample{centre,{0.,0.,1.},m.top},
                        Sample{inside,V{w.sign*.139,0.,1.}.unit(),shade(m.top,.998)},
                        Sample{border,V{w.sign*.479,.034,.91}.unit(),shade(m.top,.973)},
                        Sample{root,V{w.sign,.012,.24}.unit(),shade(m.top,.922)}
                    };
                    return line;
                };
                auto a=crown(i),b=crown(i+1);
                for(int k=0;k<3;k++){
                    tri(a[k],a[k+1],b[k]);tri(a[k+1],b[k+1],b[k]);
                }
            }
            s.face(grid[i][0],grid[i][0]-normals[i][0]*thick*(1.-.737*extent*extent),
                   grid[i+1][0]-normals[i+1][0]*thick*(1.-.737*extent*extent),
                   grid[i+1][0],m.top,{0.,1.,0.});
        }
    }

    void draw(){
        body();
        if(g.fold<.999||g.legs>.01)paddles();
        double pulse=std::sin(g.phase)*g.effort;
        double flex=std::cos(g.phase)*g.effort;
        for(double k:{-1.,1.}){
            double bank=k*g.bank;
            double arm=.094+.932*pulse-.132*bank;
            double wrist=.029+.962*pulse-.574*flex-.209*bank;
            flightFeathers({k,arm,wrist,flex,-.339*flex+g.pitch*.124,g.fold});
        }
        int n=level>=2?11:level?5:3;
        for(int j=0;j<n;++j){
            auto f=[&](double t){
                return V{.049*t,-m.tail+.034*std::abs(t),-.022+.034*g.fold+.007*t*g.bank};
            };
            double t=2.*j/n-1.,u=2.*(j+1)/n-1.;
            V origin{.037*t,-.101,-.006};
            V end{.037*u,-.101,-.006};
            V tip=f(.5*(t+u))-V{0.,.005,0.};
            s.face(origin,end,f(u),f(t),shade(m.primary,1.+.053*std::cos(3.*j)),{0.,0.,1.});
            s.tri(f(t),tip,f(u),m.primary,{0.,0.,1.});
        }
    }
};
