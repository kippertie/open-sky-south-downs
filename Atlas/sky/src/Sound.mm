#include "Sound.hpp"
#include "StormSignal.hpp"
#import <AVFoundation/AVFoundation.h>
#include <atomic>

namespace {
constexpr float rate=48000, turn=6.28318530718f;
static_assert(std::atomic<float>::is_always_lock_free);
struct Param {
    std::atomic<float> desired;
    float target, value;
    Param(float initial) : desired(initial),target(initial),value(initial) {}
    void latch() { target=desired.load(std::memory_order_relaxed); }
    float approach(float seconds) {
        value+=(target-value)/(rate*seconds);
        return value;
    }
};

// Damped second-order bandpass excited by noise. Its centre frequency can
// change every sample without updating or reallocating a filter graph.
struct Band {
    float low=0, band=0;
    float process(float noise,float hz,float damping) {
        float k=(turn/rate)*hz;
        low+=k*band;
        band+=k*(noise-low-damping*band);
        return band;
    }
};
struct Ear {
    Band canopy, hiss, vent, brake, turbulent, edgeWind, crossFlow, breakaway, spoilerLip;
    float sample(float noise,float speed,float balance,float brakes,float gust,float separated,float across,float opening) {
        float mid=canopy.process(noise,480*speed,.92f);
        float top=hiss.process(noise,2800*speed,.96f);
        float edge=vent.process(noise,1090*speed+gust*16,.039f);
        float spoiler=brake.process(noise,205*speed,.58f);
        // Shear rolls up around the windward hood frame. At small
        // yaw only the position of the normal vent signal changes.
        float windward=across*(.48f*crossFlow.process(noise,328*speed,.64f)
                             +.104f*edgeWind.process(noise,1275*speed+32*gust,.14f)
                             +.072f*top);
        // Each spoiler has its own edge turbulence over a shared boom.
        float slat=.70f*brakes*spoiler+.21f*opening*breakaway.process(noise,620*speed,.53f)
                  +.049f*opening*spoilerLip.process(noise,(925-232*brakes)*speed,.19f);
        return balance*(.101f*mid+.035f*speed*top+.007f*edge)+windward+slat
             +separated*(.37f*turbulent.process(noise,167*speed,.65f)+.10f*mid);
    }
};

// Each opening has its own airflow. Independent excitation prevents a new
// vent position changing the timing of the underlying wind and vario.
struct Airway {
    uint32_t seed;
    Param position{0};
    Band breath, duct, lip, wash, guide;
    float sliding=0;
    explicit Airway(uint32_t start):seed(start){}
    void reset(){position.value=position.target;sliding=0;}
    enum Kind { Window, Scoop, Nozzle };
    float sample(Kind kind,float speed,float slip){
        const float open=position.approach(.016f);
        const float motion=std::min(1.f,24.f*std::abs(position.target-open));
        sliding+=.00055f*(motion-sliding);
        if(open<1.e-5f&&sliding<1.e-5f)return 0;
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        float n=float(seed>>8)*(2.f/16777216.f)-1;
        float pitch=std::clamp(.29f+.71f*speed,.45f,1.65f);
        float gust=std::clamp(breath.process(n,kind==Window?6.f:11.f,.84f)*31.f,-1.f,1.f);
        float pressure=std::min(2.25f,speed*speed)*std::sqrt(open);
        if(kind==Nozzle){
            // Instrument-panel plunger. A bright jet through the narrow
            // opening gives way to a lower, softer duct sound fully out.
            float main=duct.process(n,705.f*pitch,.68f);
            float jet=lip.process(n,(2650.f-940.f*open)*pitch,.86f);
            return .030f*sliding*guide.process(n,780.f,.35f)+
                pressure*(1.f+.07f*gust)*(.122f*main+.081f*jet+.008f*n);
        }
        pressure*=1.f-.16f*slip;
        if(kind==Scoop){
            // The hinged scoop directs a concentrated stream towards the
            // left ear, well above the buffeting band of the open pane.
            float ram=duct.process(n,(740.f-248.f*open)*pitch,.66f);
            float jet=lip.process(n,(2040.f-725.f*open)*pitch,.48f);
            return .033f*sliding*guide.process(n,645.f,.45f)+
                pressure*(1.f+.15f*gust)*(.236f*ram+.143f*jet+.016f*n);
        }
        // A thin slot whistles. Sliding it open increases the low
        // frequency pressure fluctuations and broadens the rush.
        float low=duct.process(n,(208.f-114.f*open)*pitch,.73f);
        float edge=lip.process(n,(1510.f-655.f*open)*pitch,.61f);
        float pulse=wash.process(n,64.f*pitch,.66f);
        return .053f*sliding*guide.process(n,515.f+345.f*open,.40f)+
            pressure*(1.f+.27f*gust)*(.66f*low+.217f*edge+.49f*open*pulse+.022f*n);
    }
};

// Dry flights have no rain noise or random-state changes. Each impact
// excites the same curved acrylic in both ears, with a separate pan,
// mass and frequency. No scheduled samples or allocation in the callback.
struct RainSound {
    uint32_t seq=0x652df18u;
    float random(){
        seq^=seq<<13;seq^=seq>>17;seq^=seq<<5;
        return float(seq>>8)*(1.f/16777216.f);
    }
    struct Ear { Band low,high,film; } ears[2];
    float level[2]{},air=0;
    void step(float intensity,float speed){
        if(intensity<1.e-5f&&air==0){level[0]=level[1]=0;return;}
        air=intensity<1.e-5f?std::max(0.f,air-.0005f):1.f;
        const float flow=std::min(speed,2.2f);
        const float chance=intensity*(50.f+440.f*flow)/rate;
        float strength=0.f,pan=0.f;
        if(random()<chance){
            float mass=random();
            strength=(.025f+.30f*mass*mass)*(.46f+.77f*flow);
            pan=(random()-.5f)*1.42f;
        }
        for(int k=0;k<2;k++){
            auto& filter=ears[k];
            float event=strength*(1.f+(k?pan:-pan));
            float small=intensity*(random()-.5f);
            level[k]=air*(filter.low.process(event,1035.f+k*45,.106f)
                    +.46f*filter.high.process(event,3120.f-k*170,.18f)
                    +(.014f+.039f*flow)*filter.film.process(small,4330.f,.94f));
        }
    }
};
inline float peakGuard(float x){
    // Unity up to the knee. Leave transients and quiet detail in
    // proportion, with a continuous slope into a conservative ceiling.
    float more=std::abs(x)-.56f;
    return more<=0?x:std::copysign(.56f+.376f*more/(.376f+more),x);
}

#include "TugSound.hpp"
#include "ElectricSound.hpp"
#include "GrobSound.hpp"
#include "SurroundSound.hpp"
struct Render {
    TugSound tug;
    Param externalTug{0};
    ElectricSound motor;
    GrobSound piston;
    SurroundSound surround;
    Param rain{0},groundRoll{0},suspension{0};
    RainSound shower;
    Band wheelWell,surface,thump;
    Param tas{28},beta{0},load{1},brake{0},shudder{0},te{-.7f},volume{0},beep{0},rough{0};
    Param wake{0},side{0},wheel{0},wheelTravel{0},scrub{0},vibration{0},bending{0};
    uint32_t rng=12978157;
    float random() {
        rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;
        return float(rng>>8)*(2.f/16777216.f)-1;
    }
    Ear ear[2];
    Band shell, frame, buffet, squeak, breeze, latchSound, skin, cavity, rush;
    Band tyre,well,knuckle,seat,tail,resonance,slot,buzz,rail;
    Band gearLip,gearDoor,gearThrum,gearEdge,gearGust,housing,brakeWake,skidWash,cabinRib,canopySeal;
    Param wingMotion{0};
    Param surge{0},rising{0},lean{0},crossGust{0};
    Band swell,windglass,flare,leak[2];
    Airway window{0x51418c3u},scoop{0x928e513u},nozzle{0xf3b6a11u};
    std::atomic<unsigned> discontinuity{0};
    unsigned seenCut=0;
    int quietSamples=0,settle=0;
    float strainBias=1,creak=0,squeal=0,chatter=0,centre=0,hissPan=0;
    unsigned responses=0;
    // Two time scales separate an abrupt load transfer from a sustained
    // turn. After a small stick/slip transient the joint must unload.
    bool armed=true;
    float cabin(float g,float bendVelocity,float noise,float raw){
        strainBias+=(g-strainBias)*.000229f;
        float delta=g-strainBias;
        float change=std::abs(delta);
        if(quietSamples>0) --quietSamples;
        if(settle>0) --settle;
        if(change<.071f) armed=true;
        if(armed && !settle && !quietSamples && change>.157f && volume.target>0){
            // The first excursion releases the seat and a faster, higher
            // canopy rub. No clock-driven events in steady flight.
            armed=false;
            quietSamples=int(rate*(.61f+.08f*raw));
            creak=.58f+.25f*std::abs(raw);
            squeal=.21f+.51f*std::min(1.f,std::abs(bendVelocity));
            centre=530.f+raw*155.f+(delta>0.f?147.f:0.f);
            hissPan=.22f*raw;
            ++responses;
        }
        creak*=.99975f;
        squeal*=.99951f;
        float force=std::min(1.f,2.2f*change+.36f*std::abs(bendVelocity));
        chatter+=.004f*((.42f+force)*creak-chatter);
        if(creak<1e-5f) {creak=0;chatter=0;squeal=0;return 0;}
        float wood=cabinRib.process(noise,210+114*creak,.058f);
        float seal=canopySeal.process(raw,centre+228*creak+37*bendVelocity,.022f);
        return .38f*chatter*wood+.114f*squeal*seal;
    }
    float lastWheel=0,mechanism=0;
    // One producer on the controller thread and one audio consumer.
    // A rewind, pause or camera cut must never replay a stale clack.
    std::atomic<unsigned> latchEvent{0};
    uint32_t observed=0;
    double lastSample=-1.;
    Band strike,returnSpring;
    float knock=0,ring=0,timbre=0,handPan=0;
    bool lift=false,sink=false;
    float phase=0, cycle=0, env=0, slowLoad=1, slowBrake=0, flex=0;
    float indicator(float v,float enabled) {
        // Total energy drives both voices. Separate engage and release
        // points leave a quiet band in normal, clean gliding flight.
        float down=-v*(3600.f/1852.f);
        lift=v>(lift?.015f:.165f);
        sink=down>(sink?1.40f:1.65f);
        cycle+=(1.7f+std::max(v,0.f)*1.05f)/rate;
        if(cycle>=1 || !lift) cycle=0;
        float hz=lift?660+v*126:std::max(166.f,427-29*down);
        float depth=std::clamp((down-1.4f)*.24f,0.f,1.f);
        float gate=(lift && cycle<.47f)? .084f : (sink?.041f+.036f*depth:0.f);
        env+=(gate-env)*(gate>env?.006f:.0035f);
        phase+=turn*hz/rate;
        if(phase>=turn) phase-=turn;
        return enabled*env*(sinf(phase)+(sink?.235f:.12f)*sinf(2*phase));
    }
    void mix(float *left,float *right,unsigned frames) {
        for(auto f : {&tas,&beta,&load,&brake,&shudder,&te,&volume,&beep,&rough,&wake,&side,&wheel,&wheelTravel,&scrub,&vibration,&bending,&wingMotion,&window.position,&scoop.position,&nozzle.position,&surge,&rising,&lean,&crossGust,&rain,&groundRoll,&suspension}) f->latch();
        auto cut=discontinuity.load(std::memory_order_relaxed);
        externalTug.latch();if(cut!=seenCut)externalTug.value=externalTug.target;
        tug.begin(cut!=seenCut);motor.begin(cut!=seenCut);surround.begin(cut!=seenCut);
        piston.begin(cut!=seenCut);
        if(cut!=seenCut){
            seenCut=cut;
            strainBias=slowLoad=load.value=load.target;
            lastWheel=wheel.value=wheel.target;
            slowBrake=brake.value=brake.target;
            wheelTravel.value=wheelTravel.target;
            window.reset();scoop.reset();nozzle.reset();
            te.value=te.target;lift=sink=false;env=cycle=0;
            surge.value=surge.target;lean.value=lean.target;
            rising.value=rising.target;crossGust.value=crossGust.target;
            mechanism=knock=ring=creak=chatter=squeal=0;
            rain.value=rain.target;shower={};
            groundRoll.value=groundRoll.target;suspension.value=suspension.target;
            wheelWell={};surface={};thump={};
            armed=false;settle=11520;
        }
        unsigned cue=latchEvent.exchange(0,std::memory_order_relaxed);
        if(cue){
            bool seated=(cue&4)!=0;
            unsigned type=(cue&8)?PilotMotion::Tow:cue&3;
            handPan=type==PilotMotion::Tow?-.12f:type==PilotMotion::Gear?.51f:-.51f;
            timbre=type==PilotMotion::Tow?(seated?945.f:675.f):type==PilotMotion::Gear?510.f:type==PilotMotion::Flaps?1270.f:730.f;
            knock=seated?.51f:.32f;ring=seated?.22f:.105f;
        }
        for(unsigned i=0;i<frames;i++){
            float speed=tas.approach(.075f)/28.f;
            float yaw=beta.approach(.045f);
            float slip=std::clamp(yaw*6.f,-1.f,1.f);
            float shear=std::clamp((fabsf(yaw)-.045f)*5.05f,0.f,1.f);
            shear*=shear*(3.f-2.f*shear);
            float g=load.approach(.025f);
            float brakes=brake.approach(.107f);
            float opening=brakes*(1.67f-.67f*brakes);
            float stall=shudder.approach(.041f);
            // The separated-flow envelope and L/R imbalance come from the
            // wing and tail pressure solution, with no periodic thump track.
            float turbulence=wake.approach(wake.target>wake.value?.012f:.051f);
            float asymmetry=side.approach(.025f);
            float gear=wheel.approach(.023f), travel=wheelTravel.approach(.035f);
            float hinge=scrub.approach(.04f);
            float master=volume.approach(.022f);
            float n=random();
            // Low frequency envelope movement uncorrelated with groundspeed.
            float gust=std::clamp(breeze.process(random(),1.8f,.94f)*95,-1.6f,1.6f);
            float pitch=std::clamp(.54f+.46f*speed+.024f*gust,.55f,1.78f);
            float pressure=std::min(2.6f,speed*speed)*(.84f+.09f*gust+.13f*fabsf(slip));
            // Calm air has room below the pilots' controls and vario.
            // A faster pass, buffet or speed brake opens up the full mix.
            const float energy=std::clamp(.20f+.49f*speed*speed+
                .29f*opening+.34f*shear+.48f*stall+.21f*turbulence,.25f,1.08f);
            float common=.43f*shell.process(n,120*pitch,.81f)
                       +.17f*frame.process(n,235,.67f)
                       +.8f*stall*buffet.process(n,60,.41f);
            // The same wing-to-wing gusts and vertical flow transients
            // that perturb the aircraft excite the canopy and shell.
            float flow=rough.approach(rough.target>rough.value?.021f:.085f);
            float eddy=random();
            // A short, directional rush over the canopy rim on entering
            // disturbed air, a softer sustained wash in a coherent climb.
            // Keep the stall buffet and speed-dependent hiss distinct.
            float hit=surge.approach(surge.target>surge.value?.032f:.16f);
            float wash=rising.approach(.22f);
            float toward=lean.approach(.070f),cross=crossGust.approach(.045f);
            float onrush=.95f*hit+.18f*wash+.12f*fabsf(cross);
            common+=onrush*(.59f*swell.process(eddy,197*pitch,.83f)
                         +.34f*windglass.process(n,(596.f+192.f*hit)*pitch,.94f)
                         +.11f*flare.process(n,1370.f*pitch,1.12f));
            common+=flow*(.88f*skin.process(eddy,86*pitch,.72f)
                        +.48f*cavity.process(eddy,181*pitch,.82f)
                        +.23f*rush.process(eddy,352*pitch,1.07f));
            // Shared shell and rail excitation, modulated by the energy and
            // signed velocity of the coupled elastic modes. No speed switch.
            float modal=vibration.approach(.016f), strain=bending.approach(.006f);
            common+=modal*(.66f+.34f*strain)*(.83f*buzz.process(eddy,118.f,.30f)
                                              +.42f*rail.process(n,365.f,.22f));
            slowLoad+=(g-slowLoad)*.000059f;
            slowBrake+=(brakes-slowBrake)*.000075f;
            flex+=(std::min(1.f,fabsf(g-slowLoad)*2.6f)-flex)*.0006f;
            float detail=.034f*flex*squeak.process(random(),430+flex*240,.043f)
                         +.24f*fabsf(brakes-slowBrake)*latchSound.process(random(),470,.19f);
            // Broadband wake excites the backrest and hollow tail boom.
            // Preserve the sensation at low IAS when the vent hiss falls.
            const float wakeNoise=random();
            float flexLoad=std::min(1.f,4.2f*std::abs(g-slowLoad));
            float excitation=turbulence*(.70f+.30f*flexLoad);
            detail+=excitation*(.88f*seat.process(wakeNoise,54,.58f)
                              +.36f*tail.process(wakeNoise,108,.62f)
                              +.10f*resonance.process(wakeNoise,274,.26f));
            common+=hinge*.10f*slot.process(eddy,387*pitch,.78f);
            // Most cavity roar occurs with the doors open. Short impulses
            // excite the linkage at actual travel stops, even in replay.
            if((wheel.target>=.9999f && lastWheel<.9999f)||(wheel.target<=.0001f && lastWheel>.0001f))
                mechanism=wheel.target>.5f?1.22f:.86f;
            lastWheel=wheel.target;
            float rub=cabin(g,wingMotion.approach(.014f),eddy,n);
            if(gear+travel>1.e-5f){
                // Wheel in the slipstream. The doors and lip roar during
                // travel, leaving a deeper, irregular wheel-well resonance.
                float throb=std::clamp(gearGust.process(eddy,7.f,.8f)*36.f,-1.f,1.f);
                float lowered=.69f*tyre.process(eddy,134*pitch,.74f)
                             +.205f*gearLip.process(n,295*pitch,.28f)
                             +.176f*gearEdge.process(wakeNoise,615*pitch,.60f)
                             +.53f*gearThrum.process(wakeNoise,78*pitch,.62f);
                float doors=.61f*well.process(n,94*pitch,.54f)
                           +.16f*gearDoor.process(eddy,515*pitch,.40f);
                common+=(1.f+.21f*throb)*(gear*lowered+travel*doors);
            }
            common+=.66f*brakes*brakeWake.process(eddy,78*pitch,.49f)
                   +.43f*shear*skidWash.process(n,144*pitch,.54f);
            // The stop is mechanical and stays audible at low airspeed.
            detail+=(.75f*mechanism+.083f*travel)*knuckle.process(random(),236,.23f)
                   +.84f*mechanism*housing.process(n,106,.19f);
            mechanism*=.99942f;
            float robin=tug.sample(eddy,gust);
            float remote=externalTug.approach(.079f);
            float electric=motor.sample(n,gust);
            piston.step();
            float tone=indicator(te.approach(.095f),beep.approach(.01f));
            float pan=slip*.44f;
            float click=0;
            if(knock+ring>1.e-5f){
                click=knock*(.12f*n+strike.process(n,timbre,.28f))
                     +ring*returnSpring.process(eddy,timbre*.40f,.10f);
                knock*=.9957f;ring*=.9988f;
            }
            float amount=rain.approach(.038f);
            shower.step(amount,speed);
            surround.step(n,eddy);
            float roll=groundRoll.approach(.042f),bounce=suspension.approach(.011f);
            if(roll+bounce>1.e-5f){
                detail+=roll*(.69f*wheelWell.process(n,79.f+.6f*speed*49.f,.46f)
                        +.26f*surface.process(eddy,364.f*pitch,.65f));
                detail+=bounce*1.23f*thump.process(wakeNoise,58.f,.21f);
            }
            const float openPane=window.sample(Airway::Window,speed,slip);
            const float inlet=scoop.sample(Airway::Scoop,speed,slip);
            const float plunger=nozzle.sample(Airway::Nozzle,speed,slip);
            for(int k=0;k<2;k++){
                float spatial=ear[k].sample(.24f*n+.94f*random(),pitch,1+(k?pan:-pan),brakes,gust,
                                            std::max(0.f,.28f*stall+.75f*turbulence+(k?1:-1)*asymmetry),
                                            shear*(.71f+(k?1:-1)*.44f*slip),opening);
                // Carry the measured spanwise difference into the leading
                // rustle. Positive means the starboard wing is loaded first.
                float direction=std::clamp(toward*.92f+cross*.18f,-.79f,.79f);
                spatial+=(.29f*onrush+.23f*fabsf(toward))*(1.f+(k?direction:-direction))
                       *leak[k].process(random(),907.f*pitch+350.f*hit,.93f);
                float openings=openPane*(k?.44f:1.f)+inlet*(k?.32f:1.f)+plunger*(k?.80f:1.f);
                const float wind=energy*(openings+pressure*(common+spatial));
                const float controls=detail+rub*(1.f+(k?hissPan:-hissPan))+click*(1.f+(k?handPan:-handPan));
                float cockpit=wind+tone+1.12f*controls+shower.level[k]+(k?surround.right:surround.left)+electric;
                float exterior=.19f*energy*spatial+.48f*shower.level[k];
                float view=cockpit*(1.f-remote)+exterior*remote;
                if(piston.mode)view+=(k?piston.right:piston.left)*(1.f-remote);
                (k?right:left)[i]=peakGuard(master*(view+robin*(1.f+(k?.56f:-.56f)*tug.side)));
            }
        }
    }
    void parameters(const Flight& f,const Controls& c,bool mute,bool vario,float gain=.70f,
                    const Weather* weather=nullptr,const instrument::Contacts* contacts=nullptr,
                    float robinCamera=0.f,float grobCamera=0.f) {
        auto clip=[](double x,double lo,double hi){return float(std::isfinite(x)?std::clamp(x,lo,hi):0.);};
        externalTug.desired=robinCamera>0.f?1.f:0.f;
        tug.observe(f,robinCamera);motor.observe(f);surround.observe(f,weather,contacts);
        piston.observe(f,grobCamera);
        auto event=f.pilot.clicks;
        bool cut=mute||f.crashed||f.time<lastSample||f.time-lastSample>.26;
        if(cut)
            latchEvent.store(0,std::memory_order_relaxed);
        else if(event>observed)
            latchEvent.store(event&15u,std::memory_order_relaxed);
        observed=event;lastSample=f.time;
        window.position.desired=clip(f.vent,0,1);
        scoop.position.desired=clip(f.pilot.scoop,0,1);
        nozzle.position.desired=clip(f.pilot.nozzle,0,1);
        tas.desired=clip(f.tas,0,85);
        rain.desired=clip(f.rain<=1.?f.rain:1.+.28*(f.rain-1.),0,1.84);
        const auto& l=f.landing;
        const double soil=l.surface==FieldSurface::Runway?.29:l.surface==FieldSurface::Grass?.54:l.surface==FieldSurface::LowCrop?.86:
                          l.surface==FieldSurface::Ploughed?1.15:.77;
        groundRoll.desired=l.rolling?clip(soil*l.speed/22.,0,1.3):0.f;
        suspension.desired=l.rolling?clip(l.shock*.7+std::abs(l.stroke)*15.,0.,1.65):0.f;
        if(f.tow.onWheel){
            auto v=std::hypot(f.extra[0],f.extra[1]);
            groundRoll.desired=clip(.32*v/22.,0.,.56);
            suspension.desired=clip(v*.012*(.41+.39*std::sin(f.tow.travel*1.29)),0.,.37);
        }
        load.desired=clip(f.g,-2,6);
        shudder.desired=clip(.60*f.shudder+.48*f.stall,0,1);
        beta.desired=clip(f.beta,-1,1);
        te.desired=clip(f.vario,-10,7);
        const auto& d=f.surfaces;
        brake.desired=clip(d.brake,0,1);
        wake.desired=clip(f.unsteady,0,1);
        side.desired=clip((f.sepR-f.sepL)*.65,-.55,.55);
        wheel.desired=clip(d.gear,0,1);
        wheelTravel.desired=clip(4*d.gear*(1.-d.gear),0,1);
        scrub.desired=clip(f.surfaceDrag/55.,0,1);
        vibration.desired=clip(f.structure.flutter,0,1);
        bending.desired=clip(f.structure.modeRate*.45,-1,1);
        rough.desired=clip(f.buffet,0,1);
        surge.desired=clip(f.airSurge,0,1);
        // The shell responds to changing load, not to a hidden positive
        // air mass velocity. The sustained indication belongs to the TE audio.
        rising.desired=clip(1.55*std::abs(f.g-f.structure.meanG)+.42*std::abs(f.tailGust),0.,1.);
        lean.desired=clip(f.acrossFlow*2.6,-1,1);
        crossGust.desired=clip(f.finGust*4.4,-1,1);
        beep.desired=vario?clip(gain,0,1):0.f;
        wingMotion.desired=clip(.5*(f.flow.flexRateL+f.flow.flexRateR),-2.,2.);
        volume.desired=(mute||f.crashed)?0.f:1.f;
        if(cut)discontinuity.fetch_add(1,std::memory_order_relaxed);
    }
};
}
struct Sound::Impl {
    AVAudioEngine *engine=nil;
    std::shared_ptr<Render> render;
};
Sound::Sound() : p(std::make_unique<Impl>()) {}
Sound::~Sound(){ stop(); }
void Sound::start(){
    if(p->engine) return;
    @try {
        AVAudioEngine *engine=[[AVAudioEngine alloc] init];
        AVAudioFormat *out=[engine.outputNode outputFormatForBus:0];
        if(!out.channelCount || out.sampleRate<=0) return;
        AVAudioFormat *format=[[AVAudioFormat alloc] initStandardFormatWithSampleRate:rate channels:2];
        auto data=std::make_shared<Render>();
        AVAudioSourceNode *source=[[AVAudioSourceNode alloc] initWithFormat:format
            renderBlock:^OSStatus(BOOL *silence,const AudioTimeStamp *,AVAudioFrameCount count,AudioBufferList *buffers){
                if(buffers->mNumberBuffers!=2) return kAudio_ParamError;
                *silence=NO;
                data->mix(static_cast<float*>(buffers->mBuffers[0].mData),
                          static_cast<float*>(buffers->mBuffers[1].mData),count);
                return noErr;
            }];
        [engine attachNode:source];
        [engine connect:source to:engine.mainMixerNode format:format];
        NSError *error=nil;
        if([engine startAndReturnError:&error]) {
            p->render=data;
            p->engine=engine;
        } else NSLog(@"Glider audio unavailable: %@",error);
    } @catch(NSException *error) { NSLog(@"Glider audio unavailable: %@",error); }
}
void Sound::update(const Flight& f,const Controls& c,bool muted,bool varioEnabled,float varioGain,
                   const Weather* weather,const instrument::Contacts* contacts,float robinCamera,float grobCamera){
    if(p->render) p->render->parameters(f,c,muted,varioEnabled,varioGain,weather,contacts,robinCamera,grobCamera);
}
void Sound::stop(){
    if(p->engine) [p->engine stop];
    p->engine=nil;
    p->render.reset();
}
