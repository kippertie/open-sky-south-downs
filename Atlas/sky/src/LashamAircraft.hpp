// Included within airdrome::Build. Model the aircraft normally encountered
// on the two sides of the field. Paint schemes and markings are illustrative.
    void lashamTrijet(Shape a,commercial::Geometry& hull,Paint accent){
        hull.prepare();
        hull.fuselage();
        hull.chassis();
        for(double side:{-1.,1.}){
            hull.wing(side);
            // Two nacelles mounted against the afterbody and a centre
            // inlet above the cabin, with the third exit in the tail cone.
            double x=side*2.43;
            V inlet{x,-11.72,1.33},rear{x,-16.1,1.41};
            a.beam(rear,rear+V{0,1.07,-.03},.508,.708,commercial::chrome,12);
            a.beam(rear+V{0,1.07,-.03},inlet-V{0,.23,0},.708,.762,commercial::pearl,12);
            a.beam(inlet-V{0,.23,0},inlet,.762,.732,commercial::chrome,12);
            a.beam(inlet-V{0,.25,0},inlet,.636,.643,commercial::inlet,12,true);
            a.beam(rear-V{0,.026,0},rear+V{0,.087,0},.413,.458,commercial::shadow,10,true);
            a.face({side*1.58,-12.16,.86},{x,-12.31,1.09},{x,-15.33,1.10},{side*1.47,-15.82,.7},
                   commercial::pearl,{0,0,1});
            constexpr double root=-10.89,tail=-21.43,tip=-17.53,height=7.2;
            a.face({side*.075,root,1.51},{side*.075,tip,height},{side*.062,tail+.96,height},
                   {side*.079,tail,1.63},accent,{side,0,0});
            a.face({0.,tip+.44,height-.11},{side*4.45,tip-2.09,height+.37},
                   {side*4.48,tip-3.09,height+.35},{0.,tail+.24,height-.11},commercial::pearl,{0,0,1});
            a.face({0.,tip+.44,height-.22},{side*4.45,tip-2.09,height+.28},
                   {side*4.48,tip-3.09,height+.26},{0.,tail+.24,height-.22},commercial::mist,{0,0,-1});
        }
        a.beam({0.,-20.81,1.08},{0.,-22.53,1.64},.68,.475,commercial::chrome,12,true);
        a.beam({0.,-22.54,1.64},{0.,-22.53,1.643},.398,.414,commercial::inlet,12,true);
        a.beam({0.,-14.75,2.2},{0.,-13.38,2.66},.655,.688,commercial::pearl,12,true);
        a.beam({0.,-13.41,2.65},{0.,-13.35,2.67},.572,.568,commercial::inlet,12,true);
    }
    void lashamWoodTrainer(Shape a,Paint mark){
        using S=Shape::Section;
        const S hull[]={{-4.36,.20,.0,.0},{-3.94,.17,.063,.083},{-2.5,.10,.111,.128},
                       {-1.54,.036,.165,.188},{-.71,.031,.27,.282},{-.08,.067,.353,.357},
                       {.47,.064,.364,.415},{1.02,.059,.345,.446},{1.59,.019,.308,.396},
                       {2.09,-.045,.247,.276},{2.53,-.102,.154,.163},{2.83,-.147,.046,.058},
                       {2.89,-.151,0.,0.}};
        for(int j=0;j<12;++j){
            a.loft(hull[j],hull[j+1],10,[&](double z,double){
                if(j>=5&&j<9&&z>.13)return tone(glass,.9+.38*z);
                return j>=10||z<-.34?mark:cream;
            });
        }
        for(int j:{5,7,9})a.hoop(hull[j],cream,.027,7);
        for(double side:{-1.,1.}){
            // Forward sweep, fabric-covered wing, low tailplane and the
            // rounded fin distinguish this older trainer from the ASK 21.
            a.face({side*.23,.76,.12},{side*7.89,1.32,.42},{side*7.99,.96,.43},
                   {side*.23,-.626,.12},cream,{0,0,1});
            a.face({side*.23,.76,.07},{side*.23,-.626,.07},{side*7.99,.96,.38},
                   {side*7.89,1.32,.37},tone(cream,.86),{0,0,-1});
            a.face({side*7.37,1.29,.396},{side*7.89,1.32,.43},{side*7.99,.96,.44},
                   {side*7.37,.81,.42},mark,{0,0,1});
            a.face({0,-3.18,.22},{side*1.55,-3.56,.26},{side*1.58,-4.07,.25},{0,-4.29,.22},
                   cream,{0,0,1});
            a.face({0,-3.5,.24},{0,-3.89,1.04},{0,-4.14,1.13},{0,-4.36,.22},
                   mark,{side,0,0});
        }
        a.wheel({0,.115,-.37},.175,.067,9);
        a.wheel({0,-4.083,.084},.071,.029,7);
        a.beam({0,.51,-.368},{0,1.96,-.262},.065,.027,steel,4);
    }

    void lashamCaravan(double x,double y,double bearing,int seed){
        auto start=s.world.size();
        auto b=stand(x,y,bearing,.045,2.26,1.);
        Shape a{s.world,b};
        double half=2.52+.62*ridge::grain(seed+18),w=1.105+.124*ridge::grain(seed+27);
        auto shell=tone(Paint{220,219,198},.86+.15*ridge::grain(seed+47));
        using S=Shape::Section;
        S part[]={{-half,1.31,w*.81,.86},{-half+.29,1.38,w,.94},
                  {half-.47,1.39,w,.94},{half,1.35,w*.87,.84}};
        for(int j=0;j<3;++j)a.loft(part[j],part[j+1],8,[&](double z,double){return z<-.49?tone(shell,.68):shell;});
        for(int j:{0,3}){
            auto cap=part[j];
            for(int k=0;k<8;++k)
                a.tri({0,cap.y,cap.z},Shape::ring(cap,k*pi/4.),Shape::ring(cap,(k+1)*pi/4.),
                      shell,{0,j?1.:-1.,0});
        }
        a.face({-w*.66,-half-.013,1.32},{w*.66,-half-.013,1.32},{w*.53,-half-.013,1.87},
               {-w*.53,-half-.013,1.87},glass,{0,-1,0});
        for(double side:{-1.,1.}){
            double u=side*w*.978;
            for(double y:{-half*.38,half*.39}){
                a.face({u,y-.38,1.28},{u,y+.37,1.28},{u,y+.37,1.68},{u,y-.38,1.68},glass,{side,0,0});
            }
            a.wheel({side*w*.87,-.22,.29},.274,.071,7);
            a.box({side*w-.072,half*.69-.08,.0},{side*w+.072,half*.69+.08,.39},steel,false);
        }
        a.box({-.38,-.34,2.25},{.38,.41,2.40},light,false);
        a.beam({-.71,half-.05,.43},{0,half+.78,.391},.051,.041,steel,4);
        a.beam({.71,half-.05,.43},{0,half+.78,.391},.051,.041,steel,4);
        solid(b,w*2.,half*2.,.08,2.36);
        finish(start,1830.f);
    }

    void lashamFleet(){
        // Parking is an ordinary operating day. Aircraft can be out on
        // the field, on maintenance, or inside the hangars.
        const double west=lasham.heading()+pi;
        rack(-34936.,35738.,.232,13,3.7,65,.86);
        rack(-34863.,35750.,.327,14,3.67,461,.84);
        rack(-34636.,35757.,.075,6,3.84,371,.72);
        rack(-34012.,35838.,.091,38,3.77,737,.94);
        rack(-33731.,35822.,-.124,21,3.94,916,.82);
        rack(-33792.,35318.,-.655,8,3.91,396,.78);
        for(int j=0;j<8;++j){
            lashamCaravan(-34126.+9.1*j,35866.+.52*j,.07,381+j*678);
            if(j!=3&&j!=6)lashamCaravan(-34119.+8.6*j,35884.+.92*j,pi-.13,991+j*197);
        }
        for(int j=0;j<7;++j)lashamCaravan(-34048.+9.3*j,35895.-.51*j,-.22,291+j*519);

        parked(-34642,35744,west+.37,4,true);
        parked(-34600,35743,west-.56,1,true);
        parked(-34478,35755,2.91,5,true);
        parked(-34543,35718,1.94,11,false,true,false,1);
        parked(-34447,35749,3.40,2,false,true,true);
        parked(-34390,35733,2.83,7,false,true,false,2);
        parked(-34366,35771,2.67,11,false,true,true);
        parked(-34330,35736,3.17,1,false,true,false,1);
        parked(-34210,35741,2.97,1,false,true,false,2);
        parked(-34004,35752,3.332,9,false,true,true);
        parked(-33861,35769,3.253,8,false,true,false,1);
        parked(-33826,35761,2.453,5,false,true,false,2);
        parked(-33654,35303,5.70,1,false,true,false,1);
        parked(-33695,35314,5.96,0,false,true,false,2);

        using namespace commercial;
        for(auto a:apron){
            bool longBody=a.colour==7||a.colour==10;
            transport(a.x,a.y,a.h,a.colour,longBody?Stretched:Single,a.colour==10);
        }
    }
