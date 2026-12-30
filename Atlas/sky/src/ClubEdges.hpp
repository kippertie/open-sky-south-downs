// Inside airdrome::Build. Match the actual footprint and slab level.
// Civilian fittings are illustrative. Keep the hangar mouth, routes to
// service doors and the paths between the tables free.
    void surroundings(Shed q,Frame b,double eave,double high,bool club,bool hangar){
        size_t m=s.world.size();
        double l=.5*q.l,d=.5*q.b;
        Shape a{s.world,b};
        auto height=[&](double u,double v){
            auto p=b.at(u,v,0.);
            return ground(p.x,p.y)-b.o.z;
        };
        auto roll=[&](int i){return ridge::grain(uint32_t(374501+q.id*3147+i));};
        const Paint drain=hangar?Paint{92,101,98}:Paint{71,74,67};
        for(int sign:{-1,1}){
            double x=sign*(l-.237),y=d+.156;
            if(l>.737){
                double z=height(x,y);
                a.beam({x,y,z+.135},{x,y,eave},.081,.081,drain,6);
                a.beam({x,y,z+.171},{x,y+.175,z+.044},.082,.092,drain,5);
                for(double t=z+.467;t<eave-.21;t+=2.36)
                    a.box({x-.112,d-.04,t},{x+.104,y+.095,t+.067},tone(drain,1.165),false);
            }
            if(d<2.)continue;
            // Sparse clumps on the end wall, beyond the personnel door.
            double outside=sign*(l+.421);
            int n=std::clamp(int(d*.63),1,10);
            for(int i=0;i<n;i++){
                int seed=q.id*1573+(sign+1)*43+i*191;
                if(roll(seed)>.625f)continue;
                double u=outside+sign*.122*roll(seed+82);
                double v=1.25+(2.*d-3.48)*((i+.41+.32*roll(seed+16))/n-.5);
                if(v>d-.51||v< -d+1.94)continue;
                auto p=b.at(u,v,height(u,v)-.072);
                ridge::XY root{float(p.x),float(p.y)},normal{float(sign*b.r.x),float(sign*b.r.y)};
                float size=(hangar?.27f:.39f)+roll(seed+75)*(hangar?.39f:.693f);
                ridge::FootFurniture{s.world}.tuft(root,normal,float(p.z),size,1.59f*size,seed,hangar&&roll(seed+8)<.731f);
            }
            if(hangar&&d>3.8){
                // Horizontal rubbing strip and a steel service cabinet
                // on the closed end. No objects in front of aircraft doors.
                double u=sign*(l+.087);
                a.face({u,-d+.123,-.175},{u,d-.123,-.175},{u,d-.123,.279},{u,-d+.123,.279},
                       {103,105,98},{double(sign),0,0},.6f);
                if(sign>0&&roll(53)>.294f){
                    double floor=height(u,d-1.056);
                    a.box({u-.11,d-1.611,floor-.117},{u+.31,d-.52,floor+1.18},tone(drain,1.16));
                    a.box({u-.101,d-1.638,floor+1.161},{u+.354,d-.495,floor+1.234},light);
                    a.box({u+.289,d-1.083,floor+.155},{u+.325,d-1.048,floor+1.16},drain,false);
                    for(int j=0;j<4;j++){
                        double z=floor+.213+.065*j;
                        a.face({u+.334,d-1.49,z},{u+.334,d-1.173,z},{u+.334,d-1.173,z+.023},
                               {u+.334,d-1.49,z+.023},ink,{1,0,0});
                    }
                }
            }
        }
        if(club){
            int n=std::max(4,int(q.l/1.54));
            double floor=high+.11;
            double module=(q.l-.64)/n;
            Paint trim{176,179,163},frame{97,101,96};
            // A sill, transom and a glazed opening pair distinguish
            // the doors from the strip of full-height windows.
            auto glassBar=[&](double x,double y,double z0,double z1,Paint colour){
                if(z1-z0>.024)
                    a.face({x,-d-.134,z0},{y,-d-.134,z0},{y,-d-.134,z1},{x,-d-.134,z1},colour,{0,-1,0});
            };
            for(int i=0;i<n;i++){
                double x=-l+.32+i*module,y=x+module-.087;
                bool entry=i%9==3||i%9==4;
                double h=std::min(eave-.59,floor+2.184);
                Paint lightFrame=i%9==2?trim:frame;
                glassBar(x-.081,x+.044,floor,eave-.318,lightFrame);
                glassBar(x,y,floor,floor+(entry?.128:.42),entry?frame:Paint{92,95,89});
                glassBar(x,y,h-.086,h,lightFrame);
                glassBar(x,y,floor+.961,floor+1.016,trim);
                if(!entry){
                    glassBar(x,y,floor+.371,floor+.466,trim);
                    glassBar(x+.041,y-.029,h-.383,h-.312,{73,98,115});
                }else{
                    double t=i%9==3?y-.12:x+.13;
                    a.beam({t,-d-.218,floor+.811},{t,-d-.218,floor+1.202},.024,.024,light,4);
                }
                if(i%3==0){
                    double v=-d-1.9;
                    a.box({x-.121,v-.122,floor-.097},{x+.122,v+.12,floor+.286},frame);
                    a.beam({x,v,eave-.93},{x+.567,v,eave-.198},.049,.047,cream,4);
                    a.beam({x,v,eave-.93},{x-.576,v,eave-.198},.049,.047,cream,4);
                }
            }
            a.box({-l-.461,-d-2.436,eave-.248},{l+.46,-d-2.38,eave-.092},frame,false);
            // Mixed tubs grouped by pairs of posts. They stand on the
            // terrace itself, anchored independently of the grass outside.
            for(int i=0;i<n;i+=3){
                double x=-l+.32+i*module;
                if(i%9==3||roll(i+717)<.14f)continue;
                auto p=b.at(x+.469,-d-2.605,floor);
                ridge::XY centre{float(p.x),float(p.y)},out{float(-b.f.x),float(-b.f.y)};
                uint32_t seed=72451+q.id*41+i*73;
                ridge::FootFurniture{s.world}.pot(centre,out,float(p.z),.334f+.061f*roll(i+911),seed);
                if(roll(i+471)<.52f&&x+1.6<l){
                    auto q0=b.at(x+1.163,-d-2.784,floor);
                    ridge::FootFurniture{s.world}.pot({float(q0.x),float(q0.y)},out,float(q0.z),.232f,seed+651);
                }
            }
            if(q.id==15)a.beam({l-1,0,q.h},{l-1,0,q.h+5.4},.05,.028,steel);
        }
        finish(m,620.f,false);
    }

    void lashamTerrace(const Frame& b,double d,double floor){
        // The cafe slab holds the benches. Maintain the gap across its
        // centre for people walking from the cafe onto the lawn.
        const Paint hardwood{135,103,77};
        size_t m=s.world.size();
        for(int i=-4;i<=4;++i){
            uint32_t seed=83181u+uint32_t(i+4)*7749u;
            auto pick=[&](int v){return ridge::grain(seed+v);};
            double x=i*3.76,y=-d-5.94+(pick(1)-.5)*.351;
            V foot=b.at(x,y,0.);
            double angle=atan2(b.f.x,b.f.y)+.122*(pick(881)-.5);
            Frame f{{foot.x,foot.y,b.o.z+floor},angle};
            Shape a{s.world,f};
            Paint plank=tone(hardwood,.88+.239*pick(2));
            for(int j=0;j<5;j++){
                double v=(j-2)*.146;
                a.box({-.883,v-.069,.708},{.883,v+.069,.762},tone(plank,.83+.311*pick(117+j)),false);
            }
            for(int sign:{-1,1}){
                double u=.614*sign,v=.638*sign;
                a.box({u-.06,-.792,.349},{u+.058,.792,.423},tone(plank,.867),false);
                a.box({u-.06,-.337,.624},{u+.059,.337,.709},tone(plank,.934),false);
                for(int side:{-1,1})a.beam({u,.668*side,-.031},{u,.218*side,.704},.081,.079,plank,4);
                for(int offset:{-1,1}){
                    double t=v+.076*offset;
                    a.box({-.87,t-.07,.415},{.87,t+.07,.467},tone(plank,1+.049*offset),false);
                }
                a.beam({u,0,.389},{u*.355,0,.693},.048,.046,plank,4);
            }
            solid(f,1.76,1.49,0.,.762);
            bool open=i==-4||i==-2||i==0||i==3;
            bool tied=i==2||i==4;
            if(!open&&!tied)continue;
            Paint canvas=i<=-3||i==3?Paint{51,82,109}:i<0||i==2?Paint{200,144,107}:Paint{101,113,117};
            a.beam({0,0,.058},{0,0,2.619},.03,.025,cream,6);
            a.beam({0,0,.003},{0,0,.103},.28,.229,ink,7,true);
            if(tied){
                a.beam({0,0,1.23},{0,0,1.674},.151,.077,canvas,8);
                a.beam({0,0,1.674},{0,0,2.611},.077,.048,canvas,8);
                a.beam({0,0,1.654},{0,0,1.715},.09,.088,cream,8);
            }else{
                auto tip=[&](double k,double r,double z){
                    double u=pi*.25*k+.17*pick(451);
                    return V{r*sin(u),r*cos(u),z};
                };
                double r=1.185+.14*pick(648);
                for(int j=0;j<8;j++){
                    auto l=tip(j,r,2.124),r0=tip(j+1,r,2.124);
                    auto c=tip(j,.47*r,2.418),d1=tip(j+1,.47*r,2.418);
                    auto cloth=tone(canvas,.93+.147*pick(51+j));
                    a.face(l,r0,d1,c,cloth,{0,0,1});
                    a.tri(c,d1,{0,0,2.552},tone(cloth,1.112),{0,0,1});
                    a.face(l,r0,r0-V{0,0,.102},l-V{0,0,.102},tone(cloth,.948),tip(j+.5,1,0));
                    a.beam({0,0,1.941},c-V{0,0,.022},.013,.011,light,3);
                }
            }
            solid(f,.098,.098,.755,2.615);
        }
        // The benches and umbrellas cast shadows independently.
        finish(m,2420.f,true);
    }
