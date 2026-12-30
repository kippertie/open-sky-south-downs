#pragma once
#include "Airframe.hpp"
#include "Mesh.hpp"
#include "PilotHead.hpp"
#include "JMMould.hpp"
#include "GrobShell.hpp"

enum class ViewMode { Pilot, Chase, Rigid, Orbit, Ground, Wingtip, Pass, Tripod, Robin };

// A cut is addressed by tape time. Store no pointers to a previous tape.
struct Stand {
    Axis foot{},aim{},sight{};
    double lens=46.,duration=-1.,shape=0.,yaw=0.,pitch=0.,trim=0.;
    int cut=-1,count=0;
    bool fixed=false,held=false;
    double angle()const{return std::clamp(lens+trim,16.,92.);}
    void frame(double dx,double dy){
        yaw=std::remainder(yaw+.002*dx*angle()/45.,2.*M_PI);
        pitch=std::clamp(pitch-.002*dy*angle()/45.,-1.5,1.5);
    }
};

// Maximum tree height in each terrain cell. Populate once from the trees
// actually drawn. A ground observer should have a clear line of sight
// without elevating the camera above the woods.
struct ObserverCover {
    std::vector<uint8_t> cells;
    void reset(const Land &land) { cells.assign(size_t(land.nx)*land.ny,0); }
    void addTree(const Land &land,double x,double y,double h) {
        const double radius=.55*h+1.;
        const int left=std::max(0,int((x-radius)/land.cell));
        const int right=std::min(land.nx-1,int((x+radius)/land.cell));
        const int bottom=std::max(0,int((y-radius)/land.cell));
        const int top=std::min(land.ny-1,int((y+radius)/land.cell));
        const auto height=uint8_t(std::ceil(std::clamp(h,0.,255.)));
        for(int j=bottom;j<=top;++j) for(int i=left;i<=right;++i) {
            auto &cell=cells[j*land.nx+i];
            cell=std::max(cell,height);
        }
    }
    double height(const Land &land,Axis p) const {
        const int i=int(p.x/land.cell), j=int(p.y/land.cell);
        if (cells.empty() || i<0 || j<0 || i>=land.nx || j>=land.ny) return 0.;
        return cells[j*land.nx+i];
    }
};

struct ViewRig {
    ViewMode mode=ViewMode::Pilot;
    Stand stand;
    bool roadside()const{return mode==ViewMode::Pass||mode==ViewMode::Tripod;}
    bool replayOnly()const{return roadside()||mode==ViewMode::Robin;}
    ViewMode nextMode(int step,bool review,bool tow=false)const{
        constexpr ViewMode list[]={ViewMode::Pilot,ViewMode::Chase,ViewMode::Rigid,ViewMode::Orbit,
                                   ViewMode::Robin,ViewMode::Pass,ViewMode::Tripod,ViewMode::Ground,ViewMode::Wingtip};
        constexpr int count=sizeof list/sizeof *list;
        int k=0;
        while(k<count&&list[k]!=mode)++k;
        do{k=(k+count+step)%count;}while((!review&&(k==5||k==6))||((!review||!tow)&&k==4));
        return list[k];
    }
    PilotHead headState;
    double presentationLag=0; // visual time only, clear before a non-flight view
    Axis head{}; // cockpit mesh convention: right / forward / up from neutral eye
    // A camera recorder can hold the lens and its focus pull fixed while
    // exposing a taller or shorter sensor. Frustum culling uses actual aspect.
    double lensAspect=0.;
    double headScale=1., height=0., fore=0., fov=80., zoom=0., aspect=16./9;
    double orbitAz=-.67, orbitEl=.24, distance=18.; // radians, radians, metres

    // An independent camera for the replay. Its bearing is relative to
    // the tug, so a backwards seek shows exactly the same aspect.
    double robinAz=-.88,robinEl=.23,robinDistance=15.5;

    // Desk calibration represents the physical width of this window, not
    // an assumed monitor DPI. Keep it independent of camera translation.
    double screenWidth=0.,eyeDistance=0.;
    bool followShadow=false;
    bool instruments=false,cutaway=false,showPedals=false;
    double glance=0,skyMix=0;
    bool skyHeld=false;
    // Close inspection in the aircraft drawing frame, outside the normal view cycle.
    bool mounted=false;
    Axis cameraPoint{},cameraAim{},inspectionOffset{};
    bool navFocus=false;
    double navMix=0;
    static double horizontalAngle(double width,double distance){
        return (width>0&&distance>0)?2.*std::atan2(.5*width,distance)/ship::rad:80.;
    }
    bool calibrate(double width,double distance){
        const double theta=horizontalAngle(width,distance);
        if(!std::isfinite(width)||!std::isfinite(distance)||width<=0||distance<=0||theta<24.||theta>105.)return false;
        fov=theta; screenWidth=width; eyeDistance=distance;return true;
    }
    void setFov(double value){screenWidth=eyeDistance=0.; fov=std::clamp(value,24.,105.);}
    void stepGlance(double dt,bool paused){
        double sky=skyHeld&&mode==ViewMode::Pilot&&!navFocus&&!cutaway?1.:0.;
        skyMix=paused?sky:skyMix+(sky-skyMix)*(-std::expm1(-12.*std::clamp(dt,0.,.12)));
        if(std::abs(skyMix-sky)<.0001)skyMix=sky;
        const double target=(instruments&&mode==ViewMode::Pilot)?1.:0.;
        glance=paused?target:glance+(target-glance)*(-std::expm1(-15.*std::clamp(dt,0.,.12)));
        if(std::abs(glance-target)<.0001)glance=target;
        const double computer=navFocus&&mode==ViewMode::Pilot&&!cutaway?1.:0.;
        navMix=paused?computer:navMix+(computer-navMix)*(-std::expm1(-18.*std::clamp(dt,0.,.12)));
        if(std::abs(navMix-computer)<.0001)navMix=computer;
    }

    static const char *label(ViewMode mode) {
        switch (mode) {
            case ViewMode::Pilot:   return "Pilot";
            case ViewMode::Chase:   return "Chase";
            case ViewMode::Rigid:   return "Rigid chase";
            case ViewMode::Orbit:   return "Orbit";
            case ViewMode::Robin:   return "Robin";
            case ViewMode::Ground:  return "Telephoto";
            case ViewMode::Pass:    return "Ground pan";
            case ViewMode::Tripod:  return "Tripod";
            case ViewMode::Wingtip: return "Wingtip";
        }
        return "";
    }

    void adjustOrbit(double dx,double dy) {
        if(mode==ViewMode::Robin){
            robinAz=wrap(robinAz+.005*dx);robinEl=std::clamp(robinEl-.005*dy,-1.43,1.43);
            return;
        }
        orbitAz=wrap(orbitAz+.005*dx);
        orbitEl=std::clamp(orbitEl-.005*dy,-1.48,1.48);
    }
    void scroll(double steps) {
        if(mode==ViewMode::Robin)robinDistance=std::clamp(robinDistance*std::exp(.08*steps),7.5,160.);
        if(roadside())stand.trim=std::clamp(stand.angle()+steps*2.,16.,92.)-stand.lens;
        if (mode==ViewMode::Chase || mode==ViewMode::Rigid || mode==ViewMode::Orbit)
            distance=std::clamp(distance*std::exp(.08*steps),5.,90.);
    }
    // The recorded head state and user adjustments survive a camera cut.
    void reset() { valid=false;stand=Stand{}; }

    // Return the camera position from the actual CG in forward / right /
    // down coordinates. The renderer uses world ENU.
    template<class Camera>
    Axis update(Camera &cam,const Flight &f,const Land &land,double look,double elevation,double /*wallDt*/,
                const ObserverCover *cover=nullptr,Vec3* residual=nullptr) {
        Axis forward=f.forward, right=f.right, up=f.up;
        if (forward.dot(forward)<.5) {
            Flight start=f;
            start.setAxes();
            forward=start.forward; right=start.right; up=start.up;
        }
        auto world=[&](Axis a) { return forward*a.x+right*a.y-up*a.z; };
        auto local=[&](Axis a) { return Axis{a.dot(forward),a.dot(right),-a.dot(up)}; };
        auto terrain=[&](Axis p) { return (land.nx>1 && land.ny>1) ? land.height(p.x,p.y) : 0.; };
        const Axis cg{f.x,f.y,f.z}, vertical{0,0,1};
        const Axis centre=cg+forward*f.cgShift; // fixed nominal mesh origin
        const double sampleTime=f.time-presentationLag;
        const double elapsed=std::abs(sampleTime-lastTime);
        const bool entering=!valid || mode!=lastMode;
        const bool cut=entering || elapsed>.5 || (centre-lastCentre).length()>70.;
        // Chase and observer damping follow flight time. Slow replay can
        // render a sample multiple times, without advancing its camera.
        const double h=cut ? 0. : elapsed;
        valid=true; lastMode=mode; lastTime=sampleTime; lastCentre=centre;

        const double shape=std::clamp(lensAspect>0?lensAspect:aspect,.5,3.);
        const double d=std::clamp(distance,5.,90.);
        Axis eye, front, lateral;
        double tanH;
        head={};
        if (mode==ViewMode::Pilot) {
            const double motion=std::clamp(headScale,0.,1.5);
            const Axis move=headState.offset*motion;
            head={.078*std::sin(look)+move.y,
                  .054*(1.-std::cos(look))-.042*std::sin(elevation)+std::clamp(fore,-.08,.06)+move.x,
                  .012*std::sin(elevation)+std::clamp(height,-.05,.045)-move.z};
            // Intro to the pilot inspection replay only. Position and
            // zoom come from replay time and therefore scrub both ways.
            double close=cutaway&&showPedals?std::clamp((4.25-f.time)/1.15,0.,1.):0.;
            close=close*close*(3.-2.*close);
            double release=cutaway&&showPedals?std::clamp((f.time-18.73)/.76,0.,1.):0.;
            release=release*release*(3.-2.*release);
            // Anticipate the last reach in the pilot test, keeping the
            // right hand in frame. Never override live pilot gaze.
            look-=.195*release;
            elevation+=.14*release;
            // Eye translation from turning the neck and small changes of
            // posture. Use simulation time so pause and replay stay locked.
            double active=motion*std::clamp(f.time*.75,0.,1.)*(1.-navMix)*(cutaway?0.:1.);
            double breath=std::sin(f.time*1.47+.16*std::sin(.52*f.time));
            head=head+Axis{.0042*std::sin(1.02*f.time)+.012*std::sin(look),
                           .0048*breath+.0022*std::sin(2.11*f.time),
                           .0028*breath+.0015*std::sin(.69*f.time)}*active;
            // A seated pilot looks just past the compass on aerotow.
            // Ease back into the seat on release. Independent of head shake
            // strength. A side glance and the close instrument view retain
            // their usual mounting and eye box.
            if(f.tow.destination!=towing::None&&!cutaway){
                double u=f.tow.engaged()?1.:std::clamp(1.-(f.time-f.tow.detached)/2.25,0.,1.);
                double ahead=std::clamp(1.-(std::abs(look)-.23)/.75,0.,1.);
                double lean=u*u*(3.-2.*u)*ahead*ahead*(3.-2.*ahead)*(1.-navMix)*(1.-skyMix);
                head.x+=(-.088-head.x*.34)*lean;
                head.z+=(.028-std::max(0.,head.z)*.6)*lean;
                head.y+=.009*lean;
            }
            head=head+inspectionOffset;
            if(cutaway)head=head+Axis{0,-.012+.35*close,.050};
            if(f.isGrob())eye=centre+world({grob::eyeX+head.y,grob::eyeY+head.x,-grob::eyeZ-head.z});
            else eye=centre+world(PilotHead::eye+Axis{lak17::dx+head.y,head.x,-lak17::dz-head.z});

            // Apply the small neck rotation in the airframe, independently
            // of gaze. Only the deliberate upwards glance compensates bank.
            // A glance towards the cloud overhead. Keep the original gaze,
            // lens and stick position intact. Allow for the bank of a turn.
            const double sky=cutaway||navFocus?0.:skyMix*skyMix*(3.-2.*skyMix);
            double pitch=elevation-(cutaway?48.-4.*close:(f.isGrob()?7.8+18.0*glance:8.0+17.0*glance))*ship::rad;
            pitch+=(59.*ship::rad-pitch)*sky;
            const Axis tilt=headState.angle*motion;
            const Axis gaze{std::cos(look)*std::cos(pitch),std::sin(look)*std::cos(pitch),-std::sin(pitch)};
            front=world(rotated(gaze,tilt));
            lateral=world(rotated({-std::sin(look),std::cos(look),0},tilt));
            const double normal=std::tan(std::clamp(fov,24.,105.)*ship::rad*.5)*
                                (screenWidth>0.?1.:std::max(1.,shape/1.82));
            const double panel=std::min(normal,std::max(.51,.302*shape));
            tanH=cutaway?std::max(.84,shape*.481)*(1.-.416*close-.241*release):normal+(panel-normal)*glance;
            if(sky>0){
                // Move the sightline towards the zenith in a bank. Keep
                // screen right orthogonal without an azimuth flip at 90°.
                Axis zenith=vertical-forward*forward.z;
                if(zenith.length()>.12 && up.z>0){
                    Axis desired=forward*std::cos(pitch)+zenith.unit()*std::sin(pitch);
                    double amount=.77*sky*std::clamp(up.z*2.,0.,1.);
                    front=(front*(1.-amount)+desired*amount).unit();
                    lateral=(lateral-front*front.dot(lateral)).unit();
                }
                // Include both a high base ahead and the zenith at 16:9.
                tanH+=sky*(std::max(tanH,std::min(1.85,std::max(1.13,.80*shape)))-tanH);
            }
            if(navMix>0&&!cutaway){
                // Sight along the ray to the centre of the real 90 x 149 mm
                // LCD. Recompute from the moving eye for each head position.
                const Axis target=f.isGrob()?
                    forward*(grob::mould::displayDistance-head.y)+right*(grob::mould::radioOffset-head.x)
                      -up*(grob::mould::displayDrop+head.z):
                    forward*(.56974-head.y)-right*head.x-up*(.225+head.z);
                const double t=navMix*navMix*(3.-2.*navMix);
                const double aim=(f.isGrob()?std::max(.102,.127*shape):std::max(.083,.098*shape))/std::max(.25,target.length());
                const Axis desired=target.unit();
                // Interpolate directions on a sphere even when returning
                // to a rearward look. Keep the glider's lateral reference.
                const double theta=std::acos(std::clamp(front.dot(desired),-1.,1.));
                if(theta>1.e-6){
                    Axis normal=desired-front*front.dot(desired);
                    if(normal.length()<1.e-7)normal=lateral;
                    front=(front*std::cos(theta*t)+normal.unit()*std::sin(theta*t)).unit();
                }
                lateral=(lateral*(1.-t)+right*t);
                if(lateral.cross(front).length()<.001)lateral=front.cross(up);
                tanH=std::exp(std::log(tanH)*(1.-t)+std::log(aim)*t);
            }
        } else if(mode==ViewMode::Rigid&&mounted){
            auto mount=[&](Axis p){return centre+world(f.isGrob()?Axis{p.x,p.y,-p.z}:Axis{p.x+lak17::dx,p.y,-p.z-lak17::dz});};
            eye=mount(cameraPoint);front=(mount(cameraAim)-eye).unit();
            lateral=front.cross(up).unit();
            tanH=std::tan(fov*.5*ship::rad)*std::max(1.,shape/1.85);
        } else if (roadside()&&stand.cut>=0) {
            eye=stand.foot;
            Axis sight=stand.sight;
            const double az=std::atan2(sight.x,sight.y)+stand.yaw;
            const double el=std::clamp(std::asin(std::clamp(sight.z,-1.,1.))+stand.pitch,-1.565,1.565);
            lateral={std::cos(az),-std::sin(az),0};
            front={std::sin(az)*std::cos(el),std::cos(az)*std::cos(el),std::sin(el)};
            tanH=std::tan(stand.angle()*.5*ship::rad);
        } else if(mode==ViewMode::Robin&&f.tow.destination!=towing::None){
            const auto& t=f.tow;
            const Axis aim=t.tug-towing::forward(t.heading)*.71;
            Axis course=towing::forward(t.heading+robinAz);
            lateral=course.cross(vertical);
            eye=aim-course*(robinDistance*std::cos(robinEl))+vertical*(robinDistance*std::sin(robinEl));
            eye.z=std::max(eye.z,terrain(eye)+1.24);
            front=(aim-eye).unit();
            tanH=std::max(.463,shape*.258);
        } else if (mode==ViewMode::Wingtip) {
            // Outboard of the winglet. Follow actual starboard tip travel
            // and keep both nose and tail in the field of view.
            eye=centre+world({-1.4,(f.isGrob()?grob::halfSpan:ship::halfSpan)+1.6,-1.35-f.flexRight});
            front=(centre+world({-.75,0,-.23})-eye).unit();
            lateral=front.cross(up).unit();
            tanH=std::max(.435,shape*.235);
        } else {
            // Use track in the stabilised view so sideslip is visible.
            // In vertical flight retain the last azimuth through the pole.
            const double speed=std::hypot(f.extra[0],f.extra[1]);
            const bool flying=speed>1. || std::abs(f.extra[2])>1.;
            const double flat=flying ? speed : std::hypot(forward.x,forward.y);
            const double track=flat<.001 ? std::atan2(-right.y,right.x) :
                (flying ? std::atan2(f.extra[0],f.extra[1]) : std::atan2(forward.x,forward.y));
            // Keep the same orbit direction and observer site when
            // scrubbing. Chase needs a fresh track after a long seek.
            if (entering || (cut && mode==ViewMode::Chase)) { bearing=track; turn=1.; }
            if (mode==ViewMode::Chase) {
                const double horizontal=flying ? flat/std::hypot(flat,f.extra[2]) : flat;
                double delta=wrap(track-bearing);
                if (std::abs(delta)>3.05) delta=std::copysign(std::abs(delta),turn);
                const double gain=std::clamp((horizontal-.06)/.25,0.,1.);
                const double step=std::clamp(delta*(-std::expm1(-4.2*h)),-2.1*h,2.1*h)*gain;
                bearing=wrap(bearing+step);
                if (std::abs(step)>1e-6) turn=step;
            }
            const double az=bearing+(mode==ViewMode::Orbit ? orbitAz : 0.);
            const Axis course{std::sin(az),std::cos(az),0};
            lateral=course.cross(vertical);
            if (mode==ViewMode::Ground) {
                if (entering) {
                    // Stationary fly-by. Search near the flight path
                    // first, then try more distant clearings on each side.
                    const double lead=std::clamp(speed*6.,110.,330.);
                    double best=-1e9;
                    for (double side : {.34,-.34,.62,-.62,.9,-.9,1.25,-1.25}) {
                        for (double ahead : {1.,.78,1.24,.54,1.48}) {
                            Axis site=centre+(course*ahead+lateral*side)*lead;
                            site.z=terrain(site)+1.85;
                            double clearance=1e9;
                            const int samples=int(lead*std::hypot(side,ahead)/5.)+1;
                            for (int i=0;i<samples;++i) {
                                const Axis p=site+(centre-site)*(double(i)/samples);
                                const double foliage=cover ? cover->height(land,p) : 0.;
                                clearance=std::min(clearance,p.z-terrain(p)-foliage);
                            }
                            if (clearance>best) { observer=site; best=clearance; }
                            if (best>1.) break;
                        }
                        if (best>1.) break;
                    }
                }
                eye=observer;
                const Axis sight=centre-eye;
                const double range=sight.length();
                front=range>1e-5 ? sight*(1./range) : vertical;
                lateral=observerRight(front,cut,h);
                tanH=std::clamp(std::max(16.,shape*9.5)/std::max(1.,range),.008,1.);
            } else {
                Axis target=centre;
                if (mode==ViewMode::Rigid) {
                    target=centre-forward*.5;
                    eye=target-forward*(d*std::cos(.43))+up*(d*std::sin(.43));
                    lateral=right;
                    tanH=std::max(.69,.38*shape);
                } else {
                    const double el=mode==ViewMode::Orbit ? std::clamp(orbitEl,-1.48,1.48) : .26;
                    eye=centre-course*(d*std::cos(el))+vertical*(d*std::sin(el));
                    tanH=std::max(.75,.46*shape);
                }
                eye.z=std::max(eye.z,terrain(eye)+1.2);
                front=(target-eye).unit();
            }
        }

        const Axis top=lateral.cross(front).unit();
        lateral=front.cross(top).unit();
        auto vec=[](Axis a) { return Vec3{float(a.x),float(a.y),float(a.z)}; };
        cam.eye=vec(eye); cam.front=vec(front); cam.right=vec(lateral); cam.up=vec(top);
        if(residual)*residual=vec(eye-Axis{cam.eye.x,cam.eye.y,cam.eye.z});
        cam.tanH=float(tanH*std::exp(-std::clamp(zoom,0.,1.45)*(1.-navMix)));
        cam.time=float(f.time);
        return local(eye-cg);
    }

private:
    bool valid=false;
    ViewMode lastMode=ViewMode::Pilot;
    Axis lastCentre{}, observer{}, previousRight{};
    double lastTime=0., bearing=0., turn=1.;
    static double wrap(double angle) { return std::remainder(angle,360.*ship::rad); }

    static Axis rotated(Axis v,Axis rotation) {
        const double angle=rotation.length();
        if (angle<1e-10) return v;
        const Axis axis=rotation*(1./angle);
        return v*std::cos(angle)+axis.cross(v)*std::sin(angle)+axis*(axis.dot(v)*(1.-std::cos(angle)));
    }

    // Parallel transport through the zenith, then ease back to level.
    // A direct world-up cross product flips a fly-by camera by 180 degrees.
    Axis observerRight(Axis front,bool cut,double h) {
        const Axis level{front.y,-front.x,0};
        Axis lateral=previousRight-front*front.dot(previousRight);
        const double flat=level.length();
        if (cut || lateral.length()<1.e-5) {
            lateral=flat>1e-5 ? level : Axis{1,0,0};
        } else if (flat>1e-5) {
            const double angle=std::atan2(front.dot(lateral.cross(level)),lateral.dot(level));
            const double step=std::clamp(angle*(-std::expm1(-4.*h*flat)),-2.*h,2.*h);
            lateral=rotated(lateral,front*step);
        }
        previousRight=lateral.unit();
        return previousRight;
    }
};
