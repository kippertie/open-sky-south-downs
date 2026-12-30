// Exercise every fleet material and opacity bit, then fit a deterministic
// sample on a sloped parking court, in both orientations and all categories.
#include "Coachwork.hpp"
#include "StaticMesh.hpp"
#include <set>
#include <iostream>
#include <stdexcept>

static void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main(){
    namespace el=elements;
    namespace cars=groundfleet::cars;
    using namespace groundfleet;
    check(!el::fadingActor(1.75f)&&!el::fadingActor(1.875f),"surface collision");
    check(el::actorCoverage(1.75f)==1&&el::actorCoverage(1.0625f)==1,"non-fade changed");
    int samples=0;
    for(bool relative:{false,true})for(int i=0;i<32;++i)for(unsigned k=1;k<=255;k++){
        float m=1.f+i/256.f;
        float code=el::fadeActor(m,relative,k);
        check(el::actorMaterial(code)==m&&el::localActor(code)==relative,"pack material");
        check(std::abs(el::actorCoverage(code)-float(k)/255.f)<.000001f,"opacity error");
        ++samples;
    }
    auto plane=[](double x,double y){return .055*x-.032*y+3.25;};
    Mesh on;
    std::set<int> seen;
    int batches=0,tyres=0;
    double peak=0.,highest=0.;
    for(int kind=0;kind<3;kind++)for(int i=0;i<3500;i++){
        V p{i*.195-274.,(i%11)*7.41,0.};
        double a=i*.3297;
        V f{std::sin(a),std::cos(a),0.};
        auto b=coachwork::choose(p,kind,i%8);
        auto& shape=b.profile();
        check(b.id==coachwork::choose(p,kind,i%8).id,"unstable car");
        check(shape.length<=4.755&&shape.width<=1.886,"too large for bay");
        check(!shape.has(cars::Open|cars::Board|cars::Bike|cars::Spare),"external load");
        if(kind==2)check(shape.family==county::flow::Van,"not a van");
        if(!seen.insert(int(&shape-cars::menu)).second)continue;
        for(int level:{0,1,2}){
            on.clear();coachwork::park(on,p,f,b,1.,plane,level);++batches;
            check(!on.empty()&&on.size()%3==0,"empty geometry");
            double z[4]={10.,10.,10.,10.};
            for(auto v:on){
                StaticVertex a=StaticVertex::encode(v);
                check(a.kind==9&&float(a.normal>>16)*(1.f/256.f)==v.kind,"static material mismatch");
                if(el::carGlass(v.kind)){
                    check(a.b>=65u&&a.b<128u,"occupied parked car");
                    check(std::abs(a.r/127.5-v.c.x)<.004&&std::abs(a.g/127.5-v.c.y)<.004
                          &&std::abs(a.b/127.5-v.c.z)<.004,"static cabin coordinates");
                }
                auto n=[](double u){return 2.*u/65535.-1.;};
                double error=std::max({std::abs(n(a.u)-v.n.x),std::abs(n(a.v)-v.n.y),std::abs(n(a.normal&65535u)-v.n.z)});
                check(error<.000025,"packed normal mismatch");
                double d=v.p.z-plane(v.p.x,v.p.y);
                V diff=V{v.p.x,v.p.y,v.p.z}-p;
                int j=(diff.dot(f)>0?2:0)+(diff.x*f.y<diff.y*f.x);
                z[j]=std::min(z[j],d);
                peak=std::max(peak,std::abs(diff.dot(f)));
            }
            for(double gap:z){
                check(gap>-.012&&gap<.028,"tyre clearance");
                highest=std::max(highest,gap);++tyres;
            }
        }
    }
    check(seen.size()>=20&&peak<2.46,"variance or bay envelope");
    for(auto& a:cars::menu){
        const auto& mesh=road::stock().body[a.family][int(&a-cars::menu)-cars::first(a.family)][2];
        Mesh faded;
        Placement object{{},{1.,0.,0.},{0.,1.,0.},{0.,0.,1.},.237};
        object.add(faded,mesh,cars::finish(a,45,0));
        check(faded.size()==mesh.size(),"faded vertices");
        for(size_t i=0;i<mesh.size();i++){
            check(faded[i].p.z==mesh[i].p.z,"compressed body");
            check(el::actorMaterial(faded[i].kind)==mesh[i].kind,"altered material");
            if(el::carGlass(mesh[i].kind))
                check(faded[i].c.z>.006&&faded[i].c.z<.5,"empty moving car");
        }
    }
    std::cout<<samples<<" tags, "<<seen.size()<<" parking profiles, "<<batches<<" meshes, "<<tyres
             <<" wheel checks, maximum ground gap "<<highest*1000.<<" mm, maximum bay half-length "<<peak<<" m\n";
}
