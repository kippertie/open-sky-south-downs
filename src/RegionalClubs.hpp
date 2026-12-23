// Included within airdrome::Build. Smaller gliding strips and the two
// coastal civil airports. Parked aircraft are part of the collision survey.
    void visiting(double x,double y,double h,int id,bool high=false){
        auto start=s.world.size();
        auto t=stand(x,y,h,high?1.198:towHeight,1.17,1.1);
        if(high)tourer({s.world,t},1,fleet[id%6],id*.43);
        else robin({s.world,t},1,fleet[id%6],id*.791,0.);
        solid(t,1.07,6.81,-.64,1.);
        Frame wings=t;wings.o=t.at(0.,0.,high?.71:0.);
        solid(wings,high?10.94:8.65,1.49,-.22,.33);
        record.visitors++;
        finish(start,2840.);
    }
    void terminal(){
        // Shoreham's two-storey wings, rounded ends, stepped entrance,
        // projecting square tower and two tiers of glazed control rooms.
        double x=18467.8,y=-2830.9;
        Frame b{groundAt(x,y),-17.*pi/180.};
        auto start=s.world.size();
        Shape a{s.world,b};
        constexpr Paint stucco{228,222,198},blue{56,90,104},roof{106,106,97},rim{213,215,204};
        auto cube=[&](double x,double y,double w,double d,double z,double top,Paint c){
            a.box({x-.5*w,y-.5*d,z},{x+.5*w,y+.5*d,top},c,false);
        };
        auto enclosure=[&](double x,double y,double w,double d,double z){
            Frame q=b;q.o=b.at(x,y,0.);
            solid(q,w,d,-.54,z,0.,Contact::Building);
        };
        // The curved fronts return around the east and west stairways.
        for(double k:{-1.,1.}){
            double cx=k*22.;
            cube(k*12.7,-.06,18.6,10.32,-.8,5.95,stucco);
            cube(k*12.7,-.06,18.76,10.56,5.87,6.17,rim);
            cube(k*12.7,-.06,18.12,10.07,6.18,6.26,roof);
            cube(cx,-4.83,7.2,10.73,-.77,6.03,stucco);
            cube(cx,-4.83,7.39,11.1,5.95,6.23,rim);
            cube(cx,-4.83,6.92,10.51,6.24,6.30,roof);
            cube(k*12.47,-6.32,12.,3.2,-.78,3.29,stucco);
            cube(k*12.47,-6.32,12.41,3.4,3.29,3.46,roof);
            // Concentric strips share the same joints at the curved ends.
            auto arc=[&](double z,double h,Paint paint,double extra){
                auto p=[&](double theta,double zz){
                    return V{cx+k*(3.6+extra)*sin(theta),.5+(4.6+extra)*cos(theta),zz};
                };
                for(int j=0;j<11;j++){
                    double t=j*pi/22.,r=t+pi/22.;
                    a.face(p(t,z),p(r,z),p(r,h),p(t,h),paint,{k*sin(t),cos(t),0});
                    if(h>6.)a.tri(p(t,h),p(r,h),{cx,.5,h},roof,{0,0,1});
                }
            };
            arc(-.8,6.02,stucco,0);arc(5.89,6.22,rim,.15);
            for(double d:{1.03,3.91}){
                arc(d,d+1.42,blue,.022);arc(d-.22,d,rim,.14);
                cube(k*13.19,5.13,17.63,.108,d,d+1.42,blue);
                cube(k*13.19,5.31,17.65,.52,d-.16,d,rim);
                for(int j=0;j<13;j++)
                    cube(k*(4.53+1.43*j),5.196,j%3?.061:.135,.105,d,d+1.46,rim);
                for(int j=0;j<6;j++){
                    double q=j*pi/12.;
                    cube(cx+3.65*k*sin(q),.5+4.685*cos(q),.09,.09,d,d+1.45,rim);
                }
                cube(cx,-10.24,5.5,.12,d,d+1.42,blue);
                cube(k*12.65,d>2.?-5.27:-7.97,10.6,.14,d,d+1.42,blue);
            }
            enclosure(k*13.,-.64,19.6,12.,6.2);enclosure(cx,-4.,7.2,12.38,6.3);
        }
        // Projecting central pavilion and airside canopy.
        cube(0.,-.06,9.91,14.7,-.86,8.76,stucco);
        cube(0.,6.12,8.2,7.43,-.86,8.92,stucco);
        cube(0.,6.12,8.45,7.77,8.74,9.03,rim);
        for(double dir:{1.,-1.}){
            double end=dir>0?9.91:-7.46;
            cube(0.,end,5.8,.19,-.42,2.86,blue);
            cube(0.,end+.78*dir,10.03,2.52,2.77,3.,rim);
            for(double k:{-1.,1.}){
                cube(k*3.71,end+1.53*dir,.28,.28,-.54,2.85,stucco);
                cube(k*2.98,end,1.62,.21,4.23,5.69,blue);
                cube(k*2.98,end,1.62,.21,6.57,7.99,blue);
                cube(k*.75,end+.162*dir,.085,.078,0.,2.71,rim);
            }
            cube(0.,end,.99,.19,3.45,8.17,blue);
        }
        cube(0.,-.96,10.2,13.2,8.72,8.92,rim);
        cube(0.,-.96,9.9,12.82,8.94,9.01,roof);
        for(int i=0;i<2;i++){
            double z=9.03+1.91*i,w=6.42-i,d=5.62-i*.61;
            cube(0.,5.72,w,d,z,z+1.67,i?glass:blue);
            cube(0.,5.72,w+.6,d+.66,z+1.67,z+1.92,rim);
            for(double k:{-1.,1.})for(int j=-2;j<=2;j++){
                cube(w*k*.5,5.72+d*j*.25,.116,.102,z,z+1.68,stucco);
                cube(w*j*.25,5.72+d*k*.5,.104,.087,z,z+1.68,stucco);
            }
        }
        for(double k:{-1.,1.})a.beam({k*3.9,4.1,8.96},{k*3.9,4.1,15.6},.067,.032,ink,5);
        enclosure(0.,1.32,9.86,17.57,9.02);enclosure(0.,5.72,6.8,5.81,12.86);
        finish(start,8750.f);
        record.buildings++;
    }

    void outstations(){
        // LEC. Sit outside both the tarmac and grass winch-free lanes.
        auto lec=[&](double u,double v){return V{bognor.east(u,v),bognor.north(u,v),0.};};
        double axis=bognor.heading();
        V p=lec(121.,-61.);
        station(p.x,p.y,axis,412);
        p=lec(102.,-54.);windsock(p.x,p.y,4.9);
        p=lec(154.,-71.);rack(p.x,p.y,pi/2.-axis,9,3.31,421,.78);
        for(int i=0;i<3;i++){
            p=lec(147.+23.7*i,-54.2);
            parked(p.x,p.y,axis+.07*(i-1),5+i);
        }
        p=lec(233.,-54.);parked(p.x,p.y,axis+.53,3,true);
        p=lec(132.,-59.);car(p.x,p.y,axis,8);
        // Kestrel. Show only the civil club activity beside the shared runway.
        station(-28688,40721,1.62,201);
        windsock(-28788.,40676.,5.8);
        rack(-28757,40656,-.031,23,3.78,111,.81);
        rack(-28629,40663,-.031,11,3.75,84,.69);
        for(int j=0;j<5;j++)parked(-28649.+22.6*j,40697.-j*.72,3.02+.07*j,j+14);
        parked(-28714,40695,1.53,3,true);
        car(-28698,40717,1.53,3);car(-28712,40718,1.56,4);
        // Goodwood: grass triangle, club and flying school along the inside
        // of the circuit. Lidar roof rectangles split at individual ridges.
        for(auto shed:std::initializer_list<Shed>{
            {-14223.,-821.,58.9,14.4,-79.9,4.3,0,58},
            {-14256.5,-745.5,14.5,12.2,-78.7,2.9,2,59},
            {-14271.,-687.2,31.7,31.6,-80.5,8.8,1,60},
            {-14279.4,-608.,44.,39.1,-86.7,5.8,1,61},
            {-14281.9,-562.6,44.,39.1,-86.7,5.8,1,62},
            {-14257.9,-501.1,56.7,52.8,183.9,9.3,3,63},
            {-14261.,-458.2,56.7,27.4,184.1,10.,1,64}})building(shed);
        for(int j=0;j<7;j++)visiting(-14326.+j*.73,-510.-j*15.4,4.89+sin(j)*.12,j+1,j%3!=0);
        for(int j=0;j<5;j++)visiting(-14362.-j*1.71,-554.-j*16.1,1.31+sin(j+2)*.11,j+2,j%4==0);
        windsock(-14319.,-695.,6.4);windsock(-15015.,-640.,5.6);
        for(int j=0;j<4;j++)clubMember(-14286.-j*1.97,-745.+sin(j*4.),4.1+j*.41,j+12);
        // Shoreham. Long south row with the terminal standing forward.
        for(auto shed:std::initializer_list<Shed>{
            {18025.9,-3025.4,50.3,22.1,197.4,7.5,3,65},
            {18089.6,-2999.9,45.7,32.6,196.4,7.9,1,66},
            {18158.6,-2961.6,35.9,28.5,287.1,8.2,1,67},
            {18190.3,-2934.4,29.3,61.4,196.3,6.8,1,68},
            {18228.8,-2923.,27.8,61.5,197.4,6.7,1,69},
            {18255.3,-2902.6,25.5,37.6,195.9,7.7,1,70},
            {18286.9,-2895.,30.7,41.9,196.7,7.7,3,71},
            {18340.9,-2891.5,65.1,65.1,196.9,9.3,1,72},
            {18409.7,-2877.6,65.7,46.8,196.8,12.3,3,73},
            {18557.6,-2823.3,72.7,64.5,192.3,8.2,1,74}})building(shed);
        terminal();
        for(int j=0;j<8;j++)visiting(18306.+15.94*j,-2844.+4.79*j,6.03+sin(j)*.11,2+j,j%4<2);
        for(int j:{0,1,3,5,6})visiting(18464.+16.22*j,-2784.+5.07*j,2.67+sin(j)*.16,12+j,j%3==1);
        windsock(18125.,-2843.,6.2);windsock(18397.,-2598.,6.2);
        for(int j=0;j<3;j++){
            clubMember(18452.+1.18*j,-2820.+cos(j)+.92*j,.21+2.32*j,j+28);
            clubMember(18479.+.93*j,-2812.+.83*sin(j*6.9),2.91-1.82*j,j+47);
        }
    }
