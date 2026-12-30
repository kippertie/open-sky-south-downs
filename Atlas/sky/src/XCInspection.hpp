#pragma once
#include "ReachViews.hpp"
#include "AtlasFlights.hpp"
#include <array>
// Each camera passes through the exact comparison position at t = 3.
// All positions and labels are for scenery inspection, never navigation.
namespace xcinspection {
using View=atlasflights::View;
constexpr View regional[]={
    {"Drill","North of Lasham  /  Across the drills",469478.91,146667.88,6,132.2,-18,62,178,14},
    {"Grain","Hampshire  /  A path through grain",461904.59,135688.89,5,191.6,-16,62,190,15},
    {"Bridle","North Hampshire  /  Worn bridleway",449499.38,156838.41,7,299.3,-21,62,186,14},
    {"Hooves","East Hampshire  /  Hoof marks",472864.69,134190.50,4,134.1,-15,62,173,12},
    {"Barley","Hampshire  /  Open tread",470259.91,128294.38,9,105.4,-24,62,210,14},
    {"Ruts","Hampshire  /  Parallel ruts",462306.25,134700.83,5,350.1,-14,62,246,15},
    {"Poppy1","North-west of Lasham  /  Flowering verge",463327.62,148992.41,3.8,188.0,-16,62,175,13},
    {"Tread1","Hampshire  /  The path shoulder",456696.47,148109.95,3.8,151.3,-16,62,175,13},
    {"Rake1","Lasham  /  Dry stems",467575.47,146337.22,3.8,334.7,-16,62,175,13},
    {"Graze1","Lasham  /  Grazed edge",467697.50,143274.16,3.8,63.9,-16,62,175,13},
    {"EarsMay","North Hampshire  /  Field edge in May",458966.97,156245.89,3.8,251.1,-16,62,126,13},
    {"EarsLate","North Hampshire  /  The same edge in September",458966.97,156245.89,3.8,251.1,-16,62,256,13},
    {"CoreGate","South Downs  /  Open ridge crossing",514456.74,111372.03,13,156.8,-22,62},
    {"LashamWalk","West of Lasham  /  Crossing the rows",463893.22,145080.28,12,161.1,-21,62},
    {"CoreCrest","South Downs  /  Pasture paths",513349.64,111969.27,13,152.2,-22,62},
    {"HillBridle","Hampshire  /  Across the bridleway",449513.12,156867.19,12,237.2,-22,62},
    {"CoreWaymark","South Downs  /  Path junction",510513.9,111963.55,8,256.5,-23,62},
    {"Roman","Beacon Hill  /  The junction",437832.93,161640.16,8,130,-26,62},
    {"CoreBriar2480","South Downs  /  Along the hedge",506977.11,111376.77,14,211.82,-16,62},
    {"Sloe66371","South of Lasham  /  Village boundary",466866.44,140087.38,14.14,330.48,-16,62},
    {"CoreBriar1471","South Downs  /  Field edge",513905.84,110148.56,14,246.06,-16,62},
    {"Thorn67039","East of Lasham  /  Broken hedge",471607.81,140871.61,14.14,245.83,-16,62},
    {"ChalkPath","North Hampshire  /  Across the slope",450376.69,157009.97,10,293.8,-22,62},
    {"LashamStile","Lasham  /  Fence and stile",466350.59,140191.45,13,25.8,-23,62},
    {"ThamesWalk","Oxfordshire  /  Path to the bridge",451086.44,204275.75,10,199.8,-22,62},
    {"DownsByway","Berkshire Downs  /  Riding the byway",436810.31,162132.41,13,140.2,-24,62},
    {"Lobes69010","Lasham  /  Under the canopy",466567.94,142222.27,13.38,349.28,-16,62},
    {"Sloe67691","Lasham  /  Roadside margins",466847.38,141364.75,12.94,157.24,-16,62},
    {"Briar68352","Lasham  /  Parcel boundaries",467463,142037,24,340,-18,62},
    {"Hedge2","Lasham  /  A field entrance",466698,141115,28,317,-21,62},
    {"Lobes51200","East Hampshire  /  Woodland edge",472561.81,126523.12,12.64,168.84,-16,62},
    {"HighBridle","Wiltshire  /  Across the downland",421501.25,174293.80,14,110.7,-24,62},
    {"HantsWire","North Hampshire  /  Straining posts",463909.66,162078.31,10,248.6,-22,62},
    {"Harvest1","Hampshire  /  The last furrow",442775.62,138192.19,6,168.5,-18,65},
    {"Lynchet1","North Hampshire  /  Sloping margins",451903.38,155765.77,6,109.6,-18,65},
    {"Hay1","North Hampshire  /  Rough grass",452956.19,158713.44,6,58.3,-18,65},
    {"Reed1","Oxfordshire  /  The drainage cut",450255.16,188769.12,6,328.6,-18,65},
    {"Reed3","Hampshire  /  At water level",471308.59,122870.23,4,36.5,-13,65},
    {"DownlandBend","Berkshire Downs  /  Twin ruts",436505.41,162227.95,14,128.7,-22,62},
    {"Wooden","Lambourn  /  The fence corner",432198.69,178443.37,13,300,-22,62},
    {"Beacon","Beacon Hill  /  The gate",437862.39,161650.3,8,236,-23,62},
    {"LashamWest","Basingstoke  /  A cut through the fence",463100.22,152750.31,13,338.8,-22,62},
    {"LashamTrack","West of Lasham  /  Stubble tracks",458704.91,142608.41,14,26,-23,62},
    {"Waymark","Sussex  /  Direction post",533026.29,113157.57,6,57,-22,62},
    {"Briar67693","South of Lasham  /  Mixed hedgerow",467984,141219,24,12,-18,62},
    {"Briar72974","North of Lasham  /  Hedge gaps",468794,146125,24,13,-18,62},
    {"Scrub69010","Lasham  /  Scrub margins",466077,142312,20,292,-17,62},
    {"Wood71656","East of Lasham  /  Woodland fringe",469865,144784,20,158,-17,62},
    {"Heath88799","Hampshire  /  Heathland",459986,160487,20,0,-17,62},
    {"Grass80215","Hampshire  /  Meadow",457094,152471,20,22,-17,62},
    {"Cereal1","Lasham  /  Headland turn",468044.25,144372.67,8,70.5,-17,65},
    {"Cereal3","Basingstoke  /  Along the field edge",466368.00,151514.61,5,89.0,-12,65},
    {"Clods3","Basingstoke  /  Back along the stubble",466427.00,151520.39,5,269.0,-12,65},
    {"Sward1","North of Lasham  /  Sward",468145.91,149558.02,8,357.6,-17,65},
    {"Windrow2","West of Lasham  /  Hay rows",458104.62,140643.00,13,1.0,-20,65},
    {"Storrington","South Downs  /  Storrington",508360,114735,52,305,-26,62},
    {"Kingsclere","Kingsclere  /  Village crossroads",452762,158585,52,28,-26,62},
    {"Steyning","South Downs  /  Steyning",517582,111357,52,146,-26,62},
    {"Thatcham","Thatcham  /  High street",451464,167367,52,46,-26,62},
    {"Hoselane","Basingstoke  /  The western estates",461477,153240,52,307,-26,62},
    {"Whitchurch","Whitchurch  /  Over the rooftops",446190,147967,52,35,-26,62},
    {"r4_1","Basingstoke  /  Zebra crossings",463763.8,152626.7,12,101,-25,62},
    {"l1_1","M3  /  South of Basingstoke",463524.1,150016.3,32,-114,-25,62},
    {"l16_0","Basingstoke  /  The railway",461235.5,152188.4,14,-96,-25,62},
    {"Scarp","South Downs  /  Chalk scarp",513171,112034,42,114,-22,62},
    {"Chalk","North Hampshire  /  Open downland",451560,157820,42,114,-22,62},
    {"Hedge","Lasham  /  Along the hedgerow",467257,141121,28,284,-21,62},
    {"KingsclereMargin","Kingsclere  /  Field margins",451930,157771,17,270,-17,62},
    {"herd0","West of Lasham  /  Grazing",462525.3,143129.8,14,25,-25,62},
    {"tractor2","West of Lasham  /  Working a field",460837.8,143849.3,15,167,-25,62},
    {"walk0","North of Lasham  /  On the footpath",467242.8,145334.5,9,25,-25,62},
    {"Seat","Marlborough  /  By the path",418969.56,168946.07,8,8,-24,62},
    {"Stile","Oxfordshire  /  A stile and fence",460049.0,201285.24,7,142,-25,62},
    {"Rough","Watership Down  /  Rough grass",449107,158916,17,172,-17,62},
    {"Uffington","Vale of White Horse  /  Chalk slopes",430182,186819,17,219,-17,62},
    {"Lasham","Lasham  /  Back at the airfield",467500,142386,52,24,-26,62},
    {"Light","The Needles  /  Lighthouse",428838,84847,53,107,-11,61,188,15},
    {"Headland","Isle of Wight  /  Chalk stacks",428864,85281,148,149,-15,64,188,15},
    {"Needles","Tennyson Down  /  Out to sea",432510,85327,470,262,-19,66,191,14},
    {"Freshwater","Freshwater  /  Along the ridge",435934,86040,206,96,-18,62,172,14},
    {"Wight","Isle of Wight  /  A patchwork of fields",451300,84900,740,146,-20,64,198,15},
    {"Purbeck","Purbeck  /  Jurassic Coast",369250,72250,530,201,-17,64,189,13},
    {"Cornwall","Cornwall  /  Land’s End",137600,28800,570,221,-20,62,205,15},
    {"Norfolk","Norfolk  /  North coast",570457,338905,720,323,-21,65,185,14},
    {"Snowdon","Eryri  /  Yr Wyddfa",258586,356378,680,130,-14,68,212,14},
    {"Lake","Lake District  /  Great Gable",321099,510321,420,172,-16,68,198,15},
    {"Forth","Scotland  /  Firth of Forth",311696,676494,880,31,-16,68,188,14},
    {"BenNevis","Lochaber  /  Ben Nevis",219350,772950,470,238,-15,67,196,14},
    {"Highlands","Cairngorms  /  High ground",298516,802163,310,46,-13,67,199,16},
    {"Loch","Great Glen  /  Loch Ness",235900,805700,910,30,-16,67,191,13},
    {"Skye","Skye  /  The Cuillin",143903,824180,410,162,-15,67,208,14},
    {"Dunnet","Caithness  /  Dunnet Head",320400,974410,720,346,-22,62,195,12},
};
constexpr int nationalCount=16;
constexpr int atlasCount=atlasflights::count;
constexpr int count=sizeof(regional)/sizeof(*regional)+atlasCount;
constexpr int ruralCount=count-nationalCount-atlasCount;
inline constexpr auto series=[] {
    std::array<View,count> result{};int k=0;
    for(auto& view:regional)result[k++]=view;
    for(auto& view:atlasflights::starts)result[k++]=view;
    return result;
}();
constexpr double seconds=6.;
inline void observe(Scene& scene,int j,double time,double aspect){
    const auto& shot=series[j];
    float x=shot.e-502000,y=shot.n-108000;
    float centre=scene.land.height(x,y)+shot.agl;
    float u=float(time/seconds-.5);
    // Slow, constant-height passes. Shorten the movement at hedge height
    // to avoid passing through a canopy or a nearby building.
    float movement=std::min(49.f,float(.71*shot.agl));
    estuary::Shot path{shot.label,shot.key,x,y,centre,0,movement,
        float(shot.heading),3.5f,float(shot.pitch),float(shot.fov)};
    path.level+=u*movement*std::sin(float(-shot.pitch*ship::rad));
    estuary::observe(scene,path,u,aspect,shot.day,shot.hour);
}
}
