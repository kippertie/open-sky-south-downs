// Compare the deployed work envelope with the margin used in site allocation.
// Quarries can safely be viewed at any bearing, including right beside a tool.
#include "PlacesExhibit.hpp"
#include "PlacesFleet.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <stdexcept>

using namespace activity::places;
namespace eq=activity::places::equipment;
int main(int argc,char** argv){
    const bool full=argc>1;
    int fail=0;
    uint64_t vertices=0,poses=0;
    std::cout<<"model   peak triangles  footprint/limit  base   high   flat    cost (us)\n";
    for(int i=0;i<eq::machineCount;++i){
        size_t peak[3]{};
        double cpu[3]{};
        double r=0.,low=100.,high=-100.;
        size_t flat=0,bad=0;
        Mesh m;
        const auto model=eq::Model(i);
        int samples=full?160:41;
        for(int k=0;k<samples;++k){
            uint32_t seed=(k%4)*257u+412u;
            auto u=double(k)/samples;
            auto motion=eq::exhibitMotion(model,u);
            auto stock=eq::naturalStock(model,seed);
            if(full){
                motion.staffed=(k&1);
                motion.steering=.44*std::sin(27.*u);
                motion.travel=eq::drivesOnPad(model)?k*1.05:0.;
                if(i==7||i==8)motion.tipping=(k%17==0)?0.:.5+.5*std::cos(4.*pi*u);
                if(i==6&&k%3==1)stock=eq::Timber;
            }
            for(int j=2;j>=0;--j){
                Shape a{m,Frame{{}}};
                m.clear();
                auto start=std::chrono::steady_clock::now();
                auto tip=eq::assemble(a,model,seed,motion,stock,j);
                cpu[j]+=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/samples;
                if(!std::isfinite(tip.x+tip.y+tip.z)||m.empty()||m.size()%3)return 2;
                peak[j]=std::max(peak[j],m.size()/3);
                vertices+=m.size();
                ++poses;
                for(size_t v=0;v<m.size();v+=3){
                    V p=vector(m[v].p),q=vector(m[v+1].p),t=vector(m[v+2].p);
                    if((q-p).cross(t-p).length()<1e-10){
                        flat++;
                        if(flat<=2)std::cerr<<"collapsed "<<i<<" "<<k<<" "<<j<<" "<<v/3<<" "<<p.x<<" "<<p.y<<" "<<p.z<<"\n";
                    }
                    for(int z=0;z<3;++z){
                        auto vtx=m[v+z];
                        auto pos=vector(vtx.p);
                        if(!std::isfinite(pos.x+pos.y+pos.z+vtx.n.x+vtx.n.y+vtx.n.z+vtx.c.x+vtx.c.y+vtx.c.z)||
                           std::abs(vector(vtx.n).length()-1.)>.03)++bad;
                        r=std::max(r,pos.x*pos.x+pos.y*pos.y);
                        low=std::min(low,pos.z);high=std::max(high,pos.z);
                    }
                }
            }
        }
        r=std::sqrt(r);
        bool error=flat||bad||r>eq::safeRadius[i]+.025||low<-.071||low>.045;
        std::cout<<i<<"  "<<peak[2]<<" "<<peak[1]<<" "<<peak[0]<<"  "<<std::fixed<<std::setprecision(3)<<r<<"/"<<eq::safeRadius[i]<<"  "<<low<<"  "<<high<<"  "<<flat<<"  "<<std::setprecision(1)<<cpu[2]<<" "<<cpu[1]<<" "<<cpu[0]<<"  "<<(error?"check":"ok")<<"\n";
        fail+=error;
    }
    std::cout<<poses<<" poses, "<<vertices<<" vertices, "<<fail<<" flags\n";
    return fail?3:0;
}

