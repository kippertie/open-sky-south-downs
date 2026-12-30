// Use the real cockpit mixer on an isolated simulation timeline. No
// device is opened and the host computer's sound settings are untouched.
#include "../src/Sound.mm"
#include "Session.hpp"
#include "TowStart.hpp"
#include "WeatherSystems.hpp"
#include <fstream>
int main(int argc,char** argv){@autoreleasepool{
    if(argc!=3&&argc!=4)return 2;
    const bool extra=argc==4;
    const bool touring=extra&&std::string(argv[3])=="touring";
    if(extra&&!touring&&std::string(argv[3])!="extended")return 2;
    auto land=std::make_unique<Land>();
    if(!land->load(std::string(argv[1])+"/Downs.bin"))return 3;
    std::ofstream out(argv[2],std::ios::binary);
    if(!out)return 4;
    auto passage=[&](int cue,int length,float outside=0.f){
        const bool launch=cue==1,tourer=cue>=2;
        Controls motor;
        const grob::Load crew{153.,52.};
        auto sound=std::make_unique<Render>();
        GrobSound motorMic;
        Weather w;w.day=soaring::Fair;w.ordinal=189;
        w.epoch=(11.23-12.)*3600.;w.moisture=-.00042;
        w.from=(launch?265.:250.)*ship::rad;w.speed=launch?7.:6.7;
        if(launch)w.turbulence=.45;
        auto f=startFlight(0,w);
        if(launch)f=towing::start(*land,w,towing::Local);
        else if(cue==2){
            w.from=265.*ship::rad;w.speed=4.;w.turbulence=.25;
            f=grob::runway(*land,w,motor,grob::Start::Runway,crew);
        }
        else{
            f.x=-34225.;f.y=35582.;f.z=land->height(f.x,f.y)+945.;
            f.hdg=46.*ship::rad;
            f.tas=f.ias/std::sqrt(ship::sigma(f.z));f.setAxes();
            if(tourer)grob::airborne(f,motor,cue==3?grob::Start::Cruise:grob::Start::Sail,crew);
        }
        auto s=std::make_unique<Session>();
        if(tourer){
            s->aircraft.selected=true;s->aircraft.payload=crew;
            if(cue>=3)s->aircraft.air=cue==3?grob::Start::Cruise:grob::Start::Sail;
        }
        s->route=0;s->setup={true,w,f,"Lasham",0};s->reset(land.get());s->setPaused(false);
        constexpr int samples=400;
        float left[samples],right[samples],lr[samples*2];
        for(int j=0;j<length*120;++j){
            if(s->outside||s->ended)return false;
            if(launch&&extra&&j==6936)++s->ctrl.releaseSerial;
            if(cue==2&&j==78)s->keys[30]=true;
            if(cue==3&&j==600)grob::action(s->f,s->ctrl,grob::Command::Motor);
            if(cue==3&&touring&&j%120==0){
                const auto& e=s->f.tourer.engine;
                fprintf(stderr,"%.2f s / %.0f rpm / pitch %.2f / phase %.2f / speed %.2f\n",
                        s->f.time,e.rpm,e.feather,e.azimuth,s->f.ias);
            }
            sound->parameters(s->f,s->ctrl,false,false,.7,&s->air,nullptr,0.f,outside);
            // Record a close motor microphone independently of the fast
            // airflow over the camera so a listener can hear the shutdown.
            // This is a mixing decision for the short G-CHIG film only.
            if(touring){
                sound->piston.desiredMode=0;
                motorMic.observe(s->f,outside?15.f:0.f);
                motorMic.begin(j==0);
            }
            sound->mix(left,right,samples);
            if(touring){
                const float flow=std::clamp(float(s->f.ias-25.)/17.f,0.f,1.f);
                const float air=(.62f-.45f*flow*flow*(3.f-2.f*flow))*(outside?.86f:1.f);
                const float nose=1.f+.88f*flow*flow;
                for(int i=0;i<samples;i++){
                    motorMic.step();
                    left[i]=peakGuard(left[i]*air+nose*motorMic.left);
                    right[i]=peakGuard(right[i]*air+nose*motorMic.right);
                }
            }
            for(int i=0;i<samples;++i){
                if(!std::isfinite(left[i])||!std::isfinite(right[i]))return false;
                lr[2*i]=left[i];lr[2*i+1]=right[i];
            }
            out.write((char*)lr,sizeof lr);
            s->advance(1./120.,*land);
        }
        fprintf(stderr,"%s %.2f s, %.2f m/s, height %.1f m\n",
            launch?"Tow":cue==2?"Grob runway":cue==3?"Grob feather":"Cruise",s->f.time,s->f.ias,s->f.z-land->height(s->f.x,s->f.y));
        return bool(out);
    };
    if(touring)return passage(2,25)&&passage(2,25,1.f)&&passage(3,26)&&
        passage(3,26,1.f)&&passage(4,22)&&passage(4,22,1.f)?0:5;
    if(extra)return passage(1,63)&&passage(0,10)&&passage(2,25)&&passage(3,14)?0:5;
    return passage(1,34)&&passage(0,10)?0:5;
}}
