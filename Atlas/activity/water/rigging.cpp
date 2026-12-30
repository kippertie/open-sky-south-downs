// Crew, stroke and dimensional checks for all hulls and installed assignments.
// Optional input is seed, variant number, length, beam and speed on each line.
#define OPEN_SKY_CREW_CHECK
#include "WaterExhibit.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>

namespace {
using namespace activity::water;
using namespace activity::water::craft;
struct Measures {
    unsigned people=0,arms=0,legs=0,longArm=0,longLeg=0,odd=0,strokeMiss=0,strokes=0,bad=0;
    double widthLo=9.,widthHi=0.,arm=0.,leg=0.,low=2.,high=-2.,lowAir=0.,highAir=0.;
    int most[4]={},fewest[4]={99999,99999,99999,99999};
    int hand=0;
    unsigned wall=0,reverse=0,loops=0;
    unsigned long long triangles=0;
} result[variantCount];
int model=0,level=0;
using std::abs;
}
void activity::water::craft::crewCheck(const Vessel& m,const Figure& p,const Body& b,unsigned ordinal){
    auto& x=result[model];
    x.people++;
    double width=b.width*2.+(p.wear==Wear::Racing?.094:p.wear==Wear::Rescue?.126:.110);
    x.widthLo=std::min(x.widthLo,width);x.widthHi=std::max(x.widthHi,width);
    if(width<.387||width>.487||b.head.z-p.hip.z<.498)x.odd++;
    for(double s:{-1.,1.}){
        Axis hip=p.hip+b.left*(s*.092);
        Axis foot=(s>0.?p.leftFoot:p.rightFoot)+Axis{0,0,.061};
        Axis shoulder=b.shoulder(s),grip=s>0.?p.leftGrip:p.rightGrip;
        double ratio=(shoulder-grip).length()/(b.arm+b.fore);
        double step=(hip-foot).length()/(b.thigh+b.shin);
        if(ratio>1.0001)x.longArm++;
        if(step>1.0001)x.longLeg++;
        if(x.arm<ratio){x.arm=ratio;x.hand=int(ordinal)*(s>0.?1:-1);}
        x.leg=std::max(x.leg,step);x.arms++;x.legs++;
    }
}
namespace {
void wetCheck(Variant v,double L,double B,double p){
    auto& x=result[int(v)];
    for(double side:{-1.,1.}){
        auto a=stroke(v,L,B,side,p);
        auto next=stroke(v,L,B,side,p+.001);
        bool right=v==Variant::TouringKayak&&side<0.;
        Axis tip=right?a.otherTip:a.tip,after=right?next.otherTip:next.tip;
        double wet=waterPhase(v,side)+(v==Variant::OpenCanoe&&side>0.?.057:0.);
        Axis drop=bladeLocation(v,L,B,side,wet);
        double crossLimit=v==Variant::Punt?.56*B+.47:v==Variant::SingleScull?2.74:
            v==Variant::RowingSkiff?.487*B+1.335:v==Variant::TouringKayak?1.26:1.10;
        bool fail=(tip-after).length()>.029||drop.z>.0001||std::abs(tip.y)>crossLimit;
        // Both hands, along with the pin on a rowing boat, must lie on
        // their own straight shaft over the whole motion.
        if((a.nearGrip-tip).cross(a.farGrip-tip).length()>1.e-6)fail=true;
        if(spec(v).drive==Drive::Oars&&
            (a.nearGrip-tip).cross(a.collar-tip).length()>1.e-6)fail=true;
        ++x.strokes;
        if(fail&&x.strokeMiss++==0)
            std::cout<<"Blade "<<int(v)<<" "<<side<<" "<<p<<" tip step "<<(tip-after).length()
                     <<" drop "<<drop.z<<" beam "<<tip.y<<" limit "<<crossLimit<<'\n';
    }
}
Mesh m;
void evaluate(int type,unsigned seed,double len,double beam,int poses,bool all){
    model=type;
    auto& x=result[type];
    double ranges[]={1080.,419.,140.,0.};
    watershow::Setting q;
    q.length=len;q.beam=beam;
    q.crosswind=seed&1?3.45:-2.11;
    for(int i=0;i<poses;++i){
        double t=double(i)/poses;
        if(humanPower(spec(Variant(type)).drive))wetCheck(Variant(type),len,beam,t);
        size_t prev=99999;
        for(int j=3;j>=0;j--){
            level=j;
            q.range=ranges[j];
            if(!all&&i%4!=0&&j!=3)continue;
            m.clear();
            unsigned crew=x.people;
            if(!watershow::draw(m,type,seed,t,q)||m.empty()||m.size()%3)x.bad++;
            if(humanPower(spec(Variant(type)).drive)&&crew==x.people)x.wall++;
            int n=int(m.size()/3);
            x.triangles+=n;x.loops++;
            if(m.size()>=prev)x.reverse++;
            prev=m.size();
            x.most[j]=std::max(x.most[j],n);x.fewest[j]=std::min(x.fewest[j],n);
            for(const auto& p:m){
                if(!std::isfinite(p.p.x+p.p.y+p.p.z+p.n.x+p.n.y+p.n.z+p.c.x+p.c.y+p.c.z+p.kind))x.bad++;
                float magnitude=p.n.x*p.n.x+p.n.y*p.n.y+p.n.z*p.n.z;
                if(magnitude<.98f||magnitude>1.02f)x.bad++;
            }
        }
    }
}
}
int main(int argc,char** argv){
    if(argc==2){
        std::ifstream f(argv[1]);
        if(!f)return 2;
        unsigned seed;
        int t;
        double length,beam,speed;
        while(f>>seed>>t>>length>>beam>>speed){
            evaluate(t,seed,length,beam,humanPower(spec(Variant(t)).drive)?48:4,false);
        }
    }
    unsigned findings=0;
    unsigned long long total=0,tri=0,joints=0,wet=0;
    for(int t=0;t<int(variantCount);++t){
        auto &info=spec(Variant(t));
        for(unsigned s=0;s<12;++s)evaluate(t,s==0?751557u:5978379u*s+871733006u,info.length,info.beam,
            humanPower(info.drive)?96:8,true);
        auto& x=result[t];
        std::cout<<t<<" "<<info.key<<" width "<<std::fixed<<std::setprecision(0)<<x.widthLo*1000<<".."<<x.widthHi*1000
                 <<" arm "<<x.longArm<<'/'<<std::setprecision(3)<<x.arm<<" #"<<x.hand<<" leg "<<x.longLeg<<'/'<<x.leg
                 <<" missing "<<x.wall<<" flips "<<x.reverse<<" bad "<<x.bad<<" odd "<<x.odd<<" max";
        for(int j=3;j>=0;j--)std::cout<<" "<<x.most[j];
        std::cout<<'\n';
        findings+=x.bad+x.longArm+x.longLeg+x.odd+x.wall+x.reverse+x.strokeMiss;
        total+=x.loops;tri+=x.triangles;joints+=x.arms+x.legs;wet+=x.strokes;
    }
    std::cout<<total<<" models, "<<tri<<" triangles, "<<joints<<" limbs, "<<wet<<" blade checks, "<<findings<<" findings\n";
    return findings?1:0;
}
