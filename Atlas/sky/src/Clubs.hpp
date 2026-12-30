#pragma once
#include "ClubBuildings.hpp"
#include "XCAirfields.hpp"
#include "XCArchitectureMesh.hpp"
#include "AtlasPlacesMesh.hpp"
#include "LaunchLine.hpp"
namespace airdrome {
inline bool install(Scene& scene,const std::string& root,strike::Survey& map){
    auto start=scene.world.size();
    auto data=std::make_shared<Detail>();
    if(!data->singleCab.load(root)||!data->office.load(root,"LaunchOffice.bin")||
       !data->retriever.load(root,"Retriever.bin"))return false;
    data->people.load(root); // Optional. The tailored crew are available without this pack.
    map.region=scene.district.data;
    Build builder{scene,map,*data};Shed shed{};
    std::ifstream survey(root+"/ClubHouses.tsv");
    while(survey>>shed.x>>shed.y>>shed.l>>shed.b>>shed.angle>>shed.h>>shed.kind>>shed.id){
        if(!scene.land.within(shed.x,shed.y)||shed.l<1||shed.b<1||shed.l>180||shed.b>160||
           shed.h<1.||shed.h>36||shed.kind<0||shed.kind>5||shed.id<1||shed.id>57)return false;
        builder.building(shed);
    }
    if(!survey.eof()||data->buildings!=57)return false;
    builder.fit();
    if(!surveyStrips(builder,root))return false;
    line::assemble(builder);
    data->triangles=(scene.world.size()-start)/3;
    fprintf(stderr,"Gliding clubs: %d structures, %d trailers, %d sailplanes, %d tugs, %d light aircraft, %d aircraft on maintenance apron, %zu static triangles\n",
        data->buildings,data->trailers,data->gliders,data->tugs,data->visitors,data->liners,data->triangles);
    scene.clubs=std::move(data);
    xc::architecture::install(builder);
    xc::places::install(builder);
    return true;
}
inline void wind(Scene& scene,double t){
    if(!scene.clubs)return;
    // The caravan sits in different places on wet and dry days.
    // Use the same wind as the sock at the location of its aerial.
    auto& breeze=scene.atmosphere;
    const auto& office=scene.clubs->launch[line::plan(breeze).slot];
    auto mast=office.pennant;
    auto offset=mast-xyz(scene.cam.eye);
    if(offset.dot(offset)<550.*550.&&offset.dot(xyz(scene.cam.front))> -2.){
        auto q=breeze.sample(scene.land,mast.x,mast.y,mast.z,t);
        double v=std::hypot(q.x,q.y),load=v/std::sqrt(v*v+1.9);
        // Keep the phase a continuous function of the flight clock.
        // Multiplying absolute time by the gust speed would strobe when
        // the wind changes. The vane can follow the local flow directly.
        if(offset.dot(offset)<95.*95.){
            auto& t0=office.trailer.pose;
            double rate=std::max(0.,std::min(27.,3.086*breeze.speed-.39));
            double angle=rate*t+.31*std::sin(t*.86)*load;
            Shape cups{scene.moving,Frame(t0.at(1.098,3.415,4.577),angle)};
            cups.enamel=true;
            for(unsigned j=0;j<3;++j){
                double a=2.*pi*j/3.;
                V arm{.092*cos(a),.092*sin(a),0.},cup{-.024*sin(a),.024*cos(a),0.};
                cups.beam({},arm,.005,.005,ink,4);
                cups.beam(arm-cup,arm+cup,.034,.013,ink,7,true);
            }
            Shape vane{scene.moving,Frame(t0.at(1.284,3.415,4.321),std::atan2(q.x,q.y))};
            vane.enamel=true;
            vane.beam({0,-.094,0},{0,.105,0},.007,.006,ink,5);
            vane.tri({0,.105,.043},{0,.035,0},{0,.105,-.047},ink,{1,0,0});
        }
        double sag=std::sqrt(std::max(0.,1.-load*load));
        double phase=t*(3.2+std::min(v,12.)*.85);
        Shape flag{scene.moving,Frame(mast,std::atan2(q.x,q.y)+load*.05*sin(phase*.46))};
        auto cloth=[&](double u,double z){
            return V{.058*load*u*sin(phase-u*5.9),.024+.841*u*load,
                     (1.-.86*u)*.126*z-.77*u*sag+.028*u*load*cos(phase-4.*u)};
        };
        for(int i=0;i<7;++i){
            double u=i/7.,v=(i+1)/7.;
            flag.face(cloth(u,-1),cloth(v,-1),cloth(v,1),cloth(u,1),i==0?snow:Paint{236,77,29});
        }
    }
    int n=0;
    for(auto sock:scene.clubs->socks){
        ++n;auto d=sock.at-xyz(scene.cam.eye);
        if(d.dot(d)>1600.*1600.||d.dot(xyz(scene.cam.front))< -8.)continue;
        auto& w=scene.atmosphere;
        auto q=w.sample(scene.land,sock.at.x,sock.at.y,sock.at.z,t);
        double angle=std::atan2(q.x,q.y),v=std::hypot(q.x,q.y);
        double load=std::clamp(v/6.8,0.,1.),phase=t*(1.24+v*.17)+n*3.13;
        angle+=.048*load*std::sin(phase);
        Shape a{scene.moving,Frame(sock.at,angle)};
        a.beam({0,0,0},{0,.35,0},.028,.026,steel,5);
        auto pt=[&](int i,int j){
            double f=i/7.,theta=j*pi*.25,r=.31-.191*f;
            double q=load*(1.-.26*f*(1.-load));
            double wave=phase-7.4*f;
            double along=.37+2.94*f*q;
            double droop=std::sqrt(std::max(0.,1.-q*q));
            return V{r*std::cos(theta)+f*f*load*.113*std::sin(wave),
                     along+r*std::sin(theta)*droop,-2.96*f*droop+r*std::sin(theta)*q+.081*f*load*std::cos(wave)};
        };
        for(int i=0;i<7;i++)for(int j=0;j<8;j++)
            a.face(pt(i,j),pt(i+1,j),pt(i+1,j+1),pt(i,j+1),i%2?snow:Paint{243,83,26});
    }
}
}
