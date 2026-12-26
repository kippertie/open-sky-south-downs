#pragma once
#include "Soaring.hpp"
namespace flightday {
// A non-leap solar year. Times match the simulator's UTC weather clock.
// Season buttons change light only, leaving the selected air mass editable.
struct Start {
    int ordinal=100;
    double epoch=0.;
    bool fixed=true;
    void apply(Weather& w)const{
        w.ordinal=ordinal;
        w.epoch=w.day==soaring::Single?std::clamp(epoch,-300.,810.):epoch;
        w.holdSun=fixed;w.sunAnchor=0.;
    }
};
inline constexpr Start spring{},summer{172,9000.},autumn{293,13500.},winter{15,-3600.};
inline constexpr Start seasons[]={spring,summer,autumn,winter};
inline int date(int month,int day){
    int n=std::clamp(day,1,soaring::monthLengths[month]);
    for(int j=0;j<month;++j)n+=soaring::monthLengths[j];
    return n;
}
inline int clock(int ordinal,double epoch,int& day,int& month){
    double seconds=43200.+epoch;
    int extra=int(std::floor(seconds/86400.));
    month=soaring::monthOf(ordinal+extra,day);
    return int(seconds-extra*86400.);
}
}
#ifdef __OBJC__
inline NSArray<NSString*> *sdMonths(){
    return @[@"January",@"February",@"March",@"April",@"May",@"June",@"July",@"August",@"September",@"October",@"November",@"December"];
}
inline NSString* sdDate(const Weather& w,double elapsed=0.){
    if(!w.ordinal)return @"Reference light";
    int d,m,t=flightday::clock(w.ordinal,w.epoch+elapsed,d,m);
    return [NSString stringWithFormat:@"%d %@   ·   %02d:%02d UTC",d,[sdMonths()[m] substringToIndex:3],t/3600,(t/60)%60];
}
inline NSArray<NSString*> *sdConditions(){
    return @[@"Ridge wind",@"Broken cumulus",@"Blue thermals",@"Single cell",@"Wind shear",
             @"Overdeveloped cumulus",@"Stratus",@"Hill fog",@"Low-lying fog",@"Mist",
             @"Light rain",@"Scattered showers",@"Thunderous showers",@"Strong convection",@"Sea-breeze front",@"High cloudbase",@"Building storms"];
}
#endif
