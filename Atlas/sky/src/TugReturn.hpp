#pragma once
// Inside towing. Once clear, the tug uses a distance-based visual circuit.
// The first part of the separation, and all of the actual aerotow, still
// use the coupled dynamics. No return motion can feed the pilot controls.
namespace recovery {
constexpr double turn=2.*M_PI,touch=542.,slope=.092,flare=56.;
inline double positive(double x){return x-turn*std::floor(x/turn);}
inline double bearing(Axis a){return std::atan2(a.x,a.y);}
inline Axis spot(const Home& h,double end,double s,double& course){
    if(s<h.a){
        course=h.course+h.first*s/h.r;
        return h.start+(right(h.course)-right(course))*(h.first*h.r);
    }
    Axis last=h.contact-forward(end)*h.join;
    if(s<h.a+h.b){
        course=h.via;
        return h.start+(right(h.course)-right(course))*(h.first*h.r)+forward(course)*(s-h.a);
    }
    if(s<h.length()){
        course=end-h.last*(h.length()-s)/h.r;
        return last+(right(end)-right(course))*(h.last*h.r);
    }
    course=end;
    return last+forward(end)*(s-h.length());
}
inline double pathHeight(const Home& h,double s){
    // Continuous flight path angle through both changes of descent rate.
    double left=h.length()-s;
    if(left<0.){
        double r=std::max(0.,h.join+left);
        return h.contact.z+slope*(r<2.*flare?r*r/(4.*flare):r-flare);
    }
    double d=std::min(300.,.29*h.length());
    double head=std::min(s,d),tail=std::max(0.,d-left);
    return h.start.z+h.gradient*s+(h.initial-h.gradient)*(head-.5*head*head/d)
        +(-slope-h.gradient)*.5*tail*tail/d;
}
inline void plan(State& t,const Land& land,double when,double lane=-65.){
    Home p{};
    p.start=t.tug;p.course=bearing(t.velocity);p.ground=horizontal(t.velocity);
    p.initial=std::clamp(t.velocity.z/std::max(15.,p.ground),-.15,.13);
    p.when=when;
    p.missed=t.home.missed+(t.home.r>0.);
    p.flap=t.home.r?t.home.flap:.30*(1.-smooth(40.,115.,t.tug.z-t.field));
    auto& site=airdrome::lasham;
    double along=t.runway==9?touch:site.length()-touch;
    p.contact={site.east(along,lane),site.north(along,lane),0.};
    p.contact.z=land.contactHeight(p.contact.x,p.contact.y)+axleHeight;
    double best=1.e30;
    // Select a tangent compatible with the release heading and space to
    // descend. Both turns can go either way. Prefer continuing the break.
    for(double join:{2160.,1820.})for(double radius:{760.,965.,615.}){
        p.r=radius;p.join=join;
        Axis intercept=p.contact-forward(t.bearing)*join;
        for(int a:{1,-1})for(int b:{1,-1}){
            p.first=a;p.last=b;
            Axis first=p.start+right(p.course)*(a*radius);
            Axis second=intercept+right(t.bearing)*(b*radius);
            Axis delta=second-first;
            double span=horizontal(delta),offset=(b-a)*radius;
            if(span<=std::abs(offset)+.1)continue;
            p.via=bearing(delta)-std::asin(offset/span);
            p.a=positive((p.via-p.course)*a)*radius;
            p.b=std::sqrt(span*span-offset*offset);
            p.c=positive((t.bearing-p.via)*b)*radius;
            double dz=p.contact.z+slope*(join-flare)-p.start.z;
            if(p.length()<1920.||dz<-.119*p.length())p.a+=turn*radius;
            double k=.5*std::min(300.,p.length()*.29);
            p.gradient=(dz-k*(p.initial-slope))/(p.length()-2.*k);
            double score=p.length()+join+std::abs(radius-760.)*.64+
                         (a==t.clearTurn?0.:594.)+(b!=a&&p.b<200.?440.:0.);
            score+=2.e5*std::max(0.,std::abs(p.gradient)-.121);
            for(double d=0.;d<p.length();d+=195.){
                double hdg;
                auto q=spot(p,t.bearing,d,hdg);
                if(!land.within(q.x,q.y)){score+=40000.;continue;}
                double h=pathHeight(p,d)-land.height(q.x,q.y);
                score+=9.*std::max(0.,std::min(d*.05,143.)-h);
            }
            if(score<best){best=score;t.home=p;}
        }
    }
}
inline void engine(State& t,double power,double rpm,double dt){
    t.power=relax(t.power,power,2.6,dt);
    t.rpm=relax(t.rpm,rpm,3.4,dt);
    t.propeller=std::fmod(t.propeller+t.rpm*dt*(turn/60.),turn);
}
inline bool advance(Flight& f,const Land& land,const Weather& w,double dt){
    auto& t=f.tow;auto& h=t.home;
    auto wind=forward(w.from)*(-w.speed);
    if(h.stopped>=0.){
        // Retain the parked aircraft, with the rope settled on the grass.
        if(f.time-h.stopped<14.){
            h.flap=std::max(0.,h.flap-.16*dt);
            engine(t,0.,f.time-h.stopped<9.?890.:0.,dt);
            trail(t,land,wind,dt);
        }else t.rpm=0.;
        return true;
    }
    if(!h.r&&t.tugGround){
        if(horizontal(t.velocity)<.024){h.stopped=f.time;t.velocity={};}
        return false;
    }
    if(f.time-t.detached<18.)return false;
    if(!h.r)plan(t,land,f.time);
    if(!h.r)return false;
    double before=h.remaining();
    // Do not roll into the player's glider if it is already on the grass
    // or turning in low ahead of us. The decision is made early on final,
    // with the line still well clear, and is part of the recorded state.
    if(before<1400.&&before>870.&&f.time>=h.scan){
        h.scan=f.time+.45;
        auto& site=airdrome::lasham;
        double lane=site.across(h.contact.x,h.contact.y);
        // A stationary ship on the parallel launch locus has a known
        // footprint. Allow 25 m beyond the two half spans. Keep the
        // larger uncertainty band for moving or airborne gliders.
        double margin=horizontal(groundSpeed(f))<.8&&f.z<land.contactHeight(f.x,f.y)+2.?39.:54.;
        auto occupies=[&](Axis p){
            double a=site.along(p.x,p.y);
            return p.z>t.field-46.&&p.z<t.field+118.&&a> -355.&&a<site.length()+355.&&
                   std::abs(site.across(p.x,p.y)-lane)<margin;
        };
        if(occupies(position(f))||occupies(position(f)+groundSpeed(f)*7.)){
            plan(t,land,f.time,-lane);
            before=h.remaining();
        }
    }
    double course;
    spot(h,t.bearing,h.travel,course);
    // Let the approach speed determine elapsed time. Follow the actual
    // crosswind crab in the air, gently align with the grass at touchdown.
    double k=smooth(185.,2760.,before);
    double airspeed=(30.9+16.1*k+.10*w.speed)/std::sqrt(ship::sigma(t.tug.z));
    double cross=wind.dot(right(course)),along=wind.dot(forward(course));
    double desired=std::sqrt(std::max(290.,airspeed*airspeed-cross*cross))+along;
    double old=h.ground;
    if(before>0.)h.ground+=dt*std::clamp((desired-old)*.77,-2.18,1.52);
    else {
        // A light initial brake application gives the nosewheel time to
        // settle. Slow progressively, then coast to a stop.
        double retard=.62+1.35*smooth(18.,87.,-before);
        h.ground=std::max(0.,old-retard*dt);
    }
    h.travel+=.5*(old+h.ground)*dt;
    double left=h.remaining();
    auto p=spot(h,t.bearing,h.travel,course);
    Axis previous=t.tug;
    double heading=course-std::asin(std::clamp(wind.dot(right(course))/airspeed,-.66,.66))*smooth(9.,145.,left);
    double lead=std::clamp(h.ground*1.5,37.,93.);
    auto headingAt=[&](double d){
        double angle=0.;
        spot(h,t.bearing,d,angle);
        return angle-std::asin(std::clamp(wind.dot(right(angle))/airspeed,-.66,.66));
    };
    double omega=wrap(headingAt(h.travel+lead)-headingAt(std::max(0.,h.travel-lead)))*
                   h.ground/(lead+std::min(lead,h.travel));
    double bank=std::clamp(std::atan(omega*airspeed/gravity),-.57,.57);
    t.bank+=std::clamp(bank-t.bank,-dt*.213,dt*.213);
    t.heading=wrap(t.heading+std::clamp(wrap(heading-t.heading),-.18*dt,.18*dt));
    t.rate=omega;
    Axis wheels=p+forward(course)*mainWheelY;
    double grounded=1.-smooth(0.,173.,left);
    double runway=grounded?land.contactHeight(wheels.x,wheels.y):h.contact.z-axleHeight;
    double surface=runway+axleHeight;
    double z=pathHeight(h,h.travel)+grounded*(surface-h.contact.z);
    double gradient=(pathHeight(h,h.travel+2.)-pathHeight(h,h.travel-2.))*.25;
    double settle=1.-smooth(6.,72.,-left);
    double tilt=0.;
    if(grounded){
        Axis nose=wheels+forward(course)*wheelBase;
        tilt=std::atan((land.contactHeight(nose.x,nose.y)-runway)/wheelBase);
        Axis axle=right(course)*(.5*wheelTrack);
        auto a=wheels-axle,b=wheels+axle;
        t.bank=grounded*std::atan((land.contactHeight(a.x,a.y)-land.contactHeight(b.x,b.y))/wheelTrack)
               +(1.-grounded)*t.bank;
    }
    double alpha=.048+.031*(1.-k);
    double aim=std::atan2(gradient*h.ground,airspeed)+alpha;
    double ease=1.-smooth(0.,flare*1.35,left);
    aim=aim*(1.-ease)+ease*(tilt+.092*settle);
    t.pitch=relax(t.pitch,std::clamp(aim,-.16,.18),3.1,dt);
    double wheelLift=-mainWheelY*std::sin(t.pitch)+(axleHeight-mainTyre)*(std::cos(t.pitch)-1.);
    p.z=z+wheelLift*grounded;
    double flap=.56*(1.-smooth(940.,2650.,left))*smooth(-191.,-113.,left);
    h.flap+=std::clamp(flap-h.flap,-.16*dt,.16*dt);
    t.tug=p;t.tugGround=left<=0.;
    t.velocity=(p-previous)*(1./dt);
    t.climb=t.velocity.z;
    if(h.ground==0.){t.velocity={};h.stopped=f.time;}
    double power=.135+.195*k+.052*std::abs(t.bank)-.071*(1.-smooth(-11.,136.,left));
    double climbPower=std::max(smooth(.001,.046,gradient),
                               h.missed?1.-smooth(11.,22.,f.time-h.when):0.);
    engine(t,power+.54*climbPower,900.+(1140.+315.*k)*smooth(-55.,355.,left)+244.*climbPower,dt);
    trail(t,land,wind,dt);
    return true;
}
} // namespace recovery
