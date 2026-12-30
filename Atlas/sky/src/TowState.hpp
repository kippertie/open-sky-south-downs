#pragma once
// A tow lives in the replay frame, including the separate aircraft and
// any unconsumed signals. All coordinates and velocities are east/north/up.
namespace towing {
enum Destination : unsigned char { None, Local, Downs };
enum End : unsigned char { Connected, Released, Parted, WaveOff, Upset, Aborted };
constexpr double rope=170.*.3048, tugArm=4.64, tugEyeZ=-.155, axleHeight=1.14;
constexpr double mainWheelY=-.108,wheelBase=1.66,wheelTrack=2.58,mainTyre=.186;
constexpr double tugMass=755., weakLimit=7800.;
struct Loose {
    static constexpr int count=10;
    std::array<Axis,count+1> p{},v{};
};
// A compact return plan lives on the replay frame. Distances are
// integrated along two arcs, their common tangent, final and run-out.
struct Home {
    Axis start{},contact{};
    double course=0.,via=0.,r=0.,a=0.,b=0.,c=0.,join=0.;
    double travel=0.,ground=0.,gradient=0.,initial=0.,stopped=-1.,when=0.;
    double scan=0.,flap=0.;
    int first=1,last=1,missed=0;
    double length()const{return a+b+c;}
    double remaining()const{return length()+join-travel;}
};
struct State {
    Home home;
    Loose loose;
    Destination destination=None;
    End end=Connected;
    bool assist=true,onWheel=false,tugGround=false,found=false,rolling=false;
    bool engaged()const{return destination!=None&&end==Connected;}
    bool present(double)const{return destination!=None;}
    int runway=27;
    uint32_t target=0;
    Axis tug{},velocity{},aim{},launch{},lastEnd{};
    double heading=0.,pitch=0.,bank=0.,rate=0.,bearing=0.,field=0.;
    double tension=0.,range=0.,extension=0.,propeller=0.,rpm=0.,power=0.,climb=0.;
    double start=0.,travel=0.,raised=0.,wingRest=0.,runner=0.,releaseRun=0.,runnerOff=-1.,runnerSpeed=0.;
    double detached=-1.,signal=-1.,checkAfter=0.,warning=0.,out=0.,relative=0.,wake=0.;
    double lagPitch=0.,lagRoll=0.,vertical=0.,lateral=0.,sideSpeed=0.;
    int side=-1,clearTurn=1;
    double rollHelp=1.,pitchHelp=1.,baseCheck=0.,under=1.e6,lowered=0.,liftTime=0.;
    bool shortTow=false,flapSpeed=false,imminent=false;
    double planned()const{return destination==Downs?940.:830.;}
    double heightLimit()const{return std::min(planned(),under-field);}
};
inline Axis forward(double a){return {std::sin(a),std::cos(a),0.};}
inline Axis right(double a){return {std::cos(a),-std::sin(a),0.};}
inline Axis aft(const State& t){
    Axis level=forward(t.heading),up{0.,0.,1.},r=right(t.heading);
    Axis f=level*std::cos(t.pitch)+up*std::sin(t.pitch);
    return t.tug-f*tugArm+(r.cross(f)*std::cos(t.bank)+r*std::sin(t.bank))*tugEyeZ;
}
}
