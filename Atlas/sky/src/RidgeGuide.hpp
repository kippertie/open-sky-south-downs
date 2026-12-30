#pragma once
#include "Core.hpp"
#include <array>
#include <cmath>
#include <algorithm>

// World-fixed samples of just the topographic term in the flight model.
// Keep a constant clearance so a single pilot can read the windward and
// lee faces together without confusing thermal or net glider climb.
struct RidgeGuide {
    static constexpr int n=63,mid=n/2;
    static constexpr double pitch=80.,above=120.,unit=40.;
    struct alignas(16) Slice {
        float x=0,y=0,scale=0,enabled=0;
        std::array<int8_t,n*n> rates{};
    } image;
    static_assert(sizeof(Slice)<4096,"inline Metal argument");
    double from=0,speed=-1,here=0;
    const Land* last=nullptr;
    int left=0,bottom=0;
    bool active()const{return image.enabled>0;}
    int revision=0;
    // The costly terrain probes only change when the window moves.
    // Re-colour that cache as the upstream air changes over time.
    std::array<float,n*n> background{};
    double instant=-1.e20,rough=-1;
    uint32_t seed=0;
    void update(const Land& land, const Weather& air,const Flight& f,bool show){
        image.enabled=show?1.f:0.f;
        if(!show)return;
        Weather w;w.from=air.from;w.speed=air.speed;w.turbulence=0.;
        here=w.sample(land,f.x,f.y,f.z,0).ridge;
        if(here>0.)here*=air.ridgeGain(f.x,f.y,f.time);
        int u=int(std::lround(f.x/pitch))-mid,v=int(std::lround(f.y/pitch))-mid;
        int dx=u-left,dy=v-bottom;
        bool keep=from==w.from&&speed==w.speed&&last==&land&&std::abs(dx)<n&&std::abs(dy)<n;
        bool moved=!keep||dx||dy;
        double t=f.time+air.epoch;
        if(!moved&&rough==air.turbulence&&seed==air.seed&&
           (air.turbulence<=0.||(t>=instant&&t-instant<.25)))return;
        ++revision;
        rough=air.turbulence;seed=air.seed;instant=t;
        image.x=u*pitch;image.y=v*pitch;image.scale=1./pitch;
        if(moved){
            auto old=background;
            for(int j=0;j<n;j++)for(int i=0;i<n;i++){
                auto& q=background[j*n+i];
                if(keep&&unsigned(j+dy)<n&&unsigned(i+dx)<n){q=old[(j+dy)*n+i+dx];continue;}
                double x=(i+u)*pitch,y=(j+v)*pitch;
                q=land.within(x,y)?float(w.sample(land,x,y,land.flowHeight(x,y)+above,0.).ridge):0.f;
            }
        }
        for(int j=0;j<n;j++)for(int i=0;i<n;i++){
            double rate=background[j*n+i];
            if(rate>0.)rate*=air.ridgeGain((i+u)*pitch,(j+v)*pitch,f.time);
            image.rates[j*n+i]=int8_t(std::clamp(std::lround(rate*unit),-127l,127l));
        }
        left=u;bottom=v;from=w.from;speed=w.speed;last=&land;
    }
};
