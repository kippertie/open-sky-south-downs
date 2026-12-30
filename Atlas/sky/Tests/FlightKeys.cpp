#include "Trials.hpp"
#include <cassert>
#include <cstdio>

int main(int argc,char**argv){
    assert(argc==2);
    Land land;
    assert(land.load(std::string(argv[1])+"/Downs.bin"));
    Session s;
    s.route=4;s.wind=3;s.reset();s.setPaused(false);
    using Key=Session::KeyResult;
    auto down=[&](unsigned code,bool option=false,bool shifted=false,bool repeat=false){
        return s.flightKeyDown(code,option,shifted,repeat);
    };
    auto up=[&](unsigned code){s.flightKeyUp(code);};
    auto tick=[&]{s.advance(.1,land);};
    assert(down(13)==Key::Other); // W is free for Weather
    for(unsigned c:{6,7,8}){
        assert(down(c,true)==Key::Other&&down(c,false,true)==Key::Other);
    }
    assert(down(0)==Key::Flap&&s.ctrl.flap==-1);
    assert(down(6)==Key::Flap&&s.ctrl.flap==0);
    down(6,false,false,true);assert(s.ctrl.flap==0);
    for(int i=0;i<6;++i)down(6);
    assert(s.ctrl.flap==3);
    down(33);assert(s.ctrl.flap==2);
    down(30);assert(s.ctrl.flap==3);
    down(1);tick();assert(s.ctrl.trim<0&&!s.ctrl.pull);up(1);
    down(7);tick();tick();assert(s.ctrl.trim>0&&!s.ctrl.pull);up(7);
    down(8);down(8,false,false,true);assert(s.brakeSteps==2);
    down(2);assert(s.brakeSteps==1);
    down(41);assert(!s.brakeSteps);down(39);assert(s.brakeSteps==1);
    s.keys[11]=true;down(8);assert(s.ctrl.brake==1.);
    up(11);tick();assert(s.ctrl.brake==.2);
    assert(!s.ctrl.rudder&&!s.ctrl.stick);
    down(123,true);tick();assert(s.ctrl.rudder<0&&!s.ctrl.stick);
    up(123);down(124,true);tick();assert(s.ctrl.rudder>0&&!s.ctrl.stick);
    up(124);down(123);tick();assert(s.ctrl.stick<0);up(123);
    down(124);tick();assert(s.ctrl.stick>0);up(124);
    down(126);tick();assert(s.ctrl.pull<0);up(126);
    down(125);tick();assert(s.ctrl.pull>0);up(125);
    assert(s.beginReplay());
    for(unsigned c:{0,1,2,6,7,8,123,124,125,126})assert(down(c)==Key::Other);
    assert(s.returnLive());
    for(int i:{3,6,8}){
        assert(trials::generate(s,land,i));
        assert(s.returnLive());
    }
    puts("Flaps, trim, airbrakes, stick, rudder, replay and demos passed.");
}
