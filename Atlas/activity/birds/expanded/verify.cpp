#define Birds ReferenceBirds
#define birds referenceBirds
#include "../../../../check/birds/expanded/legacy/BirdActivity.hpp"
#undef birds
#undef Birds
#include "BirdActivity.hpp"
#include "BirdExhibit.hpp"
#include "AtlasGeodesy.hpp"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>

using activity::Birds;
using activity::ReferenceBirds;
using namespace activity::birds;

static void test(bool ok,const char* failure){if(!ok)throw std::runtime_error(failure);}

static Axis place(double lat,double lon){
    Axis p;
    test(ukgeo::locate(lat,lon,p.x,p.y,true),"Could not project area");
    return p;
}

static Weather atmosphere(int ordinal){
    Weather w;
    w.day=soaring::Legacy;
    w.ordinal=ordinal;
    w.from=.42;
    w.speed=6.5;
    w.seed=17;
    return w;
}

static void aim(Scene& s,Axis eye,Axis target,double lens){
    Axis forward=(target-eye).unit(),right=forward.cross({0,0,1}).unit(),up=right.cross(forward).unit();
    s.cam={airside::point(eye),airside::point(right),airside::point(up),airside::point(forward)};
    s.cam.tanH=float(lens);s.rig.aspect=16./9.;
}

static void validation(const Mesh& m,Species role,int detail=3){
    // Keep the previous limit for a bird at 19-100 spans. The new
    // close geometry fits inside the mute swan's earlier budget.
    auto budget=detail<3?4550u:role==Swan?9300u:7800u;
    test(!m.empty()&&m.size()%3==0&&m.size()<budget,"Unexpected bird vertex count");
    for(const auto& p:m){
        test(std::isfinite(p.p.x+p.p.y+p.p.z+p.c.x+p.c.y+p.c.z),"Nonfinite specimen surface");
        test(std::isfinite(p.n.x+p.n.y+p.n.z)&&(airside::xyz(p.n).length()>.98),"Degenerate specimen normal");
    }
}

static void gallery(){
    size_t max=0;
    for(int i=0;i<birdshow::variantCount;++i){
        const auto role=Species(i);
        double nominal=anatomy[role].span;
        Mesh neutral;
        birdshow::draw(neutral,i,17,.25,{birdshow::Posture::Glide,181});
        validation(neutral,role);
        Mesh near;
        birdshow::draw(near,i,17,.25,{birdshow::Posture::Glide,181,{.53,-.42,.73},2});
        validation(near,role,2);
        test(near.size()<neutral.size(),"Larger wing model at a distance");
        max=std::max(max,neutral.size());
        double left=0.,right=0.,front=0.,back=0.;
        for(auto v:neutral){
            left=std::max(left,double(v.p.y));right=std::max(right,-double(v.p.y));
            front=std::max(front,double(v.p.x));back=std::max(back,-double(v.p.x));
        }
        test(left+right>nominal*.81&&left+right<nominal*1.21,"Gliding spread differs from the species' physical scale");
        test(front>.081*nominal&&back>.075*nominal,"Specimen orientation is not forward along +X");
        Mesh first,later;
        birdshow::draw(first,i,17,.25);birdshow::draw(later,i,17,.75);
        validation(first,role);validation(later,role);
        test(first.size()==later.size(),"Wingbeat changes topology");
        double moving=0.;
        for(size_t k=0;k<first.size();++k)moving=std::max(moving,std::abs(double(first[k].p.z-later[k].p.z)));
        test(moving>.20*nominal,"Wingbeat does not articulate in model space");
        Mesh perched,banked,takeoff;
        birdshow::draw(perched,i,17,.25,{birdshow::Posture::Perched,181});
        birdshow::draw(banked,i,17,.25,{birdshow::Posture::Bank,181});
        birdshow::draw(takeoff,i,17,.25,{birdshow::Posture::Takeoff,181});
        validation(perched,role);validation(banked,role);validation(takeoff,role);
        double folded=0.;
        for(auto v:perched)folded=std::max(folded,std::abs(double(v.p.y)));
        test(folded<(left+right)*.35,"Folded wings remain fully extended");
        if(role>=originalSpecies){
            Mesh variant;
            birdshow::draw(variant,i,311,.25);
            validation(variant,role);
            double change=0.;
            for(size_t k=0;k<std::min(first.size(),variant.size());++k){
                V a=airside::xyz(first[k].p),b=airside::xyz(variant[k].p);
                V c=airside::xyz(first[k].c),d=airside::xyz(variant[k].c);
                change=std::max(change,(a-b).length()+(c-d).length());
            }
            test(change>.004,"Specimen seed does not affect pose or colour");
        }
    }
    Mesh invalid;
    test(!birdshow::draw(invalid,999,17,.25)&&invalid.empty(),"Gallery accepted an invalid variant");
    std::cout<<"Gallery validated "<<birdshow::variantCount<<" silhouettes, poses and individual effects. Peak "<<max<<" vertices in a gliding specimen\n";
}

template<class X,class Y>
static bool equal(const X& a,const Y& b){
    return a.seed==b.seed&&(a.point-b.point).length()==0.&&(a.velocity-b.velocity).length()==0.
        &&a.bank==b.bank&&a.effort==b.effort&&a.fade==b.fade&&a.clock==b.clock&&a.season==b.season
        &&a.count==b.count&&int(a.role)==int(b.role);
}

struct Place {
    const char* name;
    double latitude,longitude;
};

constexpr Place areas[]={
    {"South Downs",50.909,-.435},{"Cairngorms",57.090,-3.718},{"Eryri",53.070,-4.080},
    {"Somerset",51.155,-2.842},{"Norfolk Broads",52.677,1.563},{"East Lothian offshore",56.080,-2.556},
    {"Caithness coast",58.459,-3.246},{"Pennine moors",54.695,-2.174},{"London",51.560,-.147},
    {"Tees fringe",54.618,-1.151},{"Weald",51.059,.047},{"Firth of Clyde",55.809,-4.823},
    {"Torridon",57.468,-5.265},{"Chilterns",51.755,-.894},{"Severn",51.630,-2.690},
};

static void compare(const ReferenceBirds& reference,const Birds& legacy,const Birds& expanded){
    size_t checked=0,mixed=0,core=0,winterSeabirds=0,cloud=0;
    std::array<size_t,SpeciesCount> roles{};
    for(int ordinal:{16,85,130,172,209,280,333})for(const auto& area:areas){
        const auto p=place(area.latitude,area.longitude);
        auto w=atmosphere(ordinal);
        for(int t=-8120;t<11500;t+=127)for(bool observe:{false,true}){
            std::map<uint32_t,ReferenceBirds::Group> prior;
            reference.nearby(p.x,p.y,12200.,w,t,observe,[&](const auto& g){prior.emplace(g.seed,g);});
            auto verify=[&](const Birds& current,bool added){
                size_t found=0;
                std::set<uint32_t> occupied;
                current.nearby(p.x,p.y,12200.,w,t,observe,[&](const auto& a){
                    test(occupied.insert(a.seed).second,"Nearby encounter is doubled");
                    test(std::isfinite(a.point.x+a.point.y+a.point.z+a.velocity.x+a.velocity.y+a.velocity.z),"Invalid encounter");
                    if(a.role<originalSpecies){
                        test(prior.count(a.seed)&&equal(a,prior.at(a.seed)),"Expanded renderer changed an original encounter");
                        ++found;
                    }else{
                        test(added,"Unexpected species in the legacy data");
                        ++roles[a.role];
                        if(a.companion<SpeciesCount)++mixed;
                        if(ordinal==16){
                            test(a.role!=Tern&&a.role!=Swift&&a.role!=Martin&&a.role!=Osprey,
                                 "Summer-only migrant appeared in January");
                            winterSeabirds+=a.role==Guillemot||a.role==Kittiwake||a.role==Puffin;
                        }
                        if(a.role==Jackdaw&&a.point.x>-3500.&&a.point.x<27500.&&a.point.y>-2200.&&a.point.y<11000.){
                            test(observe,"Jackdaws overlap the original local flock");
                            ++core;
                        }
                        cloud+=a.role==Eagle;
                    }
                });
                test(found==prior.size(),"Expanded indexing removed an original encounter");
                checked+=found;
            };
            verify(legacy,false);verify(expanded,true);
        }
    }
    for(unsigned index=originalSpecies;index<SpeciesCount;++index)
        test(roles[index]>0,"New species did not appear under representative conditions");
    test(mixed>100&&core>20&&winterSeabirds>0&&cloud>10,"Mixed or regional sample is unexpectedly empty");
    std::cout<<"Exact original encounter comparisons "<<checked<<", mixed encounters "<<mixed
             <<", core observer jackdaws "<<core<<", winter auks and kittiwakes "<<winterSeabirds<<"\n";
    std::cout<<"Nearby groups by identifier:";
    for(unsigned i=originalSpecies;i<SpeciesCount;++i)std::cout<<' '<<i<<'='<<roles[i];
    std::cout<<'\n';
}

struct Take {
    const char* name;
    Species role;
    double latitude,longitude;
    int ordinal;
};

constexpr Take takes[]={
    {"HeronBroads",Heron,52.661,1.588,172},{"EgretSomerset",Egret,51.140,-2.805,167},
    {"SwanFen",Swan,52.462,-.129,160},{"GreylagForth",Greylag,56.006,-3.656,292},
    {"MallardWessex",Mallard,51.100,-1.583,162},{"OspreyHighland",Osprey,56.709,-4.421,178},
    {"LapwingLincoln",Lapwing,53.319,-.099,274},{"CurlewPennine",Curlew,54.645,-2.330,183},
    {"SwiftOxford",Swift,51.764,-1.287,164},{"MartinWeald",Martin,51.088,.311,169},
    {"JackdawWeald",Jackdaw,50.978,-.375,173},{"RookSomerset",Rook,51.192,-2.859,192},
    {"MagpieChiltern",Magpie,51.754,-.907,192},{"PheasantWeald",Pheasant,51.066,.279,196},
    {"TernLindisfarne",Tern,55.701,-1.782,164},{"PeregrineWelsh",Peregrine,53.212,-4.082,185},
    {"EagleTorridon",Eagle,57.512,-5.319,179},{"MarshHarrierFen",MarshHarrier,52.481,.246,166},
    {"HenHarrierHighland",HenHarrier,57.583,-4.653,167},{"PuffinNorthSea",Puffin,55.711,-1.565,179},
    {"GuillemotCairn",Guillemot,58.536,-3.351,179},{"CormorantSevern",Cormorant,51.608,-2.769,170},
    {"KittiwakeForth",Kittiwake,56.100,-2.488,178},{"GrousePennine",Grouse,54.729,-2.153,182},
    {"KingfisherAvon",Kingfisher,51.376,-2.436,174},{"GoldfinchSurrey",Goldfinch,51.174,-.549,203},
    {"JayWessex",Jay,51.178,-1.509,173},
};

static double landscape(const Land& land,Axis p){
    auto type=land.surface(p.x,p.y);
    double canopy=type==FieldSurface::Wood?28.:type==FieldSurface::Built?17.:0.;
    return land.height(p.x,p.y)+std::max(canopy,double(land.cover(p.x,p.y,0.)));
}

static double clearView(const Land& land,Axis a,Axis b){
    double floor=1.e9;
    for(int i=0;i<=8;++i){
        Axis p=a+(b-a)*(i/8.);
        floor=std::min(floor,p.z-landscape(land,p));
    }
    return floor;
}

static void film(Birds& birds,Scene& scene,const std::string& output){
    std::ofstream camera(output+"/passes.list");
    std::ofstream report(output+"/passes.tsv");
    camera<<std::fixed<<std::setprecision(7);
    report<<std::fixed<<std::setprecision(7);
    report<<"name\tvariant\tordinal\ttime\tseed\tvertices\teye-x\teye-y\teye-z\taim-x\taim-y\taim-z\ttanH\n";
    int found=0;
    for(const Take& take:takes){
        Axis region=place(take.latitude,take.longitude);
        const auto w=atmosphere(take.ordinal);
        double cost=1.e9,instant=0.,lens=.196;
        Birds::Actor picked;
        Axis eye{},target{};
        for(int t=-8770;t<12000;t+=17)birds.nearby(region.x,region.y,14700.,w,t,true,[&](const Birds::Group& group){
            if(group.role!=take.role||group.fade<.96)return;
            bool first=true;
            birds.participants(scene.land,group,[&](const auto& actor){
                if(!first)return;
                first=false;
                if(actor.role!=take.role)return;
                Axis p=actor.point;
                if(p.z<landscape(scene.land,p)+7.0||p.z>landscape(scene.land,p)+300.)return;
                Axis along=Axis{actor.velocity.x,actor.velocity.y,0.}.unit();
                double dist=std::clamp(actor.scale*10.0,6.7,13.8);
                const double d=std::hypot(p.x-region.x,p.y-region.y);
                for(double side:{-1.,1.}){
                    Axis across{along.y,-along.x,0.};
                    Axis camera=p+across*(dist*.91*side)+along*(dist*.45)+Axis{0.,0.,dist*.27};
                    double clearing=clearView(scene.land,camera,p);
                    if(clearing<6.)continue;
                    double quality=d+.07*std::abs(t)+15.*std::abs(actor.bank)+6.*std::abs(actor.effort-.58);
                    if(quality>=cost)continue;
                    picked=actor;
                    cost=quality;instant=t;eye=camera;target=p;
                    lens=std::clamp(4.6*actor.scale/dist,.145,.30);
                }
            });
        });
        if(cost>=1.e9){std::cout<<"No close film frame for "<<take.name<<'\n';continue;}
        scene.atmosphere=w;
        aim(scene,eye,target,lens);
        scene.cam.sun=soaring::sunlight(w.ordinal,w.solarTime(instant));
        scene.clearMotion();
        // Most passes use an observer and require no resolved air-column cue.
        birds.sampleLift(scene,instant,true);
        birds.draw(scene,instant);
        int vertices=0;
        for(const auto& vertex:scene.moving){
            Axis p=airside::xyz(vertex.p);
            if(elements::localCreature(vertex.kind))p=p+airside::xyz(scene.cam.eye);
            if((p-target).length()<2.6*picked.scale)++vertices;
        }
        test(vertices>100,"Chosen close encounter produced no identifiable model");
        const auto axis=target-eye;
        const double yaw=std::atan2(axis.x,axis.y)*180./pi;
        const double tilt=std::atan2(axis.z,std::hypot(axis.x,axis.y))*180./pi;
        const double fov=2.*std::atan(lens)*180./pi;
        camera<<take.name<<' '<<eye.x+502000.<<' '<<eye.y+108000.<<" 12 "<<yaw<<' '<<tilt<<' '<<fov
              <<" 1440 "<<take.ordinal<<" 12 B "<<instant<<' '<<eye.z<<'\n';
        report<<take.name<<'\t'<<int(take.role)<<'\t'<<take.ordinal<<'\t'<<instant<<'\t'<<picked.seed
              <<'\t'<<vertices<<'\t'<<eye.x<<'\t'<<eye.y<<'\t'<<eye.z<<'\t'<<target.x<<'\t'<<target.y<<'\t'<<target.z<<'\t'<<lens<<'\n';
        ++found;
    }
    test(found>=24,"Too few supported close film views");
    std::cout<<"Verified "<<found<<" new close flight cameras in installed terrain\n";
}

template<class B>
static double timing(const B& birds){
    auto now=std::chrono::steady_clock::now();
    unsigned counted=0;
    constexpr int calls=15000;
    auto p=place(52.673,1.529);
    auto w=atmosphere(172);
    for(int i=0;i<calls;++i)
        birds.nearby(p.x,p.y,4300.,w,i*.69,true,[&](const auto& g){counted+=g.count;});
    test(counted>500,"Performance workload is empty");
    return std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-now).count()/calls;
}

static void drawTiming(Birds& birds,Scene& scene){
    const auto start=std::chrono::steady_clock::now();
    size_t frames=0,visible=0,peak=0;
    scene.atmosphere=atmosphere(172);
    for(const auto& region:areas){
        Axis eye=place(region.latitude,region.longitude);
        eye.z=scene.land.height(eye.x,eye.y)+65.;
        for(int t=0;t<240;t+=2){
            const double direction=t*.119;
            aim(scene,eye,eye+Axis{130.*std::cos(direction),130.*std::sin(direction),7.},.78);
            scene.cam.sun=soaring::sunlight(172,scene.atmosphere.solarTime(t));
            scene.clearMotion();
            birds.draw(scene,t);
            peak=std::max(peak,scene.moving.size());
            visible+=!scene.moving.empty();
            ++frames;
        }
    }
    test(visible>100&&peak<46800,"Unexpected new bird draw budget");
    auto duration=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
    std::cout<<"Regional draw "<<duration/frames<<" microseconds/frame, "<<visible<<'/'<<frames
             <<" nonempty frames, peak "<<peak<<" vertices\n";
}

int main(int argc,char** argv){
    try{
        test(argc==4,"verify BASE_ROOT EXPANDED_ROOT INSTALLED_RESOURCES");
        std::cout<<std::fixed<<std::setprecision(3)<<std::unitbuf;
        ReferenceBirds reference;
        Birds current,expanded;
        test(reference.load(argv[1])&&current.load(argv[1]),"Original distribution did not load");
        test(expanded.load(argv[2]),"Expanded distribution did not load");
        gallery();
        compare(reference,current,expanded);
        auto before=timing(reference),after=timing(expanded);
        std::cout<<"Local bird search microseconds/frame "<<before<<" original and "<<after<<" expanded\n";
        Scene scene;
        test(scene.land.load(std::string(argv[3])+"/Downs.bin"),"Installed terrain is unavailable");
        film(expanded,scene,argv[2]);
        drawTiming(expanded,scene);
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
