// Use the simulator's real roof selector and effective heights once for
// each plan. The image pass must not invent a second colour per dwelling.
#include "Ridge.hpp"
#include "paint.hpp"
extern "C" void dress(fields::Roof *plans,int count,int x,int y){
    for(int k=0;k<count;k++){
        auto& p=plans[k];
        auto location=[](float off,int base){
            float tile=600.f*std::floor(off/600.f);
            return (float(base)+tile)+.01f*std::round((off-tile)*100.f);
        };
        ridge::House h{{location(p.x,x-502000),location(p.y,y-108000)},
                       {p.c,p.s},p.l,p.w,int(p.use),int(p.style)&63};
        h.runs=uint8_t(int(p.style)>>6);
        h.fit=uint8_t(p.fit);h.family=uint16_t(p.family);h.fabric=uint8_t(p.kind);
        h.plate=uint8_t(std::round(p.plate*10));h.crown=uint8_t(std::round(p.rise*10));
        h.covering=uint8_t(p.colour);
        uint32_t tint=uint32_t(p.pa),hint=uint32_t(p.pb),size=uint32_t(p.pc);
        auto &d=h.survey;
        d.flags=hint&255;
        if(tint){--tint;d.roof[0]=tint>>16;d.roof[1]=(tint>>8)&255;d.roof[2]=tint&255;}
        d.a=int((hint>>8)&255)-128;d.b=int(hint>>16)-128;
        d.l=size&255;d.w=(size>>8)&255;d.angle=size>>16;
        h.applyAccommodation();p.use=h.use;
        ridge::Roof r(h);
        auto solar=ridge::PanelFootprint::fit(h,r.rise,r.hip);
        p.pa=solar.a;p.pb=solar.b;p.pc=solar.c;p.ps=solar.s;
        p.pl=solar.good()?solar.l:0.f;p.pw=solar.w;
        p.pigment={r.tile.x,r.tile.y,r.tile.z};p.plate=r.height;
        // fields::Roof is private to this pass. Reuse the decoded
        // attributes for fitted values from the geometry selector.
        if(h.frontGable()&&r.rise>.01f&&!r.reed){
            std::swap(p.w,p.l);
            float c=p.c;p.c=-p.s;p.s=c;
        }
        p.style=r.roofLanes(h);p.kind=r.lights(h);
        p.rise=r.laneRise(h,int(p.style));p.colour=r.planeWear(h);
    }
}

