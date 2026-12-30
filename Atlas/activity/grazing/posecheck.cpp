// Compile as C++17 against sky/src. No window or other simulator data is needed.
#include "HerdAnimals.hpp"
#include <cstdio>
#include <chrono>
#include <cstring>
#include <stdexcept>
using namespace grazing;
using Timer=std::chrono::steady_clock;
static void require(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
static ::grazing::Life at(int code,int i,double time,double sun=1.,int day=172){
    Head h{0,0,uint8_t(i),uint8_t(code),uint8_t(i*37),uint8_t(i*41)};
    return {h,scramble(37u*i+6789u),Date(time,day,sun),1.,0.,0.,0.};
}
int main(){
    std::setbuf(stdout,nullptr);
    Mesh m; m.reserve(80000);
    Frame f=basis({0.,0.,0.},{1.,0.,0.});
    unsigned long long verts=0;
    for(int id=0;id<32;id++){
        int bad=0;
        double min=10.,max=-10.,ground=10.,lo=10.,far=0.;
        for(int r=0;r<120;r++){
            auto animal=at(id|(r%2?young:0),r+31*id,19.*r,.8,75+(r%18)*11);
            double rest=r/6%4==0?0.:r/6%4==1?1.:r/6%4==2?.26:.85;
            animal.nap=rest; animal.feast=r%6/5.*(1.-.71*rest);
            m.clear();
            drawAnimal(m,animal,f,4);
            verts+=m.size();
            require(!m.empty()&&m.size()%3==0,"Mesh is incomplete");
            double z=3.;
            for(const auto& entry:m){
                Vec3 p=entry.p,c=entry.c,n=entry.n;
                if(!std::isfinite(p.x+p.y+p.z+c.x+c.y+c.z+n.x+n.y+n.z))++bad;
                z=std::min(z,p.z/animal.size);
                max=std::max(max,p.z/animal.size);
                far=std::max(far,std::sqrt(double(p.x)*p.x+p.y*p.y));
            }
            if(rest==0.)ground=std::min(ground,z);
            min=std::min(min,z);lo=std::min(lo,max);
        }
        require(!bad,"Nonfinite vertex");
        std::printf("coat %02d  Z % .3f to %.3f standing % .3f extent %.3f\n",id,min,max,ground,far);
    }
    double worst=0.,dist=0.,speed=0.;
    for(int i=1;i<=5860;i++){
        auto previous=at(i%32,i,0.);
        for(int j=1;j<=450;j++){
            auto current=at(i%32,i,j*.613);
            worst=std::max(worst,(previous.along-current.along).length());
            dist=std::max(dist,current.feet.length());
            speed=std::max(speed,(previous.feet-current.feet).length()/.613);
            previous=current;
        }
    }
    std::printf("%llu finite vertices. Largest heading change %.4f per .613s, distance %.3f m, speed %.3f m/s\n",verts,worst,dist,speed);
    for(int k:{0,11,16,20,29})for(int lod=-1;lod<=4;lod++){
        int runs=lod==4?400:lod==3?800:lod==2?1700:8000;
        auto start=Timer::now();
        int total=0;
        for(int i=0;i<runs;i++){
            auto animal=at(k,71+i,100.+i*.133);
            m.clear();drawAnimal(m,animal,f,lod);
            total+=int(m.size()/3);
        }
        double cost=std::chrono::duration<double>(Timer::now()-start).count()*1e6/runs;
        std::printf("cost %02d %2d  %6.1f triangles  %8.3f µs\n",k,lod,double(total)/runs,cost);
    }
    require(worst<.5,"Sudden heading reversal");
}
