#pragma once
#include "Aircraft.hpp"
#include "CockpitAtlas.hpp"
#include "PilotHead.hpp"
#include "HandRanges.hpp"

// The rendering code and Tools/ExportCockpit.mm use the same dimensioned rig.
// Coordinates in metres from the nominal eye. X right, Y noseward, Z up.
// Geometry is built once in the neutral pose. A part transform moves the
// controls at runtime. The flexible yarn and pilot arms are generated in the posed frame.
namespace cockpit {
using P=Axis;
constexpr P X{1,0,0},Y{0,1,0},Z{0,0,1},white{1,1,1};
constexpr double pi=3.141592653589793;
constexpr P rgb(int n){return {((n>>16)&255)/255.,((n>>8)&255)/255.,(n&255)/255.};}
constexpr P seal=rgb(0x181a1f),black=rgb(0x0b1014),steel=rgb(0xc4c8c9),
    alloy=rgb(0x858e90),gelcoat=rgb(0xf3f5f5),nylon=rgb(0x393d43),red=rgb(0xc43421);
inline Vec3 packed(P p){return {float(p.x),float(p.y),float(p.z)};}
inline P point(Vec3 p){return {p.x,p.y,p.z};}

enum Joint { fixed, stick, boot, airbrake, flap, trim, leftPedal, rightPedal, gear, trimNeedle, leftShin, rightShin, leftThigh, rightThigh, leftShoe, rightShoe, towKnob, asiHand, teHand, feetHand, thousandsHand, loadHand, glazing, dvHardware, dvGlass, scoopLeaf, scoopGlass, freshKnob, fcuSwitch, fcuCover, fcuMain, fcuPower };
inline bool isGlass(Joint j){return j==glazing||j==dvGlass||j==scoopGlass;}
// Longitudinal guide slope measured relative to the pilot station.
using shell18::slideAxis;
struct Part {
    const char* name;
    Joint joint;
    P pivot;
    Mesh mesh;
    static Vertex solid(P p,P c,P n={}){return {packed(p),packed(n),packed(c),2};}
    static Vertex tex(P p,double x,double y,P c=white){
        return {packed(p),{float(x/atlasWidth),float(1-y/atlasHeight),0},packed(c),3};
    }
    void tri(Vertex a,Vertex b,Vertex c){mesh.push_back(a);mesh.push_back(b);mesh.push_back(c);}
    void quad(Vertex a,Vertex b,Vertex c,Vertex d){tri(a,b,c);tri(a,c,d);}
    void strip(P a,P b,P c,P d,P l,P r,P nl={},P nr={}){
        quad(solid(a,l,nl),solid(b,l,nl),solid(c,r,nr),solid(d,r,nr));
    }
    void plate(P a,P b,P c,P d,P color,P normal={}){strip(a,b,c,d,color,color,normal,normal);}
    void label(P a,P b,P c,P d,Rect rc,P tint=white){
        quad(tex(a,rc.x,rc.y,tint),tex(b,rc.x+rc.w,rc.y,tint),
             tex(c,rc.x+rc.w,rc.y+rc.h,tint),tex(d,rc.x,rc.y+rc.h,tint));
    }
    void box(P origin,P size,P c){
        P a=origin,b=a+X*size.x,e=a+Y*size.y,d=b+Y*size.y,z=Z*size.z;
        plate(a,e,d,b,c*.37,Z*-1);
        plate(a+z,b+z,d+z,e+z,c*1.07,Z);
        plate(a,b,b+z,a+z,c*.83,Y*-1);
        plate(d,e,e+z,d+z,c*.76,Y);
        plate(e,a,a+z,e+z,c*.64,X*-1);
        plate(b,d,d+z,b+z,c*.78,X);
    }
    // Lathe a tapered tube along an arbitrary axis. The optional cap closes
    // the second end only. Short sections can share a profile without hidden caps.
    void rod(P a,P b,double radius,P color,int sides=8,double radiusB=-1,bool cap=true){
        if(radiusB<0)radiusB=radius;
        P axis=(b-a).unit(),u=axis.cross(std::abs(axis.z)>.95?X:Z).unit(),v=axis.cross(u);
        auto shade=[&](P n){
            // Broad sky reflection with a narrower highlight on plated metal.
            double ridge=std::max(0.,n.dot({.41,-.43,.805}));
            ridge*=ridge;ridge*=ridge;ridge*=ridge;
            double polished=(color.z>.39&&fabs(color.x-color.z)<.09)?1.:.31;
            return color*(.72+.28*n.z-.11*n.y+.14*n.x)+P{1.,.985,.952}*(polished*ridge*.53);
        };
        P n0=u;
        for(int i=1;i<=sides;i++){
            double t=2*pi*i/sides;
            P n=u*cos(t)+v*sin(t);
            strip(a+n0*radius,b+n0*radiusB,b+n*radiusB,a+n*radius,shade(n0),shade(n),n0,n);
            if(cap&&radiusB>0){
                P end=shade(axis);tri(solid(b,end,axis),solid(b+n0*radiusB,end,axis),solid(b+n*radiusB,end,axis));
            }
            n0=n;
        }
    }
    void screw(P at,P axis,P along,double r=.004){
        P n=axis.unit(),u=along.unit(),v=u.cross(n);
        rod(at,at+n*(r*.36),r*1.13,black,8,r,false);
        P p=at+n*(r*.56);
        rod(at+n*(r*.34),p,r*.92,steel*.81,8,r*.74);
        p=p+n*(r*.04);
        P w=u*(r*.66),d=v*(r*.135);
        plate(p-w-d,p-w+d,p+w+d,p+w-d,seal);
    }
};
struct Rigid {
    P x=X,y=Y,z=Z,offset{};
    P vector(P a)const{return x*a.x+y*a.y+z*a.z;}
    P pointAt(P a)const{return vector(a)+offset;}
};
struct Linkage {
    double stick=0,pull=0,trim=0,brake=0,flap=0,rudder=0,gear=0;
    double knots=0,te=0,feet=0,g=1;
    double gearTurn=0,flapTurn=0,brakeTurn=0;
    double portKnee=0,starboardKnee=0,vent=0;
    double cable=0,scoop=0,nozzle=0;
    double display=0,guard=0,power=0,dial=0,encoderPush=0;
    double kneeShift(double side)const{return side<0?portKnee:starboardKnee;}
    void pilotPose(const PilotMotion& p){
        if(!p.active)return;
        scoop=p.scoop;nozzle=p.nozzle;cable=p.cable;stick=p.roll;pull=p.pitch;gear=p.gear;flap=p.flap;brake=p.brake;
        gearTurn=p.task==PilotMotion::Gear?p.turn:0;
        flapTurn=p.task==PilotMotion::Flaps?p.turn:p.task==PilotMotion::Tow?p.towGate():0;
        brakeTurn=p.task==PilotMotion::Brake?p.turn:0;
        double gearReach=p.task==PilotMotion::Gear?p.reach:0.;
        double lower=p.transfer*(1.-PilotMotion::ease((gearReach-.39)/.49));
        // Move the knee inboard slightly to admit the knuckles on
        // the rail. Leave room for the forearm on the lower stick.
        // With the port pedal aft the knee rises into the path of the
        // release forearm. Roll the knee in and keep the foot on the tread.
        double port=p.task==PilotMotion::Flaps?.009:p.task==PilotMotion::Brake?.047:0.;
        double clearance=p.task==PilotMotion::Tow?
            (.016+.018*std::max(0.,rudder))*PilotMotion::ease(p.reach/.72):port*p.reach;
        // Roll the left knee out of the way at full lateral travel.
        // Blend back into the separate left-hand reach and handover poses.
        double lap=1.-PilotMotion::ease(p.task==PilotMotion::Gear?p.transfer:p.reach);
        portKnee=clearance-.015*std::max(0.,-stick)*lap-.043*lower-.022*std::max(0.,-stick)*p.transfer;
        if(p.atPanel()){
            double amount=p.task==PilotMotion::Guard||p.task==PilotMotion::Contactor?.064:
                          p.task==PilotMotion::Encoder?.029:.012;
            portKnee-=amount*PilotMotion::ease(p.reach/.75f);
        }
        starboardKnee=-.024*gearReach+.020*std::max(0.,stick)*(1.-gearReach);
    }
    void instruments(const Flight& f){
        vent=f.vent;
        display=f.motor.display;guard=f.motor.cover;power=f.motor.power;dial=f.motor.knob;
        if(f.pilot.active){
            auto& p=f.pilot;
            if(p.task==PilotMotion::Instrument)display=p.flick;
            if(p.task==PilotMotion::Contactor)power=p.flick;
            encoderPush=p.push;
        }
        knots=f.ias*1.943844;te=f.needle*1.943844;feet=f.z*3.28084;g=f.g;
    }
};
#include "PilotLegs.hpp"
// JM has the single forward installation in AMM 2.3.7_01b.
inline const P towAxis=P{.395,-.889,.232}.unit();
constexpr double towTravel=.055;
inline P cableOffset(double k){return towAxis*(towTravel*std::clamp(k,0.,1.));}
inline Rigid hinge(P centre,P axis,double angle,P shift={}){
    const double s=sin(angle),c=cos(angle);
    auto turn=[&](P v){return v*c+axis.cross(v)*s+axis*(axis.dot(v)*(1-c));};
    Rigid t;t.x=turn(X);t.y=turn(Y);t.z=turn(Z);
    t.offset=centre+shift-t.vector(centre);
    return t;
}
inline Rigid intakePose(const Linkage& c);
inline Rigid freshPose(const Linkage& c);
inline Rigid pose(const Part& part,const Linkage& c){
    Rigid t;
    switch(part.joint){
        case fcuSwitch:return hinge(part.pivot,X,-c.display*.74);
        case fcuCover:return hinge(part.pivot,X,-c.guard*2.15);
        case fcuMain:return hinge(part.pivot,X,-c.power*.99);
        case fcuPower:{
            auto n=P{0,-1.,.19}.unit();
            Rigid t=hinge(part.pivot,n,-c.dial);
            t.offset=t.offset-n*(c.encoderPush*.00118);return t;
        }
        case towKnob:t.offset=cableOffset(c.cable);break;
        case stick: {
            t.z=P{.187*c.stick,-.29*c.pull,1}.unit();
            t.x=Y.cross(t.z).unit();t.y=t.z.cross(t.x);
            t.offset=part.pivot-t.vector(part.pivot);
            break;
        }
        case boot:
            // The pleated fabric gaiter is fixed at its base and shears
            // toward the shaft, following the tilt at its top.
            t.z={.187*c.stick,-.29*c.pull,1};
            t.offset=part.pivot-t.vector(part.pivot);
            break;
        case airbrake:case flap:case gear:{
            // Each collar turns on its own longitudinal guide. Both port
            // grips come inboard, although one points up and the other down.
            double stroke,angle;
            if(part.joint==gear){
                stroke=.232*std::clamp(c.gear,0.,1.);
                angle=.58*c.gearTurn;
            }else if(part.joint==flap){
                stroke=selectorTravel(c.flap);
                angle=.45*c.flapTurn;
            }else{
                // One sweep without indexing. Leave the over-centre
                // position on the first few mm and push home on closing.
                double over=std::clamp(c.brake*12.,0.,1.);
                stroke=-.133*c.brake-.004*(1.-over)*c.brakeTurn;
                angle=-.51*c.brakeTurn;
            }
            t.x={cos(angle),0,-sin(angle)};t.z={sin(angle),0,cos(angle)};
            t.offset=part.pivot-t.vector(part.pivot)+Y*stroke;
            break;
        }
        case scoopLeaf:case scoopGlass:return intakePose(c);
        case freshKnob:return freshPose(c);
        case dvHardware:case dvGlass:{
            t.offset=shell18::panelDisplacement(c.vent);
            break;
        }
        case trim: t.offset=Y*(-.040*c.trim);break;
        case trimNeedle:t.offset=X*(c.trim*.017);break;
        case leftShin:case rightShin:case leftThigh:case rightThigh:
        case leftShoe:case rightShoe:case leftPedal:case rightPedal:{
            auto leg=legPose(legSide(part.joint),c.rudder,c.kneeShift(legSide(part.joint)));
            if(part.joint==leftPedal||part.joint==rightPedal)return leg.pedal;
            if(part.joint==leftShoe||part.joint==rightShoe)return leg.shoe;
            if(part.joint==leftShin||part.joint==rightShin)return leg.calf;
            return leg.thigh;
        }
        case asiHand:case teHand:case feetHand:case thousandsHand:case loadHand:{
            int i=part.joint==asiHand?0:part.joint==teHand?1:part.joint==loadHand?3:2;
            double reading=i==0?c.knots:i==1?c.te:i==3?c.g:part.joint==thousandsHand?.1*c.feet:c.feet;
            double a=scaleDegrees(i,reading)*pi/180;
            // Rotate in the plane of the canted fascia, centred on the spindle.
            P up=P{0,.19,1}.unit(),normal=X.cross(up);
            t.x=X*cos(a)-up*sin(a);
            P rotated=X*sin(a)+up*cos(a);
            t.y=rotated*up.y+normal*normal.y;t.z=rotated*up.z+normal*normal.z;
            t.offset=part.pivot-t.vector(part.pivot);
            break;
        }
        default: break;
    }
    return t;
}
inline P face(double x,double z,double depth=0){return {x,.58+.19*(z+.225)+depth,z};}
inline P rim(double side,double y,double inward=0,double lift=0){
    auto st=shell18::at(y);
    return {side*(st.halfWidth-inward),y,st.rim+lift};
}
inline P canopy(double y,double t,double inset=0){
    auto st=shell18::at(y);
    return {(st.halfWidth-inset)*sin(t),y,st.rim+(st.crown-st.rim-inset)*cos(t)};
}
#include "CockpitPanel.hpp"
constexpr P stickFoot{0,.366,-.591};
#include "CockpitHardware.hpp"
#include "JMTub.hpp"
#include "CanopyFittings.hpp"
inline P intakePivot(){return dv::sheet(-.007,0,.008);}
inline P intakeAxis(){return (dv::sheet(0,.027)-dv::sheet(0,-.027)).unit();}
inline constexpr double intakeAngle=.63;
inline Rigid intakePose(const Linkage& c){
    return hinge(intakePivot(),intakeAxis(),intakeAngle*c.scoop,shell18::panelDisplacement(c.vent));
}
inline Rigid freshPose(const Linkage& c){
    Rigid t;t.offset=jmN*(ventTravel*c.nozzle);return t;
}
inline void sill(Part& p,double s){
    // Painted fibreglass, elastomer seal, bare rail, dark joint and lower lip.
    constexpr double in[]={-.004,-.005,-.003,.001,.003,.006,.010,.014,.017,.024,.030,.032,.032,.028,.027,.030,.031,.029,.022,.016};
    constexpr double up[]={-.052,-.012,.001,.006,.010,.009,.004,.002,.002,-.001,-.006,-.012,-.015,-.019,-.022,-.024,-.033,-.037,-.041,-.049};
    constexpr int tone[]={0x767879,0xd5d3c8,0x24262b,0x393c3f,0x1f2327,0x101317,0xe4e6ea,0xf5f7fc,0xd8dce2,0xcad0dd,
        0x959490,0x686a6a,0x343639,0x0d1014,0x15171a,0x615f5f,0x393d40,0x555656,0x37383a,0x16181a};
    for(size_t i=1;i<sizeof(shell18::canopy)/sizeof(shell18::canopy[0]);i++){
        double a=std::max(shell18::canopy[i-1].x,shell18::rearCut(pi*.5));
        double b=std::min(shell18::canopy[i].x,shell18::frontCut(pi*.5));
        if(a>=b)continue;
        auto v=[&](double y,int k){
            double amount=std::min(1.,shell18::at(y).halfWidth/.042);
            return rim(s,y,in[k]*amount,up[k]);
        };
        for(int k=0;k<19;k++){
            double l=(.97+.05*s)*(1.-.16*std::max(0.,a-.73));
            P n=Z*std::min(1.,.1*(14-k))+X*(-.67*s);
            p.strip(v(a,k),v(b,k),v(b,k+1),v(a,k+1),rgb(tone[k])*l,rgb(tone[k+1])*l,n,n);
        }
    }
    // Low-glare liner on the inboard face of the rail.
    for(int i=0;i<36;i++){
        double first=shell18::rearCut(pi*.5),step=(shell18::frontCut(pi*.5)-first)/36;
        double u=first+step*i,v=u+step;
        auto lip=[&](double y,double d,double z){return rim(s,y,d,z);};
        P dark=rgb(0x30363c),edge=rgb(0x565e65);
        p.strip(lip(u,.034,-.025),lip(v,.034,-.025),lip(v,.034,-.007),lip(u,.034,-.007),seal,dark);
        p.strip(lip(u,.034,-.007),lip(v,.034,-.007),lip(v,.029,.002),lip(u,.029,.002),edge,dark);
        p.strip(lip(u,.029,.002),lip(v,.029,.002),lip(v,.021,.004),lip(u,.021,.004),dark,edge*.9);
        p.strip(lip(u,.021,.004),lip(v,.021,.004),lip(v,.020,.001),lip(u,.020,.001),nylon,black);
    }
    for(double y:{-.032,.171,.330,.634,.786,.864}){
        P a=rim(s,y,.016,.0032);
        p.screw(a,{-.18*s,.15,1},X*std::sin(y*17)+Y*std::cos(y*17),.0031);
    }
    dv::latch(p,s);
}
inline void canopyFrame(Part& p){
    // The moulded returns sweep around the bubble. Continue the dark liner
    // fore and aft of both cuts to complete the nose and headrest bulkhead.
    for(int k=0;k<48;k++){
        double a=pi*(k/48.-.5),b=a+pi/48;
        for(bool aft:{false,true}){
            auto edge=[&](double t){return aft?shell18::rearCut(t):shell18::frontCut(t);};
            auto at=[&](double t,double d,double inset=0.){
                return canopy(edge(t)+(aft?-d:d),t,inset);
            };
            double end=aft?shell18::canopy[0].x:1.4;
            auto endPt=[&](double t,double u){
                double inset=.003*(1-u)+(aft?.032*u*(1-u)*cos(t):0.);
                return canopy((edge(t)+(aft?-.015:.015))*(1-u)+end*u,t,inset);
            };
            // A thin rubber seal, polished edge and a broad satin rebate.
            p.strip(at(a,-.005,.003),at(b,-.005,.003),at(b,-.001,.004),at(a,-.001,.004),seal,nylon);
            p.strip(at(a,-.001,.004),at(b,-.001,.004),at(b,.006,.005),at(a,.006,.005),black,seal);
            p.strip(at(a,.006,.005),at(b,.006,.005),at(b,.015,.003),at(a,.015,.003),rgb(0x54585b),rgb(0x393d40));
            for(int j=0;j<4;j++){
                double u=j*.25,v=(j+1)*.25;
                P color=aft?rgb(0x464e54):rgb(0x22272c);
                p.strip(endPt(a,u),endPt(b,u),endPt(b,v),endPt(a,v),color*(1.-.29*u),color*(1.-.29*v));
            }
            p.tri(Part::solid({0,end,shell18::at(end).rim},seal),
                Part::solid(endPt(a,1),nylon),Part::solid(endPt(b,1),nylon));
        }
    }
}
#include "JMControls.hpp"
#include "CockpitOccupant.hpp"
inline constexpr double tapeY=.785;
inline void yarnBase(Part& p){
    auto v=[](double x,double y){
        auto st=shell18::at(y);
        return canopy(y,std::asin(x/st.halfWidth),-.001);
    };
    // The two short ends of the tape curl over the yarn. Thin overlapping
    // strips catch different amounts of light around the little knot.
    constexpr double x[]={-.018,-.016,-.006,-.002,.002,.006,.016,.017};
    constexpr int c[]={0xbebcb1,0xe3dfd5,0xd8d5cb,0xb0a195,0xb5a697,0xe3dfd6,0xd9d7cf,0xbac0bc};
    auto corner=[&](int j,double d){
        double half=j==0||j==7?.006:.010;
        return v(x[j],tapeY+half*d+.034*x[j]);
    };
    for(int j=0;j<7;j++)p.strip(corner(j,-1),corner(j,1),corner(j+1,1),corner(j+1,-1),rgb(c[j]),rgb(c[j+1]));
    p.rod(v(0,tapeY-.009),v(0,tapeY-.015),.0021,rgb(0xb12415),7,.00175);
}
inline void yarn(Part& p,const Flight& f){
    // Relative wind at the tape includes angular velocity about the CG.
    // Resolve it in the tangent plane of the bubble. Zero airspeed lets
    // the yarn fall noseward down the glass, including inverted crossflow.
    double gradient=(shell18::at(tapeY+.005).crown-shell18::at(tapeY-.005).crown)/.01;
    double arm=PilotHead::eye.x+tapeY+f.cgShift;
    double height=shell18::at(tapeY).crown-PilotHead::eye.z;
    double axial=f.tas*cos(f.beta)*cos(f.alpha)-height*f.pitchRate;
    double down=f.tas*cos(f.beta)*sin(f.alpha)-arm*f.pitchRate;
    double forward=(axial-gradient*down)/std::sqrt(1+gradient*gradient);
    double right=f.tas*sin(f.beta)+arm*f.yawRate+height*f.rollRate;
    double speed=std::hypot(forward,right);
    double drag=speed*speed/(speed*speed+14);
    double slip=atan2(-2.7*right*speed-1.4*f.specific.y,forward*speed+1.4*f.specific.z);
    double x=0,y=tapeY-.010;
    P prev=canopy(y,0,-.002);
    constexpr int segments=16;
    constexpr double length=.144/segments;
    for(int j=1;j<=segments;j++){
        double v=j/double(segments),t=f.time-(.16*v/std::max(speed,2.));
        double flutter=sin(37.1*t-5*v)+.47*sin(62.9*t-8*v)+.35*sin(11.8*t-5*v);
        double intensity=.021+.078*f.buffet+.061*f.unsteady;
        double a=slip+sin(slip)*(.52*v-.30)+drag*flutter*intensity*v;
        double dx=sin(a),dy=-cos(a);
        auto surface=[&](double d){
            double w=shell18::at(y+d*dy).halfWidth;
            double angle=asin(std::clamp((x+d*dx)/w,-.99,.99));
            return canopy(y+d*dy,angle,-.0026-.0015*v);
        };
        double ds=length*length/std::max(length,(surface(length)-prev).length());
        P q=surface(ds);
        P base=(q-prev).unit()*.00026;
        P redYarn=rgb(0xff321c);
        p.rod(prev-base,q+base,.00187-.00053*v,redYarn*(.94+.06*sin(2.8*j)),6,-1,j==segments);
        if(j>=segments-3){
            // Loose filaments at the cut end cancel at the root and spread
            // a couple of millimetres only near the end of the tuft.
            P d=Z.cross(q-prev).unit()*.00058;
            double u=j-(segments-3);
            for(double side:{-1.,1.})p.rod(prev+d*(u*side),q+d*((u+1)*side),.00045,redYarn*.93,4,-1,false);
        }
        x+=ds*dx;y+=ds*dy;prev=q;
    }
}
struct Rig {
    std::vector<Part> parts;
    size_t count=0, fasciaEnd=0;
    Part& add(const char* name,Joint joint=fixed,P pivot={}){
        parts.push_back({name,joint,pivot,{}});
        return parts.back();
    }
    Rig(){
        fascia(add("Composite fascia and padded brow"));
        avionics(add("Flight instruments and controls"));
        freshAirControl(add("Panel ventilation pull",freshKnob));
        fcuParts(add("Instrument switch",fcuSwitch,jm(-81,17,-6.3)));
        fcuParts(add("Motor power guard",fcuCover,jm(-37.9,-101,-5)));
        fcuParts(add("Motor power contactor",fcuMain,jm(-37.9,-121,-5.7)));
        fcuParts(add("Sustainer encoder",fcuPower,jm(-90.3,-27,-4)));
        hand(add("Airspeed needle",asiHand,hub(0)),0);
        // The electronic vario draws its moving pointer on the display.
        hand(add("Altitude in feet",feetHand,hub(2)),2);
        hand(add("Thousands of feet",thousandsHand,hub(2)),2,true);
        fasciaEnd=parts.size();
        tub(add("Cockpit shell and seat"));
        for(double s:{-1.,1.})sill(add(s<0?"Port rim and release":"Starboard rim and latch"),s);
        for(double s:{-1.,1.})pocket(add(s<0?"Port map pocket":"Starboard map pocket"),s);
        dv::runners(add("Ventilation hatch"));
        add("DV metalwork",dvHardware);add("Scoop spindle lever",scoopLeaf);
        dv::hardware(parts[parts.size()-2],parts.back());
        canopyFrame(add("Canopy hoop"));
        quadrants(add("Quadrants"));
        towRelease(add("Tow release",towKnob,towSocket()));
        gaiter(add("Column boot",boot,stickFoot));
        controlColumn(add("Control column",stick,stickFoot));
        lever(add("Airbrake",airbrake,brakeRunner));
        lever(add("Flaps",flap,flapRunner));
        gearTrack(add("Gear track and lock pockets"));
        gearHandle(add("Undercarriage",gear,gearStation));
        trimHandle(add("Pitch trim",trim,trimStation));
        for(double s:{-1.,1.}){
            garment(add(s<0?"Left thigh":"Right thigh",s<0?leftThigh:rightThigh),s,false);
            garment(add(s<0?"Left shin":"Right shin",s<0?leftShin:rightShin,{0,.469,0}),s,true);
            shoe(add(s<0?"Left shoe":"Right shoe",s<0?leftShoe:rightShoe,{s*.108,.874,-.557}),s);
        }
        pedalBase(add("Pedal cross tube and adjuster"));
        pedal(add("Left pedal",leftPedal,pedalAxis));
        pedal(add("Right pedal",rightPedal,pedalAxis));
        yarnBase(add("Yaw string tape"));
        // All acrylic surfaces follow the opaque rig, hands and yarn.
        dv::fixedGlass(add("Canopy",glazing));
        add("DV sliding acrylic",dvGlass);add("Opening scoop",scoopGlass);
        dv::sliderGlass(parts[parts.size()-2],parts.back());
        // Bake small changes of tone into the interior mouldings in their
        // neutral pose so they stay attached when a control is moved. Leave
        // glass, atlas lettering, needles and the outside gelcoat alone.
        for(auto& part:parts){
            count+=part.mesh.size();
            if(part.joint>=asiHand)continue;
            for(auto& v:part.mesh)if(v.kind==2){
                auto p=v.p;
                float a=std::sin(23*p.x+37*p.y-18*p.z);
                float b=std::cos(51*p.x-15*p.y+46*p.z+2*a);
                float c=std::sin(85*p.x+121*p.y+70*p.z+3*b);
                float gain=.982f+.019f*a+.024f*b+.018f*c;
                v.c={v.c.x*(gain+.011f),v.c.y*gain,v.c.z*(gain-.009f)};
            }
        }
    }
};
#include "PilotBody.hpp"
inline const Rig& asset(){static const Rig rig;return rig;}
}
