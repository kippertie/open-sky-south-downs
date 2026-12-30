// CPU-only vessel mesh validation and gallery inventory writer.
#include "WaterExhibit.hpp"
#include <cassert>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string_view>

namespace {
using namespace activity::water;

const char* driveName(Drive mode){
    switch(mode){
        case Drive::Single:return "single motor";
        case Drive::Twin:return "twin motor";
        case Drive::Sail:return "sail";
        case Drive::Oars:return "oars";
        case Drive::Paddle:return "paddle";
        case Drive::Pole:return "pole";
    }
    return "unknown";
}

void inventory(){
    std::cout<<"[\n";
    for(int i=0;i<watershow::variantCount;++i){
        const auto& item=watershow::variants[i];
        if(i)std::cout<<",\n";
        std::cout<<"  {\"id\":"<<i<<",\"key\":"<<std::quoted(item.key)<<",\"label\":"<<std::quoted(item.label)
                 <<",\"water\":"<<std::quoted(item.water)<<",\"length\":"<<item.length<<",\"beam\":"<<item.beam
                 <<",\"height\":"<<item.height<<",\"period\":"<<item.period<<",\"route_mask\":"<<unsigned(item.kinds)
                 <<",\"drive\":"<<std::quoted(driveName(item.drive))<<",\"seeds\":[751557,73970261,871733006]}";
    }
    std::cout<<"\n]\n";
}

struct Box {
    Axis low{1e5,1e5,1e5},high{-1e5,-1e5,-1e5};
    void add(Vec3 v){
        low={std::min(low.x,double(v.x)),std::min(low.y,double(v.y)),std::min(low.z,double(v.z))};
        high={std::max(high.x,double(v.x)),std::max(high.y,double(v.y)),std::max(high.z,double(v.z))};
    }
};

bool identical(const Mesh& a,const Mesh& b){
    return a.size()==b.size()&&!std::memcmp(a.data(),b.data(),sizeof(Vertex)*a.size());
}

void check(const Mesh& m,Box& bounds){
    assert(m.size()>=85*3&&m.size()<21000*3&&m.size()%3==0);
    unsigned zero=0;
    for(size_t i=0;i<m.size();i+=3){
        const auto a=m[i].p,b=m[i+1].p,c=m[i+2].p;
        const Axis u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
        if(u.cross(v).length()<1e-9)++zero;
        for(size_t j=i;j<i+3;++j){
            const auto& q=m[j];
            for(float f:{q.p.x,q.p.y,q.p.z,q.n.x,q.n.y,q.n.z,q.c.x,q.c.y,q.c.z,q.kind})assert(std::isfinite(f));
            assert(q.c.x>=0&&q.c.y>=0&&q.c.z>=0&&q.c.x<1.3f&&q.c.y<1.3f&&q.c.z<1.3f);
            assert(q.kind==1.f||q.kind==1.0390625f||q.kind==1.04296875f||q.kind==1.046875f||q.kind==1.02734375f||q.kind==1.03125f||q.kind==1.05078125f||q.kind==1.0546875f||q.kind==1.06640625f);
            bounds.add(q.p);
        }
    }
    assert(zero*25<m.size()/3);
}

void exportMesh(const std::string& name,int variant,uint32_t seed,double cycle){
    Mesh m;
    assert(watershow::draw(m,variant,seed,cycle));
    std::ofstream f(name,std::ios::binary);
    const uint32_t n=uint32_t(m.size());
    f.write(reinterpret_cast<const char*>(&n),sizeof(n));
    f.write(reinterpret_cast<const char*>(m.data()),sizeof(Vertex)*m.size());
    if(!f)throw std::runtime_error("Could not write exhibit mesh");
}
}

int main(int argc,char** argv){
    if(argc==2&&std::string_view(argv[1])=="--manifest"){inventory();return 0;}
    if(argc==6&&std::string_view(argv[1])=="--mesh"){
        exportMesh(argv[2],std::stoi(argv[3]),uint32_t(std::stoul(argv[4])),std::stod(argv[5]));
        return 0;
    }
    std::cout<<"id model vertices_high height_low height_high hull_long beam_wide median_us full_quality\n";
    Mesh m,original,repeat;
    double totalTime=0.;
    for(int type=0;type<watershow::variantCount;++type){
        const auto& candidate=watershow::variants[type];
        assert(watershow::draw(original,type,751557u,.25));
        assert(watershow::draw(repeat,type,751557u,1.25));
        assert(identical(original,repeat));
        repeat.clear();
        assert(watershow::draw(repeat,type,73970261u,.25));
        assert(!identical(original,repeat));
        original.clear();repeat.clear();
        Box box;
        size_t maxVerts=0;
        std::vector<double> times;
        for(uint32_t seed:{751557u,73970261u,871733006u,19407811u,701983003u,6074543u}){
            for(double motion:{0.,.11,.23,.39,.55,.71,.87}){
                m.clear();
                auto start=std::chrono::steady_clock::now();
                assert(watershow::draw(m,type,seed,motion));
                auto elapsed=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
                times.push_back(elapsed);
                check(m,box);
                maxVerts=std::max(maxVerts,m.size());
            }
        }
        assert(box.high.z>.4&&box.low.z<.06);
        assert(box.high.x-box.low.x>=candidate.length*.86);
        assert(box.high.x-box.low.x<candidate.length*1.56+1.5);
        assert(box.high.y-box.low.y<candidate.beam*2.4+6.0);
        std::sort(times.begin(),times.end());
        std::cout<<std::fixed<<std::setprecision(2)<<type<<" "<<candidate.key<<" "<<maxVerts<<" "
                 <<box.low.z<<" "<<box.high.z<<" "<<box.high.x-box.low.x<<" "<<box.high.y-box.low.y<<" "
                 <<times[times.size()/2]<<"\n";
        for(double t:times)totalTime+=t;
    }
    Mesh bad;
    assert(!watershow::draw(bad,-1,0,.0)&&bad.empty());
    assert(!watershow::draw(bad,1,0,std::numeric_limits<double>::quiet_NaN())&&bad.empty());
    watershow::Setting tiny;
    tiny.scale=0.;
    assert(!watershow::draw(bad,0,0,.0,tiny)&&bad.empty());
    std::cout<<"Checked "<<watershow::variantCount<<" variants across six seeds and seven poses, "
             <<totalTime*.001<<" ms total geometry time\n";
}
