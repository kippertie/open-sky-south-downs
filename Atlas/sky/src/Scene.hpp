#pragma once
#include "Mesh.hpp"
#include "CrestMorph.hpp"
#include "HandRanges.hpp"
#include "StationIndex.hpp"
#include "FlightPortrait.hpp"
#include "Plumes.hpp"
#include "AdaptiveDetail.hpp"
#include "CameraLook.hpp"
#include "Reach.hpp"
#include "GBMesh.hpp"
#include "Solar.hpp"
#include "Shadow.hpp"
#include "Elements.hpp"
#include "RidgeGuide.hpp"
#include "Traffic.hpp"
#include "ViewRig.hpp"
#include "AirContacts.hpp"
struct Session;
struct SceneryJob;
namespace county {struct Network;}
namespace activity {struct District;}
namespace airdrome {struct Detail;}
namespace neighbours {struct Traffic;}
#include "Life.hpp"
#include <array>
#include <memory>
namespace cockpit::pilot { struct Scratch; }
using ArmCache=std::shared_ptr<cockpit::pilot::Scratch>;
struct Image {
 int w=0,h=0;unsigned revision=0;
 std::vector<uint32_t> pixels; // memory bytes R G B A, rows from top down
 bool load(std::string path);
};
#include "XCImages.hpp"
struct ViewCam {
 Vec3 eye,right,up,front; // ortho unit vectors
 float tanH=.8391f; // tan(80deg/2)
 float time=0;
 soaring::Sun sun{};
 Vec3 residual{}; // sub-centimetre offset from the floating survey origin
};
struct Piece {
 // Keep the same draw order and coalesce only identical pipeline choices.
 // A zero value is reserved for the general alpha-to-coverage pipeline.
 enum { Mixed=0, Terrain=1, Inland=2, East=3 };
 static int terrainFor(float x0,float y0,float x1,float y1){
     // Bounds cover the entire patch, including all morph endpoints.
     // Stay well inside the 280 m regional blend, north of the y=2400
     // salt treatment, and away from the airside rectangles in Elements.h.
     if(y0<3000.f)return Terrain;
     if(x0>=600.f&&x1<=23400.f&&y1<=8400.f&&
        (x1<=4200.f||x0>=6500.f||y1<=5800.f||y0>=8000.f))return Inland;
     // The eastern downs have no orthophoto, rotated atlas strips, rim,
     // spring overlay, or airfields. Their rivers and plots remain live.
     if(x0>=24600.f&&x1<=44400.f&&y1<=22800.f)return East;
     return Terrain;
 }
 int first=0, count=0, band=0, opaqueTerrain=0; // nonindexed triangles in static Mesh, interpolated normals not required
};
namespace grazing {struct Farm;}
struct Scene {
 pilotveg::Home woody;
 graphics::Quality quality;
 graphics::Look look;
 graphics::Timing timing;
 std::shared_ptr<graphics::Delivery> delivery;
 bool pacePresentation=false;
 Image dials; bool cockpit=true;
 Image detail,woodland,chalkMap,masonry;
 // Staging for the Metal orthophoto's alpha plane. 0 field, 1 protected,
 // 2 lawn, 3 paving, 4 gravel, 5 bed, 6+ roof height in eighths of a metre.
 std::vector<uint8_t> surfaces;
 // Local x-axis and dimensions in map metres. Single float packing
 // matches the two float4 records in propertyVertex.
 struct Plot {float x,y,u,v,length,width,kind,seed;};
 std::vector<Plot> plots;
 std::vector<Vec3> fencePosts;
 std::vector<uint8_t> tileWeight; // staging only, reclaimed on Metal upload
 Image cultivation; // ENU parcel bearing, use, growth mask and cover height at 5 m
 elements::Breeze breeze{};
 RidgeGuide ridgeGuide;
 elements::Airways trafficSky{};
 plumes::Field hints;
 RoadTraffic traffic;
 std::shared_ptr<county::Network> network;
 std::shared_ptr<activity::District> population;
 std::shared_ptr<const grazing::Farm> pastures;
 bool loadPastures(const std::string& root);
 std::shared_ptr<airdrome::Detail> clubs;
 std::shared_ptr<neighbours::Traffic> localAir;
 int trafficLevel=2;
 instrument::Contacts contacts;
 std::vector<Image> soilMips,treeMips,detailMips,chalkMips,houseMips;
 Weather atmosphere{};
 double airTime=0;
 bool hideWater=false,clearHaze=false;
 bool nimbusClouds=true; // Visual comparison only. Independent of saved detail and weather.
 float cloudX=0,cloudY=0;
 reach::Window district;
 gb::Window national;
 Image regional,clubGround;
 Image quarry;
 Vec3 quarryBounds{};
 xc::Photos photos;
 std::vector<Image> regionalMips;
 Image ground,sky; // ground north up. uv(x/24000,1-y/9000), sky cylindrical uv(0.5+atan2(dx,dy)/2pi,0.5-asin(dz)/pi) unit ray world-space
 Land land;
 ObserverCover cover;
 // The light pass reuses the contiguous moving-actor vertices. Aircraft,
 // cockpit and transparent foliage have their own lighting passes.
 size_t actorBegin=0,actorEnd=0,skyBegin=0,skyEnd=0;
 Mesh world, moving; // vertex c is baked final sRGB 0..1 before fog, kind 0 uses ground RGB, 1.25 woodland RGBA, 1 plain colour
 // Kept in submission order. Each worker exclusively owns a mesh.
 // In Metal pilot view these go straight to the in-flight buffer.
 Mesh wings;
 // Eye-relative windows and propeller arcs on nearby traffic. Kept
 // independent of the glider so they cannot enter its reflection map.
 Mesh nearbyGlass;
 // First and last vertex of contact effects that test scene depth but
 // never hide another translucent layer behind a transparent corner.
 size_t printFirst=0,printEnd=0,waveFirst=0,waveEnd=0,roadFirst=0,roadEnd=0;
 Vec3 airOrigin{};
 float scoopPhase=0;
 // Current rain, residual film, cumulative travel through air and TAS.
 std::array<float,4> canopyWater{};
 Vec3 cabinRight{},cabinForward{},cabinUp{},dvShift{};
 bool portraitCrew=true,fineShadows=true,portraitPilot=true,fineClouds=false,detailedTraffic=true,clearCoat=true;
 // Offline edits can cut between cameras without advancing the flight
 // clock. Start each shot with a fresh exposure, then adapt normally.
 unsigned lensTake=0;
 std::string crewAtlasPath,facePath;
 FlightPortrait pilotFace;
 bool faceTexture=false;
 const FlightPortrait* portrait()const{
     return portraitPilot&&faceTexture&&pilotFace.available()?&pilotFace:nullptr;
 }
 std::array<Mesh,3> cabin;
 station::Index stationParts;
 std::vector<uint16_t> stationIndices();
 bool indexedHands=false;
 cockpit::HandRanges hands;
 void clearMotion(){
     hands.used=0;hands.exterior={};stationParts.begin();printFirst=printEnd=waveFirst=waveEnd=roadFirst=roadEnd=0;
     actorBegin=actorEnd=skyBegin=skyEnd=0;life.groundStart=size_t(-1);
     moving.clear();wings.clear();nearbyGlass.clear();shadow.tugShell.clear();for(auto& part:cabin)part.clear();
 }
 size_t motionCount()const{
     size_t n=moving.size()+wings.size()+nearbyGlass.size();
     for(const auto& part:cabin)n+=part.size();
     return n;
 }
 template<class Emit> void aircraftParts(Emit emit)const{
     emit(wings);for(const auto& part:cabin)emit(part);
 }
 std::vector<Piece> visible;
 ViewCam cam; ViewRig rig; ShipShadow shadow;
 int diagnostics=0; const Session* history=nullptr;
 Life life;
 struct Patch {Vec3 centre;float radius,farLimit;Piece range,coarse{}; float switchAt=0; Vec3 midpoint{},extents{}; bool trees=false,groundPatch=false;
     // A path-free terrain range becomes eligible once nearby draped overlays are out of view.
     Piece distant{};
     float drapedTo=0.f;
     bool clubCaster=false;
     std::shared_ptr<crest::Targets> crestTargets{};
 };
 std::vector<Patch> patches;
 struct Row {size_t first,end; float north;};
 std::vector<Row> reliefRows;
 std::array<std::vector<Piece>,5> layers;
 bool load(std::string root,bool makeSoftwareMips=true);
 // Metal keeps packed pages. The software renderer can be rebuilt on
 // demand from the same bundled files without resetting the flight.
 bool groundRelief=true;
 // A 1.2 m window can still fill several pixels through a long lens.
 // Fade back to the normal horizon as automatic range has to shorten.
 float buildingScale()const{
     if(!groundRelief||cam.tanH>=.60f||quality.range<=.76f)return 1.f;
     auto coast=[](float t){t=std::clamp(t,0.f,1.f);return t*t*(3.f-2.f*t);};
     return 1.f+.86f*coast((.60f-cam.tanH)/.34f)*coast((quality.range-.76f)/.24f);
 }
 bool parked=false;
 void makeMips();
 void parkSoftware();
 bool restoreSoftware(const std::string& root);
 void observe(const ViewCam&,double aspect,const Weather&,double seconds,bool clearClouds=false,bool clearAir=false);
 void watchFlight(const ViewCam&,double,const Weather&,double,bool,bool,const Flight*);
 void gather(double aspect);
 void buildDetail(const reach::Page&,int part,Mesh&,pilotveg::Sites* =nullptr,reach::Deck* =nullptr,uint32_t* feet=nullptr)const;
 Axis orient(Flight& pose,const Weather&,double look,double dt,double elevation,Controls);
 void surroundings(const Flight&);
 void localFlights(const Flight&,const Flight* visual=nullptr);
 void prepare(const Flight&f,const Weather&w,double look,double dt,double elevation=0,Controls controls={});
 // Released first at shutdown, before the worker's read-only inputs.
 std::shared_ptr<SceneryJob> sceneryJob;
};
// Shared rendering intent: z-near 0.045; aerial perspective based on distance, observer height and sun angle to pale blue-grey sky at horizon, e.g. (.775,.827,.862).
// Sky at horizon blends to same colour. The regional texture blends in outside the detailed rectangle.
void renderCPU(const Scene& scene,Image& out); // out.w/h given, resizes out.pixels if needed

void drawCockpit(Mesh&,const Flight&,const Controls&,Axis head,bool cutaway=false,soaring::Sun sun={});
void drawCockpit(Mesh&,const Flight&,const Controls&,Axis,bool,soaring::Sun,const ViewCam*,double);
void scoopSurface(Vec3& pivot,Vec3& axis,float& angle);
void drawCockpitSection(Mesh&,const Flight&,const Controls&,Axis,bool,soaring::Sun,const ViewCam*,double,int,ArmCache* = nullptr,cockpit::HandRanges* = nullptr);
