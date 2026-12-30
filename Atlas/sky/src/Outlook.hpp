#pragma once
#include "Soaring.hpp"
#include <array>
#include <cstdint>
#include <vector>

// Small north-up forecast generated from the paused flight. All sample
// centres are in the same metre grid as the aircraft. It is never an input
// to the flight model. The areas beyond the survey are transparent at every zoom.
namespace planning::outlook {
enum Layer { Terrain, Climb, Slope, Sky, Count };
inline constexpr double baseHeight=609.6,clearance=120.;
struct Pixel {uint8_t r,g,b,a;};
struct Grid {
    static constexpr int width=(gb::east-gb::west)/400,height=(gb::north-gb::south)/400;
    static constexpr double dx=400.,west=gb::west,north=gb::north;
    // A centred circle through the furthest corner covers every survey
    // row. Include cloud shear and the smoothing footprint at the edge.
    static constexpr double centreX=(gb::west+gb::east)*.5,centreY=(gb::south+gb::north)*.5;
    static double radius(){return .5*std::hypot(gb::east-gb::west,gb::north-gb::south)+3000.;}
    static double east(int i){return west+(i+.5)*dx;}
    static double up(int j){return north-(j+.5)*dx;}
    static int column(double x){return int(floor((x-west)/dx));}
    static int row(double y){return int(floor((north-y)/dx));}
    static int address(double x,double y){
        return std::clamp(row(y),0,height-1)*width+std::clamp(column(x),0,width-1);
    }
    std::vector<float> value;
    std::vector<Pixel> ink;
    static_assert(sizeof(Pixel)==4);
    std::vector<soaring::ThermalCore> cores;
    struct SkyCell {float cloud=0.,rain=0.,fog=0.;};
    std::vector<SkyCell> sky;
    int sources=0;
    double peak=0.;
    // Surface wind displacement before gusts and convection. Weather::sample
    // records the ridge component before adding those terms. Disabling the
    // extra work preserves exactly that component and avoids a full thermal
    // lookup per pixel. Test against the actual aircraft probe at 120 m.
    static double terrainLift(const Land& land,const Weather& still,const Weather& moving,
                              double x,double y,double t){
        double v=still.sample(land,x,y,land.flowHeight(x,y)+clearance,0.).ridge;
        return v>0.?v*moving.ridgeGain(x,y,t):v;
    }
    template<class Draw>
    static void footprint(double x,double y,double rx,double ry,Draw draw){
        int end=std::min(width-1,column(x+rx)),bottom=std::min(height-1,row(y-ry));
        for(int j=std::max(0,row(y+ry));j<=bottom;j++)
        for(int i=std::max(0,column(x-rx));i<=end;i++){
            double u=(east(i)-x)/rx,v=(up(j)-y)/ry,r=u*u+v*v;
            if(r<1.)draw(i+j*width,east(i),up(j),1.-r);
        }
    }
    void thermals(const Land& land,const Weather& w,double t){
        // A column is much narrower than a leg of a task. Rank broad,
        // sustained climbs and smooth their concentration over the distance
        // flown in roughly half a minute. Keep just one source per 400 m
        // square, since each axis already includes neighbours and sink.
        soaring::thermalCores(land,w,t,baseHeight,centreX,centreY,radius(),cores);
        bool sparse=w.day==soaring::Single||w.day==soaring::Legacy;
        auto rating=[](const auto& c){
            double feed=std::clamp((c.remaining+12.)/75.,.06,1.);
            double scale=std::clamp((c.radius-60.)/116.,.28,1.);
            return feed*scale*std::clamp((c.lift-.68)/1.92,0.,2.);
        };
        for(auto& c:cores){
            if(c.lift<=.55)continue;
            ++sources;
            double score=rating(c);
            if(sparse){
                double r=840.+c.radius;
                footprint(c.x,c.y,r,r,[&](int k,double,double,double a){
                    value[k]=std::max(value[k],float(a*std::min(c.lift,2.)));
                });
            }else{
                auto& cell=value[address(c.x,c.y)];
                cell=std::max(cell,float(score));
            }
        }
        if(sparse)return;
        // Retain the same 730 m smoothing length and integrated
        // weight on the coarser national display.
        constexpr double sigma=730./dx;
        constexpr int r=6;
        double kernel[r*2+1],total=0.;
        for(int a=-r;a<=r;a++)total+=kernel[a+r]=std::exp(-.5*a*a/(sigma*sigma));
        for(auto& f:kernel)f*=(1000./dx)/total;
        auto pass=[&](const auto& from,auto& to,int stride,int length,int count,int step){
            for(int line=0;line<count;line++)
            for(int i=0;i<length;i++){
                double sum=0.;
                int k=line*step+i*stride;
                for(int j=std::max(-r,-i);j<=std::min(r,length-1-i);j++)
                    sum+=from[k+j*stride]*kernel[j+r];
                to[k]=float(sum);
            }
        };
        std::vector<float> temp(value.size());
        pass(value,temp,1,width,height,width);
        pass(temp,value,width,height,width,1);
        // A single strong core also deserves a mark in areas without
        // the extra sub-field plumes. Keep it inside the same 1 km
        // readout radius as the chart's strongest-core query.
        for(auto& c:cores){
            double score=rating(c);
            if(score<=.44)continue;
            double r=std::clamp(595.+c.radius,620.,995.);
            footprint(c.x,c.y,r,r,[&](int k,double,double,double a){
                value[k]=std::max(value[k],float(a*score));
            });
        }
    }
    void conditions(const Land& land,const Weather& w,double t){
        sky.resize(height*width);
        soaring::Field clouds;
        soaring::lowerClouds(land,w,t,centreX,centreY,radius(),clouds);
        bool precip=w.day==soaring::Fair||w.day==soaring::Shear;
        for(const auto& c:clouds){
            if(c.rx<1.||c.ry<1.||c.depth<1.||c.water<=0.)continue;
            ++sources;
            // Column projection, displaced at each of the three heights
            // by the shear in the same water volume used for the view.
            for(double p:{.21,.50,.79}){
                double r=sqrt(4.*p*(1.-p));
                footprint(c.x+p*c.shearX,c.y+p*c.shearY,r*c.rx,r*c.ry,[&](int k,double,double,double a){
                    sky[k].cloud=std::max(sky[k].cloud,float(c.water*sqrt(a)*r));
                });
            }
            if(!precip||c.rain<=0.)continue;
            // Bound all possible surface intersections of the tilted
            // shaft. Test against the actual height of each map sample.
            double h=std::max(0.,double(c.base));
            footprint(c.x+c.rainDx*h,c.y+c.rainDy*h,
                      c.rx+500.*fabs(c.rainDx)+170.,c.ry+500.*fabs(c.rainDy)+170.,
                      [&](int k,double x,double y,double){
                if(!land.within(x,y))return;
                double z=land.flowHeight(x,y)+clearance;
                if(c.precipitation(x,y,z)>0.)sky[k].rain=-1.f;
            });
        }
        auto now=fronts::at(w,t);
        auto low=fronts::layer(now);
        if(low.extinction<=0.)return;
        for(int j=0;j<height;j++)for(int i=0;i<width;i++){
            double x=east(i),y=up(j);
            if(!land.within(x,y))continue;
            auto& p=sky[j*width+i];
            if(low.extinction>0.)p.fog=float(fronts::fog(now,land.flowHeight(x,y)+12.)*std::min(1.,low.extinction*750.));
        }
    }
    static Pixel colour(int a,int b,double f,double opacity){
        f=std::clamp(f,0.,1.);
        double gain=std::clamp(opacity,0.,1.);
        auto channel=[&](int shift){
            return uint8_t(.5+gain*((1.-f)*((a>>shift)&255)+f*((b>>shift)&255)));
        };
        return {channel(16),channel(8),channel(0),uint8_t(255.*gain+.5)};
    }
    void calculate(const Land& land,Weather w,double t,Layer layer){
        sources=0;peak=0.;
        value.assign(width*height,0.f);ink.assign(value.size(),Pixel{});cores.clear();sky.clear();
        if(layer==Terrain)return;
        const auto incoming=w;
        if(layer==Slope){w.day=0;w.turbulence=0.;w.thermal=0.;}
        if(layer==Climb)thermals(land,w,t);
        if(layer==Sky)conditions(land,w,t);
        for(int j=0;j<height;j++)for(int i=0;i<width;i++){
            int k=j*width+i;
            double x=east(i),y=up(j);
            if(!land.within(x,y)){value[k]=0.f;continue;}
            if(layer==Slope){
                double v=terrainLift(land,w,incoming,x,y,t);
                value[k]=float(v);
                double colourWeight=fronts::fade((fabs(v)-.07)/.64);
                ink[k]=v>0.?colour(0xffd455,0xff792a,(v-.45),.94*colourWeight):
                    colour(0x399de9,0x7ad9ff,(-v-.4)*1.42,.91*colourWeight);
            }else if(layer==Climb){
                double v=value[k];
                ink[k]=colour(0xff8935,0xffeb88,(v-.78)/.91,.91*fronts::fade((v-.44)/1.06));
            }else if(layer==Sky){
                auto& c=sky[k];
                if(c.rain<0.f)c.rain=float(8.*w.rainAt(land,x,y,land.flowHeight(x,y)+clearance,t));
                value[k]=c.rain;
                if(c.rain>.03)
                    ink[k]=c.rain>6.?colour(0xffc25e,0xfa5d3a,(c.rain-6.)/10.,.97):
                        colour(0x56cde8,0x2581ff,(c.rain-.16)/3.,.33+.64*fronts::fade(c.rain/1.5));
                else if(c.fog>.04)ink[k]=colour(0x8183aa,0xd8c0fc,c.fog,c.fog*.74);
                else ink[k]=colour(0xaec2d9,0xfafbfc,c.cloud*1.8,.81*std::sqrt(std::min(1.f,c.cloud*1.8f)));
            }
            peak=std::max(peak,double(value[k]));
        }
    }
};
} // namespace planning::outlook
