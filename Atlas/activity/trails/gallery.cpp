#include "TrailExhibit.hpp"

#include <cstdio>
#include <limits>

int main(){
    constexpr uint32_t seeds[]={1267u,9143u,2157u,675u,1943u,7194u,742u,1130u,853u,2389u,3292u,6741u,
        0,0,0,0,120u,301u,677u,482u,517u,145u,1097u,751u};
    constexpr double phases[]={.16,.25,.29,.33,.58,.40,.23,.49,.58,.37,.39,.34,
        0,0,0,0,.22,.58,.35,.63,.13,.37,.43,.44};
    constexpr size_t n=trailshow::canineOffset+std::size(trailshow::dogs);
    static_assert(std::size(seeds)==n&&std::size(phases)==n);

    std::printf("{\"header\":\"TrailExhibit.hpp\",\"function\":\"trailshow::draw\","
                "\"frame\":\"Metres, +X forward, +Y left, +Z up, ground Z=0\","
                "\"phase\":\"One repeat, phase 0–1\",\"subjects\":[\n");
    Mesh mesh;
    bool first=true;
    for(int k=0;k<int(n);++k){
        const bool dog=k>=trailshow::canineOffset;
        if(!dog&&k>=int(std::size(trailshow::walks)))continue;
        const auto& info=dog?trailshow::dogs[k-trailshow::canineOffset]:trailshow::walks[k];
        const auto seed=seeds[k];
        const double phase=phases[k];
        mesh.clear();
        if(!trailshow::draw(mesh,k,seed,phase))return 1;

        const float inf=std::numeric_limits<float>::infinity();
        float lo[]={inf,inf,inf},hi[]={-inf,-inf,-inf};
        for(const auto& v:mesh){
            const auto [x,y,z]=v.p;
            const float xyz[]={x,y,z};
            for(int i=0;i<3;++i){lo[i]=std::min(lo[i],xyz[i]);hi[i]=std::max(hi[i],xyz[i]);}
        }
        if(!first)std::printf(",\n");
        first=false;
        std::printf("{\"variant\":%d,\"code\":\"trail-%s\",\"label\":\"%s\",\"type\":\"%s\","
                    "\"seed\":%u,\"pose\":%.3f,\"alternate_seeds\":[%u,%u],"
                    "\"min_m\":[%.3f,%.3f,%.3f],\"max_m\":[%.3f,%.3f,%.3f],\"vertices\":%zu}",
                    k,info.id,info.label,dog?"dog":k==11?"mounted":k==9||k==10?"group":"walker",seed,phase,
                    seed+1397u,seed+3571u,lo[0],lo[1],lo[2],hi[0],hi[1],hi[2],mesh.size());
    }
    std::printf("\n]}\n");
}
