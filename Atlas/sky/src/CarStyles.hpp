#pragma once
#include "VehicleKit.hpp"
#include "MotorPaint.hpp"

// Original generic British fleet. The traffic simulation supplies the class,
// lane and route. Its deterministic departure key chooses a coachbuilder's
// profile, trim and paint. No view distance, date or clock enters that choice.
namespace groundfleet::cars {
using namespace county::flow;
enum Equipment : unsigned {
    Small=1,Fast=2,Boot=4,Three=8,Electric=16,DarkRoof=32,Sky=64,TwoTone=128,
    Rail=256,Box=512,Bike=1024,Open=2048,Offroad=4096,Spare=8192,Old=16384,
    Commercial=32768,Panel=65536,GlassBack=131072,Trades=262144,Awning=524288,
    Crew=1048576,Tub=2097152,Cap=4194304,Rack=8388608,Patrol=16777216,
    RaisedRoof=33554432,Wagon=67108864,Board=134217728,Flare=268435456,
    Bubble=1u<<29,Round=1u<<30,Forward=1u<<31
};
// The hand-drawn side elevation of each design. Distances in mm from
// the ground or the front bumper. The waist in Profile is the height of
// the front wing by the A post. The centre of the bonnet is independent.
enum class Design {
    Pebble,Bubble,Swept,Visor,Slot,Heritage,Shield,Split,Stream,
    Slit,Low,Loop,Square,Vee,Utility,Work,Carrier,Bus
};
struct Cut {
    int tip,inset,scuttle,bow,shoulder,boot;
    Design face;
};
struct Profile {
    Model family;
    const char* key;
    const char* label;
    int weight;
    double length,width,height,base,front,rim; // metres, rim is rolling radius
    // Left and right lengths below are offsets from the rear and front
    // extremities. At the waist, then again at the crown of the glazing.
    double waist,tail,toe,rear,nose;
    unsigned equipment;
    int fascia;
    Cut cut;
    bool has(unsigned flag)const{return (equipment&flag)!=0;}
};
inline constexpr Profile menu[]={
// class, key, name, relative frequency in class,
// overall l/w/h, wheelbase, front overhang, radius,
// sill of windows, rear deck, bonnet, rake to rear of roof, rake to front, trim, lamps
 {Hatch,"city","City three-door",11,3.53,1.635,1.474,2.36,.71,.294, .926,.214,.913,.657,1.51,Small|Three,1, {773,166,983,23,957,946,Design::Pebble}},
 {Hatch,"micro","Two-tone city car",4,3.38,1.616,1.514,2.314,.664,.287, .937,.261,.909,.714,1.54,Small|Three|TwoTone|Bubble,0, {795,221,987,22,940,908,Design::Bubble}},
 {Hatch,"supermini","Five-door supermini",25,3.997,1.735,1.467,2.512,.827,.309, .899,.241,1.071,.712,1.818,Small,2, {711,148,955,24,1048,1026,Design::Swept}},
 {Hatch,"small-ev","Electric supermini",5,4.097,1.783,1.538,2.589,.816,.323, .962,.223,1.049,.704,1.802,Small|Electric|DarkRoof,4, {796,183,1024,18,1043,1023,Design::Visor}},
 {Hatch,"hatch","Family hatchback",28,4.286,1.801,1.461,2.642,.878,.318, .925,.221,1.197,.638,1.903,0,3, {731,119,984,22,1034,1003,Design::Slot}},
 {Hatch,"hot","Sport hatch",6,4.172,1.822,1.429,2.586,.874,.334, .908,.205,1.157,.641,1.879,Fast|Three|DarkRoof|Flare,4, {717,107,978,14,1032,1022,Design::Slot}},
 {Hatch,"classic","Classic small saloon",1,3.894,1.537,1.411,2.324,.764,.291, .83,.791,1.25,1.043,1.697,Boot|Old|Small|Three|TwoTone,0, {733,98,868,6,901,814,Design::Heritage}},
 {Hatch,"liftback","Long liftback",10,4.613,1.833,1.453,2.736,.909,.335, .912,.583,1.294,1.175,2.064,Boot,1, {742,115,981,19,1076,1032,Design::Shield}},
 {Hatch,"saloon","Executive saloon",12,4.831,1.863,1.454,2.891,.887,.343, .93,.622,1.485,1.368,2.1,Boot|Fast,3, {770,128,1005,16,1065,1015,Design::Split}},
 {Hatch,"touring-ev","Electric fastback",5,4.716,1.857,1.453,2.876,.893,.346, .932,.427,1.217,1.318,2.097,Electric|Boot|Sky,4, {676,184,997,15,1117,1043,Design::Stream}},
 {Hatch,"coupe","Two-door coupe",3,4.467,1.873,1.327,2.662,.891,.342, .881,.658,1.565,1.427,2.264,Boot|Three|Fast|Sky,2, {686,174,946,16,997,951,Design::Slit}},
 {Hatch,"roadster","Open roadster",1,4.004,1.747,1.239,2.347,.826,.309, .844,.938,1.598,1.38,2.103,Boot|Three|Fast|Open,0, {632,206,878,12,873,806,Design::Low}},
 {Hatch,"compact-saloon","Compact saloon",8,4.513,1.784,1.463,2.634,.895,.32, .929,.771,1.217,1.342,2.004,Boot,1, {752,115,985,22,1034,971,Design::Swept}},
 {Hatch,"round","Rounded three-door",5,3.823,1.732,1.428,2.495,.755,.315, .948,.241,1.098,.559,1.659,Small|Three|Old|DarkRoof|Round,0, {841,208,1009,26,1013,983,Design::Loop}},
 {Hatch,"folding-roof","Touring convertible",2,4.38,1.788,1.368,2.637,.85,.324, .885,.886,1.439,1.371,2.113,Boot|Three|Open,3, {696,143,936,16,961,908,Design::Split}},
 {Estate,"estate","Family estate",31,4.656,1.813,1.491,2.694,.883,.326, .926,.218,1.307,.637,1.974,Rail|Wagon,3, {751,118,998,22,1061,1029,Design::Shield}},
 {Estate,"executive","Long estate",18,4.938,1.872,1.486,2.913,.898,.349, .951,.217,1.454,.692,2.197,Rail|Wagon|Sky,4, {777,98,1011,13,1072,1054,Design::Slit}},
 {Estate,"people-carrier","Seven-seat people carrier",13,4.757,1.899,1.701,2.861,.967,.347, .991,.165,.925,.509,1.783,Wagon,2, {805,143,1066,19,1125,1105,Design::Swept}},
 {Estate,"compact-mpv","Short people carrier",11,4.348,1.817,1.622,2.701,.879,.326, .979,.167,.933,.556,1.741,Wagon|Sky,1, {825,152,1048,17,1091,1075,Design::Slot}},
 {Estate,"older-estate","Square-tail estate",12,4.733,1.787,1.51,2.693,.893,.317, .915,.145,1.375,.352,2.004,Wagon|Old|Rail,1, {760,138,983,18,932,913,Design::Square}},
 {Estate,"cross","Raised cross-country estate",9,4.781,1.897,1.592,2.819,.922,.357, .988,.21,1.324,.681,2.084,Wagon|Offroad|Rail,2, {821,125,1055,15,1106,1084,Design::Split}},
 {Estate,"roof-box","Estate with roof box",4,4.673,1.824,1.484,2.714,.911,.332, .928,.216,1.301,.642,1.963,Wagon|Rail|Box,3, {749,116,994,22,1049,1034,Design::Shield}},
 {Estate,"cycle-rack","Estate with roof cycle",1,4.7,1.829,1.491,2.761,.926,.336, .942,.154,1.283,.521,1.965,Wagon|Rail|Bike,4, {769,109,1003,18,1056,1038,Design::Slot}},
 {Estate,"boat-rack","Estate with a sea kayak",1,4.893,1.911,1.576,2.825,.912,.353, .979,.226,1.345,.756,2.124,Wagon|Rail|Board|Offroad,2, {811,122,1038,21,1072,1050,Design::Square}},
 {SUV,"small-crossover","Small crossover",27,4.152,1.786,1.559,2.587,.829,.345, .984,.251,1.136,.689,1.903,DarkRoof|Offroad,2, {836,125,1048,18,1144,1126,Design::Visor}},
 {SUV,"crossover","Family crossover",26,4.422,1.848,1.638,2.673,.896,.36, 1.055,.206,1.233,.616,1.938,Offroad|Rail,3, {904,111,1153,24,1221,1202,Design::Vee}},
 {SUV,"sport-utility","Large sport utility",16,4.921,1.983,1.816,2.899,.958,.397, 1.184,.226,1.43,.623,2.126,Offroad|Sky|DarkRoof|Rail,4, {1060,93,1221,11,1283,1269,Design::Slit}},
 {SUV,"utility","Four-wheel-drive utility",4,4.617,1.807,1.976,2.798,.847,.403, 1.297,.113,1.342,.194,1.621,Offroad|Old|Spare|TwoTone,0, {1162,93,1348,12,1324,1308,Design::Utility}},
 {SUV,"short-4x4","Short-wheelbase four-wheel drive",3,3.819,1.731,1.769,2.303,.772,.377, 1.146,.121,1.242,.245,1.6,Offroad|Three|Spare|Flare,0, {1064,41,1184,7,1171,1163,Design::Utility}},
 {SUV,"electric-utility","Electric crossover",8,4.672,1.895,1.611,2.919,.864,.376, 1.063,.296,1.149,1.064,1.959,Electric|Offroad|Sky,4, {872,195,1132,17,1242,1179,Design::Stream}},
 {SUV,"trail","Expedition four-wheel drive",1,4.685,1.863,1.969,2.801,.91,.41, 1.276,.112,1.398,.201,1.69,Offroad|Old|Spare|Rack|Rail,0, {1153,83,1324,6,1317,1301,Design::Utility}},
 {SUV,"soft-roader","Compact four-wheel drive",10,4.36,1.82,1.682,2.651,.905,.355, 1.006,.199,1.178,.533,1.881,Offroad|Rail,1, {884,115,1077,23,1142,1129,Design::Shield}},
 {SUV,"holiday","Crossover with roof box",3,4.538,1.872,1.645,2.703,.908,.363, 1.047,.219,1.224,.644,1.956,Offroad|Rail|Box|DarkRoof,2, {904,115,1142,19,1221,1194,Design::Vee}},
 {SUV,"performance","Sloping-roof crossover",5,4.644,1.879,1.641,2.781,.948,.373, 1.091,.466,1.358,1.145,2.137,Offroad|Fast|Sky,3, {866,129,1152,17,1226,1169,Design::Split}},
 {Pickup,"double-cab","Double cab pickup",37,5.332,1.862,1.816,3.223,.973,.397, 1.138,1.633,1.409,1.818,2.149,Tub|Offroad,3, {1024,82,1207,18,1194,1194,Design::Work}},
 {Pickup,"pickup-cap","Pickup with high canopy",29,5.337,1.881,1.841,3.225,.954,.398, 1.148,1.678,1.374,1.85,2.153,Tub|Offroad|Cap,2, {1038,97,1216,14,1191,1191,Design::Work}},
 {Pickup,"single-cab","Farmer’s single cab",12,5.127,1.818,1.78,3.074,.918,.383, 1.113,2.241,1.297,2.418,1.903,Tub|Offroad|Three|Old|Trades,1, {1005,58,1162,7,1121,1121,Design::Square}},
 {Pickup,"pickup-sport","Sports bar pickup",17,5.37,1.929,1.861,3.231,.98,.409, 1.183,1.661,1.421,1.86,2.163,Tub|Offroad|Fast|Flare|Rack,4, {1087,117,1241,18,1228,1228,Design::Work}},
 {Pickup,"farm","Utility dropside",5,4.9,1.843,1.953,2.85,.876,.417, 1.261,2.011,1.312,2.129,1.687,Tub|Offroad|Three|Old|Rack|Trades,0, {1146,69,1305,6,1262,1262,Design::Utility}},
 {Van,"panel","Medium panel van",31,5.013,1.976,1.986,3.086,.96,.35, 1.113,.144,.779,.347,1.574,Commercial|Panel,2, {917,122,1194,11,1191,1177,Design::Carrier}},
 {Van,"small-van","Small delivery van",21,4.452,1.832,1.866,2.785,.888,.329, 1.032,.145,1.071,.298,1.865,Commercial|Panel|Small,1, {895,146,1102,16,1155,1140,Design::Slot}},
 {Van,"high-top","High roof van",14,5.955,2.046,2.606,3.725,1.012,.369, 1.218,.137,.748,.255,1.515,Commercial|Panel|RaisedRoof,3, {1017,102,1288,12,1294,1280,Design::Work}},
 {Van,"electric-van","Electric courier van",4,4.859,1.926,1.927,3.062,.887,.351, 1.138,.143,.716,.318,1.488,Commercial|Panel|Electric,4, {922,154,1202,9,1211,1198,Design::Visor}},
 {Van,"trades","Trades van with ladders",9,5.042,1.977,2.008,3.094,.971,.355, 1.121,.131,.825,.294,1.533,Commercial|Panel|Trades|Rail,1, {933,118,1198,14,1198,1185,Design::Carrier}},
 {Van,"high-trade","Long trades van",4,5.987,2.038,2.572,3.752,.966,.366, 1.208,.151,.742,.247,1.496,Commercial|Panel|RaisedRoof|Trades|Rail,2, {988,106,1284,11,1282,1268,Design::Work}},
 {Van,"crew","Crew van",5,5.22,1.972,2.031,3.287,.937,.357, 1.107,.156,.778,.345,1.522,Commercial|Crew,2, {936,91,1172,8,1179,1164,Design::Slot}},
 {Van,"minibus","Community minibus",4,5.983,2.044,2.592,3.722,1.006,.377, 1.216,.144,.766,.271,1.517,Commercial|GlassBack|RaisedRoof,3, {1014,99,1282,13,1294,1280,Design::Work}},
 {Van,"camper","Touring camper",3,5.153,1.958,2.172,3.213,.885,.359, 1.146,.142,.764,.309,1.466,Commercial|GlassBack|Awning|TwoTone,3, {947,113,1204,11,1201,1187,Design::Slot}},
 {Van,"camper-old","Classic camper",1,4.539,1.779,2.086,2.447,.981,.332, 1.191,.133,.139,.211,.32,Commercial|Old|GlassBack|TwoTone|Forward,0, {1203,17,1212,1,1195,1182,Design::Bus}},
 {Van,"motorhome","High touring motorhome",2,6.223,2.102,2.68,3.871,.992,.375, 1.224,.144,.696,.281,1.449,Commercial|RaisedRoof|Awning|TwoTone,1, {984,106,1293,9,1298,1281,Design::Carrier}},
 {Van,"service","Service van",6,4.843,1.93,1.95,3.016,.921,.347, 1.115,.152,.776,.296,1.489,Commercial|Panel|Rack,4, {923,108,1188,11,1193,1178,Design::Carrier}},
 {ResponseCar,"patrol-estate","Police estate",46,4.831,1.849,1.493,2.848,.934,.346, .949,.191,1.398,.639,2.085,Patrol|Wagon,3, {783,110,1019,15,1062,1049,Design::Split}},
 {ResponseCar,"patrol-suv","Police four-wheel drive",23,4.764,1.941,1.756,2.851,.95,.386, 1.124,.188,1.319,.531,2.001,Patrol|Offroad,2, {965,102,1194,14,1227,1215,Design::Square}},
 {ResponseCar,"patrol-hatch","Police hatchback",26,4.249,1.813,1.476,2.636,.843,.329, .924,.21,1.132,.654,1.925,Patrol,1, {749,126,983,22,1031,1012,Design::Slot}},
 {ResponseCar,"patrol-saloon","Traffic patrol saloon",5,4.818,1.861,1.459,2.887,.921,.339, .93,.685,1.446,1.419,2.133,Patrol|Boot,4, {778,121,1007,16,1054,1007,Design::Split}}
};
inline constexpr int count=std::size(menu);
inline constexpr int first(Model m){for(int j=0;j<count;j++)if(menu[j].family==m)return j;return -1;}
inline constexpr int size(Model m){
    int n=0;for(auto& a:menu)if(a.family==m)++n;
    return n;
}
inline constexpr bool light(Model m){return m==Hatch||m==Estate||m==SUV||m==Pickup||m==Van||m==ResponseCar;}
inline constexpr const Profile& get(Model m,int style){return menu[first(m)+style];}
// Weighted selection in a 256-entry table. Every style remains reachable.
struct Selection {
    unsigned char table[int(SUV)+1][256]={};
    constexpr Selection(){
        for(int i=Hatch;i<=SUV;i++){
            Model m=Model(i);
            if(!light(m))continue;
            int start=first(m),n=size(m),sum=0;
            for(int j=0;j<n;j++)sum+=menu[start+j].weight;
            int t=0,bound=menu[start].weight;
            for(int j=0;j<256;j++){
                while(t+1<n&&(j*2+1)*sum>=bound*512)bound+=menu[start+(++t)].weight;
                table[i][j]=t;
            }
        }
    }
};
inline constexpr Selection select{};
inline int choose(Model m,unsigned seed){return select.table[int(m)][seed&255];}
// DVSA records a colour group, not spectral paint. The four swatches in
// each group and the blended tints in between are original finish choices.
inline P motorPaint(uint32_t seed,int group){
    constexpr P swatch[][4]={
        {{30,33,36},{35,40,40},{43,43,44},{25,31,35}},
        {{90,94,99},{121,127,132},{72,84,92},{101,99,94}},
        {{222,224,219},{237,236,229},{220,223,224},{227,226,220}},
        {{47,68,94},{54,94,125},{30,46,69},{37,93,154}},
        {{171,175,176},{186,191,191},{164,168,176},{180,183,185}},
        {{183,38,33},{121,35,40},{207,49,39},{147,45,35}},
        {{45,79,63},{61,74,57},{112,130,115},{24,76,68}},
        {{201,83,20},{189,80,35},{218,112,38},{176,64,26}},
        {{210,172,46},{225,180,36},{243,208,67},{230,165,33}},
        {{97,67,58},{107,79,59},{84,71,65},{134,111,97}},
        {{187,174,151},{177,151,124},{195,184,158},{152,138,118}},
        {{158,118,82},{162,100,68},{150,111,76},{196,163,121}},
        {{89,63,105},{82,54,93},{99,59,105},{59,42,88}},
        {{186,136,51},{197,173,122},{182,148,86},{165,139,84}},
        {{55,129,133},{32,101,118},{84,158,163},{73,160,146}},
        {{230,213,183},{231,221,194},{222,207,176},{217,194,158}},
        {{101,42,51},{95,46,56},{123,51,61},{132,40,53}},
        {{179,76,112},{216,163,183},{183,57,113},{198,143,164}},
        {{206,201,193},{132,79,63},{94,121,84},{63,123,145}}
    };
    auto& b=swatch[shadeFamily(group,toss(seed+2503)>>16)];
    const uint32_t code=toss(seed+137);
    P u=b[code&3],v=b[(code>>2)&3];
    float q=.38f*((code>>8)&255)/255.f;
    float k=.945f+.109f*((code>>16)&255)/255.f;
    return {(u.x+(v.x-u.x)*q)*k,(u.y+(v.y-u.y)*q)*k,(u.z+(v.z-u.z)*q)*k};
}
inline Finish finish(const Profile& p,uint32_t id,double time){
    if(p.has(Patrol))return {pale,navy,P{96,103,109},std::sin(time*2.*M_PI*1.13+id%71)};
    const int group=p.family==Pickup?1:p.family!=Van?0:p.has(Small|GlassBack|Crew)?1:p.has(RaisedRoof)?2:(toss(id+781)&1)+1;
    P coat=motorPaint(id,group);
    if(p.has(Spare)&&p.has(Old)&&id%2==1)
        coat=(id%4==1)?P{77,97,80}:P{64,92,104};
    if(p.has(Awning)&&p.has(RaisedRoof))coat=chalk;
    P detail=motorPaint(id^0x713fba6du,0);
    if(p.has(Commercial|Trades)){
        constexpr P brands[]={{47,93,143},{167,56,29},{30,111,79},{228,167,56},
                              {79,99,120},{39,72,91},{218,210,168},{174,36,32}};
        detail=brands[toss(id+777)%std::size(brands)];
        if(coat.x<90&&coat.z<110)detail=chalk;
    }
    return {coat,detail,tint(coat,.712)};
}
} // namespace groundfleet::cars
