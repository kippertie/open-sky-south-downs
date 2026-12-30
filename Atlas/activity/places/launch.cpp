// Compare the instant change in dressed shoulder width at each switch
// of launch crew detail. Arms on hips make a broader silhouette than
// relaxed arms. Measure across the same slice and pose at each switch.
#include "AirModels.hpp"
#include "ClubDetail.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace {
using namespace launchview;
double width(const Mesh& mesh, double z) {
    double left=9., right=-9.;
    auto reach=[&](double x){left=std::min(left,x);right=std::max(right,x);};
    const double low=z-.045,high=z+.05;
    for(size_t i=0;i+2<mesh.size();i+=3){
        for(size_t j=0;j<3;j++){
            auto a=mesh[i+j].p,b=mesh[i+(j+1)%3].p;
            if(!(std::abs(a.x)<2.&&std::abs(a.y)<2.&&std::abs(a.z)<2.5))std::abort();
            if(a.z>=low&&a.z<=high)reach(a.x);
            if(a.z==b.z)continue;
            for(double cut:{low,high}){
                double t=(cut-a.z)/(b.z-a.z);
                if(t>0.&&t<1.)reach(a.x+(b.x-a.x)*t);
            }
        }
    }
    double w=right-left;
    if(w<.29||w>.7)std::abort();
    return w*1000.;
}
void describe(const char* key,std::vector<double> values) {
    std::sort(values.begin(),values.end());
    std::fprintf(stderr,"%s change (mm) n=%zu median %.1f p95 %.1f peak %.1f\n",
        key,values.size(),values[values.size()/2],values[values.size()*95/100],values.back());
}
}
int main(int argc,char** argv){
    using namespace launchview;
    Wardrobe wardrobe;
    if(argc!=2||!wardrobe.load(argv[1]))return 2;
    std::vector<double> middle,far,tailored;
    Mesh mesh;
    std::puts("style,phase,far,medium,tailored,portrait");
    for(int id:{0,1,2,4,5,6,8,9,10,11,12,13,15,16}){
        const auto kit=clubKit(id);
        for(int j=0;j<=48;j++){
            double phase=j*71./49.;
            auto p=waiting(id,.023*std::sin(phase),-.017*std::sin(phase));
            if(j){
                if(p.radio)operate(p,phase);
                else atRest(p,id,phase);
            }
            const double z=(p.arm[0].root.z+p.arm[1].root.z)*.5;
            double w[4]{};
            for(int i=0;i<4;i++){
                mesh.clear();
                airside::Shape shape{mesh,airside::Frame{{}}};
                Crew actor{shape,kit.style,i>1};
                if(!i)distant(actor,p,kit);
                else if(i==3)wardrobe.portrait(actor,p,kit);
                else uniform(actor,p,kit,i==2);
                w[i]=width(mesh,z);
            }
            far.push_back(std::abs(w[0]-w[3]));
            middle.push_back(std::abs(w[1]-w[3]));
            tailored.push_back(std::abs(w[2]-w[3]));
            std::printf("%d,%d,%.2f,%.2f,%.2f,%.2f\n",id,j,w[0],w[1],w[2],w[3]);
        }
    }
    describe("Medium to portrait",middle);
    describe("Far to portrait",far);
    describe("Tailored to portrait",tailored);
}
