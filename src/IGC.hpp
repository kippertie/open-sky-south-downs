#pragma once
#include "Replay.hpp"
#include "Solar.hpp"
#include <cstdio>
#include <sstream>

// Simulated playback interchange only. Never claim to be an actual recorder.
// A local cubic fit to PROJ EPSG:27700 -> EPSG:4326 across the L-shaped area.
// Largest residual on a 200 m grid was 0.034 m versus the PROJ transform.
// The datum itself has metre-scale uncertainty. Positions are metres
// from British National Grid E 502000 N 108000, not from the launch point.
namespace simtrack {
struct Position {double lat,lon;};
inline Position position(double east,double north){
    const double x=(east-12000.)*.001,y=(north-4500.)*.001;
    return {50.90073274562-.0001972306965053*x+.008988794575545*y
              -8.650471276173e-7*x*x-6.281754834896e-8*x*y-7.659994689613e-9*y*y
              +7.652657531594e-12*x*x*x-2.752459977004e-10*x*x*y-1.203486164925e-11*x*y*y,
            -.3801958127689+.0142147599411*x+.0003118979978301*y
              -7.993649930359e-8*x*x+2.734613207365e-6*x*y+7.993559799287e-8*y*y
              -2.333360031445e-10*x*x*x-5.377438089201e-11*x*x*y+7.000040005725e-10*x*y*y+1.792449771647e-11*y*y*y};
}
// Indicative three-digit motor use for analysis, not an engine sensor.
// FAI IGC Technical Specification AL9 §5.4.7–9 informs the scale. The
// CSV contains the measured electrical demand in watts for the replay.
inline int motorCode(float watts){
    if(!(watts>0.f))return 10;
    return int(std::lround(505.+494.*std::sqrt(std::clamp(watts/22000.,0.,1.))));
}
inline std::string track(const ReplayTape& tape){
    auto rows=tape.recordedFlight();
    if(rows.size()<2)return {};
    std::string result="AXXXSIM\r\n";
    char line[128];
    int lastDay=-100;
    bool motor=std::any_of(rows.begin(),rows.end(),[](auto& r){return r.motorWatts>0;});
    for(size_t i=0;i<rows.size();++i){
        const auto& f=rows[i];
        if(!std::isfinite(f.x+f.y+f.z+f.time+f.epoch)||!RangeGrid::inside(f.x,f.y,-50.))return {};
        long long elapsed=std::llround(f.time+f.epoch+43200.);
        int seconds=int((elapsed%86400+86400)%86400);
        int day=(f.ordinal?f.ordinal:172)+int((elapsed-seconds)/86400);
        if(day!=lastDay){
            int date,month=soaring::monthOf(day,date)+1;
            int year=26+int(std::floor((day-1.)/365.));
            std::snprintf(line,sizeof(line),"HFDTE%02d%02d%02d\r\n",date,month,year);
            result+=line;
            if(!i)result+="HFPLTPILOTINCHARGE:SIMULATION ONLY\r\nHFGTYGLIDERTYPE:LAK 17B SIM\r\n"
                          "HFDTM100GPSDATUM:WGS84\r\nHFFTYFRTYPE:SOUTH DOWNS,SOFTWARE SIMULATOR\r\n"
                          "LXXXRECREATIONAL SIMULATION - NOT A REAL FLIGHT - UNSIGNED\r\n";
            if(!i&&motor)result+="HFMOPMOP:SIMULATED FES ELECTRICAL POWER\r\nI013638MOP\r\n";
            lastDay=day;
        }
        auto coord=position(f.x,f.y);
        int lat=int(std::lround(std::abs(coord.lat)*60000.)),lon=int(std::lround(std::abs(coord.lon)*60000.));
        // Fixed standard atmosphere. No independent altimeter/QNH simulation.
        int z=int(std::lround(std::clamp(f.z,-9999.,99999.)));
        std::snprintf(line,sizeof(line),"B%02d%02d%02d%02d%05d%c%03d%05d%cA%05d%05d\r\n",
            seconds/3600,seconds/60%60,seconds%60,lat/60000,lat%60000,coord.lat<0?'S':'N',
            lon/60000,lon%60000,coord.lon<0?'W':'E',z,z);
        // Only powered flights add bytes 36-38 to every B record.
        if(motor)std::snprintf(line+35,sizeof(line)-35,"%03d\r\n",motorCode(f.motorWatts));
        if(!i&&f.towing)result+="LXXXAEROTOW - SIMULATED\r\n";
        if(i&&rows[i-1].towing&&!f.towing)result+="LXXXEND OF TOW - SIMULATED\r\n";
        result+=line;
    }
    return result;
}
inline bool save(const ReplayTape& tape,const std::string& path){
    auto s=track(tape);
    if(s.empty())return false;
    std::ofstream out(path,std::ios::binary);
    out<<s;out.close();return bool(out);
}
}
