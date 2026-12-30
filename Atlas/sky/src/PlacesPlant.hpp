#pragma once
#include "PlacesYard.hpp"

namespace activity::places::equipment {
inline void truss(Shape& a,V root,V tip,double width,double chord,const Finish& f,int lod,bool closed=true){
    const V up=(tip-root).unit().cross({1,0,0})*(-1.);
    // Constant-section panels. Only the heel and head of a crane jib taper.
    // Keep the bay positions through the middle distance, when the openings
    // in the lattice are still easy to distinguish against the sky.
    double run=(tip-root).length();
    int n=std::clamp(int(std::round(run/(closed?1.19:.892))),3,16);
    if(!lod&&!closed&&run<7.)n=std::max(3,(n+1)/2);
    auto rail=[&](int k,int i){
        double t=double(i)/n;
        double ramp=closed?std::min(1.,std::min(7.2*t,7.2*(1.-t))):1.;
        double w=width*(.636+.364*ramp),s=chord*(.36+.64*ramp);
        return root+(tip-root)*t+V{(k&1?1.:-1.)*w,0,0}+up*((k&2?1.:-1.)*s);
    };
    const double rod=chord*.135;
    for(int k=0;k<4;++k)for(int i=0;i<n;++i){
        const V p=rail(k,i),q=rail(k,i+1),r=rail(k^2,i+1),s=rail(k^2,i);
        if(!lod){
            // Crossed strips retain the principal chords on a distant open jib.
            auto flat=[&](V l,V r,double w,Colour paint){
                V side{w,0.,0.},height=up*w;
                a.face(l-side,l+side,r+side,r-side,paint,up);
                a.face(l-height,l+height,r+height,r-height,paint,{1.,0,0});
            };
            flat(p,q,rod,f.body);
            if(!(k&2))flat(i&1?s:p,i&1?q:r,rod*.659,f.body);
            if(closed&&!(k&1))a.beam(i&1?rail(k^1,i):p,i&1?q:rail(k^1,i+1),rod*.55,rod*.55,f.guard,3);
            continue;
        }
        a.beam(p,q,rod,rod*.91,f.body,lod>1?5:4);
        if((k&2)==0){
            a.beam(i&1?s:p,i&1?q:r,rod*.68,rod*.68,tone(f.body,.91),lod>1?5:4);
            if(lod||i%2==0)a.beam(p,s,rod*.67,rod*.67,f.guard,4);
        }
        if(closed&&!(k&1))
            a.beam(i&1?rail(k^1,i):p,i&1?q:rail(k^1,i+1),rod*.63,rod*.63,f.guard,4);
    }
}

inline void craneHook(Shape& a,V end,double drop,double radius,double sway,const Finish& f,int lod){
    const V block=end+V{std::sin(sway)*drop*.15,-std::cos(sway)*drop*.059,-drop};
    for(double x:{-.081,.081}){
        const V offset{x,0,0};
        a.beam(end+offset,block+offset,.017,.017,f.soot,lod>1?5:4);
    }
    a.beam(block+V{-.16,0,0},block+V{.16,0,0},radius,radius,f.guard,lod?10:6,true);
    if(lod)for(double k:{-.078,.081})
        plate(a,block+V{k,-radius-.013,0},{.036,0,.048},{0,0,.044},f.stripe);
    const V p[]={block,block+V{0,0,-.21},block+V{0,.072,-.36},
                block+V{0,.237,-.386},block+V{0,.331,-.285},block+V{0,.299,-.206}};
    for(int j=0;j<5;++j)
        a.beam(p[j],p[j+1],.049-j*.005,.046-j*.005,f.steel,lod>1?7:5,true);
}

inline V liftingCrane(Shape& a,Model model,uint32_t seed,Motion m,const Finish& f,int lod){
    const bool tracksOnly=model==CrawlerCrane;
    double z=tracksOnly?1.376:1.556;
    if(tracksOnly){
        tracks(a,2.239,6.711,.916,.568,m.travel,f,lod,8);
        roundBox(a,{-1.513,-2.256,.559},{1.513,2.247,z},.228,f.frame,lod);
        for(double s:{-1.,1.}){
            for(double offset:{-1.,1.}){
                auto p=V{s*2.177,offset*1.905,.711},q=V{s*.944,offset*1.343,1.013};
                arm(a,p,q,.395,.453,.494,f.guard,lod);
            }
            if(lod){
                roundBox(a,{s*1.264-.432,-2.412,1.229},{s*1.264+.432,2.39,1.41},.097,f.steel,lod);
                plate(a,{s*2.29,.0,1.209},{.273,0.,0.},{0,.66,0},tone(f.steel,.758));
            }
        }
    }else{
        // Four-axle all-terrain carrier. The outrigger beams clear both
        // pairs of wheels. The nose carries the lower cab's bumper and steps.
        constexpr double leg=1.031,r=.706;
        roundBox(a,{-.852,-5.192,.581},{.852,5.366,1.294},.101,f.frame,lod);
        roundBox(a,{-1.247,-5.185,1.423},{1.247,5.341,z},.128,f.guard,lod);
        for(double y:{-3.946,-2.247,.713,2.397}){
            axle(a,y,leg,r,.434,m,f,lod,m.steering*(y<0?-.51:.71),2);
            for(double s:{-1.,1.})
                wheelGuard(a,{s*leg,y,r},r,.453,s,f,lod,1.31,1.31);
        }
        for(double y:{-4.987,3.446}){
            roundBox(a,{-1.225,y-.257,.714},{1.225,y+.257,1.317},.089,f.body,lod);
            outriggers(a,1.094,y,1.026,.151,1.881,.394,f,lod,true);
            for(double s:{-1.,1.}){
                V p{s*2.966,y,1.026};
                a.beam(p-vertical*.408,p+vertical*.398,.216,.221,f.body,lod?9:6,true);
                a.beam(p+vertical*.335,p+vertical*.421,.228,.234,f.frame,lod?9:6,true);
                if(lod){
                    V strip=V{s*.028,0,.128};
                    for(int j=0;j<5;j++){
                        V q{s*(1.383+.304*j),y+.158,.97};
                        plate(a,q,{.071,0,0},strip,j%2?f.stripe:Colour{157,78,58});
                    }
                }
            }
        }
        roundBox(a,{-1.237,-1.454,.598},{1.237,-.151,1.477},.119,f.body,lod);
        roundBox(a,{-1.179,3.673,.603},{1.18,5.558,1.345},.086,f.body,lod);
        cabin(a,{{-1.226,3.565,1.135},{1.226,5.603,2.836},.389,false,Broad},f,m,lod,seed+817u);
        roundBox(a,{-1.242,5.311,.484},{1.242,5.656,.846},.083,f.guard,lod);
        grille(a,{0.,5.564,1.027},1.423,.404,f,lod);
        if(lod)for(double s:{-1.,1.}){
            V c{s*.941,5.662,.68};
            lamps(a,c,{1,0,0},vertical,{0,1,0},.364,.193,lod);
            lamps(a,{s*.874,-5.253,1.102},{1,0,0},vertical,{0,-1,0},.329,.166,lod,true);
            serviceLadder(a,{s*1.217,4.258,.07},{s*1.173,4.258,1.192},{0,.207,0},3,f,lod);
            louvers(a,{s*1.249,-.794,1.072},{0,1,0},vertical,{s,0,0},f,lod==2?7:3,.851,.497);
        }
    }
    a.beam({0.,-.91,z-.125},{0.,-.91,z+.249},1.238,1.187,f.frame,lod>1?18:10,true);
    const double yaw=keypose(m.phase,{-.58,-.55,-.35,.04,.53,.61,.28,-.23});
    Shape top=at(a,{0,-.91,z+.09},yaw);
    double half=tracksOnly?1.704:1.299;
    roundBox(top,{-half,-2.89,-.024},{half,1.889,.501},.158,f.body,lod);
    powerDeck(top,tracksOnly?1.224:.938,-2.496,-.307,.433,tracksOnly?1.63:1.23,seed,f,lod);
    cabin(top,{{-half-.069,.093,.394},{-.253,2.039,2.091},.147,false,Digging},f,m,lod,seed);
    // Layered cast ballast, a rear winch and a clear space for the lift rams.
    int weights=tracksOnly?5:3;
    for(int i=0;i<weights;i++){
        double h=.247+i*.328,wide=(tracksOnly?1.786:1.263)-.039*i;
        roundBox(top,{-wide,-3.402+.038*i,h},{wide,-2.416,h+.307},.051,tone(f.guard,.83+.07*i),lod);
    }
    if(lod)for(double s:{-1.,1.}){
        rails(top,{s*(half-.07),-2.375,.486},{s*(half-.07),.079,.486},.877,f.stripe,lod);
        if(lod==2){
            V q{s*.827,-3.411,.394};
            for(int j=-2;j<=2;++j)plate(top,q+V{.084*j,0,0},{.039,0,0},
                                        {s*.045,0,.129},j%2?f.stripe:Colour{159,68,49});
        }
    }
    const double rise=keypose(m.phase,{.93,.99,1.015,1.12,1.16,1.08,1.015,.94});
    const double extension=keypose(m.phase,{.21,.26,.50,.81,1.,.93,.64,.35});
    const V root{.37,.93,1.23},axis{0.,std::cos(rise),std::sin(rise)},
            deckTilt{0,-axis.z,axis.y};
    const V tip=root+axis*(tracksOnly?15.03:7.92+extension*6.42);
    // A common heel pin in two fixed cheeks. The pendant terminates at
    // the sheave, and stays taut over the full luffing motion.
    for(double s:{-1.,1.}){
        V offset{s*.491,0.,0.};
        arm(top,{.37+offset.x,.636,.39},root+offset,.156,.107,.456,f.body,lod);
    }
    pin(top,root,.18,1.221,f,lod);
    if(tracksOnly){
        truss(top,root,tip,.51,.514,f,lod);
        V aFrame{.37,-1.624,3.551};
        V winch{.37,-2.068,1.71};
        pin(top,aFrame,.133,1.069,f,lod);
        pin(top,winch,.281,1.172,f,lod);
        for(double s:{-1.,1.}){
            V p=aFrame+V{s*.48,0,0};
            arm(top,{.37+s*.811,-2.543,.827},p,.121,.084,.118,f.body,lod);
            arm(top,{.37+s*.551,-.196,.812},p,.089,.082,.099,f.guard,lod);
            top.beam(p,tip+V{s*.297,0,0},.037,.034,f.frame,lod?5:4);
        }
        top.beam(winch,aFrame,.04,.04,f.soot,5);
        top.beam(aFrame,tip,.027,.027,f.soot,5);
    }else{
        Shape boom=at(top,root,0.,rise);
        const double step=((tip-root).length()-6.86)/3.;
        for(int i=0;i<4;++i){
            double x=.44-i*.073,h=.426-i*.071,y=i*step;
            auto paint=i==0?f.body:tone(f.frame,.88+.083*i);
            roundBox(boom,{-x,y,-h},{x,y+6.86,h},.096,paint,lod);
            if(lod&&i<3)roundBox(boom,{-x-.029,y+6.591,-h-.024},{x+.029,y+6.86,h+.024},.06,f.guard,lod);
            if(lod&&i==0)for(double s:{-1.,1.}){
                plate(boom,{s*(x+.01),3.72,.079},{0,1.986,0},vertical*.043,f.stripe);
                plate(boom,{s*(x+.01),3.72,-.044},{0,1.986,0},vertical*.035,f.guard);
            }
        }
        const V shoulder=root+axis*3.991-deckTilt*.39;
        cylinder(top,{.367,1.656,.428},shoulder,.198,f,lod);
        pin(top,shoulder,.163,1.0,f,lod);
        pin(top,{.364,-.572,1.279},.285,.714,f,lod);
        top.beam({.364,-.572,1.518},root+deckTilt*.479,.031,.031,f.frame,5);
        top.beam(root+deckTilt*.479,tip+deckTilt*.29,.024,.024,f.frame,5);
    }
    const V sheave=tip+deckTilt*.029;
    pin(top,tip,.293,.766,f,lod);
    craneHook(top,sheave,2.08+keypose(m.phase,{.71,.85,1.,.60,.39,.78,.68,.67})*5.33,.19,
              m.phase*2.*pi,f,lod);
    return top.at(sheave);
}

inline V drill(Shape& a,uint32_t seed,Motion m,const Finish& f,int lod){
    tracks(a,.89,3.80,.52,.367,m.travel,f,lod,6);
    roundBox(a,{-.882,-1.946,.551},{.882,1.756,.938},.11,f.frame,lod);
    roundBox(a,{-1.146,-2.174,.826},{1.141,1.421,1.193},.116,f.body,lod);
    // A perforated dust collector and four reserve rods on the drilling side.
    roundBox(a,{-.881,-2.474,1.079},{.564,-1.805,2.471},.104,f.guard,lod);
    if(lod){
        V rear{-.148,-2.489,1.854};
        louvers(a,rear,{1.,0,0},vertical,{0.,-1,0},f,lod>1?11:5,1.144,.899);
        serviceLadder(a,{-1.24,.647,.211},{-1.081,.647,1.209},{0.,.274,0.},3,f,lod);
        rails(a,{-1.096,-2.06,1.172},{-1.096,-.366,1.172},.763,f.stripe,lod);
        rails(a,{1.096,-2.06,1.172},{1.096,-.258,1.172},.731,f.stripe,lod);
        exhaust(a,{.712,-1.471,1.819},.811,.063,f,lod);
    }
    powerDeck(a,.92,-1.89,-.12,1.086,2.13,seed,f,lod);
    cabin(a,{{-1.019,-.264,1.114},{.126,1.359,2.726},.13,false,Digging},f,m,lod,seed);
    const V root{.61,1.05,1.13},mount{.61,2.09,1.49};
    const double lean=1.49-.077*std::cos(m.phase*pi*2.);
    const V axis{0,std::cos(lean),std::sin(lean)};
    const V guide=mount+axis*5.62,foot=mount-axis*1.31;
    arm(a,root,mount,.229,.251,.213,f.body,lod);
    pin(a,root,.193,.594,f,lod);
    pin(a,mount,.167,.562,f,lod);
    const V bit=foot-axis*.179;
    auto dust=foot+V{0.,.128,.169};
    a.beam(dust-axis*.331,dust,.262,.202,f.rubber,lod?10:5,true);
    a.beam(dust,dust+axis*.231,.202,.109,f.guard,lod?8:5,true);
    V rodPack=mount+V{.452,0,0};
    a.beam(rodPack-axis*.337,rodPack+axis*3.872,.102,.102,f.guard,lod?8:5);
    for(double h:{-.251,2.014,3.611}){
        V q=rodPack+axis*h;
        a.beam(q,q+axis*.104,.213,.213,f.body,lod?9:5,true);
        a.beam(q,q-V{.347,0,0},.044,.044,f.frame,5);
    }
    if(!lod)a.beam(rodPack-axis*.291,rodPack+axis*3.917,.176,.176,f.steel,5);
    else for(int j=0;j<4;j++){
        double phi=pi*j/2.;
        V c=rodPack+V{.136*std::cos(phi),.134*std::sin(phi),0};
        a.beam(c-axis*.284,c+axis*3.944,.052,.052,f.steel,6,true);
    }
    cylinder(a,{.72,.16,.93},mount+axis*.92+V{.086,-.095,.0},.104,f,lod);
    for(double s:{-1.,1.}){
        const V p=foot+V{s*.167,0,0},q=guide+V{s*.167,0,0};
        arm(a,p,q,.071,.057,.071,f.frame,lod);
        if(lod)for(int i=0;i<8;++i){
            const auto x=(q-p)*(double(i)/7.);
            const double sign=(i%2)?1.:-1.;
            a.beam(p+x+V{0,-sign*.04,0},p+x+V{-s*.34,sign*.102,.24},.029,.025,f.guard,5);
        }
    }
    const double slide=keypose(m.phase,{.70,.56,.39,.28,.20,.53,.68,.71});
    Shape carriage=at(a,foot+(guide-foot)*slide,0.,lean-pi*.5);
    pin(a,guide,.109,.472,f,lod);
    roundBox(carriage,{-.269,-.282,-.14},{.269,.114,.372},.075,f.body,lod);
    carriage.beam({0,.045,-.879},{0,.045,.371},.069,.081,f.steel,lod?9:5,true);
    {
        V point=foot+(guide-foot)*slide;
        V feed[]={point+V{.08,-.138,.306},point+V{.109,-.419,.559},
                   guide+V{.109,-.48,.012},guide+V{.119,-.364,.345},
                   guide+V{.119,.0,.342},guide+V{.129,.076,.011}};
        hose(a,feed,.047,f.soot,std::max(1,lod));
        V suction[]={dust+V{.128,0,.018},dust+V{.288,-.073,.371},mount+V{.367,-.33,.309},
                     root+V{.244,-.13,.803},{.789,-.589,2.243},{.538,-2.017,2.363}};
        hose(a,suction,.089,f.frame,std::max(1,lod));
    }
    if(!lod){
        a.beam({.712,-1.471,1.819},{.712,-1.471,2.673},.089,.069,f.soot,4);
        V dx{0.,1.677,0.},p{1.091,-2.06,1.89};
        a.beam(p,p+dx,.029,.029,f.stripe,4);
        a.beam(p,p-vertical*.722,.029,.029,f.stripe,4);
        a.beam(p+dx,p+dx-vertical*.722,.029,.029,f.stripe,4);
    }
    const auto travel=mount+axis*.83;
    a.beam(bit,foot+(guide-foot)*slide,.036,.041,f.steel,lod?8:5,true);
    if(lod){
        const V piping[]={root+V{.24,-.279,.18},mount+V{.26,-.33,.49},travel+V{.26,-.32,.86},
                         foot+(guide-foot)*slide+V{.23,-.141,.27}};
        hose(a,piping,.045,f.soot,lod);
        for(double side:{-1.,1.}){
            const V p{side*.81,-1.54,.991},q{side*1.23,-1.55,.097};
            cylinder(a,p,q,.058,f,lod);
            a.beam(q-vertical*.079,q,.167,.137,f.guard,6,true);
        }
    }
    return a.at(bit);
}

inline void conveyorBelt(Shape& a,V root,V tip,double width,double depth,double pos,uint32_t seed,
                         const Finish& f,int lod,bool rubble){
    const V axis=(tip-root).unit(),up=V{1,0,0}.cross(axis);
    const V x{width*.5,0,0};
    truss(a,root-up*depth*.67,tip-up*depth*.67,width*.46,depth*.64,f,lod,false);
    a.face(root-x,root+x,tip+x,tip-x,tone(f.rubber,1.09),up);
    a.face(root-up*depth-x,root-up*depth+x,tip-up*depth+x,tip-up*depth-x,f.rubber,up*(-1.));
    for(const V p:{root-up*depth*.47,tip-up*depth*.47})
        a.beam(p-x*1.05,p+x*1.05,depth*.495,depth*.495,f.guard,lod?10:7,true);
    if(lod){
        const V v=x*(.85);
        for(int j=0;j<(lod>1?10:6);++j){
            const double f1=double(j)/(lod>1?9.:5.);
            const V o=root+(tip-root)*f1-up*depth*.81;
            a.beam(o-v,o+v,depth*.143,depth*.143,f.steel,6,true);
            if(lod>1){
                const V p=o+up*depth*.915;
                a.face(p-v-axis*.009,p+v-axis*.009,p+v+axis*.009,p-v+axis*.009,f.guard,up);
            }
        }
        if(rubble)for(int j=0;j<(lod>1?23:11);++j){
            const uint32_t key=seed+uint32_t(j)*607u;
            const double u=cycle(pos+.21*unit(key)+j*(.043),1.);
            const auto c=root+(tip-root)*u+x*(unit(key+615u)-.50)+up*.04;
            const double h=(.065+.135*unit(key+661u))*width;
            const auto g=tone(f.dust,.79+.36*unit(key+119u));
            V toe=c-up*.049,nib=toe+up*(.813*h)+axis*(h*.176);
            V l=toe-x*.183,r=toe+x*.182,p=toe-axis*(h*.823),q=toe+axis*(h*.806);
            a.tri(l,p,nib,g,up-x);
            a.tri(p,r,nib,tone(g,.874),up+x);
            a.tri(r,q,nib,tone(g,1.087),up+x);
            a.tri(q,l,nib,tone(g,.91),up-x);
        }
    }
}

inline V radialBelt(Shape& a,uint32_t seed,Motion m,const Finish& f,int lod){
    const double yaw=.24*std::sin(2.*pi*m.phase);
    Shape swing=at(a,{0,-5.04,0.},yaw);
    double incline=.356+.021*std::cos(m.phase*2.*pi);
    V axis{0.,std::cos(incline),std::sin(incline)},up{0.,-axis.z,axis.y};
    V base{0.,0.,1.055},tip=base+axis*13.748;
    roundBox(a,{-1.033,-6.163,.006},{1.028,-4.061,.419},.137,f.frame,lod);
    swing.beam({0,0,.389},{0,0,.854},.586,.527,f.steel,lod?12:7,true);
    conveyorBelt(swing,base,tip,1.068,.424,m.phase*2.,seed,f,lod,m.load>.1);
    // The kingpin remains fixed under the feed end. Swing the complete
    // axle and support frame about it, wheels tangential to the arc.
    V axle{0.,7.532,.489};
    V join=base+axis*7.928-up*.424;
    pin(swing,join,.143,1.273,f,lod);
    pin(swing,axle,.137,2.401,f,lod);
    for(double s:{-1.,1.}){
        V right{s,0.,0.};
        V leg=join+right*.527;
        V post=axle+right*.827;
        V foot=base+right*.336-vertical*.456;
        arm(swing,foot,post,.105,.106,.112,f.guard,lod);
        V elbow=post+V{0.,-.851,.014},top=post+V{0.,.773,.015};
        arm(swing,elbow,top,.088,.095,.149,f.frame,lod);
        arm(swing,top,leg,.089,.088,.091,f.body,lod);
        cylinder(swing,elbow,leg,.105,f,lod);
        V centre=axle+right*1.349;
        Shape wheel=at(swing,centre,.5*pi);
        tyres(wheel,{},.483,.321,yaw*7.532/.483,f,lod,2,-1.);
        auto push=base+axis*3.443-up*.49+right*.463;
        arm(swing,elbow,push,.059,.064,.077,f.frame,lod);
        if(!lod)swing.beam(post,centre,.092,.088,f.guard,4);
        else{
            V half{0.,.315,0.};
            for(double side:{-1.,1.}){
                V end=centre+half*side;
                arm(swing,post+half*side,end,.061,.06,.059,f.guard,lod);
                swing.beam(end,centre,.097,.094,f.steel,5,true);
            }
            V pipe[]={foot+vertical*.115,elbow+vertical*.117,elbow+V{0.,.041,.257},
                       leg+V{0.,-.098,-.129},leg};
            hose(swing,pipe,.026,f.frame,lod);
        }
    }
    for(double s:{-1.,1.}){
        V v{s*.493,0.,0.};
        auto p=base+v+axis*.376+up*.091,q=tip+v-axis*.382+up*.079;
        swing.beam(p,q,.046,.046,f.body,lod?5:4);
        if(lod==2)for(int i=0;i<12;i++){
            V u=p+(q-p)*(i/11.);
            swing.beam(u,u-up*.317,.024,.021,f.guard,4);
        }
    }
    // Open hopper and discharge hood distinguish the feed and the stockpile ends.
    roundBox(swing,{-.94,-.861,.87},{.94,.72,1.18},.092,f.guard,lod,false);
    for(double side:{-1.,1.})
        swing.face({side*.52,-.86,1.13},{side*.52,.64,1.14},{side*.98,.73,1.74},{side*.91,-.92,1.74},
                   f.body,{side,0,0});
    Shape cover=at(swing,tip,0.,incline);
    roundBox(cover,{-.581,-.416,.167},{.581,.234,.257},.079,f.guard,lod,false);
    for(double s:{-1.,1.}){
        auto v=V{s*.535,0.,0.};
        roundBox(cover,v+V{-.054,-.493,-.316},v+V{.054,.201,.241},.062,f.body,lod);
    }
    if(lod){
        V shaft{.537,0.,-.181};
        cover.beam(shaft,shaft+V{.195,0.,0.},.129,.113,f.frame,8,true);
        cover.beam(shaft+V{.144,0,0},shaft+V{.144,-.462,0},.102,.102,f.guard,7,true);
    }
    return swing.at(tip);
}

inline V mobileCrusher(Shape& a,uint32_t seed,Motion m,const Finish& f,int lod){
    tracks(a,1.11,5.84,.62,.381,m.travel,f,lod,7);
    roundBox(a,{-1.31,-3.77,.53},{1.31,2.57,1.21},.15,f.frame,lod);
    powerDeck(a,1.35,-1.58,.99,1.12,2.34,seed,f,lod);
    roundBox(a,{-.83,-3.45,1.36},{.83,-1.52,1.89},.10,f.guard,lod,false);
    const double offset=.063*std::sin(m.phase*2.*pi*11.);
    Shape hopper=at(a,{0,offset,0});
    const V A{-.77,-3.43,1.64},B{.77,-3.43,1.64},C{.77,-1.71,1.83},D{-.77,-1.71,1.83},
            P{-1.44,-3.86,2.98},Q{1.44,-3.86,2.98},R{1.37,-1.39,3.18},S{-1.37,-1.39,3.18};
    hopper.face(A,B,Q,P,f.body,{0,-1,0});
    hopper.face(B,C,R,Q,f.body,{1,0,0});
    hopper.face(C,D,S,R,f.guard,{0,1,0});
    hopper.face(D,A,P,S,f.body,{-1,0,0});
    // Separate the inside from the outside of the hopper by the thickness
    // of its wear plate. Coplanar panels would sparkle in an aerial pass.
    V centre{0.,-2.565,2.313};
    auto liner=[&](V a,V b,V c,V d){
        V v=centre-(a+b+c+d)*.25;
        V t=v.unit()*.035;
        hopper.face(a+t,b+t,c+t,d+t,tone(f.steel,.867),v);
    };
    liner(D,C,R,S);liner(A,D,S,P);liner(B,C,R,Q);liner(B,A,P,Q);
    for(double s:{-1.,1.}){
        auto p=V{s*1.091,.507,1.744},q=V{s*1.18,1.522,1.767};
        roundBox(a,{p.x-.198,.451,.83},{q.x+.241,1.794,2.322},.117,f.body,lod);
        V side{s,0.,0.};
        a.beam(q-side*.244,q+side*.347,.482,.491,f.guard,lod?11:6,true);
        if(lod){
            V hub=q+side*.357;
            a.beam(hub,hub+side*.13,.226,.224,f.steel,lod==2?12:6,true);
            a.beam(hub+side*.123,hub+side*.199,.118,.114,f.frame,6,true);
            V post{s*.703,1.747,.831};
            arm(a,post,{post.x,3.998,2.271},.087,.091,.101,f.guard,lod);
        }
    }
    roundBox(a,{-.837,.727,1.568},{.837,1.621,2.337},.097,f.guard,lod);
    if(lod){
        for(const auto ends:{std::pair<V,V>{P,Q},{Q,R},{R,S},{S,P}})
            hopper.beam(ends.first,ends.second,.049,.049,f.steel,lod>1?7:5,true);
        for(int i=0;i<8;++i){
            const double x=(i+.5)/8.*1.67-.845;
            hopper.beam({x,-3.4,1.86},{x,-1.77,1.98},.033,.035,f.guard,6);
        }
        const double deck=1.45;
        rails(a,{-1.59,-1.69,deck},{-1.59,2.08,deck},.65,f.stripe,lod);
        rails(a,{-1.59,2.08,deck},{-.92,2.28,deck},.65,f.stripe,lod);
        a.box({-1.57,-1.77,deck-.127},{-.94,2.24,deck},f.steel,false);
    }
    const V b{0,.73,1.11},end{0.,6.17,3.74};
    conveyorBelt(a,b,end,1.45,.38,m.phase*3.,seed,f,lod,m.load>.1);
    Shape side=at(a,{.91,.17,1.19},pi*.5);
    conveyorBelt(side,{},{0,2.33,1.80},.81,.25,m.phase,seed+580u,f,lod,m.load>.5);
    if(lod){
        serviceLadder(a,{-1.737,-1.066,.142},{-1.51,-1.066,1.465},{0.,.237,0.},4,f,lod);
        for(double sign:{-1.,1.}){
            V offset{sign*.749,0.,0.};
            a.beam(b+offset+vertical*.111,end+offset+vertical*.077,.064,.063,f.body,6,true);
            a.beam(end+offset,end+offset+vertical*.144,.062,.062,f.body,6,true);
        }
        auto mount=V{1.016,.704,.969};
        arm(a,mount,{2.208,.453,2.019},.082,.086,.069,f.frame,lod);
    }
    if(m.load>.2)loadRubble(hopper,{0.,-2.614,1.822},.764,.729,.811*m.load,f,seed,lod);
    return a.at(end);
}
} // namespace activity::places::equipment
