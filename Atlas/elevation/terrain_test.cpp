#include "Core.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>

// Check the surface actually used by the flight model, including transitions
// to the legacy L, the southern filmstrip and the 50 m view beyond the edge.
struct Error {
    double gap=0.,x=0.,y=0.;
    size_t count=0;
    void add(double p,double q,double u,double v){
        assert(std::isfinite(p)&&std::isfinite(q));
        ++count;
        if(std::abs(p-q)>gap){
            x=u;y=v;gap=std::abs(p-q);
        }
    }
    void report(const char* label){
        std::printf("%s %zu checks, largest delta %.7f m near %.0f,%.0f BNG\n",label,count,gap,x+502000,y+108000);
    }
};
int main(int argc,char** argv){
    assert(argc==2);
    Land land;
    assert(land.load(std::string(argv[1])+"/Downs.bin"));
    const auto& grid=*land.region;
    const auto& country=*grid.country;
    Error shared,flight,old,shore;
    for(auto b:xc::tiles){
        int x=b.e-502000,y=b.n-108000;
        int first=xc::index(x,y),east=xc::index(x+12000,y),north=xc::index(x,y+12000);
        assert(first>=0);
        auto edge=[&](double x,double y,double dx,double dy){
            auto h=grid.height(x,y);
            double epsilon=.00001;
            flight.add(grid.height(x+epsilon*dx,y+epsilon*dy),grid.height(x-epsilon*dx,y-epsilon*dy),x,y);
            if(grid.original(x,y))old.add(h,country.height(first,x,y),x,y);
            if(y<=-16000&&y>=-16200&&x>=-42000&&x<=66000)shore.add(h,country.height(first,x,y),x,y);
        };
        for(int d=0;d<=12000;d+=10){
            edge(x,y+d,1,0);edge(x+12000,y+d,1,0);
            edge(x+d,y,0,1);edge(x+d,y+12000,0,1);
            if(east>=0)shared.add(country.height(first,x+12000,y+d),country.height(east,x+12000,y+d),x+12000,y+d);
            if(north>=0)shared.add(country.height(first,x+d,y+12000),country.height(north,x+d,y+12000),x+d,y+12000);
        }
    }
    for(int x=-42000;x<=66000;x+=10){
        int y=x<=-13200?44400:24000;
        if(xc::contains(x,y))old.add(grid.height(x,y),grid.height(x,y+.00001),x,y);
        old.add(grid.height(x,-16000),grid.height(x,-16000-.00001),x,-16000);
        shore.add(grid.height(x,-16200),grid.height(x,-16200-.00001),x,-16200);
    }
    for(int y=-16000;y<=44400;y+=10){
        int x=y<=24000?66000:-13200;
        if(xc::contains(x,y))old.add(grid.height(x,y),grid.height(x+.00001,y),x,y);
        if(xc::contains(-42000,y))old.add(grid.height(-42000,y),grid.height(-42000-.00001,y),-42000,y);
    }
    shared.report("10 m block joins");
    flight.report("Runtime continuity");
    old.report("Original boundary");
    shore.report("Coastal tie");
    std::fflush(stdout);
    assert(shared.gap<.000001);
    // Half of a decimetre permits the existing 20 m and new 10 m lattices
    // to meet at a node with nearest-decimetre rounding.
    assert(flight.gap<.051&&old.gap<.051&&shore.gap<.051);
}
