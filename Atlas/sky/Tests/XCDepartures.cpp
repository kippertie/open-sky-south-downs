// Exercise the production Session, weather, terrain and swept task detection
// from every departure and again at the start of every subsequent leg.
// This is a headless smoke test. It does not claim to complete a whole circuit.
#include "Core.hpp"
#include "Session.hpp"
#include "XCVisits.hpp"
#include <cstdio>
#include <cmath>
#include <memory>
#include <string>

// PROJ using the same fixed OSGB36 datum operation as Tools/XCProjection.py.
// Test the generated C++ at each outer corner, in the Highlands and on
// the Isle of Wight as well as in the original release area.
static bool projection(){
    constexpr double samples[][4]={
        {-438000,907800,58.897408438,-7.837268916},
        {-438000,-112200,49.768345530,-6.668015567},
        {210000,-112200,49.781402110,2.333071105},
        {210000,907800,58.915682478,3.419238146},
        {-285350,663250,56.796556478,-5.003930351},
        {-69490,-22673,50.666710131,-1.541356749},
        {-243414,248378,53.085835223,-4.112898093},
        {-34225,35582,51.187455370,-1.031612280},
        {-358097,716180,57.236435546,-6.245802781},
        {0,0,50.862521992,-0.552038430},
    };
    for(const auto& r:samples){
        auto p=simtrack::position(r[0],r[1]);
        double x=0.,y=0.;
        if(!(std::hypot(p.lat-r[2],p.lon-r[3])<1.e-7)||
           !simtrack::locate(r[2],r[3],x,y)||!(std::hypot(x-r[0],y-r[1])<.02))return false;
    }
    double x,y;
    return !simtrack::locate(0.,0.,x,y)&&!simtrack::locate(NAN,0.,x,y);
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    if(!projection())return 8;
    auto land=std::make_unique<Land>();
    if(!land->load(std::string(argv[1])+"/Downs.bin"))return 3;
    unsigned legs=0;
    double seconds=0,metres=0;
    const size_t count=xc::circuits.size()+xc::visits.size();
    for(size_t i=0;i<count;i++){
        const auto& preset=xc::example(i);
        instrument::Task task;task.points=preset.points;
        if(task.points.size()<2||task.points.size()>instrument::Task::capacity)return 9;
        double sampled=0;
        for(size_t k=0;k+1<task.points.size();k++){
            const auto& p=task.points[k];const auto& next=task.points[k+1];
            if(!land->within(next.x,next.y)||instrument::Task::distance(p,next)<instrument::Task::radius)return 10;
            Weather w;w.speed=4.;w.from=250.*ship::rad;w.day=soaring::Fair;w.ordinal=155;w.moisture=-.00042;
            auto s=std::make_unique<Session>();
            auto pose=startFlight(0,w);
            pose.x=p.x;pose.y=p.y;pose.z=land->height(p.x,p.y)+762.;
            pose.hdg=std::atan2(next.x-p.x,next.y-p.y);
            pose.tas=pose.ias/std::sqrt(ship::sigma(pose.z));pose.setAxes();
            s->setup={true,w,pose,p.name,0};s->route=0;s->reset();
            s->setPaused(false);
            task.reset();for(size_t j=0;j<k;j++)task.select(1,0.);
            auto& f=s->f;
            if(std::abs(f.z-pose.z)>.01||!land->within(f.x,f.y))return 4;
            int frames=(k?15:60)*20;
            for(int frame=0;frame<frames;frame++){
                s->advance(.05,*land);
                task.advance(f.x,f.y,f.time);
                if(frame==0&&task.index()!=k+1)return 5;
                if(s->outside||s->ended||!std::isfinite(f.z+f.x+f.y+f.tas)||f.z<land->height(f.x,f.y)+10.){
                    fprintf(stderr,"%s %zu ended unexpectedly at %.3fs\n",preset.title,k,f.time);return 6;
                }
            }
            const double travel=std::hypot(f.x-p.x,f.y-p.y);
            if(f.time+.001<.05*frames||travel<10.*f.time||std::abs(s->replayDuration()-f.time)>.01)return 7;
            seconds+=f.time;metres+=travel;sampled+=travel;legs++;
        }
        printf("%s: %zu departures, %.1f km of initial glides\n",preset.title,task.points.size()-1,sampled/1000.);
        fflush(stdout);
    }
    printf("%zu presets, %u legs, %.0f s, %.1f km of initial glides\n",count,legs,seconds,metres/1000.);
}
