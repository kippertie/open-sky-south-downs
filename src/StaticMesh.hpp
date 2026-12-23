#pragma once
#include "Mesh.hpp"

// The landscape shader needs two atlas coordinates, a tree's 24-bit
// direction and baked vertex colour, but no floating-point surface normals.
// Keep positions float32 so adjacent terrain and draped tracks meet exactly.
struct StaticVertex {
    Vec3 position;
    uint16_t u,v;
    uint8_t r,g,b,kind;
    uint32_t normal;
    static StaticVertex encode(const Vertex& a){
        auto rgb=[](float c){return uint8_t(std::clamp(c*127.5f+.5f,0.f,255.f));};
        auto uv=[](float x){return uint16_t(std::clamp(x*65535.f+.5f,0.f,65535.f));};
        bool plant=crown(a.kind);
        if(a.kind==1.125f)
            return {a.p,uv(a.n.x),uv(a.n.y),rgb(a.c.x),rgb(a.c.y),rgb(a.c.z),8u,uint32_t(a.n.z)};
        // Building UVs are continuous across a face and wrap in the shader.
        // Signed 8.8 fixed point covers the whole 210 m building envelope.
        if(a.kind==1.5f||a.kind==1.75f){
            auto tile=[](float x){return uint16_t(std::clamp(x*256.f+32768.5f,0.f,65535.f));};
            return {a.p,tile(a.n.x),tile(a.n.y),rgb(a.c.x),rgb(a.c.y),rgb(a.c.z),uint8_t(a.kind*4.f),uint32_t(a.n.z)};
        }
        if(a.kind==0.f){
            // Terrain UVs come from world position. Use their space for
            // the terrain normal so a moving sun can relight each slope.
            return {a.p,uv(.5f+.5f*a.n.x),uv(.5f+.5f*a.n.y),rgb(a.c.x),rgb(a.c.y),rgb(a.c.z),0,uv(a.n.z)};
        }
        return {a.p,uv(a.n.x),uv(a.n.y),rgb(a.c.x),rgb(a.c.y),rgb(a.c.z),
                uint8_t(a.kind*4.f),plant?(uint32_t(a.n.z)|(crownLever(a.kind)<<24)):0u};
    }
};
static_assert(sizeof(StaticVertex)==24,"Metal scenery buffer stride");

// A visible span can straddle two uploads. Never split a triangle between
// pages. Keep float position and atlas packing unchanged on small devices.
namespace sceneryPages {
inline size_t capacity(size_t limit) {
    size_t cap=std::min<size_t>(4194303,limit/sizeof(StaticVertex));
    return cap-cap%3;
}
template<class Draw> inline void each(size_t first,size_t n,size_t page,Draw draw) {
    while(n>0){
        size_t local=first%page, amount=std::min(n,page-local);
        draw(first/page,local,amount);
        first+=amount;n-=amount;
    }
}
}
