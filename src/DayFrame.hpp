#pragma once
#include "CloudVolume.hpp"
#include "ConvectiveSigns.hpp"
#include <cstdlib>

namespace soaring {
// Both display paths consume the same water and the same image of the
// cloud volume. No state used by the flight model lives in this pass.
struct DayFrame {
    Field cells;
    Field upper,upSun;
    Image colour, range, shade;
    static constexpr int edge=512;
    static constexpr float step=32.f, inv=1.f/(edge*step);
    Sun sun{};
    float sx=sunX/sunZ, sy=sunY/sunZ;
    float west=0,south=0,beam=1;
    bool active=false;

    // The main volume and the illuminated terrain occupy different
    // footprints at low sun. Include the up-sun banks even when they are
    // beyond the view fade, so changing the look direction cannot brighten
    // a shaded thermal source. The flight model uses these same layers.
    void gather(const Scene& scene){
        const auto& v=scene.cam;
        const auto& w=scene.atmosphere;
        const Sun s=v.sun;
        double tilt=s.z>0?std::hypot(s.sx(),s.sy()):0.;
        lowerClouds(scene.land,w,scene.airTime,v.eye.x,v.eye.y,std::max(16000.,11700.+2450.*tilt),cells);
        upperClouds(w,scene.airTime,v.eye.x,v.eye.y,26000.,upper);
        if((w.day==Fair||w.day==Shear) && 16000.+7050.*tilt>26000.){
            upperClouds(w,scene.airTime,v.eye.x+4800.*s.sx(),v.eye.y+4800.*s.sy(),
                        16000.+2250.*tilt,upSun);
            for(const auto& bank:upSun){
                if(std::none_of(upper.begin(),upper.end(),[&](const auto& c){
                    return c.id==bank.id&&c.kind==bank.kind;
                }))upper.push_back(bank);
            }
        }
        cells.insert(cells.end(),upper.begin(),upper.end());
        if(s.z<=0||upper.empty())return;
        for(auto& c:cells){
            if(c.kind>1.5f)continue;
            double pass=1.;
            for(const auto& bank:upper){
                if(bank.kind<=c.kind)continue;
                pass*=transmittance(bank,c.x+.6*c.shearX,c.y+.6*c.shearY,c.base+.6*c.depth,s);
            }
            c.beam*=float(pass); // retain self-shading below the convective crown
        }
    }

    // Independent row bands preserve the original order of multiplication
    // through overlapping shadows. Share the displaced edges between bands.
    struct Footprint {
        ShadowRay ray;
        int x0,x1,y0,y1;
        size_t dx,dy;
    };
    std::vector<Footprint> footprints;
    std::vector<float> edges;
    void shadeRows(int first,int end){
        int width=shade.w;
        const float pitch=(DayFrame::step*DayFrame::edge)/width;
        for(const auto& p:footprints){
            for(int j=std::max(first,p.y0);j<std::min(end,p.y1);++j){
                float py=south+pitch*(j+.5f);
                auto row=shade.pixels.data()+j*width;
                float dx=edges[p.dx+(j-p.y0)];
                for(int i=p.x0;i<p.x1;++i){
                    float px=west+pitch*(i+.5f);
                    double pass=p.ray.below(px+dx,py+edges[p.dy+(i-p.x0)],0);
                    row[i]=uint32_t(row[i]*pass+.5);
                }
            }
        }
    }
    // Project to a common plane perpendicular to local up. A receiver at
    // height z samples (x - z*sx, y - z*sy). Thus a passing shadow climbs
    // each side of a hill at the right rate, without re-sampling the DTM.
    void light(const ViewCam& v,int edge=DayFrame::edge) {
        const float step=(DayFrame::step*DayFrame::edge)/edge;
        sun=v.sun;sx=sun.sx();sy=sun.sy();
        west=step*(std::floor(v.eye.x/step)-edge/2);
        south=step*(std::floor(v.eye.y/step)-edge/2);
        beam=1.f;
        shade.w=shade.h=edge;
        shade.pixels.assign(edge*edge,255u);
        footprints.clear();edges.clear();
        if(sun.z<=0){beam=0;return;}
        for(const auto& c:cells){
            beam*=float(transmittance(c,v.eye.x,v.eye.y,v.eye.z,sun));
            const ShadowRay ray(c,sun);
            if(ray.ex<=0||ray.ey<=0)continue;
            float ex=float(ray.ex),ey=float(ray.ey);
            float u=float(ray.cx-west),vv=float(ray.cy-south);
            if(u+1.25f*ex<0||vv+1.25f*ey<0||u-1.25f*ex>edge*step||vv-1.25f*ey>edge*step)continue;
            int x0=std::max(0,int((u-1.25f*ex)/step)),x1=std::min(edge,int((u+1.25f*ex)/step)+1);
            int y0=std::max(0,int((vv-1.25f*ey)/step)),y1=std::min(edge,int((vv+1.25f*ey)/step)+1);
            // Give the optical envelope small displaced lobes. Perturb the
            // footprint, never the source reservoir or the thermal track.
            const float phase=float(c.id&255u)*.02454369f;
            if(x1<=x0||y1<=y0)continue;
            size_t dy=edges.size(),dx=dy+(x1-x0);
            footprints.push_back({ray,x0,x1,y0,y1,dx,dy});
            edges.resize(dx+(y1-y0));
            for(int i=x0;i<x1;++i){
                float t=(step*(i+.5f)-u)/ex;
                edges[dy+(i-x0)]=c.ry*(.089f*std::sin(7.9f*t+phase)+.047f*std::sin(18.2f*t+3.f*phase)+.028f*std::sin(36.4f*t-phase));
            }
            for(int j=y0;j<y1;++j){
                float t=(step*(j+.5f)-vv)/ey;
                edges[dx+(j-y0)]=c.rx*(.11f*std::sin(8.2f*t-phase)+.063f*std::sin(17.f*t+phase)+.035f*std::sin(33.7f*t-2.f*phase));
            }
        }
#ifdef __APPLE__
        if(edges.size()>1500){
            constexpr int bands=4;
            dispatch_apply_f(bands,DISPATCH_APPLY_AUTO,this,[](void* ctx,size_t i){
                auto& pass=*static_cast<DayFrame*>(ctx);
                pass.shadeRows(int(i)*pass.shade.h/bands,int(i+1)*pass.shade.h/bands);
            });
            return;
        }
#endif
        shadeRows(0,edge);
    }

    void prepare(const Scene& scene,int w,int h,int quality=320,bool defer=false) {
        active=scene.atmosphere.datedSky();
        if(!active||w<=0||h<=0)return;
        const auto& v=scene.cam;
        gather(scene);
        light(v,edge);
        if(scene.hideWater)cells.clear(); // Diagnostic visibility never changes source shading.
        else convectiveSigns(scene.land,scene.atmosphere,scene.airTime,v.eye.x,v.eye.y,cells);
        sizeVolume(v,w,h,quality,defer,scene.clearHaze);
    }
    void sizeVolume(const ViewCam& v,int w,int h,int quality,bool defer,bool clearHaze=false) {
        static const int overrideWidth=[](){
            const char* s=std::getenv("DOWNS_CLOUD_WIDTH");
            return s?std::clamp(std::atoi(s),160,2048):0;
        }();
        float aspect=float(w)/h;
        const float scale=std::min(1.f,float(overrideWidth?overrideWidth:quality)/std::max(w,h));
        colour.w=std::max(2,int(std::round(w*scale)));
        colour.h=std::max(2,int(std::round(h*scale)));
        if(cells.empty()){colour.w=colour.h=2;}
        if(!defer)renderVolume(v,aspect,cells,colour,range,clearHaze);
    }
};
inline DayFrame& frame(const Scene& scene,int w,int h,int quality=320,bool defer=false) {
    static thread_local DayFrame pass;
    pass.prepare(scene,w,h,quality,defer);
    return pass;
}
} // namespace soaring
