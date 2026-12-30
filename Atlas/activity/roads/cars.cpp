// Model integrity, distributions, stability by instance and close geometry cost.
#include "RoadExhibit.hpp"
#include <cassert>
#include <cstdio>
#include <chrono>
#include <set>
#include <iostream>
#include <fstream>
#include <iomanip>
using namespace groundfleet;
namespace c=groundfleet::cars;
using namespace county::flow;
static void check(bool t,int model,const char* why){
    if(!t)throw std::runtime_error(std::string(c::menu[model].key)+" "+why);
}
struct Extent{
    double min[3]={100,100,100},max[3]={-100,-100,-100};
    void point(Vec3 v){
        double p[]={v.x,v.y,v.z};
        for(int j=0;j<3;j++){min[j]=std::min(min[j],p[j]);max[j]=std::max(max[j],p[j]);}
    }
    double size(int i)const{return max[i]-min[i];}
};
int main(int argc,char** argv){
    if(argc!=2)return 1;
    std::ofstream desc(argv[1]);
    desc<<"index\tmodel\tstyle\tfirst\tweight\tsamples\tkey\tname\tlength\twidth\theight\taxle\tclearance\tdots\tfar\tmid\tnear\n";
    using timer=std::chrono::steady_clock;
    auto start=timer::now();
    int max[4]={},total[4]={},min[4]={100000,100000,100000,100000};
    std::set<std::string> codes;
    int invalid=0;
    long long vertices=0;
    Mesh objects;
    for(int i=0;i<c::count;i++){
        auto& car=c::menu[i];
        const int off=c::first(car.family);
        int samples=0,seed=-1;
        for(int j=255;j>=0;j--)if(c::choose(car.family,j)==i-off){samples++;seed=j;}
        check(samples>0&&seed>=0&&c::get(car.family,i-off).family==car.family&&
             c::get(car.family,i-off).key==car.key&&codes.insert(car.key).second,i,"style not selectable");
        c::Car specimen(car,3);
        check(specimen.base<-specimen.ax-specimen.arch&&specimen.toe>specimen.ax+specimen.arch,i,"wheel opening too large");
        check(specimen.base<specimen.tail&&specimen.toe>specimen.nose&&specimen.rf>specimen.rr,i,"cabin inversion");
        for(int k=0;k<=512;k++){
            double x=c::mix(specimen.base,specimen.toe,k/512.);
            check(specimen.belt(x)-specimen.low(x,.018)>.02,i,"arch enters upper body");
        }
        int n[4];
        Extent box[4];
        for(int j=0;j<4;j++){
            objects.clear();
            check(roadshow::draw(objects,i,13,.5,j),i,"empty mesh");
            auto& b=box[j];
            n[j]=objects.size();
            check(n[j]>0&&n[j]%3==0&&(!j||n[j]>n[j-1]),i,"levels not ordered");
            max[j]=std::max(max[j],n[j]);min[j]=std::min(min[j],n[j]);total[j]+=n[j];
            for(auto v:objects){
                b.point(v.p);
                double len=v.n.x*v.n.x+v.n.y*v.n.y+v.n.z*v.n.z;
                if(!(len>.991&&len<1.009)){
                    if(invalid<5)std::cerr<<car.key<<" normal "<<len<<" level "<<j<<" at "<<v.p.x<<" "<<v.p.y<<" "<<v.p.z<<"\n";
                    ++invalid;
                }
                check(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z+v.c.x+v.c.y+v.c.z+v.kind)
                    &&std::min({v.c.x,v.c.y,v.c.z})>=0.f&&std::max({v.c.x,v.c.y,v.c.z})<1.22f,i,"invalid vertex");
                check(v.kind>=1.f&&v.kind<1.11f,i,"material");
            }
            vertices+=n[j];
            check(b.size(0)>=car.length-.18&&b.size(0)<=car.length+.51&&b.size(1)>=car.width-.21&&b.size(1)<car.width+.83,i,"footprint");
            check(b.min[2]>-.022&&b.min[2]<(j==0?.136:j==1?.018:.008),i,"road contact");
            check(b.max[2]>=car.height-.077&&b.max[2]<=car.height+1.34,i,"roof height");
            if(j==3){
                for(double k:{-1.,1.})for(double sign:{-1.,1.}){
                    double height=1000.;
                    for(auto v:objects)
                        if(std::abs(v.p.x-k*car.base*.5)<.134&&v.p.y*sign>.39)height=std::min(height,double(v.p.z));
                    check(height<.008,i,"missing tyre");
                }
            }
        }
        auto& b=box[3];
        desc<<i<<"\t"<<int(car.family)<<"\t"<<i-off<<"\t"<<seed<<"\t"<<car.weight<<"\t"<<samples<<"\t"
            <<car.key<<"\t"<<car.label<<"\t"<<b.size(0)<<"\t"<<b.size(1)<<"\t"<<b.size(2)<<"\t"
            <<car.base<<"\t"<<b.min[2];
        for(int j:n)desc<<"\t"<<j;
        desc<<"\n";desc.flush();
    }
    if(invalid)std::cerr<<invalid<<" normals not unit length\n";
    std::cout<<"Model and vertex tests "<<c::count<<" profiles over four levels, "<<vertices<<" vertices, "
        <<std::chrono::duration<double>(timer::now()-start).count()<<"s\n";
    for(int j=0;j<4;j++)std::cout<<"LOD "<<j<<" "<<min[j]<<" to "<<max[j]<<" mean "<<total[j]/c::count<<"\n";
    for(int group=0;group<4;group++){
        unsigned observed[19]={};
        double worst=0.;
        for(uint32_t id=0;id<1000000;++id)++observed[c::shadeFamily(group,toss(id+2503)>>16)];
        for(int j=0;j<19;j++){
            unsigned low=j?c::threshold[group][j-1]:0,high=j==18?65536:c::threshold[group][j];
            worst=std::max(worst,std::abs(observed[j]*1.e-6-(high-low)/65536.));
        }
        std::cout<<"Colour group "<<group<<" maximum error "<<worst*100.<<" percentage points\n";
        if(worst>.0016)return 2;
    }
    return invalid?3:0;
}
