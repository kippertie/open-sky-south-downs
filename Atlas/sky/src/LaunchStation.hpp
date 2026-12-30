// Included inside airdrome::line::Setup. The mobile launch office is
// stationed with the watch end facing the launch and its towbar trailing.
// The pickup is opposed to this frame. Reference views taken from the
// grid show one single cab, a long open bed and two widely spaced axles.
    static constexpr Paint lpcRed{211,47,40},panelWhite{235,235,229},alloy{168,176,179},
                           navy{60,86,134},graphite{46,49,51},silver{149,158,164};

    // A portable, height-adjustable launch log stand. Physical dimensions
    // are shared by the contact model and the two hands of the marshal.
    void lectern(Frame t){
        auto a=shape(t,out.far),d=shape(t,out.medium),fine=shape(t,out.near);
        constexpr double y=.417;
        auto deck=[&](double x,double u,double z=0.){return V{x,y+u,launchview::Crew::logTray(y+u)+z};};
        V post{0,y,.062},mid{0,y,.762},pivot{0,y,1.051};
        a.beam(post,mid,.023,.023,steel,10,true);
        a.beam(mid,pivot,.015,.015,alloy,8);
        d.beam(mid-V{0,0,.032},mid+V{0,0,.008},.027,.027,graphite,10,true);
        d.beam(mid,mid+V{.044,0,-.009},.007,.007,black,8);
        fine.beam(mid+V{.042,0,-.009},mid+V{.052,0,-.009},.016,.016,ink,10,true);
        for(int j=0;j<6;j++){
            V p=mid+V{.015,0,.048+.035*j};
            fine.beam(p,p+V{.001,0,0},.0031,.0031,graphite,7);
        }
        for(double k:{-1.,1.}){
            V centre{k*.198,y,.034};
            a.beam(post,centre,.017,.017,alloy,7,true);
            a.beam(centre-V{0,.182,0},centre+V{0,.182,0},.017,.017,alloy,8,true);
            for(double j:{-1.,1.}){
                auto low=centre+V{0.,.173*j,0.};
                auto at=t.at(low);
                double ground=b.ground(at.x,at.y)-t.o.z;
                d.beam(low,{low.x,low.y,ground+.001},.017,.021,rubber,9,true);
                contactPatch(t,low.x,low.y,.061,.075,.34f);
            }
            d.beam(centre,post+V{0.,0.,.172},.006,.006,steel,6,true);
            V pin=pivot+V{k*.043,0.,0};
            d.beam(pivot,pin,.021,.021,steel,10,true);
            d.beam(pin,deck(.18*k,0,-.014),.013,.013,alloy,6);
        }
        constexpr Paint pan{148,156,159},paper{217,216,205};
        constexpr double span=.238,depth=.179;
        auto rect=[&](Shape& s,double left,double right,double back,double front,double z,Paint col){
            s.face(deck(left,back,z),deck(right,back,z),deck(right,front,z),
                   deck(left,front,z),col,{0,-.167,1.});
        };
        rect(a,-span,span,-depth,depth,0.,pan);
        rect(a,-span,span,-depth,depth,-.012,steel);
        for(double k:{1.,-1.}){
            auto u=deck(k*span,-depth),v=deck(k*span,depth);
            a.face(u,v,v-V{0,0,.013},u-V{0,0,.013},silver,{k,0,0});
            u=deck(-span,k*depth);v=deck(span,k*depth);
            a.face(u,v,v-V{0,0,.013},u-V{0,0,.013},steel,{0,k,0});
        }
        a.beam(deck(-span,-depth,.005),deck(span,-depth,.005),.007,.007,alloy,6,true);
        rect(d,-.138,.112,-.164,.164,.0025,navy);
        rect(d,-.128,.103,-.153,.146,.005,paper);
        rect(fine,-.121,.096,.114,.129,.006,Paint{107,123,136});
        for(int i=0;i<13;i++)rect(fine,-.121,.096,.109-.019*i,.110-.019*i,.006,dull);
        for(double x:{-.12,-.073,-.021,.071,.096})rect(fine,x,x+.001,-.119,.11,.0066,dull);
        for(int j=0;j<8;j++)for(int col=0;col<4;col++){
            double x=-.113+.049*col,y=.098-.019*j;
            fine.beam(deck(x,y,.0064),deck(x+.019+.012*sin(j+col),y+.003,.0064),
                      .00085,.0007,ink,4);
        }
        d.box(deck(-.048,.141,.006),deck(.03,.157,.018),graphite);
        fine.beam(deck(-.048,.13,.012),deck(.03,.13,.012),.004,.004,alloy,6,true);
        auto pen=deck(.148,-.047,.007);
        auto end=deck(.179,.089,.007);
        d.beam(pen,end,.004,.0045,navy,7,true);
        fine.beam(end,end+V{.003,.012,.002},.004,.002,light,6,true);
        fine.beam(pen,pen+V{-.002,-.009,-.001},.004,.0007,steel,6);
        hit(t,{0,y,.546},.056,.063,1.092);
        hit(t,{0,y,1.109},2.*span,2.*depth,.087);
        hit(t,{0,y,.042},.438,.405,.084);
    }


    // The radio operator is framed by two large clear windows. Give the
    // close view the ground crew's portrait mesh, a desk pose and the
    // same small, clock-driven glance. No aircraft belts in the chair.
    void controller(Frame t){
        auto& member=out.crew.emplace_back();
        member.centre=t.at(-.497,2.487,3.061);
        member.phase=1.77;
        V hips{-.496,2.386,2.651},chest{-.478,2.493,2.998};
        V neck=chest+V{0,.023,.071},head=neck+V{0.,.037,.107};
        auto a=shape(t,member.close),simple=shape(t,member.distant);
        using Crew=launchview::Crew;
        Crew c{a,6,true};
        member.id=6;member.apron=t;
        auto& pose=member.pose;
        pose.hip=hips-V{0.,0.,.081};
        pose.chest=chest+V{0.,0.,.031};
        pose.neck=neck;pose.head=head;pose.turn=.246;pose.tilt=-.097;
        for(int i=0;i<2;i++){
            double k=i?1.:-1.;
            auto& l=pose.leg[i];
            l.root=pose.hip+V{.092*k,0.,0.};
            l.joint=l.root+V{.023*k,.42,-.026};
            l.end=l.joint+V{.012*k,.103,-.39};
            auto& arm=pose.arm[i];
            arm.root=pose.chest+V{.17*k,0.,-.044};
            arm.end={k<0?-.551:-.277,k<0?2.899:2.921,2.834};
            arm.joint=launchview::joint(arm.root,arm.end,.304,.256,{.21*k,-.33,-1.});
            arm.palm={0.,0.,-1.};arm.along={k<0?.19:.23,1.,-.055};
        }
        constexpr Paint work{49,70,91},fold{37,55,74},light{59,83,104};
        simple.beam(hips,chest,.156,.176,work,8,true);
        simple.beam(chest,head+V{0,0,.091},.073,.087,c.complexion(),8,true);
        c.form(hips,chest,{{0.,.16,.125,fold},{.33,.17,.123,work},{.548,.183,.142,work},
            {.65,.183,.137,work},{.823,.194,.129,light},{.937,.203,.116,work},
            {1.041,.149,.103,work},{1.072,.079,.073,fold}},{1,0,0},22);
        member.neck=t.at(neck);
        member.faceStart=member.close.size();
        c.head(chest,neck,head,.246,-.097);
        member.faceEnd=member.close.size();
        c.form(chest-V{0,0,.028},neck,{{0.,.104,.109,work},{.409,.098,.095,light},
            {.67,.102,.093,fold},{.76,.076,.075,fold}},{1,0,0},16);
        for(double k:{-1.,1.}){
            auto shoulder=chest+V{k*.171,-.002,-.044};
            auto elbow=shoulder+V{k*.047,.085,-.157};
            auto wrist=elbow+V{k<0?.055:.116,k<0?.299:.262,.054};
            c.form(shoulder,elbow,{{-.38,.022,.028,work},{-.187,.069,.07,work},
                {.08,.087,.087,light},{.341,.077,.081,work},{.607,.074,.064,work},
                {.751,.071,.069,work},{.938,.062,.056,fold},{1.19,.046,.044,work},
                {1.247,.009,.011,work}},{1,0,0},15);
            c.form(elbow,wrist,{{-.139,.032,.029,work},{.041,.056,.06,work},
                {.306,.059,.061,work},{.607,.05,.049,work},{.731,.048,.05,work},
                {.855,.046,.045,fold},{.889,.037,.032,work},{.943,.037,.034,fold},
                {1.,.031,.029,c.complexion()}},{1,0,0},14);
            c.fingers(wrist,{.05,1.,-.113},{0.,0.,-1.},k,.897);
        }
        auto paper=shape(t,out.near);
        paper.box({-.321,2.87,2.804},{-.158,3.147,2.812},chalk);
        paper.beam({-.293,2.976,2.819},{-.189,3.084,2.819},.005,.004,navy,5);
    }

    // The office uses its own contact plane. Keep the radio operator
    // and wind indicator in that same frame and leave the door steps
    // outside the body so a low wing meets the right obstruction.
    void launchOffice(Frame t){
        out.trailer.pose=t;
        out.trailer.feet.set(t,b,2.56,-2.75,1.025);
        b.record.office.place(pickup::Glass,t,out.windows);
        controller(t);
        out.pennant=t.at(.819,.59,4.088);
        hit(t,{0.,0.,.411},2.36,6.65,.51);
        hit(t,{0.,0.,1.677},2.412,6.86,2.16);
        hit(t,{0.,2.22,3.311},2.48,2.53,1.319);
        hit(t,{1.172,3.415,4.234},.17,.15,.79);
        hit(t,{.819,.59,3.55},.09,.09,1.70);
        for(double sign:{-1.,1.})hit(t,{sign*1.58,.018,.343},.75,1.066,.663);
    }

    // UK single cab. Position the axles, rather than the centre of
    // the body, symmetrically around the surveyed wheel contact plane.
    Frame towVehicle(double y){
        constexpr double centre=(pickup::rearAxle+pickup::frontAxle)*.5;
        Frame truck=place(p.caravan(),y-centre,pi,0.,
                          (pickup::frontAxle-pickup::rearAxle)*.5,pickup::halfTrack);
        truck.o=truck.at(0.,-centre,0.);
        out.truck.pose=truck;
        out.truck.feet.set(truck,b,pickup::frontAxle,pickup::rearAxle,pickup::halfTrack);
        b.record.singleCab.place(pickup::Glass,truck,out.windows);
        auto d=shape(truck,out.medium);
        d.beam({0,pickup::hitch,.334},{0,pickup::hitch,pickup::ballHeight},.037,.026,steel,7,true);
        hit(truck,{0.,0.,.775},1.76,5.26,1.028);
        hit(truck,{0.,.597,1.537},1.56,1.42,.516);
        return truck;
    }

    void station(){
        constexpr double y=-11.4;
        auto t=place(p.caravan(),y,0.,0.,2.57,1.016);
        auto a=shape(t,out.far),d=shape(t,out.medium),fine=shape(t,out.near);
        launchOffice(t);
        auto truck=towVehicle(y-7.61);
        // Build to the physical ball on the pickup, allowing different
        // slopes beneath the truck and the two trailer axles.
        V end=truck.at(0.,pickup::hitch,pickup::ballHeight)-t.o;
        V ball{end.dot(t.r),end.dot(t.f),end.dot(t.u)};
        for(double sign:{-1.,1.}){
            a.beam({sign*.733,-3.046,.414},ball,.055,.045,alloy,5);
            d.beam({sign*.383,-3.261,.503},ball+V{.042*sign,.126,.018},.014,.014,black,5);
        }
        d.beam(ball,ball+V{0,.384,.005},.066,.059,steel,7,true);
        // Bowed safety lead, overrun sleeve, handbrake and parked
        // jockey wheel. Attach all hardware to the actual socket frame.
        for(int i=0;i<5;i++)
            fine.beam(ball+V{0.,.065+i*.038,.004},ball+V{0.,.086+i*.038,.004},.071,.073,rubber,9);
        fine.beam(ball+V{0,.046,.043},ball+V{0,.231,.139},.017,.016,alloy,6);
        fine.beam(ball+V{0,.211,.131},ball+V{0,.343,.136},.021,.022,black,6,true);
        auto wire=[&](double t0){return ball+V{-.08-.30*t0,.95*t0,-.023+.056*t0-.161*sin(pi*t0)};};
        for(int k=0;k<12;++k)fine.beam(wire(k/12.),wire((k+1)/12.),.012,.012,ink,5);
        fine.beam(ball+V{.151,.486,-.212},ball+V{.151,.486,.26},.031,.031,alloy,8,true);
        fine.beam(ball+V{.151,.486,.237},ball+V{.151,.61,.237},.015,.015,steel,5);
        fine.beam(ball+V{.151,.61,.237},ball+V{.151,.61,.318},.021,.022,rubber,6);
        fine.beam(ball+V{.151,.486,-.199},ball+V{.151,.571,-.289},.028,.029,steel);
        fine.beam(ball+V{.124,.564,-.284},ball+V{.178,.564,-.284},.087,.087,rubber,12,true);
        hit(t,{0.,.5*(ball.y-3.43),ball.z},.74,-3.43-ball.y,.216);
    }
