#pragma once
#include "Mesh.hpp"

// The launch line shares models across several placements and three levels
// of detail. Locate the finish on the original parts, before the rigid
// transform or tyre compression, so that a scuff stays on the same panel.
namespace airside::wear {
// These values are also the low three bits decoded by launchFinish.
enum Use : unsigned { Clean=0, Tug=1, Pickup=2, Retriever=3, Office=4 };
struct Finish {
    Use use=Clean;
    unsigned variation=0;
    static Finish parked(Use type,Axis at){
        // Stable variation for the otherwise identical club vehicles.
        unsigned x=unsigned(std::abs(at.x)*11.),y=unsigned(std::abs(at.y)*7.);
        return {type,(x^y)&15u};
    }
    void apply(Vertex& v,Axis p)const{
        // Low-frequency fading and a slightly earthy cast on the lower
        // surfaces survive minification and the software renderer. Retain
        // the existing contact bake on the deepest recesses.
        auto& c=v.c;
        float peak=std::max(c.x,std::max(c.y,c.z));
        float high=std::clamp((float(p.z)+(use==Tug?1.1f:0.f))*.92f,0.f,1.f);
        float bleach=.012f+.056f*high,fade=bleach*peak;
        float dust=.024f+(.16f+.003f*variation)*(1.f-high);
        float earth=dust*std::min(1.f,3.55f*peak);
        float keep=1.f-dust-bleach;
        c={c.x*keep+fade+.412f*earth,c.y*keep+.97f*fade+.352f*earth,c.z*keep+.91f*fade+.273f*earth};
        if(v.kind==1.f){
            // The apron uses compact prelit scenery vertices. Bake a
            // broad, continuous wash into the paint once at assembly.
            // The same fallback is visible on the software tug.
            double phase=p.x*2.7+p.y*1.92+p.z*3.4+variation;
            float gain=float(1.+.023*std::sin(phase)+.016*std::sin(2.38*phase+4.1*p.y));
            c={c.x*gain,c.y*gain,c.z*gain};
            return;
        }

        // Match the landscape vertex function in Slope.metal. Use the
        // existing normal slot just like the pilot's textured surfaces.
        // Two exact 12-bit coordinates in x (±5.12 m), z and a per-model
        // code in y, and a packed world normal in z. No new mesh stream.
        auto axis=[](double q){return unsigned(std::clamp(q*400.+2048.5,0.,4095.));};
        auto byte=[](float q){return unsigned(std::clamp(q*127.5f+128.f,0.f,255.f));};
        auto n=v.n;
        v.n={float(axis(p.x)|(axis(p.y)<<12)),float(p.z)+8.f*float(use+8*variation),
             float(byte(n.x)|(byte(n.y)<<8)|(byte(n.z)<<16))};
        if(use==Tug)v.kind=1.05859375f;
        else if(v.kind==1.0078125f)v.kind=1.05078125f; // enamel on service pods
    }
};
}
