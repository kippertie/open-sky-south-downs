#pragma once
// Interface to a private, nonactivating instance of the actual flight
// controller. No captures of the user's desktop or saved flights.
#include "Scene.hpp"
struct FilmStage;
struct FilmPlan {
    std::string name;
    char mode;
    double x,y,z,heading,pitch,fov,distance,sweep,clock,span;
    Weather weather;
    double gate=16./9.;
};
Scene* filmScene(FilmStage*&);
void startFilmScene(FilmStage&,const FilmPlan&);
void filmWeather(FilmStage&,double);
void filmFlight(FilmStage&,Session&);
void filmOverlay(FilmStage&,double,uint8_t*,int,int);
void closeFilmScene(FilmStage&);
