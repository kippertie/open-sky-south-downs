// Regression harness for every wingbeat, all species and each viewing tier.
#include "BirdExhibit.hpp"
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <array>
#include <cstdint>
using namespace activity::birds;
int main(){
    constexpr int postures=5;
    std::setbuf(stdout,nullptr);
    unsigned bad=0,invalid=0,invert=0,tooHeavy=0,topology=0,planes=0,motion=0,fold=0;
    unsigned long long models=0,vertices=0;
    std::array<int,4> maxCost={};
    int worstKind=-1;
    Mesh mesh,previous;
    mesh.reserve(15000);previous.reserve(15000);
    for(int i=0;i<SpeciesCount;i++){
        double span=anatomy[i].span;
        unsigned start=invert+topology+bad+invalid+tooHeavy+planes+fold+motion;
        unsigned minCost=9999,maxClose=0;
        double spread=0.,least=4096.,length=0.,zspan=0.;
        for(int j=0;j<12;j++){
            int seed=17+24591*j;
            unsigned day=unsigned(8+j*29);
            for(int form=0;form<postures;form++){
                std::array<int,4> indices{};
                double last=100000.;
                std::array<double,4> down{},high{};
                for(int k=0;k<8;k++){
                    last=100000.;
                    for(int lod=3;lod>=0;lod--){
                        mesh.clear();
                        birdshow::draw(mesh,i,seed,k/8.,{birdshow::Posture(form),day,{.52,-.32,.79},lod});
                        int n=int(mesh.size());
                        if(!n||n%3)invalid++;
                        int cost=n/3;
                        if(k&&indices[lod]!=cost)topology++;
                        indices[lod]=cost;
                        if(cost>=last)invert++;
                        last=cost;
                        if(!lod)minCost=std::min(minCost,unsigned(cost));
                        if(lod==3)maxClose=std::max(maxClose,unsigned(cost));
                        maxCost[lod]=std::max(maxCost[lod],cost);
                        if(cost>(lod==3?3099:lod==2?1499:lod==1?680:275))tooHeavy++;
                        models++;vertices+=n;
                        double xlo=100.,xhi=-100.,ylo=100.,yhi=-100.,zlo=100.,zhi=-100.;
                        for(auto& p:mesh){
                            double norm=airside::xyz(p.n).length();
                            if(!std::isfinite(p.p.x+p.p.y+p.p.z+norm+p.c.x+p.c.y+p.c.z))invalid++;
                            if(std::abs(norm-1.)>.011)bad++;
                            auto q=airside::xyz(p.p);
                            xlo=std::min(xlo,q.x);xhi=std::max(xhi,q.x);
                            ylo=std::min(ylo,q.y);yhi=std::max(yhi,q.y);
                            zlo=std::min(zlo,q.z);zhi=std::max(zhi,q.z);
                        }
                        if(form==1){
                            spread=std::max(spread,(yhi-ylo)/span);
                            least=std::min(least,(yhi-ylo)/span);
                            length=std::max(length,(xhi-xlo)/span);
                            zspan=std::max(zspan,(zhi-zlo)/span);
                            if(yhi-ylo<.786*span||yhi-ylo>span*1.23)planes++;
                        }
                        if(form==3&&yhi-ylo>span*.681)fold++;
                        if(!form){
                            if(k==2)high[lod]=zhi;
                            if(k==6){down[lod]=zlo;if(high[lod]-zlo<span*.207)motion++;}
                        }
                    }
                }
            }
        }
        unsigned end=invert+topology+bad+invalid+tooHeavy+planes+fold+motion;
        std::printf("%02d %.3f..%.3f length/span %.3f depth %.3f cost %u..%u findings %u\n",
            i,least,spread,length,zspan,minCost,maxClose,end-start);
        if(end>start)worstKind=i;
    }
    std::printf("%llu posed models, %llu vertices. Cost peaks %d %d %d %d. Normals %d invalid %d inversion %d heavy %d topology %d span %d folded %d movement %d.\n",
        models,vertices,maxCost[0],maxCost[1],maxCost[2],maxCost[3],bad,invalid,invert,tooHeavy,topology,planes,fold,motion);
    return worstKind<0?0:1;
}

