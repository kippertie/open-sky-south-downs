#include "PoolBirdExhibit.hpp"
#include "WaterActivity.hpp"
#include <cassert>
#include <chrono>
#include <iostream>

using namespace activity::poolbirds;
namespace birds=activity::birds;

namespace {
bool same(const Vertex& a,const Vertex& b){return std::memcmp(&a,&b,sizeof(Vertex))==0;}

double displacement(const Mesh& a,const Mesh& b){
    assert(a.size()==b.size()&&!a.empty());
    double far=0.;
    for(size_t i=0;i<a.size();++i){
        const Axis delta{double(a[i].p.x)-b[i].p.x,double(a[i].p.y)-b[i].p.y,double(a[i].p.z)-b[i].p.z};
        far=std::max(far,delta.length());
    }
    return far;
}

void checkMesh(const Mesh& mesh){
    assert(!mesh.empty()&&mesh.size()%3==0);
    for(auto& a:mesh)for(float n:{a.p.x,a.p.y,a.p.z,a.n.x,a.n.y,a.n.z,a.c.x,a.c.y,a.c.z,a.kind})
        assert(std::isfinite(n));
}

void gallery(){
    for(int type=0;type<swimshow::variantCount;++type){
        Mesh start,before,after;
        assert(swimshow::draw(start,type,872u,0.));
        assert(swimshow::draw(before,type,872u,1.-.00001));
        assert(swimshow::draw(after,type,872u,1.+.00001));
        checkMesh(start);
        assert(displacement(before,after)<.001);
        bool sitsAcrossWater=false;
        for(auto& v:start){
            assert(v.kind!=elements::closePlumeTag());
            assert(std::abs(v.p.x)<1.75&&std::abs(v.p.y)<.70&&v.p.z>-.75&&v.p.z<1.40);
            sitsAcrossWater|=v.p.z<0.;
        }
        assert(sitsAcrossWater);
    }
    Mesh failed;
    assert(!swimshow::draw(failed,-1,0,0.));
    assert(!swimshow::draw(failed,0,0,std::numeric_limits<double>::infinity()));
}

void oscillators(){
    for(int k=0;k<Count;++k)for(uint32_t seed:{0u,1u,46u,80872u,4294967295u}){
        const auto species=Kind(k);
        Dress dress{false,0,1.};
        auto styled=appearanceSeed(species,seed,dress);
        for(unsigned date:{1u,144u,185u,215u,277u,365u}){
            assert(!birds::appearance(modelFor[species],styled,date).young);
            auto young=appearanceSeed(species,seed,{true,-1,.5});
            assert(birds::appearance(modelFor[species],young,date).young);
        }
        const double joint=birds::unit(styled+22u);
        for(double wraps:{-7802309.,-8.,0.,1.,2782361.}){
            double edge=(wraps-joint)/beat[k];
            Mesh before,after;
            swimmer(before,species,seed,2,{},.4,edge-.00001,178,dress,{0,0,1});
            swimmer(after,species,seed,2,{},.4,edge+.00001,178,dress,{0,0,1});
            assert(displacement(before,after)<.0002);
        }
        Mesh huge;
        swimmer(huge,species,seed,2,{},.4,-1.e290,178,dress,{0,0,1});
        checkMesh(huge);
    }
}

void frame(Scene& scene,Axis target,Axis eye){
    auto front=(target-eye).unit(),right=front.cross({0,0,1}).unit();
    scene.cam.eye=activity::water::yn(eye);scene.cam.front=activity::water::yn(front);
    scene.cam.right=activity::water::yn(right);scene.cam.up=activity::water::yn(right.cross(front));
    scene.cam.tanH=.4506f;scene.cam.sun.z=.85f;scene.rig.aspect=1.7;
    scene.atmosphere.ordinal=176;
}

void loadCover(Scene& scene,Axis target,uint32_t cover){
    scene.district=reach::Window{};
    scene.district.data=std::make_shared<reach::Region>();
    int i=int((target.x-reach::west)/600),j=int((target.y-reach::south)/600);
    for(int y=j-1;y<=j+1;++y)for(int x=i-1;x<=i+1;++x){
        if(!reach::valid(x,y))continue;
        auto p=std::make_shared<reach::Page>();
        p->id=y*reach::columns+x;p->x=reach::west+600*x;p->y=reach::south+600*y;
        p->map.resize(reach::texels,cover);
        scene.district.cache[reach::Window::slot(x,y)]=std::move(p);
    }
}
}

int main(int argc,char** argv){
    if(argc!=4)return 2;
    gallery();oscillators();
    activity::Water water,without,broken;
    assert(water.load(argv[1])&&water.size()>1800&&water.poolBirds().size()>150);
    assert(without.load(argv[2])&&without.poolBirds().size()==0);
    Layer invalid;
    assert(!invalid.load(argv[3])&&!invalid.size());
    assert(broken.load(argv[3])&&broken.size()==water.size()&&broken.poolBirds().size()==0);
    const Layer& layer=water.poolBirds();
    unsigned flocks=0,locations=0,totalBirds=0,cycles=0;
    double totalMs=0.,maxMs=0.;
    auto scene=std::make_unique<Scene>();
    uint32_t key;Axis target,camera;double t;
    while(std::cin>>key>>target.x>>target.y>>target.z>>t>>camera.x>>camera.y>>camera.z){
        const Pool* found=nullptr;
        layer.nearby(target.x,target.y,50.,[&](const Pool& p){if(p.key==key)found=&p;});
        assert(found);
        const unsigned cygnets=youngOn(*found,176);
        assert(youngOn(*found,37)==0&&youngOn(*found,350)==0);
        double fastest=0.;
        Axis former[7]{};
        for(int phase=0;phase<=200;++phase){
            double second=(phase/100.-1.)*found->period;
            for(unsigned i=0;i<found->adults+cygnets;++i){
                auto position=member(*found,second,i,cygnets);
                auto d=position.water-target;
                assert(std::hypot(d.x,d.y)<found->major+5.3&&std::abs(d.z)<.09);
                assert(std::abs(position.forward.length()-1.)<1.e-7);
                if(phase)fastest=std::max(fastest,(former[i]-position.water).length()*100./found->period);
                former[i]=position.water;
            }
        }
        assert(fastest<1.25);
        frame(*scene,member(*found,t,0,cygnets).water,camera);
        loadCover(*scene,target,48u);
        bool relatives=true;
        Mesh first,firstWake;
        for(double clock:{t,t+6.,-36891083.4,t,1.e290,t}){
            scene->moving.clear();scene->nearbyGlass.clear();
            auto start=std::chrono::steady_clock::now();
            auto summary=layer.draw(*scene,clock);
            auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            totalMs+=ms;maxMs=std::max(maxMs,ms);++cycles;
            assert(summary.flocks>=1&&summary.flocks<=9&&summary.birds>=found->adults+cygnets&&summary.birds<=37);
            assert(summary.cygnets>=cygnets&&summary.vertices<=66000&&summary.vertices==scene->moving.size()+scene->nearbyGlass.size());
            assert(summary.wakes>=found->adults+cygnets&&summary.wakes<=summary.birds);
            checkMesh(scene->moving);
            if(relatives){
                unsigned relative=0;
                for(auto& v:scene->moving)if(v.kind==elements::closePlumeTag()){
                    assert(std::abs(v.p.x)<36.&&std::abs(v.p.y)<36.&&std::abs(v.p.z)<10.);
                    ++relative;
                }
                assert(relative>(found->species==Swan?2000:420));
            }
            checkMesh(scene->nearbyGlass);
            bool crests=false;
            for(const auto& v:scene->nearbyGlass){
                assert(v.kind==elements::wakeTag()||v.kind==elements::rippleTag());
                assert(v.n.z>=-1e-6f&&v.n.z<=1.f);
                if(v.kind==elements::rippleTag())crests=true;
            }
            assert(crests);
            if(first.empty()){
                firstWake=scene->nearbyGlass;
                first=scene->moving;
                flocks+=summary.flocks;totalBirds+=summary.birds;
            }else if(clock==t){
                assert(firstWake.size()==scene->nearbyGlass.size()&&std::equal(firstWake.begin(),firstWake.end(),scene->nearbyGlass.begin(),same));
                assert(first.size()==scene->moving.size()&&std::equal(first.begin(),first.end(),scene->moving.begin(),same));
            }else{
                assert(first.size()!=scene->moving.size()||!std::equal(first.begin(),first.end(),scene->moving.begin(),same));
            }
        }
        scene->moving.clear();scene->nearbyGlass.clear();scene->hideWater=true;
        assert(layer.draw(*scene,t).birds==0);
        scene->hideWater=false;scene->detailedTraffic=false;
        assert(layer.draw(*scene,t).wakes==0&&scene->moving.size()<first.size());
        scene->detailedTraffic=true;
        scene->moving.clear();scene->nearbyGlass.clear();scene->atmosphere.ordinal=35;
        auto winter=layer.draw(*scene,t);
        assert(winter.birds>=found->adults&&!winter.cygnets);
        scene->moving.clear();scene->nearbyGlass.clear();loadCover(*scene,target,192u);
        auto dry=layer.draw(*scene,t);
        assert(dry.hidden>=found->adults&&!dry.birds&&scene->moving.empty()&&scene->nearbyGlass.empty());
        scene->moving.clear();scene->nearbyGlass.clear();scene->district=reach::Window{};
        assert(!layer.draw(*scene,t).birds&&scene->moving.empty());
        ++locations;
    }
    assert(locations>=8);
    std::cout<<layer.size()<<" water territories, "<<locations<<" flight locations, "<<flocks
        <<" seen flocks, "<<totalBirds<<" seen birds, "<<cycles<<" deterministic clock tests\n";
    std::cout<<"Swimmer CPU pass mean "<<totalMs/cycles<<" ms and max "<<maxMs<<" ms\n";
}
