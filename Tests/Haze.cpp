// Check the shared cloud projection and CPU fallback. Only colour should
// change in a weather preview. Rain, distance and opacity remain identical.
#include "CloudVolume.hpp"
#include <cassert>
#include <cstdio>
int main(){
    ViewCam eye{};
    eye.eye={0,0,890};eye.front={0,1,0};eye.up={0,0,1};eye.right={1,0,0};
    eye.sun=soaring::sunlight(172,1800.);
    soaring::Cloud c{};
    c.y=6900;c.base=965;c.rx=1470;c.ry=980;c.depth=1920;
    c.id=347;c.water=.86f;c.age=.45f;c.seconds=100.f;c.rain=1.4f;
    c.rainDx=.23f;c.rainDy=.1f;
    auto& library=soaring::volume::library();
    soaring::volume::Projected normal{},clear{};
    assert(normal.setup(eye,c,library,320,180,.47f));
    assert(clear.setup(eye,c,library,320,180,.47f,true));
    assert(normal.haze<1.f&&clear.haze==1.f&&clear.fade==normal.fade);
    Image a,b,d,da,db,dd;
    a.w=b.w=d.w=320;a.h=b.h=d.h=180;
    soaring::renderVolume(eye,16.f/9.f,{c},a,da);
    soaring::renderVolume(eye,16.f/9.f,{c},b,db,true);
    soaring::renderVolume(eye,16.f/9.f,{c},d,dd);
    assert(a.pixels==d.pixels&&da.pixels==dd.pixels);
    assert(da.pixels==db.pixels);
    int changed=0,wet=0;
    for(size_t i=0;i<a.pixels.size();++i){
        assert(a.pixels[i]>>24==b.pixels[i]>>24);
        changed+=a.pixels[i]!=b.pixels[i];
        wet+=(da.pixels[i]&0x00ff0000u)!=0u;
    }
    assert(changed>0&&wet>0);
    printf("%d changed colours, %d wet pixels. Matching opacity, depth, rain and original image on return.\n",changed,wet);
}
