// Included inside neighbours, after Pose and Neighbour. These are visual
// training flights, not instructions or real aircraft. Use the published
// heights and handedness of Shoreham 02/20 and Goodwood 14/32 as a starting
// point. The circuit is curved, wind-corrected and seated on local ground.
// Solve once on a weather change, then interpolate by time even in replay.
struct Trainer {
    struct Knot {
        Pose pose;
        double run=0.,time=0.,ground=0.,course=0.,power=0.,prop=0.;
    };
    std::vector<Knot> path;
    uint32_t id=0;
    bool coast=false;
    double offset=0.,seconds=0.,direction=0.,roll=0.;
    static double ramp(double x,double width){
        // Integral of a linear transition from 0 to 1, with the knee at 0.
        if(x>=width)return x;
        if(x<=-width)return 0.;
        return sq(x+width)*(.25/width);
    }
    bool build(const Land& land,const Weather& w,bool shore,uint32_t seed,
               const airdrome::Strip* practice=nullptr){
        coast=shore;
        // The XC exercise is a low approach and go-around above a mapped
        // strip. It makes no assumption about actual circuit procedures,
        // obstacles on final, runway markings or the landing surface.
        auto site=practice?*practice:coast?airdrome::shoreham:airdrome::goodwood;
        auto width=site.length();
        double h=site.heading();
        int sign=cos(w.from-h)<0.?-1:1;
        direction=h+(sign<0?M_PI:0.);
        V fwd=ahead(direction);
        // Goodwood 14 LH, 32 RH. Shoreham left hand in both directions.
        V out=across(fwd)*double(practice?(seed%2?1:-1):coast?-1:-sign);
        V wind=breeze(w);
        if(std::abs(wind.dot(out))>6.8||w.speed>10.8||w.turbulence>.76)return false;
        id=fronts::key(shore?78:79,41,seed);
        double touch=distinct(id,18,187.,222.);
        V threshold=sign>0?V{site.x,site.y}:V{site.endX,site.endY};
        V home=threshold+fwd*touch;
        double level=land.contactHeight(home.x,home.y);
        double top=(coast?1100.:1200.)*.3048;
        roll=distinct(id,27,240.,286.);
        double wheel=coast?1.198:1.140,axle=coast?.47:.28;
        double upwind=distinct(id,39,2470.,3150.);
        double final=distinct(id,43,3390.,3810.);
        double spread=distinct(id,971,3360.,3900.);
        double turn=distinct(id,612,825.,920.);
        double away=width-touch;
        double hedge=practice||coast?0.:std::tan(10.*rad);
        path.clear();path.reserve(3200);
        auto append=[&](V p){
            Knot k;k.pose.p=p;
            if(!path.empty())k.run=path.back().run+flat(p-path.back().pose.p);
            path.push_back(k);
        };
        auto line=[&](V a,V b,double step){
            int n=int(std::ceil(flat(b-a)/step));
            for(int i=1;i<=n;i++)append(towards(a,b,double(i)/n));
        };
        auto curve=[&](V a,V b,V c,V d){
            double length=flat(b-a)+flat(c-b)+flat(d-c);
            int n=int(std::ceil(length/8.));
            for(int i=1;i<=n;i++){
                double t=double(i)/n,u=1.-t;
                append(a*(u*u*u)+b*(3.*u*u*t)+c*(3.*u*t*t)+d*(t*t*t));
            }
        };
        // Begin at the touchdown. Roll along the strip before climbing
        // away. At Goodwood turn gently at the far end of the strip.
        append(home);
        V end=home+fwd*away;
        line(home,home+fwd*(roll+146.),3.);
        line(path.back().pose.p,end,6.);
        V bend=(fwd+out*hedge).unit();
        curve(end,end+fwd*155.,end+fwd*326.+out*hedge*129.,end+fwd*490.+out*hedge*293.);
        double side=hedge*(upwind-away-197.);
        V a=home+fwd*upwind+out*side;
        line(path.back().pose.p,a,9.);
        V b=a+fwd*turn+out*turn;
        curve(a,a+bend*(turn*.54),b-out*(turn*.54),b);
        V c=home+fwd*(upwind+turn)+out*(spread-turn);
        line(b,c,9.);
        V d=home+fwd*upwind+out*spread;
        curve(c,c+out*(turn*.55),d+fwd*(turn*.55),d);
        V e=home-fwd*final+out*spread;
        line(d,e,9.);
        V g=e-fwd*turn-out*turn;
        curve(e,e-fwd*(turn*.55),g+out*(turn*.55),g);
        V base=home-fwd*(final+turn)+out*turn;
        line(g,base,8.);
        V aim=home-fwd*final;
        curve(base,base-out*(turn*.55),aim-fwd*(turn*.55),aim);
        line(aim,home-fwd*335.,8.);
        line(path.back().pose.p,home,3.);
        double full=path.back().run;
        // Convert the horizontal path to a clock. Crab on final, take
        // it out in the flare and re-establish it after rotation. The
        // airspeed schedule determines progress against the wind.
        int n=int(path.size())-1;
        auto at=[&](int i)->Knot&{return path[(i+n)%n];};
        for(int i=0;i<n;i++){
            auto& k=path[i];double s=k.run,before=full-s;
            V axis=(at(i+1).pose.p-at(i-1).pose.p).unit();
            k.course=bearing(axis);
            double inbound=fade((s-.53*full)/(.12*full));
            double v=27.+9.*fade((s-32.)/320.)+7.*fade((s-2400.)/2150.);
            v=ease(v,27.+5.*fade(before/260.)+6.*fade((before-890.)/2900.)+5.*fade((before-4300.)/2400.),inbound);
            double cross=wind.dot(across(axis));
            if(practice)v=std::max(33.,v);
            double crab=practice?1.:fade((s-roll)/170.)*fade((before-12.)/124.);
            k.ground=std::sqrt(std::max(1.,sq(v)-sq(cross)))+wind.dot(axis);
            k.pose.h=k.course+crab*std::asin(-cross/v);
            k.power=.23+.77*fade((s-9.)/95.)-.35*fade((s-3400.)/920.)-.32*fade((s-.61*full)/1400.)-.1*inbound;
            if(practice)k.power=std::max(.39,k.power);
            if(i>0)k.time=path[i-1].time+(s-path[i-1].run)*2./(k.ground+path[i-1].ground);
        }
        // Integrate prop angle so an RPM change never resets the blades.
        for(int i=1;i<n;i++){
            auto& a=path[i-1];auto& b=path[i];
            b.prop=a.prop+2.*M_PI*(b.time-a.time)*(26.+9.75*(a.power+b.power));
        }
        seconds=at(n-1).time+(full-at(n-1).run)*2./(at(n-1).ground+at(0).ground);
        offset=pick(id,184)*seconds;
        for(int i=0;i<n;i++){
            auto& k=path[i];double s=k.run,before=full-s;
            double climb=.102*ramp(s-roll-68.,68.);
            // Give the northerly approach into Goodwood enough height
            // over the rising outskirts of Lavant. Keep the original
            // flare radius and the same landing point on the grass.
            double gradient=(!coast&&sign>0)?.071:.063;
            double descent=gradient*ramp(before-59.,59.);
            double z=std::min(climb,descent);
            z-=ramp(z-top,22.);
            // Resolve the wheel contact using the slope under the main
            // gear. Blend onto the flight path rather than the fields
            // beyond either runway threshold.
            const V p=k.pose.p;
            if(!land.within(p.x,p.y))return false;
            double grounded=1.-fade((s-roll)/284.)*fade(before/177.);
            V tyres=p-fwd*axle;
            double runway=land.contactHeight(tyres.x,tyres.y);
            double surface=land.height(p.x,p.y);
            k.pose.p.z=wheel+ease(level,runway,grounded)+z;
            if(practice){
                k.pose.p.z=level+109.+.76*z;
                if(!Excursion::open(p,510.)||k.pose.p.z<surface+89.)return false;
                if(i%8==0&&Excursion::obstacle(land,p,149.)>k.pose.p.z-39.)return false;
            }
            if((s>roll+245.&&before>240.&&k.pose.p.z-surface<11.)||
               (s>away+400.&&before>touch+460.&&k.pose.p.z-surface<36.))return false;
        }
        // Bank follows change in air heading, not a deflection applied
        // after each corner. Average over about three seconds of flight.
        for(int i=0;i<n;i++){
            auto& k=at(i);
            double s=k.run,before=full-s;
            auto interval=[&](int m){double dt=at(i+m).time-at(i-m).time;return dt<0?dt+seconds:dt;};
            double turnRate=angle(at(i+9).pose.h-at(i-9).pose.h)/interval(9);
            double air=flat(ahead(k.course)*k.ground-wind);
            double bank=std::atan(turnRate*air/9.81);
            double flying=practice?1.:fade((s-roll)/110.)*fade((before-8.)/87.);
            k.pose.bank=limit(bank,.52)*flying;
            double flight=std::atan2(at(i+3).pose.p.z-at(i-3).pose.p.z,air*interval(3));
            double flare=1.-fade(before/124.);
            double gearPitch=1.-fade(s/80.);
            double rotate=fade((s-roll+52.)/52.)*(1.-fade((s-roll)/94.));
            double alpha=.036+.023*(1.-fade(before/3200.));
            k.pose.pitch=practice?limit(flight+.039,.21):limit(flight+.105*std::max(flare,gearPitch)+.085*rotate+alpha*flying,.21);
            k.pose.p.z+=axle*std::max(0.,k.pose.pitch)*(1.-flying);
        }
        path[n]=path[0];
        double last=at(n-1).prop+2.*M_PI*(seconds-at(n-1).time)*(26.+9.75*(at(n-1).power+at(0).power));
        double tail=2.*M_PI*round(last/(2.*M_PI));
        for(int i=1;i<n;i++)path[i].prop*=tail/last;
        path[n].prop=tail;path[n].run=full;path[n].time=seconds;
        return true;
    }
    Neighbour sample(double t)const{
        double u=cycle(t+offset,seconds);
        auto high=std::upper_bound(path.begin()+1,path.end()-1,u,[](double v,const Knot& b){return v<b.time;});
        const auto& a=*(high-1);const auto& b=*high;
        double x=clip((u-a.time)/(b.time-a.time));
        Neighbour instance{coast?HighWing:LowWing,id,1.,a.pose.between(b.pose,x),
          a.course+x*angle(b.course-a.course),ease(a.ground,b.ground,x)};
        instance.training=true;
        instance.power=ease(a.power,b.power,x);
        instance.prop=ease(a.prop,b.prop,x);
        return instance;
    }
};
