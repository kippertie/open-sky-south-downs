// Standalone pose and scale regression test for all 30 pasture subjects.
#include "HerdAnimals.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <stdexcept>
using namespace grazing;
static void need(bool x,const char* why){if(!x)throw std::runtime_error(why);}
int main(int argc,char** argv){
    int lo=argc>=3?std::atoi(argv[1]):0,hi=argc>=3?std::atoi(argv[2]):31;
    if(lo<0||hi>=32||lo>hi)return 2;
    unsigned long long vertices=0;
    unsigned badNormals=0,badContact=0,invalid=0,models=0;
    Mesh b;b.reserve(25000);
    std::setbuf(stdout,nullptr);
    for(int c=lo;c<=hi;c++){
        Family type=family(c);
        if(type==Deer)continue;
        double floor=10.,hover=-5.,maxHeight=0.,extent=0.,ratioMin=1.,ratioMax=0.;
        unsigned bad=0,badMesh=0;
        int worst=-1,level=-1;
        double widest=0.;
        for(int j=0;j<324;j++){
            auto seed=scramble(j*5051u+c*31333u+997u);
            Head head{0,0,uint8_t(seed),uint8_t(c|(j%5?0:upland)),uint8_t(seed>>8),uint8_t(seed>>16)};
            Date season(11363.,int(born(head))+3+(j*31)%201,.75);
            grazing::Life older(head,seed,season,1.,0.,0.,0.);
            head.coat|=young;
            grazing::Life younger(head,seed,season,1.,0.,0.,0.);
            need(younger.size<=older.size&&younger.size>older.size*.279,"Young size");
            auto a=j%2?younger:older;
            a.nap=(j%6==0?1.:j%6==1?uniform(seed+343):0.);
            a.feast=(j%9==0?.0:j%9==1?1.:uniform(seed+73))*(1.-.79*a.nap);
            a.stroll=(1.-a.nap)*(j%3?.0:uniform(seed+14));
            a.swing=6.2831853*uniform(seed+31);
            a.flick=2.*uniform(seed+84)-1.;
            a.look=std::sin(j*.645)*.318;
            double angle=std::sin(j*.14)*(type==Sheep||type==Caprine?.524:.208);
            V forward{std::cos(angle),0.,std::sin(angle)},up{-std::sin(angle),0.,std::cos(angle)};
            Frame frame{{},forward,{0.,1.,0.},up};
            size_t last=999999;
            double full=0.;
            for(int tier=4;tier>=0;tier--){
                b.clear();drawAnimal(b,a,frame,tier);
                need(!b.empty()&&b.size()%3==0,"Partial mesh");
                if(b.size()>=last){
                    std::printf("Cost inversion coat %02d trial %d tier %d %zu >= %zu\n",c,j,tier,b.size(),last);
                    throw std::runtime_error("Unexpected tier cost");
                }
                last=b.size();vertices+=last;models++;
                double low=40.,high=-40.;
                for(const auto& v:b){
                    V p{v.p.x,v.p.y,v.p.z};
                    double z=p.dot(up)/a.size;
                    low=std::min(low,z);high=std::max(high,z);
                    extent=std::max(extent,std::hypot(p.dot(forward),p.y));
                    widest=std::max(widest,std::abs(p.y));
                    double sq=v.n.x*v.n.x+v.n.y*v.n.y+v.n.z*v.n.z;
                    if(!std::isfinite(sq+z+v.c.x+v.c.y+v.c.z))invalid++;
                    if(sq<.95||sq>1.05)badMesh++;
                }
                if(tier==4)full=high-low;
                if(tier>=2){
                    ratioMin=std::min(ratioMin,(high-low)/full);
                    ratioMax=std::max(ratioMax,(high-low)/full);
                    if(low<floor)worst=j,level=tier;
                    floor=std::min(low,floor);
                    hover=std::max(hover,low);
                    if(low<-.042||low>.05)bad++;
                }
                maxHeight=std::max(maxHeight,high*a.size);
            }
        }
        badNormals+=badMesh;badContact+=bad;
        printf("%02d max Z %.2f r %.2f half-width %.2f, range %.3f..%.3f contact %+.3f..%+.3f (%d L%d) bad %u normal %u\n",
               c,maxHeight,extent,widest,ratioMin,ratioMax,floor,hover,worst,level,bad,badMesh);
    }
    printf("%u meshes, %llu vertices. Normals %u contact %u invalid %u.\n",models,vertices,badNormals,badContact,invalid);
    return (badNormals||badContact||invalid)?1:0;
}
