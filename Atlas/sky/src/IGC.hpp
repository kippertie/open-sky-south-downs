#pragma once
#include "Replay.hpp"
#include "Solar.hpp"
#include <cstdio>
#include <sstream>

// Simulated playback interchange only. Never claim to be an actual recorder.
// Metres from E502000 N108000, on the same grid as the terrain.
namespace simtrack {
struct Position {double lat,lon;};
#include "XCProjection.hpp"
// Indicative three-digit motor use for analysis, not an engine sensor.
// FAI IGC Technical Specification AL9 §5.4.7–9 informs the scale. The
// CSV contains the respective simulated electrical demand or shaft power.
inline int motorCode(float watts,bool touring=false,bool firing=false){
    if(!(watts>0.f))return touring&&firing?505:10;
    const double rating=touring?70000.:22000.;
    return int(std::lround(505.+494.*std::sqrt(std::clamp(watts/rating,0.,1.))));
}
inline std::string track(const ReplayTape& tape){
    auto rows=tape.recordedFlight();
    if(rows.size()<2)return {};
    std::string result="AXXXSIM\r\n";
    char line[128];
    int lastDay=-100;
    const bool touring=rows.front().touring;
    const bool motor=std::any_of(rows.begin(),rows.end(),[](const auto& r){return r.motorWatts>0||r.pistonFiring;});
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
            if(!i){
                result+="HFPLTPILOTINCHARGE:SIMULATION ONLY\r\n";
                if(touring){
                    result+="HFGTYGLIDERTYPE:GROB G 109 B SIM\r\nHFGIDGLIDERID:";
                    result+=ReplayTape::touringRegistration;
                    result+="\r\n";
                }else result+="HFGTYGLIDERTYPE:LAK 17B SIM\r\n";
                result+="HFDTM100GPSDATUM:WGS84\r\nHFFTYFRTYPE:SOUTH DOWNS,SOFTWARE SIMULATOR\r\n"
                        "LXXXRECREATIONAL SIMULATION - NOT A REAL FLIGHT - UNSIGNED\r\n";
                if(motor)result+=touring?"HFMOPMOP:SIMULATED GROB 2500 E1 SHAFT POWER\r\nI013638MOP\r\n"
                                       :"HFMOPMOP:SIMULATED FES ELECTRICAL POWER\r\nI013638MOP\r\n";
            }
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
        if(motor)std::snprintf(line+35,sizeof(line)-35,"%03d\r\n",motorCode(f.motorWatts,touring,f.pistonFiring));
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
