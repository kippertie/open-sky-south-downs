#pragma once
#include "VehicleKit.hpp"

namespace groundfleet::road {
using namespace county::flow;

// The axle positions are shared by the tread geometry, body cut-outs,
// sloping deck fit and contact shadows. Horizontal dimensions in metres.
struct Axle {
    double x,r,face,tread;
    bool twin=false;
    double centre()const{return face-tread*(twin?1.05:.5);}
};
struct Chassis {
    double front,back,w,high;
    std::array<Axle,4> wheel;
    int count;
    const Axle& first()const{return wheel[0];}
    const Axle& last()const{return wheel[count-1];}
    const Axle* begin()const{return wheel.data();}
    const Axle* end()const{return begin()+count;}
};
constexpr int aggregateTipper=4,concrete=5,refuse=6,dropside=7;
constexpr int articStyles=6,rigidStyles=8;
inline Chassis dimensions(Model m,int style,bool trailer=false){
    if(trailer)return {1.776,-11.715,1.251,
        style==3?3.889:style==1?4.391:style==4?3.839:style==5?3.347:4.09,
        {{{-7.755,.532,1.205,.381},{-9.082,.532,1.205,.381},{-10.409,.532,1.205,.381}}},3};
    if(m==Semi)return {3.,-3.042,1.239,style==4||style==5?3.54:3.944,
        {{{1.65,.531,1.196,.313},{-.931,.531,1.183,.312},{-2.251,.531,1.177,.306,true}}},3};
    if(m==Delivery)return {3.477,-3.477,1.089,style==1?2.351:3.18,
        {{{2.464,.364,.981,.23},{-1.49,.364,1.011,.206,true}}},2};
    if(m==Ambulance)return {3.367,-3.367,1.075,2.756,
        {{{2.344,.361,.984,.228},{-1.981,.361,1.042,.218,true}}},2};
    if(m==Pump)return {4.075,-4.075,1.224,3.307,
        {{{2.685,.508,1.187,.298},{-1.715,.508,1.173,.286,true}}},2};
    if(m==ServiceBus){
        double f=style?5.34:5.753;
        return {f,-f,1.235,2.97,{{{f-2.407,.431,1.158,.267},{-f+2.926,.431,1.154,.249,true}}},2};
    }
    if(m==DoubleDecker)return {5.512,-5.512,1.261,4.268,
        {{{2.989,.479,1.191,.277},{-2.816,.479,1.188,.274,true}}},2};
    if(m==Coach){
        if(style==1)return {6.646,-6.646,1.266,3.661,
            {{{3.85,.525,1.201,.291},{-2.48,.525,1.201,.283,true},{-3.894,.525,1.201,.291}}},3};
        return {6.083,-6.083,1.266,3.63,
            {{{3.365,.525,1.201,.291},{-2.811,.525,1.201,.285,true}}},2};
    }
    if(style==concrete||style==aggregateTipper)return {4.864,-4.864,1.252,style==concrete?3.844:3.347,
        {{{3.416,.532,1.218,.318},{1.46,.532,1.218,.318},
          {-1.885,.532,1.204,.302,true},{-3.231,.532,1.204,.302,true}}},4};
    if(style==refuse)return {4.536,-4.536,1.241,3.582,
        {{{3.073,.498,1.194,.306},{-1.348,.506,1.187,.287,true},{-2.718,.499,1.193,.315}}},3};
    if(style==1||style==3||style==dropside)return {4.63,-4.63,1.242,style==dropside?3.34:3.799,
        {{{3.214,.508,1.197,.297},{-1.247,.513,1.178,.292,true},{-2.604,.511,1.176,.302}}},3};
    return {4.557,-4.557,1.236,3.624,
        {{{3.159,.497,1.187,.294},{-2.236,.504,1.179,.29,true}}},2};
}
} // namespace groundfleet::road
