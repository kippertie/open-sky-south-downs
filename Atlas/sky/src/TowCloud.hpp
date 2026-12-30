#pragma once
// Within namespace towing. Look at live lower clouds along the near leg.
// The pilot sees estimated local bases, never the future weather state.
// A cap limits requested climb only. No clipping to an invisible plane.
inline void checkRoute(Flight& f,const Land& land,const Weather& w,Axis wind,double dt){
    auto& t=f.tow;
    if(!t.engaged()||t.tugGround||t.tug.z-t.field<55.)return;
    t.liftTime=std::clamp(t.liftTime+(f.airLift>.80?1.:-2.)*dt,0.,3.);
    if(!w.day)return;
    if(f.time>=t.baseCheck){
        t.baseCheck=f.time+1.55;
        soaring::Field cloud;
        soaring::lowerClouds(land,w,f.time,t.tug.x,t.tug.y,2260.,cloud);
        double base=1.e6;t.imminent=false;
        Axis speed=t.velocity-wind*.73;
        for(const auto& c:cloud){
            if(c.water<.054||c.depth<25.||c.base>t.field+t.planned()+130.||
               c.rx<5.||c.ry<5.)continue;
            // Project forward through the moving cloud footprint. Include
            // the towed aircraft and a wider corridor on turning legs.
            double plus=std::min(245.,90.+std::abs(t.rate)*1640.);
            double rx=1./(c.rx+plus),ry=1./(c.ry+plus);
            double u=(t.tug.x-c.x)*rx,v=(t.tug.y-c.y)*ry;
            double dx=speed.x*rx,dy=speed.y*ry;
            double rate=std::max(.000001,dx*dx+dy*dy);
            double ahead=-(u*dx+v*dy)/rate;
            u+=dx*ahead;v+=dy*ahead;
            double d=1.-u*u-v*v;
            if(d<=0.)continue;
            double half=std::sqrt(d/rate),entry=ahead-half;
            if(ahead+half< -2.||entry>46.)continue;
            // A distant cloud can be approached in a shallow descent.
            // Reassess the time to its near edge on each scan as we turn.
            base=std::min(base,c.base+std::clamp((entry-5.)*1.05,0.,43.));
            if(entry<10.&&c.base<t.tug.z+45.)t.imminent=true;
        }
        // Let the combination climb again gradually when clear. The lower
        // bound prevents following a mist bank into the local terrain.
        double cap=std::max(t.field+251.,base-89.);
        t.under=std::min({t.under+17.,cap,t.field+t.planned()});
    }
    double height=t.tug.z-t.field;
    bool low=t.heightLimit()<t.planned()-34.&&height>=t.heightLimit()-32.;
    t.lowered=std::clamp(t.lowered+(low?1.:-2.)*dt,0.,120.);
    if(t.signal>=0.||!low||height<220.)return;
    // Keep a local release close to Lasham. A southbound tow can pass
    // under isolated cloud and resume climbing across a gap in the layer.
    if((t.imminent&&t.lowered>.25)||(t.tug.z>t.under+79.&&t.lowered>2.)||
       (t.destination==Local&&(t.lowered>=59.||(t.liftTime>1.3&&wind.z>.62)))||
       (t.destination==Downs&&((t.heightLimit()<455.&&t.lowered>60.)||
                                (t.tug.y<=t.aim.y+5.&&height<660.)))){
        t.shortTow=true;t.found=t.liftTime>1.3;
        t.signal=f.time;
    }
}
