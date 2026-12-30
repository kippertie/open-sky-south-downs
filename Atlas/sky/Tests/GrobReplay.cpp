#include "GrobEngine.hpp"
#include "IGC.hpp"
#include <cassert>
#include <cstdio>
#include <sstream>

namespace {
ReplayFrame frame(bool touring) {
    ReplayFrame r{};
    r.f.tourer.equipped=touring;
    r.f.x=9500.;r.f.y=5400.;r.f.z=412.;
    r.f.setAxes();
    r.air.ordinal=172;r.air.epoch=4.1*3600.;
    return r;
}

void append(ReplayTape& tape,ReplayFrame& r,size_t tick) {
    r.f.time=tick*ReplayTape::step;
    r.f.x=9500.+r.f.time*24.;
    tape.append(r);
}

std::vector<std::string> split(const std::string& line,char delimiter) {
    std::istringstream in(line);
    std::vector<std::string> fields;
    std::string part;
    while(std::getline(in,part,delimiter))fields.push_back(part);
    return fields;
}

size_t column(const std::vector<std::string>& header,const std::string& key) {
    const auto i=std::find(header.begin(),header.end(),key);
    assert(i!=header.end());
    return size_t(i-header.begin());
}

std::vector<std::string> fixes(const std::string& igc) {
    std::vector<std::string> out;
    for(auto line:split(igc,'\n')){
        assert(!line.empty()&&line.back()=='\r');
        if(line.front()=='B'){line.pop_back();out.push_back(line);}
    }
    return out;
}

void exportTelemetry(const std::string& path) {
    ReplayTape tape;
    auto r=frame(true);
    auto& t=r.f.tourer;
    auto& demand=r.ctrl.piston;
    t.origin=grob::Start::Cruise;
    t.load.crew=178.;t.load.litres=58.;
    grob::engineInit(t,demand,grob::Start::Cruise);
    demand.portBrake=.27;
    demand.crank=7;
    t.gear.compression[1]=.015;
    t.gear.load[1]=3250.;
    append(tape,r,0);
    for(size_t i=1;i<=180;++i){
        grob::engineStep(t,demand,45.,r.f.z,1.18,ReplayTape::step);
        append(tape,r,i);
    }
    assert(tape[0].f.tourer.load.litres==58.);
    const auto& at=tape[tape.size()-1];
    assert(at.f.tourer.load.litres==t.load.litres&&at.f.tourer.load.litres<58.);
    assert(at.f.tourer.engine.azimuth==t.engine.azimuth&&at.f.tourer.engine.firing);
    assert(at.ctrl.piston.crank==7&&at.f.tourer.engine.cranked==7);
    assert(at.f.tourer.gear.load[1]==3250.);

    assert(tape.exportCSV(path));
    std::ifstream in(path);
    std::string line;
    assert(std::getline(in,line));
    const auto header=split(line,',');
    assert(std::getline(in,line));
    const auto initial=split(line,',');
    assert(initial.size()==header.size()&&initial[column(header,"grob_registration")]=="G-CHIG");
    std::vector<std::string> last=initial;
    while(std::getline(in,line)){
        last=split(line,',');
        assert(last.size()==header.size());
    }
    auto value=[&](const char* key){return std::stod(last[column(header,key)]);};
    assert(value("grob_fuel_usable_L")==t.load.litres&&value("grob_fuel_total_L")>t.load.litres);
    assert(value("grob_rpm")==t.engine.rpm&&value("grob_prop_azimuth_rad")==t.engine.azimuth);
    assert(value("grob_shaft_W")==t.engine.watts&&value("grob_volts")==t.engine.volts);
    assert(value("grob_starter_serial")==7.&&value("grob_starter_processed")==7.);
    assert(value("grob_port_brake_command")==.27&&value("grob_starboard_load_N")==3250.);
    assert(last[column(header,"motor_W")]=="0");
}

void igcPower() {
    ReplayTape tape;
    auto r=frame(true);
    r.f.motor.watts=11000.; // The unused electric installation is irrelevant.
    for(size_t i=0;i<=120;++i)append(tape,r,i);
    const auto glide=simtrack::track(tape);
    assert(glide.find("HFGTYGLIDERTYPE:GROB G 109 B SIM\r\nHFGIDGLIDERID:G-CHIG\r\n")!=std::string::npos);
    assert(glide.find("I013638MOP")==std::string::npos&&fixes(glide).size()==2);
    for(const auto& b:fixes(glide))assert(b.size()==35);

    tape.clear();
    for(size_t i=0;i<=366;++i){
        r.f.tourer.engine.firing=i==7||i==153||i==363;
        r.f.tourer.engine.watts=i==153?35000.:i==363?73200.:0.;
        append(tape,r,i);
    }
    const auto recorded=tape.recordedFlight();
    assert(recorded.size()==4&&recorded[0].touring);
    assert(recorded[1].pistonFiring&&recorded[1].motorWatts==0.f);
    assert(recorded[2].motorWatts==35000.f&&recorded[3].motorWatts==73200.f);
    const auto powered=simtrack::track(tape);
    assert(powered.find("HFMOPMOP:SIMULATED GROB 2500 E1 SHAFT POWER\r\nI013638MOP\r\n")!=std::string::npos);
    const auto lines=fixes(powered);
    assert(lines.size()==4);
    for(const auto& b:lines)assert(b.size()==38);
    assert(lines[0].substr(35)=="010"&&lines[1].substr(35)=="505");
    assert(lines[2].substr(35)=="854"&&lines[3].substr(35)=="999");
    assert(simtrack::motorCode(22000.f)==999&&simtrack::motorCode(22000.f,true)<900);
}

void wrapAndBranch() {
    ReplayTape tape;
    auto r=frame(true);
    const size_t end=ReplayTape::capacity+173;
    for(size_t i=0;i<=end;++i){
        r.f.tourer.engine.firing=i==45||i==end-3;
        r.f.tourer.engine.watts=i==45?62000.:i==end-3?67000.:0.;
        r.f.tourer.load.litres=58.-i*.0001;
        append(tape,r,i);
    }
    assert(tape.size()==ReplayTape::capacity&&tape[0].f.time>1.);
    auto all=tape.recordedFlight();
    assert(all[1].motorWatts==62000.f&&all[1].pistonFiring&&all[1].touring);
    assert(all.back().motorWatts==67000.f);

    const size_t fork=tape.size()-10;
    const auto saved=tape[fork];
    tape.truncateAfter(fork);
    r=saved;
    r.f.time+=ReplayTape::step;
    r.f.tourer.load.litres-=.001;
    r.ctrl.piston.throttle=.42;
    tape.append(r);
    assert(tape[fork].f.tourer.load.litres==saved.f.tourer.load.litres);
    assert(tape[fork+1].f.tourer.load.litres==r.f.tourer.load.litres&&tape[fork+1].ctrl.piston.throttle==.42);
    all=tape.recordedFlight();
    assert(all[1].motorWatts==62000.f&&all[1].pistonFiring);
    assert(std::none_of(all.begin(),all.end(),[](const auto& point){return point.motorWatts==67000.f;}));

    tape.clear();
    r=frame(false);
    append(tape,r,0);
    assert(tape.recordedFlight().size()==1&&simtrack::track(tape).empty());
    for(size_t i=1;i<=120;++i)append(tape,r,i);
    const auto reset=simtrack::track(tape);
    assert(reset.find("HFGTYGLIDERTYPE:LAK 17B SIM\r\n")!=std::string::npos);
    assert(reset.find("G-CHIG")==std::string::npos&&reset.find("MOP")==std::string::npos);
}
}

int main(int argc,char** argv) {
    assert(argc==2);
    exportTelemetry(std::string(argv[1])+"/GrobReplay.csv");
    igcPower();
    wrapAndBranch();
    std::puts("G-CHIG replay state, CSV fields, IGC power and ring branching passed.");
}
