#pragma once
#include "Mesh.hpp"
#include "RoadGrade.hpp"

struct Scene;
namespace ridge {struct Map;}
namespace reach {struct Window;}
struct RoadTraffic {
    struct Node {Axis p;double metres,seconds,speed;};
    struct Route {
        const char* name;
        std::vector<Node> nodes;
        double left=0,right=0,bottom=0,top=0;
        bool distant(Vec3 eye)const{
            return eye.x<left-2651. || eye.x>right+2651. || eye.y<bottom-2651. || eye.y>top+2651.;
        }
        double period()const{return nodes.back().seconds;}
        Axis at(double distance)const{
            if(distance<=0)return nodes.front().p;
            if(distance>=nodes.back().metres)return nodes.back().p;
            auto b=std::upper_bound(nodes.begin(),nodes.end(),distance,[](double x,const Node& n){return x<n.metres;});
            auto& a=b[-1];
            return a.p+(b->p-a.p)*((distance-a.metres)/(b->metres-a.metres));
        }
        double location(double seconds)const;
        double locate(double seconds,size_t& segment)const;
        Axis nearby(double metres,size_t segment)const;
    };
    struct Vehicle {size_t route;double phase;int model,colour;};
    struct Pose {Axis p,heading;double opacity;double travel=0.,speed=0.;};
    enum { Bus=3,Motorbike=4,Cycle=5,Launch=6,Train=7 };
    struct Journey {Route path;int kind;double offset,speed;};
    RoadGrade grade,railDeck;
    std::vector<Journey> journeys;
    std::vector<Route> unscheduledRail;
    void schedule(const ridge::Map&);
    std::vector<Route> routes;
    std::vector<Vehicle> cars;
    static void body(Mesh&,const Land&,Axis p,Axis heading,int model,int colour,double range,double fade,const RoadGrade* deck=nullptr,bool fine=false);
    void plan(const ridge::Map&,const std::string& root="Data");
    Pose position(const Vehicle&,double)const;
    void draw(Mesh&,const Land&,Vec3 eye,Vec3 forward,double time,const reach::Window* district=nullptr,bool fine=true,Mesh* prints=nullptr,Scene* scene=nullptr)const;
};
