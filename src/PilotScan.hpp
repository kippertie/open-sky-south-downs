#pragma once
// Included inside cockpit::pilot. All postures share one indexed surface.
#include "GripData.hpp"
#include "GripCavity.hpp"
namespace scan {
struct Shape {Vec3 p;float pressure;};
struct Skin {P colour;unsigned uv,detail;float angle;};
inline constexpr int sides=36;
struct Model {

    uint16_t face[faces][3],edge[rim];
    Shape pose[poseCount][count];
    Skin skin[count];
    Model(){
        static_assert(sizeof(encoded)-1==4*((bytes+2)/3));
        std::vector<unsigned char> raw;raw.reserve(bytes);
        uint32_t value=0;int bits=0;
        for(char c:encoded){
            if(!c||c=='=')break;
            value=value*64u+(c>='a'?c-'a'+26:c>='A'?c-'A':c>='0'?c-'0'+52:c=='+'?62:63);
            bits+=6;
            if(bits>=8){bits-=8;raw.push_back((value>>bits)&255);}
        }
        auto q=raw.data();
        auto word=[&](){uint16_t v=q[0]+256u*q[1];q+=2;return v;};
        auto mm=[&](){return int16_t(word())/128.;};
        for(auto& tri:face)for(auto& i:tri)i=word();
        for(auto& i:edge)i=word();
        for(auto& s:skin){
            double x=mm(),y=mm(),z=mm();
            s.uv=unsigned((x+64)*24+.5)+4096*unsigned((y+192.)*11.+.5);
            s.angle=atan2(z/34.5,x/35.5);
            s.detail=unsigned(std::clamp((z+48)*3+.5,0.,255.));
        }
        for(auto& s:skin){
            s.colour=P{double(q[0]),double(q[1]),double(q[2])}*(1./255);
            s.detail+=256*(q[3]>>1)+32768*(q[4]>>1);q+=5;
        }
        for(auto& set:pose){
            for(auto& v:set)v.p=packed({.001*mm(),.001*mm(),.001*mm()});
            for(auto& v:set)v.pressure=(*q++)*(1.f/255.f);
        }
    }
};
inline const Model& model(){static const Model data;return data;}
// Only rebuild the local vertex positions and normals when the control
// shape changes. Rolling the aircraft and moving the stick are rigid.
struct Local {
    P coord[count],normal[count];
    unsigned detail[count];
    double key[9]{-1};
    void update(const Hand& h,const Model& m){
        // Below 0.011 mm of local skin motion per half step. Keep
        // the rigid thigh and wrist transform continuous between steps.
        double pedal=h.rest>0?std::round(std::clamp(h.restRudder,-1.,1.)*512.)/512.:0.;
        double closure=h.curl;
        const double values[]={closure,h.radius,h.fork,h.remote,h.rest,pedal,h.pinch,h.touch,h.seat};
        if(std::equal(key,key+9,values))return;
        std::copy(values,values+9,key);
        double weight[poseCount]{};
        auto bracket=[&](int first,double u,double gain,bool common){
            int lo=int(u);
            double fraction=u-lo;
            weight[common&&!lo?9:first+lo]+=gain*(1-fraction);
            if(fraction>0)weight[first+lo+1]+=gain*fraction;
        };
        bracket(0,4.*(1+pedal),h.rest,false);
        double free=1.-h.rest;
        bracket(26,4.*std::clamp(h.touch,0.,1.),free*h.pinch,false);
        double flex=4.*std::clamp(closure,0.,1.);
        double grip=free*(1.-h.pinch);
        double large=std::clamp((h.radius-.010)/.003,0.,1.);
        double lever=grip*(1-h.fork)*(1-h.remote);
        bracket(9,flex,lever*(1-large),true);
        bracket(13,flex,lever*large,true);
        bracket(17,flex,grip*(1-h.fork)*h.remote,true);
        bracket(21,flex,grip*h.fork,true);
        // Use the supporting hand's own fitted closure through the slide.
        // Until the last quarter turn the ordinary release keys are shared.
        if(h.seat>=0.){
            double load=weight[21];
            weight[21]=0.;
            bracket(31,4.*std::clamp(h.seat,0.,1.),load,false);
        }
        float pressure[count]{};
        std::fill(coord,coord+count,P{});std::fill(normal,normal+count,P{});
        for(int j=0;j<poseCount;j++)if(weight[j]>0){
            for(int i=0;i<count;i++){
                const auto& a=m.pose[j][i];
                coord[i]=coord[i]+point(a.p)*weight[j];
                pressure[i]+=float(weight[j])*a.pressure;
            }
        }
        if(h.touch>1.){
            // Continue the baked closing displacement only on the smaller
            // encoder. Recompute normals from its new creases, as on the DV.
            double extra=free*h.pinch*(h.touch-1.);
            for(int i=0;i<count;i++){
                coord[i]=coord[i]+(point(m.pose[30][i].p)-point(m.pose[26][i].p))*extra;
            }
        }
        for(auto& tri:m.face){
            auto a=tri[0],b=tri[1],c=tri[2];
            P cross=(coord[b]-coord[a]).cross(coord[c]-coord[a]);
            for(auto j:tri)normal[j]=normal[j]+cross;
        }
        for(int i=0;i<count;i++){
            normal[i]=normal[i].unit();
            if(normal[i].length()<.5)normal[i]=Z;
            detail[i]=m.skin[i].detail+(unsigned(std::clamp(pressure[i],0.f,1.f)*3+.5f)<<22);
        }
    }
};
}
struct Scratch {
    Part limbs{"Pilot arms and hands",fixed,{},{}};
    scan::Local cache[2];
    Vertex vertices[scan::count];
};
inline Scratch& standaloneScratch(){
    thread_local Scratch work;
    return work;
}
inline void fingers(Part& m,const Hand& h,const Arm& arm,const Lighting* lighting,Scratch& work=standaloneScratch(),
                    HandRanges* ranges=nullptr){
    using namespace scan;
    const auto& data=model();
    bool mirror=h.thumb.cross(h.fwd).dot(h.dorsal)<0;
    auto& handVertices=work.vertices;
    Local& local=work.cache[mirror];local.update(h,data);
    const double contact=h.remote*blend((h.curl-.55)/.45)/255.;
    auto rotate=[&](P q){return h.thumb*q.x+h.fwd*q.y+h.dorsal*q.z;};
    // Manus spans the wrist. Attach its proximal forearm to the elbow.
    // Transport the radial axis through wrist flexion without twisting it.
    P wrist=arm.wrist,elbow=arm.elbow,forearm=wrist-elbow;
    P direction=forearm.unit(),proximal=(elbow-arm.shoulder).unit();
    auto transport=[&](P axis){
        return (h.thumb-(h.fwd+axis)*(axis.dot(h.thumb)/std::max(.001,1.+axis.dot(h.fwd)))).unit();
    };
    for(int i=0;i<count;i++){
        const auto& s=data.skin[i];
        P pt=arm.wrist+rotate(local.coord[i]),n=rotate(local.normal[i]);
        P q=local.coord[i];
        if(q.y<0){
            // Blend over a longer length at large wrist angles, such as the
            // forward vent. The radial cross sections follow the local tangent.
            double u=std::min(1.,-q.y/.132);
            double t=1.-(1.-u)*(1.-u)*(1.-u);
            P axis=mix(h.fwd,direction,t).unit();
            P right=transport(axis),back=right.cross(axis)*(mirror?-1.:1.);
            double backset=(1.-u)*(1.-u);
            // The forearm runs straight to the supported wrist. Confine
            // neutral flexion to the carpus instead of bowing both bones.
            if(h.rest>0.){
                const double v=std::min(1.,-q.y/.143);
                const double tail=1.-v;
                const double carpus=std::max(0.,1.+q.y/.036);
                backset+=h.rest*(.62*tail*tail*tail+.38*carpus*carpus*carpus-backset);
                double slope=.62*tail*tail*(1.-4.*v)+.38*carpus*carpus*(4.*carpus-3.);
                axis=mix(axis,mix(direction,h.fwd,slope).unit(),h.rest).unit();
                right=transport(axis);back=right.cross(axis)*(mirror?-1.:1.);
            }
            P centre=wrist+mix(direction,h.fwd,backset)*q.y;
            pt=centre+right*q.x+back*q.z;
            auto nn=local.normal[i];
            n=right*nn.x+axis*nn.y+back*nn.z;
            double press=h.pinch*blend((-pt.z-.275)/.048)*blend((pt.z+.447)/.037);
            double excess=std::max(0.,-.245-pt.x);
            pt.x+=press*excess*excess/(excess+.004);
        }
        auto& w=handVertices[i];
        w=Part::solid(pt,s.colour*(1.-contact*gripCavity[i]),n);
        if(lighting){
            w.kind=3.125f;
            w.n={float(s.uv),float(local.detail[i]),storeNormal(lighting->world.vector(n))};
        }
    }
    auto tri=[&](Vertex a,Vertex b,Vertex c){
        if(mirror)m.tri(a,c,b);else m.tri(a,b,c);
    };
    if(ranges&&ranges->used<2){
        ranges->spans[ranges->used++]={m.mesh.size(),count,mirror};
        m.mesh.insert(m.mesh.end(),handVertices,handVertices+count);
    }else{
        for(auto& f:data.face)tri(handVertices[f[0]],handVertices[f[1]],handVertices[f[2]]);
    }
    auto fore=[&](double t){return elbow+forearm*t;};
    auto up=[&](double t){return mix(arm.shoulder,elbow,t);};
    Section armSkin[]={
        {wrist-direction*.184,.0345,.0355,1.},
        {fore(.24),.039,.042,.94},
        {fore(.16)-proximal*.003,.039,.040,.92},
        {fore(.105)-proximal*.008,.037,.038,.91},
        {elbow+(direction-proximal)*.015,.036,.037,.89},
        {up(.90)+direction*.008,.037,.038,.88},
        {up(.84)+direction*.002,.040,.041,.87},
        {up(.72),.044,.046,.89},
        {up(.62),.044,.046,.75},{up(.56),.043,.045,.53}};
    // Round the transition from brachioradialis to the bent elbow at
    // rest without changing the rim, sleeve attachment or control grips.
    if(h.rest>0){
        for(int r:{1,2,3,4,5}){
            auto& b=armSkin[r];
            auto& a=armSkin[r-1];auto& c=armSkin[r+1];
            const double t=.48*h.rest;
            b.p=mix(b.p,(a.p+c.p)*.5,t);
            b.width+=t*(.5*(a.width+c.width)-b.width);
            b.depth+=t*(.5*(a.depth+c.depth)-b.depth);
        }
    }
    constexpr int rings=sizeof(armSkin)/sizeof(Section);
    Vertex last[rim+1],next[sides+1];
    double phase[rim+1]{};
    auto dermis=[&](P pt,P n,P tint,double u,double t){
        if(!lighting)return Part::solid(pt,tint,n);
        auto w=Part::tex(pt,skinMap.x+2.+u*216.,skinMap.y+skinMap.h*(.02+.96*t),tint*1.084);
        w.n.z=storeNormal(lighting->world.vector(n));w.kind=3.0625f;return w;
    };
    // Join the proximal Manus ring to the elbow.
    // Reuse the exact cut points and normals. No doubled cuff or joint.
    double start=data.skin[data.edge[0]].angle;
    for(int i=0;i<=rim;i++){
        int k=data.edge[i%rim];
        double t=(start-data.skin[k].angle)/(2*pi);
        if(t<0)t+=1;
        if(i==rim)t=1.;
        phase[i]=t;
        auto v=handVertices[k];
        P q=local.normal[k],right=transport(direction);
        P n=right*q.x+direction*q.y+right.cross(direction)*(mirror?-1.:1.)*q.z;
        last[i]=dermis(point(v.p),n,point(v.c),0,t);
    }
    double distance=0;
    P across=transport(direction);
    for(int r=1;r<rings;r++){
        auto a=armSkin[r-1],b=armSkin[r],c=armSkin[std::min(rings-1,r+1)];
        P axis=(a.p-c.p).unit();
        across=(across-axis*axis.dot(across)).unit();
        P back=across.cross(axis)*(mirror?-1.:1.);
        distance+=(b.p-a.p).length();
        double spacing=(c.p-a.p).length();
        for(int i=0;i<=sides;i++){
            double t=double(i)/sides,angle=start-2*pi*t;
            double x=cos(angle),z=sin(angle);
            double nx=x*b.width/b.depth;
            double dx=x*(c.depth-a.depth)/spacing;
            double dz=z*(c.width-a.width)/spacing;
            P n=(across*nx+back*z+axis*(nx*dx+z*dz)).unit();
            P p=b.p+across*(x*b.depth)+back*(z*b.width);
            // The fleshy outer forearm can rest against the port map
            // pocket on high reaches. Leave the wrist and elbow centres alone.
            double press=h.pinch*blend((-p.z-.275)/.048)*blend((p.z+.447)/.037);
            double excess=std::max(0.,-.245-p.x);
            p.x+=press*excess*excess/(excess+.004);
            next[i]=dermis(p,n,P{.703,.483,.383}*b.tone,distance,t);
        }
        int prev=r==1?rim:sides;
        for(int i=0,j=0;i<prev||j<sides;){
            if(j==sides||(i<prev&&(r==1?phase[i+1]:double(i+1)/sides)<=double(j+1)/sides)){
                tri(last[i+1],last[i],next[j]);i++;
            }else{
                tri(last[i],next[j],next[j+1]);j++;
            }
        }
        std::copy(next,next+sides+1,last);
    }
}
