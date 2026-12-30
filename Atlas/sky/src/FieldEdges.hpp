#pragma once
#include "Ridge.hpp"

// Supplementary OSM detail. Keep regional line order and all vehicle indexes
// unchanged. Use the explicit surface tag rather than an access classification.
namespace ridge {
inline void fieldEdges(Scene& s,const std::string& root){
    std::ifstream in(root+"/GroundEdges.txt");
    int count; std::string sig;
    if(!(in>>sig>>count)||sig!="SDE1"||count<0||count>40000)return;
    struct Edge { XY a,b;int type; };
    Grid image(s.ground.w,s.ground.h);
    std::vector<std::vector<Edge>> bins(cols*rows);
    int paths=0,boundaries=0;
    for(int i=0;i<count;++i){
        int type,k,n;
        if(!(in>>type>>k>>n)||type<1||type>9||k<0||k>3||n<2||n>2048)return;
        if(type<5)paths++;else boundaries++;
        XY a{};
        for(int q=0;q<n;++q){
            XY b{};
            if(!(in>>b.x>>b.y)||!(b.x>=0&&b.x<24000&&b.y>=0&&b.y<9000))return;
            if(q>0){
                if(type<5){
                    constexpr Vec3 shade[]={{},{144,147,91},{146,122,91},{179,163,137},{116,115,112}};
                    float w=k==3?1.9f:k==2?1.24f:.83f;
                    image.stroke(a,b,w+1.12f,[&](int p,float d){
                        float f=std::min(.64f,sat((w+1.12f-d)*.36f));
                        paint(s.ground.pixels[p],scaled(shade[type],.92f+.16f*grain(p)),f);
                    });
                }else{
                    bool wall=type<=6;
                    image.stroke(a,b,1.42f,[&](int p,float d){
                        paint(s.ground.pixels[p],wall?Vec3{96,87,75}:Vec3{63,69,46},
                              (1.42f-d)*(wall?.31f:.17f));
                    });
                    float length=(b-a).length();
                    int pieces=std::max(1,int(std::ceil(length/(wall?5.5f:4.3f))));
                    if(length>.25f)for(int j=0;j<pieces;j++){
                        XY start=a+(b-a)*(float(j)/pieces),end=a+(b-a)*(float(j+1)/pieces);
                        XY p=(start+end)*.5f;
                        if(!wall&&(p.x<7200||p.x>16900||p.y<2350||p.y>5800))continue;
                        bins[cellOf(p)].push_back({start,end,type});
                    }
                }
            }
            a=b;
        }
    }
    for(int i=0;i<cols*rows;i++){
        int first=int(s.world.size());
        for(auto e:bins[i]){
            XY dir=e.b-e.a;dir=dir*(1.f/dir.length());
            float za=landZ(s.land,e.a),zb=landZ(s.land,e.b);
            XY normal=dir.left();
            auto shape=[&](XY a,XY b,float z0,float z1,float base,float top,float radius,Vec3 c){
                auto v=[&](XY p,float z,float f){p=p+normal*(f*radius);return Vec3{p.x,p.y,z};};
                Vec3 A=v(a,z0+base,1),B=v(b,z1+base,1),C=v(b,z1+base,-1),D=v(a,z0+base,-1),
                     E=v(a,z0+top,1),F=v(b,z1+top,1),G=v(b,z1+top,-1),H=v(a,z0+top,-1);
                quad(s.world,B,A,E,F,c);quad(s.world,D,C,G,H,c);
                quad(s.world,A,D,H,E,c);quad(s.world,C,B,F,G,c);
                quad(s.world,E,H,G,F,scaled(c,1.16f));
            };
            if(e.type<=6){
                float d=.87f+.22f*grain(unsigned(e.a.x)+unsigned(e.a.y)*4357);
                shape(e.a,e.b,za,zb,-.19f,e.type==6?.86f:1.18f,.166f,
                      scaled(e.type==6?Vec3{134,131,115}:Vec3{147,126,109},d));
            }else{
                auto metal=e.type==9,wire=e.type==8;
                if(!(e.a.x>9310&&e.a.x<14990&&e.a.y>3010&&e.a.y<4790))
                    shape(e.a-dir*.067f,e.a+dir*.067f,za,za,-.11f,1.17f,.067f,
                          metal?Vec3{86,90,89}:Vec3{111,97,76});
                // Wire disappears into its colour stroke to minimise subpixel noise.
                if(!wire)for(float h:{.38f,.87f})
                    shape(e.a,e.b,za,zb,h,h+.108f,.04f,metal?Vec3{89,99,97}:Vec3{144,123,91});
            }
        }
        finish(s,i,first,380.f,125);
    }
    std::fprintf(stderr,"Surface-tagged paths %d, typed boundary lines %d\n",paths,boundaries);
}
}
