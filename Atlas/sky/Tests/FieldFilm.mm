// Continuous independent camera in the real simulator. The weather,
// seasonal activity, traffic, shadows and animation use flight time.
#define XC_CAPTURE 1
#include "Display.mm"
#include "FlightFrame.hpp"
#include "ReachViews.hpp"
#include "FieldSurface.hpp"
#include "XCFlyover.hpp"
#include "Aircraft.hpp"
#include "Panel.h"
#include "NavComputer.hpp"
#include "FilmPanels.h"
#include "TowStart.hpp"
#include "CloudFlights.hpp"
#include "ShowerStart.hpp"
#include "Trials.hpp"
#include "XCRoutes.hpp"
#include "AirActivity.hpp"
#include "TrailAppearance.hpp"
#include <chrono>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <unistd.h>
#include <cerrno>

namespace film {
using V=Axis;
using Clock=std::chrono::steady_clock;
static double millis(Clock::time_point a){
    return std::chrono::duration<double,std::milli>(Clock::now()-a).count();
}
static void send(int fd,const uint8_t* p,size_t n){
    while(n){
        ssize_t sent=::write(fd,p,n);
        if(sent<0&&errno==EINTR)continue;
        if(sent<=0)std::exit(71);
        p+=sent;n-=sent;
    }
}
static Vec3 packed(V v){return {float(v.x),float(v.y),float(v.z)};}
static V swivel(V v,double a){
    return {v.x*cos(a)+v.y*sin(a),v.y*cos(a)-v.x*sin(a),v.z};
}
struct Take {
    XCProbe p;
    double centre=0,absolute=0,duration=0;
    V eye{},velocity{},subject{},trackVelocity{},trackCurve{};
    double focus=0,arc=0,pan=0,rake=0,bank=0,roll=0;
    int frames=0;
    // The optional sailplane is flown by the actual flight model.
    // Keep the physics grid independent of capture rate and shutter.
    Flight flight{};
    Mesh exterior;
    double rollIn=0.;
    double minClearance=1.e6,minRange=1.e6,maxWidth=0.;
    Controls controls(const Flight& f)const{
        Controls c;
        c.stick=std::clamp((rollIn-f.bank)*1.05-f.rollRate*.57,-.34,.34);
        c.pull=std::clamp(.23*(1./std::max(.8,std::cos(f.bank))-1.)-.14*f.pitchRate,-.08,.15);
        return c;
    }
    Flight advance(Flight& f,double t,const Scene& s)const{
        constexpr double step=1./120.;
        while(f.time+step<=t+1.e-9){
            const double before=f.time;
            f.step(step,controls(f),s.land,p.w);
            if(!(f.time>before)||!std::isfinite(f.time)||f.crashed||f.landing.stopped){
                fprintf(stderr,"Failed trajectory %s at %.3f s, %.2f m AGL\n",p.name.c_str(),f.time,
                   f.z-s.land.height(f.x,f.y));std::exit(19);
            }
        }
        Flight visual=f;
        if(t-f.time>1.e-8)visual.step(t-f.time,controls(visual),s.land,p.w);
        return visual;
    }
    void glide(Scene& s,double seconds){
        auto f=advance(flight,seconds,s);
        auto c=s.cam.eye;
        auto r=s.cam.residual;
        V diff{c.x-f.x+r.x,c.y-f.y+r.y,c.z-f.z+r.z};
        double gap=diff.length(),height=f.z-s.land.height(f.x,f.y);
        minClearance=std::min(minClearance,height);
        minRange=std::min(minRange,gap);
        maxWidth=std::max(maxWidth,9./(gap*s.cam.tanH));
        if(!std::isfinite(height)||height<14||gap<32||!std::isfinite(f.ias)||f.crashed||maxWidth>.475){
            fprintf(stderr,"Inspect glider %s t=%.3f height=%.1f range=%.1f size=%.3f\n",p.name.c_str(),seconds,height,gap,maxWidth);
            std::exit(18);
        }
        V local{diff.dot(f.forward),diff.dot(f.right),-diff.dot(f.up)};
        s.shadow.set(f,s.cam.sun);
        if(s.cam.sun.z>.015)s.shadow.shapeOf(f);else s.shadow.shell.clear();
        s.cabinRight=packed(f.right);s.cabinForward=packed(f.forward);s.cabinUp=packed(f.up);
        s.airOrigin=packed(f.forward*(.78+f.cgShift-local.x)-f.right*local.y+f.up*(.07+local.z));
        drawAircraft(s.wings,f,local,false,0,s.cam.sun,exterior,nullptr,s.portrait(),s.clearCoat);
    }
    bool traced()const{return p.name=="TurnTrace"||p.name=="LiftTrace";}
    bool controlsTour()const{return p.name=="Linkages"||p.name=="Levers"||p.name=="Pedals";}
    bool screen()const{return p.mode=='T'||p.mode=='Q'||traced()||controlsTour()||
                      p.name=="Release"||p.name=="PilotRidge"||p.name=="Updraft"||p.name=="Depart";}
    bool motorGlider()const{return p.name=="Depart"||p.name.rfind("IG",0)==0;}
    bool motorRunway()const{return p.name=="Depart"||p.name.rfind("IGRoll",0)==0;}
    bool released=false;
    std::unique_ptr<FlightFrame> aircraftFrame;
    double flown=0.,lastDial=-1.;
    instrument::Controls computer;
    void pilot(Scene& s,double dt){
        double t=std::max(0.,centre+dt);
        auto& a=*p.session;
        double frame=std::max(0.,t-flown);
        while(t-flown>1.e-9){
            double d=std::min(.05,t-flown);
            if(p.name=="Release"&&flown>=centre-1.2&&!released){
                ++a.ctrl.releaseSerial;released=true;
            }
            if(motorRunway()){
                if(flown<.65-1.e-10)d=std::min(d,.65-flown);
                else a.keys[30]=true;
            }
            if(p.name.rfind("IGStop",0)==0&&!released){
                if(flown<5.-1.e-10)d=std::min(d,5.-flown);
                else{grob::action(a.f,a.ctrl,grob::Command::Motor);released=true;}
            }
            a.advance(d,s.land);flown+=d;
            if(a.outside||a.ended||!std::isfinite(a.f.z))std::exit(21);
        }
        if(traced()){
            a.traceVisibility=1;
            a.driftTrace=dt>0.;
        }
        auto pose=a.displayPose(s.rig.headState,s.rig.presentationLag);
        double u=dt/duration;
        s.rig.zoom=std::max(0.,double(focus));
        if(p.name.find("Zoom")==0){
            // Use the pilot lens itself, with the same exponential scale
            // and limits as the simulator's continuous zoom control.
            auto ease=[](double q){q=std::clamp(q,0.,1.);return q*q*q*(10.+q*(-15.+6.*q));};
            s.rig.zoom*=ease((u+.426)/.305)*ease((.427-u)/.274);
        }
        if(p.name=="Updraft"){
            // Same release and wind as PilotRidge. Continue past the cut
            // in the simulator's level orbit view, looking down far
            // enough to read both slopes and the heading-up wind rose.
            s.rig.orbitAz=(arc+pan*u)*ship::rad;
            s.rig.orbitEl=-(p.tilt+rake*u)*ship::rad;
            s.rig.distance=velocity.x+velocity.y*u;
        }
        double glance=(arc+pan*u)*ship::rad,nod=(p.tilt+rake*u)*ship::rad;
        auto ease=[](double q){q=std::clamp(q,0.,1.);return q*q*q*(10.+q*(-15.+6.*q));};
        const bool tall=s.rig.aspect<1.;
        // Use the native lens before rendering, leaving the overlays at
        // their original legible size on the tall sensor.
        if(tall&&s.rig.mode==ViewMode::Pilot&&!motorGlider()&&p.name!="PassPortTwo"){
            double crop=controlsTour()?.50:traced()?.29:p.name=="Instrument"?.25:.368;
            if(p.name.rfind("Zoom",0)==0)crop*=1.-s.rig.zoom/.9;
            s.rig.zoom+=crop;
            nod+=ship::rad*(controlsTour()?16.5:p.name=="Instrument"?9.:traced()?8.:9.5)*crop/.368;
            if(controlsTour())glance-=12.*ship::rad;
        }
        const bool greeting=p.name.rfind("WaveTennyson",0)==0;
        const bool upward=p.name=="Skyward";
        V walker{-69505.0+dt*.79,-22681.0-dt*.586,146.8};
        activity::Air::Track transfer;
        if(upward||greeting){
            V centreOfInterest;
            double follow,lens;
            if(upward){
                // A scripted crossing by the simulator's twin turboprop.
                // Independent track at 115 m/s. The pilot follows it briefly.
                transfer.role=activity::Air::Turboprop;
                transfer.serial=777;transfer.age=t;transfer.speed=115.;transfer.fade=1.;
                transfer.direction=airside::heading(229.*ship::rad);
                transfer.point=eye+airside::heading(p.yaw*ship::rad)*462.+V{0,0,572.}
                                    +transfer.direction*((dt-.7)*transfer.speed);
                centreOfInterest=transfer.point;
                follow=ease((u+.41)/.406);
                lens=ease((u+.224)/.455);
                s.rig.zoom+=(1.41-s.rig.zoom)*lens;
                s.rig.fov=p.fov-16.*lens;
            }else{
                // Watch the eastbound ramblers pass the Tennyson memorial.
                // Their gesture depends on the real aircraft position.
                lens=ease((u+.448)/.439)*(1.-.59*ease((u-.282)/.212));
                follow=.14+.86*ease((u+.52)/.406);
                centreOfInterest=walker+V{-.85,.42,1.27+(1.-lens)*3.6};
                s.rig.zoom+=(1.45-s.rig.zoom)*lens;
                s.rig.fov=p.fov+(32.-p.fov)*lens;
            }
            V ray=centreOfInterest-V{pose.x,pose.y,pose.z};
            double yaw=atan2(ray.dot(pose.right),ray.dot(pose.forward));
            double elevation=asin(std::clamp(ray.dot(pose.up)/ray.length(),-1.,1.))+8.*ship::rad;
            glance+=(yaw-glance)*follow;
            nod+=(elevation-nod)*follow;
        }
        if(p.name=="Instrument"||p.name=="Navigation"){
            auto ease=[](double v){v=std::clamp(v,0.,1.);return v*v*(3.-2.*v);};
            double elapsed=dt+.5*duration;
            s.rig.navMix=.61*ease((elapsed-.14)/.70)*ease((duration-elapsed-.06)/.61);
        }
        if(aircraftFrame){
            if(s.rig.mounted){
                // Camera and aim are rigid-body coordinates in metres. An
                // orbit and a travelling offset are both continuous in time.
                s.rig.cameraPoint=swivel(velocity+subject*u,arc*u*ship::rad);
                s.rig.cameraAim={-.66+pan*u,bank+roll*u,.075+rake*u};
            }else{
                a.look=(arc+pan*u)*ship::rad;
                a.elevation=(p.tilt+rake*u)*ship::rad;
            }
            bool refresh=a.f.time-lastDial>=.062;
            aircraftFrame->prepare(s,a,computer,refresh,std::min(.1,frame),true,true,&pose);
            if(refresh)lastDial=a.f.time;
            return;
        }
        s.prepare(pose,a.air,glance,std::min(.1,frame),nod,a.ctrl);
        if(upward){
            airside::Frame placement{transfer.point,229.*ship::rad,.021,-.06};
            Mesh aircraft;
            activity::Air::geometry({aircraft,placement,{s.cam.sun.x,s.cam.sun.y,s.cam.sun.z}},transfer,2);
            // Transparent cockpit vertices must remain last.
            s.moving.insert(s.moving.begin()+s.actorEnd,aircraft.begin(),aircraft.end());
        }
        if(greeting){
            Mesh walkers;
            auto height=[&](V pt){
                auto tile=s.district.find(pt.x,pt.y);
                if(!tile)return double(s.land.meshHeight(pt.x,pt.y));
                const double h=tile->pitch(),x=tile->x+h*floor((pt.x-tile->x)/h),y=tile->y+h*floor((pt.y-tile->y)/h);
                const double u=(pt.x-x)/h,v=(pt.y-y)/h;
                auto z=[&](double i,double j){return tile->nodeHeight(i,j,s.land);};
                return u+v<=1?(1-u-v)*z(x,y)+u*z(x+h,y)+v*z(x,y+h):
                    (u+v-1)*z(x+h,y+h)+(1-v)*z(x+h,y)+(1-u)*z(x,y+h);
            };
            auto person=[&](V pt,int colour){
                pt.z=height(pt)+.012;
                const V dir=V{.79,-.586,0.}.unit();
                auto slope=[&](V d){return height(pt+d*.5)-height(pt-d*.5);};
                double range=(pt-airside::xyz(s.cam.eye)).length();
                Life::trail(walkers,pt,{dir.x,dir.y,slope(dir)},14.+dt*.984,
                    trailfit::withRole(colour,trailfit::Rambler),false,range,1.,
                    slope({dir.y,-dir.x,0}),V{s.cam.sun.x,s.cam.sun.y,s.cam.sun.z},&s,.984);
            };
            person(walker,31);person(walker+V{-1.89,-.32,0},9);
            s.moving.insert(s.moving.begin()+s.actorEnd,walkers.begin(),walkers.end());
            s.actorEnd+=walkers.size();
        }
        if(a.ridgeGuide)s.ridgeGuide.update(s.land,a.air,pose,true);
        if(a.f.time-lastDial>=.079){
            updateDials(s.dials,a.f,&s.land,&a,&computer,&s.contacts);
            lastDial=a.f.time;
        }
    }
    bool read(const std::string& row,int width,int fps,Scene& s){
        std::istringstream fields(row);
        double e,n;
        if(!(fields>>p.name>>e>>n>>p.alt>>p.yaw>>p.tilt>>p.fov>>p.day>>p.hour>>p.mode
                   >>centre>>absolute>>duration>>velocity.x>>velocity.y>>velocity.z
                   >>focus>>subject.x>>subject.y>>subject.z>>arc>>pan>>rake>>bank>>roll))return false;
        frames=std::lround(duration*fps);
        if(frames<1||frames>fps*60||p.day<1||p.day>365||p.fov<20||p.fov>110)return false;
        p.width=width;p.e=e;p.n=n;
        eye={e-502000.,n-108000.,absolute};
        if(!s.land.within(eye.x,eye.y))return false;
        double level=s.land.height(eye.x,eye.y);
        if(absolute< -1500.)eye.z=level+p.alt;
        p.start(s,eye.z-p.alt);
        if(p.mode=='P'&&centre<duration*.5)return false;
        if(p.mode=='P'){
            auto& a=*p.session;
            if(traced()||controlsTour()){
                a=Session{};
                if(!trials::generate(a,s.land,traced()?9:8))return false;
                if(traced()&&!a.seekReplay(67.))return false;
                s.history=&a;
                if(controlsTour()){s.rig.cutaway=true;s.rig.showPedals=true;}
                a.setPaused(false);
            }
            if(p.name=="Aerotow"||p.name=="Climb"||p.name=="Behind"||p.name=="Release"){
                p.w.from=265.*ship::rad;p.w.speed=7.;p.w.turbulence=.45;
                auto tow=towing::start(s.land,p.w,towing::Local);
                a.setup={true,p.w,tow,"Lasham",0};a.reset();a.setPaused(false);
                if(p.name=="Behind")s.rig.mode=ViewMode::Robin;
            }
            if(p.name=="Instrument"||p.name=="Navigation"){
                computer.task.points=xc::circuits[2].points;
                computer.overview=true;computer.target=instrument::lashamIndex;
                s.rig.navFocus=true;
            }
            if(p.name=="PilotRidge"||p.name=="Guide"||p.name=="Updraft")a.ridgeGuide=true;
            if(p.name=="Updraft")s.rig.mode=ViewMode::Orbit;
            if(motorRunway()){
                p.w.from=265*ship::rad;p.w.speed=4.;p.w.turbulence=.25;
                auto plane=grob::runway(s.land,p.w,a.ctrl,grob::Start::Runway,{153.,52.});
                a.aircraft.selected=true;a.aircraft.payload=plane.tourer.load;
                a.setup={true,p.w,plane,"Lasham RW27",0};
                a.reset(&s.land);a.setPaused(false);a.electricalPanel=true;
            }
            if(motorGlider()){
                if(!motorRunway()){
                    a.aircraft.selected=true;
                    a.aircraft.payload={153.,52.};
                    a.aircraft.air=p.name.rfind("IGSail",0)==0?grob::Start::Sail:grob::Start::Cruise;
                    a.reset(&s.land);a.setPaused(false);
                }
                if(!a.f.isGrob())return false;
                aircraftFrame=std::make_unique<FlightFrame>();
                if(velocity.length()>4.){s.rig.mode=ViewMode::Rigid;s.rig.mounted=true;}
                s.clearCoat=true;s.indexedHands=true;
            }
            if(p.name=="SlopeMotor"||p.name=="SlopeSail"){
                a.aircraft.selected=true;
                a.aircraft.air=p.name=="SlopeMotor"?grob::Start::Cruise:grob::Start::Sail;
                a.reset(&s.land);a.setPaused(false);
            }
            if(p.name=="Shower"){
                if(!sunward::shower(a,s.land))return false;
                a.reset();a.setPaused(false);
            }
            s.rig.fov=p.fov;
        }
        if(p.mode=='N'){
            // Native weather examples. The eye path and the cloud state
            // share the date, phase and position of the normal release.
            int example=int(subject.z);
            if(example<0||example>=cloudflights::count)return false;
            auto preset=cloudflights::starts[example];
            fronts::apply(p.w,preset.pattern);p.w.ordinal=172;p.w.epoch=preset.epoch;p.w.seed=17;
        }
        if(p.mode=='Q'){
            if(p.name=="ClearSky"){p.w.day=soaring::Blue;p.w.moisture=-.0016;}
            if(p.name=="Squall")fronts::apply(p.w,fronts::Showers);
            if(p.name=="Thunder")fronts::apply(p.w,fronts::Thunder);
            if(p.name=="Deck")fronts::apply(p.w,fronts::Stratus);
            if(p.name=="Towering")fronts::apply(p.w,fronts::Strong);
            p.w.ordinal=p.day;p.w.seed=17;
        }
        if(p.mode=='D'){
            fronts::apply(p.w,fronts::Strong);p.w.seed=17;p.w.ordinal=p.day;
            p.w.epoch=(p.hour-12.)*3600.;
        }
        if(p.mode=='A'){p.w.from=270.*ship::rad;p.w.speed=8.5;}
        if(p.mode=='E'||p.mode=='W'){
            p.w=Weather{};p.w.ordinal=p.day;
            p.w.from=(p.mode=='E'?90.:270.)*ship::rad;p.w.speed=7.;
        }
        if(p.mode=='J'){
            p.w=Weather{};p.w.ordinal=p.day;p.w.speed=4.85;p.w.from=4.31;p.w.moisture=-.00031;
        }
        if(p.mode=='B'||p.mode=='L'){
            p.w=Weather{};p.w.ordinal=p.day;p.w.speed=6.5;
            if(p.mode=='L'){p.w.speed=3.6;p.w.thermal=3.2;}
        }
        if(p.mode=='H'){
            // Start a real, unobtrusive fly-by behind the camera, with the
            // nearest party facing us. Its position drives any response.
            flight=startFlight(0,p.w);
            double bearing=p.yaw*ship::rad;
            flight.x=eye.x-std::sin(bearing)*238.;
            flight.y=eye.y-std::cos(bearing)*238.;
            flight.z=eye.z+72.;
            for(int i=0;i<=12;++i){
                double d=i*13.;
                auto x=flight.x+std::sin(bearing)*d,y=flight.y+std::cos(bearing)*d;
                flight.z=std::max(flight.z,s.land.height(x,y)+48.);
            }
            flight.hdg=bearing;flight.setAxes();
            flight.tas=flight.ias/std::sqrt(ship::sigma(flight.z));
        }
        if(p.mode=='F'){
            double heading,angle,horizontal,vertical;
            if(!(fields>>heading>>angle>>horizontal>>vertical)||focus<=0||centre<duration*.5||centre>20.)return false;
            s.rig.mode=ViewMode::Chase;
            auto mid=camera(0);
            V aim=eye+V{mid.front.x,mid.front.y,mid.front.z}*focus+
                V{mid.right.x,mid.right.y,mid.right.z}*horizontal+V{mid.up.x,mid.up.y,mid.up.z}*vertical;
            V release=aim-subject*centre;
            rollIn=angle*ship::rad;
            for(int i=0;i<3;++i){
                flight=startFlight(0,p.w);
                flight.x=release.x;flight.y=release.y;flight.z=release.z;
                flight.hdg=heading*ship::rad;flight.bank=rollIn;
                flight.tas=flight.ias/std::sqrt(ship::sigma(flight.z));flight.setAxes();
                if(i==2)break;
                auto probe=flight;
                auto here=advance(probe,centre,s);
                release=release+(aim-V{here.x,here.y,here.z});
            }
            if(p.name.rfind("Sweep",0)==0||p.name.rfind("Reach",0)==0){
                // Fit a smooth dolly to the actual wind-corrected turn.
                // This avoids chasing every movement in turbulence and
                // leaves the pilot a little space to fly into the frame.
                auto probe=flight;
                auto point=[&](double time){
                    auto pose=advance(probe,time,s);
                    return V{pose.x,pose.y,pose.z};
                };
                const double half=duration*.5;
                const V first=point(centre-half),middle=point(centre),last=point(centre+half);
                trackVelocity=((last-first)*(1./duration)-subject)*.81;
                trackCurve=(first+last-middle*2.)*(.405/(half*half));
            }
        }
        return std::isfinite(eye.z);
    }
    // World-space dolly with an optional simultaneous orbit about a
    // moving focus. Use a constant lens. Camera travel never changes
    // the speed or direction of the simulation underneath it.
    ViewCam camera(double dt)const{
        const double u=dt/duration;
        double yaw=p.yaw*ship::rad,pitch=p.tilt*ship::rad;
        V pos=eye+velocity*dt;
        if(focus>0.){
            V target=eye+V{sin(yaw)*cos(pitch),cos(yaw)*cos(pitch),sin(pitch)}*focus+subject*dt;
            V ray=swivel(target-pos,arc*ship::rad*u);
            pos=target-ray;
            yaw=atan2(ray.x,ray.y);
            pitch=atan2(ray.z,hypot(ray.x,ray.y));
        }
        pos=pos+trackVelocity*dt+trackCurve*(dt*dt);
        yaw+=pan*u*ship::rad;pitch+=rake*u*ship::rad;
        double angle=(bank+roll*u)*ship::rad;
        V right{cos(yaw),-sin(yaw),0.};
        V front{sin(yaw)*cos(pitch),cos(yaw)*cos(pitch),sin(pitch)};
        right=right*cos(angle)-right.cross(front)*sin(angle);
        ViewCam cam{};
        cam.eye=packed(pos);cam.front=packed(front);
        cam.residual=packed(pos-V{cam.eye.x,cam.eye.y,cam.eye.z});
        cam.right=packed(right);cam.up=packed(right.cross(front));
        cam.tanH=tan(p.fov*ship::rad*.5);
        return cam;
    }
};
// Integrate real subframes in light space. No synthetic intermediate
// frames. Samples at 50 fps and half a frame of exposure give 10 ms.
struct Exposure {
    std::vector<uint8_t> pixels;
    std::vector<uint32_t> sum;
    uint16_t toLight[256];
    uint8_t fromLight[65536];
    Exposure(size_t n,int taps):pixels(n),sum(taps>1?n:0){
        for(int i=0;i<256;i++){
            double c=i/255.;
            toLight[i]=std::lround((c<=.04045?c/12.92:pow((c+.055)/1.055,2.4))*65535.);
        }
        for(int i=0;i<65536;i++){
            double v=i/65535.;
            fromLight[i]=std::lround((v<=.0031308?12.92*v:1.055*pow(v,1./2.4)-.055)*255.);
        }
    }
    void add(int idx,int count){
        if(count==1)return;
        if(!idx){
            for(size_t i=0;i<pixels.size();i++)sum[i]=toLight[pixels[i]];
        }else if(idx+1==count){
            for(size_t i=0;i<pixels.size();i++)pixels[i]=fromLight[(sum[i]+toLight[pixels[i]]+count/2)/count];
        }else{
            for(size_t i=0;i<pixels.size();i++)sum[i]+=toLight[pixels[i]];
        }
    }
};
} // namespace film

int main(int argc,char** argv){@autoreleasepool{
    using namespace film;
    if(argc!=9&&argc!=10)return 2;
    int fd=std::atoi(argv[4]),w=std::atoi(argv[5]),h=argc>9?std::atoi(argv[9]):w*9/16;
    int fps=std::atoi(argv[6]),stride=std::atoi(argv[7]),taps=std::atoi(argv[8]);
    if(h<360||h>4096||h%2||!(h==w*9/16||h*9==w*16))return 3;
    if(fd<1||w<360||w>3840||w%2||fps<20||fps>120||taps<1||taps>12||stride<0)return 3;
    [NSApplication sharedApplication];
    FilmStage* stage=nullptr;
    auto s=filmScene(stage);
    if(!s->load(argv[1],false))return 4;
    xcFixture=[NSString stringWithUTF8String:argv[1]];
    auto gpu=MTLCreateSystemDefaultDevice();
    if(!gpu)return 5;
    FlightMetal *view=[[FlightMetal alloc]initWithFrame:NSMakeRect(0,0,1280,720) device:gpu];
    if(![view setup:*s])return 6;
    s->parkSoftware();
    std::ifstream list(argv[2]);
    std::ofstream metrics(argv[3]);
    if(!list||!metrics)return 7;
    metrics<<"name,frame,time,e,n,z,agl,detail,page,texture,triangles,actors,aircraft,gpu_ms,wall_ms,mean,clip\n";
    metrics<<std::fixed<<std::setprecision(5);
    Exposure image(size_t(w)*h*4,taps);
    std::string row;
    while(std::getline(list,row)){
        if(row.empty()||row[0]=='#')continue;
        Take take;
        if(!take.read(row,w,fps,*s)){fprintf(stderr,"Invalid take %s\n",row.c_str());return 8;}
        // Both formats share the same clock. Selected pilot views adjust
        // the physical lens and gaze inside pilot() before projection.
        CastLight::wideFilmBand=take.p.name=="ReachBlack"||take.p.name.rfind("WaveTennyson",0)==0;
        s->rig.aspect=double(w)/h;
        s->rig.lensAspect=16./9.;
        if(take.screen()){
            auto& p=take.p;
            startFilmScene(*stage,{p.name,p.mode,take.eye.x,take.eye.y,take.eye.z,
                p.yaw*ship::rad,p.tilt*ship::rad,p.fov,take.focus,take.pan*ship::rad,
                p.hour*3600.,take.subject.x,p.w,double(w)/h});
        }
        auto start=Clock::now();
        int emitted=0,miss=0;
        double lowest=1e7,highest=-1e7,last=0.,change=0.;
        const int warm=stride==1?18:11;
        for(int j=-warm;j<take.frames;j++)@autoreleasepool{
            if(j>=0&&(!stride?(j!=0&&j!=take.frames/2&&j+1!=take.frames):(j%stride!=0)))continue;
            auto tic=Clock::now();
            int samples=j<0||take.screen()?1:taps;
            double elapsed=0.;
            const double dt=(std::max(0,j)+.5)/fps-take.duration*.5;
            for(int k=0;k<samples;k++)@autoreleasepool{
                const double t=dt+(.5*((k+.5)/samples-.5))/fps;
                auto cam=take.camera(t);
                if(!s->land.within(cam.eye.x,cam.eye.y))return 9;
                [view readAhead:*s];
                if(take.p.mode=='P')take.pilot(*s,t);
                else if(take.p.mode=='Q')filmWeather(*stage,t/take.duration+.5);
                else if(take.p.mode=='H'){
                    auto aircraft=take.advance(take.flight,.5*take.duration+t,*s);
                    s->watchFlight(cam,s->rig.aspect,take.p.w,take.centre+t,false,false,&aircraft);
                    if(s->cam.sun.z>.015)s->shadow.shapeOf(aircraft);else s->shadow.shell.clear();
                }else if(take.p.mode=='D'){
                    // Run the weather clock forward at the chosen multiple.
                    // Sun angle, cloud birth, drift and decay use that clock.
                    double seconds=take.centre+t*take.subject.x;
                    s->observe(cam,s->rig.aspect,take.p.w,seconds,false,false);
                }else s->observe(cam,s->rig.aspect,take.p.w,take.centre+t,false,take.p.mode=='C');
                cam=s->cam;
                if(s->district.faults)return 10;
                if(j==-warm)s->photos.update(cam.eye.x,cam.eye.y,true);
                if(j< -warm+5)continue;
                if(take.p.mode=='F')take.glide(*s,take.centre+t);
                [view capture:*s size:CGSizeMake(w,h)];
                if(j<0)continue;
                elapsed+=xcGpuMS;
                [xcResult getBytes:image.pixels.data() bytesPerRow:w*4 fromRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0];
                image.add(k,samples);
            }
            if(j<0)continue;
            if(take.screen()){
                if(take.p.mode=='P')filmFlight(*stage,*take.p.session);
                filmOverlay(*stage,dt/take.duration+.5,image.pixels.data(),w,h);
            }
            auto eye=s->cam.eye;
            auto tile=s->district.find(eye.x,eye.y);
            int a=int(floor((eye.x-xc::west)/xc::step)),b=int(floor((eye.y-xc::south)/xc::step));
            bool texture=!s->photos.mapped(a,b)||s->photos.find(a,b);
            bool detail=gb::detailed(eye.x,eye.y);
            double agl=eye.z-s->land.height(eye.x,eye.y);
            lowest=std::min(lowest,agl);highest=std::max(highest,agl);
            if(!texture||(detail&&!tile)||!std::isfinite(agl)||agl<1.)++miss;
            int n=0,blown=0;double mean=0;
            for(int i=0;i<w*h;i+=47){
                auto q=image.pixels.data()+4*i;
                double g=(q[0]+q[1]*2.+q[2])*.25;
                mean+=g;blown+=g<1||g>254;++n;
            }
            mean/=n;
            if(emitted)change=std::max(change,std::abs(last-mean));
            last=mean;
            metrics<<take.p.name<<','<<j<<','<<take.centre+dt<<','<<eye.x+502000.<<','<<eye.y+108000.<<','<<eye.z<<','<<agl
                   <<','<<detail<<','<<(tile?tile->id:-1)<<','<<texture<<','<<xcLocalVertices/3<<','<<(s->actorEnd-s->actorBegin)/3
                   <<','<<unsigned(s->trafficSky.count)<<','<<elapsed/samples<<','<<millis(tic)<<','<<mean<<','<<double(blown)/n<<'\n';
            film::send(fd,image.pixels.data(),image.pixels.size());
            ++emitted;
        }
        if(take.screen())closeFilmScene(*stage);
        s->history=nullptr;
        metrics.flush();
        if(take.p.mode=='F')fprintf(stderr,"Glider %s clearance %.2f m camera %.2f m span bound %.3f final %.1f m/s bank %.1f degrees\n",
            take.p.name.c_str(),take.minClearance,take.minRange,take.maxWidth,take.flight.ias,take.flight.bank/ship::rad);
        fprintf(stderr,"%s %d frames %.2f s AGL %.1f..%.1f change %.3f misses %d faults %u\n",
            take.p.name.c_str(),emitted,millis(start)/1000.,lowest,highest,change,miss,unsigned(s->district.faults));
        if(s->district.faults||(miss&&stride==1))return 11;
    }
    close(fd);
    return 0;
}}
