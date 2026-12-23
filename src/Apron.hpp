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
    void parked(double x,double y,double h,int variant,bool tug=false,bool rest=true,bool trainer=false){
        auto p=s.world.size();
        auto t=stand(x,y,h,tug?towHeight:.608,tug?1.:2.1,tug?dr400::track*.5:8.3);
        auto accent=fleet[variant%6];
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
                    auto tip=trainer?t.at(side*8.397,.005,.164):t.at(side*8.93,-.185,.444);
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
            sailplane({s.world,t},1,trainer?red:accent,true,trainer||variant%4==0,trainer);
            // Fuselage, tail and both halves of the resting wing. Avoid
            // making the whole 18 x 7 m footprint an imaginary wall.
            w.o=t.at(0,-1.,0.);solid(w,.7,trainer?8.8:7.2,-.43,.43);
            w.o=t.at(0,-4.27,.78);solid(w,2.88,.8,.04,.41);
            for(double j:{-1.,1.}){
                w.o=t.at(j*(trainer?4.25:4.5),-.09,.21);
                solid(w,trainer?8.49:8.95,trainer?1.02:.76,-.43,.6);
            }
            record.gliders++;
        }
        finish(p,3320.f);
    }
    void car(double x,double y,double h,int id){
        size_t m=s.world.size();
        auto b=stand(x,y,h,0,1.66,.797);
        roadVehicle(s.world,b.o,heading(h),id%6==1?2:id%2,id%8,340.,1.,
            [&](double x,double y){return ground(x,y);});
        if(club(x,y)==1){
            auto paint=wear::Finish::parked(wear::Pickup,b.o);
            for(size_t j=m;j<s.world.size();++j){
                auto& v=s.world[j];
                auto offset=xyz(v.p)-b.o;
                paint.apply(v,{offset.dot(b.r),offset.dot(b.f),offset.dot(b.u)});
            }
        }
        solid(b,1.83,4.5,.01,id%6==1?2.13:1.44);finish(m,2420);
    }
    void clubMember(double x,double y,double h,int id){
        // Keep far figures cheap, but allow the same observer to move
        // right up to a member on a remote airfield or on the home apron.
        constexpr int styles[]={4,13,8,9,15,7,5,16,10,12,2};
        auto& person=record.apronCrew.emplace_back();
        person.id=styles[id%11];
        auto kit=launchview::clubKit(person.id);
        double size=(kit.fitted()?.946:.997)+.046*std::cos(1.488*id);
        Frame frame{groundAt(x,y),h,0.,0.,size};
        auto pose=launchview::waiting(person.id);
        double feet[2];
        for(int j=0;j<2;j++){
            auto at=frame.at(pose.leg[j].end);
            feet[j]=(ground(at.x,at.y)-frame.o.z)/size;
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
    // Twin underwing turbofans at the south maintenance apron. Individual
    // nacelle rings, articulated legs, swept winglets and a line of cabin
    // windows make the scale legible from low overhead.
    void transport(double x,double y,double h,int id){
        size_t m=s.world.size();Frame b=stand(x,y,h,3.23,6.3,3.85);
        Shape a{s.world,b};
        using Section=Shape::Section;
        auto accent=fleet[id%6];
        Section body[]={{-18.7,1.3,0,0},{-17.3,1.14,.55,.61},{-14.7,.48,1.41,1.22},
            {-11.7,0.,1.88,1.92},{12.28,0.,1.88,1.92},{14.61,0.,1.66,1.81},
            {16.48,-.17,1.27,1.09},{17.43,-.44,.84,.57},{18.11,-.46,0.,0.}};
        for(int i=0;i<8;i++)a.loft(body[i],body[i+1],12,[&](double r,double){
            if(i==5&&r>.18&&r<.91)return ink;
            return r<-.53?light:cream;
        });
        for(double k:{-1.,1.}){
            a.face({k*1.37,3.78,-1.04},{k*16.97,-3.74,.21},{k*16.97,-5.28,.23},{k*1.37,-4.86,-1.04},light,{0,0,1});
            a.face({k*16.97,-3.74,.21},{k*17.55,-4.81,2.23},{k*17.55,-5.49,2.18},{k*16.97,-5.28,.23},accent,{k,0,0});
            a.face({k*.65,-12.8,.91},{k*6.76,-16.1,1.42},{k*6.65,-17.91,1.37},{k*.49,-16.8,.9},cream,{0,0,1});
            a.face({k*.17,-9.82,1.34},{k*.059,-15.22,8.83},{k*.052,-17.72,8.77},{k*.12,-17.46,1.42},accent,{k,0,0});
            a.face({k*.174,-12.12,4.27},{k*.12,-13.79,6.68},{k*.115,-17.78,5.48},{k*.146,-17.73,4.34},light,{k,0,0});
            a.beam({k*4.15,2.,-1.99},{k*4.15,5.15,-1.99},.81,1.05,id%2?cream:accent,10,true);
            a.beam({k*4.15,5.16,-1.99},{k*4.15,5.21,-1.99},.89,.89,ink,10,true);
            a.beam({k*4.15,2.,-1.99},{k*4.15,1.36,-1.99},.64,.44,steel,8,true);
            a.beam({k*3.35,-1.72,-.7},{k*3.35,-1.72,-2.78},.153,.13,steel);
            a.wheel({k*3.35,-1.72,-2.78},.45,.43);
        }
        a.beam({0.,12.88,-1.58},{0.,12.88,-2.84},.13,.126,steel);
        a.wheel({0.,12.88,-2.84},.39,.23);
        solid(b,3.81,35.81,-1.9,2.08);
        Frame wing=b;wing.o=b.at(0,-1.3,-.7);solid(wing,34.1,4.2,-.5,.6);
        finish(m,5980.f);m=s.world.size();
        for(double k:{-1.,1.}){
            for(int i=0;i<31;i++){
                double z=.28,u=-11.18+.74*i;
                if(i==3||i==18)continue;
                a.face({k*1.882,u,z},{k*1.882,u+.316,z},{k*1.822,u+.31,z+.37},{k*1.822,u,z+.37},trim,{k,0,0});
            }
        }
        finish(m,935.f,false);record.liners++;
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
        const double east=lasham.heading();
        // These line-ups stay off the centre strip and its mowing lanes.
        // The active station and wing runner are positioned at launch time.
        windsock(-34906,35408);windsock(-33548,35745);windsock(-34304,35733,5.5);
        rack(-34010,35837,.086,42,3.51,737,.87);
        rack(-33995,35814,.085,40,3.59,11,.84);
        rack(-33866,35202,.56,49,3.84,916,.87);
        rack(-33852,35189,.56,47,3.83,462,.73);
        rack(-34789,35697,.317,25,3.43,65,.65);
        for(int j=0;j<4;j++)parked(-34617+j*12.7,35746+j*1.2,east+.12,1+j,true);
        for(int j=0;j<5;j++)parked(-34383.4+j*23.3,35729+j*1.82,pi-.21+.073*j,1+j,false,true,j==0||j==2||j==3);
        for(int j=0;j<3;j++)parked(-33953.+j*25.,35764.+j*2.,pi-.33+.18*j,9+j,false,true,j==0);
        parked(-34452,35799,pi-.16,2,false,false,true);
        parked(-34419,35799,pi+.12,5,false,false);
        parked(-34437,35748,pi+.02,5);
        parked(-33649,35309,5.74,1);
        for(int i=0;i<6;i++)car(-34241+i*7.3,35770.+1.29*i,pi+.09*std::sin(i*2.),i);
        for(int j=0;j<4;j++)clubMember(-34233+3.1*j,35782+sin(j)*1.2,2.99+.9*j,4+j);
        car(-34117,35717,east,13);
        // Observed apron parking pattern, with clearance for each swept wing.
        for(auto& a:apron)transport(a.x,a.y,a.h,a.colour);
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
