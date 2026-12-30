#pragma once
// BGA 2026a via Tim Newport-Peace / Worldwide Soaring Turnpoint Exchange.
// See Research/Flight-015.md for source, projection and scope.
#include <cmath>
#include <cstring>
#include <vector>
namespace instrument {
#ifdef SOUTH_DOWNS_PILOT
struct Site {char name[96]; double x,y; char code[9];};
inline std::vector<Site> sites={
    {"Chanctonbury",11924,4060,""},
    // Our own ridge release positions from Start.hpp. Codes are local to this test.
    {"Butser Hill",-30500,12700,"R01"},
    {"Harting",-23850,10140,"R02"},
    {"Duncton",-7910,7620,"R03"},
    {"Devil's Dyke",23910,3610,"R04"},
    {"Ditchling",30740,5390,"R05"},
    {"Firle Beacon",46100,-1820,"R06"},
    {"Eastbourne",55970,-6010,"R07"},
    // Surveyed airfield centres are available on an offline first run.
    // A BGA finish point may lie at a quite different location.
    {"Lasham Gliding Society",-34225,35582,"EGHL"},
    {"Parham · Southdown Gliding Club",5348,6988,"PARHAM"},
    {"Ringmer · East Sussex Gliding Club",46089,6049,"RINGMER"},
    {"Bognor Regis · LEC Airfield",-7412,-6944,"EGKC"},
    {"Odiham · Kestrel Gliding Club",-28085,40865,"EGVO"},
    {"Goodwood · Chichester",-14579,-626,"EGHR"},
    {"Shoreham · Brighton City",17998,-2612,"EGKA"},
};
inline constexpr int ridgeCount=8,lashamIndex=ridgeCount,baseCount=ridgeCount+7;
inline int siteCount=baseCount;
// Aim at the actual BGA mast when the regional list is installed. The
// offline ridge waypoint sits 456 metres to its north on the scarp.
// A personal CUP can reuse the same code in a different location.
inline int butserIndex(){
    for(int i=baseCount;i<siteCount;++i){
        const auto& site=sites[i];
        if(!std::strcmp(site.code,"BUT")&&std::hypot(site.x+30430.,site.y-12249.)<120.)return i;
    }
    return 1;
}
#else
struct Site { const char* name; double x,y; const char* code; };
inline constexpr Site sites[]={
    {"Chanctonbury",11924,4060,""}, // local landmark
    {"Butser Hill",-30430,12249,"BUT"},
    {"Harting",-23610,11419,"HAR"},
    {"Cocking",-14060,9500,"COK"},
    {"Duncton",-4679,9410,"DUC"},
    {"Amberley",610,3840,"AMB"},
    {"Parham",5360,6719,"PAR"},
    {"Steyning",15911,3390,"STE"},
    {"Ditchling Beacon",31330,4970,"DIT"},
    {"Lewes NW",38061,4169,"LWN"},
    {"Firle Beacon",46561,-2080,"FIB"},
    {"Eastbourne NW",56600,-5071,"ENW"},
    {"Alfriston Bridge",50430,-4430,"AFB"},
    {"Arundel",-200,-631,"ARU"},
    {"Bognor Regis Gliding Club",-7431,-6982,"BR1"},
    {"Bognor Domes",-7655,-8756,"BR2"},
    {"Coldwaltham",1081,9063,"CDW"},
    {"Chichester W",-20484,-1854,"CHI"},
    {"Devil's Dyke",23870,3079,"DDK"},
    {"Fontwell Park Roundabout",-6940,-899,"FON"},
    {"Glyndebourne",43141,2749,"GDE"},
    {"Goodwood Grandstand",-13770,3020,"GWD"},
    {"Hailsham",55130,3200,"HAI"},
    {"Heathfield E",57290,13790,"HEE"},
    {"Horam",55729,9359,"HRM"},
    {"Havant S",-29907,-3934,"HVS"},
    {"Havant NW",-32480,969,"HVT"},
    {"Halfway Bridge",-9127,13848,"HWB"},
    {"Lewes North",38071,5460,"LEW"},
    {"Liss",-24800,21499,"LSS"},
    {"East Meon",-33936,14282,"MEE"},
    {"West Meon Hut",-37045,18172,"MEW"},
    {"Midhurst Mast",-10740,16999,"MIM"},
    {"Midhurst West",-14709,14040,"MIW"},
    {"Portsmouth N",-35244,-1584,"PNT"},
    {"Parham NW",5108,7368,"PNW"},
    {"Polegate",55730,-3200,"POL"},
    {"Petersfield South",-28770,13129,"PTF"},
    {"Portsmouth Tower",-39074,-8064,"PTR"},
    {"Petersfield West",-28459,15730,"PTW"},
    {"Pevensey",63098,-2884,"PVY"},
    {"Ringmer",46240,6349,"RIN"},
    {"Seaford East",49410,-8731,"SEA"},
    {"Salt Hill Mast",-34530,11779,"SHL"},
    {"Selsey Bill",-15715,-15332,"SLS"},
    {"Storrington SW",5112,4500,"SRR"},
    {"Truleigh",20480,2770,"TRU"},
    {"Treyford",-19518,10419,"TRY"},
    {"Washington",10020,5440,"WAS"},
    {"Worthing",11240,-2401,"WTH"},
};
inline constexpr int siteCount=sizeof(sites)/sizeof(*sites);
#endif
}
