#pragma once
// Stored in Flight, advanced only by the fixed-rate human controller. No
// render clock or pointer state is needed to reconstruct a grip on replay.
// The pilot always has at least one hand on the column. The other follows
// the latest requested setting, including changes during the reach.
struct PilotMotion {
    enum Task : unsigned char { None, Gear, Brake, Flaps, Tow, Window, Scoop, Nozzle, Instrument, Guard, Contactor, Encoder };
    enum Phase : unsigned char { Idle, Pass, Reach, Clear, Slide, Seat, Wait, Withdraw, Recover, PullCable, HoldCable, SpringBack, ReleasePinch, ReadyTow, LeaveTow };
    Task task=None;
    Phase phase=Idle;
    bool active=false;
    bool pullingVent=false; // keep the selected contact face until the hand leaves
    // Monotonic within the replay. The low nibble identifies the last
    // audible event, so a short latch is not lost between video frames.
    uint32_t clicks=0, releaseSeen=0;
    float cable=0,window=0,scoop=0,nozzle=0;
    bool ventilation()const{return task==Window||task==Scoop||task==Nozzle;}
    void cue(bool locked){
        if(ventilation()||(task==Brake && brake!=0))return;
        clicks=((clicks&~15u)+16u)|(task==Tow?8u:unsigned(task))|(locked?4u:0u);
    }
    float roll=0, pitch=0, gear=0, brake=0, flap=0;
    float transfer=0, reach=0, turn=0, elapsed=0, start=0, target=0, duration=0;
    static float ease(float x){
        x=std::clamp(x,0.f,1.f);
        return x*x*(3-2*x);
    }
    // While still low on tow the hand parks on the release. The short
    // excursion to the flap gate has no intervening rest pose. Keep its
    // clock in Flight so replay and rendering at different rates agree.
    float towReach=0;
    bool towSelecting=false;
    float towGate()const{return ease((towReach-.81f)/.19f);}
    void flapClick(bool seated){
        clicks=((clicks&~15u)+16u)|unsigned(Flaps)|(seated?4u:0u);
    }
    void launchGrip(const Controls& c,double dt,bool anticipate){
        if(phase!=ReadyTow||c.releaseSerial!=releaseSeen)return;
        const float desired=float(std::clamp(c.flap,-1,3));
        float diff=desired-flap;
        float step=float(dt/(diff!=0.f||anticipate?.455:.477));
        if(diff!=0.f||anticipate){
            towReach=std::min(1.f,towReach+step);
            if(towReach>=1.f&&diff!=0.f){
                if(!towSelecting){flapClick(false);towSelecting=true;}
                const float slew=float((diff<0.f?1.25:4.35)*dt);
                flap=std::abs(diff)<=slew?desired:flap+std::copysign(slew,diff);
            }
        }else{
            float was=towReach;
            towReach=std::max(0.f,towReach-step);
            if(towSelecting&&was>.81f&&towReach<=.81f){
                flapClick(true);towSelecting=false;
            }
        }
    }
    float value(Task t)const{return t==Gear?gear:t==Brake?brake:t==Tow?cable:
        t==Window?window:t==Scoop?scoop:t==Nozzle?nozzle:flap;}
    static float demand(Task t,const Controls& c){
        if(t==Window)return c.vent?1:0;
        if(t==Scoop)return c.scoop&&!c.vent?1:0;
        if(t==Nozzle)return c.nozzle?1:0;
        if(t==Gear)return c.gear>.5?1:0;
        if(t==Brake)return float(std::clamp(c.brake,0.,1.));
        return float(std::clamp(c.flap,-1,3));
    }
    void enter(Phase next){phase=next;elapsed=0;}
    // Each hand-driven stroke takes 18% longer. Keep the spring return,
    // mechanical stops and time allowed for follow-up inputs in real time.
    static constexpr float handDurationScale=1.18f;
    static constexpr float ventilationReach=.46f;
    void move(float cmd){
        start=value(task);target=cmd;
        float dist=std::abs(target-start);
        duration=task==Nozzle?(.08f+.145f*dist):
                 ventilation()?(.10f+(task==Window?.50f:.27f)*dist):
                 task==Gear?(.12f+dist*(cmd>start?.68f:.88f)):
                 task==Brake?(.11f+.36f*dist):(.09f+.078f*dist);
        enter(Slide);
    }
#include "SustainerHand.hpp"
    // The trimmer and primary controls remain independent of these tasks.
    void step(double seconds,const Controls& c,bool controllerReady=true){
        active=true;roll=float(c.stick);pitch=float(c.pull);
        // Use the same phase clock on approach and interrupted withdrawal
        // so an interlock change cannot jump the hand to a new position.
        bool moving=phase!=Idle&&phase!=HoldCable&&phase!=SpringBack&&phase!=Wait;
        elapsed+=float(moving?seconds/handDurationScale:seconds);
        auto progress=[&](float length){return ease(elapsed/length);};
        auto pending=[&](Task t){
            // The two interlocked controls must reach the exact stop,
            // including a stroke interrupted within microns of closed.
            if(t==Window||t==Scoop||t==Nozzle)return value(t)!=demand(t,c);
            return std::abs(value(t)-demand(t,c))>.00001f;
        };
        float cmd=demand(task,c);
        // The scoop must be stowed before sliding under the fixed shell.
        // Yield the left hand to a flight control even halfway through a
        // stroke, resuming from the physical position after the hand is free.
        bool urgent=pending(Gear)||pending(Brake)||pending(Flaps)||c.releaseSerial!=releaseSeen;
        auto& request=c.electrical;
        // A premature detent is consumed while the FCU is still locked.
        // Never retain a queued throttle across switch-off or a tow.
        // If a gear, flap, release or brake action takes precedence, don't
        // spool up seconds later on returning to the dial. Retain reductions
        // in power and the brake request. Catching up this counter alone
        // doesn't rotate the mechanical encoder or make a detent sound.
        detent=false;
        if(!controllerReady||!request.power||!request.guard||!request.display||
           (urgent&&request.clicks>panel.clicks))
            panel.clicks=request.clicks;
        if(atPanel()){
            touchPanel(request,seconds,urgent);return;
        }
        // To reverse the panel plunger the fingers must come off the
        // current face before they can engage the other one.
        bool reverse=task==Nozzle&&pullingVent!=c.nozzle;
        if(ventilation()&&(urgent||reverse)&&phase!=Withdraw&&phase!=ReleasePinch){
            duration=.22f;
            if(turn>0){
                start=turn;enter(ReleasePinch);
            }else{
                elapsed=phase==Reach?std::max(0.f,ventilationReach-elapsed)*(duration/ventilationReach):0;
                phase=Withdraw;
            }
        }
        switch(phase){
            case ReadyTow:
                // Grip is already closed. Only the actual stroke is left.
                if(c.releaseSerial!=releaseSeen){
                    releaseSeen=c.releaseSerial;enter(PullCable);
                    towSelecting=false;
                }else if(!c.holdRelease){
                    towReach=std::max(0.f,towReach-float(seconds/.42));
                    if(towReach==0){towSelecting=false;enter(LeaveTow);}
                }
                break;
            case Idle:{
                Task next=nextSwitch(request);
                if(!urgent&&next!=None&&((next==Instrument||(next==Contactor&&!request.power))||
                    !(pending(Window)||pending(Scoop)||pending(Nozzle)))){
                    prepare(next,request);break;
                }
                task=c.releaseSerial!=releaseSeen?Tow:pending(Gear)?Gear:pending(Brake)?Brake:pending(Flaps)?Flaps:
                     scoop>0&&demand(Scoop,c)==0?Scoop:pending(Window)?Window:pending(Scoop)?Scoop:pending(Nozzle)?Nozzle:None;
                if(task==Tow)releaseSeen=c.releaseSerial;
                if(task==Nozzle)pullingVent=c.nozzle;
                if(task!=None)enter(task==Gear?Pass:Reach);
                break;
            }
            case Pass:
                transfer=progress(.225f);
                if(transfer>=1)enter(pending(task)?Reach:Recover);
                break;
            case Reach:
                reach=progress(ventilation()?ventilationReach:task==Tow?.375f:task==Gear?.28f:task==Flaps?.342f:.235f);
                if(reach>=1&&ventilation())duration=.43f;
                if(reach>=1)enter(task==Tow?PullCable:pending(task)?Clear:Withdraw);
                break;
            case PullCable:
                // An abort remains immediate even if the hand has just
                // taken the flap lever. Meet the knob before it trips.
                towReach=std::max(0.f,towReach-float(seconds/.111));
                cable=progress(.186f);
                if(cable>=1){cue(false);enter(HoldCable);}
                break;
            case HoldCable:
                // A short mechanical stop, independent of key-up.
                if(elapsed>=.155f)enter(SpringBack);
                break;
            case SpringBack:
                // Let go under tension. The hand lags the cap on the way back.
                cable=1-progress(.120f);
                if(cable<=0){cue(true);enter(Withdraw);}
                break;
            case Clear:
                turn=progress(task==Brake?.078f:.103f);
                if(turn>=1){
                    cue(false);
                    if(pending(task))move(cmd);
                    else enter(Seat);
                }
                break;
            case Slide:{
                // Keep the grip clear during a reversal. Do not seat at a
                // crossed flap notch, or introduce steps in the brake sweep.
                if(cmd!=target)move(cmd);
                float t=progress(duration);
                // The gas spring helps the forward stroke. Carry it
                // through the midpoint before easing into the keeper.
                if(task==Gear&&target>start)t+=.24f*t*(1.f-t);
                float &v=task==Window?window:task==Scoop?scoop:task==Nozzle?nozzle:task==Gear?gear:task==Brake?brake:flap;
                v=t>=1?target:start+(target-start)*t;
                if(t>=1)enter(Seat);
                break;
            }
            case Seat:
                turn=1-progress(task==Brake?.085f:.102f);
                if(turn<=0){cue(true);enter(Wait);}
                break;
            case Wait:
                // Allow more adjustments before releasing a side grip.
                if(pending(task))enter(Clear);
                else if(elapsed>=(pending(Gear)||pending(Flaps)||pending(Brake)?.05f:
                                   task==Brake?.30f:.115f)){duration=.43f;enter(Withdraw);}
                break;
            case ReleasePinch:
                turn=start*(1-progress(.068f));
                if(turn<=0)enter(Withdraw);
                break;
            case LeaveTow:
            case Withdraw:
                reach=1-progress(ventilation()?duration:task==Tow?.355f:task==Gear?.28f:task==Flaps?.387f:.235f);
                if(reach<=0){
                    if(task==Gear)enter(Recover);
                    else {task=None;enter(Idle);}
                }
                break;
            case Recover:
                transfer=1-progress(.225f);
                if(transfer<=0){task=None;enter(Idle);}
                break;
        }
    }
};
