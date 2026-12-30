#pragma once
#include "Scene.hpp"
#include "Convection.hpp"

namespace plumes {
// Cultivation is in 5 m cells, north first. Require cut stubble, an
// unobstructed growth mask and straw-coloured ground at the release.
inline bool dry(const Image& crop,const Image& ground,double x,double y){
    if(x<0||x>=24000||y<0||y>=9000||crop.w!=4800||crop.h!=1800||
       ground.w!=12000||ground.h!=4500||
       crop.pixels.empty()||ground.pixels.empty())return false;
    auto p=crop.pixels[(1799-int(y/5))*4800+int(x/5)];
    if(((p>>8)&255)!=128 || !(p&0xff0000))return false;
    auto q=ground.pixels[(4499-int(y/2))*12000+int(x/2)];
    int r=q&255,g=(q>>8)&255,b=(q>>16)&255;
    return r>=g-5 && g>b+8;
}
// Seek directly from flight time, even during backwards replay. There is
// no emitter history to advance or particle pool to grow during a flight.
inline bool drySource(const Scene& scene,double x,double y){
    if(x>=0.&&x<24000.&&y>=0.&&y<9000.)
        return dry(scene.cultivation,scene.ground,x,y);
    // Coarser regional cover outside the 5 m survey. Require a majority
    // of bare/dry cover, no open water, little woody cover and no structure.
    const auto& l=scene.land;
    if(!l.within(x,y))return false;
    auto v=l.airCover(x,y);
    if(!v)return false;
    return v[2]>=159 && v[1]<8 && v[0]<26 && l.cover(x,y,0.)<.55;
}
inline void collect(Scene& scene,double aspect){
    auto& out=scene.hints;out.count=0;
    const auto& cam=scene.cam;
    const auto& w=scene.atmosphere;
    if(scene.land.z.empty()||cam.sun.z<=-.06f)return;
    double time=scene.airTime+w.epoch;
    float daylight=elements::ease((cam.sun.z+.06f)*6.f);
    float tanV=cam.tanH/float(std::max(.5,aspect));
    auto emit=[&](double x,double y,double h,float radius,Vec3 rgb,float a,float phase,float stretch){
        if(out.count>=Field::capacity)return;
        Vec3 d={float(x-cam.eye.x),float(y-cam.eye.y),float(h-cam.eye.z)};
        auto along=[&](Vec3 v){return v.x*d.x+v.y*d.y+v.z*d.z;};
        float z=along(cam.front),u=along(cam.right),v=along(cam.up);
        if(z<=1.5f*radius||std::abs(u)>z*cam.tanH+radius||std::abs(v)>z*tanV+radius*stretch)return;
        a*=daylight*elements::ease((z/radius-1.5f)*.45f);
        if(a>.001f)out.p[out.count++]={u,v,z,radius,rgb.x,rgb.y,rgb.z,a,phase,stretch};
    };
    // Fictional burns on two lowland farmyards and a rural garden. An initially
    // buoyant core bends progressively into the wind and breaks up aloft.
    struct Hearth {float x,y,scale,seed;};
    // G5 farmyard margins at 31 and 18 m MSL. The smaller source is
    // on an open G4 garden plot. These are scenery cues, not reports.
    constexpr Hearth sites[]={{13782,6960,.92f,3.4f},{5114,6567,.51f,9.3f},{20686,5194,.84f,1.2f}};
    double dx=-std::sin(w.from),dy=-std::cos(w.from);
    for(auto b:sites){
        float distance=std::hypot(b.x-cam.eye.x,b.y-cam.eye.y);
        float fade=elements::ease((8700.f-distance)/5600.f);
        if(fade<=0.f)continue;
        double floor=scene.land.height(b.x,b.y);
        // Small dark heap, ember and first curl tie the moving column to
        // the soil, including frames just before a new parcel forms.
        float flicker=.78f+.12f*std::sin(float(time*7.)+b.seed)+.09f*std::sin(float(time*11.));
        emit(b.x,b.y,floor+.23,2.95f,{.18f,.15f,.13f},.84f*fade,b.seed,.41f);
        emit(b.x,b.y,floor+.72,1.35f,{1.f,.51f,.16f},flicker*fade,b.seed,1.2f*flicker);
        emit(b.x+dx*1.8,b.y+dy*1.8,floor+4.2,4.8f,{.46f,.442f,.408f},.70f*fade,
             float(std::fmod(time,12.56637061))*.5f+b.seed,1.53f);
        for(int n=0;n<17;++n){
            // Birth phase is constant over a parcel's life. Both ends of
            // the cycle are transparent to prevent a jump at wrap-around.
            double turn=(time+b.seed)/52.+n/17.;
            float t=float(turn-std::floor(turn)),age=52.f*t;
            float phase=b.seed+float(std::fmod((time-age)*.58,6.283185307))+.14f*age;
            float lift=b.scale*(3.f+age*(3.45f-.023f*age));
            float spread=b.scale*(6.2f+29.f*t+9.f*t*t);
            float sway=(2.f+13.f*t)*std::sin(age*.126f+b.seed+.55f*std::sin(phase));
            double drift=b.scale*w.speed*age*(.22+.60*t);
            float k=.51f+.24f*t+.052f*std::sin(phase);
            float a=.66f*fade*elements::ease(t*31.f)*elements::ease((1.f-t)*1.75f);
            emit(b.x+dx*drift-dy*sway,b.y+dy*drift+dx*sway,floor+lift+.09f*spread*std::cos(phase),
                 spread,{k+.021f,k+.019f,k+.009f},a,phase,1.38f-.42f*t);
        }
    }
    // The solver's rolls release many small parcels. Only occasional
    // vigorous, newly released ones can entrain material from dry stubble.
    if(w.day && w.day!=soaring::Single && w.moisture<.00125 && cam.sun.z>.12f &&
       !scene.cultivation.pixels.empty()&&!scene.ground.pixels.empty()){
        const auto& state=soaring::convection::world(w,scene.land,time,true);
        float summer=w.ordinal?elements::ease((w.ordinal-67.f)/73.f)*elements::ease((316.f-w.ordinal)/64.f):1.f;
        float dryness=(.18f+.82f*summer)*elements::ease(float((.00125-w.moisture)*1100.))*
                      elements::ease((cam.sun.z-.12f)*5.f);
        // The solver emits complete time steps in order, with sub-step
        // start jitter. Only the newest minute can carry visible dust.
        const double cadence=state.cadence();
        auto begin=std::lower_bound(state.active.begin(),state.active.end(),
            std::floor((time-61.)/cadence),[&](const auto& p,double cell){
                return std::floor(p.start/cadence)<cell;
            });
        for(auto it=begin;it!=state.active.end();++it){
            const auto& p=*it;
            double age=time-p.start;
            if(age<=0.||age>=61.||p.peak<p.h+70.||p.feed<15.||
               soaring::convection::scramble(p.id)%5!=0)continue;
            float dist=std::hypot(float(p.x)-cam.eye.x,float(p.y)-cam.eye.y);
            if(dist>5300.f||!drySource(scene,p.x,p.y))continue;
            float velocity=p.at(p.h+45.).w;
            float rain=float(w.rainAt(scene.land,p.x,p.y,p.h,scene.airTime));
            float entrain=elements::ease((velocity-1.33f)*2.f);
            float strength=dryness*(1.f-elements::ease(rain*5.f))*entrain*
                           elements::ease((5300.f-dist)/3100.f);
            if(strength<.01f)continue;
            for(int i=0;i<11;i++){
                float dt=float(age)-1.45f*i;
                if(dt<=0.f||dt>=46.f)continue;
                float t=dt/46.f,phi=float(p.id%617)*.01f+.36f*dt+.41f*i;
                // Keep the dust in the air mass where the solver places
                // the updraught. Only collect while still over dry ground.
                double x,y;
                p.centre(state.env,p.h,age-dt,0.,x,y);
                if(!drySource(scene,x,y))continue;
                float h=dt*velocity*(1.f-.23f*t);
                double base=scene.land.height(x,y);
                p.centre(state.env,p.h+h,age,dt,x,y);
                float r=8.4f+23.f*t;
                float a=.243f*strength*elements::ease(dt*.35f)*elements::ease((1.f-t)*1.8f);
                // Low grains are darker than the stubble. Finer suspended
                // grains catch the sky light as the column disperses.
                float tone=.735f+.205f*elements::ease(t*2.25f)+.023f*std::sin(phi);
                emit(x+r*.46f*std::sin(phi),y+r*.46f*std::cos(phi),base+h+2.f,r,
                     {tone,tone-.084f,tone-.197f},a,phi,.87f+.43f*t);
            }
            if(out.count==Field::capacity)break;
        }
    }
    std::sort(out.p,out.p+out.count,[](const Puff& a,const Puff& b){return a.z>b.z;});
}
}
