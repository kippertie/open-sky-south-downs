// Search the installed simulator clock for repeatable demonstration views.
// Every result is a simulator event. No original observation is reproduced.
#include "AirActivity.hpp"
#include <cstdio>
#include <cassert>
#include <cmath>
#include <map>
#include <tuple>
using activity::Air;
struct Area{const char* name;double east,north;};
constexpr Area sites[]={
    {"Lasham",467500,142438},{"Arun",502700,111900},{"Gatwick",528600,140400},{"Cardiff",306100,166400},
    {"Scillies",91300,10900},{"Cornwall",186800,64600},{"Solent",449400,114200},{"Manchester",381700,385800},
    {"Heathrow",508100,175400},{"Bristol",349500,165100},{"Cotswolds",393300,203600},
    {"Aberdeen",388000,810400},{"Inverness",276400,851400},{"Edinburgh",313300,673500},
    {"Glasgow",246700,667500},{"Prestwick",236800,627200},{"Leeds",421300,441000},
    {"Norfolk",623000,313200},{"Dundee",337200,729600},{"Gloucester",388700,221500},{"Highland",251600,741700},
    {"Liverpool",343400,382600},{"Shetland",440000,1112000},{"Orkney",348200,1009000},
    {"Kent",607000,146600},{"Sussex",497000,108600},{"Bournemouth",411700,97900},
    {"Teesside",436500,512700},{"Wales",315300,228600},{"Somerset",344000,135000},
    {"Birmingham",417600,284300},{"Anglesey",238000,375000},{"Milford",190000,205000}
};
int main(int argc,char**argv){
    Air a;
    if(argc!=2||!a.load(argv[1]))return 1;
    assert(a.studyReady());
    using namespace airside::commercial;
    constexpr const char* role[]={"atr","dash","short","stretch","twin","swept","high","low"};
    constexpr const char* step[]={"through","approach","departure","rural"};
    puts("site,name,mode,day,sec,key,x,y,z,hx,hy,rise,speed,bank,gate,progress");
    for(auto site:sites)for(int day:{172,195}){
        Weather w{};w.ordinal=day;w.from=airside::pi*1.5;w.speed=7.;
        double x=site.east-502000.,y=site.north-108000.;
        std::map<std::tuple<int,Air::Mode>,unsigned> counts;
        for(int k=0;k<658;++k){
            double t=(k%2?1.:-1.)*((k+1)/2)*41.;
            a.nearby(x,y,18000.,w,t,2,[&](Air::Track p){
                if(p.point.z<140.||p.point.z>1900.||p.fade<.996||p.speed<10.)return;
                int type=p.role==Air::HighWing?6:p.role==Air::LowWing?7:
                    int(choose(p.role==Air::Turboprop,p.role==Air::Widebody,p.serial));
                if(counts[{type,p.mode}]>=25)return;
                auto track=[&](int delta){
                    bool hit=false;
                    a.nearby(p.point.x,p.point.y,920.,w,t+delta,2,[&](Air::Track partner){
                        if(partner.serial==p.serial&&partner.fade>.951&&partner.mode==p.mode&&
                           std::abs((partner.point-p.point).length()/std::abs(delta)-p.speed)<4.)hit=true;
                    });
                    return hit;
                };
                if(!track(-3)||!track(3))return;
                auto size=counts[{type,p.mode}]++;
                if(size>24)return;
                printf("%s,%s,%s,%d,%.5f,%u,%.4f,%.4f,%.4f,%.8f,%.8f,%.4f,%.4f,%.5f,%.4f,%.4f\n",
                       site.name,role[type],step[p.mode],day,t,p.serial,p.point.x,p.point.y,p.point.z,
                       p.direction.x,p.direction.y,p.rise,p.speed,p.bank,p.arrivalDistance,p.departureDistance);
            });
        }
    }
}
