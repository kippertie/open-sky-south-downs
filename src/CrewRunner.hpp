#pragma once
// Included by LaunchView after TowDynamics. All contacts come from the
// live airframe and terrain so wind direction and flex change the reach.
struct WingContact{V point,normal;};
inline WingContact supportedWing(const Flight& f){
    // Start from the trailing edge, where a hand can slip underneath
    // when the tip is on the ground. Once clear the palm takes the load
    // under the main section. Same airfoil, incidence and elastic mode
    // as the rendered wing at this station.
    constexpr double station=8.736;
    const double side=f.tow.side,flex=side<0?f.flexLeft:f.flexRight;
    const double stationU=mix(.972,.531,ease(.811,.996,f.tow.raised));
    auto under=[&](double s,double u){
        double mode=Structure::shape(ship::eta(s));
        double bend=(flex-f.structure.mode)*ship::flexShape(s)+f.structure.mode*mode;
        auto rib=lak17::plan(s);
        double a=lak17::incidence(s)+.15*f.structure.twist*mode;
        double along=(.25-u)*rib.chord,depth=lak17::ordinate(u,-1.,rib.thickness,1.)*rib.chord;
        return fieldroll::point(f,lak17::quarter(s)+lak17::dx+along*cos(a)-depth*sin(a),side*s,
                   lak17::height(s)+lak17::dz+bend+along*sin(a)+depth*cos(a));
    };
    auto p=under(station,stationU);
    V r=under(station+.005,stationU)-p,b=under(station,stationU+.005)-p;
    auto n=r.cross(b).unit();
    if(n.z<0.)n=n*(-1.);
    return {p,n};
}
#include "WingStride.hpp"
struct Running {
    Frame frame{{}};
    Pose pose;
    double contact=0.,speed=0.;
};
inline Running runPose(const Flight& f,const Land& land){
    Running state;Pose& p=state.pose;
    const auto& t=f.tow;
    double age=std::max(0.,f.time-std::max(0.,t.runnerOff)),coast=std::min(1.82,age);
    double dist=t.releaseRun+t.runnerSpeed*coast*(1.-coast/3.64);
    state.speed=std::max(0.,t.runnerSpeed*(1.-coast/1.82));
    // Let the runner stay under the wing through early acceleration.
    // Move down and clear before beginning the free arm swing.
    state.contact=(1.-ease(.12,.91,t.runner))*(t.engaged()?1.:1.-ease(0.,.38,age));
    double run=ease(1.18,3.06,state.speed),walk=ease(.04,.88,state.speed);
    double sprint=ease(3.6,6.3,state.speed);
    double bend=1.-t.raised;
    if(!t.engaged())bend*=1.-ease(.09,1.06,age);
    V along=towing::forward(t.bearing),side=towing::right(t.bearing);
    // The sailplane can yaw on a crosswind roll. Follow the tip
    // to keep the runner within arm's reach of the moving wing.
    // Ease back to straight running as the wing comes clear.
    double sweep=8.736*t.side*f.right.dot(along);
    dist+=.68*std::tanh(sweep/.68)*walk*state.contact;
    V origin=t.launch+along*(dist-.518)+side*((9.295-.050*bend)*t.side);
    double offset=(V{f.x,f.y,f.z}-t.launch).dot(side);
    double drift=std::clamp(offset,-.48,.48)*state.contact;
    origin=origin+side*drift;
    origin.z=land.contactHeight(origin.x,origin.y);
    double ready=t.start>0.?ease(-.68,.85,f.time-t.start):0.;
    double angle=t.bearing-t.side*(.755-.437*ready-.228*walk+.053*bend);
    Frame b{origin,angle};state.frame=b;
    const wingstride::Path path{t.releaseRun,std::max(.01,t.runnerSpeed*.91)};
    auto progress=path.at(dist);
    const double cycle=progress.turns;
    const wingstride::FrameSample motion[2]={wingstride::sample(cycle,run),
                                             wingstride::sample(cycle+.5,run)};
    // Retarget the measured hips to this person's dimensions. Preserve
    // the existing brief squat while the tip is still on the ground.
    auto body=motion[0].m;
    p.curl=walk*(.34+.60*run);
    p.hip={body[0]*walk,-.123*bend+.46*body[1]*walk,
           .946-.496*bend+walk*(-.014-.020*run+.78*body[2])};
    for(int i=0;i<2;i++){
        const double k=i?1.:-1.;
        auto& leg=p.leg[i];
        auto m=motion[i].m;
        leg.root={.089*k,m[5]*walk,-.007+m[6]*walk};
        auto step=wingstride::foot(motion[i],path,dist,cycle+.5*i,
                                    1./progress.inverseLength,run,walk,k);
        leg.toe=step.pitch;
        leg.end=step.ankle;
        // During the run the body can turn in towards the wing. The
        // planted shoe stays parallel to the actual track over the ground.
        // Let a small amount of lateral sway move the hips over the
        // sole while it bears weight. Roll around the boot's own axis.
        double sway=.064*std::tanh(drift/.064)*(1.-ease(.0,.065,step.rise));
        V track=side*(step.ankle.x-sway)+along*step.ankle.y+(b.f-along)*step.roll;
        leg.end.x=mix(leg.end.x,track.dot(b.r),walk);
        leg.end.y=mix(leg.end.y,track.dot(b.f),walk);
        V sole=b.at(leg.end);
        leg.end.z+=land.contactHeight(sole.x,sole.y)-origin.z;
        V delta=p.hip+leg.root-leg.end;
        // As speed grows, rescale the free swing before reaching full
        // extension. Otherwise a fast airborne heel pulls the pelvis
        // down and then snaps the knee straight on the following frame.
        double rise=step.rise;
        double flight=ease(.0,.021,rise);
        double yLimit=std::sqrt(std::max(.005,.845*.845-delta.z*delta.z-delta.x*delta.x));
        double yAbs=std::abs(delta.y);
        double extra=.5*(yAbs-yLimit+std::hypot(yAbs-yLimit,.04));
        double shorten=std::copysign(extra*flight*ease(.0,.12,yAbs),delta.y);
        leg.end.y+=shorten;
        delta.y-=shorten;
        double height=std::sqrt(std::max(.001,.858*.858-delta.x*delta.x-delta.y*delta.y));
        double slack=height-delta.z;
        double radius=.042*walk;
        p.hip.z-=std::max(0.,-slack);
        if(std::abs(slack)<radius){
            double rem=radius-std::abs(slack);
            p.hip.z-=rem*rem/(4.*radius);
        }
    }
    for(int i=0;i<2;i++){
        auto& leg=p.leg[i];
        leg.root=leg.root+p.hip;
        double guide=.13+.33*bend+walk*motion[i].m[19]*.95;
        leg.joint=joint(leg.root,leg.end,.435,.426,{(i?1.:-1.)*guide,1.,.05});
    }
    // Ease off the forward lean as the runner slows clear of the wing.
    double pitch=.064+1.291*bend+walk*(.052+.085*run+.043*sprint+.64*body[4])
                 -.125*ease(.02,.72,coast)*walk;
    double lean=-.014*t.side*bend+.376*body[3]*walk;
    double spine=std::sqrt(.522*.522-lean*lean);
    p.chest=p.hip+V{lean,spine*sin(pitch),spine*cos(pitch)};
    p.neck=p.chest+V{0.,.015+.052*bend,.067-.038*bend};
    p.head=p.neck+V{0.,.033,.097};
    p.turn=-t.side*(.36*bend+.066*run+.105*sin(f.time*1.64));
    p.tilt=-.696*bend-.066*run-.032+.018*sin(f.time*1.813)-.20*body[4]*walk;
    // Before the tip has enough clearance, reach from behind the lip.
    // Then slide forward and rotate the open palm as the wing rises.
    auto support=supportedWing(f);
    auto worldGrip=support.point;
    auto height=worldGrip.z-land.contactHeight(worldGrip.x,worldGrip.y);
    auto tail=1.-ease(.039,.094,height);
    worldGrip=worldGrip-f.forward*(.10*tail);
    worldGrip.z+=std::max(0.,.049-height);
    auto palm=worldGrip-origin;
    V grip{palm.dot(b.r),palm.dot(b.f),palm.z};
    for(int i=0;i<2;++i){
        const double k=i?1.:-1.;
        bool inside=k*t.side<0.;
        Limb& a=p.arm[i];
        auto m=motion[i].m;
        a.root=p.chest+V{k*.176,.92*m[11]*walk-.033*bend,-.042+.026*bend+m[12]*walk};
        // The unladen arm follows the recorded humerus and forearm as
        // two independent rotations. Keep the elbow beyond the jacket.
        V upper=motion[i].upper(k);
        upper.x=k*std::max(.13,k*upper.x);
        upper=upper.unit();
        V lower=motion[i].lower(k);
        V free=a.root+mix({k*.064,.11,-.552},upper*.311+lower*.273,walk);
        V alongHand=mix({-k*.075,.16,-1.},lower,walk).unit();
        V upHand=V{-k,-.175,.016};
        V hint=mix({k*.52,-1.,-.88},upper,walk);
        if(inside){
            double set=ease(.0,.78,t.raised);
            V n{support.normal.dot(b.r),support.normal.dot(b.f),support.normal.z};
            V aim{mix(-.399,.61+.11*run,set)*k,.84,0.};
            aim=(aim-n*n.dot(aim)).unit();
            double lift=mix(-.31,.546-.046*t.raised-.128*run,set);
            auto hand=aim*cos(lift)+n*sin(lift);
            auto facing=n*cos(lift)-aim*sin(lift);
            // The wing rests on the palm, just forward of the wrist.
            double contact=state.contact;
            V target=grip-hand*.081-facing*.021;
            free=free+V{k*-.139,.076,-.075}*(4.*contact*(1.-contact));
            a.end=mix(free,target,contact);
            alongHand=mix(alongHand,hand,contact);
            upHand=mix(upHand,n,contact);
            // As the palm drops, guide the elbow behind the rib cage
            // before it joins the free swing. Otherwise the dropping
            // wrist can cross the pole and invert this elbow.
            V away=mix({k*.42,-1.12,-.94},{k*.48,-.27,-1.54},ease(.51,.99,contact));
            hint=mix(hint,away,ease(.01,.33,contact));
        }else{
            const auto& leg=p.leg[i];
            double brace=ease(.05,.8,bend);
            a.end=mix(free,leg.joint+V{k*.034,.053,.077},brace);
            alongHand=mix(alongHand,{-.26*k,.48,-.84},brace);
            upHand=mix(upHand,{-.28*k,-.86,-.31},brace);
            // As the runner stands, the palm leaves the knee.
            V reach=a.end-a.root;
            if(reach.dot(reach)>.581*.581)a.end=a.root+reach.unit()*.581;
        }
        a.joint=joint(a.root,a.end,.311,.273,hint);
        a.along=alongHand.unit();a.palm=upHand;
    }
    return state;
}
