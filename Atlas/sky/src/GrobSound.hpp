#pragma once

// Live sound of the direct-drive Grob 2500 E1 and its two-bladed Hoffmann.
// The flight thread supplies the mechanical state. The audio thread owns the
// shaft clock, acoustic paths and noise sources and never reads a live Flight.
struct GrobSound {
    enum Mode : unsigned { Equipped=1, Magneto=2, Cranking=4, Firing=8 };
    static constexpr unsigned pitchShift=4,pitchMask=3u<<pitchShift;
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    std::atomic<unsigned> desiredMode{0};
    std::atomic<float> azimuth{0.f};
    Param shaft{0},throttle{0},torque{0},pressure{0},coarse{0},feather{1},rough{0},firing{0};
    Param starter{0},battery{1},outdoors{0},attenuation{1},vent{0};

    struct PressurePulse {
        float decay=0,attack=0;
        void strike(float a){decay+=a;attack+=a;}
        float step(float tail,float rise){
            decay*=tail;
            attack*=rise;
            return decay-attack;
        }
    };
    struct AcousticState {
        PressurePulse exhaust,edge,bank;
        Band pipe,manifold,intake,tappet,tip,trail,bulkhead,panel,canopy,solenoid,pinion,gear;
        uint32_t randomState=0x2136f71u;
        unsigned cylinder=0;
        float stroke=0,meshPhase=0,wander=0,exhaustMean=0,edgeMean=0,bankMean=0,tick=0;
        float shiftCue=0,shiftFrequency=780,starterCue=0;

        float random(){
            randomState^=randomState<<13;
            randomState^=randomState>>17;
            randomState^=randomState<<5;
            return float(randomState>>8)*(2.f/16777216.f)-1.f;
        }
    } wave;

    unsigned mode=0;
    bool quiet=true;
    static constexpr int fadeFrames=384;
    int fade=fadeFrames;
    float left=0,right=0,carryL=0,carryR=0;

    void observe(const Flight& f,float camera){
        if(!f.isGrob()){
            desiredMode.store(0,std::memory_order_release);
            return;
        }
        auto clip=[](double x,double lo,double hi){return float(std::isfinite(x)?std::clamp(x,lo,hi):lo);};
        const auto& s=f.tourer.engine;
        const float hz=clip(s.rpm/60.,0.,85.);
        const float trueAir=clip(f.tas,0.,100.);
        const float localWash=clip(s.slipstream,0.,50.);
        const float aerodynamic=clip(std::abs(s.torque)/205.,0.,1.35);
        shaft.desired=hz;
        throttle.desired=clip(s.throttle,0.,1.);
        torque.desired=s.firing?std::max(aerodynamic,clip(s.watts/std::max(25.f,turn*hz)/205.,0.,1.35)):aerodynamic;
        coarse.desired=clip(s.coarse,0.,1.);
        feather.desired=clip(s.feather,0.,1.);
        // Advancing flow persists with the magneto off. The actual slipstream
        // contributes to the unsteady pressure at the tips under power.
        pressure.desired=clip((trueAir+localWash)/78.,0.,1.3);
        rough.desired=clip(s.rough,0.,1.);
        battery.desired=clip((s.volts-5.)/7.5,0.,1.15);
        vent.desired=clip(f.vent,0.,1.);
        outdoors.desired=camera>0.f?1.f:0.f;
        attenuation.desired=camera>0.f?std::min(1.f,14.f/std::max(5.f,camera)):1.f;
        const auto angle=std::isfinite(s.azimuth)?std::remainder(s.azimuth,double(turn)):0.;
        azimuth.store(float(angle),std::memory_order_relaxed);
        unsigned next=Equipped|(unsigned(s.selected)<<pitchShift);
        if(s.ignition)next|=Magneto;
        if(s.cranking)next|=Cranking;
        if(s.firing)next|=Firing;
        desiredMode.store(next,std::memory_order_release);
    }

    void begin(bool cut){
        unsigned next=desiredMode.load(std::memory_order_acquire);
        if(!(next&Equipped)){
            mode=0;
            left=right=0;
            return;
        }
        const bool reset=cut||!(mode&Equipped);
        for(auto* p:{&shaft,&throttle,&torque,&pressure,&coarse,&feather,&rough,
                     &battery,&outdoors,&attenuation,&vent}){
            p->latch();
            if(reset)p->value=p->target;
        }
        firing.target=next&Firing?1.f:0.f;
        starter.target=next&Cranking?1.f:0.f;
        if(reset){
            firing.value=firing.target;
            starter.value=starter.target;
            carryL=left;
            carryR=right;
            fade=0;
            wave={};
            float position=2.f*azimuth.load(std::memory_order_relaxed)/turn;
            position-=2.f*floorf(position*.5f);
            wave.cylinder=unsigned(position);
            wave.stroke=position-float(wave.cylinder);
        }else{
            const unsigned changed=mode^next;
            if(changed&pitchMask){
                wave.shiftCue=.059f;
                wave.shiftFrequency=(next&pitchMask)==(unsigned(grob::Pitch::Feather)<<pitchShift)?555.f:919.f;
            }else if(changed&Magneto){
                wave.shiftCue=.028f;
                wave.shiftFrequency=1365.f;
            }
            if(changed&Cranking)wave.starterCue=next&Cranking?.136f:.069f;
        }
        mode=next;
    }

    void stereo(float mono,float side){
        left=mono-side;
        right=mono+side;
        if(fade<fadeFrames){
            const float t=float(++fade)/float(fadeFrames);
            const float mix=t*t*(3.f-2.f*t);
            left=carryL+(left-carryL)*mix;
            right=carryR+(right-carryR)*mix;
        }
    }

    void step(){
        if(!mode)return;
        const float hz=shaft.approach(.026f);
        const float crank=starter.approach(starter.target>0.f?.011f:.026f);
        if(hz<.04f&&shaft.target==0.f&&crank<1.e-5f&&starter.target==0.f&&
           wave.starterCue<1.e-5f&&wave.shiftCue<1.e-5f){
            if(!quiet){
                const auto position=wave.stroke;
                const auto cylinder=wave.cylinder;
                wave={};
                wave.stroke=position;
                wave.cylinder=cylinder;
                quiet=true;
            }
            stereo(0.f,0.f);
            outdoors.value=outdoors.target;
            attenuation.value=attenuation.target;
            return;
        }
        quiet=false;
        auto& w=wave;
        const float throttleOpen=throttle.approach(.044f);
        const float load=torque.approach(.052f);
        const float flow=pressure.approach(.078f);
        const float bladePitch=coarse.approach(.064f);
        const float feathered=feather.approach(.045f);
        const float jitter=rough.approach(.090f);
        const float firingLevel=firing.approach(firing.target>0.f?.022f:.016f);
        const float volts=battery.approach(.019f);
        const float outside=outdoors.approach(.060f);
        const float airDistance=attenuation.approach(.092f);
        const float pane=vent.approach(.070f);
        const float n=w.random();
        const float air=w.random();
        w.wander+=.0016f*(n-w.wander);

        // The 1-3-2-4 firing order alternates between the two banks over
        // two revolutions. Both the blade train and the combustion train
        // follow this single clock. The little speed ripple fades with load.
        const float rotation=std::min(1.f,hz*.18f);
        const float speed=std::min(1.2f,hz/56.67f);
        w.stroke+=2.f*hz/rate*(1.f+(.13f+.48f*jitter-.07f*load)*w.wander);
        if(w.stroke>=1.f){
            w.stroke-=1.f;
            w.cylinder=(w.cylinder+1u)&3u;
            constexpr float runner[]{1.03f,.87f,1.09f,.95f};
            const float side=(w.cylinder&1u)?-1.f:1.f;
            const float power=.34f+.50f*load+.29f*throttleOpen;
            const float pulse=runner[w.cylinder]*rotation*firingLevel*power*
                (1.f+(.054f+.29f*jitter)*n);
            w.exhaust.strike(pulse);
            w.edge.strike(pulse*(1.f+.14f*air));
            w.bank.strike(side*pulse);
            w.tick+=rotation*(.36f+.23f*load+.20f*jitter)*(1.f+.31f*air);
        }
        const float phase=.5f*turn*(w.stroke+float(w.cylinder&1u));
        const float sine=sinf(phase),cosine=cosf(phase);
        const float twice=2.f*sine*cosine,twiceCos=cosine*cosine-sine*sine;
        const float blade=.83f*twice+.558f*twiceCos;
        const float bladeCos=.83f*twiceCos-.558f*twice;
        const float fourth=2.f*blade*bladeCos;
        const float sixth=blade*(3.f-4.f*blade*blade);

        const float pressureWave=w.exhaust.step(.99565f,.9749f);
        const float edgeWave=w.edge.step(.9807f,.857f);
        const float bankWave=w.bank.step(.9939f,.970f);
        w.exhaustMean+=.0034f*(pressureWave-w.exhaustMean);
        w.edgeMean+=.012f*(edgeWave-w.edgeMean);
        w.bankMean+=.0025f*(bankWave-w.bankMean);
        const float bark=pressureWave-w.exhaustMean;
        const float pipe=w.pipe.process(bark,123.f,.58f);
        const float rasp=w.manifold.process(edgeWave,480.f,.82f);
        const float breath=w.intake.process(n,966.f+320.f*throttleOpen,.77f);
        const float exhaust=.225f*bark+.144f*pipe+.211f*rasp+.073f*(edgeWave-w.edgeMean)+
            (.032f+.095f*throttleOpen)*(.30f*firingLevel*rotation+edgeWave)*breath;
        const float valve=w.tappet.process(w.tick*air,1840.f,.67f)*.134f;
        w.tick*=.962f;

        // Thickness noise follows tip speed. Loading noise follows the
        // pressure and blade angle and remains when the engine windmills.
        const float bladeLoad=(1.f-.93f*feathered)*rotation;
        const float propDepth=bladeLoad*speed*(.23f+.37f*speed+.23f*load+.21f*flow);
        const float propeller=propDepth*((.160f+.044f*bladePitch)*blade+
            (.067f-.023f*bladePitch)*fourth+.027f*sixth+.015f*sine);
        const float slip=(.68f+.25f*blade+.09f*fourth)*propDepth;
        const float wake=slip*(.183f*w.tip.process(air,828.f+821.f*speed-185.f*bladePitch,.78f)+
            .087f*w.trail.process(n,2470.f+1000.f*speed-375.f*bladePitch,.86f));
        const float compression=rotation*(.018f+.009f*firingLevel+.046f*firingLevel*load+.030f*crank)*
            (.29f*sine+.67f*twice+.29f*fourth);

        float gearSound=0,selector=0;
        if(crank>1.e-5f||w.starterCue>1.e-5f){
            // Starter gear whine speeds up with the crankshaft. Compression
            // loads the drive cyclically until it disengages after catching.
            const float meshHz=std::clamp(35.f+108.f*hz,42.f,1470.f);
            w.meshPhase+=turn*meshHz*(1.f+.023f*blade+.011f*air)/rate;
            if(w.meshPhase>=turn)w.meshPhase-=turn;
            const float mesh=sinf(w.meshPhase);
            const float metal=w.gear.process(n,meshHz+280.f,.66f);
            gearSound=crank*(.29f+.71f*volts)*(.84f-.16f*twice)*
                ((.023f+.026f*rotation)*mesh+.010f*sinf(2.f*w.meshPhase)+.069f*metal);
            const float impulse=w.starterCue*n;
            gearSound+=1.15f*w.solenoid.process(impulse,152.f,.38f)+.84f*w.pinion.process(impulse,930.f,.41f);
            w.starterCue*=.9968f;
        }
        if(w.shiftCue>1.e-5f){
            selector=w.shiftCue*(.078f*n+.68f*w.panel.process(n,w.shiftFrequency,.36f));
            w.shiftCue*=.9959f;
        }

        // The nose radiates directly to the chase microphone. Inside the
        // firewall reduces the exhaust treble while the mounts and canopy
        // transmit a broader low rumble. The pilot sits left of the engine.
        const float mount=w.bulkhead.process(.74f*bark+compression,108.f,.42f);
        const float glazing=w.canopy.process(propeller+.53f*exhaust,259.f,.66f);
        const float cabin=.66f*exhaust+.51f*propeller+.76f*compression+.26f*mount+.19f*glazing+
            (.23f+.31f*pane)*wake+.21f*valve+1.25f*gearSound+selector;
        const float distanceTreble=.44f+.56f*airDistance;
        const float exterior=airDistance*(.77f*exhaust+1.16f*propeller+.21f*compression+
            distanceTreble*(.89f*wake+.57f*valve+.61f*gearSound));
        const float spread=w.bankMean-bankWave;
        const float cabinSide=.033f*cabin+.024f*spread;
        const float chaseSide=airDistance*(.039f*spread+.009f*propDepth*cosine);
        stereo(cabin+(exterior-cabin)*outside,cabinSide+(chaseSide-cabinSide)*outside);
    }
};
