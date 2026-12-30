inline void Pair::motorcycle(){
    const bool broad=type==Tourer||type==Adventure;
    const bool racing=type==Sports;
    const bool classic=type==Classic;
    const bool small=type==Commuter;
    const int n=quality(3,4,5,9);
    V rear=wheel(-1),front=wheel(1);
    V pivot{-.203,0,.426},neck{ax-.252,0.,scoot?.804:.966};
    double z=a.saddleZ;
    V lower{.176,0,.39};
    // Left chain, box-section swing arm and a raked telescopic fork.
    for(double s:{-1.,1.}){
        V a=front+V{0.,s*.101,0.},b=neck+V{0.,s*.098,0.};
        V c=a+(b-a)*.414;
        link(a,c,lod==1?.043:.035,bump,steel);
        link(c,b,.029,classic||small?tin:racing||broad?P{176,131,58}:rail,steel);
        V end=rear+V{0.,s*(scoot?.092:.129),0.};
        link(end,pivot+V{0.,s*.109,0.},.044,scoot?hub:rail,steel);
        if(classic||small||scoot){
            V seat{-.378,.132*s,z-.088};
            link(end+V{.149,0,.041},seat,.026,hub,steel);
            if(lod>=2)link(end+V{.153,.001,.052},seat*.56+end*.44,.034,tin,steel);
        }
        auto handle=grip(s);
        V rise{neck.x-.072,.187*s,scoot?handle.z-.011:neck.z+.029};
        link(neck,rise,.023,tin,steel);
        link(rise,handle,.017,rim,steel);
        if(lod==2){
            V mirror=handle+V{.094,.067*s,.153};
            link(handle,mirror,.014,coal,blacktop);
            link(mirror-V{0,.053,0},mirror+V{0,.053,0},.041,lining,blacktop,4);
        }else if(lod>=3){
            link(handle+V{0.,.081*s,0.},handle-V{0.,.078*s,0.},.022,tyre,blacktop);
            V mirror=handle+V{.092,.061*s,.155};
            V root=handle+V{.034,-.044*s,.011};
            link(handle,root,.014,lining,steel,4);
            link(root,mirror,.012,coal,blacktop,4);
            dome(mirror,{.034,.083,.048},lining,blacktop,6,3,.27);
            if(lod==3){
                dome(mirror-V{.021,.0,-.004},{.019,.067,.04},rim,glass,6,3,.27);
                link(handle+V{.06,.108*s,-.013},root,.008,rail,steel,4);
                V guide=axisMix(root,neck,.566)+V{.083,.019*s,-.046};
                link(root,guide,.006,coal,blacktop,3);
                link(guide,neck,.006,coal,blacktop,3);
            }
        }
    }
    if(lod>=3){
        V dash{neck.x-.017,0.,scoot?a.gripZ-.038:neck.z+.055};
        link(neck,dash,.05,hub);
        if(classic||small||type==Roadster){
            for(double s:{-1.,1.}){
                V dial=dash+V{0,.055*s,.006},tip=dial+V{-.025,.0,.052};
                rod(dial,tip,.051,hub,steel,7,true);
                rod(tip,tip+V{-.004,0,.007},.042,lining,glass,7,true);
            }
        }else pod(dash,{.073,.118,.052},lining,blacktop,.211);
    }
    link(rear+V{0,.143,.044},pivot+V{0,.144,.056},.016,hub,steel);
    if(lod>=3){
        link(rear+V{0,.144,-.061},pivot+V{0,.144,-.024},.009,coal,steel);
        rod(rear+V{0,.122,0},rear+V{0,.139,0},.095,hub,steel,9,true);
    }
    if(!scoot){
        // Backbone and engine supported between the headstock and pivot.
        for(double s:{-1.,1.}){
            V base=pivot+V{0,.116*s,0},post=neck+V{0,.074*s,0};
            link(post,base,.046,racing?body:hub,steel);
            link(base,{-.532,.102*s,z-.017},.035,bump);
            if(lod>=2){
                link(base,lower+V{0,.124*s,0},.029,hub);
                link(post,lower+V{0,.124*s,0},.026,hub);
                link(base,peg(s),.023,rim);
            }
        }
        double width=small?.118:classic?.154:broad?.197:.17;
        driveCase(width,pivot,neck);
        if(lod>=3){
            int exhaust=small?1:classic||broad?2:4;
            for(int k=0;k<exhaust;k++){
                double y=.056*(k-.5*(exhaust-1));
                V port{.195,y,.638},bend{.289,y,.44},under{.172,y*.859,.256};
                P tube=classic?tin:P{150,134,103};
                link(port,bend,.022,tube);
                link(bend,under,.022,tube);
                link(under,{-.261,-.111+y*.411,.249},.022,tube);
            }
        }
        // Tank is fuller at the front and narrows at the rider's knees.
        double raise=classic?.954:racing?.995:broad?1.049:.955;
        double breadth=classic?.164:small?.144:broad?.231:.196;
        mould({{-.124,z+.008,.071,.057},{-.011,z+.048,breadth*.806,.095},
                {.17,raise-.063,breadth,.138},{.321,raise-.064,breadth*.827,.119},
                {neck.x,raise-.107,.075,.041}},body,paint,n);
        if(lod==3){
            rod({.174,0,raise+.073},{.174,0,raise+.082},.048,rail,steel,10,true);
            for(double s:{-1.,1.}){
                V a{.213,breadth*s,.899};
                link(a-V{.076,.012*s,.0},a+V{.054,-.012*s,-.023},.012,pale,paint,4);
            }
        }
    }else{
        // The footwell is open behind the fairing. Rear transmission
        // housing, luggage bucket, floor and leg shield are separate.
        mould({{-.81,.594,.085,.045},{-.636,.652,.195,.106},{-.334,.611,.208,.182},
                {-.104,.49,.171,.228},{-.018,.368,.122,.091}},body,paint,n,0.,.723);
        box({.109,0.,.263},{.246,.206,.041},textile,blacktop,true);
        mould({{.237,.378,.155,.096},{.354,.466,.211,.208},
              {.437,.626,.228,.271},{.512,.682,.214,.159},{.596,.725,.195,.122},
              {.649,.743,.125,.065},{.675,.782,.044,.023}},body,paint,n);
        for(double s:{-1.,1.}){
            const auto edge=V{.321,s*.198,.395};
            const auto lower=V{.259,s*.182,.312};
            const auto inset=V{.408,s*.223,.647};
            const auto vent=V{.464,s*.219,.595};
            polygon(lower,edge,vent,inset,lining,blacktop);
            link(inset,V{.545,s*.204,.793},.012,lining,blacktop,4);
            link(inset,vent,.008,hub,steel,4);
            link(edge,lower,.01,hub,blacktop,4);
            link(lower,V{-.21,s*.169,.314},.013,lining,blacktop);
            if(lod>=3){
                link({.004,s*.210,.513},{-.165,s*.207,.686},.012,rim,steel,4);
                link({-.23,s*.218,.619},{-.46,s*.219,.709},.007,tin,steel,4);
            }
        }
        pod({-.446,.098,.313},{.269,.074,.097},hub,steel,-.117);
    }
    if(lod>=2){
        // Right silencer with dark outlet and short polished end cap.
        V join{-.229,-.139,.254},up{-.529,-.181,.346},tip{-.841,-.179,classic?.36:.44};
        link(join,up,.034,rim);
        taper(up,tip,.059,.073,classic?tin:rim,steel,7,true);
        V d=(tip-up).unit();
        rod(tip,tip+d*.024,.047,coal,blacktop,7,true);
        if(classic){
            up.y=-up.y;tip.y=-tip.y;
            taper(up,tip,.049,.059,tin,steel,7,true);
        }
    }
    double tail=racing?-.72:scoot?-.803:-.835;
    double lift=racing?.172:classic?.026:.091;
    if(!scoot)mould({{tail,z+lift-.056,.081,.031},{-.511,z-.024+lift*.43,.162,.092},
        {-.284,z-.073,.141,.086},{-.09,z-.109,.093,.077}},body,paint,n);
    mould({{tail+.091,z+lift,.081,.028},{-.476,z+lift*.726,.168,.044},
           {a.saddleX,z-.021,.147,.043},{-.027,z+.016,.063,.028}},tyre,blacktop,n);
    if(lod>=2){
        if(!scoot&&lod==3){
            auto liner=[&](double t,double v){
                double b=-.388+t*1.49,d=(v-.5)*2.;
                V normal{std::sin(b),0,std::cos(b)};
                V q=rear+normal*(a.rear+.061-.027*d*d)+V{0.,d*.107,0.};
                return Point{q,(normal+V{0.,.54*d,0.}).unit()};
            };
            surface(liner,lod==3?7:4,2,lining,blacktop);
            link(rear+V{0,0,a.rear+.05},{-.595,0.,z},.057,tyre,blacktop);
        }
        box({tail-.01,0,z+lift-.048},{.026,.099,.035},cherry,lens);
        if(lod>=3)for(double s:{-1.,1.}){
            V rearLamp{tail+.044,s*.175,z+lift-.067};
            link({tail+.051,0,z+lift-.076},rearLamp,.009,hub);
            dome(rearLamp,{.032,.034,.021},amber,lens,6,3);
        }
        V plateAt{tail-.095,0,z+lift-.212};
        link({tail+.022,0,z+lift-.074},plateAt,.041,tyre,blacktop);
        auto label=[&](double y,double t){return plateAt+V{.044*t,y*.093,.067*t};};
        polygon(label(1,-1),label(-1,-1),label(-1,1),label(1,1),plate);
        if(lod==3)for(int i=-1;i<=1;i++)for(double v:{-.38,.37})
            link(label(.55*i-.17,v),label(.55*i+.12,v),.007,coal,blacktop,3);
    }
    if(bagged){
        for(double s:{-1.,1.}){
            V c{-.605,.277*s,z-.126};
            link({-.674,0,z-.023},c,.031,hub);
            link({-.423,.106*s,z-.034},c,.026,lining);
            mould({{c.x-.227,c.z,.086,.134},{c.x-.143,c.z,.122,.17},
                   {c.x+.157,c.z,.112,.151},{c.x+.224,c.z,.088,.105}},
                   type==Adventure?rail:body,type==Adventure?steel:paint,lod>=3?8:5,c.y,.379);
            if(lod>=3){
                box(c+V{0,0,.151},{.198,.113,.023},lining,blacktop);
                box(c+V{-.212,0.,-.019},{.019,.067,.036},red,lens);
                for(double x:{-.755,-.467})box({x,c.y+s*.116,c.z},{.019,.009,.129},hub,steel);
            }
        }
    }
    if(type==Courier||type==Tourer){
        link({-.55,0.,z-.063},{-.836,0.,z+.131},.041,hub);
        V c{-.761,0.,z+.303};
        box(c-V{0,0,.165},{.179,.132,.026},bump,steel,true);
        mould({{-.979,c.z,.181,.107},{-.918,c.z,.237,.159},{-.603,c.z,.234,.16},{-.558,c.z,.19,.117}},
              type==Courier?body:lining,paint,n,0.,type==Courier?.33:.583);
        if(lod>=2)box({-.967,0,c.z+.045},{.021,.178,.024},cherry,lens);
    }
    if(broad||racing||scoot){
        double base=scoot?.886:racing?.936:1.013;
        double tip=scoot?.719:racing?.81:.773;
        double w=scoot?.213:racing?.226:.267;
        const bool rally=type==Adventure;
        const double nose=rally?tip-.063:tip;
        mould({{neck.x-.053,base-.117,.102,.087},{neck.x+.069,base-.076,w,.154},
            {tip-.129,base-.047,w*.887,.107},{nose-.025,base-.046,rally?.123:.106,rally?.101:.061},
            {nose,base-.048,rally?.105:.063,rally?.076:.042}},body,paint,n,0.,.734);
        if(!scoot)bodykit(w,base,tip);
        if(rally){
            // A tall navigation fairing, inset four-lamp assembly and
            // separate wheel beak give the trail machine a narrow nose.
            const V c{nose+.008,0.,base-.022};
            mould({{nose-.116,base+.019,.146,.157},{nose-.039,base+.035,.129,.139},
                   {nose+.002,base,.104,.102}},lining,blacktop,n,0.,.573);
            for(double s:{-1.,1.}){
                for(int i:{0,1}){
                    auto m=c+V{.002,s*(i?.044:.053),i?.066:-.007};
                    rod(m-V{.016,0.,0.},m,.036,hub,steel,lod>=3?8:5,true);
                    rod(m,m+V{.004,0.,0.},.025,i?tin:pale,lens,lod>=3?8:5,true);
                }
                link(c+V{0.,s*.083,.096},c+V{-.045,s*.119,.168},.011,hub);
            }
            mould({{nose-.178,base-.101,.103,.045},{nose-.054,base-.115,.132,.029},
                   {nose+.047,base-.121,.091,.014},{nose+.083,base-.122,.063,.008}},body,paint,n);
        }else for(double s:{-1.,1.}){
            // Lens and dark gasket are flush to the swept nose of the
            // cowl. The outer point climbs towards the indicator.
            auto lensSurface=[&](double u,double v,double shell){
                const double width=scoot?.171:racing?.168:.193;
                const double height=(scoot?.058:racing?.051:.072)*(1.-.61*u*u);
                const double x=tip+.005-u*(scoot?.046:.062)-.029*u*u-.018*(v-.5)+shell;
                const double z=base-.059+u*(scoot?.018:racing?.048:.021)+(v-.5)*height;
                return Point{{x,s*((racing?.039:.014)+width*u),z},V{1.,s*(.33+.27*u),.338}.unit()};
            };
            auto socket=[&](double u,double v){return lensSurface(u,v,.0);};
            auto bulb=[&](double u,double v){return lensSurface(.083+.831*u,.147+.66*v,.003);};
            surface(socket,4,1,lining,blacktop);
            surface(bulb,4,1,racing?P{167,187,199}:P{196,209,204},lens);
            if(lod>=3){
                const auto brow=[&](double u,double v){return lensSurface(.047+.906*u,.714+.144*v,.006);};
                surface(brow,4,1,pale,lens);
                const auto outer=socket(1.,.61).p;
                link(outer,outer+V{-.059,s*.021,.023},.012,amber,lens,5);
            }
        }
        // Short, sloping sports screen and a taller touring screen.
        if(!scoot||lod>1){
            auto visor=[&](double u,double v){
                double t=u*2.-1.,lift=(rally?.401:broad?.316:racing?.149:.121);
                V q{tip-.116-(rally?.103:.174)*v-.071*t*t,(1.-.266*v)*w*(rally?.639:.799)*t,base+.003+lift*v-(.021+.046*v)*t*t};
                return Point{q,V{1.,.67*t,(rally?.103:.174)/lift}.unit()};
            };
            surface(visor,lod==1?2:6,1,screen,glass);
            if(lod>=2)for(double side:{0.,1.})
                link(visor(side,0).p,visor(side,1).p,.008,bump,blacktop,4);
        }
    }else{
        double radius=classic?.107:.084;
        V bulb{ax-.134,0.,classic?.959:.907};
        link(neck,bulb,.046,hub);
        rod(bulb-V{.094,0,0},bulb,radius,hub,steel,n,true);
        rod(bulb,bulb+V{.023,0,0},radius,tin,steel,n);
        if(lod>=3)for(double s:{-1.,1.}){
            V lamp=bulb+V{-.039,.164*s,-.017};
            link(bulb,lamp,.013,hub);
            dome(lamp,{.035,.034,.024},amber,lens,6,3);
        }
        dome(bulb+V{.02,0.,0.},{.021,radius*.917,radius*.917},tin,lens,n,3);
        if(lod==3){
            for(double s:{-1.,1.}){
                link(bulb+V{.032,s*radius*.779,.001},bulb+V{.043,0.,.001},.008,classic?rail:lining,steel,4);
                link(bulb+V{.027,s*radius*.629,.047},bulb+V{.041,0.,.047},.006,pale,lens,4);
            }
        }
    }
    if(lod>=2){
        // A short mudguard follows the circular tyre with daylight below.
        auto guard=[&](double t,double v){
            double b=-.944+t*1.58,d=(v-.5)*2.;
            V normal{std::sin(b),0,std::cos(b)};
            V q=front+normal*(a.front+.036-.027*d*d)+V{0.,d*.083,0.};
            return Point{q,(normal+V{0.,.54*d,0.}).unit()};
        };
        surface(guard,lod==3?10:5,lod==3?4:2,classic?tin:body,classic?steel:paint);
    }
}

