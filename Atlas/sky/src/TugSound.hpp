#pragma once
// One source clock for the propeller and engine. The straight-through
// exhaust of a flat four fires twice per turn, four blades pass the
// microphone per turn. A discrete step in throttle never resets phase.
struct TugSound {
    Param speed{0},loudness{0},prop{0},pan{0},wire{0};
    Band pipe,hiss,whistle;
    float phase=0,irregular=0,side=0;
    void observe(const Flight& f,float chase=0.f){
        auto& t=f.tow;
        if(!t.present(f.time)||(t.home.stopped>=0.&&t.rpm<110.)){
            speed.desired=loudness.desired=prop.desired=wire.desired=pan.desired=0.f;
            return;
        }
        if(chase>0.f){
            // A following microphone has no closing speed or window
            // filtering. Widen the perspective as the observer pulls back.
            speed.desired=float(t.rpm/60.);
            loudness.desired=float((.098+.226*t.power)*std::min(1.f,19.f/chase)*
                                   std::clamp(t.rpm/720.,0.,1.));
            prop.desired=float(t.power);pan.desired=0.f;
            wire.desired=float(.48*std::min(1.,t.tension/640.));
            return;
        }
        Axis d=t.tug-Axis{f.x,f.y,f.z},n=d.unit();
        Axis v=t.velocity-Axis{f.extra[0],f.extra[1],f.extra[2]};
        double doppler=std::clamp(343./(343.+v.dot(n)),.76,1.34);
        double attenuation=std::min(1.,57./std::max(1.,d.length()));
        double window=1.+.39*f.vent+.14*f.pilot.nozzle;
        speed.desired=float(t.rpm*doppler/60.);
        loudness.desired=float((.036+.109*t.power)*attenuation*window);
        prop.desired=float(t.power);
        pan.desired=float(n.dot(f.right));
        wire.desired=float(std::min(1.,t.tension/640.)*std::min(1.,f.ias/30.));
    }
    void begin(bool cut){
        for(auto* p:{&speed,&loudness,&prop,&pan,&wire}){
            p->latch();if(cut)p->value=p->target;
        }
        if(cut){pipe={};hiss={};whistle={};irregular=0.;}
    }
    float sample(float n,float gust){
        auto level=loudness.approach(.047f);
        if(level<.000001f)return 0.f;
        auto f=speed.approach(.042f),power=prop.approach(.035f);
        auto load=wire.approach(.062f);
        side=pan.approach(.032f);
        irregular+=.0024f*(n-irregular);
        phase+=turn*f/rate*(1.f+(.32f-.25f*power)*irregular+.0009f*gust);
        if(phase>turn)phase-=turn;
        float firing=sinf(2*phase+.10f*sinf(phase));
        float blades=sinf(4*phase+.62f);
        float exhaust=.33f*firing+.11f*sinf(6*phase+.22f)+.068f*sinf(10*phase);
        float rotor=(.18f+.17f*power)*blades+.105f*sinf(8*phase+.14f)+.088f*sinf(12*phase+.85f);
        float pulse=.71f+.23f*blades+.19f*firing;
        float noise=pulse*(.56f*pipe.process(n,98.f+2.4f*f,.57f)+.28f*hiss.process(n,704.f+11.3f*f,.94f));
        return level*((exhaust+rotor)*(1.f+1.13f*irregular)+noise)+
               .018f*load*whistle.process(n,230.f+415.f*load,.12f);
    }
};
