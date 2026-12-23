#pragma once
// Synthesis only. A recorded FES start (Discus 2c) showed peaks around
// 94, 188, 281, 858 and 1670 Hz together. Tie tones to actual shaft speed,
// including the thinner decaying note as the blades start to fold.
struct ElectricSound {
    Param hz{0},watts{0},opened{0},braking{0},aligning{0},event{0},alarm{0};
    float phase=0.,brush=0.,flutter=0.,actuator=0.,click=0.,beep=0.,elapsed=0.;
    Band blades,cowl,detent;
    void observe(const Flight& f){
        const auto& s=f.motor;
        hz.desired=float(s.rpm/60.);
        watts.desired=float(std::sqrt(s.watts/22000.));
        opened.desired=s.opening;
        braking.desired=s.mode==fes::Rotor::Brake;
        aligning.desired=s.mode==fes::Rotor::Align;
        event.desired=float((s.guard?1:0)+(s.display?2:0)+(s.power?4:0)+(s.ready?8:0)
                            +16*(s.shaftClicks%4096)+int(s.ack%8)*131072);
        alarm.desired=s.lit()&&fes::danger(s.status());
    }
    void begin(bool cut){
        for(auto p:{&hz,&watts,&opened,&braking,&aligning,&alarm}){
            p->latch();if(cut)p->value=p->target;
        }
        float last=event.target;event.latch();
        if(cut){blades=cowl=detent={};click=flutter=beep=elapsed=0;}
        else if(last!=event.target)click=std::abs(last-event.target)<16.f?.25f:.09f;
    }
    float sample(float n,float gust){
        float f=hz.approach(.029f),a=opened.approach(.022f),q=watts.approach(.013f);
        float brake=braking.approach(.023f),park=aligning.approach(.025f),s=0;
        if(click>1.e-5f){
            s+=click*(.28f*n+.63f*detent.process(n,1540,.22f));
            click*=.993f;
        }
        if(alarm.target>0.||beep>.0001f){
            elapsed+=1.f/rate;if(elapsed>1.7f)elapsed=0.;
            beep+=.004f*((alarm.target>0.&&elapsed<.45f&&fmodf(elapsed,.25f)<.13f?.05f:0.f)-beep);
            s+=beep*sinf(980.f*turn*elapsed);
        }else elapsed=0.;
        if(f<.2f&&park<.0001f)return s;
        flutter+=.0019f*(n-flutter);
        phase+=turn*f*(1.f+.017f*flutter+.00055f*gust)/rate;
        if(phase>turn)phase-=turn;
        float depth=std::clamp(f/47.f,0.f,1.35f);
        float mod=.026f*sinf(phase)+.072f*sinf(2*phase);
        float blade=sinf(2.f*phase+mod);
        float hub=.076f*blade+.031f*sinf(4.f*phase+.58f)+.042f*sinf(6.f*phase+.18f)
                 +.012f*sinf(14.f*phase+.13f);
        float buff=blades.process(n,148.f+f*3.5f,.72f)*.23f+cowl.process(n,790.f+f*8.f,.91f)*.13f;
        s+=a*depth*(.57f+.65f*q)*(hub+(.72f+.34f*blade)*buff)*(1.f+.96f*flutter);
        float coil=.028f*sinf(18.f*phase+mod)+.043f*sinf(36.f*phase+2.f*mod)+.007f*sinf(54.f*phase+mod);
        s+=coil*std::min(1.f,depth*3.5f)*(.13f+.93f*q+1.19f*brake);
        actuator+=turn*(147.f+4.f*flutter)/rate;
        if(actuator>turn)actuator-=turn;
        s+=park*(.018f*sinf(actuator)+.007f*sinf(2.f*actuator+.21f));
        return s;
    }
};
