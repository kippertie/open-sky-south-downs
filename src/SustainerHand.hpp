// Part of PilotMotion. The selected switch positions can get ahead of
// the hand. The electrical system receives the actual contacts, so a
// requested power change cannot be replayed after a failed start.
    fes::Controls panel;
    float flick=0.,spin=0.,rewind=0.,pawl=0.,push=0.;
    bool pressing=false,detent=false;
    bool atPanel()const{return task>=Instrument&&task<=Encoder;}
    Task nextSwitch(const fes::Controls& request)const{
        if(panel.power&&(!request.guard||!request.power))return Contactor;
        if(request.display!=panel.display)return Instrument;
        if(panel.guard!=request.guard)return Guard;
        if(panel.guard&&panel.power!=request.power)return Contactor;
        if(panel.press!=request.press||panel.clicks!=request.clicks)return Encoder;
        return None;
    }
    float position(Task t,const fes::Controls& e)const{
        return t==Guard?e.guard:t==Contactor?e.power:t==Instrument?e.display:0;
    }
    void prepare(Task t,const fes::Controls& request){
        task=t;spin=rewind=pawl=push=reach=turn=0;
        pressing=t==Encoder&&panel.press!=request.press;
        flick=position(t,panel);start=flick;target=position(t,request);
        enter(Reach);
    }
    void touchPanel(const fes::Controls& request,double dt,bool interrupt){
        float approach=task==Encoder?.397f:.338f;
        auto release=[&]{
            start=turn;enter(Seat);
        };
        // If a flight control needs the hand during an approach, reverse
        // smoothly. The guard finishes its current stroke before moving on.
        if(interrupt&&(phase==Reach||phase==Clear||phase==Wait)){
            if(phase==Reach){
                elapsed=std::max(0.f,approach-elapsed)*.22f/approach;
                duration=.22f;phase=Withdraw;
            }else release();
        }
        switch(phase){
            case Reach:
                reach=ease(elapsed/approach);
                if(reach>=1)enter(Clear);
                break;
            case Clear:
                turn=ease(elapsed/(task==Encoder?.114f:.075f));
                if(turn>=1){
                    if(task==Encoder){enter(Wait);break;}
                    start=position(task,panel);target=position(task,request);
                    if(start==target)release();else enter(Slide);
                }
                break;
            case Slide:{
                double progress=ease(elapsed/(task==Guard?.193f:.094f));
                flick=float(start+(target-start)*progress);
                if(progress>=.5){
                    if(task==Instrument)panel.display=target>.5;
                    if(task==Guard)panel.guard=target>.5;
                    if(task==Contactor)panel.power=target>.5&&panel.guard;
                }
                if(progress>=1.)release();
                break;
            }
            case Wait:{
                // An acknowledgement pushes the encoder on its axis. A
                // rotation feeds individual detents and releases between
                // successive twists, so the wrist never winds up.
                if(pressing){
                    push=ease(elapsed/.061f)*(1-ease((elapsed-.069f)/.066f));
                    if(elapsed>=.061f)panel.press=request.press;
                    if(elapsed>=.135f){push=0.;release();}
                    break;
                }
                int step=request.clicks>panel.clicks?1:request.clicks<panel.clicks?-1:0;
                if(nextSwitch(request)!=Encoder&&nextSwitch(request)!=None){release();break;}
                if(rewind>0){
                    rewind+=float(dt)/.132f;
                    turn=1.f-.48f*ease(rewind*3.f)*ease((1.f-rewind)*3.f);
                    spin=pawl*(1.f-2.f*ease((rewind-.15f)/.7f));
                    if(rewind>=1.f){spin=-pawl;turn=1.;rewind=0;}
                    elapsed=0;
                }else if(step){
                    if(std::abs(spin+step*.026f)>.29f){pawl=spin;rewind=.001f;}
                    else {panel.clicks+=step;spin+=step*.026f;detent=true;}
                    elapsed=0;
                }else if(elapsed>.335f||panel.press!=request.press)release();
                break;
            }
            case Seat:
                turn=start*(1.f-ease(elapsed/.085f));
                if(turn<=0){duration=interrupt?.22f:.324f;enter(Withdraw);}
                break;
            case Withdraw:
                reach=1.f-ease(elapsed/duration);
                if(reach<=0){
                    task=None;spin=rewind=pawl=push=reach=turn=0.;
                    pressing=false;enter(Idle);
                }
                break;
            default:break;
        }
    }
