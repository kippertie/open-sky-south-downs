// Check numeric input reproducibility, weather time origins and real rain fields.
#include "WeatherLab.hpp"
#include "ForecastJob.hpp"
#include "StormSignal.hpp"
#include <cassert>
#include <cstdio>
using namespace fronts;
static void sameField(const soaring::Field& a,const soaring::Field& b){
    assert(a.size()==b.size());
    for(size_t i=0;i<a.size();i++){
        auto& u=a[i];auto& v=b[i];
        assert(u.id==v.id&&u.base==v.base&&u.water==v.water&&u.x==v.x&&u.y==v.y&&u.rain==v.rain&&u.depth==v.depth);
    }
}
int main(int argc,char** argv){
    Land land;assert(argc>=2&&land.load(std::string(argv[1])+"/Downs.bin"));
    Weather w;w.ordinal=172;w.epoch=7200.;
    for(int p=0;p<Count;++p){
        apply(w,Pattern(p));
        auto a=at(w,0.);
        assert(a.pattern==p);
        // Corrupt every output and the label. The same inputs must give
        // identical diagnoses, storm intensities and mesoscale cells.
        auto copy=w;copy.templateIndex=2;copy.pattern=p?Ordinary:Thunder;
        copy.development=0.;copy.severity=.31;copy.coverage=.04;
        auto b=at(copy,0.);
        assert(a.pattern==b.pattern&&a.development==b.development&&a.coverage==b.coverage&&a.severity==b.severity);
        Field left,right;
        append(left,a,12000.,5000.,0.,18000.,&land);
        append(right,b,12000.,5000.,0.,18000.,&land);
        sameField(left,right);
        double peak=0.;
        for(auto& c:left)if(c.rain>peak){
            peak=c.rain;
            double z=std::min(300.,.75*c.base);
            double x=c.x+(c.base-z)*c.rainDx,y=c.y+(c.base-z)*c.rainDy;
            auto value=copy.sample(land,x,y,z,0.);
            assert(value.rain>0.&&value.rain==copy.rainAt(land,x,y,z,0.));
        }
        if(convectiveRain(a.pattern)||a.pattern==Drizzle)assert(peak>0.);
        printf("%2d %-26s %4zu cells max %.2f mm/h\n",p,description(a),left.size(),8.*peak);fflush(stdout);
    }
    apply(w,Thunder);w.moisture=-.002;
    assert(!convectiveRain(at(w,0.).pattern));
    w.moisture=.0014;w.lapse=4.;assert(!convectiveRain(at(w,0.).pattern));
    w.lapse=7.9;w.heating=.3;w.uplift=-4.;assert(!convectiveRain(at(w,0.).pattern));
    weatherlab::Observer o;
    for(bool marine:{true,false}){
        loadPreset(w,marine?4+SeaBreeze:4+Count);w.holdSun=true;
        if(!marine){
            assert(at(w,-18000.).pattern==Ordinary&&at(w,1800.).pattern==Thunder);
            auto v=w;v.trend.moisture=0.;
            assert(weatherlab::ForecastJob::key(w)!=weatherlab::ForecastJob::key(v));
        }
        o.setAir(w,14.5*3600.);
        auto flight=o.atFlightTime(225.);
        assert(flight.solarTime(810.)==o.seconds());
        auto snap=at(o.air,o.seconds());
        double y=marine?front(snap,10000.,o.seconds())+120.:5400.;
        Field a,b;soaring::lowerClouds(land,o.air,o.seconds(),10000.,y,12000.,a);
        soaring::lowerClouds(land,flight,225.,10000.,y,12000.,b);sameField(a,b);
        auto wind=o.air.sample(land,10000.,y,600.,o.seconds());
        auto other=flight.sample(land,10000.,y,600.,225.);
        assert(wind.z==other.z&&wind.rain==other.rain&&wind.x==other.x);
        weatherlab::Section cut;cut.build(o.air,land,o.seconds(),10000.,y);
        for(int i=0;i<cut.nx;i+=4)for(int j=8;j<cut.nz;j+=3){
            auto q=o.air.sample(land,cut.east[i],cut.north[i],j*50.,o.seconds());
            assert(std::abs(q.z-cut.at(i,j).total)<.00001);
        }
        soaring::lowerClouds(land,o.air,-10800.,10000.,y,12000.,b);
        soaring::lowerClouds(land,o.air,o.seconds(),10000.,y,12000.,b);sameField(a,b);
        printf("%s, preview / launch / section / rewind agree\n",description(snap));fflush(stdout);
    }
}
