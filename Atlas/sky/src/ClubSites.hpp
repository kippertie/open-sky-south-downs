#pragma once
#include <algorithm>
#include <cmath>
// Local ENU metres. Alignment follows the mapped strip, not the magnetic number.
namespace airdrome {
struct Strip {
    double x,y,endX,endY,width;
    double dx()const{return endX-x;}
    double dy()const{return endY-y;}
    double length()const{return std::hypot(dx(),dy());}
    double heading()const{return std::atan2(dx(),dy());}
    double along(double X,double Y)const{return ((X-x)*dx()+(Y-y)*dy())/length();}
    double across(double X,double Y)const{return ((Y-y)*dx()-(X-x)*dy())/length();}
    double east(double u,double v)const{return x+(dx()*u-dy()*v)/length();}
    double north(double u,double v)const{return y+(dy()*u+dx()*v)/length();}
    bool inside(double X,double Y,double extra=0.)const{
        double u=along(X,Y);
        return u>=-extra&&u<length()+extra&&std::abs(across(X,Y))<=width*.5+extra;
    }
};
inline constexpr Strip lasham{-35073.9,35501.5,-33370.6,35660.5,45.8};
inline constexpr Strip parham{5166.3,6762.85,5532.15,7207.85,129.};
inline constexpr Strip ringmer{45736.,5859.,46442.,6238.,104.};
inline constexpr Strip bognor{-7589.2,-7186.7,-7234.2,-6702.,18.};
inline constexpr Strip lecNorth{-7218.5,-6808.4,-7175.7,-6439.6,27.};
inline constexpr Strip odiham{-28996.4,40893.4,-27173.5,40836.1,45.};
inline constexpr Strip goodwood{-15009.4,-146.4,-14148.8,-1106.5,31.};
inline constexpr Strip goodwoodNE{-14931.1,-749.1,-14228.9,-268.6,30.};
inline constexpr Strip goodwoodE{-14873.8,-225.,-14192.4,-369.5,30.};
inline constexpr Strip shoreham{17821.1,-3090.5,18175.1,-2133.4,18.};
inline constexpr Strip shorehamG{17983.5,-2801.6,18192.4,-2236.4,23.};
inline constexpr Strip shorehamNE{18099.7,-2780.4,18577.1,-2524.1,25.};
inline constexpr Strip shorehamSE{18187.4,-2303.6,18615.2,-2586.9,18.};
inline constexpr Strip crossNE{-34541.,35060.,-33818.,35760.,44.};
inline constexpr Strip crossNW{-34192.,34795.,-34659.,35704.,44.};
// Clearance tests apply to the maintained grass, not the surrounding crops.
struct Bounds {int west,south,east,north;};
inline constexpr Bounds bounds[]={
    {-35352,34720,-33048,36144},{4780,6436,5896,7364},{45536,5735,46656,6663},
    {-7788,-7540,-7052,-6220},{-29216,40016,-26848,41936},
    {-15480,-1312,-13880,64},{17416,-3312,18856,-1840}
};
inline bool tile(int x,int y){
    // 600 m page plus its two 5 m survey gutters at each edge.
    for(auto a:bounds)if(x<a.east+10&&x+610>a.west&&y<a.north+10&&y+610>a.south)return true;
    return false;
}
inline int club(double x,double y){
    int index=0;
    for(auto a:bounds){
        ++index;if(x>a.west&&x<a.east&&y>a.south&&y<a.north)return index;
    }
    return 0;
}
inline bool paved(double x,double y){
    switch(club(x,y)){
        case 1:return lasham.inside(x,y);
        case 4:return bognor.inside(x,y);
        case 5:return odiham.inside(x,y);
        case 7:return shoreham.inside(x,y);
        default:return false;
    }
}
inline bool mown(double x,double y){
    switch(club(x,y)){
        case 1:{
            double a=lasham.along(x,y),b=lasham.across(x,y);
            if(a<0.||a>lasham.length())return false;
            double south=std::min({157.,1.35*a+19.,.56*(lasham.length()-a)+18.});
            double north=std::min({131.,.39*a+33.,.32*(lasham.length()-a)+41.});
            return b>=-south&&b<=north;
        }
        case 2:{
            if(parham.inside(x,y,4.))return true;
            double a=parham.along(x,y),b=parham.across(x,y);
            return a> -84.&&a<502.&&b<63.&&b> -122.;
        }
        case 3:return ringmer.inside(x,y)||Strip{45733.,5855.,46440.,6004.,94.}.inside(x,y);
        case 4:{
            double u=bognor.along(x,y),v=bognor.across(x,y);
            return lecNorth.inside(x,y,3.)||(u> -110.&&u<bognor.length()+140.&&v>=-40.&&
                   (v<=-10.||(v<=19.&&u>0.&&u<bognor.length())));
        }
        case 5:{
            double u=odiham.along(x,y),v=odiham.across(x,y);
            return (u>121.&&u<1211.&&v>=-206.&&v<=-57.)||
                   (u>=0.&&u<=odiham.length()&&std::abs(v)<74.);
        }
        case 6:return goodwood.inside(x,y,8.)||goodwoodNE.inside(x,y,8.)||goodwoodE.inside(x,y,8.);
        case 7:return shoreham.inside(x,y,16.)||shorehamG.inside(x,y,4.)||
                      shorehamNE.inside(x,y,4.)||shorehamSE.inside(x,y,4.);
        default:return false;
    }
}
inline bool customBuilding(double x,double y){
    switch(club(x,y)){
        case 1:return (x> -34836.&&x< -34644.&&y>35138.&&y<35312.)||
                      (x> -34519.&&x< -34393.&&y>35753.&&y<35832.)||
                      (x> -34259.&&x< -34161.&&y>35784.&&y<35815.);
        case 2:return (x>4960.&&x<5070.&&y>6815.&&y<6910.)||
                      (x>5347.&&x<5401.&&y>6691.&&y<6724.);
        case 3:return x>46204.&&x<46346.&&y>6324.&&y<6395.;
        case 4:return bognor.inside(x,y,22.)||mown(x,y);
        case 5:return mown(x,y);
        case 6:return (x> -14428.&&x< -14197.&&y> -866.&&y< -423.)||mown(x,y);
        case 7:return mown(x,y)||(x>17999.&&x<18126.&&y> -3047.&&y< -2978.)||
            (x>18123.&&x<18598.&&std::abs(y+2849.-(x-18470.)*.297)<53.);
        default:return false;
    }
}
struct Stand {double x,y,h;int colour;};
inline constexpr Stand apron[]={
    // Maintenance traffic varies, but stands always sit on concrete.
    {-34857.,35360.,.94,1},{-34855.,35256.,3.21,7},{-34662.,35343.,5.04,3},
    {-34609.,35280.,4.22,10},{-34789.,35143.,2.86,5}
};
inline bool onStand(double x,double y){
    if(x< -34920||x> -34558||y<35050||y>35400)return false;
    for(auto& a:apron){
        double dx=x-a.x,dy=y-a.y;
        if(dx*dx+dy*dy<22.*22.)return true;
    }
    return false;
}
inline bool furnishedParking(double x,double y){
    return (x> -35042.&&x< -34543.&&y>35047.&&y<35416.)||
           (x> -35064.&&x< -33281.&&y>35730.&&y<35922.);
}
inline bool keepClear(double x,double y){
    int i=club(x,y);if(!i)return false;
    if(i==1){
        if(x> -34961.&&x< -34545.&&y>35070.&&y<35444.)return true;
        if(x> -34639.&&x< -34394.&&y>35717.&&y<35831.)return true;
        if(x> -34092.&&x< -33281.&&y>35735.&&y<35845.)return true;
        if(x> -33850.&&x< -33584.&&y>35210.&&y<35368.)return true;
    }
    if(i==3&&x>46192.&&x<46333.&&y>6276.&&y<6365.)return true;
    if(i==4&&bognor.along(x,y)>84.&&bognor.along(x,y)<280.&&
       bognor.across(x,y)> -78.&&bognor.across(x,y)<12.)return true;
    if(i==5&&x> -28802.&&x< -28468.&&y>40628.&&y<40739.)return true;
    if(i==6&&x> -14397.&&x< -14227.&&y> -755.&&y< -442.)return true;
    if(i==7&&x>18104.&&x<18608.&&y< -2686.&&y> -2918.+(x-18470.)*.297)return true;
    return customBuilding(x,y)||mown(x,y);
}
}
