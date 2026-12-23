#pragma once
// Included in namespace neighbours after the transit routes. Keep offsets
// in metres from the underlying path. Independent history is essential
// when the camera jumps back to an earlier pass.
struct Transit {
    struct Offset {
        double shift=0.,speed=0.,bank=0.;
        Offset blend(Offset b,double u)const{
            return {ease(shift,b.shift,u),ease(speed,b.speed,u),ease(bank,b.bank,u)};
        }
    };
    int route=0;
    uint32_t id=0;
    double height=0.,goal=0.,until=-1.e9;
    std::deque<Offset> history{Offset{}};
    Pose centre(const Circuit& c,const Weather& w,double t)const{
        return c.travel(w,t,id,height,distinct(id,42,46.,61.),id%2?1:-1,pick(id,43));
    }
    // Predict conflicts with other simulated flights only. If a glider
    // is turning, allow space for the whole orbit. Keep the diversion
    // while passing and ease back to the route after the crossing.
    void advance(const Circuit& c,const Weather& w,double t,const std::vector<Glider>& fleet,const Watches& watches){
        auto d=history.back();
        auto start=centre(c,w,t);
        V forward=(centre(c,w,t+.5).p-start.p).unit();
        V wing=across(forward);
        if(t>until){
            goal=0.;
            double limitTime=23.;
            auto scan=[&](const PilotTrack& pilot){
                if(!pilot.close(start.p,2500.))return;
                for(double secs=1.;secs<limitTime;secs+=1.){
                    V diff=pilot.at(t+secs)-centre(c,w,t+secs).p;
                    if(flat(diff)>(pilot.towing?305.:228.)||std::abs(diff.z)>105.)continue;
                    limitTime=secs;
                    double cross=pilot.turning?(pilot.centre()-start.p).dot(wing):diff.dot(wing);
                    goal=(cross>0.?-1.:1.)*(pilot.turning||pilot.towing?390.:275.);
                    until=t+secs+8.;
                }
            };
            scan(watches.glider);
            if(watches.tug.speed)scan(watches.tug);
            for(auto& g:fleet){
                V a=g.air.pose.p-start.p;
                if(std::abs(a.x)>2400.||std::abs(a.y)>2400.||std::abs(a.z)>112.)continue;
                Pose other=g.observe(t);
                if((other.p-start.p).dot(forward)<-60.)continue;
                for(double secs=2.;secs<limitTime;secs+=1.5){
                    V projected=neighbours::projected(other,g.tas,secs)+breeze(w)*secs;
                    V diff=projected-centre(c,w,t+secs).p;
                    if(flat(diff)>193.)continue;
                    limitTime=secs;
                    double cross=g.circling?(V{g.marker.x,g.marker.y,height}+breeze(w)*secs-
                                      centre(c,w,t+secs).p).dot(wing):diff.dot(wing);
                    double direction=cross<0.?1.:-1.;
                    if(std::abs(d.shift)>130.&&std::abs(d.shift-cross)>165.)direction=std::copysign(1.,d.shift);
                    goal=direction*(g.circling?365.:240.);
                    until=t+secs+(g.circling?9.:5.);
                }
            }
        }
        // A shallow bank and limited cross-track speed give a smooth
        // change of course rather than translating sideways in one step.
        double v=limit((goal-d.shift)*.134,16.);
        double a=limit((v-d.speed)*.48,3.4);
        d.shift+=d.speed+.5*a;d.speed+=a;
        d.bank=ease(d.bank,atan(a/9.81),.72);
        history.push_back(d);if(history.size()>130)history.pop_front();
    }
    Neighbour sample(const Circuit& c,const Weather& w,double t,double last)const{
        double index=std::clamp(history.size()-1.-(last-t),0.,double(history.size()-1));
        size_t i=size_t(index);
        Offset d=history[i].blend(history[std::min(i+1,history.size()-1)],index-i);
        auto p=centre(c,w,t);
        V velocity=(centre(c,w,t+.25).p-p.p)*4.;
        V wing=across(velocity.unit());
        p.p=p.p+wing*d.shift;
        velocity=velocity+wing*d.speed;
        p.h=bearing(velocity-breeze(w));p.bank=limit(p.bank+d.bank,.55);
        return {route%2?HighWing:LowWing,id,distinct(id,2,.96,1.07),p,bearing(velocity),flat(velocity)};
    }
};
