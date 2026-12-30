// End-to-end checks for the shipped activity format and moving actor output.
#include "WaterActivity.hpp"
#include <cassert>
#include <iostream>
#include <unordered_set>

namespace {
void camera(Scene& scene,Axis p,double side=1.){
    const auto eye=p+Axis{-56.*side,-47.,23.};
    auto front=(p-eye).unit();
    auto right=front.cross({0,0,1}).unit();
    scene.cam.eye=activity::water::yn(eye);
    scene.cam.front=activity::water::yn(front);
    scene.cam.right=activity::water::yn(right);
    scene.cam.up=activity::water::yn(right.cross(front));
    scene.cam.tanH=.53f;
}

using activity::water::Node;
using activity::water::Reach;

void meshValidity(const Mesh& m){
    assert(m.size()%3==0&&!m.empty());
    for(const auto& v:m){
        assert(std::isfinite(v.p.x)&&std::isfinite(v.p.y)&&std::isfinite(v.p.z));
        assert(std::isfinite(v.n.x)&&std::isfinite(v.n.y)&&std::isfinite(v.n.z));
        assert(v.c.x>=0&&v.c.x<1.30f&&v.c.y>=0&&v.c.y<1.30f&&v.c.z>=0&&v.c.z<1.30f);
        const float mat=elements::actorMaterial(v.kind);
        assert(mat==1.f||mat==1.0390625f||mat==1.04296875f||mat==1.046875f||mat==1.02734375f||mat==1.03125f||mat==1.05078125f||mat==1.0546875f||mat==1.06640625f||mat==1.0859375f);
        assert(elements::localActor(v.kind)||v.kind==1.f);
    }
}

void syntheticWetTiles(Scene& scene,Axis p){
    // Give this rig the same classification interface as a streamed wet
    // page to exercise wake geometry without a scene or graphics device.
    scene.district.data=std::make_shared<reach::Region>();
    int u=(int(p.x)-reach::west)/600,v=(int(p.y)-reach::south)/600;
    for(int j=v-1;j<=v+1;++j)for(int i=u-1;i<=u+1;++i){
        if(!reach::valid(i,j))continue;
        auto t=std::make_shared<reach::Page>();
        t->id=j*reach::columns+i;
        t->x=reach::west+600*i;t->y=reach::south+600*j;
        t->map.resize(reach::texels,48u);
        scene.district.cache[reach::Window::slot(i,j)]=std::move(t);
    }
}

bool check(const activity::Water& water,uint32_t id,Axis p,unsigned& kind,size_t& vertices){
    auto scene=std::make_unique<Scene>();
    scene->atmosphere.epoch=0.;
    camera(*scene,p);
    const Reach* route=nullptr;
    const Node* nodes=nullptr;
    std::unordered_set<uint32_t> ids;
    water.nearby(p.x,p.y,[&](const auto& r,const auto* n){
        assert(ids.insert(r.key).second);
        if(r.key==id){route=&r;nodes=n;}
    });
    if(!route)return false;
    auto len=nodes[route->count-1].arc;
    bool reverse=(route->flags&activity::water::Reverse)!=0;
    auto sample=[&](double t){
        double along=activity::water::scheduledArc(*route,len,t);
        assert(along<len);
        return activity::water::at(nodes,route->count,reverse?len-along:along,reverse?-1:1);
    };
    auto a=sample(0.),b=sample(12.);
    assert((a.p-p).length()<.20);
    assert((b.p-a.p).length()>4.&&b.f.length()>.99);
    assert(std::abs(a.p.z-b.p.z)<3.0);
    activity::water::drawReach(*scene,*route,nodes,0.);
    meshValidity(scene->moving);
    auto hull=scene->moving.size();
    syntheticWetTiles(*scene,a.p);
    scene->moving.clear();scene->nearbyGlass.clear();
    activity::water::drawReach(*scene,*route,nodes,0.);
    assert(scene->moving.size()>=hull);
    if(reach::contains(a.p.x,a.p.y)&&std::min(a.arc,len-a.arc)>150.)
        assert(scene->moving.size()==hull&&!scene->nearbyGlass.empty());

    scene->moving.clear();scene->nearbyGlass.clear();
    water.draw(*scene,0.);
    meshValidity(scene->moving);
    auto before=scene->moving;
    auto wash=scene->nearbyGlass;
    for(const auto& v:wash){
        assert(elements::waterMark(v.kind));
        assert(v.n.z>=-1e-6f&&v.n.z<=1.f&&std::isfinite(v.p.x+v.p.y+v.p.z));
    }
    scene->moving.clear();scene->nearbyGlass.clear();
    water.draw(*scene,12.);
    meshValidity(scene->moving);
    assert(scene->moving.size()!=before.size()||
           std::memcmp(scene->moving.data(),before.data(),before.size()*sizeof(Vertex))!=0);
    scene->moving.clear();scene->nearbyGlass.clear();
    water.draw(*scene,-1234.);
    scene->moving.clear();scene->nearbyGlass.clear();
    water.draw(*scene,0.);
    assert(scene->moving.size()==before.size()&&wash.size()==scene->nearbyGlass.size());
    if(!wash.empty())assert(std::memcmp(scene->nearbyGlass.data(),wash.data(),wash.size()*sizeof(Vertex))==0);
    assert(std::memcmp(scene->moving.data(),before.data(),before.size()*sizeof(Vertex))==0);
    scene->moving.clear();scene->nearbyGlass.clear();
    scene->atmosphere.epoch=430.;
    water.draw(*scene,-430.);
    assert(scene->moving.size()==before.size()&&wash.size()==scene->nearbyGlass.size());
    if(!wash.empty())assert(std::memcmp(scene->nearbyGlass.data(),wash.data(),wash.size()*sizeof(Vertex))==0);
    assert(std::memcmp(scene->moving.data(),before.data(),before.size()*sizeof(Vertex))==0);
    if(route->flags&activity::water::Closed){
        auto first=activity::water::at(nodes,route->count,.044,1);
        auto last=activity::water::at(nodes,route->count,len-.044,1);
        assert((first.p-last.p).length()<.10&&first.f.dot(last.f)>.98);
    }
    kind=route->kind;
    vertices=hull;
    return true;
}
}

int main(int argc,char** argv){
    if(argc<2)return 2;
    activity::Water water;
    assert(water.load(argv[1])&&water.size()>600);
    std::cout<<"Loaded "<<water.size()<<" water reaches"<<std::endl;
    if(argc>=3){
        activity::Water missing;
        assert(missing.load(argv[2])&&missing.size()==0);
    }
    if(argc>=4){
        activity::Water broken;
        assert(!broken.load(argv[3])&&broken.size()==0);
    }
    uint32_t id;
    Axis p{};
    unsigned seen=0;
    while(std::cin>>id>>p.x>>p.y>>p.z){
        unsigned kind=0;
        size_t vertices=0;
        assert(check(water,id,p,kind,vertices));
        seen|=1u<<kind;
        std::cout<<"Hull type "<<kind<<": "<<vertices/3<<" triangles, valid movement and seeking"<<std::endl;
    }
    assert(seen==(1u<<activity::water::Count)-1u);
}
