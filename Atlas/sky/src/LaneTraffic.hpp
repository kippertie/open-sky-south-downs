#pragma once
#include "TrafficFlow.hpp"
#include <vector>
namespace county::flow {
// Clearance envelopes in metres around the axle reference. A semi has a
// short nose but the next driver's stopping place is behind the trailer.
struct Clearance {
    double front,rear,half;
    static Clearance body(Model m){
        switch(m){
          case Semi:return {3.09,13.61,1.27};
          case Coach:return {6.23,6.23,1.28};
          case ServiceBus:return {5.71,5.71,1.28};
          case DoubleDecker:return {5.52,5.52,1.28};
          case Rigid:return {4.69,4.69,1.28};
          case Delivery:return {3.75,3.75,1.16};
          case Ambulance:return {3.49,3.49,1.12};
          case Pump:return {4.14,4.14,1.26};
          case Van:return {3.12,3.52,1.09};
          case Motorcycle:return {1.24,1.24,.49};
          case Pickup:return {2.81,2.98,1.06};
          default:return {2.62,2.79,1.0};
        }
    }
};
// Service a stream in departure order using travelled distance, so it
// compresses at a bend and loosens on leaving it. The soft minimum of two
// increasing distances is increasing too. A few forward slots are sampled
// past the road end to avoid an abrupt release when a long trailer leaves.
struct Following {
    double room=1.e20,pace=0.;
    bool advance(Model m,double& metres,double& speed){
        auto body=Clearance::body(m);
        double head=room-(body.front+2.68),excess=metres-head;
        constexpr double ease=2.8;
        if(excess>=ease){metres=head;speed=pace;}
        else if(excess>-ease){
            double t=(excess+ease)/(2.*ease);
            metres-=ease*t*t;
            speed+=t*(pace-speed);
        }
        pace=speed;
        room=metres-body.rear;
        return excess>-ease;
    }
};
// An unsigned lane can be only a single strip of tarmac. Keep to its
// middle when alone. Vehicles meeting each other pull to the left over
// the approach, hold as they pass and ease back onto the running strip.
// The neighbourhood is rebuilt per route. A replay has no driver history.
struct Meeting {
    Axis p,f;
    double distance,offset,fade;
    uint32_t id;
    Actor actor;
    double give=0.;
    void offer(Meeting& b){
        double delta=std::abs(distance-b.distance);
        double close=actor.speed+b.actor.speed;
        if(delta>21.+2.9*close||f.dot(b.f)>-.48)return;
        auto a0=Clearance::body(actor.model),b0=Clearance::body(b.actor.model);
        double clear=std::max(a0.front+b0.front,a0.rear+b0.rear)+2.6;
        double u=std::clamp(1.-(delta-clear)/std::max(22.,2.64*close),0.,1.);
        double t=u*u*(3.-2.*u);
        double allowance=.21+std::min(.18,.09*(2.+2.*f.dot(b.f)));
        double shortage=a0.half+b0.half+allowance*2.-offset-b.offset;
        if(shortage<=0.)return;
        double aShare=std::clamp(a0.half+allowance-offset,0.,shortage);
        double byFade=std::min({1.,fade*2.9,b.fade*2.9});
        give=std::max(give,aShare*t*byFade);
        b.give=std::max(b.give,(shortage-aShare)*t*byFade);
    }
};
}

