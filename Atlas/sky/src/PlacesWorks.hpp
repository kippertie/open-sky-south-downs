#pragma once
#include "PlacesVapour.hpp"
#include "PlacesFleet.hpp"

namespace activity::places {
struct WorkClock{double duty,elapsed;};
inline WorkClock shift(const Site& r,const Clock& t){
    if(r.flags&2)return {.88+.12*ease((t.hour-5.5)*.56)*ease((20.5-t.hour)*.48),t.seconds};
    const bool sat=t.weekday==5;
    if(t.weekday==6|| (sat&&unit(r.seed+16u)>.46))return {0.,0.};
    const double start=6.55+unit(r.seed+31u)*1.18,saturday=12.13+unit(r.seed+32u)*1.43;
    const double close=sat?saturday:16.05+unit(r.seed+33u)*2.1;
    const double lunch=12.05+unit(r.seed+34u)*1.28;
    const double pause=ease((t.hour-lunch)*7.)*ease((lunch+.37-t.hour)*7.);
    const double local=std::clamp(t.hour,start,close);
    const double elapsed=3600.*(local-start-std::clamp(local-lunch,0.,.37));
    return {ease((t.hour-start)*3.2)*ease((close-t.hour)*3.2)*(1.-.96*pause),elapsed};
}
struct Travel {
    V p{};
    double bearing=0.,steer=0.,metres=0.,dump=0.;
    bool loaded=false,loading=false;
    double loadingPhase=0.;
};
inline std::pair<V,double> along(const Point* first,const Point* last,double arc){
    arc=std::clamp(arc+first->arc,double(first->arc),double(last->arc));
    auto upper=std::upper_bound(first,last,arc,[](double x,const Point& p){return x<p.arc;});
    const auto a=std::clamp(upper-1,first,last-1), b=a+1;
    const double f=(arc-a->arc)/std::max(.01f,b->arc-a->arc);
    const V p{tween(f,a->x,b->x),tween(f,a->y,b->y),0.};
    const double spin=bearing({double(b->x-a->x),double(b->y-a->y),0.});
    return {p,spin};
}
inline Travel drive(const Site& r,const Point* path,double t){
    const double total=path[r.count-1].arc-path[0].arc;
    const double pace=4.1+unit(r.seed+88u)*2.65;
    const double waitLoad=28.,waitEmpty=17.,travel=total/pace+3.5;
    const double phase=cycle(t,waitLoad+2.*travel+waitEmpty);
    double d=0.,tilt=0.;
    bool loaded=phase>waitLoad*.46;
    const bool loading=phase<waitLoad;
    const auto paceDistance=[](double u){return u-.145*std::sin(2.*pi*u);};
    if(phase>=waitLoad&&phase<waitLoad+travel){
        d=total*paceDistance((phase-waitLoad)/travel);
    }else if(phase>=waitLoad+travel&&phase<waitLoad+travel+waitEmpty){
        d=total;
        const double u=phase-waitLoad-travel;
        tilt=.91*ease(u/5.)*(1.-ease((u-9.)/5.6));
        loaded=u<7.0;
    }else if(phase>=waitLoad+travel+waitEmpty){
        d=total*(1.-paceDistance((phase-waitLoad-travel-waitEmpty)/travel));
        loaded=false;
    }
    const auto* end=path+r.count-1;
    const auto front=along(path,end,d+2.3),rear=along(path,end,d-2.3),now=along(path,end,d);
    double heading=(front.first-rear.first).length()>1.?bearing(front.first-rear.first):now.second;
    double articulation=std::clamp(turn(front.second,rear.second),-.56,.56);
    return {now.first,heading,articulation,d,tilt,loaded,loading,std::clamp(phase/waitLoad,0.,1.)};
}
inline void scuffs(Scene& s,const Site& r,const Point* path,double apparent){
    if(apparent>602.||r.count<2)return;
    const auto* last=path+r.count-1;
    const double length=last->arc-path[0].arc,step=2.45;
    const V eye=vector(s.cam.eye);
    Shape paint{s.moving,Frame{{}},light(s)};
    for(double rim:{-1.,1.}){
        for(double d=1.2;d<length-1.8;d+=step){
            const auto from=along(path,last,d),tail=along(path,last,d+step+.015);
            const double tag=.5+.5*std::sin(.119*d+rim+unit(r.seed)*pi);
            if(tag<.17||std::hypot(from.first.x-eye.x,from.first.y-eye.y)>361.)continue;
            const V sideA=rightward(from.second),sideB=rightward(tail.second);
            const V a=from.first+sideA*(rim*(1.00+.038*std::sin(d*.039)));
            const V b=tail.first+sideB*(rim*(1.00+.038*std::sin((d+step)*.039)));
            if(!openGround(s,(a+b)*.5,true)||!sphere(s,onGround(s,(a+b)*.5),2.82))continue;
            const double w=.14+.16*tag;
            V left=onGround(s,a-sideA*w,.071),right=onGround(s,a+sideA*w,.071);
            V endR=onGround(s,b+sideB*w,.071),endL=onGround(s,b-sideB*w,.071);
            const Colour colour=tone({121,117,104},.88+.17*tag);
            const auto begin=s.moving.size();
            paint.face(left,right,endR,endL,colour,vertical,.78f);
            for(size_t i=begin;i<s.moving.size();++i)s.moving[i].kind=mineralTag;
        }
    }
}

inline void hauler(Scene& s,const Site& r,const Travel& t,int lod){
    const auto stock=(r.seed&1u)?equipment::Limestone:equipment::Granite;
    equipment::Motion motion;
    motion.phase=.0;
    motion.load=t.loaded?.83:0.;
    motion.steering=t.steer;
    motion.travel=t.metres;
    motion.tipping=t.dump;
    equipment::place(s,equipment::ArticulatedDumper,t.p,t.bearing,r.length,r.seed,stock,motion,lod);
}

struct HaulSpan {uint16_t first=0,last=0;};
inline HaulSpan haulSpan(const Site& r,const Point* path,const FleetRole& role,bool profile){
    using namespace equipment;
    if(!path||r.count<2||role.hauler==255)return {};
    if(role.firstPoint<role.lastPoint&&role.lastPoint<r.count)return {role.firstPoint,role.lastPoint};
    if(profile)return {};
    const V primary{r.x,r.y,0.},second=primary+V{r.offsetX,r.offsetY,0.};
    const auto reach=[&](uint8_t kind,uint8_t scale){
        return safeRadius[kind]*scale*.01+(drivesOnPad(Model(kind))?.67:0.);
    };
    const double radius=reach(role.hauler,role.haulSize)+.26;
    const double firstRange=radius+reach(role.primary,role.size);
    const double secondRange=role.secondary==255?0.:radius+reach(role.secondary,role.secondSize);
    auto safe=[&](V a,V b,V p,double margin){
        const V l=b-a;
        const double u=std::clamp((p-a).dot(l)/std::max(.001,l.dot(l)),0.,1.);
        return (p-(a+l*u)).length()>=margin;
    };
    double longest=19.99;
    HaulSpan best;
    uint16_t start=0;
    for(uint16_t i=0;i+1<r.count;++i){
        const auto a=path[i],b=path[i+1];
        const V p{a.x,a.y,0.},q{b.x,b.y,0.};
        if(!safe(p,q,primary,firstRange)||(secondRange>0.&&!safe(p,q,second,secondRange)))start=i+1;
        else if(b.arc-path[start].arc>longest){
            longest=b.arc-path[start].arc;
            best={start,uint16_t(i+1)};
        }
    }
    return best;
}

inline void work(Scene& s,const Site& r,const Point* path,double apparent,double rain,const Clock& time,
                 Puffs& out,const FleetRole* role=nullptr){
    using namespace equipment;
    const V centre{r.x,r.y,0.};
    if(!openGround(s,centre,true))return;
    const auto clock=shift(r,time);
    const double working=clock.duty,t=working>.17?clock.elapsed+unit(r.seed+101u)*22.:0.;
    const int lod=apparent<112.?2:apparent<370.?1:0;
    const auto layout=role?*role:fallbackFleet(r);
    const auto stock=Stock(layout.stock);
    const auto main=Model(layout.primary);
    const auto span=haulSpan(r,path,layout,role!=nullptr);
    const bool haul=span.last>span.first;
    Site route=r;
    if(haul)route.count=span.last-span.first+1;
    const Point* chosen=haul?path+span.first:nullptr;
    Travel state;
    if(haul)state=drive(route,chosen,t);
    const double rootRadius=r.width+.75;
    const double phase=working>.17?cycle(t,secondsPerCycle(main))/secondsPerCycle(main):0.;
    V tip=onGround(s,centre);
    auto machine=[&](Model kind,V pad,double heading,double size,uint32_t seed,int detail,bool primary){
        const double localPhase=primary?phase:working>.17?cycle(t+.051*seed,secondsPerCycle(kind))/secondsPerCycle(kind):0.;
        Motion m;
        m.phase=localPhase;
        m.staffed=working>.17;
        m.steering=working>.17?.13*std::sin(localPhase*2.*pi):0.;
        if(kind==CompactForklift||kind==RoughTerrainForklift){
            const double visit=ease((localPhase-.03)*8.)*(1.-ease((localPhase-.42)*3.85));
            const double carry=ease((localPhase-.25)*19.)*(1.-ease((localPhase-.87)*14.));
            const auto forward=horizontal(heading);
            const double step=-.49+visit*1.13;
            pad=pad+forward*step;
            m.travel=step/size;
            m.load=carry*.83;
            const double rest=kind==CompactForklift?2.31:2.86;
            const V at=pad+rightward(heading)*2.79+forward*.72;
            if(openGround(s,at,true)&&sphere(s,onGround(s,at)+vertical*.48,1.45)&&detail){
                Shape stack{s.moving,Frame{onGround(s,at),heading-.08},light(s)};
                const auto finish=equipment::finish(kind,seed,stock);
                equipment::pallets(stack,{0,0,0},.575,.525,.57,finish,seed,detail,true);
                const V p=centre+forward*(rest*size);
                if(m.load<.08&&openGround(s,p,true)){
                    Shape load{s.moving,Frame{onGround(s,p),heading},light(s)};
                    equipment::pallets(load,{0,0,0},.59,.39,.62,finish,seed+87u,detail,true);
                }
            }
        }else{
            const bool moving=drivesOnPad(kind)&&working>.17;
            const double travel=moving?.54*std::sin(localPhase*2.*pi):0.;
            pad=pad+horizontal(heading)*travel;
            m.travel=travel/size;
            m.load=working>.17?.81:.032;
            if(primary&&haul&&state.loading){
                // Loading and route departure share the same duty clock. The
                // two centres keep their surveyed clearance as the bucket slews.
                m.phase=.14+.86*state.loadingPhase;
                m.load=state.loadingPhase>.08?.91:.14;
            }
        }
        if(openGround(s,pad,true))return equipment::place(s,kind,pad,heading,size,seed,stock,m,detail);
        return onGround(s,pad);
    };
    if(sphere(s,tip+vertical*2.88,rootRadius))
        tip=machine(main,centre,r.bearing,layout.size*.01,r.seed,lod,true);
    if(layout.secondary!=255&&(r.flags&1)&&apparent<1400.){
        V pad{r.x+r.offsetX,r.y+r.offsetY,0.};
        if(openGround(s,pad,true)){
            const V q=onGround(s,pad);
            const double distance=(q-vector(s.cam.eye)).length();
            if(distance<1510.&&sphere(s,q+vertical*3.1,rootRadius)){
                const int detail=distance<96.&&apparent<111.?2:distance<325.?1:0;
                const auto m=Model(layout.secondary);
                const auto transfer=machine(m,pad,r.auxA,layout.secondSize*.01,r.seed+43u,detail,false);
                if((m==MobileCrusher||m==RadialConveyor)&&working>.25&&rain<.21&&distance<880.){
                    // Only transfer dust close to the carried material.
                    const double age=cycle(t*.8,1.);
                    const auto q=transfer+horizontal(s.atmosphere.from+pi)*(age*s.atmosphere.speed*.76)
                                        -vertical*(.35+age*.37);
                    out.push(s,q,.54+age*.80,.65,{.70f,.65f,.57f},.112*(1.-age),t*.49);
                }
            }
        }
    }
    if(haul){
        if(r.kind==Quarry)scuffs(s,route,chosen,apparent);
        state.p.z=floor(s,state.p.x,state.p.y);
        const double range=(state.p-vector(s.cam.eye)).length();
        if(range<1900.&&sphere(s,state.p+vertical*2.1,7.0)&&openGround(s,state.p,true)){
            const auto truck=Model(layout.hauler);
            const double size=layout.haulSize*.01;
            Motion m;
            m.phase=cycle(t,secondsPerCycle(truck))/secondsPerCycle(truck);
            m.staffed=working>.17;
            m.steering=state.steer;
            m.travel=state.metres/size;
            m.load=state.loaded?.93:state.loading?.37*state.loadingPhase:0.;
            m.tipping=state.dump;
            V root=state.p;root.z=0.;
            const V tip=equipment::place(s,truck,root,state.bearing,size,r.seed+631u,stock,m,
                                        range<108.&&apparent<162.?2:range<360.?1:0);
            if(state.dump>.26&&working>.3&&rain<.24&&apparent<1150.)
                out.push(s,tip-vertical*.72,1.8,.63,{.72f,.64f,.51f},.13*ease((state.dump-.26)*4.),t*.78);
            if(working>.22&&rain<.19&&apparent<975.&&s.atmosphere.moisture<.00077){
                const auto prev=drive(route,chosen,t-.65);
                const V travel{state.p.x-prev.p.x,state.p.y-prev.p.y,0.};
                const double roll=std::hypot(travel.x,travel.y);
                const auto f=horizontal(s.atmosphere.from+pi);
                if(roll>.28)for(int i=0;i<5;++i){
                    const double age=cycle(.68*t+i*.2,1.);
                    const V tail=onGround(s,V{state.p.x,state.p.y,0.}-travel.unit()*(3.55+6.7*age)+
                                            f*(age*s.atmosphere.speed*.63),.23+age*.81);
                    out.push(s,tail,.70+2.33*age,.63,{.70f,.64f,.53f},
                             .19*ease(roll*.55)*ease(age*6.)*ease((1.-age)*2.2),t*.63+i);
                }
            }
        }
    }
    const bool movingEarth=stock<=Potash&&main!=CompactForklift&&main!=RoughTerrainForklift;
    if(movingEarth&&working>.29&&rain<.21&&s.atmosphere.moisture<.0011&&apparent<1050.&&phase>.155&&phase<.26){
        const double f=(phase-.155)/.105;
        const auto drift=horizontal(s.atmosphere.from+pi);
        tip=tip+drift*(f*s.atmosphere.speed*.8)+vertical*(.14+f*.54);
        out.push(s,tip,.72+1.36*f,.72,{.71f,.65f,.56f},
                 .23*ease(f*6.)*(1.-ease((f-.35)*1.55)),t*.38);
    }
}
} // namespace activity::places
