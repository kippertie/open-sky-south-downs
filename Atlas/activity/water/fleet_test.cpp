// End-to-end optional fleet and camera check through the production actor pass.
#include "WaterActivity.hpp"
#include <array>
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <unordered_map>

using namespace activity::water;

namespace {
void frame(Scene& scene,Axis target,Axis eye){
    auto ahead=(target-eye).unit();
    auto right=ahead.cross({0,0,1}).unit();
    scene.cam.eye=yn(eye);scene.cam.front=yn(ahead);scene.cam.right=yn(right);
    scene.cam.up=yn(right.cross(ahead));scene.cam.tanH=.4506f;scene.cam.sun.z=.72f;
    scene.atmosphere.speed=6.7;scene.atmosphere.from=250.*M_PI/180.;
}

void wet(Scene& s,Axis target){
    s.district.data=std::make_shared<reach::Region>();
    int i=int((target.x-reach::west)/600),j=int((target.y-reach::south)/600);
    for(int y=j-1;y<=j+1;++y)for(int x=i-1;x<=i+1;++x){
        if(!reach::valid(x,y))continue;
        auto p=std::make_shared<reach::Page>();
        p->id=y*reach::columns+x;p->x=reach::west+600*x;p->y=reach::south+600*y;
        p->map.resize(reach::texels,48u);
        s.district.cache[reach::Window::slot(x,y)]=std::move(p);
    }
}

bool same(const Vertex& a,const Vertex& b){return std::memcmp(&a,&b,sizeof(Vertex))==0;}

void checkMesh(const Mesh& m){
    assert(!m.empty()&&m.size()%3==0);
    for(const auto& a:m){
        for(float v:{a.p.x,a.p.y,a.p.z,a.n.x,a.n.y,a.n.z,a.c.x,a.c.y,a.c.z,a.kind})assert(std::isfinite(v));
        assert(a.c.x>=0&&a.c.y>=0&&a.c.z>=0&&a.c.x<1.3f&&a.c.y<1.3f&&a.c.z<1.3f);
    }
}

std::unordered_map<uint32_t,Assignment> table(const std::string& root){
    std::ifstream f(root+activity::Water::fleetName,std::ios::binary);
    FleetHeader head{};f.read(reinterpret_cast<char*>(&head),sizeof(head));
    assert(f&&head.count>500&&head.count<2000&&head.routes>1800);
    std::unordered_map<uint32_t,Assignment> result;
    for(uint32_t i=0;i<head.count;++i){
        Assignment row{};f.read(reinterpret_cast<char*>(&row),sizeof(row));
        assert(f&&result.emplace(row.key,row).second);
    }
    return result;
}

bool contains(const Mesh& frame,const Mesh& subject){
    return std::search(frame.begin(),frame.end(),subject.begin(),subject.end(),same)!=frame.end();
}
}

int main(int argc,char** argv){
    if(argc<3||argc>4)return 2;
    activity::Water base,enhanced;
    assert(base.load(argv[1])&&base.fleetSize()==0);
    auto assignments=table(argv[2]);
    assert(enhanced.load(argv[2])&&enhanced.size()==base.size()&&enhanced.fleetSize()==assignments.size());
    if(argc==4){
        activity::Water damaged;
        assert(damaged.load(argv[3])&&damaged.size()==base.size()&&damaged.fleetSize()==0);
    }
    std::array<unsigned,variantCount> counts{};
    auto scene=std::make_unique<Scene>();
    unsigned shots=0;
    double maxFrameMillis=0,meanFrameMillis=0;
    std::cout<<"Loaded optional fleet with "<<assignments.size()<<" assignments and "<<base.size()<<" routes\n";
    uint32_t key;unsigned model;double clock,next;Axis p,eye;
    while(std::cin>>key>>model>>clock>>next>>p.x>>p.y>>p.z>>eye.x>>eye.y>>eye.z){
        assert(model>=Count&&model<variantCount);
        ++counts[model];
        const auto& assignment=assignments.at(key);
        assert(assignment.variant==model);
        const Reach* r=nullptr;
        const Node* path=nullptr;
        enhanced.nearby(p.x,p.y,[&](const auto& route,const auto* nodes){
            if(route.key==key){r=&route;path=nodes;}
        });
        assert(r&&path&&accepts(*r,assignment));
        Reach motion=*r;
        motion.speed=assignment.speed;
        auto distance=path[r->count-1].arc;
        double first=scheduledArc(motion,distance,clock),last=scheduledArc(motion,distance,next);
        assert(first<distance&&last<distance);
        int sign=motion.flags&Reverse?-1:1;
        const auto a=at(path,r->count,sign<0?distance-first:first,sign);
        const auto b=at(path,r->count,sign<0?distance-last:last,sign);
        assert((a.p-p).length()<.072&&(b.p-a.p).length()>2.&&std::abs(a.p.z-b.p.z)<1.8);
        frame(*scene,p+Axis{0,0,std::min(3.,spec(Variant(model)).height*.315)},eye);
        scene->district=reach::Window{};
        scene->moving.clear();scene->nearbyGlass.clear();drawReach(*scene,*r,path,clock,&assignment);
        checkMesh(scene->moving);
        auto hullTriangles=scene->moving.size()/3;
        for(const auto& v:scene->moving){
            assert(elements::localActor(v.kind));
            assert(std::hypot(v.p.x,v.p.y)<6500.);
        }
        wet(*scene,p);
        scene->moving.clear();scene->nearbyGlass.clear();
        drawReach(*scene,*r,path,clock,&assignment);
        auto one=scene->moving;
        assert(one.size()==hullTriangles*3);
        if(reach::contains(p.x,p.y)&&distance>390.)assert(!scene->nearbyGlass.empty());
        scene->moving.clear();scene->nearbyGlass.clear();
        auto started=std::chrono::steady_clock::now();
        enhanced.draw(*scene,clock);
        auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
        meanFrameMillis+=ms;maxFrameMillis=std::max(maxFrameMillis,ms);
        auto sample=scene->moving;
        auto wake=scene->nearbyGlass;
        assert(scene->waveFirst==0&&scene->waveEnd==wake.size());
        for(auto& v:wake){
            assert(elements::waterMark(v.kind));
            assert(std::isfinite(v.n.x+v.n.y+v.n.z+v.p.x+v.p.y+v.p.z));
        }
        checkMesh(sample);
        assert(contains(sample,one));
        scene->moving.clear();scene->nearbyGlass.clear();enhanced.draw(*scene,next);checkMesh(scene->moving);
        assert(scene->moving.size()!=sample.size()||!std::equal(sample.begin(),sample.end(),scene->moving.begin(),same));
        scene->moving.clear();scene->nearbyGlass.clear();enhanced.draw(*scene,-2519.);
        scene->moving.clear();scene->nearbyGlass.clear();enhanced.draw(*scene,clock);
        assert(scene->nearbyGlass.size()==wake.size()&&std::equal(wake.begin(),wake.end(),scene->nearbyGlass.begin(),same));
        assert(scene->moving.size()==sample.size()&&std::equal(sample.begin(),sample.end(),scene->moving.begin(),same));
        scene->moving.clear();scene->nearbyGlass.clear();base.draw(*scene,clock);
        assert(!contains(scene->moving,one));
        std::cout<<spec(Variant(model)).key<<" route "<<key<<" hull "<<hullTriangles<<" triangles, actor pass "
                 <<sample.size()/3<<" triangles, "<<ms<<" ms\n";
        ++shots;
    }
    assert(shots>=14);
    std::cout<<shots<<" deterministic flight subjects; production actor pass mean "<<meanFrameMillis/shots
             <<" ms, max "<<maxFrameMillis<<" ms\n";
}
