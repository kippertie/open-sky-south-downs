#pragma once
#include "Core.hpp"
#include "Solar.hpp"

// World-space snapshots shared by the dynamics, lighting and cloud pass.
// Metres ENU and seconds of flight. Zero day keeps the entire release path.
namespace soaring {
enum Day { Legacy=0, Fair=1, Blue=2, Single=3, Shear=4 };
struct Cloud {
    float x=0,y=0,base=0;         // base centre, metres MSL
    float rx=0,ry=0,depth=0;       // horizontal radii, height above base
    float water=0,age=0;          // relative liquid density (0..1), normalized life (0..1)
    float shearX=0,shearY=0;      // top displacement in metres
    uint32_t id=0;                // persistent throughout this cell's life
    float seconds=0,rise=2.4f;    // time since condensation, head speed (m/s)
    float spread=0,kind=0;        // inversion spreading [0,1], 0 Cu, 1 Ac, 2 Ci
    float beam=1;                 // upper-layer visibility for the renderer
    // A shaft extends below the cloud, tilted relative to its moving base.
    // At a distance h below base its centre is (x + rainDx*h, y + rainDy*h).
    float rain=0,rainDx=0,rainDy=0; // rain in 8 mm/h units, drift per metre fallen
    double precipitation(double east,double north,double z)const{
        if(rain<=0||z>base||rx<=0||ry<=0)return 0.;
        const double h=base-z;
        const double u=(east-x-h*rainDx)/(.8*rx),v=(north-y-h*rainDy)/(.8*ry);
        double w=std::max(0.,1.-u*u-v*v);
        return rain*w*w*(3.-2.*w);
    }
};
using Field=std::vector<Cloud>;
// Pilot diagnostics. Air motion from convection only, sampled at the
// instantaneous bent axis at the requested MSL, sorted nearest first.
// radius = nominal horizontal scale. remaining = seconds until supply ends
// at this level, negative when fading, +infinity for W0's cyclic exercise.
struct ThermalCore {
    uint32_t id;
    double x,y,z,radius,lift,remaining;
    double base=0.; // MSL condensation level if this column will form cloud
};
// Approximate upper working level for background visual traffic.
double workingBand(const Land&,const Weather&,double seconds);
void thermalCores(const Land&,const Weather&,double seconds,double heightMSL,
                  double east,double north,double radius,std::vector<ThermalCore>& out);
// Instantaneous air on a coordinated turn around the marker, including
// adjacent parcels and terrain. Does not touch the wing-probe cache.
double ringLift(const Land&,const Weather&,double seconds,const ThermalCore&,double radius);
// Resolve a single marker in its local column index. One output per altitude,
// including gaps (radius=0). Returns the number of working samples.
size_t thermalColumn(const Land&,const Weather&,double seconds,const ThermalCore& marker,
                     const double* heightsMSL,size_t count,ThermalCore* out);
double transmittance(const Cloud&,double x,double y,double z,Sun sun={});
// For many receivers below one sheared body, project its ellipsoid once.
// In the projected coordinates q is the relative water at the chord centre.
// The full chord integrates to (4/3) q sqrt(q/A). Receivers within a layer
// still need the general clipped integral above.
struct ShadowRay {
    double sx=0.,sy=0.,cx=0.,cy=0.,ex=0.,ey=0.;
    double ix=0.,iy=0.,a=0.,b=0.,inv=0.,extinction=0.;
    ShadowRay(const Cloud& c,Sun sun){
        if(c.rx<=0||c.ry<=0||c.depth<=0||c.water<=0||sun.z<=0)return;
        sx=sun.sx();sy=sun.sy();
        double dx=c.shearX-c.depth*sx,dy=c.shearY-c.depth*sy;
        cx=c.x-c.base*sx+.5*dx;cy=c.y-c.base*sy+.5*dy;
        ex=std::sqrt(double(c.rx)*c.rx+.25*dx*dx);
        ey=std::sqrt(double(c.ry)*c.ry+.25*dy*dy);
        ix=1./c.rx;iy=1./c.ry;
        a=dx*ix;b=dy*iy;inv=1./(4.+a*a+b*b);
        extinction=-.016*c.water*c.depth*std::sqrt(inv)/sun.depth();
    }
    double below(double x,double y,double z)const{
        double u=(x-cx-z*sx)*ix,v=(y-cy-z*sy)*iy;
        double d=a*u+b*v;
        double q=1.-u*u-v*v+d*d*inv;
        return q>0.?std::exp(extinction*q*std::sqrt(q)):1.;
    }
};
// Fill all active cloud bodies intersecting the disc. Deterministic, independent of viewpoint.
void clouds(const Land&,const Weather&,double seconds,double east,double north,double radius,Field& out);
// Independent volume passes. Both clear the caller's field before filling.
void lowerClouds(const Land&,const Weather&,double seconds,double east,double north,double radius,Field& out);
void upperClouds(const Weather&,double seconds,double east,double north,double radius,Field& out);
} // namespace soaring
#include "WeatherSystems.hpp"
