// Included within airdrome::Build.
// Tilt rigid equipment to match its own wheelbase. Keep a slight nose-up
// attitude on parked gliders, with one wing lowered or on a small dolly.
    Frame stand(double x,double y,double bearing,double z,double ahead,double half){
        auto f=heading(bearing),r=heading(bearing+pi*.5);
        auto h=[&](V u,double d){return ground(x+d*u.x,y+d*u.y);};
        double pitch=std::atan2(h(f,ahead)-h(f,-ahead),2*ahead);
        double bank=std::atan2(h(r,-half)-h(r,half),2*half);
        return Frame(groundAt(x,y,z),bearing,pitch,bank);
    }
    void trailer(double x,double y,double h,int n){
        auto t=stand(x,y,h,0.,3.2,.84);
        auto p=s.world.size();Shape a{s.world,t};
        if(club(x,y)==1)a.finish=wear::Finish::parked(wear::Office,t.o);
        double w=.79+.115*ridge::grain(n+87),r=4.18+.85*ridge::grain(n+8);
        double height=1.15+.21*ridge::grain(n+107);
        auto c=tone(n%8==0?light:n%13==0?Paint{202,199,161}:cream,.865+.164*ridge::grain(891+n));
        // Split-shell section, taper towards the drawbar, dark belly and
        // a raised roof. No registration or identifying details.
        using M=Shape::Section;
        M parts[]={{-r-.07,height-.42,.003,.06},{-r,height-.42,w,.485},{r*.54,height-.45,.92*w,.418},
                  {r-.07,height-.53,.51*w,.342},{r+.41,height-.55,0.,0.}};
        for(int j=0;j<4;j++)a.loft(parts[j],parts[j+1],6,[&](double top,double){return top<-.28?tone(c,.73):c;});
        solid(t,w*2,r*2,.063,height);
        record.trailers++;finish(p,2420);
        p=s.world.size();
        for(double u:{-1.,1.}){
            a.beam({u*w,-r,height-.43},{u*w*.92,r*.54,height-.45},.021,.026,trim,3);
            a.beam({u*.68,r-1.,.412},{0.,r+1.14,.41},.038,.037,steel,4);
            a.wheel({u*w,-.62,.24},.235,.081,6);
            a.box({u*.58-.073,-r-.062,.51},{u*.58+.073,-r-.013,.622},red,false);
        }
        a.beam({0,r+.51,.03},{0,r+.51,.61},.027,.029,steel,4);
        finish(p,470,false);
    }
    void rack(double x,double y,double axis,int count,double space,int seed,double fill=.8){
        for(int j=0;j<count;j++){
            int k=seed+391*j;
            if(ridge::grain(k)>=fill)continue;
            double a=j*space,b=.94*(ridge::grain(k+2)-.5);
            trailer(x+cos(axis)*a-sin(axis)*b,y+sin(axis)*a+cos(axis)*b,-axis+.08*(ridge::grain(k+3)-.5)+(j%11?0.:pi),k);
        }
    }
    void parked(double x,double y,double h,int variant,bool tug=false,bool rest=true,bool trainer=false,int clubType=0){
        auto p=s.world.size();
        auto t=stand(x,y,h,tug?towHeight:.608,tug?1.:2.1,tug?dr400::track*.5:8.3);
        auto accent=fleet[variant%6];
        bool vintage=clubType==2;
        Frame w=t;
        if(tug){
            Shape a{s.world,t};
            if(club(x,y)==1)a.finish=wear::Finish::parked(wear::Tug,t.o);
            robin(a,1,accent,variant*.441,0.);
            solid(t,1.07,6.61,-.65,1.);
            solid(t,8.72,1.72,-.51,.12);
            record.tugs++;
        }else{
            t.f=(t.f+t.u*.086).unit();
            t.u=t.r.cross(t.f).unit();
            if(rest){
                // Set the wingtip or its wheel right on the local ground.
                // Stops a bank angle common to every slope leaving gaps.
                double side=variant%2?1.:-1.,a=0.,b=.225;
                Frame base=t;
                for(int j=0;j<10;++j){
                    double bank=.5*(a+b);
                    t.r=(base.r-base.u*(bank*side)).unit();t.u=t.r.cross(t.f).unit();
                    auto tip=vintage?t.at(side*7.99,.96,.39):
                             trainer?t.at(side*8.397,.005,.164):t.at(side*8.93,-.185,.444);
                    if(tip.z>ground(tip.x,tip.y)+.006)a=bank;else b=bank;
                }
            }else{
                Shape wheel{s.world,t};
                for(double sign:{1.,-1.}){
                    V tip{sign*7.58,-.07,.35};
                    auto pt=t.at(tip);
                    double h=pt.z-ground(pt.x,pt.y);
                    wheel.beam(tip,tip-V{0,0,h-.087},.031,.017,trim,6,true);
                    wheel.wheel(tip-V{0,0,h-.081},.081,.033);
                }
            }
            Shape a{s.world,t};
            if(vintage)lashamWoodTrainer(a,tone(accent,.87));
            else sailplane(a,1,trainer&&club(x,y)!=1?red:accent,true,trainer||(!clubType&&variant%4==0),
                           trainer,trainer&&club(x,y)==1);
            // Fuselage, tail and both halves of the resting wing. Avoid
            // making the whole 18 x 7 m footprint an imaginary wall.
            w.o=t.at(0,-1.,0.);solid(w,.7,trainer?8.8:vintage?7.4:7.2,-.43,.43);
            w.o=t.at(0,-4.27,.78);solid(w,2.88,.8,.04,.41);
            for(double j:{-1.,1.}){
                w.o=t.at(j*(trainer?4.25:vintage?4.:4.5),vintage?.57:-.09,.21);
                solid(w,trainer?8.49:vintage?8.:8.95,trainer?1.02:vintage?1.32:.76,-.43,.6);
            }
            record.gliders++;
        }
        finish(p,3320.f);
    }
    void car(double x,double y,double h,int id,int detail=3,double surface=0.){
        size_t m=s.world.size();
        auto b=stand(x,y,h,surface,1.66,.797);
        auto vehicle=coachwork::choose(b.o,id%6==1?2:id%2,id%8);
        coachwork::park(s.world,b.o,heading(h),vehicle,1.,
            [&](double x,double y){return ground(x,y)+surface;},detail);
        if(club(x,y)==1){
            auto paint=wear::Finish::parked(wear::Pickup,b.o);
            for(size_t j=m;j<s.world.size();++j){
                auto& v=s.world[j];
                auto offset=xyz(v.p)-b.o;
                paint.apply(v,{offset.dot(b.r),offset.dot(b.f),offset.dot(b.u)});
            }
        }
        auto& shape=vehicle.profile();
        solid(b,shape.width,shape.length,.01,shape.height);finish(m,2420);
    }
    void clubMember(double x,double y,double h,int id,double deck=-1.){
        // Keep far figures cheap, but allow the same observer to move
        // right up to a member on a remote airfield or on the home apron.
        constexpr int styles[]={4,13,8,9,15,7,5,16,10,12,2};
        auto& person=record.apronCrew.emplace_back();
        person.id=styles[id%11];
        auto kit=launchview::clubKit(person.id);
        double size=(kit.fitted()?.946:.997)+.046*std::cos(1.488*id);
        Frame frame{deck>=0.?V{x,y,deck}:groundAt(x,y),h,0.,0.,size};
        auto pose=launchview::waiting(person.id);
        double feet[2];
        for(int j=0;j<2;j++){
            auto at=frame.at(pose.leg[j].end);
            feet[j]=deck>=0.?0.:(ground(at.x,at.y)-frame.o.z)/size;
        }
        person.frame=frame;
        person.pose=launchview::waiting(person.id,feet[0],feet[1]);
        Shape a{person.distant,frame};a.enamel=true;
        launchview::distant({a,kit.style,false},person.pose,kit);
        person.distant.shrink_to_fit();
    }
    void station(double x,double y,double h,int id){
        size_t m=s.world.size();
        auto b=stand(x,y,h,0,1.96,1.01);
        Shape a{s.world,b};
        // Glazed controller's caravan, striped end panels, battery box,
        // aerial, wheels and a low flight-line bench.
        a.box({-1.18,-2.61,.42},{1.18,2.61,1.45},cream);
        a.box({-1.116,-2.56,1.45},{1.116,2.56,2.26},glass);
        a.box({-1.22,-2.66,2.24},{1.22,2.66,2.41},cream);
        for(double k:{-1.,1.}){
            a.wheel({1.09*k,-.17,.312},.312,.125,8);
            for(int j=0;j<5;j++){
                double v=-2.52+j*1.26;
                a.beam({1.135*k,v,1.38},{1.135*k,v,2.265},.056,.044,cream,4);
            }
            for(int j=0;j<6;j++){
                double v=-2.6+j*.87;
                a.face({1.186*k,v,.58},{1.186*k,v+.73,.58},{1.186*k,v+1.,1.25},{1.186*k,v+.26,1.25},red,{k,0,0});
            }
            a.beam({.7*k,2.42,.48},{0,4.14,.412},.072,.062,steel);
            a.beam({0,3.66,.07},{0,3.66,.54},.04,.035,steel);
        }
        a.beam({.61,-1.62,2.39},{.61,-1.62,4.33},.014,.007,ink);
        a.box({-2.6,-1.7,.37},{-2.08,.61,.48},steel);
        for(double q:{-1.38,.33})a.box({-2.45,q-.12,-.03},{-2.18,q+.12,.37},trim);
        solid(b,2.41,5.38,0.,2.4);finish(m,2420);
        for(int i=0;i<4;i++){
            auto loc=b.at(-3.82+.43*std::cos(i),-1.82+1.28*i,0.);
            clubMember(loc.x,loc.y,h-1.6+.42*sin(id+i),id+i);
        }
    }
    // A maintenance stand uses the same airframe and undercarriage as the
    // passing traffic. Fit the three wheel stations to each local gradient.
    void transport(double x,double y,double h,int id,commercial::Family type,bool trijet=false){
        auto d=commercial::plans[type];
        double half=d.track*.5,main=d.length*.5-d.main,nose=d.length*.5-d.noseLeg;
        double pitch=0,bank=0,z=ground(x,y)+d.datum;
        Frame b=stand(x,y,h,d.datum,6.3,half);
        for(int j=0;j<5;++j){
            auto gap=[&](double u,double v){auto p=b.at(u,v,-d.datum);return p.z-ground(p.x,p.y);};
            double l=gap(-half,main),r=gap(half,main),n=gap(0,nose);
            double offset=(r+l)*.5,drift=(n-offset)/(nose-main);
            z=b.o.z-offset+main*drift;
            pitch=std::asin(b.f.z)-drift;
            bank=std::atan2(-b.r.z,b.u.z)+(r-l)/d.track;
            b=Frame({x,y,z},h,pitch,bank);
        }
        size_t m=s.world.size();
        Shape a{s.world,b};
        commercial::Setting cfg{type,1.,0.,0.,uint32_t(id)*0x9e3779b9u};
        commercial::Geometry hull(a,cfg,1,fleet[id%6]);
        if(trijet)lashamTrijet(a,hull,fleet[id%6]);else hull.draw();
        if(!trijet&&id==5){
            // Stored aircraft often have the cabin capped and several
            // windows masked before a paint or cabin job.
            for(double side:{-1.,1.}){
                for(int j=0;j<9;++j)
                    hull.panel(side,6.48-j*.789,.193,.148,.204,.107,.034,Paint{209,211,202});
            }
        }
        solid(b,d.width,d.length-.71,-2.02,2.08);
        Frame wing=b;wing.o=b.at(0,-1.6,-.65);solid(wing,d.span-1.4,4.2,-.63,.76);
        if(!trijet&&(id==2||id==4||id==7||id==11)){
            // Soft covers across the fan inlets on the stored airframes.
            for(double side:{-1.,1.}){
                V c{side*d.engine,d.intake,d.engineZ};
                Paint cloth=id==7?Paint{45,74,122}:Paint{161,48,33};
                a.beam(c-V{0.,.073,0.},c+V{0.,.019,0.},1.17,1.12,cloth,14);
                a.beam(c+V{0.,.019,0.},c+V{0.,.11,0.},1.12,.136,tone(cloth,.94),14,true);
                V tab=c+V{0.,.115,-.075};
                a.beam(tab,tab+V{.026,.061,-.624},.041,.035,{234,146,61},4);
            }
        }
        finish(m,5980.f);
        m=s.world.size();
        auto pad=[&](double u,double v){
            V q=b.at(u,v,-d.datum);
            return groundAt(q.x,q.y)-b.o;
        };
        auto z0=[&](double u,double v){return pad(u,v).dot(b.u);};
        Paint amber{229,165,55};
        for(double side:{-1.,1.}){
            double v=nose+side*.37,z=z0(0.,v);
            a.beam({-.471,v,z+.064},{.471,v,z+.064},.101,.101,amber,4,true);
            for(double u:{-half,half}){
                v=main+side*.457;z=z0(u,v);
                a.beam({u-.594,v,z+.084},{u+.594,v,z+.084},.124,.124,id%2?amber:ink,4,true);
            }
            if(id%3!=2){
                double x=side*(d.engine+.853),y=d.intake+1.59+.107*(id%5);
                V p{x,y,z0(x,y)};
                a.box(p-V{.183,.183,.008},p+V{.183,.183,.036},rubber,false);
                a.beam(p,p+V{0,0,.253},.16,.086,{207,84,37});
                a.beam(p+V{0,0,.253},p+V{0,0,.38},.086,.05,snow);
                a.beam(p+V{0,0,.38},p+V{0,0,.459},.05,.026,red,6,true);
            }
        }
        if(id==1||id==3||id==5||id==10){
            // Wheeled steps on the port side of the forward passenger door.
            const double door=d.length*.5-d.nose+.524,top=-.971;
            double base=z0(-5.8,door);
            auto point=[&](int n,double side=0.){
                return V{-6.87+n*.282,door+side*.572,base+(top-base)*(n+1)/14.};
            };
            for(int j=0;j<13;++j){
                auto c=point(j);
                a.box(c-V{.143,.584,.059},c+V{.143,.584,0.},light,false);
            }
            a.box({-3.39,door-.62,top-.109},{-2.087,door+.62,top},cream);
            for(double side:{-1.,1.}){
                V up{0,0,.921};
                V bottom=point(0,side),end=point(13,side),rail{-2.147,end.y,top};
                for(int j:{0,4,8,13})a.beam(point(j,side),point(j,side)+up,.023,.023,steel,5);
                a.beam(rail,rail+up,.021,.021,steel,5);
                a.beam(bottom-V{0,0,.08},end-V{0,0,.08},.092,.092,cream,4);
                for(double k:{.52,1.}){
                    a.beam(bottom+up*k,end+up*k,.029,.029,steel,5);
                    a.beam(end+up*k,rail+up*k,.029,.029,steel,5);
                }
                V axle{-2.856,end.y,z0(-2.856,end.y)+.177};
                V foot{-6.124,end.y,z0(-6.124,end.y)+.177};
                for(V q:{axle,foot})a.beam(q-V{0,.077,0},q+V{0,.077,0},.177,.177,rubber,8,true);
                a.beam(axle,rail,.057,.057,light,5);
                a.beam(axle,foot,.066,.066,steel,5);
                a.beam(axle,point(8,side),.063,.063,light,5);
                a.beam(foot,point(4,side),.05,.05,light,5);
                a.beam(foot,end,.037,.037,steel,5);
            }
            Frame step=b;step.o=b.at(-4.56,door,base);
            solid(step,4.89,1.32,0.,top-base+.4);
        }
        finish(m,860.f);
        record.liners++;
    }
    void windsock(double x,double y,double h=6.4){
        auto p=groundAt(x,y),q=p+V{0,0,h};
        record.socks.push_back({q,h});
        auto m=s.world.size();Frame b{p};Shape a{s.world,b};
        a.beam({0,0,-.16},{0,0,h+.08},.071,.03,light);
        for(int j=0;j<5;j++)a.beam({0,0,h*j*.2},{0,0,h*(j+1)*.2},.08,.065,j%2?cream:red,6);
        solid(b,.22,.22,-.14,h);finish(m,2420.);
    }
    void fit(){
        // These line-ups stay off the centre strip and its mowing lanes.
        // The active station and wing runner are positioned at launch time.
        lashamGround();
        windsock(-34906,35408);windsock(-33548,35745);windsock(-34304,35733,5.5);
        lashamFleet();
        // Southdown Gliding Club, Parham.
        windsock(5413,6819,6.);
        rack(5414,6769,1.11,27,3.67,65,.81);
        rack(5025,6802,-.665,20,3.85,571,.77);
        for(int j=0;j<4;j++)parked(5082.+j*14.,6838.-j*17.65,parham.heading()+.02*j,12+j);
        parked(5341.,6728.,.265,2,true);
        car(5374,6729.,.26,3);car(5367,6730.,.18,2);
        station(5402.,6839.,.51,22);
        // East Sussex Gliding Club, Ringmer.
        windsock(46378,6339,5.8);
        rack(46319.,6375.,.493,13,3.57,417,.85);
        rack(46553,6192,-1.199,20,3.61,145,.68);
        for(int j=0;j<4;j++)parked(46168.+j*21.4,6281.+j*11.34,3.37-.09*j,11+j);
        parked(46263.,6331.,3.16,1,true);
        car(46226,6325,2.6,2);car(46231,6328,2.6,3);
        station(45905.,6057.,ringmer.heading(),76);
        outstations();
    }
