#pragma once
#include "Session.hpp"
#include "ThermalTurn.hpp"
// Recorded examples are generated on demand by operating the ordinary
// virtual stick and pedals. They never set an attitude, rate or force.
namespace trials {
inline const char* title(int index) {
    switch(index){
        case 1:return "Slow flight";
        case 2:return "Nose drop";
        case 3:return "Full rudder";
        case 4:return "Loop";
        case 5:return "Gear and airbrakes";
        case 6:return "High-speed dive";
        case 7:return "Chanctonbury Ring";
        case 8:return "Pilot and controls";
        case 9:return "Thermal turn";
    }
    return "";
}
inline double pointerFor(double u){
    double x=(std::sqrt(.69*.69+1.24*std::abs(u))-.69)/.62;
    return std::clamp(std::copysign(x,u),-1.,1.);
}
inline bool generate(Session& s, const Land& land, int index){
    if(index<1||index>9)return false;
    if(index==9){
        thermalturn::start(s);
        for(int i=0;i<111*ReplayTape::hz&&!s.paused;++i)thermalturn::advance(s,land);
        s.replaySpeed=1.;s.fps=s.seconds=s.frames=0;
        // Cue the approach with a few seconds of straight flight. Keep the
        // complete run on the tape so the pilot can exit or re-fly anywhere.
        return !s.ended&&s.beginReplay(s.replayDuration()-23.);
    }
    if(index==8){
        // A single continuous recording from the ordinary virtual controls.
        // Nothing in the renderer dispatches or replays canned gestures.
        s.route=4;s.wind=3;s.ballast=s.cgShift=0;s.spring=false;s.assist=2;
        s.reset();s.setPaused(false);
        constexpr int hz=ReplayTape::hz;
        for(int i=0;i<22*hz&&!s.paused;++i){
            double t=double(i)/hz;
            s.keys[Session::rightPedal]=(t>.60&&t<1.18)||(t>2.68&&t<3.06);
            s.keys[Session::leftPedal]=t>1.55&&t<2.45;
            double pulse=t<4.?sin(ship::rad*90*t):0.;
            s.x=pointerFor(.29*pulse);
            s.y=pointerFor(-.11*pulse);
            if(i==int(19.5*hz))++s.ctrl.releaseSerial;
            s.ctrl.gear=t>=4.4&&t<16.7;
            s.ctrl.flap=t<7.25?0:t<9.05?1:t<14.8?2:0;
            s.brakeSteps=t<10.85?0:t<12.75?9:0;
            s.advance(ReplayTape::step,land);
        }
        s.replaySpeed=1;s.fps=s.seconds=s.frames=0;
        return !s.ended&&s.beginReplay(s.replayDuration());
    }
    if(index==7){
        // Scenic run along the north lip. Set one release state, then let the
        // same 240 Hz integration used in free flight generate every sample.
        s.route=6;s.wind=0;s.ballast=s.cgShift=0;s.spring=false;s.assist=0;
        s.reset();s.f.x=12260.;s.f.y=4140.;s.f.z=253.;s.f.hdg=-1.355;
        s.f.tas=s.f.ias/std::sqrt(ship::sigma(s.f.z));s.f.setAxes();
        s.setPaused(false);
        s.x=pointerFor(.012);s.y=pointerFor(-.04);
        for(int i=0;i<36*ReplayTape::hz&&!s.paused;i++)s.advance(ReplayTape::step,land);
        s.fps=s.seconds=s.frames=0;s.replaySpeed=1;
        return !s.ended&&s.beginReplay(s.replayDuration());
    }
    bool loop=index==4, dive=index==6;
    s.route=(loop||dive)?5:4;s.wind=3;s.ballast=s.cgShift=0;s.spring=false;s.assist=0;
    s.reset();s.setPaused(false);
    const int hz=ReplayTape::hz;
    if(!loop&&!dive&&index!=5){s.f.ias=24.;s.f.tas=s.f.ias/std::sqrt(ship::sigma(s.f.z));}
    // Allow the glider to decelerate gently into the sustained case.
    // The matched 0.4 command history is retained separately in Tests/Loss.
    constexpr int duration[]={0,37,32,16,13,22,26};
    for(int i=0;i<duration[index]*hz&&!s.paused;++i){
        double t=double(i)/hz;
        double u=0;
        if(dive){
            s.keys[1]=true;
            u=-.375;
        }else if(index==5){
            // Same lever commands as a pilot. Airbrake and gear motion is
            // resolved in Flight, so this is usable as a replay/takeover.
            s.ctrl.gear=t>=2.&&t<17.;
            s.ctrl.flap=(t>=6.&&t<15.)?1:0;
            s.brakeSteps=t<8.?0:t<11.?4:t<13.?8:t<14.?3:0;
        }else if(loop){
            u=t<9.92?.80:0.;
        }else{
            if(index==3){
                u=ship::mix(.18,1.,std::min(1.,t/12.));
                s.keys[Session::rightPedal]=t>=9.5&&t<13.8;
            }else{
                double ramp=index==1?21.:18., w=std::min(1.,t/ramp);
                double ease=w*w*(3.-2.*w);
                u=t<ramp+(index==1?12:10)?ship::mix(.244,index==1?.8:1.,index==1?ease:.5*(w+ease)):0.;
            }
        }
        s.y=pointerFor(u);
        s.advance(ReplayTape::step,land);
    }
    s.fps=s.seconds=s.frames=0;
    if(!s.beginReplay(s.replayDuration()))return false;
    s.replaySpeed=dive?.5:1.;
    return s.seekReplay(index==1?11.:(index==2?7.:(index==3?6.:dive?8.:0.)));
}
}
