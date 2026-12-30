#include "CloudFlights.hpp"
#include <cassert>
#include <cstdio>
int main(int argc,char** argv){
    Land land;
    assert(argc>1&&land.load(std::string(argv[1])+"/Downs.bin"));
    Session s;cloudflights::configure(s,cloudflights::starts[0]);s.reset();
    s.recordTick();s.f.time+=ReplayTape::step;
    s.air.cloudBaseMSL=british::metres(3000);s.recordTick();
    assert(s.beginReplay()&&s.air.cloudBaseMSL==0);
    assert(s.seekReplay(s.replayDuration())&&s.air.cloudBaseMSL==british::metres(3000));
    assert(s.returnLive()&&s.air.cloudBaseMSL==british::metres(3000));
    puts("Replay and live cloud base OK");
    for(auto pattern:{fronts::Ordinary,fronts::Strong,fronts::Thunder,fronts::Stratus,fronts::SeaBreeze}){
        Weather w;fronts::apply(w,pattern);w.ordinal=172;w.epoch=9000;
        soaring::Field field;
        std::vector<float> original;
        for(int ft:{0,1500,3000,4500,6000,0}){
            w.cloudBaseMSL=british::metres(ft);
            soaring::lowerClouds(land,w,0,12090,7770,18000,field);
            std::vector<float> bases;
            for(auto& c:field){
                assert(std::isfinite(c.base)&&c.base>0);
                if(c.water>.15)bases.push_back(british::feet(c.base));
            }
            std::sort(bases.begin(),bases.end());
            if(ft==3000||ft==4500){
                assert(!bases.empty()&&std::abs(bases[bases.size()/2]-ft)<250.);
            }
            if(!ft){
                if(original.empty())original=bases;
                else assert(bases==original);
            }
            printf("pattern %d  target %d  count %zu  median %.0f ft\n",int(pattern),ft,bases.size(),bases.empty()?0.:bases[bases.size()/2]);fflush(stdout);
        }
    }
}
