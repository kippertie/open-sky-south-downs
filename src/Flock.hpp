#pragma once
// Included only from Life.cpp. One lift probe per loose flock. A straggler
// more than 90 metres from the leader samples the air for itself.
void Life::placeFlocks(const Land& land,const Weather& wind) {
    auto random=[](uint32_t i){
        i^=i>>16;i*=0x7feb352du;i^=i>>15;i*=0x846ca68bu;i^=i>>16;
        return i/4294967296.;
    };
    // Seek exposed slopes in strips across the actual map. The steeper
    // downwind gradient favours a windward shoulder over a wooded hollow.
    double wx=-std::sin(wind.from),wy=-std::cos(wind.from);
    int index=original;
    constexpr int counts[]={5,3,2,6,1,7,3,2,5,4,4,6};
    for(int j=0;j<36;j++){
        unsigned seed=(j+1)*8011u;
        int count=counts[j%12],leader=index;
        bool high=j>=29;
        double centre=j<21?(j+.54)*1110.:j<29?9470+612.*(j-21):2680+2910.*(j-29);
        double x=centre,y=4450,score=-1e6;
        for(int k=0;k<72;k++){
            double X=centre+(random(seed+k*2)-.5)*(j<21?760.:440.);
            double Y=high?4900.+2100.*random(seed+1+k*2):
                     j<21?1700.+4090.*random(seed+1+k*2):
                     4310.-.177*std::max(0.,X-10900)+510.*(random(seed+1+k*2)-.5);
            double z=land.flowHeight(X,Y);
            double slope=land.flowHeight(X+wx*108,Y+wy*108)-land.flowHeight(X-wx*150,Y-wy*150);
            double open=land.cover(X,Y,0);
            double value=high?.18*z-2.1*open+random(seed+161+k)*25:
                        .27*z+slope*std::clamp(wind.speed*.14,.15,1.)-.52*open;
            if(value>score){x=X;y=Y;score=value;}
        }
        double altitude=land.height(x,y)+(high?130.+random(seed+370)*130.:54.+random(seed+370)*67.);
        double direction=random(seed+372)*tau;
        int species=count<=2?1:(random(seed+411)<.44?2:0);
        double handedness=random(seed+381)>.5?1.:-1.;
        for(int k=0;k<count;k++){
            double theta=direction+2.39996*k;
            double radius=k?11.+7.2*k:0.;
            double px=x+std::cos(theta)*radius,py=y+std::sin(theta)*radius;
            double z=std::max(altitude+10.*std::cos(theta),land.height(px,py)+land.cover(px,py,0)+15.);
            homes[index++-original]={px,py,z,direction+.45*std::sin(theta),handedness,leader,species};
        }
    }
    // A local survey of the scarp. Centres follow terrain shoulders at a
    // range of scales. All sampling is in map space before the first tick.
    // A kilometre-scale pass across the map, a denser survey of the
    // high Chanctonbury spur and two more dispersed altitude bands.
    // Scale the upper sky at release with available sunlight.
    double warm=wind.day?std::clamp((soaring::sunlight(wind.ordinal,wind.epoch).z-.08)/.61,0.,1.):0.;
    constexpr int sizes[]={6,4,2,3,1,7,4,5,1,3,6,2};
    constexpr auto total=[](const int (&groups)[12]){
        int n=0;for(int count:groups)n+=count;return n;
    };
    static_assert(original+3*total(counts)==oldFlocks);
    static_assert(oldFlocks+5*total(sizes)+8*2==birds);
    for(int j=0;j<68;j++){
        bool search=j>=48&&j<56,aloft=j>=36&&j<56,shoulder=j>=56;
        int leader=index,count=search?2:sizes[j%12];
        unsigned seed=37409u+811u*j;
        auto rand=[&](int n){return random(seed+unsigned(n));};
        double centre=j<24?(j+.22+.54*rand(209))*1000.:
                      j<36?10200.+(j-24+.74*rand(209))*235.:
                      j<48?8650.+(j-36+.63*rand(209))*660.:
                      search?3280.+(j-48+.42*rand(209))*2330.:
                      8160.+(j-56+.68*rand(209))*740.;
        // Search for an exposed break in slope in the direction of flow.
        // Average over a wider footprint than an individual stand of trees.
        double x=centre,y=0,h=0,score=-1e7;
        for(int k=0;k<120;k++){
            double X=centre+(j>=24&&j<36?120.:320.)*(rand(k*2+290)-.5);
            double Y=1600.+k*39.;
            double z=land.flowHeight(X,Y);
            double edge=land.flowHeight(X+wx*107.,Y+wy*107.)-land.flowHeight(X-wx*134.,Y-wy*134.);
            double q=z+.84*edge-.27*land.cover(X,Y,0)+rand(551+k)*8.;
            if(q>score){score=q;x=X;y=Y;h=z;}
        }
        double nx=land.flowHeight(x-87,y)-land.flowHeight(x+87,y);
        double ny=land.flowHeight(x,y-87)-land.flowHeight(x,y+87);
        double angle=std::atan2(ny,-nx);
        double facing=rand(270)<.5?-1.:1.;
        int species=search?(j%3==0?1:j%3==1?3:2):
            count==1?(j%24==4?3:1):count==2?4:count==3?2:count==7?5:rand(272)>.51?0:2;
        double reach=aloft?380.+rand(200)*310.:133.+rand(200)*137.;
        double z;
        if(aloft){
            // Dispersed transiting gulls and larger soaring birds on high,
            // broad beats above the upwind side of the hill. Cloudless
            // ridge days generally keep them closer to the scarp.
            double dz=115.+rand(10)*156.+warm*(220.+54.*rand(10));
            // In a developed mixed layer, parties of three can be ravens
            // riding high in the breeze. Keep the larger gull skeins pale.
            if(count==3&&warm>.4)species=4;
            if(!search)dz+=warm*(32.-28.*rand(10));
            if(species==5)species=2;
            z=h+dz;
            double offset=std::min(dz,284.)*(.56+.82*rand(25));
            if(count==1)offset*=.64-.21*warm; // hunters over the crest
            if(count>=3)offset+=44.*warm; // transiting in front of the hill
            x-=wx*offset;y-=wy*offset;
            if(search&&warm>.22){
                // A few pairs have found rising air before the start. Choose
                // from several actual wind probes. No thermal list, forward
                // query, route, aircraft or camera information is available.
                double bx=x,by=y,bz=z,best=-1e6;
                for(int k=0;k<132;k++){
                    double X=x+2680.*(rand(260+3*k)-.5),Y=y+3100.*(rand(261+3*k)-.5);
                    double Z=h+256.+rand(262+3*k)*234.;
                    double w=wind.sample(land,X,Y,Z,0.).z;
                    if(w>best){bx=X;by=Y;bz=Z;best=w;}
                }
                if(best>.85){x=bx;y=by;z=bz;}
            }
        }else{
            // The stronger band is farther upwind above the hill. These
            // longer traverses use open air in front of the wooded lip.
            double off=shoulder?318.+rand(2701)*191.:rand(2701)*95.+18.;
            x-=off*wx;y-=off*wy;
            z=h+(shoulder?89.+rand(226)*54.:19.+rand(226)*(j<24?94.:46.));
            if(shoulder)reach*=1.6;
        }
        double direction=angle+(rand(221)>.5?0.:tau*.5);
        // High cruising birds take opposing beats along the hill.
        if(aloft&&!search&&j%2==0)direction+=tau*.5;
        for(int k=0;k<count;k++){
            double theta=2.39996*k+direction;
            double radius=k?5.+k*(aloft?8.:4.):0.;
            double X=x+std::cos(theta)*radius,Y=y+std::sin(theta)*radius;
            double Z=std::max(z+5.*std::sin(theta),land.height(X,Y)+land.cover(X,Y,0.)+11.);
            homes[index++-original]={X,Y,Z,direction+.42*std::sin(theta),facing,
                                    leader,species,search?3:aloft?2:1,angle,reach};
        }
    }
}

void Life::advanceFlocks(Flock& next,const Flock* prev,const Land& land,const Weather& wind,double t,double dt)const{
    Wind flow;
    for(int i=original;i<birds;i++){
        const auto& a=homes[i-original];
        auto& b=next[i];
        bool leader=i==a.leader;
        if(prev)b=(*prev)[i];else b={a.x,a.y,a.z,a.heading,.08*a.direction,0,0,0,0};
        const auto& pivot=prev?(*prev)[a.leader]:next[a.leader];
        double dx=pivot.x-b.x,dy=pivot.y-b.y;
        double r=std::hypot(dx,dy);
        if(leader)flow=wind.sample(land,b.x,b.y,b.z,t-dt);
        Wind w=flow;
        if(!leader&&r>90.){
            auto air=wind.sample(land,b.x,b.y,b.z,t-dt);
            double u=std::clamp((r-90.)/45.,0.,1.);
            w.x+=(air.x-w.x)*u;w.y+=(air.y-w.y)*u;w.z+=(air.z-w.z)*u;
        }
        // Integrate net energy over several wing beats. Hold a bank when
        // the air pays for a circle, relax into a search as it weakens.
        b.lift+=(w.z-b.lift)*dt*.83;
        constexpr double sinkRates[]={1.09,.76,.88,.66,.94,1.14};
        double sink=sinkRates[a.species];
        double circling=std::clamp((b.lift+.08-sink)*1.37,0.,1.);
        constexpr double speeds[]={13.7,12.75,12.75,12.2,13.9,12.6};
        double speed=speeds[a.species]-1.64*circling+.85*std::sin(.4*t+i*4.1);
        speed=std::max(speed,.98*std::hypot(w.x,w.y)+2.);
        double hx=a.x-b.x,hy=a.y-b.y;
        double reach=std::hypot(hx,hy);
        double home=std::clamp((reach-95.-135.*circling)/115.,0.,1.);
        auto steer=[&](double x,double y){
            return .84*std::tanh(1.6*std::remainder(std::atan2(x,y)-b.heading,tau));
        };
        double bank=.32*std::sin(t*.49+.91*i)+.094*std::cos(t*1.67+1.46*i);
        bank+=(a.direction*(.49+.091*std::cos(.55*t+2.7*i))-bank)*circling;
        if(a.flight){
            // Fly an elongated beat along the contour, crabbing against
            // drift. The change of bank at a shoulder takes several seconds.
            // Birds in a climb hold their turns and drift with the air.
            double ux=std::sin(a.bearing),uy=std::cos(a.bearing);
            double position=-(hx*ux+hy*uy),lateral=hx*uy-hy*ux;
            double course=std::cos(b.heading-a.bearing);
            double hand=std::abs(position)>a.reach*.94?(position>0?-1.:1.):(course>0?1.:-1.);
            double arc=std::clamp((std::abs(position)/a.reach-.74)*4.,0.,1.);
            double turnIn=std::clamp(12.*std::sin(.14*t+i*2.1)+lateral,-69.,69.);
            // Aim upwind through the reversal. A smaller correction on a
            // crossing leg leaves comfortable spacing between passing birds.
            double intercept=hand*65.;
            double lead=steer(ux*intercept+uy*turnIn-w.x*(4.+arc),
                              uy*intercept-ux*turnIn-w.y*(4.+arc));
            double patrol=a.flight==1?.71:.59;
            if(a.flight==1)circling*=.39;
            double roll=lead*patrol+(.29+.10*std::sin(.32*t+i))*std::sin(.52*t+1.73*i);
            // Corvids roll unusually steeply in a gust, then unload.
            if(a.species==4||a.species==5)
                roll+=std::clamp(w.z-.92,0.,1.)*.45*std::sin(1.25*t+2.48*i);
            // A short running comparison of measured rise serves as a
            // centring cue. Tighten on the weakening side of the circle.
            double adjust=std::clamp((b.lift-w.z)*.16,-.19,.26);
            bank=roll+(a.direction*(.50+adjust+.09*std::cos(.55*t+2.7*i))-roll)*circling;
            double leash=a.reach*(1.25+(a.flight==1?.30:2.8)*circling);
            home=std::clamp((reach-leash)/180.,0.,1.);
        }
        if(!leader){
            // Share a general heading and close gaps while allowing a
            // separate bank and flapping phase for each bird.
            double close=std::clamp((r-18.)/42.,0.,1.);
            double match=std::clamp(pivot.bank+.48*std::sin(pivot.heading-b.heading),-.74,.74);
            bank+=(match-bank)*.48;
            bank+=(steer(dx+18.*std::sin(pivot.heading),dy+18.*std::cos(pivot.heading))-bank)*close;
            speed+=.98*close;
            if(prev){
                double ax=0,ay=0;
                for(int k=a.leader;k<birds&&homes[k-original].leader==a.leader;k++){
                    if(k==i)continue;
                    const auto& q=(*prev)[k];
                    double x=b.x-q.x,y=b.y-q.y,z=b.z-q.z,d=x*x+y*y+z*z;
                    if(d>81.)continue;
                    double u=(1.-d/81.)/std::sqrt(.1+d);
                    ax+=x*u;ay+=y*u;
                }
                bank+=.57*(ax*std::cos(b.heading)-ay*std::sin(b.heading));
            }
        }
        bank+=(steer(hx-w.x*6.,hy-w.y*6.)-bank)*home;
        b.bank+=dt*2.65*(std::clamp(bank,-.89,.89)-b.bank);
        b.heading+=dt*9.81*std::tan(b.bank)/speed;
        double vx=w.x+speed*std::sin(b.heading),vy=w.y+speed*std::cos(b.heading);
        // High cruising groups have room to glide down into lift rather
        // than flapping continually in an attempt to hold a fixed level.
        double low=a.z-(a.flight>=2?173.:18.);
        for(double ahead:{0.,1.1,2.5}){
            double x=b.x+vx*ahead,y=b.y+vy*ahead;
            low=std::max(low,land.height(x,y)+land.cover(x,y,0)+15.);
        }
        double flap=std::clamp((low-b.z)*.17+.36-.54*w.z,0.,1.);
        b.power+=dt*2.7*(flap-b.power);
        double rise=a.flight>=2?std::max(115.,1000.-a.z):a.flight==1?52.:a.species?125.:68.;
        double pull=std::max(0.,b.z-a.z-rise);
        double climb=w.z-sink-.52*b.bank*b.bank+3.42*b.power-pull*.15;
        b.climb+=dt*2.23*(climb-b.climb);
        b.x+=vx*dt;b.y+=vy*dt;
        b.z=std::max(land.height(b.x,b.y)+land.cover(b.x,b.y,0)+3.,b.z+dt*b.climb);
        b.vertical=w.z;
    }
}
