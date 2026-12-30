#pragma once
#include "PlacesGeometry.hpp"

namespace activity::places {
inline void treatment(Scene& s,const Site& r,V base,double apparent){
    if(!(r.flags&8)||apparent>4900.)return;
    const V route{r.offsetX,r.offsetY,0.};
    const double length=route.length(),z=r.auxB;
    if(length<5.||z<3.)return;
    const double width=std::clamp(double(r.width)*.65,1.1,1.93);
    const Colour jacket=r.kind==Process?Colour{139,139,132}:Colour{153,166,166};
    const Colour lag{183,182,168};
    Shape a{s.moving,Frame{base,bearing(route)},light(s)};
    if(length>17.){
        // Near-stack silencer and housing. The mapped boiler hall is
        // downstream of this support, along the recorded offset.
        a.box({-width*1.57,length*.17,0.},{width*1.57,length*.30,z-1.04},jacket,false);
        a.box({-width*1.69,length*.165,z-1.07},{width*1.69,length*.305,z-.80},
              tone(jacket,.81),false);
    }
    const V lower{0,.12,z-.98},knee{0,length*.23,z},top{0,length*.68,z};
    const V landing{0,length,z+.41};
    a.beam(lower,knee,width,width,lag,apparent<900.?12:7,true);
    a.beam(knee,top,width,width,lag,apparent<900.?12:7,true);
    a.beam(top,landing,width,width,lag,apparent<900.?12:7,true);
    if(apparent<1800.){
        auto flange=[&](V p,V axis,double size){
            a.beam(p-axis*.085,p+axis*.085,size,size,metal,10);
        };
        flange(knee,{0,1,0},1.10*width);
        flange(top,{0,1,0},1.10*width);
        const int runs=std::clamp(int(length/12.),1,5);
        for(int i=1;i<=runs;++i){
            const double y=(i-.15)*length/(runs+1.);
            for(double side:{-1.,1.}){
                const double x=side*width*1.34;
                const auto foot=a.at(x,y,0.);
                a.beam({x,y,floor(s,foot.x,foot.y)-base.z-.16},{x,y,z-.87},.11,.10,metal,5);
                a.beam({x,y,z*.32},{-x,y,z*.64},.057,.057,metal,5);
            }
            a.beam({-width*1.44,y,z-.91},{width*1.44,y,z-.91},.13,.13,metal,5);
        }
    }
}
inline void stack(Scene& s,const Site& r,V base,double apparent){
    treatment(s,r,base,apparent);
    if(r.flags&1)return; // top already drawn at the verified height
    const bool tower=(r.flags&2)!=0;
    const int sides=apparent<750.?24:apparent<2500.?16:10;
    const bool silver=r.kind==Vapour&&r.length<=100;
    const Colour coat=tower?Colour{160,154,139}:silver?Colour{176,184,181}:Colour{165,155,141};
    const Colour rim=tower?Colour{140,139,134}:Colour{124,129,125};
    Shape a{s.moving,Frame{base},light(s)};
    if(tower){
        // The broad flare at grade, narrow waist, open rim and angled
        // columns make the natural-draught tower recognisable at a glance.
        constexpr double radii[]={1.,.887,.789,.696,.614,.560,.537,.539,.562};
        const double band=.073*r.length;
        for(int i=0;i<8;++i){
            double lower=band+(r.length-band)*i/8.,upper=band+(r.length-band)*(i+1)/8.;
            a.beam({0,0,lower},{0,0,upper},r.width*radii[i],r.width*radii[i+1],
                   tone(coat,i<3?.93+.020*i:1.),sides);
        }
        a.beam({0,0,r.length-.58},{0,0,r.length+.11},r.width*.574,r.width*.574,rim,sides);
        a.beam({0,0,r.length-.63},{0,0,r.length-.59},r.width*.532,r.width*.532,
               {99,97,92},sides,true);
        for(int i=0;i<sides;++i){
            double u=i*2.*pi/sides,v=u+.43*2.*pi/sides,w=u-.43*2.*pi/sides;
            V p{std::cos(u)*r.width,std::sin(u)*r.width,band+.20};
            for(double t:{v,w}){
                V q{std::cos(t)*.95*r.width,std::sin(t)*.95*r.width,0.};
                q.z=floor(s,base.x+q.x,base.y+q.y)-base.z-.18;
                a.beam(q,p,.52,.57,rim,4);
            }
        }
        return;
    }
    const double h=r.length,w=r.width,tip=w*(r.kind==Process?.78:.92);
    auto z=[&](double v){return vertical*v;};
    a.beam(z(-.48),z(.95*h),w*1.06,tip,coat,sides);
    a.beam(z(.95*h),z(h-.32),tip,tip,rim,sides);
    a.beam(z(h-.32),z(h),tip*1.07,tip*1.07,coat,sides);
    a.beam(z(h-.34),z(h-.32),tip*.88,tip*.88,{57,61,58},sides,true);
    if(apparent<1800.&&h>40.){
        const double band=h*.014;
        a.beam(z(.77*h),z(.77*h+band),tip*1.072,tip*1.072,tone(rim,.87),sides);
        a.beam(z(.89*h),z(.89*h+band*.7),tip*1.10,tip*1.10,rim,sides);
    }
    if(apparent<490.){
        auto left=V{-w*.105,w*1.035,0.},right=V{w*.105,w*1.035,0.};
        for(auto p:{left,right})a.beam(p,p+z(.91*h),.034,.034,metal,4);
        for(double q=1.;q<.91*h;q+=.37)a.beam(left+z(q),right+z(q),.026,.026,metal,3);
    }
}
struct Puffs {
    std::array<plumes::Puff,84> parcels{};
    size_t count=0;
    void push(const Scene& s,V p,double radius,double stretch,Colour col,double alpha,double seed){
        if(count==parcels.size()||alpha<=.003)return;
        const V d=p-vector(s.cam.eye);
        const double z=d.dot(vector(s.cam.front)),x=d.dot(vector(s.cam.right)),y=d.dot(vector(s.cam.up));
        const double tanV=s.cam.tanH/std::max(.5,s.rig.aspect);
        if(z<1.41*radius||std::abs(x)>z*s.cam.tanH+radius||std::abs(y)>z*tanV+radius*stretch)return;
        alpha*=ease((z/radius-1.41)*.59);
        auto f=[](double v){return float(v);};
        parcels[count++]={f(x),f(y),f(z),f(radius),col.x,col.y,col.z,f(alpha),f(seed),f(stretch)};
    }
    void finish(Scene& s)const{
        if(!count)return;
        auto& out=s.hints;
        // Existing field wisps are sorted far-first. Preserve at least
        // twelve of their closest parcels when both layers are crowded.
        const int drop=std::max(0,out.count+int(count)-plumes::Field::capacity);
        if(drop>0){
            std::move(out.p+drop,out.p+out.count,out.p);
            out.count-=drop;
        }
        const int n=std::min(int(count),plumes::Field::capacity-out.count);
        std::copy_n(parcels.data(),n,out.p+out.count);
        out.count+=n;
        std::sort(out.p,out.p+out.count,[](const auto& a,const auto& b){return a.z>b.z;});
    }
};
inline void vapour(const Scene& s,const Site& r,V base,const Clock& time,double apparent,Puffs& out){
    if(r.auxA<=0.f||apparent>10300.||s.cam.sun.z<-.03f)return;
    const Weather& w=s.atmosphere;
    const double temperature=w.airTemperature(base.z+r.length,time.seconds-w.epoch);
    const bool broad=(r.flags&2)!=0,process=r.kind==Process;
    const double cool=ease((21.-temperature)/17.);
    const double moist=ease((w.moisture+.00082)*720.);
    const double daylight=ease((s.cam.sun.z+.03)*5.);
    const double falloff=ease((10400.-apparent)/4800.);
    const double phase=unit(r.seed+944u)*73.6;
    // Cooling and condenser plumes depend on ambient temperature. Each
    // stack has a rolling output variation and stable birth phases.
    const double feed=.69+.31*ease(.51+.43*std::sin((time.seconds+phase)*.0011)+
                                      .21*std::sin(time.seconds*.00037+phase));
    const double active=process?.57+.39*cool:.36+.47*cool+.20*moist;
    if(broad&&(.49+.49*std::sin(time.seconds*.00064+phase))<.12+.12*(1.-cool))return;
    const double fade=feed*daylight*falloff*r.auxA*active;
    const double spin=std::sin(phase)*.091;
    const V wind=horizontal(w.from+pi+spin),cross=V{-wind.y,wind.x,0.};
    const double speed=std::clamp(w.speed,0.,27.);
    const double lifetime=broad?86.+29.*cool:(process?66.:54.)+21.*cool;
    const double radius0=broad?.51*r.width:std::max(1.27,r.width*.65);
    const double expand=broad?68.+24.*cool:23.+11.*cool;
    const double rise=broad?133.:process?112.:151.;
    const V start=base+vertical*(r.length+.27*radius0);
    const int samples=broad?9:apparent<4800.?18:12;
    const auto puff=[&](double u,int i){
        const double age=u*lifetime;
        const double birth=time.seconds-age;
        const double p=phase+cycle(birth*.61+phase,2.*pi);
        const double wake=age*speed*(.24+.43*u);
        const double billow=(broad?14.:3.)+(broad?35.:22.)*u;
        const double sway=billow*(.66*std::sin(.105*age+p)+.34*std::cos(.197*age-p));
        const double high=rise*(1.-std::exp(-1.71*u))+.17*billow*std::cos(.09*age+p);
        // Smaller openings entrain air immediately. Cooling-tower
        // billows roll out on a broad condensation front.
        const double r0=radius0+expand*(.51*u+1.23*u*u)+.115*billow*std::cos(.103*age+p);
        const double opening=broad?.82+.18*ease(u*7.):.63+.37*ease(u*18.);
        const double dilution=std::exp(-u*(process?.54:.31));
        const double alpha=std::min(.86,(broad?.92:process?.69:.89)*fade*opening*
            dilution*ease((1.-u)*(process?1.52:1.69)));
        const double shade=(broad?.83:process?.56:.77)+.17*cool+.024*std::sin(p)+.065*u;
        const Colour c{float(shade+.026),float(shade+.036),float(shade+.045)};
        const V pos=start+wind*wake+cross*(sway*ease(u*6.))+vertical*high;
        out.push(s,pos,std::max(radius0*.84,r0),broad?1.02:.99+.47*(1.-u),c,alpha,p+.09*i);
    };
    puff(.001,0);
    if(!broad&&apparent<5500.){
        // Persistent condensation in the first metres keeps the thread
        // connected to the cap as the larger parcels form and part.
        const double soft=std::min(.76,fade*(process?.77:1.29));
        const double hue=(process?.61:.84)+.106*cool;
        const Colour core{float(hue),float(hue+.013),float(hue+.025)};
        for(int i=0;i<6;++i){
            const double k=.18+i*.454;
            const double curl=.27*std::sin(time.seconds*2.3+i*.77+phase);
            const V pos=base+vertical*(r.length+3.91*k+radius0*.17+curl)+
                wind*(speed*(.19*k+.082*k*k))+cross*(.15*k*std::sin(phase+i*.43));
            out.push(s,pos,radius0*(.68+.26*k),1.52-.16*k,core,soft*(1.-.087*i),
                     phase+cycle(time.seconds*.91,2.*pi)+i*.83);
        }
    }
    for(int i=0;i<samples;++i){
        const double u=cycle((time.seconds+phase)/lifetime+double(i)/samples,1.);
        puff(u,i);
    }
}
} // namespace activity::places
