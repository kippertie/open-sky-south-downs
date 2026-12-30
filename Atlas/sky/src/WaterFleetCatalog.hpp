#pragma once
#include <cstddef>
#include <cstdint>

namespace activity::water {

// The first six values match the existing OSWATER1 route records.
enum Kind : uint16_t { Narrowboat, Cruiser, Dinghy, Yacht, Coaster, Ferry, Count };
enum class Drive : uint8_t { Single, Twin, Sail, Oars, Paddle, Pole };
enum class Variant : uint16_t {
    CabinNarrowboat, RiverCabin, BermudanDinghy, SailingYacht, CoastalLaunch, CarFerry,
    CanalCarrier, CanalDayboat, BroadsCruiser, SlipperLaunch, RiverTrip,
    Punt, RowingSkiff, SingleScull, TouringKayak, OpenCanoe,
    GaffDinghy, BroadsGaffYacht, BeachCat, GaffCutter, SailingCat,
    CreelBoat, SternTrawler, Lifeboat, PilotRib, HarbourTug,
    FastCatFerry, ExcursionFerry, SailingBarge, HarbourBarge, End
};

struct VariantSpec {
    const char* key;
    const char* label;
    const char* water;
    double length,beam,height; // model-space default envelope, metres
    Drive drive;
    double period;             // representative seconds per pose cycle
    uint8_t kinds;             // compatible legacy route families
};

constexpr uint8_t family(Kind k){return uint8_t(1u<<unsigned(k));}
constexpr uint8_t inland=family(Cruiser),canal=family(Narrowboat),dinghy=family(Dinghy),
                  yacht=family(Yacht),coast=family(Coaster),ferry=family(Ferry);
constexpr VariantSpec fleet[]={
    {"cabin-narrowboat","Cabin narrowboat","British narrow canals",15.4,2.08,2.28,Drive::Single,6.2,canal},
    {"river-cabin","Cabin river cruiser","Navigable rivers and canals",8.8,2.94,2.63,Drive::Single,6.0,inland},
    {"bermudan-dinghy","Bermudan sailing dinghy","Sailing lakes, reservoirs and sheltered water",4.34,1.72,6.52,Drive::Sail,8.0,dinghy},
    {"cruising-yacht","Bermudan cruising yacht","Large lakes and the coastal sailing grounds",9.54,3.04,12.7,Drive::Sail,8.5,yacht},
    {"coastal-launch","Coastal motor launch","Estuaries, bays and harbours",11.52,3.38,3.77,Drive::Single,6.1,coast},
    {"ro-ro-ferry","Roll-on/roll-off car ferry","Mapped vehicle ferry lanes",85.4,16.6,16.7,Drive::Twin,8.0,ferry},
    {"canal-carrier","Clothed-up working narrowboat","Broadly straight canal pounds",17.52,2.09,2.14,Drive::Single,6.0,canal},
    {"canal-dayboat","Flush-deck canal day boat","Sheltered narrow canals",11.65,2.01,2.08,Drive::Single,5.6,canal},
    {"broads-cruiser","Low-profile Broads hire cruiser","Navigable Norfolk and Suffolk Broads",9.91,3.10,2.42,Drive::Single,6.3,inland},
    {"slipper-launch","Varnished slipper stern launch","Upper Thames and sheltered rivers",8.12,2.12,1.69,Drive::Single,5.2,inland},
    {"river-trip","Canopied passenger river launch","Sightseeing reaches and sheltered rivers",11.15,2.91,2.72,Drive::Single,6.1,inland},
    {"traditional-punt","Traditional pole punt","Slow Cambridge and Oxford river reaches",6.25,1.27,3.34,Drive::Pole,3.3,inland},
    {"rowing-skiff","Clinker rowing skiff","Sheltered navigable reaches and boating lakes",5.43,1.32,1.34,Drive::Oars,2.1,uint8_t(inland|dinghy)},
    {"single-scull","Single racing scull","Rowing courses and suitable straight river reaches",8.08,.39,1.34,Drive::Oars,1.68,uint8_t(inland|dinghy|yacht)},
    {"touring-kayak","Touring kayak","Sheltered lakes, canals and estuaries",4.78,.67,1.22,Drive::Paddle,1.90,uint8_t(inland|dinghy|coast)},
    {"open-canoe","Two-person open canoe","Sheltered rivers and leisure lakes",5.12,.92,1.43,Drive::Paddle,1.93,uint8_t(inland|dinghy)},
    {"gaff-dinghy","Clinker gaff dinghy","Sailing lakes, reservoirs and sheltered bays",4.43,1.62,4.77,Drive::Sail,7.4,dinghy},
    {"broads-gaff","Broads gaff yacht","Wide, clear Norfolk Broad sailing waters",10.91,2.64,9.97,Drive::Sail,8.8,uint8_t(dinghy|yacht)},
    {"beach-cat","Beach sailing catamaran","Open sailing lakes and sheltered coastal courses",5.11,2.27,8.31,Drive::Sail,7.1,uint8_t(dinghy|yacht)},
    {"gaff-cutter","Gaff-rigged cruising cutter","Coastal sailing grounds and large lakes",9.45,2.93,11.22,Drive::Sail,8.9,yacht},
    {"sailing-cat","Twin-hull cruising catamaran","Ample sheltered coastal waters",11.56,5.59,14.63,Drive::Sail,8.3,yacht},
    {"creel-boat","Inshore creel fishing boat","Working harbour approaches and coastal water",10.62,3.29,4.89,Drive::Single,5.8,coast},
    {"stern-trawler","Small stern trawler","Fishing port approaches and working fairways",13.22,4.03,6.75,Drive::Single,6.6,coast},
    {"rescue-lifeboat","All-weather rescue lifeboat","Sheltered coast and lifeboat station approaches",13.14,4.21,6.17,Drive::Twin,5.5,coast},
    {"pilot-rib","Harbour service RIB","Marina entrances and harbour approaches",7.74,2.47,3.25,Drive::Twin,5.0,coast},
    {"harbour-tug","Harbour tug","Working harbours and marked fairways",13.07,4.33,6.51,Drive::Twin,6.7,coast},
    {"fast-cat-ferry","Fast twin-hull passenger ferry","Mapped passenger ferry services",26.1,7.83,8.5,Drive::Twin,6.0,uint8_t(coast|ferry)},
    {"excursion-ferry","Open-deck excursion ferry","Mapped local passenger ferry services",22.5,6.01,6.67,Drive::Single,6.8,uint8_t(coast|ferry)},
    {"sailing-barge","Spritsail sailing barge","Wide tidal estuary sailing grounds",16.1,4.32,14.7,Drive::Sail,9.4,uint8_t(yacht|coast)},
    {"harbour-barge","Flat-deck harbour work barge","Commercial harbour fairways",14.6,4.32,4.28,Drive::Single,7.2,coast},
};
constexpr size_t variantCount=sizeof(fleet)/sizeof(*fleet);
static_assert(variantCount==size_t(Variant::End));
static_assert(unsigned(Variant::CarFerry)+1==Count);

constexpr const VariantSpec& spec(Variant v){return fleet[size_t(v)];}
constexpr bool original(Variant v){return unsigned(v)<Count;}
constexpr bool fitsRole(Variant v,Kind familyKind){return (spec(v).kinds&family(familyKind))!=0;}
constexpr bool sail(Drive mode){return mode==Drive::Sail;}
constexpr bool humanPower(Drive mode){return mode==Drive::Oars||mode==Drive::Paddle||mode==Drive::Pole;}

} // namespace activity::water
