#pragma once
// A common arm and hand rig for the seat, the view through the canopy
// and the neutral glTF. Metres from the eye. Each hand frame is based on
// the actual part transform, including the rotation of the sliding bush.
namespace pilot {
inline P mix(P a,P b,double k){return a+(b-a)*k;}
inline double blend(double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);}
struct Arm {P shoulder,elbow,wrist;};
struct Hand {
    P origin,dorsal,fwd,thumb;
    double curl=0, radius=.016;
    double fork=0,remote=0; // two fingers straddle the cable / thumb at LX
    double rest=0,restRudder=0;
    double pinch=0,touch=0,railReach=0;
    double support=0,axial=0,brakeReach=0,seat=-1,panelReach=0;
    double gate=0.;
    P fromShoulder{},fromElbow{};
    P at(double x,double y,double z)const{return origin+dorsal*x+fwd*y+thumb*z;}
    P wrist()const{
        // When the knee drops the wrist is supported on the lap strap.
        return at(radius+.017-.007*rest,-.0765-.0005*rest,-.005+axial)+Z*(rest*.0051*blend(-restRudder));
    }
};
inline Arm solve(int side,const Hand& h);
inline void fromGrip(Hand& h,const Hand& from,double k){
    if(k<=0.)return;
    h.gate=k;
    if(k>=1.)return;
    auto a=solve(-1,from);
    h.fromShoulder=a.shoulder;h.fromElbow=a.elbow;
}
inline Hand grasp(Joint j,int side,const Linkage& c){
    P a=station(j);
    Rigid t=pose(Part{"",j,a,{}},c);
    bool column=j==stick,lower=column&&side<0;
    P centre=column?a+P{0,.002,lower?.210:.266}:handCentre(j);
    P w=column?Z:handleAxis(j)*(j==flap?1.:-1.);
    double r=column?(lower?.011:.017):j==gear?.013:.010;
    if(column&&!lower){
        // The bony axis approaches the stick diagonally from the right.
        // Use the same local frame as the skinned LX grip and its release.
        constexpr double yaw=32.*pi/180.;
        return {t.pointAt(centre),t.x*cos(yaw)+t.y*sin(yaw),t.y*cos(yaw)-t.x*sin(yaw),t.z,1,r,0,1};
    }
    Hand h{t.pointAt(centre),t.vector(Y.cross(w)*side),t.y,t.vector(w),1,r};
    // Seat the index and thumb on the lip while the outer fingers
    // wrap around the portion of the handle projecting into the tub.
    h.axial=j==airbrake?-.018:j==flap?.014:0.;
    return h;
}
inline Hand resting(const Linkage& c){
    auto leg=legPose(-1,c.rudder,c.portKnee);
    auto v=leg.thigh.vector(P{0,.873,.488}.unit());
    auto across=leg.thigh.vector(X);
    // Allow a quarter millimetre for crests between the sampled denim vertices.
    double raised=.00026+.00095*blend((-c.portKnee-.003)/.012);
    return {leg.cloth({-.122,.212,-.374})+Z*raised,across.cross(v),v,across,.12,.016,0.,0.,1.,c.rudder};
}
inline Hand between(Hand a,Hand b,double k,P via,int side){
    if(k<=0)return a;
    if(k>=1)return b;
    double arc=4*k*(1-k);
    P f=mix(a.fwd,b.fwd,k).unit();
    P d=mix(a.dorsal,b.dorsal,k);
    d=(d-f*d.dot(f)).unit();
    // Pick up from the thigh first, rotate in free space and fold the
    // fingers progressively on arrival. The reverse path releases first.
    double close=a.curl*(1.-blend(k/.22))+b.curl*blend((k-.71)/.29);
    arc*=1.+.18*(1.-2.*k);
    Hand h{mix(a.origin,b.origin,k)+via*arc,d,f,d.cross(f)*side,
            close+.215*arc,a.radius+(b.radius-a.radius)*k,
            a.fork+(b.fork-a.fork)*k,a.remote+(b.remote-a.remote)*k,a.rest+(b.rest-a.rest)*blend(k/.4),a.restRudder};
    h.axial=a.axial+(b.axial-a.axial)*k;
    return h;
}
// Map the grip in the Manus wrist frame to the control's axis.
// The shaft lies between the index and middle fingers. Roll is fixed
// through the stroke. Only the position of the cap changes.
constexpr P hookSeat{.021,.06024,-.04558};
inline Hand capHand(P cap,P out,double roll,bool pull=true){
    P anchor=pull?hookSeat:P{.01422,.12662,-.04823};
    P n=(pull?P{.04955,1.,-.391}:P{.04,1.,-.58}).unit();
    P l=n.cross(Z).unit(),v=l.cross(n);
    P d=out*-1.,s=d.cross(Z*cos(roll)+X*sin(roll)).unit(),up=s.cross(d);
    auto orient=[&](P q){return d*n.dot(q)+s*l.dot(q)+up*v.dot(q);};
    Hand h{cap,orient(Z),orient(Y),orient(X),pull?1.:.25,.0105,1};
    h.origin=h.origin+(h.origin-h.wrist())-orient(anchor);
    return h;
}
inline Hand onCable(double stroke){
    return capHand(towCap(stroke),towAxis,.81);
}
inline Hand onVent(const Hand& rest,const Linkage& c,const PilotMotion& p){
    bool pull=p.pullingVent;
    P face=freshPose(c).pointAt(ventCap());
    // Hook behind the lip to open. To close, put two pads on the
    // printed front and press along the spindle without twisting.
    Hand grip=capHand(face+jmN*(pull?.0022:.0039),jmN,-1.23,pull);
    double loose=1.-p.turn;
    if(pull){
        P back=(grip.dorsal-jmN*jmN.dot(grip.dorsal)).unit();
        grip.curl-=.266*loose;
        grip.origin=grip.origin+back*(.0217*loose)+jmN*(.00315*loose+.001*blend(loose/.115));
    }else grip.origin=grip.origin+jmN*(.021*loose);
    return between(rest,grip,p.reach,{.008,-.054,.072},-1);
}
inline Hand towHand(const Hand& rest,const Linkage& c,const PilotMotion& p){
    // Separate the fingers while the disc is still out. It springs back
    // independently behind the open fingers. No reverse push by the hand.
    bool away=p.phase==PilotMotion::Withdraw || p.phase==PilotMotion::SpringBack;
    double slip=away?1.:p.phase==PilotMotion::HoldCable?blend((p.elapsed-.015)/.132):blend((1.-p.reach)/.22);
    auto grip=onCable(away?1.:c.cable);
    P up=(grip.dorsal-towAxis*towAxis.dot(grip.dorsal)).unit();
    slip*=.35;
    grip.curl-=.76*slip;
    grip.origin=grip.origin+up*(.062*slip)+towAxis*(.009*slip+.001*blend(slip/.04));
    double k=away?p.reach:std::min(1.,p.reach/.78);
    if(!away&&k>.75){
        double u=4.*(k-.75);
        k=.75+.25*u*(1.+u-u*u);
    }
    Hand h=between(rest,grip,k,{-.024,-.050,.125},-1);
    h.railReach=k;
    if(p.towReach>0){
        // The fingers open around the cable disc before the wrist sweeps
        // aft and port over the quadrant. Roll into the rail grip, unlock,
        // move the lever and trace the same path back to the knob.
        double u=p.towReach,t=blend((u-.055)/.675);
        auto b=grasp(flap,-1,c);
        double free=blend(u/.18)*(1.-blend((u-.65)/.16));
        Hand transit=between(h,b,t,{-.006,-.023,.088},-1);
        transit.curl=1.-.77*free;
        transit.railReach=1.-t;fromGrip(transit,h,t);
        transit.origin=transit.origin+up*(.024*free*(1.-t))+towAxis*(.005*free*(1.-t));
        return transit;
    }
    return h;
}
#include "PanelReach.hpp"
inline Hand hand(int side,const Linkage& c,const PilotMotion& p){
    auto column=grasp(stick,side,c);
    if(side>0){
        if(p.task!=PilotMotion::Gear)return column;
        // Release thumb opposition while the fingertips unfold around
        // the housing. Stay in column space until the switch bank is clear.
        double u=std::min(1.,double(p.reach)/.235);
        column.curl=1.-.75*u;
        column.origin=column.origin+column.dorsal*(u*(.011+.035*u))
                      +column.fwd*(u*(.001-.019*u))
                      +column.thumb*(u*(.001+.033*u*u));
        if(p.reach<=.235)return column;
        double k=(p.reach-.235)/.765;
        auto h=between(column,grasp(gear,side,c),k,{.053,-.022,.116},side);
        // Carry the fingers loosely curled over the knee. Roll the
        // palm down on approach to the undercarriage lever.
        double arc=4.*k*(1.-k);
        // Sweep the middle fingertips around the outboard rim before
        // crossing the knee, including with the stick fully forward.
        h.origin=h.origin+column.dorsal*(.018*blend(k/.104)*blend((.34-k)/.23));
        h.curl=.25+.75*blend((k-.67)/.33);
        h.remote=1.-blend((k-.29)/.37);
        h.fwd=(h.fwd+Z*(.32*arc)).unit();
        h.dorsal=(h.dorsal-h.fwd*h.dorsal.dot(h.fwd)).unit();
        h.thumb=h.dorsal.cross(h.fwd);
        return h;
    }
    auto rest=resting(c);
    if(p.task==PilotMotion::Gear){
        // Bring the palm on to the narrow lower portion first, out of the
        // right hand's path. Let the fingers climb once that hand has left.
        const double slide=blend((p.reach-.30)/.61);
        column.origin=column.origin+column.thumb*(.072*slide-.016);
        // Index finger on the 194 mm collar. The palm hangs lower on
        // the gaiter to leave room for the other hand to disengage.
        column.axial=-.014*(1.-slide);
        column.radius=.017;
        column.remote=1.;
        // On the narrow stem, turn the thumb away from the other hand
        // and angle the fingers over the boot. Unwind as the grip climbs.
        double low=1.-slide,yaw=-32.*pi/180.-.362*low;
        column.fwd=column.fwd*cos(yaw)+column.dorsal*sin(yaw);
        column.dorsal=column.thumb.cross(column.fwd);
        double tuck=-.10*low;
        column.dorsal=column.dorsal*cos(tuck)+column.thumb*sin(tuck);
        column.thumb=column.fwd.cross(column.dorsal);
        // Approach from the side of the shaft, opening the thumb before
        // dropping onto the collar. Curl only after the wrist has turned.
        double k=p.transfer,u=std::min(1.,k/.82);
        double dip=.071*std::max(0.,c.pull)+.031*std::max(0.,c.rudder)*std::max(0.,-c.stick);
        double drop=blend((u-.28)/.35);
        auto h=between(rest,column,u,{-.045,0.,.094*(1.-drop)-dip*drop},-1);
        auto orient=between(rest,column,blend(u/.79),{},-1);
        h.fwd=orient.fwd;h.thumb=orient.thumb;h.dorsal=orient.dorsal;
        h.axial=orient.axial;h.radius=orient.radius;
        h.origin=h.origin+h.dorsal*(.09*blend(u/.71)*(1.-blend((k-.64)/.36)));
        h.curl=.12+.13*blend(k/.38)+.75*blend((k-.82)/.18);
        h.support=low*blend(u/.85);
        h.seat=slide;
        return h;
    }
    if(p.atPanel())return electricHand(rest,c,p);
    if(p.task==PilotMotion::Nozzle)return onVent(rest,c,p);
    if(p.task==PilotMotion::Window||p.task==PilotMotion::Scoop){
        // Local axes use the thumb, wrist-to-fingers and back of Manus’s
        // neutral hand. Aim the opposition gap at the working surface.
        bool leaf=p.task==PilotMotion::Scoop;
        P aim=dv::normal(0)*-1.;
        // Let the fingertips follow part of the lever rotation. The
        // folded fingers must clear the fixed acrylic and adjacent pull.
        if(leaf)aim=intakePose(c).vector(aim).unit();
        P vertical=(Z-aim*aim.z).unit(),across=aim.cross(vertical);
        double slide=-shell18::panelDisplacement(c.vent).y/.161;
        double angle=leaf?.74:.688-.065*slide;
        P reach=vertical*cos(angle)+across*sin(angle),span=aim.cross(reach);
        P axis=P{.725,.615,leaf?-.04:-.08}.unit(),along=(Y-axis*axis.y).unit(),edge=axis.cross(along);
        auto orient=[&](P v){return aim*axis.dot(v)+reach*along.dot(v)+span*edge.dot(v);};
        P centre=leaf?intakePose(c).pointAt(dv::sheet(-.010,0,.029)):
                 dv::sheet(-.067,0,.024)+shell18::panelDisplacement(c.vent);
        double t=p.turn;
        // Release after seating and before drawing the fingers away.
        Hand b{centre,orient(Z),orient(Y),orient(X)};
        P offset=b.wrist()-b.origin;
        b.origin=centre-orient({.03505,.09555,-.05861})-aim*((leaf?.020:.035)*(1-t))-offset;
        Hand h=between(rest,b,p.reach,P{.045,.037,.036},side);
        // The two grips lie either side of a half turn from the thigh.
        // Transport the back of the hand along the reach, then roll the
        // thumb upwards on both paths. Blending opposing normals directly
        // would concentrate nearly the entire twist into a single frame.
        if(p.reach>0 && p.reach<1){
            auto transported=[&](P f){
                return rest.dorsal-(rest.fwd+f)*(rest.dorsal.dot(f)/(1.+rest.fwd.dot(f)));
            };
            P end=transported(b.fwd);
            double roll=atan2(b.fwd.dot(end.cross(b.dorsal)),end.dot(b.dorsal));
            if(roll>0)roll-=2*pi;
            P start=transported(h.fwd);
            roll*=p.reach;
            h.dorsal=start*cos(roll)+h.fwd.cross(start)*sin(roll);
            h.thumb=h.fwd.cross(h.dorsal);
        }
        h.pinch=blend((p.reach-.065)/.72);h.touch=t;
        return h;
    }
    if(p.task==PilotMotion::Tow)return towHand(rest,c,p);
    if(p.task==PilotMotion::Brake||p.task==PilotMotion::Flaps){
        bool brake=p.task==PilotMotion::Brake;
        double k=std::min(1.,double(p.reach)/.80);
        if(!brake){
            // Start by unloading the knee. Round off the last part of
            // travel instead of stopping the wrist dead at 80% reach.
            if(k>=.68){double v=(k-.68)/.32;k=.68+.32*v*(1.+v-v*v);}
        }
        auto b=grasp(brake?airbrake:flap,side,c);
        // Approach the open side of the grip, then close around the shaft.
        auto h=between(rest,b,k,brake?P{-.046,-.083,.111}:P{-.045,.003,.104},side);
        if(!brake){h.rest=1.-blend(k/.57);fromGrip(h,rest,k);}
        double a=blend(k/.69);
        auto g=between(rest,b,a,{},side);
        h.thumb=g.thumb;h.fwd=g.fwd;h.dorsal=g.dorsal;
        h.radius=g.radius;h.axial=g.axial;
        h.curl=.12+.13*blend(k/.40)+.75*blend((p.reach-.80)/(1.-.80));
        if(brake){
            double roll=.69*a;
            h.fwd=h.fwd*cos(roll)+h.dorsal*sin(roll);
            h.dorsal=h.thumb.cross(h.fwd);
            h.brakeReach=blend((p.reach-.15)/.63);
        }
        return h;
    }
    return rest;
}
inline Arm solve(int side,const Hand& h){
    P wrist=h.wrist(),shoulder{side*.151,-.086,-.209};
    // Bring the elbow in to keep the sleeve and forearm off the flap gate.
    shoulder=shoulder+P{.025,.020,.025}*h.railReach;
    // Support the forearm over the starboard leg. Fade this shoulder
    // posture as the hand goes out to the undercarriage lever.
    if(side>0)shoulder=shoulder+P{0,-.034,.052}*h.remote;
    else shoulder=shoulder+P{-.016,-.070,.088}*h.support+P{-.010,-.024,.046}*h.rest;
    // Keep the shoulder supported by the seat back as the forearm rises.
    // When crossing to the cable, bring the torso forward slightly ahead
    // of the wrist so the arm doesn't suddenly straighten at full reach.
    if(h.gate>0){
        shoulder=mix(h.fromShoulder,{-.158,-.092,-.153},h.gate);
    }
    constexpr double upper=.285,fore=.261;
    P ray=wrist-shoulder;
    double d=ray.length();
    if(d>upper+fore-.002){
        shoulder=shoulder+ray.unit()*(d-upper-fore+.002);
        ray=wrist-shoulder;d=ray.length();
    }
    P axis=ray.unit();
    double along=(upper*upper-fore*fore+d*d)/(2*d);
    double height=sqrt(std::max(.0,upper*upper-along*along));
    P centre=shoulder+axis*along;
    // Solve in the plane normal to the upper-arm to wrist line. Keep the
    // olecranon inboard of the tub and on its own side of the harness.
    P across=(X-axis*axis.x).unit();
    P down=axis.cross(across).unit();
    if(down.z>0)down=down*-1;
    double toRail=blend((std::abs(h.origin.x)-.135)/.065);
    double out=std::clamp((side*(.199+.009*toRail-.070*h.railReach-.065*h.support)-centre.x)/std::max(.001,across.x),-.92*height,.92*height);
    P elbow=centre+across*out+down*sqrt(std::max(.0,height*height-out*out));
    if(h.gate>0){
        // Rotate the pole vector continuously from the starting grip.
        // Keep the two bone lengths, including in the first frame after
        // leaving the thigh. No second easing of the elbow or shoulder.
        P pole=mix(h.fromElbow,elbow,h.gate)-centre;
        pole=pole-axis*axis.dot(pole);
        if(pole.length()>.0001)elbow=centre+pole.unit()*height;
    }else if(h.rest>0){
        // A relaxed elbow just clear of the seat, forearm on the leg.
        // Match the relaxed forearm to the lowered webbing. Keep the
        // elbow in the tub and let the hand follow the moving thigh.
        P back=P{-.178,0.,-.408}-wrist;
        back.y=-sqrt(std::max(0.,fore*fore-back.x*back.x-back.z*back.z));
        elbow=wrist+mix(elbow-wrist,back,h.rest).unit()*fore;
        shoulder=elbow+(shoulder-elbow).unit()*upper;
    }
    if(h.seat>=0.){
        // The supporting arm comes over the knee before settling at
        // the lower collet. Keep the elbow high through the handover.
        P back=P{-.146,0.,-.250}-wrist;
        back.y=-sqrt(std::max(0.,fore*fore-back.x*back.x-back.z*back.z));
        elbow=wrist+mix(elbow-wrist,back,blend((1.-h.rest-.03)/.94)).unit()*fore;
        shoulder=elbow+(shoulder-elbow).unit()*upper;
    }
    if(h.brakeReach>0){
        // Raise the elbow above the trim quadrant before bringing the
        // airbrake aft. Let the shoulder follow to keep both lengths fixed.
        P lift=P{-.191,0.,-.305}-wrist;
        lift.y=-sqrt(std::max(0.,fore*fore-lift.x*lift.x-lift.z*lift.z));
        elbow=wrist+mix(elbow-wrist,lift,h.brakeReach).unit()*fore;
        shoulder=elbow+(shoulder-elbow).unit()*upper;
    }
    if(h.panelReach>0.){
        // Lift over the port knee before crossing to the guarded switch.
        // Let the shoulder follow along the humerus as the torso leans.
        double inward=blend((wrist.x+.123)/.074);
        P lift=P{-.152+.036*inward,0.,-.222}-wrist;
        lift.y=-sqrt(std::max(.0,fore*fore-lift.x*lift.x-lift.z*lift.z));
        elbow=wrist+mix(elbow-wrist,lift,h.panelReach).unit()*fore;
        shoulder=elbow+(shoulder-elbow).unit()*upper;
    }
    return {shoulder,elbow,wrist};
}

// Smooth closed section sweeps with a transported radial direction. The
// same mesh topology is used for an open hand, the transfer and a fist.
struct Section {P p;double width,depth,tone;};
constexpr P skin=rgb(0xbc8468),fabric=rgb(0x526c78);
struct Lighting {P direct;Rigid world;};
#include "PilotScan.hpp"
inline void sleeve(Part& m,const Arm& a){
    P u=a.elbow-a.shoulder;
    auto up=[&](double t){return a.shoulder+u*t;};
    // Continue the fabric from inside the collar to the arm. The sleeve
    // head follows the deltoid instead of ending in a vertical tube at
    // the joint. The proximal seam stays supported on the chest while
    // the distal cuff follows the solver exactly, including a long reach.
    double side=a.shoulder.x<0?-1.:1.;
    P cap{a.shoulder.x*.67+side*.056,
          -.101+.61*(a.shoulder.y+.101),-.207+.36*(a.shoulder.z+.165)};
    P neck{.056*side,-.109,-.206};
    Section shirt[]={
        {neck,.041,.051,.67},{mix(neck,cap,.32),.056,.059,.85},
        {mix(neck,cap,.63),.063,.066,.98},{mix(neck,cap,.77),.065,.067,.99},
        {mix(neck,cap,.82),.066,.068,.91},{mix(neck,cap,.88),.067,.068,1.02},
        {mix(cap,up(.24),.14),.067,.066,1.02},{mix(cap,up(.24),.56),.063,.065,.99},
        {up(.24),.059,.060,.96},{up(.32),.056,.056,.94},
        {up(.405),.052,.054,.93},{up(.44),.053,.055,.98},
        {up(.472),.055,.057,1.07},{up(.49),.053,.055,.83},
        {up(.57),.052,.054,.96},{up(.58),.053,.055,1.08},
        {up(.607),.052,.054,.93},{up(.61),.042,.045,.60}};
    constexpr int sides=20,rows=int(sizeof(shirt)/sizeof(shirt[0]));
    constexpr double tilt[rows]={1.55,1.53,1.42,1.31,1.24,1.18,.88,.39,.076};
    Vertex last[sides+1]{};
    P axis=u.unit(),transverse=(X-axis*axis.x).unit(),y=axis.cross(transverse);
    for(int i=0;i<rows;i++){
        auto q=shirt[i];
        P x=transverse*std::cos(tilt[i])-axis*(side*std::sin(tilt[i]));
        P normal=x.cross(y);
        Vertex prev{},old{};
        for(int j=0;j<=sides;j++){
            double az=2*pi*j/sides;
            double c=cos(az),s=sin(az);
            double seam=std::abs(c)>.93?.45:1.;
            double wrinkle=seam*(.00093*sin(3*az+.48*i)+.00061*sin(5*az-.23*i));
            P n=(x*c+y*s).unit();
            auto w=Part::solid(q.p+x*(q.width*c)+y*(q.depth*s)+n*wrinkle,
                               fabric*(q.tone+wrinkle*22.-.093*std::max(0.,-c*side)),n);
            if(j){
                if(i)m.quad(old,last[j],w,prev);
                if(!i||i==rows-1)m.tri(prev,w,Part::solid(q.p,fabric*q.tone,normal*(i?1.:-1.)));
            }
            old=last[j];last[j]=prev=w;
        }
    }
}
// Soft contact darkening on the denim under the wrist, forearm and
// palm. Evaluate in the same eye frame before transforming to the world.
struct Contact {
    P elbow,wrist,tip,palm,heel;
    double grip;
    Contact(const Linkage& c,const PilotMotion& p,int side){
        Hand h=hand(side,c,p);
        Arm b=solve(side,h);
        elbow=b.elbow;wrist=b.wrist;tip=h.at(.014,.079-.061*h.curl,0);palm=h.at(.019,.0,0);
        heel=h.at(.024,0.,-.005);
        grip=side>0?h.remote:0.;
    }
    // Let the moving heel of the hand and the forearm settle against
    // the cloth. Taper pressure into the uncompressed knee and lap.
    P press(P q)const{
        if(q.x<.020||q.z<-.49||q.y<.105||q.y>wrist.y+.095||grip<.001)return q;
        double t=(wrist.y-q.y)/std::max(.10,wrist.y-elbow.y);
        double s=(q.y-wrist.y)/std::max(.025,heel.y-wrist.y);
        double a=std::min(1.,std::max(0.,t));
        P d=q-mix(mix(wrist,heel,std::clamp(s,0.,1.)),elbow,a);
        double u=blend((a-.05)/.55);
        double k=.9-.8*u;
        double g=std::sqrt(1.-k*k);
        double cross=std::abs(d.x*g+d.z*k);
        double room=d.x*k-d.z*g;
        // The bent Manus wrist sweeps outward on the way to the elbow.
        // Allow for the centreline offset only under that short bend.
        double bend=blend((a+.04)/.18)*blend((.39-a)/.22);
        double radius=.0065*bend+.026+.015*u+.008*blend(s)+.004*blend(a/.18);
        double overlap=radius-room-.35*std::max(0.,cross-.012);
        if(overlap<-.009)return q;
        double force=.5*(overlap+std::sqrt(overlap*overlap+.000016));
        double gain=blend((overlap+.009)/.009)*blend((q.y-.105)/.065)*blend((wrist.y+.095-q.y)/.045)*blend((.098-cross)/.066)*blend((q.z+.49)/.05);
        return q+P{k,0.,-g}*(gain*std::min(force,.055+.011*bend)*grip);
    }
    float shade(P q)const{
        if(q.y<.08||q.y>.54)return 1.f;
        auto squareDistance=[&](P a,P b){
            P ab=b-a,aq=q-a;
            P r=aq-ab*std::clamp(ab.dot(aq)/std::max(.000001,ab.dot(ab)),0.,1.);
            return r.dot(r);
        };
        double d2=std::min(squareDistance(elbow,wrist),squareDistance(wrist,tip));
        double dn=squareDistance(palm,tip);
        double zone=.32*blend((.011-d2)/.010)+.27*blend((.003-dn)/.0023);
        return 1.f-float(zone);
    }
};
} // namespace pilot
inline const Part& occupant(const Linkage& link,const PilotMotion& motion,const pilot::Lighting* lighting=nullptr,
                            pilot::Scratch& work=pilot::standaloneScratch(),HandRanges* ranges=nullptr){
    Part& limbs=work.limbs;
    limbs.mesh.clear();
    if(!limbs.mesh.capacity())limbs.mesh.reserve((ranges?2*pilot::scan::count:6*pilot::scan::faces)+9000);
    for(int side:{-1,1}){
        auto h=pilot::hand(side,link,motion);
        auto arm=pilot::solve(side,h);
        pilot::sleeve(limbs,arm);
        pilot::fingers(limbs,h,arm,lighting,work,ranges);
    }
    return limbs;
}
