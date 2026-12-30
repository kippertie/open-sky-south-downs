#pragma once
#include <cstdint>
namespace grazing {
// Coordinates are centimetres within a scenery page. Course is a full
// turn in 256 steps. The high bits of coat encode age and upland habitat.
// Draft selects seasonal turnout, shared by an entire field group.
// Mark keeps the smaller regional variations stable across neighbouring
// pages even when individual sheep belong to the same flock.
enum Coat:uint8_t {
    Downland, Blackface, WhiteHill, GreyHill, Heath, Speckle, DarkFleece, Mule,
    Angus, RedPoll, Charolais, Hereford, Highland, Galloway, Copper, Shorthorn,
    Friesian, RedPied, Jersey, Ayrshire,
    Bay, Grey, Chestnut, BlackHorse, Dun, Fell, Dapple, Piebald, Hind, Stag, Goat, WildGoat
};
enum DeerKind:uint8_t {RedDeer,Roe,Fallow,Sika,Muntjac,WaterDeer};
constexpr uint8_t species=31,young=32,upland=64,marked=128;
enum Family:uint8_t {Sheep,Beef,Milk,Pony,Deer,Caprine,Families};
inline Family family(int c){
    c&=species;
    return c<Angus?Sheep:c<Friesian?Beef:c<Bay?Milk:c<Hind?Pony:c<Goat?Deer:Caprine;
}
struct Header{
    char magic[8];
    uint32_t columns,rows,count,crc;
};
struct Head{
    uint16_t x,y;
    uint8_t bearing,coat,draft,mark;
};
static_assert(sizeof(Head)==8&&sizeof(Header)==24);
} // namespace grazing
