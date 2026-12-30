// Exercise the real sample callback without opening an audio device.
#include "../src/Sound.mm"
#include <cstdio>
#include <vector>

namespace {
constexpr int sampleRate=48000;
constexpr int block=400;
using Audio=std::vector<std::array<float,2>>;

bool passed=true;
void check(bool ok,const char* name){
    if(!ok){
        std::fprintf(stderr,"FAIL %s\n",name);
        passed=false;
    }
}

struct Levels {
    double rms=0,peak=0,diff=0,stereo=0,step=0;
    bool finite=true;
};

Levels levels(const Audio& audio,size_t start=0){
    Levels out;
    for(size_t i=start;i<audio.size();++i){
        const auto l=double(audio[i][0]),r=double(audio[i][1]);
        const auto prev=audio[i>0?i-1:i];
        const auto dl=l-prev[0],dr=r-prev[1];
        out.finite=out.finite&&std::isfinite(l)&&std::isfinite(r);
        out.rms+=.5*(l*l+r*r);
        out.peak=std::max({out.peak,std::abs(l),std::abs(r)});
        out.stereo+=(l-r)*(l-r);
        out.diff+=.5*(dl*dl+dr*dr);
        out.step=std::max({out.step,std::abs(dl),std::abs(dr)});
    }
    const double samples=double(audio.size()-start);
    out.rms=std::sqrt(out.rms/samples);
    out.stereo=std::sqrt(out.stereo/samples);
    out.diff=std::sqrt(out.diff/samples);
    return out;
}

double order(const Audio& audio,double hz,size_t count=sampleRate){
    double sine=0,cosine=0;
    for(size_t i=0;i<count;++i){
        const auto sample=audio[audio.size()-count+i];
        const double phase=double(turn)*hz*double(i)/sampleRate;
        const double mono=.5*(sample[0]+sample[1]);
        sine+=mono*std::sin(phase);
        cosine+=mono*std::cos(phase);
    }
    return 2.*std::hypot(sine,cosine)/double(count);
}

Flight airframe(double rpm,double throttle,double torque,double watts,grob::Pitch pitch=grob::Pitch::Fine){
    Flight f;
    f.tourer.equipped=true;
    auto& s=f.tourer.engine;
    s.selected=pitch;
    s.coarse=pitch==grob::Pitch::Cruise?1.:0.;
    s.feather=pitch==grob::Pitch::Feather?1.:0.;
    s.rpm=rpm;
    s.throttle=throttle;
    s.torque=torque;
    s.watts=watts;
    s.firing=s.ignition=watts>0.;
    s.rough=rpm<1000?.26:.06;
    s.slipstream=watts/4200.;
    f.tas=f.ias=33.;
    f.setAxes();
    return f;
}

void append(Audio& audio,GrobSound& sound,const Flight& f,int count,float camera=0,bool cut=false){
    sound.observe(f,camera);
    sound.begin(cut);
    for(int i=0;i<count;++i){
        sound.step();
        audio.push_back({sound.left,sound.right});
    }
}

Audio isolated(const Flight& f,float camera=0,int batch=2*sampleRate){
    Audio audio;
    audio.reserve(2*sampleRate);
    GrobSound sound;
    for(int i=0;i<2*sampleRate;i+=batch)
        append(audio,sound,f,std::min(batch,2*sampleRate-i),camera);
    return audio;
}

void mixBlock(Audio& audio,Render& sound,const Flight& f,int count,float camera,bool mute,bool vario){
    Controls c;
    float l[block],r[block];
    sound.parameters(f,c,mute,vario,.70f,nullptr,nullptr,0.f,camera);
    sound.mix(l,r,count);
    for(int j=0;j<count;++j)audio.push_back({l[j],r[j]});
}

Audio mixed(const Flight& flight,int frames,float camera=0,bool mute=false,bool vario=false){
    Audio audio;
    audio.reserve(frames);
    Render sound;
    auto f=flight;
    for(int i=0;i<frames;i+=block){
        f.time=double(i)/sampleRate;
        mixBlock(audio,sound,f,std::min(block,frames-i),camera,mute,vario);
    }
    return audio;
}
}

int main(){
    auto idle=airframe(800,.09,22,1700);
    idle.tas=idle.ias=0;
    const auto full=airframe(2700,.97,201,56000);
    const auto cruise=airframe(2000,.54,112,23500,grob::Pitch::Cruise);
    const auto weak=airframe(2700,.13,23,6400);
    auto coarse=full;
    coarse.tourer.engine.coarse=1;
    coarse.tourer.engine.selected=grob::Pitch::Cruise;
    const auto idleAudio=isolated(idle);
    const auto fullAudio=isolated(full);
    const auto cruiseAudio=isolated(cruise);
    const auto chaseAudio=isolated(full,18.f);
    const auto distantAudio=isolated(full,72.f);
    check(fullAudio==isolated(full,0,173),"identical samples across callback partitions");
    const auto idleLevel=levels(idleAudio,sampleRate);
    const auto cruiseLevel=levels(cruiseAudio,sampleRate);
    const auto fullLevel=levels(fullAudio,sampleRate);
    const auto chaseLevel=levels(chaseAudio,sampleRate);
    const auto distantLevel=levels(distantAudio,sampleRate);
    const auto fineOrder=order(fullAudio,90);
    const auto cruiseOrder=order(cruiseAudio,2000./30.);
    const auto idleOrder=order(idleAudio,800./30.);
    check(idleOrder>.014&&idleOrder>1.55*order(idleAudio,800./60.),"two events per turn at idle");
    check(cruiseOrder>.025&&cruiseOrder>3.*order(cruiseAudio,2000./60.),"two events per turn at cruise");
    check(fineOrder>.04&&fineOrder>4.*order(fullAudio,45),"two events per turn at climb power");
    check(fullLevel.rms>1.35*levels(isolated(weak),sampleRate).rms,"load and throttle change level at equal RPM");
    check(fullLevel.rms>1.45*idleLevel.rms&&idleLevel.rms>.012,"idle remains audible beneath power");
    check(std::abs(order(isolated(coarse,18.f),90)-order(chaseAudio,90))>.004,"actual blade pitch changes noise at equal RPM");
    check(std::abs(chaseLevel.diff/chaseLevel.rms-fullLevel.diff/fullLevel.rms)>.004&&
          std::abs(chaseLevel.stereo-fullLevel.stereo)>.001,"different cockpit and chase timbre and spatial mix");
    check(distantLevel.rms<.35*chaseLevel.rms&&distantLevel.rms>.15*chaseLevel.rms,"chase distance attenuation");

    const auto windmill=airframe(1050,0,-25,0);
    const auto windAudio=isolated(windmill);
    const auto windLevel=levels(windAudio,sampleRate);
    check(windLevel.rms>.004&&windLevel.rms<.63*idleLevel.rms&&order(windAudio,35)>.005,
          "rotating prop remains audible with ignition off");
    auto feathering=windmill;
    feathering.tourer.engine.feather=.92;
    feathering.tourer.engine.selected=grob::Pitch::Feather;
    check(levels(isolated(feathering),sampleRate).rms<.8*windLevel.rms,"feathering removes most of the blade loading noise");
    const auto stopped=airframe(0,0,0,0,grob::Pitch::Feather);
    check(levels(isolated(stopped)).peak==0.,"stationary feathered prop is silent");
    auto other=full;
    other.tourer.equipped=false;
    check(levels(isolated(other)).peak==0.,"non-Grob airframes have no piston layer");
    auto crank=airframe(230,.12,0,0);
    crank.tourer.engine.ignition=crank.tourer.engine.cranking=true;
    crank.tourer.engine.volts=10;
    const auto crankAudio=isolated(crank);
    const auto crankLevel=levels(crankAudio,sampleRate);
    const auto crankOrder=order(crankAudio,35.+108.*230./60.);
    check(crankLevel.rms>.008&&crankOrder>.006,"engaged starter has a mesh note tied to shaft speed");

    GrobSound events;
    Audio changes;
    append(changes,events,stopped,2400);
    append(changes,events,crank,14400);
    append(changes,events,idle,24000);
    append(changes,events,full,24000,18.f);
    append(changes,events,cruise,24000,36.f);
    append(changes,events,windmill,24000);
    append(changes,events,stopped,48000);
    const auto transition=levels(changes);
    check(transition.finite&&transition.peak<.66&&transition.step<.14,"start, pitch, camera and stop transitions stay bounded");
    check(levels(changes,changes.size()-24000).peak==0.,"shutdown completes and the source becomes silent");
    Audio seek;
    append(seek,events,crank,2400,0,true);
    append(seek,events,stopped,48000,0,true);
    check(levels(seek,2400+GrobSound::fadeFrames).peak==0.,"timeline discontinuity drops transient states and rotary tails");
    check(levels(seek).step<.09,"seeking from an active starter to sail stays click-free");

    Flight glider=stopped;
    glider.tourer.equipped=false;
    glider.vario=1.05;
    Flight sailing=stopped;
    sailing.vario=glider.vario;
    check(mixed(glider,sampleRate,0,false,true)==mixed(sailing,sampleRate,0,false,true),
          "feathered gliding keeps the usual wind and variometer sample for sample");
    check(levels(mixed(full,sampleRate,18.f,true,true)).peak==0.,"muted mixer starts silent");
    Render pause;
    auto pausedState=full;
    const size_t period=sampleRate/2;
    Audio pauseSequence;
    for(int i=0;i<180;++i){
        const bool paused=i>=60&&i<120;
        if(!paused)pausedState.time+=double(block)/sampleRate;
        mixBlock(pauseSequence,pause,pausedState,block,18.f,paused,true);
    }
    const Audio muteTail(pauseSequence.begin()+period*2-1200,pauseSequence.begin()+period*2);
    check(levels(muteTail).peak<1.e-8,"a running engine fades to silence on pause");
    check(levels(pauseSequence,2*period).rms>.07,"the running source resumes from the familiar chase perspective");

    Flight stress=full;
    stress.vario=2.1;
    stress.tas=stress.ias=83.;
    stress.vent=1.;
    stress.rain=1.85;
    stress.shudder=stress.stall=stress.unsteady=1.;
    stress.pilot.scoop=stress.pilot.nozzle=1.;
    stress.surfaces.brake=stress.surfaces.gear=1.;
    const auto mixedPower=mixed(stress,2*sampleRate,0,false,true);
    const auto mixedLevel=levels(mixedPower,sampleRate);
    const auto varioOff=mixed(stress,2*sampleRate,0,false,false);
    Audio indicatorDifference;
    for(size_t i=0;i<mixedPower.size();++i)
        indicatorDifference.push_back({mixedPower[i][0]-varioOff[i][0],mixedPower[i][1]-varioOff[i][1]});
    check(mixedLevel.finite&&mixedLevel.peak<.936f,"full cockpit mix remains finite and below the ceiling");
    check(order(indicatorDifference,660.+126.*stress.vario)>.018,"variometer remains audible under power");

    std::printf("RMS idle %.4f, cruise %.4f, climb %.4f, chase 18 m %.4f, chase 72 m %.4f, windmill %.4f, starter %.4f\n",
                idleLevel.rms,cruiseLevel.rms,fullLevel.rms,chaseLevel.rms,distantLevel.rms,windLevel.rms,crankLevel.rms);
    std::printf("Orders 26.67 Hz %.4f, 66.67 Hz %.4f, 90 Hz %.4f, starter mesh %.4f\n",
                idleOrder,cruiseOrder,fineOrder,crankOrder);
    std::printf("Chase treble ratio %.4f, cockpit %.4f, transition maximum step %.4f, peak %.4f, full mix peak %.4f\n",
                chaseLevel.diff/chaseLevel.rms,fullLevel.diff/fullLevel.rms,transition.step,transition.peak,mixedLevel.peak);
    return passed?0:1;
}
