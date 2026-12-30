#pragma once
// One survey, one clock. Both the live glider and independent movie cameras
// draw the same locations at the same instant without stepping a second world.
#include "AirActivity.hpp"
#include "BirdActivity.hpp"
#include "WaterActivity.hpp"
#include "PlacesActivity.hpp"
#include <unistd.h>
namespace activity {
struct District {
    Air sky;
    Birds birds;
    Water waterways;
    Places places;
    bool load(const std::string& root){
        auto present=[&](const char* file){return !::access((root+"/Activity/"+file).c_str(),F_OK);};
        if(present("Places.bin")&&!places.load(root))return false;
        if(present("WaterRoutes.bin")&&!waterways.load(root))return false;
        if(present("BirdsHabitat.bin")&&!birds.load(root))return false;
        if(present("AirFlows.bin")&&!sky.load(root))return false;
        return true;
    }
    void draw(Scene& s,double elapsed) const {
        places.quarryMask(s.cam.eye.x,s.cam.eye.y,s.quarry,s.quarryBounds);
        waterways.draw(s,elapsed);
        places.draw(s,elapsed);
    }
};
}
