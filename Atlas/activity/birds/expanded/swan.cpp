#include "BirdExhibit.hpp"
#include <cstdio>
#include <stdexcept>
#include <algorithm>
#include <cmath>
int main(){
    using namespace activity::birds;
    double lo[4]={1.,1.,1.,1.},hi[4]={},span=0.;
    int peak[4]={};
    unsigned long long tested=0;
    Mesh mesh;
    for(int level=0;level<=3;level++){
        for(unsigned individual:{17u,14u,165u,749662686u}){
            Appearance a=appearance(Swan,individual,160);
            auto m=plumageOf(Swan,a);
            for(int j=0;j<=96;++j){
                double f=double(j)/96.;
                for(int k=0;k<=1;++k){
                    Gesture g{turn*f,.81,0.,0.,double(k),.21*std::sin(turn*f),double(k)};
                    mesh.clear();
                    Shape view{mesh,Frame{{},pi*.5,0.,0.,1.}};
                    MuteSwan model{view,m,a,g,level};model.draw();
                    double tip=-10,tail=10,broad=0.;
                    for(auto p:mesh){
                        if(!std::isfinite(p.p.x+p.p.y+p.p.z+p.n.x+p.n.y+p.n.z)||airside::xyz(p.n).length()<.97)
                            throw std::runtime_error("Degenerate normal");
                        broad=std::max(broad,std::abs(double(p.p.y)));
                        tip=std::max(double(p.p.x),tip);tail=std::min(double(p.p.x),tail);
                    }
                    tested+=mesh.size();peak[level]=std::max(peak[level],int(mesh.size()));
                    if(k){
                        if(model.head.z<.198||model.head.y>.236||broad>.162)
                            throw std::runtime_error("Resting posture");
                    }else{
                        span=std::max(span,broad*2.);
                        double length=tip-tail;
                        if(model.head.y<.383||length<.638||length>.714)
                            throw std::runtime_error("Bill to tail or breast to eye");
                        lo[level]=std::min(lo[level],length);
                        hi[level]=std::max(hi[level],length);
                    }
                }
            }
        }
        std::printf("LOD %d  bill to tail at 2.27m nominal span %.4f–%.4fm, longest spread %.4fm, peak %d vertices\n",
                   level,lo[level]*2.27,hi[level]*2.27,span*2.27,peak[level]);
    }
    std::printf("%llu vertices checked\n",tested);
}
