#include "WeatherLayout.hpp"
#include <cassert>
#include <cstdio>
using namespace weatherlab;
int main(){
    int n=0;
    for(double w:{1180.,1440.,1920.,3440.})
    for(double h:{700.,740.,900.,1080.,1500.})
    for(bool compact:{false,true})for(bool setup:{false,true}){
        PanelSettings panels;
        for(int id=0;id<paneCount;id++)
        for(int corner=-1;corner<4;corner++)
        for(double dx:{-4700.,-220.,50.,4700.})for(double dy:{-4140.,-112.,90.,4140.}){
            WeatherLayout baseline(w,h,panels,setup,compact,true,true);
            PanelDrag drag;
            int cmd=corner<0?panelMove+id:panelCorner+4*id+corner;
            assert(drag.begin(cmd,200.,250.,baseline,panels));
            drag.update(200.+dx,250.+dy,w,h,panels,compact);
            for(auto size:{std::pair{w,h},std::pair{1180.,700.},std::pair{1920.,1080.}}){
                const double W=size.first,H=size.second;
                WeatherLayout result(W,H,panels,setup,compact,true,true);
                auto inside=[&](auto r){
                    return r.w>0&&r.h>0&&r.x>=15.999&&r.y>=41.999&&r.right()<=W-15.999&&r.top()<=H-77.999;
                };
                for(auto r:result.rect)assert(inside(r));
                auto r=result.nativeSetup();
                assert(inside(r)&&std::abs(r.w/342.-r.h/570.)<1.e-6);
                for(double width:{106.,278.,394.}){
                    auto tools=result.instruments(width);
                    assert(inside(tools)||(tools.x>=540.&&tools.y>=0.&&tools.top()<42.&&tools.right()<=W-230.));
                    for(int i=0;i<paneCount;i++)if(result.visible[i])
                        assert(!result.rect[i].covers(tools.x,tools.y,tools.w,tools.h));
                }
                n++;
            }
        }
    }
    printf("%d panel and window resize combinations passed.\n",n);
}
