#pragma once
#include "Start.hpp"
#include "CrossCountry.hpp"
#include "GrobCommands.hpp"
#include "Replay.hpp"
#include "IGC.hpp"
#include <array>

// One controller for the app and headless tests. Control, pilot and recording
// run at 120 Hz. Flight substeps at 240 Hz. Looking around uses wall time.
struct Session {
    Flight f;
    Controls ctrl;
    grob::Choice aircraft;
    Weather air;
    xc::FlightLog log;
    // A staged camera can also keep the motion history while feeding
    // exact pilot inputs. Only call this after a completed flight tick.
    void recordTick(){tape.append(snapshot());}
    void recordGround(){log.add({f.time,f.x,f.y,f.z,f.vario},outside||f.crashed||f.landing.stopped);}
    struct Setup {
        bool active=false;
        Weather weather;
        Flight release;
        std::string name;
        int lighting=0;
    } setup;
    PilotHead head;
    int route=0,wind=0,assist=0;
    // Keep the five release air settings at their original indices.
    static constexpr int windCount=9;
    static constexpr int dayWind(soaring::Day day){return day==soaring::Legacy?0:4+int(day);}
    int weatherSeed=17,fieldSources=2;
    bool fromLab=false;
    double cgShift=0,ballast=0;
    // Mixer preferences stay with the pilot across seeks and changes of start.
    int varioLevel=70;
    void changeVario(int direction){
        if(!vario){if(direction>0)vario=true;return;}
        if(direction<0&&varioLevel==10){vario=false;return;}
        varioLevel=std::clamp(varioLevel+10*direction,10,100);
    }
    bool paused=true, ended=false, outside=false, muted=false, vario=true, stats=false, gaze=false, spring=false;
    // Logical pedal holds share the two horizontal arrows with roll. Latch
    // their role on key down, even when Option is released before the arrow.
    static constexpr unsigned leftPedal=128,rightPedal=129;
    std::array<bool,rightPedal+1> keys{};
    double x=0,y=0,pan=0,tilt=0,elevation=0,look=0,zoom=0,quiet=0,acc=0,seconds=0,fps=0,ground=0;
    // Backtick latches three optical enlargements. 0 restores the normal field.
    bool electricalPanel=false;
    int focusStep=0;
    double magnification()const{
        constexpr double ratio[]={1.,1.5,2.5,4.};
        return ratio[std::clamp(focusStep,0,3)];
    }
    void tapZoom(bool reverse=false){
        focusStep=(focusStep+(reverse?3:1))%4;
        if(paused)zoom=std::log(magnification());
    }
    void resetZoom(){focusStep=0;zoom=0;}
    struct GlanceHold {
        bool engaged=false;
        double heading=0,bank=0,speed=0,theta=0,weight=0,pull=0;
        void fly(const Flight& f,bool active,bool manual,double dt,double& roll,double& pitch){
            if(manual||f.tow.engaged()||f.landing.rolling||f.crashed||f.ias<17.){
                *this={};return;
            }
            if(active&&!engaged){
                heading=f.hdg;
                // Preserve intentional circling, otherwise arrest a developing turn.
                bank=std::abs(f.bank)>.33?std::clamp(f.bank,-.63,.63):0.;
                speed=std::clamp(f.ias,23.5,52.);
                theta=std::clamp(f.pitch,-.15,.12);
                pull=std::clamp(pitch,-.10,.10);
            }
            engaged=active;
            weight=std::clamp(weight+dt*(active?4.8:-3.3),0.,1.);
            if(weight==0)return;
            double target=bank!=0.?bank:std::clamp(std::remainder(heading-f.hdg,2*M_PI)*1.24,-.22,.22);
            double steer=std::clamp(1.52*(target-f.bank)-.61*f.rollRate,-.65,.65);
            double error=f.ias-speed;
            if(active)pull=std::clamp(pull+.0085*dt*error,-.22,.22);
            double lift=std::clamp(pull+error*.027+.46*(theta-f.pitch)-.26*f.pitchRate,-.48,.34);
            double u=weight*weight*(3.-2.*weight);
            roll+=(steer-roll)*u;pitch+=(lift-pitch)*u;
        }
    } glance;
    int frames=0;
    bool advanced=false;
    bool review=false, reflying=false;
    double replaySpeed=1,driftMetres=0;
    int brakeSteps=0; // keyboard setting retained after the momentary override
    // A step changes the lever's selected position, even while B is held.
    // The pilot actuator moves the actual airbrakes in Flight::step.
    double airbrakeDemand() const {
        if(review||ended)return ctrl.brake;
        return keys[11]?1.:.1*std::clamp(brakeSteps,0,10);
    }
    void changeAirbrake(int direction){
        if(review||ended)return;
        brakeSteps=std::clamp(brakeSteps+std::clamp(direction,-1,1),0,10);
        ctrl.brake=airbrakeDemand();
    }
    // Physical English Mac key positions. Modified Z, X and C remain
    // available for the camera and exports. Replay has its own arrow keys.
    enum class KeyResult { Other, Handled, Flap };
    KeyResult flightKeyDown(unsigned code,bool option,bool shifted,bool repeat){
        if(review||ended)return KeyResult::Other;
        if(code==123||code==124){
            if(!repeat)keys[option?(code==123?leftPedal:rightPedal):code]=true;
        }else if(code==125||code==126){
            if(!repeat)keys[code]=true;
        }else if((option||shifted)&&code<=8)return KeyResult::Other;
        else switch(code){
            case 5: // G holds both toe brakes on a fixed undercarriage
                if(!f.isGrob())return KeyResult::Other;
                if(!repeat)keys[code]=true;
                break;
            case 0:case 6:case 33:case 30: // A Z or [ ]
                if(f.isGrob()){if(!repeat)keys[code]=true;break;}
                if(repeat)break;
                ctrl.flap=std::clamp(ctrl.flap+((code==0||code==33)?-1:1),-1,3);
                return KeyResult::Flap;
            case 1:case 7: // S X
                if(!repeat)keys[code]=true;
                break;
            case 2:case 8:case 41:case 39: // D C or ; '
                changeAirbrake((code==2||code==41)?-1:1);
                break;
            default:return KeyResult::Other;
        }
        return KeyResult::Handled;
    }
    void flightKeyUp(unsigned code){
        if(code<128)keys[code]=false;
        if(code==123||code==124)keys[code==123?leftPedal:rightPedal]=false;
    }
    bool losses=false,ridgeGuide=false;
    int traceVisibility=0; // Keep the canopy clear until the pilot requests a trace.
    bool driftTrace=false;
    bool showTrace() const {return traceVisibility<0?air.day!=0:traceVisibility!=0;}

    Session(){reset();}
    void applyWeather(){
        air=Weather{};air.fieldSources=fieldSources;
        switch(wind){
            case 1:air.from=.785398163;break;
            case 2:air.from=-.785398163;break;
            case 3:air.from=0;air.speed=0;air.turbulence=0;break;
            case 4:air.thermal=1;air.speed=5;break;
            default:
                if(wind>=dayWind(soaring::Fair)&&wind<windCount){
                    air.day=wind-4;
                    if(air.day==soaring::Shear||air.day==soaring::Blue)
                        fronts::loadPreset(air,air.day);
                    air.ordinal=172;
                    if(air.day!=soaring::Shear)air.speed=5;
                    // Single is a repeatable encounter even after changing other days.
                    if(air.day!=soaring::Single)air.seed=uint32_t(weatherSeed);
                }
                break;
        }
    }
    void reset(const Land* land=nullptr){
        if(!setup.active)setup.lighting=0;
        if(setup.active){
            air=setup.weather;air.fieldSources=fieldSources;
            if(air.day&&air.day!=soaring::Single)air.seed=weatherSeed;
            f=setup.release;
        }else{
            applyWeather();
            f=startFlight(route,air);
        }
        log.clear();
        f.pilot.active=true;f.pilot.window=float(f.vent);
        f.cgShift=cgShift;f.ballast=ballast;
        if(f.forward.length()==0)f.setAxes();
        head={};
        ctrl={};ctrl.vent=f.vent>.5;ctrl.scoop=f.pilot.scoop>.5;ctrl.nozzle=f.pilot.nozzle>.5;brakeSteps=0;ctrl.assist=assistance();
        // A custom launch can keep the approach configuration after the
        // pilot edits its light or weather and it ceases to be a preset.
        if(setup.active){
            ctrl.gear=std::clamp(f.surfaces.gear,0.,1.);
            if(f.tow.engaged()){
                ctrl.flap=f.tow.assist?1:int(f.pilot.flap); // climb detent after launch
                ctrl.holdRelease=true;
            }
            f.pilot.gear=float(ctrl.gear);
            brakeSteps=std::clamp(int(std::lround(f.surfaces.brake*10.)),0,10);
            ctrl.brake=.1*brakeSteps;
            f.pilot.brake=float(ctrl.brake);
            f.surfaces.brake=f.pilot.brake;
            f.surfaces.gear=f.pilot.gear;
        }
        if(f.tow.destination!=towing::None)aircraft.selected=false;
        if(f.isGrob())aircraft.selected=true;
        if(aircraft.selected)aircraft.release(f,ctrl,land,air);
        if(land&&f.isGrob())updateGround(*land);
        electricalPanel=false;
        fromLab=ended=outside=advanced=review=reflying=false;
        prior.valid=false;
        tape.clear();cursor=0;replayAcc=driftMetres=0;
        if(!f.isGrob()||!land)ground=0.;
        x=y=pan=tilt=elevation=look=zoom=quiet=acc=0;keys.fill(false);gaze=false;resetZoom();glance={};
    }
    void setPaused(bool v){
        if(review&&!v&&atEnd())seekReplay(0.);
        prior.valid=false;
        if(v||review)electricalPanel=false;
        paused=v;keys.fill(false);glance={};pan=look;tilt=elevation;gaze=false;
        // Blur and replay takeover must also release a held B. Recorded
        // frames and the final landing snapshot keep their original input.
        if(!review&&!ended){
            ctrl.brake=airbrakeDemand();
            if(f.isGrob())ctrl.piston.portBrake=ctrl.piston.starboardBrake=0.;
        }
    }
    void pointer(double dx,double dy){
        if(gaze){
            pan=std::clamp(pan+dx*.005,-3.2,3.2);
            tilt=std::clamp(tilt-dy*.004,-1.5,1.5);
            if(paused){look=pan;elevation=tilt;}
            return;
        }
        if(paused||ended||review)return;
        quiet=0;
        x=std::clamp(x+dx*.0035,-1.,1.);
        y=std::clamp(y+dy*.0054,-1.,1.);
    }
    void centre(){if(!review)x=y=ctrl.pull=ctrl.stick=0;}

    // Times in seconds relative to the oldest sample. Index 0 of the trail
    // is the currently visible glider. Never expose a future trail in review.
    double replayDuration() const {return tape.size()?(tape.size()-1)*ReplayTape::step:0.;}
    double replayPosition() const {return review?cursor*ReplayTape::step:replayDuration();}
    const Flight& recorded(size_t index) const {
        return tape.size()?tape[std::min(index,tape.size()-1)].f:f;
    }
    size_t trailCount() const {return review?cursor+1:tape.size();}
    instrument::Fix instrumentAgo(size_t ticksAgo) const {
        size_t n=trailCount();
        if(!ticksAgo||!n)return {f.time,f.x,f.y,f.tas,f.vario};
        return tape.fix(ticksAgo<n?n-1-ticksAgo:0);
    }
    const Flight& trailAgo(size_t ticksAgo) const {
        size_t n=trailCount();
        if(!ticksAgo||!n)return f;
        return tape[ticksAgo<n?n-1-ticksAgo:0].f;
    }
    double recordedDuration()const{return tape.recordedDuration();}
    bool exportIGC(const std::string& path) const {return simtrack::save(tape,path);}
    bool exportCSV(const std::string& path) const {return tape.exportCSV(path);}

    bool beginReplay(double secondsBack=10.){
        if(tape.size()<2||!std::isfinite(secondsBack))return false;
        // A live pointer delta or command may have arrived between two
        // physics steps. Keep those separately from the completed samples.
        if(!review)live=snapshot();
        review=true;ended=false;
        return seekReplay(replayDuration()-secondsBack);
    }
    bool seekReplay(double offsetSeconds){
        if(!review||!std::isfinite(offsetSeconds))return false;
        double t=std::clamp(offsetSeconds,0.,replayDuration());
        cursor=size_t(std::llround(t*ReplayTape::hz));
        restore(tape[cursor]);
        replayAcc=driftMetres=0;reflying=false;setPaused(true);
        return true;
    }
    bool jogReplay(double deltaSeconds){return seekReplay(replayPosition()+deltaSeconds);}
    bool reFly(){
        if(!review||atEnd())return false;
        restore(tape[cursor]);reflying=true;driftMetres=replayAcc=0;
        setPaused(false);return true;
    }
    bool returnLive(){
        if(!review)return false;
        leaveReview(live);
        return true;
    }
    bool takeOver(){
        if(!review||outside||f.crashed||f.landing.stopped||tape[cursor].outside||tape[cursor].f.crashed||tape[cursor].f.landing.stopped)return false;
        // Begin the new branch at the recorded state on a tick boundary.
        // Preserve the raw pointer and spring timer, release transient keys.
        log.truncate(tape[cursor].f.time);
        tape.truncateAfter(cursor);acc=0;
        leaveReview(tape[cursor]);
        return true;
    }

    // Interpolate only the visible body, camera and head. The preceding
    // pose belongs to this run, even in re-flight past a rewind or branch.
    // Keep the weather clock, controls, instruments and recorder at the
    // latest completed solver step. Never sample ahead of a replay cursor.
    Flight displayPose(PilotHead& eye,double& lag)const{
        Flight pose=f;
        eye=head;lag=0;
        if(paused||ended||!prior.valid||f.crashed||
           std::abs((f.time-prior.time)-ReplayTape::step)>1.e-6)return pose;
        const double t=std::clamp((review?replayAcc:acc)*ReplayTape::hz,0.,1.);
        lag=(1.-t)*ReplayTape::step;
        auto mix=[t](auto a,auto b){return a+(b-a)*t;};
        pose.x=mix(prior.centre.x,f.x);pose.y=mix(prior.centre.y,f.y);pose.z=mix(prior.centre.z,f.z);
        if(f.isGrob()){
            auto& d=pose.tourer;
            auto circular=[&](double a,double b){return a+std::remainder(b-a,2.*M_PI)*t;};
            // A fast prop can turn slightly more than half a turn between
            // pilot ticks. Interpolate in its known direction of rotation.
            double arc=f.tourer.engine.azimuth-previousAzimuth;
            if(arc<0.)arc+=2.*M_PI;
            d.engine.azimuth=std::fmod(previousAzimuth+arc*t,2.*M_PI);
            for(int k=0;k<3;++k){
                d.gear.compression[k]=mix(previousGear.compression[k],d.gear.compression[k]);
                d.gear.angle[k]=circular(previousGear.angle[k],d.gear.angle[k]);
            }
            d.gear.steer=mix(previousGear.steer,d.gear.steer);
        }
        // The cable, release rings and tug must move on the same subframe
        // as the glider. Interpolation is visual only. Never pull the free
        // end across the discrete frame in which the line disconnects.
        if(f.tow.destination!=towing::None&&priorTug.destination==f.tow.destination){
            auto& q=pose.tow;
            auto& last=priorTug;
            q.tug=mix(last.tug,q.tug);
            q.heading=last.heading+std::remainder(q.heading-last.heading,2.*M_PI)*t;
            q.pitch=mix(last.pitch,q.pitch);q.bank=mix(last.bank,q.bank);
            q.runner=mix(last.runner,q.runner);q.raised=mix(last.raised,q.raised);
            q.propeller=last.propeller+std::remainder(q.propeller-last.propeller,2.*M_PI)*t;
            if(!q.engaged()&&q.end==last.end){
                for(int j=0;j<=towing::Loose::count;++j)q.loose.p[j]=mix(last.loose.p[j],q.loose.p[j]);
                q.loose.p[0]=towing::aft(q);q.lastEnd=q.loose.p.back();
            }
        }
        // Interpolate the physical axes through heading wraps and inverted
        // flight, then restore a right-handed orthonormal frame.
        pose.forward=mix(prior.forward,f.forward).unit();
        pose.up=mix(prior.right,f.right).cross(pose.forward).unit();
        pose.right=pose.forward.cross(pose.up);
        eye.offset=mix(prior.offset,head.offset);eye.angle=mix(prior.angle,head.angle);
        return pose;
    }

    void advance(double dt,const Land& land){
        advanceWith(dt,land,[](Session&){});
    }
    // Drive a repeatable test through the normal stick response at 120 Hz.
    // Calling once per video frame would change the flight after a missed frame.
    template<class Pilot>
    void advanceWith(double dt,const Land& land,Pilot steer){
        if(paused||ended)return;
        advanced=true;
        seconds+=std::max(0.,dt);++frames;if(seconds>.75){fps=frames/seconds;seconds=0;frames=0;}
        dt=std::clamp(dt,0.,.12);
        if(!gaze)pan=tilt=0;
        elevation+=(tilt-elevation)*(1-exp(-dt*12));
        look+=(pan-look)*(1-exp(-dt*12));
        zoom+=(std::log(magnification())-zoom)*(1-exp(-dt*12));

        double& lag=review?replayAcc:acc;
        lag+=dt*(review?std::clamp(replaySpeed,.05,8.):1.);
        constexpr double h=ReplayTape::step;
        while(lag+1.e-12>=h){
            lag=std::max(0.,lag-h);
            if(f.tow.destination!=towing::None)priorTug=f.tow;
            if(f.isGrob()){previousAzimuth=f.tourer.engine.azimuth;previousGear=f.tourer.gear;}
            prior={{f.x,f.y,f.z},f.forward,f.right,head.offset,head.angle,f.time,
                   f.forward.dot(f.forward)>.5&&f.right.dot(f.right)>.5};
            if(review){
                if(atEnd()){setPaused(true);break;}
                const ReplayFrame& r=tape[++cursor];
                if(reflying){
                    restoreControls(r);
                    step(land);
                    driftMetres=Axis{f.x-r.f.x,f.y-r.f.y,f.z-r.f.z}.length();
                }else restore(r);
                if(atEnd()){setPaused(true);break;}
            }else{
                if(!tape.size()){recordGround();updateGround(land);recordTick();}
                steer(*this);
                readControls();
                step(land);
                recordTick();
                if(std::llround(f.time*ReplayTape::hz)%(ReplayTape::hz/4)==0 || outside || f.crashed || f.landing.stopped)
                    recordGround();
                if(outside||f.crashed||f.landing.stopped){ended=true;setPaused(true);break;}
            }
        }
    }

private:
    struct PreviousPose {
        Axis centre,forward,right,offset,angle;
        double time=0;
        bool valid=false;
    } prior{};
    towing::State priorTug{};
    grob::Carriage previousGear{};
    double previousAzimuth=0.;
    ReplayTape tape;
    ReplayFrame live{};
    size_t cursor=0;
    double replayAcc=0;
    double assistance() const {return assist==0?1:(assist==1?.45:0);}
    bool atEnd() const {return cursor+1>=tape.size()||outside||f.crashed||f.landing.stopped;}
    ReplayFrame snapshot() const {return {f,ctrl,air,head,x,y,quiet,ground,assist,spring,outside,brakeSteps};}
    void restoreControls(const ReplayFrame& r){
        ctrl=r.ctrl;air=r.air;x=r.x;y=r.y;quiet=r.quiet;assist=r.assist;spring=r.spring;brakeSteps=r.brakeSteps;
    }
    void restore(const ReplayFrame& r){
        restoreControls(r);f=r.f;head=r.head;outside=r.outside;ground=r.ground;
    }
    void leaveReview(const ReplayFrame& r){
        restore(r);ended=outside||f.crashed||f.landing.stopped;
        review=reflying=false;driftMetres=replayAcc=0;
        setPaused(true);
    }
    void updateGround(const Land& land){
        ground=land.height(f.x,f.y);
        if(land.runwayHeight&&f.z-ground<45.)ground=land.contactHeight(f.x,f.y);
    }
    void step(const Land& land){
        f.step(ReplayTape::step,ctrl,land,air);
        head.step(f,ReplayTape::step);
        updateGround(land);
        outside=!land.within(f.x,f.y);
    }
    void readControls(){
        constexpr double h=ReplayTape::step;
        quiet+=h;
        if(spring&&quiet>.17&&!gaze&&!electricalPanel){
            x*=exp(-h*3.9); y*=exp(-h*4.7);
        }
        auto shape=[](double a){return a*(.69+.31*std::abs(a));};
        double roll=shape(x)+.76*(keys[124]-keys[123]);
        double pitch=shape(y)+1.0*(keys[125]-keys[126]);
        bool direct=keys[124]||keys[123]||keys[125]||keys[126]||keys[leftPedal]||keys[rightPedal];
        glance.fly(f,gaze||keys[44]||electricalPanel,direct,h,roll,pitch);
        ctrl.stick=std::clamp(roll,-1.,1.);
        ctrl.pull=std::clamp(pitch,-1.,1.);
        ctrl.trim=std::clamp(ctrl.trim+h*.46*(keys[7]-keys[1]),-1.,1.);
        ctrl.rudder+=((keys[rightPedal]-keys[leftPedal])-ctrl.rudder)*(1-exp(-h*7));
        ctrl.brake=airbrakeDemand();
        ctrl.assist=assistance();
        if(f.isGrob())grob::read(ctrl,keys,h);
    }
};
