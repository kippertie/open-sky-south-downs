// Inside travel::Model. The local train and regional services share
// this shape. X points down the track, Y to the train's left. Distances
// are estimates from the proportions of an Arun Valley four-car set.
void electricCoach(bool lead,bool tail,int variant){
    constexpr P white{212,214,203},pine{44,106,84},mint{91,175,143};
    constexpr P door{28,43,43},black{36,39,42},amber{242,186,49};
    constexpr P lower{93,86,74},rubber{38,42,39},glass{37,53,61};
    constexpr double base=.91;
    const bool near=range<248.,medium=range<482.;
    const double left=tail?-9.04:-9.79,right=lead?9.04:9.79;
    auto dirt=[](P c,float k){return P{c.x*k,c.y*k,c.z*k};};
    // Use the moving-vehicle clearcoat and reflected horizon, not a
    // fixed masonry light on a carriage whose heading changes in bends.
    constexpr float enamel=1.05078125f,window=1.0546875f,lamp=1.046875f,steel=1.0390625f;
    auto panel=[&](V a,V b,V c,V d,P dye,float kind=enamel){
        V n=(b-a).cross(c-a);
        if(n.dot(n)<1.e-12)n=(c-a).cross(d-a);
        if(n.dot(n)<1.e-12)return;
        n=n.unit();
        V world=(f*n.x+l*n.y+u*n.z).unit();
        P normal{float(world.x),float(world.y),float(world.z)};
        P albedo=dirt(dye,1.f/255.f);
        auto vert=[&](V point){return Vertex{at(point),normal,albedo,kind};};
        Vertex pa=vert(a),pb=vert(b),pc=vert(c),pd=vert(d);
        m.insert(m.end(),{pa,pb,pc,pa,pc,pd});
    };
    // Compound curvature as the sides tuck into the solebar. The
    // continuous roof profile is also used for the transverse joints.
    struct Rib {double y,z;};
    constexpr Rib rib[]={{1.17,base},{1.29,1.18},{1.375,1.59},{1.395,1.91},
        {1.392,2.62},{1.351,3.027},{1.293,3.22},{1.196,3.39},{1.018,3.521},
        {.783,3.608},{.47,3.66},{0.,3.683}};
    constexpr int last=int(sizeof(rib)/sizeof(*rib))-1;
    const float factor=.945f+.028f*(variant%3);
    auto roof=dirt(P{169,174,173},factor);
    for(int s:{-1,1}){
        auto strip=[&](double x,double y,int k,P c,double gap=0.){
            auto v=[&](double a,int i){return V{a,s*(rib[i].y+gap),rib[i].z};};
            if(s<0)std::swap(x,y);
            panel(v(y,k),v(x,k),v(x,k+1),v(y,k+1),c,
                    k>=7?steel:(k==3||k==4)&&!gap?window:enamel);
        };
        for(int i=0;i<last;++i){
            // Alternate between the pale aluminium central car and the
            // teal wrapping at the corridor ends, below the smoked windows.
            if(i>=7){strip(left,right,i,dirt(roof,i==7?.83f:i==8?.91f:i==9?.975f:1.f));continue;}
            P body=i==0?P{156,157,146}:i==1?P{191,195,185}:white;
            P end=i<2?P{60,137,110}:mint;
            if(i>=3&&i<5){strip(left,right,i,glass);continue;}
            strip(left,-4.82,i,tail?end:body);
            strip(-4.82,4.82,i,body);
            strip(4.82,right,i,lead?end:body);
        }
        auto wall=[&](double x,double xx,double z,double zz,double a,double b,P c,float finish=enamel){
            if(s<0)std::swap(x,xx);
            panel({xx,s*a,z},{x,s*a,z},{x,s*b,zz},{xx,s*b,zz},c,finish);
        };
        // A thin roof gutter, dark seals at sill and a coloured cantrail.
        wall(left,right,3.204,3.258,1.307,1.3,{163,87,54});
        wall(left,right,1.861,1.926,1.402,1.401,{41,52,54});
        if(medium){
            for(int i=-5;i<=5;++i){
                double x=i*1.574;
                if(std::abs(i)==3)continue;
                P tint=(std::abs(i+s*variant)%3==1)?P{63,83,89}:P{54,71,80};
                wall(x-.729,x+.729,2.45,2.938,1.403,1.383,tint,window);
                wall(x-.049,x+.049,1.92,2.963,1.412,1.397,door);
                if(near)wall(x-.702,x+.612,2.89,2.927,1.384,1.386,{99,110,112});
            }
        }
        for(int sign:{-1,1}){
            double x=5.17*sign;
            bool cab=sign>0?lead:tail;
            // Paired recessed sliding doors and the thin highlights at
            // their seals. There are two door pairs on each bodyside.
            for(int i=0;i<=5;++i)strip(x-.83,x+.83,i,door,.031);
            wall(x-.767,x+.767,1.038,1.117,1.286,1.302,lower);
            if(medium){
                wall(x-.015,x+.015,1.19,3.039,1.46,1.45,{95,97,93});
                for(double k:{-.39,.39}){
                    wall(x+k-.21,x+k+.21,1.78,2.901,1.459,1.449,amber);
                    wall(x+k-.168,x+k+.168,1.941,2.819,1.473,1.456,{45,61,59},window);
                }
            }
            if(cab){
                const double a=sign*8.297;
                wall(a-.52,a+.52,1.17,1.91,1.33,1.424,pine);
                wall(a-.51,a+.51,1.91,2.95,1.428,1.398,{24,42,46},window);
                wall(a-1.28,a+1.28,2.98,3.16,1.37,1.33,amber);
            }
            if(near){
                for(int axle:{-1,1}){
                    const double pos=sign*7.03+axle*1.052;
                    wheel(pos,s*.767,.449,.086,false,true);
                    box({pos,s*.947,.54},{.173,.104,.152},lower);
                }
                box({sign*7.03,s*.969,.66},{1.23,.082,.103},iron);
                box({sign*7.03,s*.976,.818},{.558,.129,.073},lower);
            }
        }
        if(medium){
            box({0.,s*.798,3.61},{8.97,.033,.034},lower);
            box({0.,s*.86,3.593},{8.952,.027,.026},chrome);
            for(double x:{-8.8,-6.14,-3.45,-.17,3.45,6.14,8.8}){
                // Standing seams follow the radius of the roof.
                for(int i=7;i<last;++i){
                    auto a=rib[i];auto b=rib[i+1];
                    panel({x-.02,s*a.y,a.z+.01},{x+.02,s*a.y,a.z+.01},
                          {x+.02,s*b.y,b.z+.01},{x-.02,s*b.y,b.z+.01},iron);
                }
            }
        }
    }
    box({0.,0.,.717},{9.55,1.061,.281},rubber);
    for(int sign:{-1,1}){
        box({sign*7.03,0.,.514},{1.37,.814,.245},tyre);
        if(medium)for(double x:{.96,3.12,4.88}){
            box({sign*x,0,.596},{.76,1.181,.248},x>2.?lower:iron);
            if(near)for(double side:{-1.,1.})
                box({sign*x,side*1.18,.593},{.498,.034,.171},iron);
        }
        // Shallow roof fairings rather than two rectangular blocks.
        double x=sign*(lead||tail?5.036:4.662);
        box({x,0,3.684},{1.244,.66,.049},dirt(roof,.86f));
        box({x,0,3.721},{1.174,.617,.035},dirt(roof,.984f));
        if(medium){
            box({x,0.,3.755},{.491,.57,.012},iron);
            for(int i=-3;i<=3;i++)
                box({x+i*.135,0.,3.771},{.023,.561,.014},dirt(chrome,.904f));
            for(int i:{-1,1})box({x+i*.848,0,3.748},{.235,.528,.013},dirt(roof,1.041f));
            box({sign*7.647,0,3.726},{.212,.171,.047},iron);
        }
        if(!(sign>0?lead:tail)){
            box({sign*9.706,0.,2.077},{.084,1.249,1.163},lower);
            box({sign*9.913,0.,2.038},{.144,.756,1.084},rubber);
            continue;
        }
        // The cab tapers all around the projecting gangway. The yellow
        // panels carry the two front screens and recessed paired lamps.
        auto end=[&](double y,double z,double bias=0.){
            return V{sign*(9.81-.115*y*y-.092*(z-1.91)*(z-1.91)+bias),sign*y,z};
        };
        for(int s:{-1,1}){
            auto v=[&](int i){return end(s*.91*rib[i].y,rib[i].z-.112);};
            auto w=[&](int i){return V{sign*9.04,sign*s*rib[i].y,rib[i].z};};
            for(int i=0;i<last;++i){
                auto a=v(i),b=v(i+1);
                V aa=end(0,a.z),bb=end(0,b.z);
                if(s<0){panel(w(i),a,b,w(i+1),i>=8?pine:mint);panel(a,aa,bb,b,pine);}
                else {panel(a,w(i),w(i+1),b,i>=8?pine:mint);panel(aa,a,b,bb,pine);}
            }
            auto front=[&](double a,double b,double h,double k,double off,P c,float finish=enamel){
                if(s<0)std::swap(a,b);
                panel(end(s*a,h,off),end(s*b,h,off),end(s*b,k,off),end(s*a,k,off),c,finish);
            };
            front(.43,1.19,1.32,1.97,.06,amber);
            front(.46,1.16,1.95,2.57,.081,{24,43,50},window);
            front(.46,1.12,2.57,3.061,.086,{49,71,83},window);
            front(.416,1.068,3.058,3.169,.091,amber);
            front(.67,1.094,1.408,1.618,.101,black);
            for(double y:{.765,1.003}){
                P bulb=sign>0?(y<.8?chrome:P{254,248,230}):P{215,59,39};
                front(y-.07,y+.07,1.449,1.57,.143,bulb,lamp);
            }
            if(near)bar(end(s*.529,1.99,.139),end(s*.891,2.516,.141),.019,rubber);
        }
        box({sign*9.824,0,2.259},{.293,.497,1.117},rubber);
        box({sign*10.11,0,2.247},{.03,.361,.986},amber);
        box({sign*9.981,0,.912},{.152,.387,.199},tyre);
        box({sign*10.192,0,.949},{.212,.22,.13},iron);
        if(near){
            // Hinges, step, dark folding seal and the window in the
            // corridor door. Leave a gap to the automatic coupler.
            box({sign*10.157,0,2.61},{.014,.253,.399},rubber);
            box({sign*10.175,0,2.62},{.011,.196,.33},glass);
            box({sign*10.152,.256,1.91},{.024,.019,.138},chrome);
            box({sign*10.16,0,1.209},{.087,.407,.038},iron);
        }
        if(near)for(int i=0;i<4;++i)
            box({sign*(9.74+.095*i),0,2.281},{.023,.528,1.102},i==0?iron:P{49,50,47});
    }
}
