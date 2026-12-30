#include "XCDomain.hpp"
#include <cassert>
#include <random>
#include <limits>
#include <cstdio>
#include <cmath>
static double reference(double x,double y){
    double d=1.e12;
    for(auto p:xc::blocks){
        int x0=p.e-502000,y0=p.n-108000;
        d=std::min(d,std::max({0.,x0-x,x-x0-xc::step,y0-y,y-y0-xc::step}));
    }
    return d;
}
int main(){
    std::mt19937 gen(45127);
    size_t tested=0;
    for(auto p:xc::tiles){
        double x=p.e-502000,y=p.n-108000;
        for(double i:{0.,12000.-.00001})for(double j:{0.,12000.-.00001}){
            auto k=xc::index(x+i,y+j);assert(k>=0&&k<int(xc::tiles.size()));
            assert(xc::tiles[k].e==p.e&&xc::tiles[k].n==p.n);
        }
    }
    for(int k=0;k<50000;++k){
        double x=xc::west+std::uniform_real_distribution<double>(-40000,xc::east-xc::west+40000)(gen);
        double y=xc::south+std::uniform_real_distribution<double>(-40000,xc::north-xc::south+40000)(gen);
        if(k%2==0)y=xc::south+12000.*(gen()%(xc::rows+1));
        if(k%3==0)x=xc::west+12000.*(gen()%(xc::columns+1));
        double r=1+gen()%2000;
        if(k%7==0)x+=r;
        if(k%11==0)y-=r;
        double expected=reference(x,y);
        assert(std::abs(expected-xc::outside(x,y))<.000001);
        assert((expected==0.)==xc::contains(x,y));
        assert((expected<=r)==xc::contains(x,y,-r));
        bool inside=true;
        for(double dx:{-r,r})for(double dy:{-r,r})if(reference(x+dx,y+dy)!=0.)inside=false;
        assert(inside==xc::contains(x,y,r));
        ++tested;
    }
    printf("Checked %zu domain points and %zu tile origins.\n",tested,xc::tiles.size());
}
