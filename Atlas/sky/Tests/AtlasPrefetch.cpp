// Exercise the background producer itself after synchronous generation.
// Road geometry, surveyed dwellings, garden paths, plants and road decks
// must be identical whichever thread the pilot reaches a page through.
#include "Scene.hpp"
#include "ReachBuild.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
#include <numeric>
#include <thread>

static bool matches(const pilotveg::Sites& a,const pilotveg::Sites& b){
    if(a.size()!=b.size())return false;
    for(size_t i=0;i<a.size();++i){
        auto& u=a[i];auto& v=b[i];
        if(u.x!=v.x||u.y!=v.y||u.z!=v.z||u.h!=v.h||u.width!=v.width||
           u.key!=v.key||u.first!=v.first||u.type!=v.type||u.open!=v.open)return false;
    }
    return true;
}
template<class T> static bool identical(const std::vector<T>& a,const std::vector<T>& b){
    return a.size()==b.size()&&(a.empty()||!std::memcmp(a.data(),b.data(),a.size()*sizeof(T)));
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    std::string root=argv[1];
    auto scene=std::make_unique<Scene>();
    assert(scene->land.load(root+"/Downs.bin")&&scene->land.region);
    auto& region=scene->district.data;
    region=std::make_shared<reach::Region>();assert(region->load(root));
    int pages=0,failures=0,walks=0,paths=0,houses=0,joins=0;
    size_t triangles=0,trees=0;
    // Includes rural and urban seams, steep ground and one coastal page.
    for(int id:{281461,281462,264177,264192,665697,622358,712254,475957,470605,450204,660188,
                258798,282547,309496,258800,282546,282545,321355,340848,154993,402486,151728}){
        reach::Page page;
        assert(page.load(*region,id));
        auto& entry=region->table[id];
        for(int part:{1,2}){
            Mesh copy;
            pilotveg::Sites plants;
            reach::Deck spans;
            uint32_t feet=0;
            std::thread background([&]{scene->buildDetail(page,part,copy,&plants,&spans,&feet);});
            reach::landscape(page,scene->land,entry,part==2);
            background.join();
            auto& layer=part==1?page.life:page.facade;
            bool ok=identical(layer.mesh,copy)&&matches(layer.woody,plants)&&feet==layer.feet;
            assert(feet%3==0&&feet<=copy.size()&&(!feet||part==2));
            for(size_t j=copy.size()-feet;j<copy.size();++j)assert(!pilotveg::replaced(copy[j].kind));
            if(part==1)for(int k=0;k<3;++k)ok&=identical(page.deck[k],spans[k]);
            if(!ok){
                ++failures;
                std::printf("Page %d layer %d differs, triangles %zu vs %zu, plants %zu vs %zu\n",
                    id,part,layer.mesh.size()/3,copy.size()/3,layer.woody.size(),plants.size());
            }
            triangles+=copy.size()/3;trees+=plants.size();
        }
        ++pages;walks+=page.paving.n;paths+=int(page.paths.size());houses+=page.surveyed;
        joins+=int(page.fronts.forms.size());
    }
    std::printf("%d pages, %d of %d layers differ. %zu triangles, %zu plants. %d pavements, %d threshold paths, %d mapped finishes, %d clearance forms.\n",
                pages,failures,2*pages,triangles,trees,walks,paths,houses,joins);
    assert(pages>=20&&walks&&paths&&houses&&joins&&trees&&triangles);
    return failures?1:0;
}
