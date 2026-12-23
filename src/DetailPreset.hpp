#pragma once
#include "Scene.hpp"
#include <array>

// Presets change only the optional detail passes. Keep the user's exposure,
// colour, camera, draw range, scaling and flight settings out of this operation.
// Bits follow the order of the seven preference items in the Rendering menu.
namespace graphics {
struct DetailPreset {
    static constexpr std::array<bool Scene::*,7> options{
        &Scene::portraitCrew,&Scene::fineShadows,&Scene::portraitPilot,
        &Scene::fineClouds,&Scene::detailedTraffic,&Scene::clearCoat,&Scene::groundRelief
    };
    static constexpr int all=(1<<options.size())-1;
    static constexpr int balanced=all&~(1<<3);  // standard cloud sampling
    static constexpr int recall=3;
    static constexpr std::array<int,3> modes{0,balanced,all};
    int previous=-1;
    static int read(const Scene& scene){
        int mask=0;
        for(size_t i=0;i<options.size();++i)if(scene.*options[i])mask|=1<<i;
        return mask;
    }
    static void apply(Scene& scene,int mask){
        for(size_t i=0;i<options.size();++i)scene.*options[i]=(mask&(1<<i))!=0;
    }
    static int mode(const Scene& scene){
        int mask=read(scene);
        for(int i=0;i<recall;++i)if(mask==modes[i])return i;
        return -1;
    }
    bool choose(Scene& scene,int index){
        if(index<0||index>recall)return false;
        int target=index==recall?previous:modes[index];
        int current=read(scene);
        if(target<0||target>all||current==target)return false;
        previous=current;
        apply(scene,target);
        return true;
    }
};
}
