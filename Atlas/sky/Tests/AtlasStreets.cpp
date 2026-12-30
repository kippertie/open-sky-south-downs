// Geometry checks for shared kerbs, including two opposite way directions.
#include "ReachBuild.hpp"
#include <cassert>
#include <cstdio>
#include <chrono>
using namespace xcstreets;
static Segment leg(int x,int y,int u,int v){
    Segment s{};s.ax=x;s.ay=y;s.bx=u;s.by=v;s.half=2950;s.kind=7;
    float len=std::hypot(u-x,v-y);
    s.lx=s.rx=std::lround((y-v)*10000.f/len);
    s.ly=s.ry=std::lround((u-x)*10000.f/len);
    return s;
}
int main(int argc,char** argv){
    // A through road stored as two separate ways, with independently
    // digitised endpoints. Both raster and 3D sides must be continuous.
    unsigned tested=0;
    for(int step=-7;step<=7;step++)if(step)for(bool a:{false,true})for(bool b:{false,true}){
        auto x=a?leg(-414,0,0,0):leg(0,0,-414,0);
        auto y=b?leg(400,50*step,0,0):leg(0,0,400,50*step);
        assert(StreetJoints::meet(x,a,y,b));
        int sign=a==b?-1:1;
        int u=a?x.rx:x.lx,v=a?x.ry:x.ly;
        assert(u==(b?y.rx:y.lx)*sign&&v==(b?y.ry:y.ly)*sign);
        assert(std::abs(v)==10000);
        assert(!StreetJoints::meet(x,a,y,b));
        ++tested;
    }
    auto x=leg(-200,0,0,0),y=leg(0,0,160,40);
    x.flags=4;assert(!StreetJoints::meet(x,true,y,false));
    x.flags=0;y.kind=16;assert(!StreetJoints::meet(x,true,y,false));
    y.kind=7;y.half=1300;assert(!StreetJoints::meet(x,true,y,false));
    y=leg(0,0,22,11);assert(!StreetJoints::meet(x,true,y,false));
    y=leg(0,0,-219,8);assert(!StreetJoints::meet(x,true,y,false));
    std::printf("%u bend and direction tests, 5 exclusion tests passed\n",tested);
    if(argc==1)return 0;
    std::string root=argv[1];
    Land land;assert(land.load(root+"/Downs.bin")&&land.region);
    reach::Region region;assert(region.load(root));
    size_t pages=0,segments=0,matched=0,affected=0;
    auto start=std::chrono::steady_clock::now();
    for(auto& entry:region.table){
        Index idx(entry);
        if(!idx.count)continue;
        StreetJoints joints(idx);
        ++pages;segments+=idx.count;matched+=joints.matched;
        if(!joints.matched)continue;
        ++affected;
        for(unsigned j=0;j<idx.count;++j){
            Segment a= joints.roads[j],b;
            std::memcpy(&b,idx.bytes+sizeof(b)*j,sizeof(b));
            a.lx=b.lx;a.ly=b.ly;a.rx=b.rx;a.ry=b.ry;
            assert(!std::memcmp(&a,&b,sizeof(b)));
        }
    }
    double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    assert(matched>0);
    std::printf("Joined %zu pairs on %zu of %zu pages covering %zu segments in %.2f s\n",
                matched,affected,pages,segments,seconds);
}
