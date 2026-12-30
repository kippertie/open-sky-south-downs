#pragma once
#include "WaterHumanPowered.hpp"
#include "WaterInlandCraft.hpp"
#include "WaterSailingCraft.hpp"
#include "WaterCoastalCraft.hpp"

namespace activity::water {

inline void drawVessel(Vessel& m,Variant v){
    switch(v){
        case Variant::CabinNarrowboat:m.narrowboat();break;
        case Variant::RiverCabin:m.motor(false);break;
        case Variant::BermudanDinghy:m.sailing(true);break;
        case Variant::SailingYacht:m.sailing(false);break;
        case Variant::CoastalLaunch:m.motor(true);break;
        case Variant::CarFerry:m.ferry();break;
        case Variant::CanalCarrier:craft::canalCarrier(m);break;
        case Variant::CanalDayboat:craft::canalDayboat(m);break;
        case Variant::BroadsCruiser:craft::broadsCruiser(m);break;
        case Variant::SlipperLaunch:craft::slipperLaunch(m);break;
        case Variant::RiverTrip:craft::riverTrip(m);break;
        case Variant::Punt:craft::punt(m);break;
        case Variant::RowingSkiff:craft::rowing(m,false);break;
        case Variant::SingleScull:craft::rowing(m,true);break;
        case Variant::TouringKayak:craft::kayak(m);break;
        case Variant::OpenCanoe:craft::canoe(m);break;
        case Variant::GaffDinghy:
        case Variant::BroadsGaffYacht:
        case Variant::GaffCutter:
        case Variant::SailingBarge:craft::gaffCraft(m,v);break;
        case Variant::BeachCat:craft::sailCat(m,false);break;
        case Variant::SailingCat:craft::sailCat(m,true);break;
        case Variant::CreelBoat:craft::potter(m);break;
        case Variant::SternTrawler:craft::sternTrawler(m);break;
        case Variant::Lifeboat:craft::lifeboat(m);break;
        case Variant::PilotRib:craft::pilotRib(m);break;
        case Variant::HarbourTug:craft::tug(m);break;
        case Variant::FastCatFerry:craft::fastCatFerry(m);break;
        case Variant::ExcursionFerry:craft::excursion(m);break;
        case Variant::HarbourBarge:craft::harbourBarge(m);break;
        case Variant::End:break;
    }
}

} // namespace activity::water
