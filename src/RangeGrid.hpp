#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <vector>

// 4 km tiles of Environment Agency heights referenced to the same local
// metre coordinates as the detailed landscape. Neighbours share a final
// node so a bilinear sample never reads through to the next tile.
struct RangeGrid{
    static constexpr int west=-42000,south=-16000,east=66000,north=44400;
    static constexpr int shoulder=24000,armEast=-13200;
    static constexpr int limbW=2881,limbH=2041;
    std::vector<int16_t> limb;
    static bool inside(double x,double y,double buffer=0.){
        return x>=west+buffer&&x<=east-buffer&&y>=south+buffer&&y<=north-buffer&&
               (x<=armEast-buffer||y<=shoulder-buffer);
    }
    static double outside(double x,double y){
        return std::max({0.,west-x,x-east,south-y,y-north,std::min(x-armEast,y-shoulder)});
    }
    bool loadLimb(std::istream& src){
        std::array<int32_t,5> dims{};
        char magic[8];
        if(!src.read(magic,8)||std::memcmp(magic,"SDNORTH1",8)||
           !src.read((char*)dims.data(),20)||dims!=std::array<int32_t,5>{460000,132000,10,limbW,limbH})return false;
        limb.resize(limbW*limbH);
        if(!src.read((char*)limb.data(),limb.size()*2)||src.peek()!=std::char_traits<char>::eof())return false;
        for(int i=0;i<limbW;i+=2)if(std::abs(height(west+i*10,shoulder)-.1*limb[i])>.11)return false;
        return true;
    }
    // Outside the flyable L, a wider OS Terrain 50 surface supplies the
    // skyline and the windward slope samples. inside() stays authoritative.
    static constexpr int farW=2881,farH=1921;
    std::vector<int16_t> skyline;
    bool loadSkyline(std::istream& src){
        char magic[8];std::array<int32_t,5> dims{};
        if(!src.read(magic,8)||std::memcmp(magic,"SDHILL01",8)||
           !src.read((char*)dims.data(),20)||dims!=std::array<int32_t,5>{442000,74400,50,farW,farH})return false;
        skyline.resize(farW*farH);
        return src.read((char*)skyline.data(),skyline.size()*sizeof(int16_t))&&src.peek()==std::char_traits<char>::eof();
    }
    static constexpr int stride=201,tilesX=27,tilesY=10,cell=20;
    using Tile=std::array<int16_t,stride*stride>;
    std::vector<Tile> tiles;
    bool load(std::istream& src){
        std::array<int32_t,6> coords{};
        char magic[8];
        if(!src.read(magic,8)||std::memcmp(magic,"SDRANGE1",8)||
           !src.read((char*)coords.data(),24)||coords!=std::array<int32_t,6>{460000,92000,20,200,27,10})return false;
        tiles.resize(tilesX*tilesY);
        if(!src.read((char*)tiles.data(),tiles.size()*sizeof(Tile))||src.peek()!=std::char_traits<char>::eof())return false;
        for(int j=0;j<tilesY;++j)for(int i=0;i<tilesX;++i){
            size_t n=j*tilesX+i;
            const auto& t=tiles[n];
            for(int k=0;k<stride;k++){
                if(i&&t[k*stride]!=tiles[n-1][k*stride+200])return false;
                if(j&&t[k]!=tiles[n-tilesX][200*stride+k])return false;
            }
        }
        return true;
    }
    double height(double x,double y)const{
        if(skyline.empty()||inside(x,y))return surveyed(x,y);
        double a=std::clamp((x+60000.)*.02,0.,farW-1.000001);
        double b=std::clamp((y+33600.)*.02,0.,farH-1.000001);
        int u=int(a),v=int(b);a-=u;b-=v;
        auto p=skyline.data()+v*farW+u;
        double z=.1*((1.-b)*(p[0]+a*(p[1]-p[0]))+b*(p[farW]+a*(p[farW+1]-p[farW])));
        double f=outside(x,y)/145.;
        if(f>=1.)return z;
        double inner=surveyed(x,y);
        return inner+(z-inner)*f*f*(3.-2.*f);
    }
    double surveyed(double x,double y)const{
        if(y>shoulder&&!limb.empty()&&x<armEast+4200.){
            double a=std::clamp((x-west)*.1,0.,limbW-1.000001);
            double b=std::clamp((y-shoulder)*.1,0.,limbH-1.000001);
            int u=int(a),v=int(b);
            auto p=limb.data()+v*limbW+u;
            a-=u;b-=v;
            double z=.1*((1.-b)*(p[0]+a*(p[1]-p[0]))+b*(p[limbW]+a*(p[limbW+1]-p[limbW])));
            if(x<=armEast)return z;
            // Outside the elbow, blend both boundaries into the far skirt.
            double t=std::clamp((x-armEast)/std::min(4200.,y-shoulder),0.,1.);
            return z+(surveyed(x,shoulder)-z)*t*t*(3.-2.*t);
        }
        double a=std::clamp((x-west)/cell,0.,5399.999999);
        double b=std::clamp((y-south)/cell,0.,1999.999999);
        int u=int(a),v=int(b);
        const auto& t=tiles[(v/200)*tilesX+u/200];
        auto p=t.data()+(v%200)*stride+u%200;
        a-=u;b-=v;
        return .1*((1.-b)*(p[0]+a*(p[1]-p[0]))+b*(p[stride]+a*(p[stride+1]-p[stride])));
    }
    // The nav display needs a central height and four one-cell neighbours.
    // Share the tile lookup only where the entire stencil lies in one tile
    // and beyond the detailed strip's transition. Keep the usual path for
    // tile edges, map margins and the coastal survey blend.
    bool relief(double x,double y,float& h,float& dx,float& dy)const{
        if(edge(x,y)<70.||x<west+cell||y<south+cell||x>=east-cell||y>=shoulder-cell)return false;
        const double a=(x-west)/cell,b=(y-south)/cell;
        const int u=int(a),v=int(b);
        if(u%200==0||v%200==0||u%200==199||v%200==199)return false;
        const auto p=tiles[(v/200)*tilesX+u/200].data()+(v%200)*stride+u%200;
        auto at=[&](int i,int j){
            auto q=p+i+stride*j;
            double fx=(x+cell*i-west)/cell-(u+i),fy=(y+cell*j-south)/cell-(v+j);
            return .1*((1.-fy)*(q[0]+fx*(q[1]-q[0]))+fy*(q[stride]+fx*(q[stride+1]-q[stride])));
        };
        h=at(0,0);
        dx=.5*(at(1,0)-at(-1,0));
        dy=.5*(at(0,1)-at(0,-1));
        return true;
    }
    static double edge(double x,double y){return std::max({-x,x-24000.,-y,y-9000.,0.});}
};
