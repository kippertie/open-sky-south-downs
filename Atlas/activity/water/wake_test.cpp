// From the atlas directory, compile with -std=c++17 -O2 -Isky/src.
// The production draw pass runs on a synthetic navigation route and water page.
#include "WaterActivity.hpp"
#include <cstdio>
#include <cstdlib>

namespace {
using namespace activity::water;

constexpr int pageX=-30000,pageY=-12000;
constexpr uint32_t navigableMask=48u;
constexpr double straightLength=520.;

void check(bool ok,const char* caseName,const char* variant=nullptr){
    if(ok)return;
    if(variant)std::fprintf(stderr,"%s: ",variant);
    std::fprintf(stderr,"%s failed\n",caseName);
    std::exit(1);
}

double level(double x,double y){
    return 40.+.00043*(x-pageX)+.00073*(y-pageY);
}

Node node(double x,double y,double s,double east,double north){
    return {float(x),float(y),float(level(x,y)),float(s),float(east),float(north)};
}

struct WetScene {
    std::unique_ptr<Scene> scene=std::make_unique<Scene>();
    std::shared_ptr<reach::Page> page=std::make_shared<reach::Page>();
    std::array<Node,2> straight{node(pageX+40,pageY+300,0,1,0),
                                node(pageX+560,pageY+300,straightLength,1,0)};

    WetScene(){
        int i=(pageX-reach::west)/reach::size,j=(pageY-reach::south)/reach::size;
        page->x=pageX;page->y=pageY;page->id=j*reach::columns+i;
        scene->district.data=std::make_shared<reach::Region>();
        scene->district.cache[reach::Window::slot(i,j)]=page;
        check(scene->district.find(pageX+300,pageY+300)==page.get(),"stream synthetic survey page");
        page->map.assign(reach::texels,navigableMask);
        constexpr int step=10,cells=reach::size/step;
        auto& relief=page->relief;
        relief.step=step;
        relief.draw=true;
        relief.mesh.reserve(6*cells*cells);
        const auto vertex=[](int x,int y){
            return Vertex{{float(x),float(y),float(level(x,y))},{},{},0.f};
        };
        for(int j=0;j<cells;++j)for(int i=0;i<cells;++i){
            const int x=pageX+i*step,y=pageY+j*step;
            auto a=vertex(x,y),b=vertex(x+step,y),c=vertex(x,y+step),d=vertex(x+step,y+step);
            relief.mesh.insert(relief.mesh.end(),{a,b,c,b,c,d});
        }
        scene->atmosphere.speed=6.7;
        scene->atmosphere.from=4.4;
        scene->cam.sun.z=.72f;
    }

    void look(Axis target){
        const auto eye=target+Axis{-34.,-55.,27.};
        const auto front=(target-eye).unit(),right=front.cross({0.,0.,1.}).unit();
        scene->cam.eye=yn(eye);
        scene->cam.front=yn(front);
        scene->cam.right=yn(right);
        scene->cam.up=yn(right.cross(front));
        scene->cam.tanH=.53f;
    }

    void draw(const Reach& route,const Node* path,double clock,const Assignment* assigned=nullptr){
        scene->moving.clear();
        scene->nearbyGlass.clear();
        drawReach(*scene,route,path,clock,assigned);
    }

    Axis world(const Vertex& vertex)const{
        const auto& eye=scene->cam.eye;
        return {double(vertex.p.x)+eye.x,double(vertex.p.y)+eye.y,double(vertex.p.z)+eye.z};
    }
};

bool finite(const Vertex& v){
    for(float n:{v.p.x,v.p.y,v.p.z,v.n.x,v.n.y,v.n.z,v.c.x,v.c.y,v.c.z,v.kind})
        if(!std::isfinite(n))return false;
    return true;
}

bool same(const Mesh& a,const Mesh& b){
    return a.size()==b.size()&&(a.empty()||std::memcmp(a.data(),b.data(),a.size()*sizeof(Vertex))==0);
}

size_t tagged(const Mesh& mesh,float tag){
    return std::count_if(mesh.begin(),mesh.end(),[=](const Vertex& v){return v.kind==tag;});
}

size_t ribbons(const Mesh& mesh){
    return tagged(mesh,elements::bowTag())+tagged(mesh,elements::washTag());
}

void checkWake(const WetScene& fixture,const char* variant){
    const auto& mesh=fixture.scene->nearbyGlass;
    check(!mesh.empty()&&mesh.size()%3==0,"wake triangle list",variant);
    for(const auto& v:mesh){
        check(finite(v)&&elements::waterMark(v.kind)&&v.n.z>=0.f&&v.n.z<=1.f,
              "finite water mark with legal strength",variant);
        const auto p=fixture.world(v);
        const double offset=v.kind==elements::wakeTag()?.028:.019;
        check(std::abs(p.z-level(p.x,p.y)-offset)<1.e-4,"wake sits on the streamed surface",variant);
    }
    for(float tag:{elements::bowTag(),elements::washTag()})
        check(std::any_of(mesh.begin(),mesh.end(),[=](const Vertex& v){return v.kind==tag&&v.n.z>.02f;}),
              tag==elements::bowTag()?"visible bow crests":"visible stern wash",variant);
}

Reach reachFor(Kind kind,size_t count,float speed){
    const auto& base=spec(Variant(kind));
    return {0u,uint32_t(count),11379u,uint16_t(kind),uint16_t(kind>=Coaster?Marine:0),
            speed,float(base.length),float(base.beam),0.f,9.f};
}

void checkVariants(WetScene& fixture){
    constexpr double distance=340.;
    fixture.look(at(fixture.straight.data(),fixture.straight.size(),distance,1).p);
    for(unsigned i=0;i<variantCount;++i){
        const auto model=Variant(i);
        const auto& form=spec(model);
        unsigned kind=0;
        for(;kind<Count&&!fitsRole(model,Kind(kind));++kind){}
        check(kind<Count,"model has a navigable route family",form.key);
        const float speed=kind==Narrowboat?1.7f:kind==Ferry?10.6f:
                          humanPower(form.drive)?2.3f:sail(form.drive)?3.4f:5.7f;
        const auto route=reachFor(Kind(kind),fixture.straight.size(),speed);
        const Assignment upgrade{route.key,uint16_t(i),uint16_t(kind|0x8000u),
                                  float(form.length),float(form.beam),speed};
        const Assignment* assigned=original(model)?nullptr:&upgrade;
        check(!assigned||accepts(route,upgrade),"assignment fits route",form.key);

        size_t fullVertices=0;
        for(bool detail:{true,false}){
            fixture.scene->detailedTraffic=detail;
            const double first=distance/speed;
            fixture.draw(route,fixture.straight.data(),first,assigned);
            const auto hull=fixture.scene->moving,wake=fixture.scene->nearbyGlass;
            check(!hull.empty()&&hull.size()%3==0,"hull triangle list",form.key);
            for(const auto& vertex:hull)
                check(finite(vertex)&&elements::localActor(vertex.kind),"finite camera-relative hull",form.key);
            checkWake(fixture,form.key);
            if(detail)fullVertices=ribbons(wake);
            else check(ribbons(wake)<fullVertices,"reduced settings keep a lighter wake",form.key);

            fixture.draw(route,fixture.straight.data(),first+1.31,assigned);
            check(!same(hull,fixture.scene->moving)&&!same(wake,fixture.scene->nearbyGlass),
                  "hull and wake move with the clock",form.key);
            fixture.draw(route,fixture.straight.data(),-2519.,assigned);
            fixture.draw(route,fixture.straight.data(),first,assigned);
            check(same(hull,fixture.scene->moving)&&same(wake,fixture.scene->nearbyGlass),
                  "byte-exact hull and wake after a seek",form.key);
            if(assigned){
                fixture.draw(route,fixture.straight.data(),first);
                check(!same(hull,fixture.scene->moving),"optional hull rendered in its assigned form",form.key);
            }
        }
    }
}

void checkPhase(WetScene& fixture){
    auto& scene=*fixture.scene;
    const auto here=at(fixture.straight.data(),fixture.straight.size(),340.,1);
    fixture.look(here.p);
    const auto draw=[&](double time){
        scene.nearbyGlass.clear();
        trail(scene,{12.,3.,6.1,1171u,Drive::Twin,false,false,false},time,68.,340.,180.,1.,
              [&](double aft){return at(fixture.straight.data(),fixture.straight.size(),here.arc-aft,1);});
        return scene.nearbyGlass;
    };
    for(bool detail:{true,false}){
        scene.detailedTraffic=detail;
        const auto before=draw(31.1),after=draw(31.63);
        check(before.size()==after.size(),"stable ribbon topology on open water");
        for(float tag:{elements::bowTag(),elements::washTag()}){
            double drift=0.,contrast=0.;
            for(size_t i=0;i<before.size();++i){
                const auto& a=before[i];
                const auto& b=after[i];
                if(a.kind!=tag)continue;
                check(b.kind==tag,"stable ribbon order under animation");
                drift=std::max(drift,double(std::abs(a.p.y-b.p.y)));
                contrast=std::max(contrast,double(std::abs(a.n.z-b.n.z)));
            }
            check(drift>.01&&contrast>.01,
                  tag==elements::bowTag()?"crests travel at fixed hull position":"wash churns at fixed hull position");
        }
    }
}

void checkBend(WetScene& fixture){
    constexpr double radius=75.;
    const Axis centre{pageX+300.,pageY+300.,0.};
    std::array<Node,73> bend{};
    for(size_t i=0;i<bend.size();++i){
        double theta=-2.4+.05*i;
        bend[i]=node(centre.x+radius*std::cos(theta),centre.y+radius*std::sin(theta),
                     radius*.05*i,-std::sin(theta),std::cos(theta));
    }
    auto route=reachFor(Cruiser,bend.size(),7.4f);
    fixture.scene->detailedTraffic=false;
    for(int direction:{1,-1}){
        route.flags=direction>0?0:Reverse;
        const double travelled=185.;
        const auto here=at(bend.data(),bend.size(),direction>0?travelled:bend.back().arc-travelled,direction);
        fixture.look(here.p);
        fixture.draw(route,bend.data(),travelled/route.speed);
        checkWake(fixture,"bending river");
        const Axis cross{-here.f.y,here.f.x,0.};
        double farthest=0.;
        for(const auto& v:fixture.scene->nearbyGlass){
            if(v.kind!=elements::washTag()||v.n.y!=0.f)continue;
            const auto p=fixture.world(v);
            const double radial=std::hypot(p.x-centre.x,p.y-centre.y);
            check(std::abs(radial-radius)<2.5,"wash stays near curved track");
            farthest=std::max(farthest,std::abs((p-here.p).dot(cross)));
        }
        check(farthest>35.,"wash follows the bend well beyond the hull tangent");
    }
}

void checkLimits(WetScene& fixture){
    auto route=reachFor(Cruiser,fixture.straight.size(),7.4f);
    auto& scene=*fixture.scene;
    fixture.look(at(fixture.straight.data(),fixture.straight.size(),340.,1).p);
    constexpr int dryStart=pageX+306;
    for(bool detail:{true,false}){
        scene.detailedTraffic=detail;
        fixture.page->map.assign(reach::texels,navigableMask);
        fixture.draw(route,fixture.straight.data(),340./route.speed);
        const auto fullSize=ribbons(scene.nearbyGlass);
        for(int width:{20,2}){
            const int dryEnd=dryStart+width;
            for(uint32_t mask:{128u,navigableMask|(2u<<29),navigableMask|(28u<<8),navigableMask|(1u<<31)}){
                fixture.page->map.assign(reach::texels,navigableMask);
                for(int y=pageY;y<pageY+reach::size;y+=2)
                    for(int x=dryStart;x<dryEnd;x+=2)fixture.page->map[fixture.page->cell(x,y)]=mask;
                fixture.draw(route,fixture.straight.data(),340./route.speed);
                checkWake(fixture,"interrupted navigation channel");
                const auto& clipped=scene.nearbyGlass;
                check(ribbons(clipped)<fullSize,"dry ground, bank or deck clips the wake");
                bool upstream=false,downstream=false;
                for(size_t i=0;i<clipped.size();i+=3){
                    const auto tag=clipped[i].kind;
                    if(tag!=elements::bowTag()&&tag!=elements::washTag())continue;
                    const bool before=fixture.world(clipped[i]).x<dryStart;
                    upstream|=before;downstream|=!before;
                    for(size_t j=i;j<i+3;++j){
                        const double sample=fixture.world(clipped[j]).x;
                        check(before?sample<dryStart:sample>=dryEnd,"no ribbon triangle spans rejected water");
                    }
                }
                check(upstream&&downstream,"wake resumes on navigable water beyond the gap");
            }
        }
    }

    fixture.page->map.assign(reach::texels,navigableMask);
    scene.detailedTraffic=false;
    for(int direction:{1,-1}){
        route.flags=direction>0?0:Reverse;
        for(double travelled:{.45,straightLength-.45}){
            const double arc=direction>0?travelled:straightLength-travelled;
            fixture.look(at(fixture.straight.data(),fixture.straight.size(),arc,direction).p);
            fixture.draw(route,fixture.straight.data(),travelled/route.speed);
            const auto& end=scene.nearbyGlass;
            check(tagged(end,elements::bowTag())>0,"parting wave within the open route");
            if(travelled<1.)check(tagged(end,elements::washTag())==0,"insufficient history for prop wash");
            for(const auto& sample:end){
                const double x=fixture.world(sample).x;
                check(x>=fixture.straight.front().x-.001&&x<=fixture.straight.back().x+.001,
                      "wake stays inside open route endpoints");
            }
        }
    }
}

void checkSeam(WetScene& fixture){
    auto& scene=*fixture.scene;
    auto next=std::make_shared<reach::Page>();
    next->x=pageX+reach::size;next->y=pageY;next->id=fixture.page->id+1;
    next->map.assign(reach::texels,navigableMask);
    const int i=(next->x-reach::west)/reach::size,j=(next->y-reach::south)/reach::size;
    scene.district.cache[reach::Window::slot(i,j)]=next;
    fixture.look({double(next->x),pageY+300.,40.});
    const auto draw=[&]{
        scene.nearbyGlass.clear();
        wavelet(scene,false,{.8f,.8f,.8f},6,[&](double u,Axis& p,Axis& side){
            const double x=next->x-35.+u*60.,y=pageY+300.;
            p={x,y,level(x,y)};
            side={0.,6.,0.};
            return .4f;
        },elements::washTag(),60.f);
    };
    draw();
    const size_t unobstructed=scene.nearbyGlass.size();
    // This single rejected cell is between both longitudinal and transverse
    // samples, just inside the neighbouring survey page.
    next->map[next->cell(next->x+1,next->y+303)]=128u;
    draw();
    check(!scene.nearbyGlass.empty()&&scene.nearbyGlass.size()<unobstructed,
          "reject an interior dry cell across the survey seam");
    for(size_t k=0;k<scene.nearbyGlass.size();k+=3){
        bool west=false,east=false;
        for(size_t n=k;n<k+3;++n){
            const double x=fixture.world(scene.nearbyGlass[n]).x;
            west|=x<next->x;east|=x>next->x+2;
        }
        check(!west||!east,"no wake spans a dry cell at the seam");
    }
}
} // namespace

int main(){
    WetScene fixture;
    checkVariants(fixture);
    checkPhase(fixture);
    checkBend(fixture);
    checkLimits(fixture);
    checkSeam(fixture);
    std::printf("Wake tests passed for %zu hulls (%u original, %zu optional), full and reduced detail.\n",
                variantCount,unsigned(Count),variantCount-Count);
}
