#pragma once
#include "GrobGeometry.hpp"
#include "Core.hpp"

// Geometry used in the external model, the left seat view and the light
// occluder. Local coordinates are forward, starboard and UP from the
// nominal mass centre. All stations and shape coefficients are in metres.
namespace grob::mould {
constexpr double pi=3.141592653589793;
struct Ring {
    double x,width,bottom,waist,top,round;
};
// The door sill is the level reference. The section is nearly circular at
// the fin and flattens into a broad upper cowling ahead of the firewall.
constexpr Ring body[]={
    {-4.71,.006,-.210,-.100,-.013,1.00},
    {-4.51,.087,-.219,-.067,.061,1.00},
    {-4.27,.122,-.220,-.048,.112,1.00},
    {-4.02,.132,-.224,-.045,.131,1.00},
    {-3.65,.137,-.242,-.048,.121,1.00},
    {-3.06,.151,-.271,-.056,.130,1.00},
    {-2.43,.183,-.314,-.063,.168,.99},
    {-1.90,.238,-.354,-.069,.228,.97},
    {-1.53,.301,-.387,-.057,.291,.95},
    {-1.19,.385,-.427,-.040,.382,.94},
    {-.97,.451,-.451,-.018,.473,.92},
    {-.71,.522,-.473,.010,.579,.91},
    {-.49,.562,-.484,.026,.642,.89},
    {-.25,.579,-.489,.038,.675,.84},
    { .04,.586,-.49,.043,.683,.82},
    { .29,.582,-.486,.046,.670,.82},
    { .50,.572,-.479,.048,.644,.83},
    { .61,.566,-.474,.048,.605,.85},
    { .77,.556,-.462,.043,.512,.87},
    { .93,.541,-.443,.038,.394,.88},
    {1.12,.522,-.416,.031,.281,.90},
    {1.29,.508,-.395,.026,.267,.89},
    {1.52,.473,-.376,.022,.259,.84},
    {1.79,.406,-.353,.020,.247,.79},
    {1.98,.337,-.325,.018,.216,.77},
    {2.09,.280,-.270,.022,.194,.80},
    {2.15,.218,-.187,.038,.172,.85},
    {2.183,.126,-.093,.043,.165,.91},
    {2.20,.108,-.070,.043,.151,1.00}
};
constexpr int count=sizeof(body)/sizeof(*body);
inline Ring at(double x){
    if(x<=body[0].x)return body[0];
    if(x>=body[count-1].x)return body[count-1];
    int i=1;while(body[i].x<x)++i;
    const auto &p=body[std::max(i-2,0)],&a=body[i-1],&b=body[i],&q=body[std::min(i+1,count-1)];
    const double dx=b.x-a.x,u=(x-a.x)/dx;
    auto cubic=[&](double Ring::*v){
        const double h=b.*v-a.*v;
        auto slope=[&](double t){return h*t<=0.?0.:2.*h*t/(h+t);};
        const double g=(i==1?h:slope((a.*v-p.*v)*dx/(a.x-p.x)));
        const double k=(i==count-1?h:slope((q.*v-b.*v)*dx/(q.x-b.x)));
        return a.*v+u*(g+u*(3*h-2*g-k+u*(g+k-2*h)));
    };
    return {x,cubic(&Ring::width),cubic(&Ring::bottom),cubic(&Ring::waist),cubic(&Ring::top),cubic(&Ring::round)};
}
inline Axis section(const Ring& s,double t,int side){
    // t=-pi/2 on the keel, t=0 at the maximum breadth.
    double p=std::sin(t),c=std::cos(t);
    return {s.x,side*s.width*std::pow(std::max(0.,c),s.round),
        s.waist+(p>=0.?s.top-s.waist:s.waist-s.bottom)*std::copysign(std::pow(std::abs(p),s.round),p)};
}
inline double angle(const Ring& s,double z){
    double u=z-s.waist;
    return std::copysign(std::asin(std::pow(clamp01(std::abs(u)/(u>=0.?s.top-s.waist:s.waist-s.bottom)),1./s.round)),u);
}
inline Axis skin(double x,double z,int side,double lift=0.){
    Ring s=at(x);
    auto p=section(s,angle(s,z),side);
    return {x,p.y+side*lift,z};
}
inline Axis normal(const Ring& s,double t,int side){
    const double c=std::cos(t),p=std::sin(t);
    double a=double(side)*std::pow(std::max(0.,c),2.-s.round)/s.width;
    double b=std::copysign(std::pow(std::abs(p),2.-s.round),p)/(p>0.?s.top-s.waist:s.waist-s.bottom);
    Axis d=section(at(s.x+.002),t,side)-section(at(s.x-.002),t,side);
    return Axis{-(d.y*a+d.z*b)/std::max(d.x,1.e-7),a,b}.unit();
}
inline Axis normal(double x,double z,int side){auto r=at(x);return normal(r,angle(r,z),side);}

// A class-shape fit to the Eppler 580 ordinates in the UIUC airfoil archive.
// Smooth the nose and provide a paintable trailing edge instead of copying
// the point list to the renderer. Error at measured stations below 0.1% c.
inline double section580(double u,int face){
    constexpr double upper[]={.3046329,.0719841,-.0108139,.0190998,-.0081775,.0008532,-.0077881,-.0006995,-.0034293};
    constexpr double lower[]={-.0155236,.1597398,.0704217,.0122426,-.0033496,.0038408,-.0000486,-.0012314,-.0019812};
    const double *c=face>0?upper:lower;
    double p=0.,q=0.,a=2.*u-1.;
    for(int j=8;j>=1;--j){double b=c[j]+2.*a*p-q;q=p;p=b;}
    return std::sqrt(u)*(1.-u)*(c[0]+a*p-q)+u*face*.00082;
}
// The portrait navigator hangs in front of, and slightly above, the panel.
// The same point defines the centre of its screen and the camera pull.
constexpr double boardDistance=.661,boardDrop=.302,tabletZ=.062,tabletDepth=.071,tilt=.103;
constexpr double radioOffset=.240;
inline const double displayDistance=boardDistance+tabletZ*std::sin(tilt)-tabletDepth*std::cos(tilt);
inline const double displayDrop=boardDrop-tabletZ*std::cos(tilt)-tabletDepth*std::sin(tilt);
constexpr Axis eye{eyeX,eyeY,eyeZ};
}

