#pragma once
#include "Mesh.hpp"
#include <fstream>
#include <string>

// Local cockpit occupant, drawn in external views. Geometry is in the same forward,
// starboard and up construction frame as the canopy loft. Normals, texture
// coordinates and baked ambient occlusion live at UV-split vertices.
struct FlightPortrait {
    struct Sample {Vec3 p,n,uv;};
    static_assert(sizeof(Sample)==9*sizeof(float));
    std::vector<Sample> mesh;
    std::vector<uint16_t> order;
    bool available()const{return !order.empty();}
    bool load(const std::string& resource){
        mesh.clear();order.clear();
        std::ifstream in(resource+"/FlightHead.bin",std::ios::binary|std::ios::ate);
        if(!in)return false;
        auto length=in.tellg();
        in.seekg(0);
        uint32_t h[4]={};
        if(!in.read(reinterpret_cast<char*>(h),sizeof(h))||
           h[0]!=0x3148534f||h[1]<128||h[1]>65535||h[2]<128||h[2]>65535||h[3]!=36||
           length!=std::streamoff(sizeof(h)+h[1]*sizeof(Sample)+h[2]*6))return false;
        std::vector<Sample> local(h[1]);
        std::vector<uint16_t> index(size_t(h[2])*3);
        if(!in.read(reinterpret_cast<char*>(local.data()),sizeof(Sample)*local.size())||
           !in.read(reinterpret_cast<char*>(index.data()),sizeof(uint16_t)*index.size()))return false;
        for(auto& v:local){
            auto n=v.n;
            float q=n.x*n.x+n.y*n.y+n.z*n.z;
            if(!(q>.97f&&q<1.03f&&v.p.x>.31f&&v.p.x<.81f&&std::abs(v.p.y)<.23f&&
                 v.p.z>.18f&&v.p.z<.65f&&v.uv.x>=0&&v.uv.x<=1&&v.uv.y>=0&&v.uv.y<=1&&
                 v.uv.z>=-1.001f&&v.uv.z<=1.001f))return false;
        }
        for(auto i:index)if(i>=local.size())return false;
        mesh.swap(local);order.swap(index);return true;
    }
};
