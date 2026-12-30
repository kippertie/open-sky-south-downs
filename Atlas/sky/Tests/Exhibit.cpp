#include "Exhibit.hpp"
#include "BirdExhibit.hpp"
#include "HerdExhibit.hpp"
#include "PoolBirdExhibit.hpp"
#include "WaterExhibit.hpp"
#include "TrailExhibit.hpp"
#include "PlacesExhibit.hpp"
#include "RoadExhibit.hpp"
#include "RoadRiders.hpp"
#include "RailExhibit.hpp"
#include "AirExhibit.hpp"

bool exhibit::subject(const Specimen& s,Mesh& mesh){
    if(s.group=="bird"){
        if(s.mode<0||s.mode>4)return false;
        return birdshow::draw(mesh,s.type,s.seed,s.cycle,
            {birdshow::Posture(s.mode),unsigned(s.day),{.53,-.42,.73},s.tier});
    }
    if(s.group=="pool")return swimshow::draw(mesh,s.type,s.seed,s.cycle,{unsigned(s.day),{.53,-.42,.73},s.tier});
    if(s.group=="stock"){
        if(s.mode<0||s.mode>3)return false;
        return herdshow::draw(mesh,s.type,s.seed,s.cycle,{herdshow::Posture(s.mode),s.day,
            bool(s.extra&1),s.extra>>2,bool(s.extra&2),s.turn,s.tier});
    }
    if(s.group=="boat"){
        watershow::Setting setting;
        setting.crosswind=s.turn;
        setting.range=s.tier==0?1080.:s.tier==1?419.:s.tier==2?140.:0.;
        setting.heel=s.extra*.001;
        setting.livery=s.mode;
        return watershow::draw(mesh,s.type,s.seed,s.cycle,setting);
    }
    if(s.group=="trail"){
        trailshow::Style style;
        style.tier=s.tier<0?2:s.tier;
        return trailshow::draw(mesh,s.type,s.seed,s.cycle,style);
    }
    if(s.group=="air")return airshow::draw(mesh,s.type,s.seed,s.cycle,s.tier>=0?s.tier:2);
    if(s.group=="rail")return railshow::draw(mesh,s.type,s.seed,s.cycle,s.tier>=0?s.tier:3);
    if(s.group=="ride")return groundfleet::riders::inspect(mesh,s.type,s.seed,s.tier>=0?s.tier:3,s.cycle,s.turn);
    if(s.group=="lorry")return roadshow::heavy(mesh,s.type,s.mode,s.seed,s.cycle,s.turn,s.tier>=0?s.tier:3);
    if(s.group=="rolling")return roadshow::draw(mesh,s.type,s.seed,0.,s.tier>=0?s.tier:3,s.cycle,s.turn);
    if(s.group=="motor")return roadshow::draw(mesh,s.type,s.seed,s.cycle,s.tier>=0?s.tier:3-s.mode);
    if(s.group=="work"){
        workshow::Style style;
        style.tier=s.tier<0?2:s.type>=workshow::characterOffset?s.tier-1:s.tier;
        return workshow::draw(mesh,s.type,s.seed,s.cycle,style);
    }
    return false;
}
