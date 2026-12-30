#pragma once
#include "Cattle.hpp"
#include "Cervid.hpp"
#include "FieldHorse.hpp"
#include "SmallStock.hpp"

namespace grazing {
// At less than a pixel across the flock reads as a scatter of light and
// shade. Avoid building the skeleton or drawing individual legs this far.
inline void farHerd(Mesh& mesh,const Life& animal,Frame frame){
    Form shape(mesh,animal,frame,-1);
    bool small=animal.m==Sheep||animal.m==Caprine;
    bool cow=animal.m==Milk||animal.m==Beef;
    bool deer=animal.m==Deer;
    double len=(small?.533:cow?1.011:deer?.712:.896)*(1.-.147*animal.baby);
    double height=small?.185+animal.fleece*.074:cow?.439:deer?.28:.407;
    double width=small?.157+animal.fleece*.073:cow?.351:deer?.199:.316;
    double z=small?.533:cow?.97:deer?.86:1.126;
    z-=(z-height-.029)*animal.nap;
    C c=animal.shades.main;
    if(pied(animal.type))c=mix(c,animal.shades.patch,
        animal.type==Hereford?.197:animal.type==Galloway?.274:.379);
    V a{-len,0,z+.34*height},b{len,0.,z+.252*height};
    V roof{-.053,0.,z+height},belly{0.,0.,z-height};
    for(double sign:{1.,-1.}){
        V near{-.68*len,width*sign,z},far{.684*len,width*sign,z};
        shape.flat(a,near,roof,c);shape.flat(near,far,roof,c);shape.flat(far,b,roof,c);
        C lower=dim(c,.805);
        shape.flat(a,near,belly,lower);shape.flat(near,far,belly,lower);shape.flat(far,b,belly,lower);
    }
}
inline void drawAnimal(Mesh& out,const Life& a,const Frame& world,int detail){
    if(detail<0){farHerd(out,a,world);return;}
    switch(a.m){
        case Deer:Cervid(out,a,world,detail).draw();break;
        case Pony:FieldHorse(out,a,world,detail).draw();break;
        case Milk:case Beef:Cattle(out,a,world,detail).draw();break;
        case Caprine:case Sheep:SmallStock(out,a,world,detail).draw();break;
        default:break;
    }
}
} // namespace grazing

