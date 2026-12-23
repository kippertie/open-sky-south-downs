#pragma once
#include "SingleCab.hpp"
#include "CrewModels.hpp"
#include <memory>
struct Image;

namespace airdrome {
using namespace airside;
struct Detail {
    launchview::Wardrobe people;
    std::shared_ptr<Image> softwareCrew;
    pickup::Model singleCab,office,retriever;
    std::vector<uint16_t> stationIndices(station::Index& parts)const{
        std::vector<uint16_t> bank;
        for(auto model:{&singleCab,&retriever,&office}){
            const auto id=unsigned(model->use)-unsigned(wear::Pickup);
            if(id>=parts.truck.size())return {};
            for(unsigned i=0;i<parts.truck[id].size();i++)
                parts.truck[id][i]=station::Index::append(bank,model->part[i].indices);
        }
        if(people.ready)
            for(size_t i=0;i<people.models.size();++i)people.models[i].index(parts.crew[i],bank);
        return bank;
    }
    struct Line {
        pickup::Truck truck,trailer;
        std::array<pickup::Truck,2> support;
        std::array<pickup::Truck,5> carts;
        size_t cartCount=0;
        V centre{},pennant{};
        Mesh near,medium,far,windows,underbody;
        std::vector<standby::Parked> grid;
        struct Member {
            Mesh close,distant;
            int id=-1;
            Frame apron{{}};
            launchview::Pose pose{};
            V centre,neck;
            size_t faceStart=0,faceEnd=0;
            double phase=0.;
        };
        std::vector<Member> crew;
    };
    std::array<Line,4> launch;
    struct Member {
        Frame frame{{}};
        launchview::Pose pose{};
        Mesh distant;
        int id=0;
    };
    std::vector<Member> apronCrew;
    struct Sock {V at;double mast;};
    std::vector<Sock> socks;
    int buildings=0,trailers=0,gliders=0,tugs=0,liners=0,visitors=0;
    size_t triangles=0;
};
}
