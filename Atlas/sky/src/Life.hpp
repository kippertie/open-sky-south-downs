#pragma once
#include "Mesh.hpp"
#include "Fieldwork.hpp"
#include <deque>

struct Scene;
// Local ENU, metres. This layer is independent of the aerodynamic recorder.
class Life {
public:
    static constexpr int original=46,oldFlocks=original+144;
    // Sixty patrols in loose groups, then eight pairs sampling the air.
    static constexpr int birds=oldFlocks+5*44+8*2;
    void survey(const std::string& root,const std::vector<uint32_t>& cover={},const std::vector<uint32_t>& canopy={},
                const std::vector<uint32_t>& openCover={},const Land* land=nullptr);
    void setPaths(const std::array<std::vector<Vec3>,3>& src){walks=src;}
    size_t routes()const{return paths.size();}
    size_t cattle()const{return grazing.size();}
    size_t tractors()const{return work.size();}
    size_t groundStart=size_t(-1);
    // Emitted by the same foot or paw solver as the visible mesh.
    // Contact offsets are in metres, positive X right and Y forward.
    struct Support {
        struct Patch {double x,y,width,length,shade;};
        Patch ink[6];
        int count=0;
        void add(double x,double y,double w,double h,double shade,double scale){
            if(shade>.027&&scale>.061&&count<6)ink[count++]={x*scale,y*scale,w*scale,h*scale,shade};
        }
    };
    // World metres, even when either of the two subjects switches to
    // camera-relative vertex storage on the northern extension.
    struct Lead {Axis grip{};bool held=false;};
    static void trail(Mesh&,Axis feet,Axis heading,double travelled,int variant,bool riding,double distance,double visibility,
                      double crossGrade=0.,Axis sun={.7874,-.4843,.3817},const Scene* view=nullptr,double speed=1.2,Support* support=nullptr,Lead* line=nullptr);
    static void companion(Mesh&,Axis feet,Axis heading,double metres,double seconds,int variant,double visibility,
                          double crossGrade,Axis sun,const Scene* view,Support* support=nullptr,const Lead* line=nullptr);
    // Seekable local walkers, livestock and farm machinery, independent
    // of the bird history and of any running flight.
    void drawGround(Mesh&,const Land&,Axis eye,double seconds,Scene* view=nullptr)const;
    void update(Mesh &out,const Land&,const Weather&,const Flight&,double dt,Scene* view=nullptr);
private:
    friend struct FlockStudy; // Offline comparison camera only.
    struct Path {std::vector<Vec3> points; int kind=0,surface=0;};
    std::vector<Path> paths;
    std::vector<Vec3> grazing;
    std::vector<fieldwork::Track> work;
    std::array<std::vector<Vec3>,3> walks;
    struct Crow {double x,y,z,heading,bank,climb,power,vertical,lift=0;};
    struct Home {double x,y,z,heading,direction;int leader,species;
        int flight=0; // 0 local, 1 windward beat, 2 cruising, 3 searching in lift
        double bearing=0,reach=0;
    };
    std::array<Home,birds-original> homes{};
    using Flock=std::array<Crow,birds>;
    std::deque<Flock> memory;
    int first=0;
    Weather conditions{};
    const float *terrain=nullptr;
    void placeFlocks(const Land&,const Weather&);
    void advanceFlocks(Flock&,const Flock*,const Land&,const Weather&,double,double)const;
    Flock advance(const Flock*,const Land&,const Weather&,double time);
};
