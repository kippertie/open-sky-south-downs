#pragma once
#include "RoadRiders.hpp"
#include "RoadFleet.hpp"
namespace groundfleet::road {
#include "ChassisFit.hpp"
template<class Deck>
inline Placement trailerFrame(const Placement& base,V course,const Land& land,const Deck& deck,double range){
    constexpr double pin=1.19,span=9.082;
    const V hook=base.point({-1.81,0.,pin});
    if(course.dot(course)<.75)course=V{base.f.x,base.f.y,0}.unit();
    V left{-course.y,course.x,0.};
    V bogie=hook-course*span;
    double rear;
    auto height=[&](V q){return deck.height(land,q.x,q.y);};
    if(range<507.){
        double a=height(bogie+left*1.03),b=height(bogie-left*1.03);
        rear=(a+b)*.5;
        left.z=std::clamp((a-b)/2.06,-.185,.185);
    }else rear=height(bogie);
    // Height of a pin mounted perpendicular to a pitched, banked bed.
    // Reproject to road height so a steep hill cannot lift the bogie.
    const double slope=(hook.z-pin+.007-rear)/span;
    const double pinHeight=pin*std::sqrt(1.+slope*slope+left.z*left.z);
    course.z=std::clamp((hook.z-pinHeight+.007-rear)/span,-.235,.235);
    course=course.unit();
    V up=course.cross(left).unit();
    left=up.cross(course).unit();
    return {hook-up*(pin),course,left,up,base.opacity,base.viewer};
}
inline int grade(Model m,double metres,bool fine){
    if(longBody(m))return metres<58.?3:metres<173.?2:metres<577.?1:0;
    if(!cars::light(m))return metres<65.?3:metres<151.?2:metres<449.?1:0;
    return fine&&metres<29.?3:metres<103.?2:metres<361.?1:0;
}
template<class Deck>
inline Placement cab(Mesh& out,const Land& land,const Deck& deck,V p,V dir,Model m,
        int i,int level,Finish c,double range,double fade,const Vec3* viewer,Mesh* prints=nullptr,
        double travel=0.,double speed=0.){
    Placement self{};
    bool light=cars::light(m);
    if(light){
        const auto& profile=cars::get(m,i);
        self=mount(land,deck,p,dir,profile.base*.5,profile.width*.439,range,fade);
        self.p.z-=.016;
    }else self=onDeck(dimensions(m,i),land,deck,p,dir,range,fade);
    self.viewer=viewer;
    RoadContact<Deck> shade{prints,land,deck,self,range};
    if(shade){
        if(light){
            const auto& profile=cars::get(m,i);
            double axle=profile.base*.5,width=profile.width*.439;
            shade.spot(0,0,axle+.744,width+.192,.231);
            for(double x:{-axle,axle})shade.tread(x,width,profile.rim);
        }else tyreContact(dimensions(m,i),shade);
    }
    auto& fleet=stock();
    auto& src=fleet.body[int(m)][i][level];
    size_t begin=out.size();
    self.add(out,src,c);
    if(light&&level>1&&self.opacity>0.&&!c.parked)
        fleet.wheels[int(m)][i][level].rotate(out,begin,src,self,cars::get(m,i),travel,speed);
    if(!light&&level==3&&!c.parked)
        fleet.hubs[int(m)][i].turn(out,begin,src,self,travel,speed);
    return self;
}
template<class Deck>
inline void draw(Mesh& out,const Land& land,const Deck& deck,V p,V dir,const Actor& actor,
                 uint32_t id,double time,double range,double fade,bool fine,double zoom,const Vec3* viewer=nullptr,Mesh* prints=nullptr){
    Model m=actor.model;
    if(m==Motorcycle){
        if(range<590.)riders::draw(out,land,deck,p,dir,false,id,range,
            fade*std::clamp((590.-range)/120.,0.,1.),time,zoom*(fine?1.:1.55),viewer,actor.bank,prints);
        return;
    }
    if(m<=Legacy||m>SUV)return;
    double view=range*zoom*(fine?1.:1.55);
    int level=grade(m,view,fine);
    int i=trim(m,actor.variant);
    auto c=colours(m,id,time,i);
    auto self=cab(out,land,deck,p,dir,m,i,level,c,range,fade,viewer,prints,actor.progress,actor.speed);
    const auto& shapes=stock();
    if(m==Semi){
        auto rearDeck=deck;
        rearDeck.course=actor.trailer;
        auto rear=trailerFrame(self,actor.trailer,land,rearDeck,range);
        RoadContact<Deck> shade{prints,land,rearDeck,rear,range};
        tyreContact(dimensions(m,i,true),shade);
        auto start=out.size();
        rear.add(out,shapes.trailer[i][level],c);
        if(level==3)shapes.bogie[i].turn(out,start,shapes.trailer[i][level],rear,actor.progress,actor.speed);
    }
}
} // namespace groundfleet::road
