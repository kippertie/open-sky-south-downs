#pragma once
// G-LAKB simulation. The packs are assumed installed, connected and checked
// in the launch preparations. Requests are part of the replay command stream.
// Holding a switch through several physics substeps cannot retrigger a detent.
namespace fes {
constexpr double capacity=4200.; // Wh, two 14S packs in series
enum class Rotor : uint8_t { Park, Powered, Idle, Coast, Brake, Align, Stopped };
enum class Advice : uint8_t { None, Live, Supply, Starting, Airborne, Height, Speed,
    Vent, Rain, Windmill, Heat, Critical, Low, Voltage, Empty, Fold, Parked, Align };
struct Controls {
    bool display=false,guard=false,power=false;
    int clicks=0; // net shaft travel in tenths of a kW
    uint32_t press=0;
    void cover(){ guard=!guard;if(!guard)power=false; }
    void rotate(int steps,bool fine=false){
        clicks=std::clamp(clicks+std::clamp(steps,-300,300)*(fine?1:10),-100000000,100000000);
    }
};
struct State {
    Rotor mode=Rotor::Park;
    bool display=false,guard=false,power=false,ready=false;
    int dial=0,command=0;
    int64_t shaftClicks=0; // excludes cancelled commands
    uint32_t ack=0;
    Advice message=Advice::None;
    double boot=0.,relay=0.,timer=0.,alert=0.,low=0.,seconds=0.;
    double rpm=0.,angle=0.,opening=0.,shaft=0.,knob=0.,cover=0.;
    double watts=0.,force=0.,torque=0.,remaining=capacity,volts=117.6,amps=0.;
    double motor=19.,controller=19.,battery=20.;
    bool lit()const{return display&&boot>=1.35;}
    bool active()const{return mode==Rotor::Powered||mode==Rotor::Idle;}
    bool rotating()const{return mode!=Rotor::Park&&mode!=Rotor::Stopped;}
    bool hot()const{return motor>=70.||controller>=70.||battery>=45.;}
    bool trip()const{return motor>=90.||controller>=90.||battery>=55.;}
    bool braking()const{return mode==Rotor::Brake||mode==Rotor::Align;}
    double fraction()const{return std::clamp(remaining/capacity,0.,1.);}
    double minutes()const{return remaining*60./std::max(watts,4000.);}
    void set(Rotor next){mode=next;timer=0.;}
    void tell(Advice a,double duration=4.){message=a;alert=duration;}
    Advice status()const{
        if(remaining<=0.)return Advice::Empty;
        if(trip())return Advice::Critical;
        if(volts<90.)return Advice::Voltage;
        if(mode==Rotor::Align)return Advice::Align;
        if(alert>0.&&message!=Advice::None)return message;
        if(mode==Rotor::Coast)return Advice::Windmill;
        if(mode==Rotor::Stopped)return Advice::Fold;
        if(hot())return Advice::Heat;
        if(volts<95.)return Advice::Low;
        return Advice::None;
    }
};
inline const char* caption(Advice a){
    switch(a){
    case Advice::Supply:return "Check power switch";
    case Advice::Live:return "Switch power off first";
    case Advice::Starting:return "Wait for green OK";
    case Advice::Airborne:return "Tow or ground lock";
    case Advice::Height:return "Below 490 ft AGL";
    case Advice::Speed:return "Outside 43–86 kt";
    case Advice::Vent:return "Open the panel vent";
    case Advice::Rain:return "Rain · reduce power";
    case Advice::Windmill:return "Prop windmilling";
    case Advice::Heat:return "Hot · reduce power";
    case Advice::Critical:return "Overtemperature";
    case Advice::Low:return "Low voltage";
    case Advice::Voltage:return "Critical voltage";
    case Advice::Empty:return "Packs empty";
    case Advice::Fold:return "Prop not aligned";
    case Advice::Parked:return "Propeller parked";
    case Advice::Align:return "Aligning propeller";
    default:return "";
    }
}
inline const char* stage(const State& s){
    if(!s.display)return "FCU off";
    if(!s.lit())return "Starting FCU";
    switch(s.mode){
    case Rotor::Powered: return "Motor running";
    case Rotor::Idle: return "Minimum rpm";
    case Rotor::Coast: return "Windmilling";
    case Rotor::Brake: return "Braking";
    case Rotor::Align: return "Aligning";
    case Rotor::Stopped: return "Unparked";
    default: return s.ready?"Controller ready":s.power?"Checking power":"Standby";
    }
}
inline bool danger(Advice a){
    return a==Advice::Voltage||a==Advice::Critical||a==Advice::Empty||a==Advice::Height;
}
}
