#include "../src/Scene.hpp"
#include <cassert>
#include <cstdio>

// Every point which can reach a specialised program must be on the
// correct side of the survey transition, off the coast and off-airfield.
int main(){
    assert(Piece::terrainFor(10600,3900,10900,4200)==Piece::Inland);
    assert(Piece::terrainFor(30600,4800,31200,5400)==Piece::East);
    assert(Piece::terrainFor(4500,6000,6000,7800)==Piece::Terrain);
    assert(Piece::terrainFor(10800,2200,11400,4000)==Piece::Terrain);
    assert(Piece::terrainFor(23200,3300,24700,4000)==Piece::Terrain);
    int inland=0,east=0;
    for(int y=-16000;y<44000;y+=100)for(int x=-42000;x<66000;x+=100){
        int surface=Piece::terrainFor(x,y,x+600,y+600);
        if(surface==Piece::Terrain)continue;
        assert(surface==Piece::Inland||surface==Piece::East);
        if(surface==Piece::Inland)++inland;
        else ++east;
        for(int j=y;j<=y+600;j+=50)for(int i=x;i<=x+600;i+=50){
            assert(elements::airside(i,j).u<0);
            assert(j>=3000);
            int edge=std::max({-i,i-24000,-j,j-9000});
            if(surface==Piece::Inland)assert(edge<=-600);
            else assert(edge>=600&&i>=24600&&i<=44400&&j<=22800);
        }
    }
    graphics::Delivery d;
    d.queued=3;
    d.presented(5.0);d.presented(0.);d.presented(5.05);
    assert(!d.queued&&d.count==1&&std::abs(d.period[0]-.05)<1.e-7);
    d.presented(0.);
    assert(!d.queued&&d.count==1);
    printf("Woodland: %d inland and %d eastern boxes verified, delivery accounting passed.\n",inland,east);
}
