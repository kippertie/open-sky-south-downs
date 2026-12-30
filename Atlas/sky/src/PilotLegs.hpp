#pragma once
// Rudder bellcrank, shoe, and a two-link leg in the sagittal plane.
// A shoe rolls against the tread rather than being welded to the arm.
// Both tread contact and the two segment lengths are exact constraints.
// A textured vertex retains its two atlas coordinates for the CPU path.
// Three 8-bit normal components fit exactly in the third float.
namespace pilot {
inline float storeNormal(P n){
    auto pack=[](double x){return unsigned(std::clamp(x*127.5+128.,0.,255.));};
    return float(pack(n.x)|(pack(n.y)<<8)|(pack(n.z)<<16));
}
inline P readNormal(float code){
    auto i=uint32_t(code);
    return {double(i&255u)/127.5-1.,double((i>>8)&255u)/127.5-1.,double(i>>16)/127.5-1.};
}
}
constexpr P pedalAxis{0,.958,-.645},tread{0,.963,-.491};
constexpr P hip{0,.022,-.516},patella{0,.469,-.324},ankle{0,.838,-.558};
inline double legSide(Joint j){
    return j==leftPedal||j==leftShoe||j==leftThigh||j==leftShin?-1:1;
}
inline bool isDenim(Joint j){return j==leftThigh||j==rightThigh||j==leftShin||j==rightShin;}
inline Rigid bend(P from,P to,double radians){
    Rigid r;
    r.y={0,cos(radians),sin(radians)};r.z={0,-r.y.z,r.y.y};
    r.offset=to-r.vector(from);
    return r;
}
struct LegPose {
    Rigid pedal,shoe,thigh,calf;
    P normal(P n,double y)const{
        double t=std::clamp((y-.394)/.15,0.,1.);
        P a=thigh.vector(n),b=calf.vector(n);
        return a+(b-a)*(t*t*(3.-2.*t));
    }
    P cloth(P p)const{
        auto smooth=[](double u){
            u=std::clamp(u,0.,1.);return u*u*(3.-2.*u);
        };
        if(p.y<=.117)return p; // seat webbing stays fixed
        if(p.y<.394)return p+(thigh.pointAt(p)-p)*smooth((p.y-.117)/.132);
        if(p.y>.756){
            P c=calf.pointAt(p);
            return c+(shoe.pointAt(p)-c)*smooth((p.y-.756)/.084);
        }
        P k=thigh.pointAt(p);
        P q=k+(calf.pointAt(p)-k)*smooth((p.y-.394)/.15);
        // A trouser leg brushes the lower arch of the panel when tucked
        // in to let the hand reach the gear. Compress only the soft tissue
        // of the upper shin while the patella stays on the exact IK arc.
        if(q.y>.511&&q.y<.708){
            const double x=std::abs(q.x);
            double d=q.z+.340;
            double lip=std::clamp(.057+d*(d<0?.04:.90),.049,.137);
            double over=lip+.004-x;
            if(over>-.014){
                double soft=.5*(over+std::sqrt(over*over+.000009));
                double press=soft*smooth((q.y-.511)/.038)*smooth((.708-q.y)/.063)
                                    *smooth((over+.014)/.014);
                double across=.90-.26*smooth((d+.003)/.017);
                q.x+=std::copysign(press*across,q.x);
                q.z-=press*(1.-across);
            }
        }
        return q;
    }
};
inline LegPose legPose(double side,double rudder,double lateral=0){
    LegPose r;
    double a=-.256*side*std::clamp(rudder,-1.,1.);
    r.pedal=bend(pedalAxis,pedalAxis,a);
    P contact=tread-Y*.013;
    r.shoe=bend(contact,r.pedal.pointAt(contact),a*.42);
    P foot=r.shoe.pointAt(ankle),line=foot-hip;
    P u=patella-hip,v=ankle-patella;
    double distance=line.length(),along=(u.dot(u)-v.dot(v)+line.dot(line))/(2.*distance);
    P knee=hip+line.unit()*along+X.cross(line.unit())*sqrt(std::max(0.,u.dot(u)-along*along));
    auto slope=[](P q){return atan2(q.z,q.y);};
    r.thigh=bend(hip,hip,slope(knee-hip)-slope(u));
    r.calf=bend(patella,knee,slope(foot-knee)-slope(v));
    if(std::abs(lateral)>.00001){
        // Abduct the entire bent leg about the line through the hip
        // and ankle, preserving the tread contact and both bone lengths.
        P axis=line.unit(),origin=hip+X*(side*.108);
        double angle=asin(std::clamp(lateral/std::max(.05,axis.cross(knee-hip).x),-.31,.31));
        double cs=cos(angle),sn=sin(angle);
        auto rotate=[&](P p){return p*cs+axis.cross(p)*sn+axis*((1.-cs)*p.dot(axis));};
        for(auto b:{&r.thigh,&r.calf}){
            b->offset=origin+rotate(b->offset-origin);
            b->x=rotate(b->x);b->y=rotate(b->y);b->z=rotate(b->z);
        }
    }
    return r;
}
inline void pedalBase(Part& p){
    P dark=rgb(0x34373a);
    p.rod(pedalAxis-X*.157,pedalAxis+X*.157,.0105,steel*.61,14);
    p.rod(pedalAxis-Y*.25+Z*.005,pedalAxis+Y*.134+Z*.005,.010,steel,14);
    p.rod(pedalAxis-Y*.102+Z*.005,pedalAxis+Y*.075+Z*.005,.015,dark,14);
    p.rod(pedalAxis-Y*.101+Z*.005,pedalAxis-Y*.084+Z*.005,.0155,alloy,14);
    p.rod(pedalAxis-Y*.271+Z*.005,pedalAxis-Y*.250+Z*.005,.014,seal,12);
    p.rod(pedalAxis+Y*.056+Z*.005,pedalAxis+Y*.069+Z*.005,.016,steel*.82,14);
    for(int s:{-1,1}){
        P x=X*s;
        p.rod(pedalAxis+x*.022,pedalAxis+x*.044,.016,dark,12);
        p.rod(pedalAxis+x*.141,pedalAxis+x*.16,.014,nylon,12);
        p.rod(pedalAxis+x*.152,pedalAxis+x*.157,.012,steel,12);
    }
}
inline void pedal(Part& p){
    P x=X*legSide(p.joint),powder=rgb(0x272930);
    P end=tread+x*.158;
    p.rod(pedalAxis+x*.044,pedalAxis+x*.139,.012,powder,12);
    p.rod(pedalAxis+x*.074,tread+x*.12,.009,powder,12);
    p.rod(pedalAxis+x*.142,end,.0046,seal,10);
    p.rod(tread+x*.036,end,.013,black*2.2,16);
    for(double v:{.036,.157})p.rod(tread+x*v,tread+x*(v+.003),.0145,nylon,12);
    p.rod(tread+x*.035,tread+x*.034,.011,black,14);
    p.rod(tread+x*.033,tread+x*.029,.004,steel,10);
    for(int i=0;i<9;i++){
        P a=tread+x*(.059+.008*i);
        p.rod(a,a+x*.002,.0132,nylon*.72,12,-1,false);
    }
    p.rod(tread+x*.029,tread+x*.043-Z*.036,.003,alloy,8);
}
