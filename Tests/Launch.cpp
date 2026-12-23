#include "TowSupport.hpp"
#include "LaunchView.hpp"
#include <cassert>
#include <cstdio>
using namespace launchview;
struct Peak{
    double value=0.,t=0.;
    void see(double v,double time){
        assert(std::isfinite(v));
        if(v>value){value=v;t=time;}
    }
};
static void inspect(Land &land,Weather w,bool abort,double ballast=0.){
    auto f=start(land,w,Local);f.ballast=ballast;auto c=controls();
    auto prev=runPose(f,land);
    Peak knee,elbow,foot,wrist,head,tilt,wingFoot,toeLift,slip,slide,minFootGap;
    const auto along=towing::forward(f.tow.bearing),right=towing::right(f.tow.bearing);
    double rms=0.;int nMove=0,holds=0,flight=0;bool complete=false;
    for(int j=1;j<4300;++j){
       if(abort&&f.tow.runnerSpeed>2.50&&f.tow.engaged())disconnect(f,towing::Aborted);
       f.step(dt,c,land,w);
       auto cur=runPose(f,land);
       auto t=f.time;
       auto& p=cur.pose;
       bool isFlying=true;
       auto vel=[&](V end,V start){return (cur.frame.at(end)-prev.frame.at(start))*(1./dt);};
       head.see(vel(p.head,prev.pose.head).length(),t);
       for(int i=0;i<2;++i){
           const auto& a=p.arm[i];const auto& l=p.leg[i];
           const auto& pa=prev.pose.arm[i];const auto& pl=prev.pose.leg[i];
           knee.see(vel(l.joint,pl.joint).length(),t);
           elbow.see(vel(a.joint,pa.joint).length(),t);
           foot.see(vel(l.end,pl.end).length(),t);
           wrist.see(vel(a.end,pa.end).length(),t);
           tilt.see(std::abs(l.toe-pl.toe)/dt,t);
           auto x=cur.frame.at(l.end);
           if(cur.speed>1.){
               auto boot=wingstride::Boot::at(l.toe),prior=wingstride::Boot::at(pl.toe);
               double h=x.z-land.contactHeight(x.x,x.y)-boot.height;
               minFootGap.see(-h,t);
               if(h<.0001){
                   isFlying=false;
                   if(cur.speed>1.2){
                       auto d=vel(l.end-V{0.,boot.advance,0.},pl.end-V{0.,prior.advance,0.});
                       slip.see(std::abs(d.dot(along)),t);slide.see(std::abs(d.dot(right)),t);
                       rms+=pow(d.dot(along),2); ++nMove;
                   }
               } else toeLift.see(h,t);
           }
           assert(std::abs((l.end-l.joint).length()-.426)<.005);
           assert(std::abs((a.end-a.joint).length()-.273)<.007);
           assert(a.along.cross(a.palm).length()>.05);
       }
       if(cur.speed>3.1 && isFlying)++flight;
       if(cur.contact> .999999 && cur.speed>.5)++holds;
       if(cur.speed>0.)wingFoot.see(cur.speed,t);
       if(cur.speed==0. && t>8. && holds>0){complete=true;break;}
       prev=cur;
    }
    assert(complete && holds>92 && nMove>0);
    // Guard against an elbow pole inversion through the handoff and
    // the airborne heel pulling a fully extended knee past its reach.
    assert(elbow.value<12. && wrist.value<12. && knee.value<14. && foot.value<14.);
    assert(head.value<9. && tilt.value<24. && minFootGap.value<.001);
    assert(std::sqrt(rms/nMove)<.12);
    if(!abort)assert(flight>20);
    printf("%2d %2d %s suspended %3d support %3d, peak m/s @ s, head %.2f @ %.3f, elbow %.2f @ %.3f, wrist %.2f @ %.3f, knee %.2f @ %.3f, foot %.2f @ %.3f, pitch %.2f rad/s @ %.3f, longitudinal RMS %.3f, max %.3f @ %.3f, lateral %.3f @ %.3f, air %.3f, clip %.3f\n",
        f.tow.runway,int(f.tow.side),abort?"abort":"full",flight,holds,head.value,head.t,
        elbow.value,elbow.t,wrist.value,wrist.t,knee.value,knee.t,foot.value,foot.t,tilt.value,tilt.t,
        sqrt(rms/nMove),slip.value,slip.t,slide.value,slide.t,toeLift.value,minFootGap.value);
    fflush(stdout);
}
int main(int argc,char** argv){
    Land land;assert(argc>1&&land.load(std::string(argv[1])+"/Downs.bin"));
    for(bool stop:{false,true})for(int slot=0;slot!=4;++slot)for(double direction:{-1.,1.}){
       Weather w;w.speed=6.;w.turbulence=0.;
       w.from=airdrome::line::Plan{slot}.bearing()+direction*.24;
       w.ordinal=slot<2?100:32;
       inspect(land,w,stop);
    }
    for(double ballast:{0.,68.,145.})for(double speed:{0.,5.,10.,13.})
    for(int slot=0;slot<3;++slot)for(double direction:{-.50,.30}){
        Weather w;w.speed=speed;w.turbulence=.3;
        w.from=airdrome::line::Plan{slot}.bearing()+direction;
        w.ordinal=slot<2?100:32;
        printf("ballast %.0f wind %.0f offset %.1f ",ballast,speed,direction);
        inspect(land,w,false,ballast);
    }
    puts("All 88 launch traces passed, including 8 interrupted runs.");
}
