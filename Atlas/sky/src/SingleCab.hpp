#pragma once
#include "AirModels.hpp"
#include <array>
#include <cstdint>
#include <fstream>
#include <mutex>

// All launch layouts share each indexed model. Keep detailed surfaces in
// local coordinates until a close view calls for them. Source generators
// and the offline ambient bake are in Tools/SingleCab and Tools/Launch.
namespace airdrome::pickup {
using namespace airside;
constexpr double rearAxle=-1.345, frontAxle=1.740, halfTrack=.755;
constexpr double hitch=-2.833, ballHeight=.447;
enum Band { Distant, Approach, Close, Glass, Count };

// The airfield is crowned. A single rigid plane through the centreline
// can leave the fourth tyre hovering at the opposite edge of the strip.
// Sample once on assembly, then let the bottom of each tyre take up the
// small residual. The body, coupling and glass stay on their own plane.
struct Contacts {
    double error[2][2]{};
    double forward=0.,rear=0.,track=0.;
    template<class Build> void set(const Frame& pose,Build& site,double a,double b,double half){
        forward=a;rear=b;track=half;
        for(int x=0;x<2;++x)for(int y=0;y<2;++y){
            auto p=pose.at(x?half:-half,y?a:b,0.);
            // The survey already knows the hard runway height at this point.
            // Land receives the same callback only after the club is built.
            error[x][y]=std::clamp(site.ground(p.x,p.y)-p.z,-.028,.028);
        }
    }
    double compression(V p)const{
        if(!track||p.z>.186||std::abs(std::abs(p.x)-track)>.19||
            std::abs(p.y-(p.y>0.?forward:rear))>.37)return 0.;
        double t=std::clamp((.186-p.z)/.141,0.,1.);
        return t*t*(3.-2.*t)*error[p.x>0.][p.y>0.];
    }
};
struct Model {
    struct Sample {
        int16_t position[3],normal[3];
        uint8_t red,green,blue,finish;
    };
    static_assert(sizeof(Sample)==16,"Single cab sample layout");
    struct Part {
        std::vector<Sample> samples;
        std::vector<uint16_t> indices;
    };
    std::array<Part,Count> part;
    double step=.0001;
    wear::Use use=wear::Pickup;
    bool load(const std::string& root,const std::string& asset="SingleCab.bin"){
        std::ifstream file(root+"/"+asset,std::ios::binary);
        auto read=[&](auto* p,size_t count){
            file.read(reinterpret_cast<char*>(p),sizeof(*p)*count);
            return file.good();
        };
        char tag[8];
        if(!read(tag,8))return false;
        const bool large=asset=="LaunchOffice.bin";
        step=large?.0002:.0001;
        use=large?wear::Office:asset=="Retriever.bin"?wear::Retriever:wear::Pickup;
        if(std::string(tag,8)!=(large?"OSRIG001":"OSCAB001"))return false;
        for(auto& piece:part){
            uint32_t size[2];
            if(!read(size,2)||!size[0]||size[0]>65535||!size[1]||size[1]>90000)return false;
            piece.samples.resize(size[0]);piece.indices.resize(3*size[1]);
            if(!read(piece.samples.data(),size[0])||!read(piece.indices.data(),3*size[1]))return false;
            for(auto& v:piece.samples){
                auto n=v.normal;
                double m=(double(n[0])*n[0]+double(n[1])*n[1]+double(n[2])*n[2])/(32767.*32767.);
                if(m<.999||m>1.001||v.finish>7)return false;
            }
            for(auto i:piece.indices)if(i>=size[0])return false;
        }
        return file.peek()==std::ifstream::traits_type::eof();
    }
    void place(Band band,const Frame& pose,Mesh& out,const Contacts* feet=nullptr,bool service=false,bool compact=false)const{
        // Diffuse enamel, window, metallic silver, pressed steel, matte
        // rubber/plastic and the small prismatic reflectors in the lamps.
        constexpr float material[]={1.0078125f,1.0234375f,1.03515625f,1.0390625f,1.04296875f,1.046875f,1.05078125f,1.0546875f};
        const auto& piece=part[band];
        const auto finish=wear::Finish::parked(use,pose.o);
        std::vector<Vertex> unique;
        unique.reserve(piece.samples.size());
        for(const auto& v:piece.samples){
            auto p=v.position,n=v.normal;
            V local{p[0]*step,p[1]*step,p[2]*step};
            auto at=pose.at(local);
            if(feet&&local.z<.186)at.z+=feet->compression(local);
            auto normal=pose.rotate({n[0]/32767.,n[1]/32767.,n[2]/32767.}).unit();
            Vertex coat{point(at),point(normal),{v.red/255.f,v.green/255.f,v.blue/255.f},material[v.finish]};
            if(service&&v.finish==2){
                // Retain the silver panel's ambient bake beneath the red paint.
                coat.c=tone({.818f,.152f,.127f},v.red/145.f);
                coat.kind=material[6];
            }
            if(band!=Glass&&(v.finish==2||v.finish==3||v.finish==4||v.finish==6))
                finish.apply(coat,local);
            unique.push_back(coat);
        }
        if(compact){
            // Preserve the authored sample order for the shared index buffer.
            while(unique.size()%3)unique.push_back({});
            out=std::move(unique);
            return;
        }
        out.reserve(out.size()+piece.indices.size());
        for(auto i:piece.indices)out.push_back(unique[i]);
    }
};
struct Truck {
    Frame pose{{0,0,0}};
    Contacts feet;
    bool service=false;
    struct Batch {
        mutable std::once_flag bake;
        mutable Mesh geometry;
    };
    std::array<Batch,3> bodies,compact;
    const Mesh& mesh(const Model& truck,Band band,bool indexed=false)const{
        const auto& batch=(indexed?compact:bodies)[band];
        std::call_once(batch.bake,[&](){
            truck.place(band,pose,batch.geometry,&feet,service,indexed);
        });
        return batch.geometry;
    }
    template<class Camera> Band band(const Camera& camera,double scale=1.)const{
        auto delta=pose.at(0.,0.,.9)-xyz(camera.eye);
        double d2=delta.dot(delta),depth=delta.dot(xyz(camera.front));
        // Always leave a low cost caster in the shadow pass, even when
        // looking away. Zoom changes the useful distance of each mesh.
        double w=std::max(.22f,camera.tanH),edge=std::sqrt(1.+w*w)*3.05*scale;
        if(depth< -3.05*scale||std::abs(delta.dot(xyz(camera.right)))>depth*w+edge)return Distant;
        double span=std::min(176.,std::clamp(48./w,38.,178.)*scale);
        if(d2<span*span)return Close;
        span=std::min(630.,std::clamp(236./w,188.,630.)*scale);
        return d2<span*span?Approach:Distant;
    }
};
}
