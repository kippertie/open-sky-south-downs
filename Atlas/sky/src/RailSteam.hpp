#pragma once
#include "RailGoods.hpp"

namespace groundfleet::trains {
// Southern mixed-traffic 2-6-0 proportions. Shared wheel centres drive
// tyre geometry, crossheads and the distance-based wheel phase.
namespace southern {
constexpr double driver=.9144,pony=.4699;
constexpr double axles[]={.151,2.478,4.867};
constexpr V outlet{6.679,0,3.921};
constexpr P smokebox{39,40,39},goldLeaf{189,153,87},steelBlue{73,80,84},ash{65,65,63};
struct Motion{
    V offset,slider,crank;
    double angle;
};
inline Motion pose(double travel,double s){
    double theta=std::remainder(travel/driver,2*M_PI)+(s>0?0.:M_PI*.5);
    V throwVec{.331*std::sin(theta),0.,.331*std::cos(theta)};
    V pin=V{axles[1],s*1.186,driver}+throwVec;
    double cross=.934;
    double length=3.511;
    double dx=std::sqrt(length*length-(pin.z-cross)*(pin.z-cross));
    return {throwVec,{pin.x+dx,pin.y,cross},pin,theta};
}
}

struct Steam:Goods{
    using Goods::Goods;
    void steamAxle(double x,double r,bool power=false){
        using namespace southern;
        if(!lod||(!power&&lod==1)){
            box({x,0.,r},{r*.922,.866,r},smokebox,blacktop);return;
        }
        int n=lod==3?20:lod==2?12:8;
        rod({x,-.723,r},{x,.723,r},.138,ash,steel);
        for(double s:{-1.,1.}){
            V a{x,.686*s,r};
            rod(a,a+V{0,.131*s,0},r,lod==1?smokebox:steelBlue,steel,n,true);
            if(lod==1)continue;
            rod(a+V{0,.132*s,0},a+V{0,.146*s,0},r*.917,coal,blacktop,n,true);
            rod(a+V{0,.136*s,0},a+V{0,.242*s,0},r*(power?.176:.234),boot,steel,8,true);
            if(!power&&lod==3)for(int i=0;i<7;i++){
                double phi=2.*M_PI*i/7.;
                V p=a+V{0,.151*s,0};
                rod(p,p+V{std::cos(phi),0,std::sin(phi)}*(r*.927),.021,ash,steel,4);
            }
        }
    }
    void barrel(double x,double z,double r,double h,P shade, bool flange=false){
        V a{x,0.,z};
        int n=lod==3?18:lod==2?12:6;
        rod(a,a+V{0,0,h},r,shade,steel,n,true);
        if(lod>=2&&flange){
            rod(a,a+V{0,0,.078},r+.062,smokeTone(),steel,n,true);
            rod(a+V{0,0,h-.088},a+V{0,0,h+.006},r+.05,boot,steel,n,true);
        }
    }
    static P smokeTone(){return southern::smokebox;}
    void heritageEngine(){
        using namespace southern;
        constexpr double beam=.5*consist::mainline-.317;
        // Front underframe and sprung pony. Leave room for the moving
        // coupling and connecting rods outside the wheel centres.
        box({2.704,0.,1.42},{5.037,.659,.298},smokebox,blacktop);
        box({2.813,0.,1.696},{5.365,1.211,.067},body);
        box({7.887,0.,1.294},{.56,.846,.141},frame,blacktop);
        box({beam-.079,0.,1.001},{.089,1.251,.223},red);
        box({7.461,0.,1.109},{.882,.735,.189},smokebox,blacktop);
        box({-1.639,0.,1.229},{1.074,1.147,.164},boot,steel);
        for(double x:axles)steamAxle(x,driver,true);
        steamAxle(6.794,pony);
        // Boiler, smokebox, tapering chimney and top-feed cover.
        int n=lod==3?24:lod==2?16:lod?10:6;
        if(lod<2){
            rod({-1.032,0.,2.468},{5.803,0.,2.468},.867,body,paint,n,true);
            rod({5.719,0.,2.468},{7.497,0.,2.468},.892,smokebox,blacktop,n,true);
            barrel(outlet.x,3.182,.284,.742,coal);
            barrel(3.406,3.112,.334,.581,body);
            if(lod)buffer(beam);
        }else{
            rod({-1.032,0.,2.468},{5.803,0.,2.468},.867,body,paint,n,true);
            rod({5.719,0.,2.468},{7.374,0.,2.468},.898,smokebox,blacktop,n,true);
            rod({7.372,0.,2.468},{7.502,0.,2.468},.796,coal,blacktop,n,true);
            rod({7.494,0.,2.468},{7.576,0.,2.468},.654,smokebox,blacktop,n,true);
            barrel(outlet.x,3.251,.257,.677,coal,true);
            barrel(3.406,3.112,.346,.492,body);
            barrel(3.406,3.591,.308,.076,body);
            barrel(3.406,3.658,.256,.048,body);
            barrel(.481,3.178,.28,.185,goldLeaf);
            for(double x:{-.041,1.447,2.779,4.529,5.612})
                rod({x-.032,0,2.468},{x+.032,0,2.468},.879,tint(body,.673),steel,n);
            rod({7.551,0.,2.468},{7.656,0.,2.468},.117,sill,steel,8,true);
            rod({7.644,-.191,2.468},{7.644,.193,2.468},.032,tin,steel,5,true);
            rod({7.654,0,2.468},{7.654,-.129,2.199},.023,sill,steel,5);
            for(double d:{-.56,.52})rod({7.536,-.377,2.479+d},{7.536,.381,2.479+d},.033,boot,steel);
            end(7.598,-.213,.213,2.775,2.912,coal,blacktop);
            for(int j=0;j<5;j++)end(7.615,-.169+j*.075,-.128+j*.075,2.803,2.89,cool);
            buffer(beam);
            for(double y:{-.091,.091})rod({.468,y,3.336},{.466,y,3.541},.052,brassTint(),steel,7,true);
            rod({3.406,0,3.383},{.566,0,3.284},.034,boot,steel);
        }
        // Open-backed footplate and an arched, slightly overhanging roof.
        box({-1.597,0.,1.851},{1.021,1.242,.531},body);
        box({-.674,0.,2.619},{.076,1.246,.896},body);
        for(int i=0;i<(lod?8:2);i++){
            auto roof=[&](int j){return 2.*j/(lod?8:2)-1.;};
            double a=roof(i),b=roof(i+1);
            double za=3.947-.357*a*a,zb=3.947-.357*b*b;
            polygon({-2.774,1.392*a,za},{-.43,1.392*a,za},{-.43,1.392*b,zb},{-2.774,1.392*b,zb},coal,blacktop);
            for(double x:{-2.629,-.483})
                polygon({x,1.306*a,3.49},{x,1.306*b,3.49},{x,1.306*b,zb},{x,1.306*a,za},body);
        }
        box({-1.853,0.,3.937},{.423,.473,.042},ash,steel);
        // Independent six-wheel tender and drawbar. The coal follows a
        // low irregular ridge, leaving the rear water filler exposed.
        box({-5.714,0.,1.024},{2.741,1.155,.177},smokebox,blacktop);
        box({-5.621,0.,1.746},{2.545,1.231,.655},body);
        box({-5.639,0.,2.473},{2.537,1.159,.103},coal,blacktop);
        box({-beam+.045,0.,1.027},{.06,1.259,.174},red);
        box({-2.79,0.,1.099},{.586,.352,.146},coal,blacktop);
        for(double x:{-7.415,-5.634,-3.856})steamAxle(x,.491);
        if(lod)buffer(-beam);
        if(lod>=2){
            barrel(-7.704,2.527,.273,.116,boot,true);
            int count=lod==3?21:8;
            for(int i=0;i<count;i++){
                auto coalAt=[&](int k,int u){
                    double q=double(k)/count;
                    return V{-7.147+q*3.871,.342*u,2.559+(.433+.129*uniform(3691+k*311+u))*
                          std::sin(M_PI*q)*(1.-u*u/9.)};
                };
                for(int u=-3;u<3;u++)
                    polygon(coalAt(i,u),coalAt(i+1,u),coalAt(i+1,u+1),coalAt(i,u+1),tint(coal,.672+.466*uniform(i*56+u)),blacktop);
            }
        }
        for(double s:{1.,-1.}){
            box({-1.581,s*1.271,2.663},{.998,.051,.899},body);
            box({-5.616,s*1.242,2.146},{2.609,.033,.756},body);
            box({-7.987,s*1.223,2.78},{.155,.102,.173},body);
            box({-5.621,s*1.221,2.946},{2.627,.056,.066},tint(body,.789));
            box({6.745,1.086*s,.962},{.711,.257,.373},smokebox,blacktop);
            if(lod){
                insert(s*1.332,-2.506,-1.746,2.072,3.508,.107,frame,blacktop);
                insert(s*1.334,-1.624,-.794,2.579,3.441,.183,screen,glass);
                insert(s*1.352,-1.573,-.866,2.661,3.362,.107,glazing,glass);
                cheek(s*1.349,-2.514,-.67,2.007,2.044,goldLeaf);
                endPlate(-.584,s*.891-.218,s*.891+.218,2.739,3.404,.157,glazing,glass);
                if(lod==1){
                    box({2.513,s*1.038,.897},{2.417,.067,.062},rail,steel);
                    cheek(1.05*s,5.477,7.273,1.748,2.731,smokebox,blacktop);
                    continue;
                }
                for(double z:{1.491,2.783})cheek(1.281*s,-8.101,-3.142,z,z+.024,goldLeaf);
                for(double x:{-8.113,-3.154})cheek(1.281*s,x,x+.026,1.491,2.811,goldLeaf);
                for(double x:{-7.415,-5.634,-3.856}){
                    box({x,s*.992,.588},{.186,.113,.157},frame,blacktop);
                    box({x,s*.949,.818},{.574,.08,.073},boot,steel);
                }
                rod({-.665,.892*s,2.723},{7.138,.93*s,2.723},.032,sill,steel);
                for(double x:{-.309,.544,2.2,3.88,5.682,6.91})
                    rod({x,.756*s,2.702},{x,.912*s,2.726},.021,tin,steel);
                // Cylinder, steam pipe, motion slide and deflectors.
                rod({7.367,1.076*s,.961},{7.528,1.076*s,.961},.25,boot,steel,10,true);
                rod({5.256,1.174*s,.733},{6.335,1.174*s,.733},.044,rail,steel);
                rod({6.612,.66*s,2.35},{6.816,1.069*s,1.123},.119,frame,steel,7);
                polygon({5.359,1.051*s,1.68},{7.455,1.051*s,1.68},
                        {7.222,1.051*s,2.867},{5.517,1.051*s,2.655},smokebox,blacktop);
                for(double x:{-2.367,7.748}){
                    for(int j=0;j<3;j++)box({x,1.199*s,.41+j*.332},{.254,.139,.033},boot,steel);
                    rod({x-.161,1.256*s,.398},{x-.161,1.256*s,1.45},.038,boot,steel);
                }
                box({beam-.148,s*.764,1.367},{.089,.118,.177},ivory,steel);
                rod({beam-.061,s*.764,1.384},{beam+.014,s*.764,1.384},.096,ivory,lens,6,true);
                rod({8.009,1.01*s,1.491},{8.009,1.01*s,1.934},.026,boot,steel);
            }
            if(lod>=2){
                // The wheel arches leave the upper part of the rim visible.
                for(double x:axles)for(int j=0;j<7;j++){
                    auto rim=[&](int i,double y,double r){
                        double t=.824+(M_PI-1.648)*i/7.;
                        return V{x+r*std::cos(t),y*s,.9144+r*std::sin(t)};};
                    polygon(rim(j,.714,.992),rim(j,.959,.992),rim(j+1,.959,.992),rim(j+1,.714,.992),body);
                    polygon(rim(j,.971,.992),rim(j,.971,.929),rim(j+1,.971,.929),rim(j+1,.971,.992),body);
                }
                rod({6.,.711*s,3.036},{7.329,.704*s,3.067},.039,ash,steel);
                for(double x:{-2.511,-1.714})rod({x,1.337*s,1.487},{x,1.337*s,2.88},.025,rail,steel);
                box({-1.186,1.336*s,2.283},{.291,.023,.111},falun);
                for(int i=0;i<4;i++)cheek(1.367*s,-1.353+i*.093,-1.298+i*.093,2.249,2.334,tin);
            }
        }
    }
    static P brassTint(){return {177,142,78};}

    void coach(){
        constexpr double a=consist::heritageCoach*.5-.308,w=1.352;
        constexpr double pivot=consist::suspension(Heritage,1);
        bottom(a,pivot);
        Section b{-a,w,.974,3.668},e{a,w,.974,3.668};
        envelope(b,e,band,boot);closeEnd(b,-1,frame);closeEnd(e,1,frame);
        gangway(-a,.764,1.051,3.083);gangway(a,.764,1.051,3.083);
        int compartments=8;
        double spacing=(2.*a-2.678)/compartments;
        for(double s:{-1.,1.}){
            double y=w*s;
            cheek(y+s*.008,-a+.051,a-.051,1.927,3.065,pane);
            if(!lod){cheek(y+s*.02,-a+.229,a-.229,2.013,2.981,glazing,glass);continue;}
            cheek(y+s*.019,-a+.09,a-.09,1.883,1.911,brassTint());
            cheek(y+s*.023,-a+.063,a-.059,3.014,3.057,brassTint());
            for(double d:{-1.,1.}){
                double u=(a-.719)*d;
                insert(y+s*.027,u-.402,u+.402,1.107,3.051,.026,tint(band,.671));
                insert(y+s*.036,u-.369,u+.369,1.124,3.024,.019,band);
                insert(y+s*.043,u-.323,u+.323,1.974,2.967,.039,pane);
                insert(y+s*.051,u-.271,u+.271,2.013,2.913,.059,glazing,glass);
                if(lod>=2){
                    rod({u-.161,y+s*.071,1.808},{u+.044,y+s*.071,1.808},.028,brassTint(),steel);
                    box({u,y,.859},{.477,.117,.038},boot,steel);
                    rod({u+d*.469,y+s*.051,1.174},{u+d*.469,y+s*.051,2.167},.024,tin,steel);
                }
            }
            for(int i=0;i<compartments;i++){
                double x=-a+1.341+i*spacing;
                insert(y+s*.017,x+.129,x+spacing-.106,2.039,2.977,.066,frame,blacktop);
                if(lod>=2){
                    insert(y+s*.024,x+.162,x+spacing-.134,2.092,2.936,.053,glazing,glass);
                    cheek(y+s*.034,x+.117,x+spacing-.084,2.683,2.726,pane);
                    for(double q:{.319,.694})
                        cheek(y+s*.032,x+q*spacing,x+q*spacing+.041,2.73,2.942,pane);
                    // One face has the corridor. Draw compartment dividers
                    // and occasional curtains on the opposite side.
                    if(s>0.){
                        cheek(y+s*.026,x-.02,x+.012,1.184,3.012,tint(band,.708));
                        if(i%3==0)cheek(y+s*.031,x+.159,x+.294,2.11,2.657,{119,95,71});
                    }
                }
            }
            box({0.,s*1.243,1.054},{a-.071,.115,.051},boot,steel);
        }
        if(lod){
            for(double s:{1.,-1.})buffer(a*s);
            for(int j=0;j<compartments;j++){
                double x=-a+1.341+(j+.5)*spacing;
                rod({x,0.,3.634},{x,0.,3.738},.12,frame,steel,6,true);
                box({x,0.,3.747},{.173,.113,.033},boot,steel);
            }
        }
    }
};

inline void drivingGear(Mesh& out,Placement base,double along,const Finish& colour,bool close=true){
    using namespace southern;
    Form gear(1);
    for(double side:{1.,-1.}){
        auto motion=pose(along,side);
        double y=1.069*side;
        for(double x:axles){
            V centre{x,.941*side,driver};
            V pin=centre+motion.offset;
            gear.rod(centre,pin,.087,ash,steel,5);
            gear.rod(pin,pin+V{0.,side*.184,0.},.084,tin,steel,6,true);
            if(close){
                // Thin rotating spokes and a short counterweight behind
                // the coupling bar. Fixed hubs sit on the same centres.
                V hub{x,.846*side,driver};
                for(int j=0;j<14;j++){
                    double a=motion.angle+j*(M_PI/7.);
                    V spoke{std::sin(a),0.,std::cos(a)};
                    gear.rod(hub+spoke*.15,hub+spoke*.84,.031,boot,steel,3);
                    if(j>=6&&j<=8)gear.rod(hub+spoke*.55,hub+spoke*.789,.103,smokebox,blacktop,4);
                }
            }
        }
        gear.rod(V{axles[0],y,driver}+motion.offset,V{axles[2],y,driver}+motion.offset,.061,tin,steel,6);
        gear.rod(motion.crank-V{0,.126*side,0},motion.crank,.096,boot,steel,6,true);
        gear.rod(motion.crank,motion.slider,.077,rail,steel,6);
        gear.box(motion.slider,{.127,.087,.117},boot,steel);
        gear.rod(motion.slider,{6.849,side*1.186,.934},.048,tin,steel,6);
    }
    base.add(out,gear.parts,colour);
}
} // namespace groundfleet::trains
