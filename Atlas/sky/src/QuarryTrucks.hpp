// Two independent truck layouts. A rigid quarry truck has two tyres
// at each end of the rear axle. A six-wheel hauler turns at its hitch.
inline V rockBody(Shape& a,bool rigid,V pivot,double tilt,double fill,uint32_t seed,
                  Stock stock,const Finish& f,int lod){
    Shape b=at(a,pivot,0.,tilt);
    double width=rigid?2.276:1.419;
    double height=rigid?1.992:1.256;
    double nose=rigid?3.602:4.05;
    double tail=rigid?-2.25:-1.403;
    Colour inside=blend(f.steel,f.dust,.53);
    struct Station {double y,floor,top,girth;};
    Station nodes[]={{tail,rigid?.76:.54,rigid?.86:.682,.92},
        {tail+.259,rigid?.649:.46,1.,.986},{-.381,.112,1.,1.},
        {.201,.096,1.,1.},{nose-.64,.102,1.,1.},{nose,.227,1.057,.978}};
    auto edge=[&](int i,double s,int k){
        auto q=nodes[i];double w=q.girth*width;
        if(k<2)return V{s*w*(k==0?.785:.931),q.y,q.floor+(k?.111:0.)};
        return V{s*w,q.y+(i==5?.102:0.),height*q.top};
    };
    for(int i=0;i<5;++i){
        auto l=edge(i,-1.,0),r=edge(i,1.,0),u=edge(i+1,1.,0),v=edge(i+1,-1.,0);
        b.face(l,r,u,v,inside,{0,0,1});
        b.face(l-vertical*.048,r-vertical*.048,u-vertical*.048,v-vertical*.048,f.frame,{0,0,-1});
        for(double s:{1.,-1.}){
            V out{s,0.,0.};
            for(int j=0;j<2;j++){
                auto A=edge(i,s,j),B=edge(i+1,s,j),C=edge(i+1,s,j+1),D=edge(i,s,j+1);
                b.face(A,B,C,D,j?f.body:tone(f.body,.839),out);
                if(lod){
                    V shift=out*.051;
                    b.face(A-shift,B-shift,C-shift,D-shift,inside,out*(-1.));
                    if(i==0)b.face(A,D,D-shift,A-shift,f.steel,{0,-1,0});
                }
            }
            if(lod){
                b.beam(edge(i,s,2),edge(i+1,s,2),.074,.074,tone(f.body,1.067),5);
                b.beam(edge(i,s,1),edge(i+1,s,1),.087,.092,f.body,4);
                if(i>0&&i<5&&rigid){
                    V A=edge(i,s,1),B=edge(i,s,2);
                    b.beam(A+V{.048*s,0.,0.},B+V{.036*s,-.182,0.},.102,.083,tone(f.body,.816),4);
                }
            }
        }
    }
    b.face(edge(5,-1,1),edge(5,1,1),edge(5,1,2),edge(5,-1,2),f.body,{0,1.,0.});
    b.face(edge(5,-1,0),edge(5,1,0),edge(5,1,1),edge(5,-1,1),f.frame,{0,1.,0.});
    if(!rigid){
        Shape gate=at(b,{0.,tail+.213,height},0.,std::min(.94,tilt*1.25));
        gate.box({-width*.918,-.102,-height+.672},{width*.918,.012,-.014},f.body);
        if(lod)for(double s:{-1.,1.}){
            V axis{width*.97*s,tail+.25,height-.033};
            b.beam(axis,edge(2,s,2)-vertical*.122,.056,.054,f.guard,5);
            b.beam(axis,axis+V{.115*s,0,0},.072,.066,f.steel,7,true);
            gate.beam({s*width*.684,-.103,-height+.69},{s*width*.684,-.103,-.028},.056,.044,f.body,6);
        }
    }else{
        // Protective canopy is welded to the headboard and tips with it.
        double rear=nose-.18,end=nose+3.07;
        double z=height*1.056;
        roundBox(b,{-2.184,rear,z-.035},{2.184,end,z+.124},.092,f.body,lod);
        for(double s:{-1.,1.}){
            V q{s*2.061,nose+.039,z};
            b.tri(q,q+V{0,1.114,.0},q+V{0.,-.046,-.484},tone(f.body,.886),{s,0.,0.});
            if(lod){
                V beam{s*1.366,rear+.196,z-.071};
                b.beam(beam,beam+V{0,2.91,.0},.08,.079,tone(f.guard,.816),4);
                V k=edge(5,s,2);
                b.tri(k,k+V{0,-.71,0},k+V{0,-.058,.34},f.body,{s,0,0});
            }
        }
    }
    if(lod)for(double s:{-1.,1.}){
        double x=width*.611*s;
        b.beam({x,tail+.056,nodes[0].floor-.079},{x,-.233,.031},.117,.123,f.frame,4);
        b.beam({x,-.233,.031},{x,nose,.069},.11,.11,f.frame,4);
        V band=edge(4,s,2)-vertical*.124+V{s*.042,0,0};
        b.beam(band,band-V{0.,.864,0},.041,.041,f.stripe,4);
    }
    if(fill>.055)brownCargo(b,{0.,(tail+nose)*.5,.124},width*.902,(nose-tail)*.39,
                           height*.873*fill,seed,stock,f,lod);
    return b.at({0,tail,nodes[0].floor});
}

inline V dumpTruck(Shape& a,Model model,uint32_t seed,Motion m,Stock stock,const Finish& f,int lod){
    bool rigid=model==RigidHaulTruck;
    double tip=std::clamp(m.tipping,0.,1.),angle=tip*(rigid?.96:1.113);
    double steer=std::clamp(m.steering,-.44,.44);
    double rear=rigid?-2.007:-1.78,front=rigid?2.208:2.396;
    double rad=rigid?1.092:.817;
    V pivot=rigid?V{0.,rear-.58,2.294}:V{0.,-3.664,1.789};
    Colour dark=tone(f.frame,.709);
    V y{0,1,0},x{1,0,0};
    for(double s:{-1.,1.}){
        V p{s*(rigid?.56:.541),pivot.y-.177,rigid?1.:.86};
        a.box(p-V{.161,.09,0.},V{p.x+.161,rigid?4.53:.52,pivot.z-.256},f.frame);
        a.beam({p.x,pivot.y,pivot.z-.391},{p.x,pivot.y,pivot.z},.153,.119,f.body,6);
    }
    pin(a,pivot,.142,rigid?1.85:1.57,f,lod);
    axle(a,rear,rigid?1.326:1.127,rad,rigid?.552:.631,m,f,lod,0.,0,rigid);
    if(rigid){
        axle(a,front,1.685,rad,.581,m,f,lod,steer*.71);
        // The high operator platform is offset to the left and leaves the
        // central radiator, two headlamps and ascending staircase exposed.
        roundBox(a,{-1.014,1.16,1.61},{1.054,4.351,2.716},.158,f.body,lod);
        roundBox(a,{-2.218,1.15,2.298},{2.164,4.193,2.491},.095,f.body,lod);
        roundBox(a,{-1.744,4.236,1.031},{1.781,4.737,1.395},.13,f.body,lod);
        cabin(a,{{-1.912,1.413,2.418},{-.39,3.347,4.121},.367,false,BigTruck},f,m,lod,seed);
        roundBox(a,{-.19,1.829,2.436},{1.517,3.613,3.005},.129,tone(f.body,.907),lod);
        grille(a,{0.,4.372,1.899},1.912,1.047,f,lod);
        for(double s:{-1.,1.}){
            V q{s*1.31,4.238,1.799};
            roundBox(a,q-V{.362,.283,.414},q+V{.36,.03,.371},.09,f.body,lod);
            for(double k:{-1.,1.})lamps(a,q+V{.122*k,.052,.04},x,vertical,y,.221,.151,lod);
            V frame{s*2.057,4.063,2.49};
            rails(a,frame,frame-y*2.869,.901,f.stripe,lod);
            if(lod){
                if(s>0)rails(a,frame,V{-.984,4.063,2.49},.885,f.stripe,lod);
                a.box({s*1.16-.343,-.754,.651},{s*1.16+.343,.822,1.954},tone(f.guard,.91));
                for(double t:{-.456,.484})plate(a,{s*1.521,t,1.304},y*.052,vertical*.606,dark);
                V mud{1.652*s,1.004,1.149};
                a.face(mud-x*.438,mud+x*.438,mud+x*.439-vertical*.804,mud-x*.439-vertical*.804,dark,{0,-1,0});
            }
        }
        serviceLadder(a,{-1.811,4.816,.207},{-1.71,4.116,2.47},{.291,0,0},9,f,lod);
        exhaust(a,{1.513,2.048,2.42},1.503,.103,f,lod);
    }else{
        Shape tractor=at(a,{0.,.595,0.},steer);
        double hub=front-.595;
        axle(tractor,hub,1.128,rad,.641,m,f,lod);
        axle(a,rear-1.672,1.127,rad,.631,m,f,lod);
        roundBox(tractor,{-.748,-.074,.816},{.748,4.18,1.616},.123,f.body,lod);
        roundBox(tractor,{-.964,.058,1.458},{.964,2.179,1.806},.141,f.body,lod);
        cabin(tractor,{{-.986,.076,1.336},{.986,2.06,3.348},.179,false,Haulage},f,m,lod,seed);
        const Hood nose[]={{1.983,.879,1.347,2.406},{2.394,.94,1.277,2.359},
            {3.501,.916,1.217,2.221},{4.031,.834,1.177,2.042},{4.267,.74,1.172,1.862}};
        bonnet(tractor,nose,f,lod,false,false);
        roundBox(tractor,{-1.091,3.62,1.033},{1.091,4.37,1.29},.133,f.body,lod);
        grille(tractor,{0.,4.28,1.557},1.32,.547,f,lod);
        exhaust(tractor,{.884,.041,1.416},1.846,.078,f,lod);
        tractor.beam({0,0,.641},{0,0,1.804},.306,.261,f.steel,lod?10:6,true);
        for(double s:{-1.,1.}){
            V u{s,0.,0.};
            wheelGuard(tractor,{s*1.128,hub,rad+.004},rad,.686,s,f,lod,1.368,1.442);
            V p{.719*s,-.19,1.159},q{.774*s,.717,1.214};
            V rod{q.x*std::cos(steer)+q.y*std::sin(steer),.595+q.y*std::cos(steer)-q.x*std::sin(steer),q.z};
            cylinder(a,p,rod,.093,f,lod);
            V trunnion{.872*s,rear-.826,rad};
            a.beam(trunnion-y*.996,trunnion+y*.996,.139,.136,f.guard,6);
            V lamp{.883*s,4.264,1.359};
            roundBox(tractor,lamp-V{.183,.339,.176},lamp+V{.192,.031,.163},.074,dark,lod);
            lamps(tractor,lamp+V{0,.044,.0},x,vertical,y,.242,.146,lod);
            if(lod){
                auto at=[&](int i,double v){
                    auto q=nose[i];
                    return V{s*(q.w+.014),q.y,q.base+(q.top-q.base)*v};
                };
                for(int j=1;j<3;++j){
                    tractor.face(at(j,.18),at(j+1,.18),at(j+1,.82),at(j,.82),dark,u);
                    if(lod>1){
                        V extra=u*.01;
                        tractor.face(at(j,.52)+extra,at(j+1,.52)+extra,at(j+1,.57)+extra,
                                     at(j,.57)+extra,f.stripe,u);
                    }
                }
                auto lower=V{s*1.211,.55,.436},upper=V{s*1.072,.718,1.629};
                serviceLadder(tractor,lower,upper,{0.,.294,0.},5,f,lod);
                rails(tractor,{s*1.081,.112,1.527},{s*1.081,1.168,1.527},.489,dark,lod);
                V p{s*.993,2.641,1.263},q{s*1.094,4.02,1.191};
                tractor.beam(p,q,.086,.079,f.body,5);
                V open{s*.673,.163,1.23};
                tractor.beam(open,open+V{0.,-.287,.647},.059,.055,dark,5);
            }
        }
    }
    for(double s:{-1.,1.}){
        V p=rigid?V{s*.713,-.642,1.004}:V{s*1.026,.386,.886};
        double t=rigid?2.682:1.948;
        V q=pivot+V{s*(rigid?.897:1.355),t*std::cos(angle)+.032*std::sin(angle),t*std::sin(angle)-.032*std::cos(angle)};
        cylinder(a,p,q,rigid?.159:.114,f,lod);
        V gusset=q+V{0.,-.119*std::sin(angle),.119*std::cos(angle)};
        a.beam(gusset,q,.159,.103,f.guard,lod?7:4,true);
        a.beam(p,V{s*.653,p.y,p.z+.102},.164,.141,f.frame,lod?6:4,true);
        V lamp{s*.858,pivot.y-.34,pivot.z-.43};
        a.box(lamp-V{.189,.04,.111},lamp+V{.187,.226,.117},dark);
        lamps(a,lamp-y*.047,x,vertical,y*(-1.),.265,.113,lod,true);
    }
    return rockBody(a,rigid,pivot,angle,m.load*(1.-ease((tip-.44)*2.13)),seed,stock,f,lod);
}

