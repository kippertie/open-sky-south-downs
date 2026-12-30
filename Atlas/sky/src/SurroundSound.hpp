#pragma once
// Flight-thread events are transferred only as atomics. The mixer has no
// terrain or weather queries, heap allocations, locks or per-event files.
struct SurroundSound {
    Param roll{0},thump{0},bearing{0},flyby{0},motor{0},direction{0};
    Band cavity,clap,rumble,crackle,reflect,exhaust;
    float phase=0,left=0,right=0;
    void observe(const Flight& f,const Weather* w,const instrument::Contacts* contact){
        auto q=w?squall::signal(*w,f.time,Axis{f.x,f.y,f.z},f.right):squall::Pulse{};
        roll.desired=float(q.roll);thump.desired=float(q.crack);bearing.desired=float(q.pan);
        double amplitude=0.,frequency=0.,side=0.;
        if(contact)for(unsigned k=0;k<contact->count;k++){
            const auto& item=contact->points[k];if(!item.powered||item.dedicatedSound||item.range>1370.)continue;
            Axis d{item.east,item.north,item.vertical},towards=d.unit();
            double distance=d.length();
            double level=fronts::fade((1370.-distance)/940.)*66./std::max(47.,distance);
            level*=.52+.75*item.power;
            if(level<=amplitude)continue;
            Axis velocity{sin(item.track)*item.speed,cos(item.track)*item.speed,0.};
            Axis own{f.extra[0],f.extra[1],f.extra[2]};
            double shift=std::clamp((340.+own.dot(towards))/(340.+velocity.dot(towards)),.71,1.44);
            frequency=(26.+19.5*item.power)*shift;
            amplitude=level;side=std::clamp(towards.dot(f.right),-1.,1.);
        }
        flyby.desired=float(amplitude*(1.+.4*f.vent));
        motor.desired=float(frequency);
        direction.desired=float(side);
    }
    void begin(bool cut){
        for(auto* p:{&roll,&thump,&bearing,&flyby,&motor,&direction}){
            p->latch();if(cut)p->value=p->target;
        }
        if(cut){cavity={};clap={};rumble={};crackle={};reflect={};exhaust={};phase=0.;}
    }
    void step(float n,float eddy){
        left=right=0.f;
        float power=roll.approach(.037f),attack=thump.approach(.013f);
        float pan=bearing.approach(.067f);
        if(power+attack>2.e-5f){
            float low=rumble.process(eddy,48.f,.54f)*1.34f+cavity.process(n,72.f,.64f)*.81f;
            float body=clap.process(n,136.f,.79f)*.64f+crackle.process(eddy,372.f,.85f)*.21f;
            float reflections=reflect.process(n-eddy*.71f,99.f,.71f)*.46f;
            float hit=power*low+attack*(body+low*.48f);
            left+=hit*(1.f-pan*.33f)+power*reflections*.57f;
            right+=hit*(1.f+pan*.33f)+power*reflections;
        }
        float amount=flyby.approach(.086f);
        float side=direction.approach(.074f);
        if(amount<.00001f&&motor.target==0.f){motor.value=0.;return;}
        if(motor.value<.01f)motor.value=motor.target;
        float speed=motor.target>0?motor.approach(.069f):motor.value;
        phase+=turn*speed/rate;
        if(phase>=turn)phase-=turn;
        float pipe=exhaust.process(n,5.78f*speed,.19f);
        float prop=amount*(.023f*sinf(phase)+.071f*sinf(2.f*phase+.17f)+.026f*sinf(4.f*phase)
                          +.014f*sinf(6.f*phase-.49f)+.011f*sinf(9.f*phase)+.065f*pipe);
        left+=prop*(1.f-side*.59f);right+=prop*(1.f+side*.59f);
    }
};
