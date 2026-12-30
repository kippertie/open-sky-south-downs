// Exercise the production geometry, including the transition into a rest.
// Standalone C++17 test. No user data or scenery files are needed.
#include "HerdAnimals.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
using namespace grazing;
static void need(bool x,const char* why){if(!x)throw std::runtime_error(why);}
int main(){
    std::setbuf(stdout,nullptr);
    Mesh b;b.reserve(20000);
    unsigned long long vertices=0,live=0;
    unsigned badNormal=0,badSupport=0,badMesh=0;
    for(int kind=0;kind<6;kind++){
        int aboveGround=0;
        double min=3.,max=-3.,lo=3.,hi=0.,extent=0.,smallest=99.,biggest=0.;
        for(int day=1;day<=365;day++)for(int group=0;group<32;group++){
            auto key=scramble(1u+group*5431u+day*67553u+kind*591341u);
            Head h{0,0,uint8_t(key),uint8_t((key&1u)?Hind:Stag),uint8_t(key>>6),uint8_t(kind*32+group)};
            Date now(17364.,day,.79);
            grazing::Life adult(h,key,now,1.,0.,0.,0.);
            double height=adult.size*1.159;
            auto bounds=deerYears[kind];
            bool male=(h.coat&species)==Stag;
            need(height>=(male?bounds.buckMin:bounds.doeMin)&&height<=(male?bounds.buckMax:bounds.doeMax),"Outside shoulder target");
            need(!adult.rack||(male&&kind!=WaterDeer&&adult.beam>0.),"Antler on unantlered animal");
            lo=std::min(lo,height);hi=std::max(hi,height);
            h.coat|=young;
            auto age=deerAge(h,now.year);
            auto area=juvenilePresence(h,now.year);
            grazing::Life youngAnimal(h,key,now,1.,0.,0.,0.);
            need(!youngAnimal.rack&&youngAnimal.size<adult.size,"Age class");
            double ratio=youngAnimal.size/adult.size;
            if(age<31.){
                smallest=std::min(smallest,ratio);biggest=std::max(biggest,ratio);
                need(ratio>.399&&ratio<.6,"First month's growth");
            }
            need(area>=0.&&area<=1.&&(age<287.||area==0.),"Young presence");
            if(group>1)continue;
            auto a=group==0?adult:youngAnimal;
            if(group==1&&area<.01)continue;
            a.nap=std::min(1.,(day%27)/20.);
            a.feast=smooth((day%11)/10.)*(1.-.693*a.nap);
            a.stroll=(1.-a.nap)*uniform(key+637);
            a.swing=6.28318530718*uniform(key+3636);
            a.look=.316*std::sin(day*3.027);
            a.rise=.024*std::sin(day*1.378);
            a.face=.033*std::cos(day*.923);
            for(int lod=0;lod<=4;lod++){
                double theta=.281*std::sin(day*.193);
                V f{std::cos(theta),0.,std::sin(theta)},u{-std::sin(theta),0.,std::cos(theta)};
                Frame frame{{},f,{0.,1.,0.},u};
                b.clear();drawAnimal(b,a,frame,lod);
                need(!b.empty()&&b.size()%3==0,"Partial mesh");
                vertices+=b.size();live++;
                double lowest=50.;
                for(auto& v:b){
                    V p{v.p.x,v.p.y,v.p.z};
                    double z=p.dot(u)/a.size;
                    lowest=std::min(lowest,z);
                    extent=std::max(extent,std::hypot(p.dot(f),p.y));
                    auto n=v.n;
                    double sq=n.x*n.x+n.y*n.y+n.z*n.z;
                    if(!std::isfinite(z+sq+v.c.x+v.c.y+v.c.z))badMesh++;
                    if(sq<.95||sq>1.05)badNormal++;
                }
                if(lod>=2){
                    min=std::min(min,lowest);max=std::max(max,lowest);
                    if(lowest<-.052||lowest>.048)aboveGround++;
                }
            }
        }
        printf("Species %d, shoulder %.3f–%.3f m, first month %.3f–%.3f, relief %+.4f to %+.4f, radius %.3f. Contact exceptions %d\n",
               kind,lo,hi,smallest,biggest,min,max,extent,aboveGround);
        badSupport+=aboveGround;
    }
    printf("%llu posed models and %llu vertices. Bad normals %u, nonfinite %u, contact %u.\n",live,vertices,badNormal,badMesh,badSupport);
    return (badMesh||badNormal||badSupport)?EXIT_FAILURE:EXIT_SUCCESS;
}
