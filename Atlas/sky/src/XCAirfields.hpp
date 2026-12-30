#pragma once
#include "ClubBuildings.hpp"
#include "XCLandmarks.hpp"
namespace airdrome {
// Inferred paint and markers on mapped centrelines. The flight surface is
// the common terrain mesh. No broad flat plates through the surrounding fields.
inline bool surveyStrips(Build& b,const std::string& root){
    std::ifstream src(root+"/XC/Airfields.tsv");if(!src)return false;
    int type,id,n=0,marked=0,masts=0;
    double x,y,u,v,w;
    while(src>>type>>x>>y>>u>>v>>w>>id){
        if(++n>10000||type<0||type>2||id<0||id>36)return false;
        if(!reach::contains(x,y))continue;
        if(type==0){
            b.windsock(x,y);++masts;continue;
        }
        Strip strip{x,y,u,v,w};
        if(!reach::contains(u,v))continue;
        const double length=strip.length(),half=w*.5;
        if(!(w>=8&&w<80&&length>330.&&length<4300.))return false;
        const size_t first=b.s.world.size();
        Shape ink{b.s.world,Frame({0,0,0})};
        bool lawn=type==1;
        // Short, graded sections hug the same triangulation as the wheel.
        auto at=[&](double a,double r){
            return b.groundAt(strip.east(a,-r),strip.north(a,-r),lawn?.081:.052);
        };
        constexpr Paint white{210,208,194},chalk{228,224,212};
        auto stroke=[&](double a,double r,double l,double width){
            double end=a+l;
            V p=at(a,r-width*.5),q=at(a,r+width*.5);
            while(a<end){
                a=std::min(a+3.,end);
                V s=at(a,r-width*.5),t=at(a,r+width*.5);
                ink.face(p,q,t,s,lawn?chalk:white,{0,0,1});p=s;q=t;
            }
        };
        if(!lawn){
            int count=std::max(1,int((length-190)/53.));
            double step=(length-190.)/count;
            for(int j=0;j<count;j++)stroke(95.+(j+.22)*step,0,step*.56,w>29?.71:.48);
            if(w>25)for(double r:{half-1.,1.-half})stroke(6.,r,length-12.,.34);
        }
        for(int side=0;side<2;side++){
            auto mark=[&](double a,double r,double l,double width){
                stroke(side?length-a-l:a,side?-r:r,l,width);
            };
            if(lawn){
                for(double sign:{-1.,1.}){
                    mark(3.,sign*(half-1),7.,1.8);
                    mark(3.,sign*(half-3.),1.8,4.);
                }
            }else{
                int bars=w>40?6:w>26?4:3;
                double step=(half-1.)/(bars+.5);
                for(double sign:{-1.,1.})for(int i=1;i<=bars;++i)
                    mark(8.,sign*i*step,21.,step*.53);
                if(w>25&&length>1250.)for(double sign:{-1.,1.})
                    mark(length>1850?290.:174.,sign*half*.52,32.,3.8);
            }
            if(!id||w<13)continue;
            // Geometric digits face the approaching aircraft. Use only a
            // surveyed runway pair consistent with the measured axis.
            int label=side?(id+17)%36+1:id;
            constexpr int digits[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
            const double unit=std::min(1.,w/18.);
            for(int d=0;d<2;++d){
                double r=(d?3.8:-3.8)*unit;int bits=digits[d?label%10:label/10];
                for(int i=0;i<7;++i)if(bits&(1<<i)){
                    double base=lawn?16.:42.;
                    if(i==0||i==3||i==6)mark(base+(i==0?15.:i==3?0.:7.5)*unit,r,1.63*unit,5.35*unit);
                    else mark(base+((i==1||i==5)?8.:.5)*unit,r+(i<=2?2.:-2.)*unit,8.*unit,1.42*unit);
                }
            }
        }
        b.finish(first,4600.f,false);++marked;
    }
    std::fprintf(stderr,"XC aerodromes: %d marked strips and %d windsocks\n",marked,masts);
    if(!src.eof()||!n)return false;
    landmarks::install(b);
    return true;
}
}
