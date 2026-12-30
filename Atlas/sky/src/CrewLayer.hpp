#pragma once
#include "CrewPose.hpp"
#include "CrewTailor.hpp"
namespace launchview {
inline void handset(Crew& c,const Pose& p,bool full){
    auto a=c.a;
    auto f=transmitter(p);
    a.basis.o=c.a.basis.at(f.o);
    a.basis.r=c.a.basis.rotate(f.r);
    a.basis.f=c.a.basis.rotate(f.f);
    a.basis.u=c.a.basis.rotate(f.u);
    V q{};
    constexpr Paint dark{32,35,38},satin{49,51,54},slot{19,20,21},grey{82,84,83};
    // Moulded case. Loudspeaker faces the caller. The whip clears the
    // cheek through the whole motion, even while the head is turning.
    a.box(q+V{-.021,-.017,-.064},q+V{.021,.016,.066},dark);
    for(double s:{-1.,1.}){
        V v=q+V{s*.021,0.,0.};
        a.box(v+V{-.004,-.011,-.061},v+V{.004,.011,.064},satin);
        for(double k:{-1.,1.}){
            V b=v+V{0.,k*.011,-.061};
            a.beam(b,b+V{0.,0.,.125},.004,.004,satin,6,true);
        }
    }
    auto tip=q+V{.016,.006,.066};
    a.beam(tip,tip+V{.001,0.,.018},.0064,.005,dark,8,true);
    a.beam(tip+V{.001,0.,.018},tip+V{.018,.002,.153},.004,.0028,dark,8,true);
    if(!full)return;
    for(double u:{-.015,.001}){
        auto v=q+V{u,-.001,.066};
        a.beam(v,v+V{0.,0.,.013},.0067,.0074,satin,9,true);
        a.beam(v+V{0.,0.,.013},v+V{0.,0.,.014},.005,.005,slot,9,true);
    }
    a.box(q+V{-.026,-.011,.013},q+V{-.024,.009,.042},grey);
    a.box(q+V{-.014,-.018,.036},q+V{.014,-.017,.046},p.transmitting>.8?Paint{102,141,112}:Paint{76,91,82});
    for(int j=0;j<5;++j){
        V b=q+V{-.017,-.018,.013+.004*j};
        a.beam(b,b+V{.034,0,0},.0012,.0012,slot,4);
    }
    for(double u:{-.013,.0,.013})for(int i=0;i<4;i++){
        V b=q+V{u,-.019,-.041+i*.009};
        a.box(b-V{.004,.0005,.002},b+V{.004,.002,.002},grey);
    }
}
inline void hands(Crew& c,const Pose& p,int j,bool full,double support){
    const Limb& l=p.arm[j];double side=j?1.:-1.;
    V axis=(l.end-l.joint).unit();
    if(p.radio&&j==1){
        handset(c,p,full);
        c.fingers(l.end,l.along,l.palm,1.,1.,Crew::Hold::Radio,axis);
    }else{
        double curl=p.curl*(1.-support)-support;
        auto hold=p.radio?Crew::Hold::Flat:curl<0.?Crew::Hold::Support:Crew::Hold::Rest;
        c.fingers(l.end,l.along,l.palm,side,c.style%5==2?.896:.97,hold,axis,curl);
    }
}
// The low-detail set keeps the same colours, pose and hand props. It is
// cheap enough for the other queues at the far end of the launch line.
inline void distant(Crew c,const Pose& p,Clothes kit){
    auto& a=c.a;
    a.beam(p.hip-V{0.,0.,.052},p.chest,.158,.183,kit.fleece,8,true);
    a.beam(p.chest,p.head,.087,.091,c.complexion(),7,true);
    a.beam(p.head,p.head+V{0.,0.,.11},.095,.069,kit.style==0||kit.style==16?
           Paint{141,143,129}:kit.style%5==1?Paint{123,121,112}:Paint{58,46,38},7,true);
    a.beam(p.head+V{-.067,.083,.016},p.head+V{.067,.083,.016},.021,.021,ink,4);
    for(int j=0;j<2;j++){
        const auto& l=p.leg[j];const auto& h=p.arm[j];
        a.beam(l.root,l.joint,.094,.074,kit.jeans,6);
        a.beam(l.joint,l.end,.073,.058,kit.jeans,6);
        a.beam(l.end-V{0,.051,.021},l.end+V{0,.18,-.035},.059,.046,Crew::boot,6,true);
        // Circumscribe the six-sided tube less generously on raised
        // arms. The tilted section projects diagonally across the body.
        const double cap=kit.capRadius(),elbow=std::min(.060,cap);
        const double lift=ease(.12,.23,std::abs(h.joint.x-h.root.x));
        a.beam(h.root,h.joint,cap+.007-lift*(kit.fitted()?.011:.006),elbow,kit.fleece,6,true);
        a.beam(h.joint,h.end,elbow,.041,kit.fleece,6,true);
        a.beam(h.end,h.end+h.along.unit()*.128,.035,.032,c.complexion(),5,true);
    }
    if(p.radio)handset(c,p,false);
}
struct HeadSpan {size_t begin=0,end=0;};
inline HeadSpan uniform(Crew c,const Pose& p,Clothes kit,bool detailed,int held=-1,double contact=0.){
    HeadSpan face;
    Tailor t{c,kit,detailed};
    t.jacket(p);
    face.begin=c.a.m.size();
    c.head(p.chest,p.neck,p.head,p.turn,p.tilt);
    face.end=c.a.m.size();
    for(int j=0;j<2;j++){
        t.jeans(p.leg[j],j?1:-1);
        t.sleeve(p.arm[j],j?1:-1);
        hands(c,p,j,detailed,j==held?contact:0.);
    }
    return face;
}
}
