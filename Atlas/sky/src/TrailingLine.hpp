#pragma once
// Inside towing. Cable dynamics after release. The coupled section uses
// the spring law at the two real fittings. After release there is no longer
// a force on the glider. Keep the moving end attached to the tug, with a
// light segmented line that can fall, blow sideways or settle on the strip.
inline double droop(double length,double tension){
    double slack=std::sqrt(.375*rope*std::max(0.,rope-length));
    return std::min(5.8,.26*length*length/(8.*(tension+23.))+slack);
}
inline void unload(Flight& f){
    auto& t=f.tow;auto& l=t.loose;
    Axis tow=aft(t),end=hook(f);
    Axis dir=(end-tow).unit();
    // Elastic stretch relaxes in the line before the prop wash bends it.
    double len=std::min(rope,(end-tow).length());
    double sag=droop(len,t.tension);
    for(int j=0;j<=Loose::count;++j){
        double v=double(j)/Loose::count;
        l.p[j]=tow+dir*(v*len)-Axis{0.,0.,4.*v*(1.-v)*sag};
        l.v[j]=t.velocity*(1.-v)+groundSpeed(f)*v;
    }
}
inline void trail(State& t,const Land& land,Axis wind,double dt){
    auto& l=t.loose;
    constexpr int count=Loose::count;
    constexpr double segment=rope/count;
    const auto prev=l.p;
    l.p[0]=aft(t);
    for(int i=1;i<=count;i++){
        // Air drag resolves normal to each segment. A little skin friction
        // and the steel rings pull the tail back. The implicit damping
        // also handles the impulse from a sudden change in the tow eye.
        Axis along=(prev[i]-prev[i-1]).unit(),air=l.v[i]-wind;
        Axis a=along*air.dot(along),b=air-a;
        double friction=(i==count?.0105:.0017)*a.length();
        Axis v=wind+a*(1./(1.+friction*dt))+b*(1./(1.+.159*b.length()*dt));
        // Damp only velocity differences along the flexible line.
        // Crossflow otherwise amplifies short waves after the dive away,
        // throwing the rings back across the canopy. A translating line
        // feels no such force. The tow eye follows the rigid tug.
        Axis before=i>1?l.v[i-1]:(l.p[0]-prev[0])*(1./dt);
        Axis after=i<count?l.v[i+1]:l.v[i];
        v=v+(before+after-l.v[i]*2.)*std::clamp(dt*30.,0.,.20);
        v.z-=gravity*dt;
        l.p[i]=prev[i]+v*dt;
    }
    const bool nearGround=t.tugGround||t.tug.z-land.height(t.tug.x,t.tug.y)<80.;
    // Unilateral constraints. The last sweep follows the line from the
    // fitting so no point can exceed the unstretched arc length.
    for(int pass=0;pass<5;++pass){
        for(int j=1;j<=count;j++){
            int i=(pass&1)?count+1-j:j;
            Axis d=l.p[i]-l.p[i-1];double r=d.length();
            if(r<=segment)continue;
            Axis adjust=d*((r-segment)/r);
            double w=(i==1||pass==4)?1.:.5;
            l.p[i]=l.p[i]-adjust*w;
            if(w<1.)l.p[i-1]=l.p[i-1]+adjust*(1.-w);
        }
    }
    for(int i=1;i<=count;i++){
        Axis& p=l.p[i];bool slide=false;
        if(nearGround){
            double floor=land.contactHeight(p.x,p.y)+.017;
            if(p.z<floor){slide=true;p.z=floor;}
        }
        auto velocity=(p-prev[i])*(1./dt);
        if(slide){
            velocity.z=std::max(0.,velocity.z);
            velocity=velocity*(1./(1.+dt*4.6));
        }
        l.v[i]=velocity*(std::min(1.,86./std::max(1.,velocity.length())));
    }
    t.lastEnd=l.p.back();
}
