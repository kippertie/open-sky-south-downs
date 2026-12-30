#pragma once
namespace gb {
inline constexpr int west=-438000,south=-112200,east=210000,north=907800;
inline constexpr int columns=(east-west)/12000,rows=(north-south)/12000;
inline bool contains(double x,double y,double buffer=0.){
    return x>=west+buffer&&x<=east-buffer&&y>=south+buffer&&y<=north-buffer;
}
inline double outside(double x,double y){
    return std::max({0.,west-x,x-east,south-y,y-north});
}
}
