#pragma once
#include <cmath>
#include <algorithm>

// South Downs, close to Chanctonbury Ring. East, north and up.
// The clock is seconds relative to 12 UTC on ordinal day 1..365.
// NOAA GML, General Solar Position Calculations, fractional-year approximation.
// https://gml.noaa.gov/grad/solcalc/solareqns.PDF
namespace soaring {
inline constexpr float sunX=.7874f,sunY=-.4843f,sunZ=.3817f;
struct Sun {
    float x=sunX,y=sunY,z=sunZ;
    bool moving=false;
    float depth()const{return std::max(.068f,z);}
    float sx()const{return x/depth();}
    float sy()const{return y/depth();}
    double elevation()const{return std::asin(std::clamp(double(z),-1.,1.))*180./M_PI;}
    double azimuth()const{return std::fmod(std::atan2(x,y)*180./M_PI+360.,360.);}
};
inline Sun sunlight(int ordinal,double seconds){
    if(!ordinal)return {}; // fixed reference light for the original test cases
    constexpr double rad=M_PI/180.,latitude=50.895*rad,longitude=-.382;
    double a=(ordinal-1.+seconds/86400.)*(2*M_PI/365.);
    double c=std::cos(a),s=std::sin(a),cc=c*c-s*s,ss=2*s*c;
    double equation=229.18*(.000075+.001868*c-.032077*s-.014615*cc-.040849*ss);
    double dec=.006918-.399912*c+.070257*s-.006758*cc+.000907*ss
               -.002697*(cc*c-ss*s)+.001480*(ss*c+cc*s);
    double h=(seconds/240.+equation*.25+longitude)*rad;
    double meridian=std::cos(dec)*std::cos(h),axis=std::sin(dec);
    return {float(-std::cos(dec)*std::sin(h)),
            float(std::cos(latitude)*axis-std::sin(latitude)*meridian),
            float(std::sin(latitude)*axis+std::cos(latitude)*meridian),true};
}
inline int ordinalDay(int d){return 1+((d-1)%365+365)%365;}
inline constexpr int monthLengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
inline int monthOf(int d,int& date){
    date=ordinalDay(d);
    int m=0;while(date>monthLengths[m])date-=monthLengths[m++];
    return m;
}
inline int addMonth(int ordinal,int amount){
    int d,m=monthOf(ordinal,d);
    int k=(m+amount+12)%12;
    int n=std::min(d,monthLengths[k]);
    for(int i=0;i<k;++i)n+=monthLengths[i];
    return n;
}
}
