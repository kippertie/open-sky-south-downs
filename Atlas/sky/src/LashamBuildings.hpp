// Included within airdrome::Build. Site measurements use the same local
// grid as ClubHouses.tsv. Roof finishes are original, procedural materials.
    static void lashamSurvey(Shed& q){
        switch(q.id){
            case 12:q.h=7.9;break;
            case 13:q.x=-34475.8;q.y=35772.8;q.l=31.4;q.h=5.9;break;
            case 14:q.x=-34410.1;q.y=35768.5;q.l=27.7;q.b=21.7;q.h=6.15;break;
            case 16:q.x=-34173.0;q.y=35798.1;q.kind=0;q.h=4.;break;
            case 17:q.h=3.52;break;
            case 40:q.x=-34613.7;q.y=35767.2;q.angle-=180.;q.h=4.51;break;
            case 41:q.x=-34598.9;q.y=35770.7;q.angle-=180.;q.h=3.6;break;
            case 42:q.x=-34584.4;q.y=35769.6;q.angle-=180.;q.h=5.23;break;
            case 44:q.angle-=180.;q.h=5.26;break;
            case 47:q.x=-34435.1;q.y=35771.4;q.h=6.62;break;
        }
    }

    bool lashamMaintenance(Shed q){
        if(q.id!=29&&q.id!=48&&q.id!=49&&q.id!=50)return false;
        ++record.buildings;
        if(q.id!=48)return true;

        Frame base{groundAt(-34763.,35223.),-18.2*pi/180.};
        // Four bays and the low link buildings have separate eaves. The
        // sheets meet at the steps and valleys without overlapping roofs.
        struct Bay {
            double left,right,back,front,eave,rise;
            bool ridgeAlongX,doorsNorth;
            Paint roof,wall;
        };
        constexpr Bay bays[]={
            {-59.,-16.,-3.5,46.5,11.4,2.9,false,true,{141,145,141},{140,143,136}},
            {-16.,15.9,-37.6,44.5,13.1,2.7,false,true,{128,137,137},{143,151,145}},
            {15.9,69.,-92.4,-36.9,12.7,3.45,false,false,{142,146,143},{147,154,147}},
            {15.9,53.7,-36.9,41.8,11.7,2.6,true,true,{143,150,146},{148,153,145}},
            {-48.,-16.,-38.,-3.5,5.5,.39,true,false,{111,116,114},{131,135,130}},
            {-16.,5.1,44.5,54.5,7.2,.35,true,true,{132,137,136},{133,140,134}},
            {53.7,92.7,-7.9,7.6,6.55,.7,true,true,{122,130,125},{121,130,124}},
            {53.7,67.9,-29.5,-7.9,5.5,.72,false,false,{139,145,140},{139,149,139}}
        };
        for(unsigned k=0;k<sizeof(bays)/sizeof(*bays);++k){
            auto v=bays[k];
            auto p=base.at(.5*(v.left+v.right),.5*(v.back+v.front),0.);
            Frame b{p,-18.2*pi/180.};
            double l=.5*(v.right-v.left),d=.5*(v.front-v.back),bottom=0.;
            for(double x:{-l,l})for(double y:{-d,d}){
                auto e=b.at(x,y,0.);
                bottom=std::min(bottom,ground(e.x,e.y)-p.z);
            }
            bottom-=.45;
            solid(b,l*2.,d*2.,bottom,v.eave,v.rise,Contact::Building);
            auto start=s.world.size();Shape a{s.world,b};
            const double n=v.ridgeAlongX?d:l,run=v.ridgeAlongX?l:d;
            auto roof=[&](double u,double w,double z=0.){
                double h=v.eave+v.rise*std::max(0.,1.-std::abs(u)/n)+z;
                return v.ridgeAlongX?V{w,u,h}:V{u,w,h};
            };
            // Slate-grey fibre cement and pale replacement sheets,
            // with pitched skylights and the laps between roof runs.
            for(double side:{-1.,1.}){
                int cols=std::max(3,int(run*.81));
                for(int j=0;j<cols;++j){
                    double begin=run*(2.*j/cols-1.),end=run*(2.*(j+1)/cols-1.);
                    int seed=j*139+k*631+int(side+1)*797;
                    double u=n*side;
                    for(int row=0;row<5;++row){
                        double inner=.2*row*u,outer=.2*(row+1)*u;
                        bool repair=(j+4*row+3*k)%17==6;
                        double weather=.035*ridge::grain(seed+192*row)+.052*ridge::grain(seed/3+row*29);
                        double gain=.914+weather+(repair?.063:0.)-.028*(row==4);
                        Paint panel=tone(v.roof,gain);
                        if(row==4&&j%7<2)panel=tone(panel,.955);
                        a.face(roof(inner,begin),roof(inner,end),roof(outer,end),roof(outer,begin),
                               panel,{0,0,1});
                        if(row>0){
                            a.face(roof(inner-.035,begin,.018),roof(inner-.035,end,.018),
                                   roof(inner+.035,end,.018),roof(inner+.035,begin,.018),
                                   tone(v.roof,.75),{0,0,1});
                        }
                    }
                    if(j>0){
                        a.face(roof(0.,begin-.044,.021),roof(0.,begin+.044,.021),
                               roof(u,begin+.044,.021),roof(u,begin-.044,.021),
                               tone(v.roof,.69),{0,0,1});
                    }
                    const bool rooflight=((k==0||k==2)&&j%6==2)||(k==3&&j%5==1);
                    if(rooflight&&j>0&&j+2<cols){
                        double w=.5*(begin+end),p=u*.49,q=u*.68;
                        double half=std::min(.56,.38*(end-begin));
                        a.face(roof(p,w-half-.09,.041),roof(p,w+half+.09,.041),
                               roof(q,w+half+.09,.041),roof(q,w-half-.09,.041),
                               tone(v.roof,.61),{0,0,1});
                        for(int bar=0;bar<4;++bar){
                            double lo=p+(q-p)*bar/4.,hi=p+(q-p)*(bar+1)/4.;
                            double lip=.042*side;
                            a.face(roof(lo+lip,w-half,.059),roof(lo+lip,w+half,.059),
                                   roof(hi-lip,w+half,.059),roof(hi-lip,w-half,.059),
                                   tone(Paint{171,180,178},.89+.18*ridge::grain(seed+bar*191)),{0,0,1});
                        }
                    }
                }
                // Low raised ridge flashing and darker rainwater gutter.
                a.face(roof(0.,-run,.072),roof(0.,run,.072),roof(.106*side,run,.032),
                       roof(.106*side,-run,.032),tone(v.roof,.82),{0,0,1});
                a.face(roof(n*side,-run,.013),roof(n*side,run,.013),roof((n-.162)*side,run,.028),
                       roof((n-.162)*side,-run,.028),tone(v.roof,.67),{0,0,1});
                auto ridgeA=roof(0.,side*run);
                auto edgeA=roof(-n,side*run);
                auto edgeB=roof(n,side*run);
                if(v.rise>.1)a.tri(edgeA,edgeB,ridgeA,v.wall,v.ridgeAlongX?V{side,0,0}:V{0,side,0});
                // Folded vertical sheets darken where they meet the plinth
                // and gutter. Use adjacent faces even at a distance, so a
                // moving eye never sees alternating near-coplanar skins.
                for(bool alongX:{false,true}){
                    const double end=alongX?l:d;
                    const V normal=alongX?V{0,side,0}:V{side,0,0};
                    auto wall=[&](double x,double z,double offset=0.){
                        return alongX?V{x,(d+offset)*side,z}:V{(l+offset)*side,x,z};
                    };
                    const int count=std::max(2,int(std::round(end*2./2.22)));
                    bool hangar=k<4&&alongX&&(v.doorsNorth==(side>0.));
                    const int bays=std::max(2,int(std::round(end*2./10.5)));
                    const auto siding=tone(v.wall,alongX?1.:side>0?.93:1.03);
                    for(int j=0;j<count;++j){
                        double x0=end*(2.*j/count-1.),x1=end*(2.*(j+1)/count-1.);
                        double gain=.914+.082*ridge::grain(k*340+j*57+int(side)*13+int(alongX));
                        auto sheet=[&](double z0,double z1,double value){
                            a.face(wall(x0,z0),wall(x1,z0),wall(x1,z1),wall(x0,z1),
                                   tone(siding,gain*value),normal);
                        };
                        sheet(bottom,.76,.63);
                        sheet(.76,v.eave-1.43,1.);
                        sheet(v.eave-1.43,v.eave-.23,.91);
                        sheet(v.eave-.23,v.eave,.56);
                    }
                    if(hangar)continue;
                    for(int j=0;j<bays;++j){
                        const double span=2.*end/bays,x=-end+(j+.5)*span;
                        const auto base=b.at(wall(x,0.).x,wall(x,0.).y,0.);
                        const double g=ground(base.x,base.y)-p.z;
                        const double sill=v.eave-2.97;
                        auto panel=[&](double c,double w,double z0,double z1,double h,Paint tint){
                            a.face(wall(c-w,z0,h),wall(c+w,z0,h),wall(c+w,z1,h),wall(c-w,z1,h),tint,normal);
                        };
                        if(k<4&&sill>g+3.5){
                            // Shaded upper ribbon lights with steel mullions.
                            for(int pane=0;pane<4;++pane){
                                const double u=x+(.158*span)*(pane-1.5);
                                panel(u,.073*span,sill,sill+1.12,.062,
                                    tone(Paint{78,100,110},.88+.22*ridge::grain(k*193+pane*31+j)));
                            }
                        }
                        if(j%4==0 && g+2.48<v.eave-1.1){
                            panel(x,1.01,g-.22,g+2.47,.055,Paint{66,79,77});
                            panel(x-.017,.878,g+.01,g+2.29,.093,Paint{106,121,118});
                            panel(x-.03,.038,g+.03,g+2.28,.127,Paint{71,84,81});
                            panel(x+.63,.142,g+1.41,g+1.65,.135,Paint{206,189,106});
                        }
                        auto pipe=x-span*.46;
                        a.beam(wall(pipe,bottom,.105),wall(pipe,v.eave-.025,.105),
                               .119,.119,tone(siding,.68),5);
                    }
                }
            }
            if(k<4){
                double north=v.doorsNorth?1.:-1.,y=north*(d+.04);
                int doorCount=k==3?7:9;
                auto alloy=k==2?Paint{160,166,160}:Paint{134,149,146};
                for(int j=0;j<doorCount;++j){
                    double x=.91*l*(2.*j/doorCount-1.);
                    double width=1.82*l/doorCount;
                    a.face({x,y,bottom},{x+width-.12,y,bottom},{x+width-.12,y,v.eave-.64},{x,y,v.eave-.64},
                           tone(alloy,.947+.106*ridge::grain(k*71+j*31)),{0,north,0});
                    if(j%2==1){
                        a.face({x+.32,y+.018*north,v.eave-2.6},{x+width-.42,y+.018*north,v.eave-2.6},
                               {x+width-.42,y+.018*north,v.eave-2.18},{x+.32,y+.018*north,v.eave-2.18},
                               Paint{77,95,102},{0,north,0});
                    }
                }
            }
            finish(start,6590.f);
        }
        return true;
    }

    void lashamClubhouse(Shed q){
        ++record.buildings;
        Frame b{groundAt(q.x,q.y),-q.angle*pi/180.};
        double l=.5*q.l,d=.5*q.b,bottom=0.,top=0.;
        for(double x:{-l,l})for(double y:{-d-6.,d}){
            V p=b.at(x,y,0.);
            double z=ground(p.x,p.y)-b.o.z;
            bottom=std::min(bottom,z);top=std::max(top,z);
        }
        double floor=top+.08,f=3.25;
        Shape a{s.world,b};
        auto start=s.world.size();
        constexpr Paint zinc{97,107,109},offwhite{207,209,195},frame{43,53,57},
                        fir{176,132,86},slab{178,174,160};
        // Refurbished north entrance and the older building behind the new
        // south cafe. The shallow service roof sits below the wing fascia.
        a.box({-l,-d+1.45,bottom-.31},{l,d,f},offwhite);
        a.box({-l-.21,-d+1.28,f-.07},{l+.21,d+.2,f+.13},zinc);
        // The old service wall carries a weathered plinth, dark frames and
        // short pipe runs beneath the eave. Keep the garden side pedestrian.
        a.box({-l-.053,-d+1.64,bottom-.02},{-l+.011,d-.24,floor+.34},Paint{151,151,141},false);
        for(double y:{-4.1,-2.62,5.45}){
            a.face({-l-.015,y-.57,floor+1.07},{-l-.015,y+.57,floor+1.07},
                   {-l-.015,y+.57,floor+2.07},{-l-.015,y-.57,floor+2.07},
                   frame,{-1,0,0});
            a.face({-l-.024,y-.507,floor+1.123},{-l-.024,y+.507,floor+1.123},
                   {-l-.024,y+.507,floor+2.012},{-l-.024,y-.507,floor+2.012},
                   tone(glass,.81),{-1,0,0});
            a.beam({-l-.041,y-.556,floor+1.076},{-l-.041,y+.556,floor+1.076},.038,.038,
                   Paint{123,135,127},4);
        }
        a.face({-l-.023,1.35,floor-.055},{-l-.023,2.51,floor-.055},{-l-.023,2.51,floor+2.17},
               {-l-.023,1.35,floor+2.17},Paint{131,141,133},{-1,0,0});
        a.beam({-l-.128,-d+1.66,floor},{-l-.128,-d+1.66,f+.054},.064,.064,zinc,7);
        a.beam({-l-.128,d-.29,floor},{-l-.128,d-.29,f+.054},.064,.064,zinc,7);
        a.beam({-l-.073,-d+1.63,f-.13},{-l-.073,d-.26,f-.13},.062,.062,zinc,6);
        for(double x=-l+.64;x<l-1.;x+=2.08){
            a.face({x-.021,-d+1.45,f+.136},{x+.021,-d+1.45,f+.136},
                   {x+.021,d+.12,f+.136},{x-.021,d+.12,f+.136},
                   tone(zinc,.81),{0,0,1});
        }
        double entrance=-2.4;
        a.box({entrance-2.73,d-.15,bottom-.02},{entrance+2.73,d+.75,f+.51},zinc);
        for(double c:{-1.58,0.,1.58}){
            double x=entrance+c;
            a.face({x-.77,d+.77,floor+.12},{x+.77,d+.77,floor+.12},
                   {x+.77,d+.77,f+.06},{x-.77,d+.77,f+.06},glass,{0,1,0});
        }
        solid(b,q.l,q.b,bottom-.31,f+.13,0.,Contact::Building);

        // New glazed south frontage. The 6.1 m bays reflect the reused
        // structure. The glulam roof fans up towards the lawn and extends
        // beyond both ends of the cafe to cover the outdoor seating.
        double gl=-11.7,gr=12.7,gy=-d-.82;
        auto roofZ=[&](double y){return f+.64+.119*(-d-y);};
        a.box({gl,gy,bottom},{gr,-d+1.52,f-.046},frame);
        // Fill the angled clerestory backing without a horizontal roof
        // intersecting the higher canopy above it.
        double high=roofZ(gy)-.16;
        a.face({gl,gy,f-.046},{gr,gy,f-.046},{gr,gy,high},{gl,gy,high},frame,{0,-1,0});
        for(double x:{gl,gr}){
            double y=-d+1.52;
            a.face({x,gy,f-.045},{x,y,f-.045},{x,y,roofZ(y)-.16},{x,gy,high},frame,{x,0,0});
        }
        for(int j=0;j<16;++j){
            double x=gl+.095+j*1.525,x1=std::min(gr-.05,x+1.459);
            double y=gy-.028;
            auto tint=tone(glass,.76+.22*ridge::grain(937+j*172));
            a.face({x,y,floor+.10},{x1,y,floor+.10},{x1,y,floor+2.18},{x,y,floor+2.18},
                   tint,{0,-1,0});
            a.face({x,y,floor+2.28},{x1,y,floor+2.28},{x1,y,roofZ(gy)-.22},
                   {x,y,roofZ(gy)-.22},tone(tint,1.23),{0,-1,0});
            if(j==6||j==7){
                double handle=j==6?x1-.16:x+.16;
                a.beam({handle,y-.059,floor+.89},{handle,y-.059,floor+1.11},.021,.021,light,5);
            }
        }
        // Returns pick up the deep glazing and the off-white annex ends.
        for(double x:{gl,gr}){
            double side=x==gl?-1.:1.;
            a.face({x+side*.021,gy+.1,floor+.10},{x+side*.021,gy+1.21,floor+.10},
                   {x+side*.021,gy+1.21,floor+2.42},{x+side*.021,gy+.1,floor+2.42},
                   glass,{side,0.,0.});
        }
        double back=-d+1.61,front=-d-4.94,w=17.65;
        for(double layer:{0.,-.15}){
            a.face({-w,back,roofZ(back)+layer},{w,back,roofZ(back)+layer},
                   {w,front,roofZ(front)+layer},{-w,front,roofZ(front)+layer},
                   layer==0.?zinc:offwhite,{0,0,layer==0.?1.:-1.});
        }
        a.face({-w,front,roofZ(front)-.15},{w,front,roofZ(front)-.15},
               {w,front,roofZ(front)},{-w,front,roofZ(front)},offwhite,{0,-1,0});
        for(double x=-w+.58;x<w-.19;x+=1.14){
            a.face({x-.014,back,roofZ(back)+.006},{x+.014,back,roofZ(back)+.006},
                   {x+.014,front,roofZ(front)+.006},{x-.014,front,roofZ(front)+.006},
                   tone(zinc,.78),{0,0,1});
        }
        for(double x:{-w,w})a.face({x,back,roofZ(back)-.15},{x,front,roofZ(front)-.15},
               {x,front,roofZ(front)},{x,back,roofZ(back)},offwhite,{x,0,0});
        for(int j=-2;j<=2;++j){
            double x=.48+j*6.1,y=front+.84;
            a.beam({x,back,roofZ(back)-.26},{x,front,roofZ(front)-.26},.121,.092,fir,4);
            a.box({x-.067,y-.062,floor},{x+.067,y+.062,roofZ(y)-.25},frame);
        }
        auto m=s.world.size();
        a.box({-w-.55,front-2.55,bottom-.13},{w+.55,gy+.2,floor},slab,false);
        for(size_t i=m;i<m+6;++i){
            auto& v=s.world[i];
            v.n={0.f,0.f,45.f};v.kind=1.75f;
        }
        finish(start,3870.f);

        // Timber edging set in a low row, in sections separated by the
        // two walking gaps. Pots and the original lawn remain in front.
        start=s.world.size();
        for(int side:{-1,1}){
            double y=front-2.60;
            for(double x=2.7;x<16.6;x+=.68){
                auto p=b.at(x*side,y,0.);
                double h=ground(p.x,p.y)-b.o.z;
                a.box({x*side-.027,y-.043,h-.026},{x*side+.027,y+.043,h+.42},
                      tone(fir,.69+.14*ridge::grain(int(x*84)+side)),false);
            }
            auto startPoint=b.at(side*2.7,y,0.),endPoint=b.at(side*16.4,y,0.);
            double z0=ground(startPoint.x,startPoint.y)-b.o.z,z1=ground(endPoint.x,endPoint.y)-b.o.z;
            a.beam({side*2.7,y+.02,z0+.30},{side*16.4,y+.02,z1+.30},.031,.031,tone(fir,.81),4);
        }
        for(double x:{-17.65,-14.25,-8.9,7.8,15.1,17.58}){
            const auto p=b.at(x,front+.12,floor);
            auto rn=b.rotate({0,-1,0});
            ridge::FootFurniture{s.world}.pot({float(p.x),float(p.y)},{float(rn.x),float(rn.y)},
                float(p.z),.27f+.058f*ridge::grain(int(x*115)+2110),int(x*117)+2268);
        }
        finish(start,820.f);
        lashamTerrace(b,d,floor);
        struct Guest { double x,y,heading; };
        constexpr Guest guest[]={{-1.6,-16.5,2.86},{-.89,-17.1,2.96},
                                 {1.5,-14.64,1.39},{4.63,-17.53,4.64}};
        for(int j=0;j<4;++j){
            auto p=b.at(guest[j].x,guest[j].y,floor);
            clubMember(p.x,p.y,guest[j].heading,4+j,p.z);
        }
    }
