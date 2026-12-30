#pragma once
#include "PlacesHaul.hpp"

namespace activity::places::equipment {
inline V forkliftTines(Shape& a,V atPoint,double angle,double width,double length,double load,
                      uint32_t seed,Stock stock,const Finish& f,int lod){
    Shape head=at(a,atPoint,0.,angle);
    roundBox(head,{-width*.51,-.151,-.06},{width*.51,.087,.68},.048,f.guard,lod);
    for(double side:{-1.,1.}){
        const double c=width*.28*side;
        const V p{c,.051,-.025},q{c,.076,.584},u{c,length,-.025};
        arm(head,p,q,.083,.062,.057,f.steel,lod);
        arm(head,p,u,.087,.053,.046,f.steel,lod);
        if(lod) {
            const V j{side*width*.50,.094,.62},k{j.x,j.y,1.23};
            arm(head,j,k,.034,.034,.029,f.frame,lod);
            pin(head,p+vertical*.29,.047,.213,f,lod);
        }
    }
    if(lod){
        head.beam({-width*.51,.099,1.22},{width*.51,.099,1.22},.027,.026,f.frame,6,true);
        head.beam({-width*.51,.099,.87},{width*.51,.099,.87},.022,.022,f.frame,6);
        if(lod>1)for(int i=-2;i<=2;++i)
            head.beam({width*i*.161,.10,.63},{width*i*.161,.10,1.22},.016,.016,f.frame,5);
    }
    if(load>.12){
        if(stock==Pallets||stock==Mixed)
            pallets(head,{0,length*.549,-.046},width*.61,length*.39,.62*load,f,seed,lod,true);
        else
            brownCargo(head,{0,length*.562,.021},width*.60,length*.37,.6*load,seed,stock,f,lod);
    }
    return head.at({0,length*.84,.012});
}

inline void operatorSeat(Shape& a,V seat,const Finish& f,int lod){
    roundBox(a,seat+V{-.21,-.24,-.025},seat+V{.21,.23,.09},.074,f.rubber,lod);
    roundBox(a,seat+V{-.21,-.23,.06},seat+V{.21,-.11,.44},.045,f.rubber,lod);
    if(lod){
        const V v=seat+V{0,.473,.409},r=v+V{0,.112,-.743};
        a.beam(v,r,.041,.041,f.frame,6);
        a.beam(v,v+V{0,.037,-.038},.162,.151,f.frame,9,true);
        for(double side:{-1.,1.})
            a.beam(seat+V{side*.28,.079,-.09},seat+V{side*.28,.116,.21},.017,.020,f.steel,5,true);
    }
}

inline V counterbalance(Shape& a,Model model,uint32_t seed,Motion m,Stock stock,const Finish& f,int lod){
    const bool rough=model==RoughTerrainForklift;
    // A Toyota-size gas truck and a four-wheel-drive Manitou-size yard truck.
    // The wide mass is above the steering axle. Only the sump and the final
    // drive sit between the wheels. Leave room for the driver's feet and door.
    const double width=rough?.875:.561,deck=rough?.807:.493,seat=deck+.30;
    const double r=rough?.552:.331,back=rough?-1.83:-1.325,front=rough?1.429:1.097;
    const double roof=rough?2.57:2.116;
    const double lift=keypose(m.phase,{.036,.045,.415,.714,.914,.706,.411,.159})*(rough?2.96:2.17);
    const double pitch=.049+std::sin(m.phase*2.*pi)*.061;
    const double rearR=rough?.397:.246,ry=back+(rough?.517:.479),fy=front-(rough?.623:.441);
    const double rearX=rough?.78:.431,frontX=rough?.807:.447;
    const double tw=rough?.421:.226;
    const double sill=rearR*2.15,step=rough?.479:.258;
    roundBox(a,{-width*.556,back+.046,rearR*.70},{width*.556,front-.052,deck+.036},.087,f.frame,lod);
    roundBox(a,{-width*.97,ry+rearR+.04,step},{width*.97,fy-r-.018,deck},.065,f.body,lod);
    roundBox(a,{-width*.99,back,sill},{width*.99,rough?-.343:-.277,deck+.373},
             width*.441,f.body,lod);
    roundBox(a,{-width*.924,back+.021,rearR*.878},{width*.924,ry-rearR-.009,sill+.099},.128,f.guard,lod);
    roundBox(a,{-width*.75,ry+.13,deck-.13},{width*.75,.205,seat+.107},.125,f.body,lod);
    powerDeck(a,width*.782,back+.072,rough?-.546:-.417,deck+.298,deck+(rough?.636:.552),seed,f,lod);
    axle(a,ry,rearX,rearR,rough?.335:.181,m,f,lod,-m.steering*.71,rough?1:2);
    axle(a,fy,frontX,r,tw,m,f,lod,0.,rough?1:2);
    for(double side:{-1.,1.}){
        V right{side,0.,0.};
        wheelGuard(a,{side*frontX,fy,r},r,tw*1.099,side,f,lod,1.144,1.18);
        if(rough)wheelGuard(a,{side*rearX,ry,rearR},rearR,.387,side,f,lod,.991,1.041);
        if(lod){
            auto q=V{side*(rough?.715:.394),back+.018,deck+.152};
            lamps(a,q,{1.,0.,0.},vertical,{0,-1,0},.137,.074,lod,true);
            plate(a,{width*side*.979,(ry+rearR+fy-r)*.5,step+.07},
                  {0,.314*(fy-r-ry-rearR),0},vertical*.044,f.frame);
            if(rough)serviceLadder(a,{side*.928,-.277,.12},{side*.864,-.277,deck},{0,.233,0},3,f,lod);
            else if(side>0)roundBox(a,{-.524,.269,deck-.066},{.524,.333,deck+.044},.025,f.frame,lod);
        }
    }
    if(rough)
        cabin(a,{{-width*.804,-.54,deck+.137},{width*.71,.596,roof},.119,false,OpenView},f,m,lod,seed);
    else{
        // Open overhead steel guard, protected mast-forward sight line.
        operatorSeat(a,{0,.079,seat+.11},f,lod);
        machineDriver(a,{0,.012,seat+.137},seed,m,lod);
        for(double side:{-1.,1.}){
            const V p{side*width*.86,.71,deck+.149},q{side*width*.91,.56,roof-.08},
                    b{side*width*.881,-.62,deck+.292},r0{side*width*.91,-.50,roof-.074};
            arm(a,p,q,.044,.044,.039,f.frame,lod);
            arm(a,b,r0,.045,.044,.040,f.frame,lod);
            V plateAt{side*width*.86,0.,roof-.049};
            roundBox(a,plateAt+V{-.058,-.563,-.073},plateAt+V{.058,.592,.055},.027,f.frame,lod);
            if(side>0.)a.beam({-.517,-.5,roof-.061},{.517,-.5,roof-.061},.052,.052,f.frame,6,true);
            if(lod)
                lamps(a,q+V{0,.081,-.083},{1,0,0},vertical,{0,1,0},.095,.075,lod);
        }
        a.beam({-width*.91,.56,roof-.078},{width*.91,.56,roof-.078},.038,.040,f.frame,6);
        for(int i=0;i<(lod>1?7:3);++i){
            const double x=width*.87*((i+.5)*2./(lod>1?7:3)-1.);
            a.beam({x,-.50,roof},{x,.56,roof},.029,.028,f.guard,lod?6:4);
        }
        beacon(a,{width*.72,-.39,roof},m,lod);
    }
    // A free lift first, then the inner rails rise with the carriage.
    // The upper crossbar spans the moving rails rather than the outer posts.
    Shape mast=at(a,{0,front,.101},0.,pitch);
    const double outer=roof-.18,travel=std::max(0.,lift-.396*outer);
    const double inner=travel+outer*.892;
    pin(a,{0.,front-.02,r},rough?.127:.094,width*1.291,f,lod);
    roundBox(a,{-width*.38,fy,r*.85},{width*.38,front,r*1.269},.046,f.frame,lod);
    for(double side:{-1.,1.}){
        const V p{side*width*.61,0,0},q=p+vertical*outer;
        arm(mast,p,q,.056,.056,.058,f.frame,lod);
        arm(mast,p+V{-side*.115,.103,travel},p+V{-side*.115,.103,inner},.040,.040,.039,f.steel,lod);
        cylinder(mast,p+V{0.,-.052,.14},p+V{-side*.115,.061,inner-.114},rough?.072:.044,f,lod);
        cylinder(a,{side*width*.491,fy-.231,deck-.022},{side*width*.61,front-.039-pitch*deck,deck+.203},.063,f,lod);
        if(lod>1){
            const V rope[]={p+V{0,-.065,.13},q+V{0,-.064,.035},q+V{0,.048,.035},p+V{0,.060,lift+.18}};
            hose(mast,rope,.016,f.soot,lod);
        }
    }
    for(double atHeight:{.091,outer-.096})pin(mast,{0.,0.,atHeight},.05,width*1.33,f,lod);
    pin(mast,{0.,.103,inner-.056},.054,width*1.22-.179,f,lod);
    return forkliftTines(mast,{0,.17,lift},-pitch*.78,width*1.47,rough?1.165:.991,m.load,seed,stock,f,lod);
}

inline V telescoper(Shape& a,uint32_t seed,Motion m,Stock stock,const Finish& f,int lod){
    constexpr double x=.992,y=1.69,r=.648;
    axle(a,-y,x,r,.47,m,f,lod,-m.steering*.62,1);
    axle(a,y,x,r,.47,m,f,lod,m.steering*.84,1);
    // Low slung loadall chassis with one outboard engine pod. Keep the
    // centre of the main box empty so it can drop between its rear cheeks.
    roundBox(a,{-.697,-2.239,.467},{.69,2.249,1.123},.124,f.guard,lod);
    roundBox(a,{-1.083,-2.379,1.258},{1.061,-1.503,1.472},.13,f.body,lod);
    roundBox(a,{-1.145,-1.02,.73},{-.091,.893,1.19},.075,f.body,lod);
    cabin(a,{{-1.135,-.941,1.073},{-.128,.806,2.507},.164,true,OpenView},f,m,lod,seed);
    roundBox(a,{.652,-1.015,.736},{1.174,1.03,1.137},.114,f.guard,lod);
    Shape motor=at(a,{.943,0,0});
    Hood shroud[]={{-1.16,.196,1.151,1.361},{-.81,.236,1.062,1.636},
                   {.572,.235,1.069,1.572},{1.192,.137,1.214,1.361}};
    bonnet(motor,shroud,f,lod,true,false);
    if(lod){
        louvers(a,{1.179,-.127,1.322},{0,1,0},vertical,{1,0,0},f,lod>1?7:3,1.125,.284);
        exhaust(a,{1.019,-.611,1.514},.593,.046,f,lod);
        serviceLadder(a,{-1.162,.071,.136},{-1.116,.071,1.121},{0,.267,0},3,f,lod);
    }
    for(double side:{-1.,1.}){
        auto p=V{.38+side*.242,-1.71,1.72};
        arm(a,{p.x,-1.471,.878},p,.115,.106,.338,f.body,lod);
        wheelGuard(a,{side*x,y,r},r,.466,side,f,lod,.714,1.213);
        wheelGuard(a,{side*x,-y,r},r,.482,side,f,lod,1.144,1.193);
        lamps(a,{side*.841,-2.38,1.356},{1,0,0},vertical,{0,-1,0},.274,.113,lod,true);
    }
    const double rise=keypose(m.phase,{.12,.10,.28,.64,.90,1.05,.63,.29});
    const double extend=keypose(m.phase,{.06,.08,.17,.43,.82,1.,.59,.18});
    const V pivot{.38,-1.71,1.72},axis{0,std::cos(rise),std::sin(rise)},up{0,-axis.z,axis.y};
    const V shoulder=pivot+axis*3.19,head=shoulder+axis*(.39+2.42*extend);
    Shape boom=at(a,pivot,0.,rise);
    roundBox(boom,{-.259,.0,-.229},{.259,3.19,.229},.072,f.body,lod);
    roundBox(boom,{-.192,2.17,-.155},{.192,3.311+1.424*extend,.155},.043,f.frame,lod);
    roundBox(boom,{-.143,3.05+1.29*extend,-.127},{.143,3.58+2.42*extend,.128},.038,f.steel,lod);
    if(lod){
        roundBox(boom,{-.27,3.03,-.241},{.27,3.215,.244},.04,f.guard,lod);
        plate(boom,{.264,1.89,.084},{0,.89,0},{0,0,.037},f.stripe);
        const V lines[]={pivot+V{.164,-.155,.13},pivot+V{.16,.13,.35},shoulder+up*.219,head+up*.169};
        hose(a,lines,.026,f.soot,lod);
    }
    pin(a,pivot,.163,.58,f,lod);
    cylinder(a,{.37,-.31,1.11},pivot+axis*2.28-up*.248,.123,f,lod);
    cylinder(a,shoulder+V{-.15,0,-.10},head+V{-.15,.08,.04},.077,f,lod);
    if(lod){
        const double down=ease((rise-.32)*2.8)*(std::abs(m.travel)<.01?1.:0.);
        roundBox(a,{-.952,2.146,.714},{.952,2.455,1.114},.062,f.frame,lod);
        for(double side:{-1.,1.}){
            const auto p=V{side*.679,2.382,.829},q=V{side*(1.115+.43*down),2.535,.944-.793*down};
            pin(a,p,.116,.44,f,lod);
            lamps(a,p+V{0,.184,.148},{1,0,0},vertical,{0,1,0},.17,.104,lod);
            arm(a,p,q,.102,.112,.103,f.guard,lod);
            cylinder(a,p+V{0,-.13,.24},q,.071,f,lod);
            a.beam(q-vertical*.094,q,.064,.064,f.steel,6,true);
            a.box(q+V{-.149,-.18,-.15},q+V{.149,.18,-.076},f.steel,false);
        }
    }
    V latch=head+V{-.263,.135,-.176};
    pin(a,head,.092,.56,f,lod);
    for(double s:{-1.,1.}){
        V offset{s*.176,0.,0.};
        arm(a,head+offset,latch+offset,.099,.133,.127,f.guard,lod);
    }
    pin(a,latch,.089,.836,f,lod);
    return forkliftTines(a,latch,.08-rise*.06,1.45,1.244,m.load,seed,stock,f,lod);
}

inline V skidSteer(Shape& a,uint32_t seed,Motion m,const Finish& f,int lod){
    constexpr double tyre=.382;
    axle(a,-.703,.69,tyre,.294,m,f,lod);
    axle(a,.686,.69,tyre,.294,m,f,lod);
    roundBox(a,{-.521,-1.253,.281},{.521,.924,.951},.132,f.frame,lod);
    roundBox(a,{-.717,-1.267,.783},{.717,.969,1.016},.062,f.body,lod);
    powerDeck(a,.596,-1.329,-.453,.931,1.518,seed,f,lod);
    cabin(a,{{-.478,-.546,.924},{.478,.814,2.041},.214,false,Cage},f,m,lod,seed);
    const double lift=keypose(m.phase,{.036,.014,.32,.62,.969,.955,.425,.149});
    const double angle=keypose(m.phase,{-.126,-.142,.156,.198,.238,-.717,-.382,-.211});
    V hinge{0,-1.013,1.728};
    double phi=-.448+lift*1.009;
    V axis{0,std::cos(phi),std::sin(phi)},normal{0,-axis.z,axis.y};
    const V tip=hinge+axis*2.833,knuckle=hinge+axis*1.524+normal*.053;
    const V grip=tip+V{0.,-.473*std::cos(angle)-.069*std::sin(angle),
                            -.473*std::sin(angle)+.069*std::cos(angle)};
    for(double side:{-1.,1.}){
        V off{side*.639,0.,0.};
        V p=hinge+off,q=knuckle+off,u=tip+off;
        arm(a,off+V{0,-1.067,.832},p,.142,.128,.233,f.body,lod);
        pin(a,p,.101,.291,f,lod);
        arm(a,p,q,.085,.093,.137,f.body,lod);
        arm(a,q,u,.092,.093,.125,f.body,lod);
        pin(a,u,.084,.224,f,lod);
        V base=off+V{0,-.713,.879};
        cylinder(a,base,q-normal*.066,.083,f,lod);
        pin(a,base,.065,.256,f,lod);
        V rocker=q+axis*.312+normal*.113;
        pin(a,rocker,.063,.212,f,lod);
        cylinder(a,rocker,grip+off,.067,f,lod);
        if(lod){
            lamps(a,off+V{0,-1.297,1.031},{1,0,0},vertical,{0,-1,0},.133,.063,lod,true);
            auto line=V{side*.09,0,0};
            V tube[]={p+line*.925,p+axis*.299+normal*.11+line,
                      q+normal*.087+line,rocker+line};
            hose(a,tube,.022,f.soot,lod);
        }
    }
    pin(a,grip,.073,1.409,f,lod);
    bucket(a,tip,angle,1.723,.999,.664,m.load*keypose(m.phase,{0.,.04,.94,1.,1.,.33,.04,0.}),seed,f,lod,6);
    return a.at(tip+V{0,.54,-.21});
}

inline V trackCarrier(Shape& a,uint32_t seed,Motion m,Stock stock,const Finish& f,int lod){
    tracks(a,.591,2.756,.337,.298,m.travel,f,lod,5);
    roundBox(a,{-.549,-1.335,.453},{.549,1.406,.88},.095,f.guard,lod);
    powerDeck(a,.53,-1.296,-.702,.817,1.176,seed,f,lod);
    roundBox(a,{-.367,-1.058,.731},{.371,-.421,1.229},.081,f.body,lod);
    V seat{-.052,-.659,1.181};
    operatorSeat(a,seat,f,lod);
    machineDriver(a,seat+V{0,-.034,.032},seed,m,lod);
    for(double side:{-1.,1.}){
        const V p{side*.511,-1.157,.815},q=p+V{0,.132,1.464};
        arm(a,p,q,.047,.047,.054,f.frame,lod);
        arm(a,q,q+V{0,1.013,.013},.042,.042,.042,f.frame,lod);
        if(lod){
            V rail[]={p+V{0,.044,.379},p+V{0,.388,.649},p+V{0,.922,.631},p+V{0,.971,.044}};
            hose(a,rail,.027,f.frame,lod);
            lamps(a,{side*.374,-1.299,1.023},{1,0,0},vertical,{0,-1,0},.192,.097,lod,true);
        }
    }
    roundBox(a,{-.594,-1.118,2.263},{.591,.027,2.364},.082,f.body,lod,false);
    beacon(a,{.451,-.962,2.362},m,lod);
    const double tilt=m.tipping<0.?keypose(m.phase,{.04,.05,.05,.31,.75,.69,.29,.10}):m.tipping;
    const double angle=tilt*.96;
    const V p{0,1.35,.84};
    const V pinRear=p+V{0,-1.27*std::cos(angle),1.27*std::sin(angle)};
    cylinder(a,{0,-.36,.56},pinRear,.079,f,lod);
    Shape tip=at(a,p,pi,0.);
    return loadBed(tip,{},angle,.707,1.44,.547,m.load*(1.-ease((angle-.41)*2.4)),seed,stock,f,lod,false);
}

inline V yardTractor(Shape& a,uint32_t seed,Motion m,const Finish& f,int lod){
    // Terminal tractors use an offset cab with a straight rear walk-through.
    // Articulate the saddle and its paired rams about the same rear hinge.
    axle(a,1.417,.993,.526,.344,m,f,lod,m.steering*.731,2);
    axle(a,-1.584,.663,.523,.347,m,f,lod,0.,2,true);
    roundBox(a,{-.493,-2.523,.414},{.493,2.382,1.142},.084,f.frame,lod);
    roundBox(a,{-.566,-2.47,1.088},{.566,.416,1.286},.074,f.guard,lod);
    roundBox(a,{-1.138,-.782,.514},{1.132,.798,1.175},.121,f.body,lod);
    roundBox(a,{-1.187,.497,1.096},{1.19,2.416,1.347},.075,f.body,lod);
    roundBox(a,{-1.188,2.073,.553},{1.191,2.492,1.161},.105,f.body,lod);
    roundBox(a,{-1.222,2.253,.421},{1.224,2.517,.668},.064,f.guard,lod);
    roundBox(a,{-1.168,-2.639,.629},{1.168,-2.341,1.024},.084,f.guard,lod);
    grille(a,{0,2.501,.891},1.25,.426,f,lod);
    cabin(a,{{-1.125,.372,1.176},{.262,2.39,3.012},.116,false,Haulage},f,m,lod,seed);
    roundBox(a,{.33,.828,1.266},{1.13,2.331,1.451},.052,f.guard,lod);
    exhaust(a,{.338,.648,1.212},1.799,.084,f,lod);
    double u=.081+keypose(m.phase,{.0,.09,.39,.75,.83,.44,.18,.09})*.327;
    V rear{0.,-2.392,1.188},fifth=rear+V{0.,.969*std::cos(u),.969*std::sin(u)+.128};
    a.beam(fifth-vertical*.161,fifth,.292,.307,f.frame,lod?10:6,true);
    // Two cast horns leave the characteristic V lead-in to the kingpin.
    for(double s:{-1.,1.}){
        V right{s,0,0};
        V q=rear+right*.241,head=fifth+right*.236;
        arm(a,q,head,.134,.143,.156,f.body,lod);
        cylinder(a,{s*.357,-.723,.622},head,.076,f,lod);
        arm(a,head+V{.083*s,-.414,.009},head+V{-.129*s,.265,.009},.146,.219,.072,f.soot,lod);
        for(double y:{1.417,-1.584}){
            bool front=y>0;
            V c{s*(front?.993:.849),y,.527};
            wheelGuard(a,c,.529,front?.399:.698,s,f,lod,1.17,1.258);
        }
        lamps(a,{s*.891,-2.645,.812},{1,0,0},vertical,{0,-1,0},.341,.161,lod,true);
        lamps(a,{s*.888,2.501,.887},{1,0,0},vertical,{0,1,0},.34,.191,lod);
        if(lod){
            V box{s*.838,-.014,.555};
            roundBox(a,box-V{.31,.524,.139},box+V{.31,.38,.46},.076,f.frame,lod);
            serviceLadder(a,{s*1.259,-.187,.112},{s*1.096,-.187,1.17},{0.,.29,0.},3,f,lod);
            rails(a,{s*1.099,-.734,1.179},{s*1.099,.333,1.179},.784,f.stripe,lod);
            if(s>0.)rails(a,{s*1.097,.343,1.317},{s*1.097,2.202,1.317},.641,f.stripe,lod);
            if(lod>1){
                V line[]={{.359+s*.138,.357,1.398},{.47+s*.194,.362,1.894},
                          {.492+s*.167,.132,2.028},{.534+s*.15,-.179,1.671},
                          {.537+s*.213,-.371,1.264},{.436+s*.137,-.462,1.142}};
                hose(a,line,.034,s>0.?Colour{161,61,44}:Colour{180,143,68},lod);
            }
        }
    }
    return a.at(fifth);
}

inline V backhoe(Shape& a,uint32_t seed,Motion m,const Finish& f,int lod){
    // Unequal tyres and a pinched waist are central to the familiar UK
    // backhoe silhouette. The front and rear tools have their own pivots.
    constexpr double ax=-1.231,R=.727,y=1.158,r=.486;
    axle(a,ax,.948,R,.439,m,f,lod,0.,1);
    axle(a,y,.924,r,.339,m,f,lod,m.steering*.71,1);
    roundBox(a,{-.647,-2.1,.521},{.646,1.946,1.082},.122,f.frame,lod);
    roundBox(a,{-.748,-1.379,.814},{.748,.536,1.209},.078,f.body,lod);
    powerDeck(a,.587,.42,2.141,.942,1.677,seed,f,lod);
    cabin(a,{{-.731,-1.383,1.064},{.731,.519,2.917},.157,false,LoaderCab},f,m,lod,seed);
    exhaust(a,{-.477,.635,1.492},1.079,.048,f,lod);
    double lift=keypose(m.phase,{.089,.128,.329,.511,.635,.622,.381,.273});
    double phi=-.47+.991*lift;
    V origin{0.,.383,1.576};
    V axis{0.,std::cos(phi),std::sin(phi)},up{0.,-axis.z,axis.y};
    V tip=origin+axis*2.546,link=origin+axis*1.523+up*.174;
    double tilt=-.086+.264*lift;
    V lip=tip+V{0.,-.541*std::cos(tilt)-.121*std::sin(tilt),
                    -.541*std::sin(tilt)+.121*std::cos(tilt)};
    pin(a,origin,.113,1.58,f,lod);
    pin(a,lip,.091,1.539,f,lod);
    for(double s:{-1.,1.}){
        V right{s,0.,0.};
        wheelGuard(a,{s*.948,ax,R},R,.488,s,f,lod,1.44,1.199);
        wheelGuard(a,{s*.924,y,r},r,.368,s,f,lod,.91,1.277);
        V off=right*.679;
        arm(a,origin+off,link+off,.095,.077,.131,f.body,lod);
        arm(a,link+off,tip+off,.078,.109,.106,f.body,lod);
        cylinder(a,{s*.674,.551,.754},link+off,.084,f,lod);
        cylinder(a,link+off+up*.076,lip+off,.061,f,lod);
        pin(a,link+off,.073,.237,f,lod);
        if(lod){
            serviceLadder(a,{s*.928,.07,.15},{s*.743,.07,1.139},{0.,.241,0.},3,f,lod);
            auto back=V{s*.974,-1.784,1.379};
            a.box(back-V{.093,.063,.084},back+V{.091,.061,.08},f.frame);
            lamps(a,back+V{0.,-.067,0.},{1,0,0},vertical,{0,-1,0},.141,.103,lod,true);
            plate(a,{s*.593,.872,1.514},{0.,.248,0.},vertical*.071,f.soot);
        }
    }
    bucket(a,tip,tilt,2.313,1.107,.779,0.,seed,f,lod,7);
    // Vertical pads flanking the sideshift rails, typical of a British 3CX.
    roundBox(a,{-1.158,-2.28,.565},{1.158,-2.002,1.241},.048,f.guard,lod);
    for(double s:{-1.,1.}){
        V pad{s*1.014,-2.15,std::abs(m.travel)<.01?.071:.42};
        roundBox(a,pad-V{.191,.196,.066},pad+V{.191,.196,.044},.073,f.frame,lod);
        roundBox(a,pad-V{.113,.117,.039},{pad.x+.112,pad.y+.116,.719},.028,f.steel,lod);
        roundBox(a,{pad.x-.143,pad.y-.14,.503},{pad.x+.143,pad.y+.14,1.681},.032,f.body,lod);
        if(lod){
            V p{0.,-2.302,.884+s*.212},dx{.881,0.,0.};
            a.beam(p-dx,p+dx,.052,.052,f.steel,5);
        }
    }
    a.beam({0,-2.276,.657},{0,-2.276,1.392},.257,.257,f.body,lod?11:6,true);
    Shape swing=at(a,{0,-2.276,1.213},pi+keypose(m.phase,{-.12,-.34,-.37,.02,.26,.27,.18,.08}));
    const double a1=keypose(m.phase,{.368,.321,.528,.762,.844,.683,.53,.436});
    const double a2=keypose(m.phase,{-1.38,-1.457,-1.26,-1.13,-1.07,-1.094,-1.171,-1.253});
    V v{0.,std::cos(a1),std::sin(a1)},n{0.,-v.z,v.y};
    V knee=v*.853+n*.161,e=v*1.752,t=e+V{0,1.191*std::cos(a2),1.191*std::sin(a2)};
    arm(swing,{},knee,.172,.159,.211,f.body,lod);
    arm(swing,knee,e,.156,.126,.157,f.body,lod);
    arm(swing,e,t,.106,.088,.116,f.body,lod);
    pin(swing,e,.108,.342,f,lod);
    V rocker=e+(e-t)*.188;
    arm(swing,e,rocker,.111,.077,.063,f.body,lod);
    cylinder(swing,{0.,.031,-.349},knee-n*.137,.087,f,lod);
    cylinder(swing,knee+n*.105,rocker,.063,f,lod);
    if(lod){
        V pipe[]={{.11,0,.025},knee+n*.29+V{.091,0,0},e+V{.121,-.19,.137},e+V{.12,.118,.103}};
        hose(swing,pipe,.027,f.soot,lod);
    }
    const double fill=m.load*keypose(m.phase,{.04,.18,.82,1.,1.,.37,.06,.01});
    double roll=keypose(m.phase,{.18,.069,-.363,-.686,-.596,.711,.606,.37});
    V lug=t+V{0.,.119*std::cos(roll)+.122*std::sin(roll),.119*std::sin(roll)-.122*std::cos(roll)};
    cylinder(swing,e+(t-e)*.191+V{0.,.071,0.},lug,.055,f,lod);
    dipperBucket(swing,t,roll,.723,.528,fill,seed+39u,f,lod);
    return swing.at(t);
}
} // namespace activity::places::equipment
