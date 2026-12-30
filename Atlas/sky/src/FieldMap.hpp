#pragma once
// Included after ReachBuild. The physics thread uses a private, bounded
// page cache. It never reads the camera's in-flight page/mesh buffers.
#include "Strike.hpp"
#include "XCStructuresStrike.hpp"
#include "XCArchitectureStrike.hpp"
#include "AtlasPlacesStrike.hpp"
#include "FieldSurface.hpp"
namespace strike {
template<class Sample>
inline void house(Grid& grid,const ridge::House& h,Sample ground){
    auto roof=ridge::Roof(h);
    float z=ground(h.p),lo=z,hi=z;
    for(float a:{-.5f,.5f})for(float b:{-.5f,.5f}){
        float q=ground(h.p+h.u*(a*h.l)+h.u.left()*(b*h.w));
        lo=std::min(lo,q);hi=std::max(hi,q);
    }
    grid.add({h.p.x,h.p.y,h.u.x,h.u.y,h.l*.5f,h.w*.5f,lo-.3f,
              std::max(z+roof.height,hi+.52f*roof.height),roof.rise,Contact::Building});
}
struct Survey {
    Grid home{0,0,24000,9000};
    // Small independent grids include static gliders, trailers and fittings.
    // Avoid indexing these objects into the clamped edge of the home survey.
    Grid lasham{-35450,34500,2610,1940},parham{4630,6400,1430,1130},ringmer{45450,5600,1450,1180};
    Grid bognor{-7792,-7540,750,1320},odiham{-29216,40016,2368,1920};
    Grid goodwood{-15480,-1312,1600,1376},shoreham{17416,-3312,1440,1472};
    std::array<std::unique_ptr<Grid>,4> launch;
    std::vector<Grid> outfields;
    Grid* outfield(double x,double y){
        for(auto& g:outfields)if(x>g.x0+64&&x<g.x0+960&&y>g.y0+64&&y<g.y0+960)return &g;
        return &outfields.emplace_back(int(x)-512,int(y)-512,1024,1024);
    }
    Grid* fixtures(double x,double y){
        if(x>=-35450&&x< -32840&&y>34500&&y<36440)return &lasham;
        switch(airdrome::club(x,y)){
            case 2:return &parham;
            case 3:return &ringmer;
            case 4:return &bognor;
            case 5:return &odiham;
            case 6:return &goodwood;
            case 7:return &shoreham;
            default:return nullptr;
        }
    }
    // Keep both the surface and its axis in the original byte per 5 m cell.
    // Sixteen axial bins bound the bearing error to 5.625 degrees.
    struct Plot {
        uint8_t bits=0;
        operator FieldSurface()const{return FieldSurface(bits&15);}
        void operator=(FieldSurface s){bits=(bits&240)|uint8_t(s);}
        double angle()const{return (bits>>4)*(M_PI/16.);}
        void set(FieldSurface s,uint32_t crop){
            int bin=int(std::lround((1.-int(crop&255))*(16./253.)));
            bits=uint8_t(((bin&15)<<4)|int(s));
        }
    };
    static_assert(sizeof(Plot)==1&&int(FieldSurface::Runway)<16);
    std::vector<Plot> plots;
    std::shared_ptr<const reach::Region> region;
    struct Tile {
        reach::Page page;
        std::unique_ptr<Grid> grid;
    };
    std::array<std::unique_ptr<Tile>,9> tiles;
    static bool core(double x,double y){return x>=0&&x<24000&&y>=0&&y<9000;}
    Tile* tile(int i,int j){
        if(!region||!reach::valid(i,j))return nullptr;
        auto& t=tiles[i%3+3*(j%3)];
        int id=i+j*reach::columns;
        if(!t||t->page.id!=id){
            auto next=std::make_unique<Tile>();
            if(!next->page.load(*region,id))return nullptr;
            t=std::move(next);
        }
        return t.get();
    }
    static int col(double x){return int(std::floor((x-reach::west)/600));}
    static int row(double y){return int(std::floor((y-reach::south)/600));}
    FieldSurface field(double x,double y){
        if(airdrome::paved(x,y))return FieldSurface::Runway;
        if(airdrome::mown(x,y))return FieldSurface::Grass;
        if(core(x,y))return plots[(1799-int(y/5))*4800+int(x/5)];
        auto t=tile(col(x),row(y));
        return t?fieldroll::classify(t->page,x,y):FieldSurface::Rough;
    }
    double bearing(double x,double y){
        if(core(x,y))return plots[(1799-int(y/5))*4800+int(x/5)].angle();
        auto t=tile(col(x),row(y));
        if(!t||t->page.pasture.empty())return 0.;
        return (t->page.pasture[t->page.cell(float(x),float(y))]&31)*(M_PI/32.);
    }
    double height(double x,double y,const Land& land){
        if(core(x,y))return RoadGrade::ground(land,x,y);
        auto t=tile(col(x),row(y));
        return t?fieldroll::floorAt(t->page,x,y,land):land.height(x,y);
    }
    void populate(Tile& t,const Land& land){
        auto& p=t.page;
        auto& entry=region->table[p.id];
        t.grid=std::make_unique<Grid>(p.x,p.y,600,600);
        // Instantiate from the same procedural recipe and seed as both
        // scenery layers. Discard triangles directly after collecting sites.
        if(entry.tier){
            auto box=[&](float x,float y,float ux,float uy,float l,float w,float lo,float hi){
                t.grid->add({x,y,ux,uy,l,w,lo,hi,0,Contact::Obstacle});
            };
            xcfootways::contacts(p,land,entry,box);
            xcstreets::contacts(p,land,entry,box);
        }
        reach::forHouses(p,land,[&](ridge::House h){
            if(entry.tier||h.fit)xcgardens::orient(h,p,entry);
            house(*t.grid,h,[&](ridge::XY u){return p.height(u.x,u.y,land);});
        });
        if(!p.core||p.river||entry.raw>reach::planOffset||!entry.spans.empty()){
            for(bool detail:{false,true}){
                // Tower and wire contacts come from the independent 3-D
                // index, so the physics pass can skip their render mesh.
                reach::landscape(p,land,entry,detail,false);
                auto& l=detail?p.facade:p.life;
                t.grid->plant(l.woody);l=reach::Layer{};
            }
        }
    }
    Contact strike(Flight& f,Axis prior,const Land& land){
        Envelope aircraft;
        double clearance=f.z-land.height(f.x,f.y);
        if(clearance<550.&&xc::structures::hit(land,f,prior,aircraft))return Contact::Obstacle;
        if(clearance<460.&&xc::places::hit(land,f,prior,aircraft))return Contact::Building;
        if(clearance<190.&&xc::architecture::hit(land,f,prior,aircraft))return Contact::Building;
        if(clearance>85.)return Contact::None;
        for(auto& g:outfields)if(f.x>=g.x0&&f.x<=g.x0+1024&&f.y>=g.y0&&f.y<=g.y0+1024){
            auto result=g.check(f,prior,aircraft);
            if(result!=Contact::None)return result;
        }
        if(auto g=fixtures(f.x,f.y)){
            auto result=g->check(f,prior,aircraft);
            if(result!=Contact::None)return result;
            if(g==&lasham&&unsigned(f.launchLayout)<launch.size()&&launch[f.launchLayout]){
                result=launch[f.launchLayout]->check(f,prior,aircraft);
                if(result!=Contact::None)return result;
            }
        }
        if(RangeGrid::edge(f.x,f.y)<135){
            auto result=home.check(f,prior,aircraft);
            if(result!=Contact::None)return result;
        }
        // A mapped building can overhang its owner's page by up to
        // 116 m. Check across page boundaries before the tips arrive.
        for(int j=row(f.y-128);j<=row(f.y+128);j++)for(int i=col(f.x-128);i<=col(f.x+128);i++){
            int id=j*reach::columns+i;
            if(!region||!reach::valid(i,j))continue;
            if(core(reach::west+600*i,reach::south+600*j)&&!region->table[id].wet&&region->table[id].raw==reach::planOffset)continue;
            if(auto p=tile(i,j)){
                if(!p->grid)populate(*p,land);
                auto result=p->grid->check(f,prior,aircraft);
                if(result!=Contact::None)return result;
            }
        }
        return Contact::None;
    }
    void fields(const Scene& s,const Image& os){
        plots.resize(4800*1800);
        for(int y=0;y<1800;y++)for(int x=0;x<4800;x++){
            int n=x+4800*y;
            unsigned code=s.surfaces.empty()?0:s.surfaces[(5*y+2)/2*12000+(5*x+2)/2];
            bool water=!os.pixels.empty()&&(os.pixels[n]&0xff00u);
            auto crop=s.cultivation.pixels[n];
            plots[n].set(fieldroll::classify(crop,code,water),crop);
        }
    }
};
inline bool install(Scene& s,const std::string& root,std::shared_ptr<Survey> map){
    map->region=s.district.data;
    map->home.plant(s.woody.sites);
    ridge::Map buildings;
    if(!buildings.load(root))return false;
    // Separate paved roads from tracks and runways. The protected-ground
    // channel also includes grass fields used by the aerodromes.
    ridge::Grid cells(4800,1800);
    buildings.segments([&](const ridge::Way& w,ridge::XY a,ridge::XY b){
        bool path=w.kind==ridge::Foot||w.kind==ridge::Bridle||w.kind==ridge::Track;
        if(path||w.kind==ridge::Runway)
            cells.stroke(a,b,.5f*w.width+1.5f,[&](int i,float){
                auto& plot=map->plots[i];
                if(path&&plot==FieldSurface::Road)plot=FieldSurface::Rough;
                if(!path&&plot!=FieldSurface::Water&&plot!=FieldSurface::Built)plot=FieldSurface::Grass;
            });
    });
    buildings.segments([&](const ridge::Way& w,ridge::XY a,ridge::XY b){
        bool water=w.kind==ridge::River||w.kind==ridge::Stream;
        if(water||w.kind==ridge::Rail||(w.kind>=ridge::Service&&w.kind<=ridge::Dual))
            cells.stroke(a,b,.5f*w.width,[&](int i,float){
                auto& plot=map->plots[i];
                if(water)plot=FieldSurface::Water;
                else if(plot!=FieldSurface::Water&&plot!=FieldSurface::Built)plot=FieldSurface::Road;
            });
    });
    for(auto& h:buildings.houses)if(!airdrome::customBuilding(h.p.x,h.p.y))house(map->home,h,[&](ridge::XY p){return float(RoadGrade::ground(s.land,p.x,p.y));});
    for(auto p:s.fencePosts)
        map->home.add({p.x,p.y,1,0,.08f,.08f,p.z-1.3f,p.z,0,Contact::Obstacle});
    s.fencePosts.clear();
    s.land.field=[map](double x,double y){return map->field(x,y);};
    s.land.rowBearing=[map](double x,double y){return map->bearing(x,y);};
    s.land.runwayHeight=[map](double x,double y,const Land& l){return map->height(x,y,l);};
    s.land.obstacle=[map](Flight& f,Axis last,const Land& l){return map->strike(f,last,l);};
    fprintf(stderr,"Ground contact: %zu home trees and shrubs, %zu buildings and posts\n",
            map->home.trees.size(),map->home.walls.size());
    return true;
}
}
