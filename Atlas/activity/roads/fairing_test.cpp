// From the atlas directory, compile with sky/src/Land.cpp,
// -std=c++17 -O2 -Isky/src and -lz.
// This test uses synthetic route knots and terrain surveys.
#include "ReachBuild.hpp"
#include "FieldSurface.hpp"
#include "RouteFairing.hpp"
#include "VehicleKit.hpp"
#include <cstdio>
#include <cstdlib>

namespace {
using county::flow::runningTime;
using county::flow::steering;

void check(bool ok,const char* caseName){
    if(ok)return;
    std::fprintf(stderr,"%s failed\n",caseName);
    std::exit(1);
}

void near(double actual,double expected,double tolerance,const char* caseName){
    if(std::abs(actual-expected)<=tolerance)return;
    std::fprintf(stderr,"%s: expected %.8f, got %.8f\n",caseName,expected,actual);
    std::exit(1);
}

struct Point {float x,y,arc;};

template<size_t N>
Axis position(const std::array<Point,N>& path,double arc,double radius){
    const auto knot=std::lower_bound(path.begin()+1,path.end()-1,arc,
        [](const Point& p,double value){return p.arc<value;});
    return steering(path.data(),int(knot-path.begin()),int(N)-1,arc,radius);
}

void checkSteering(){
    constexpr std::array<Point,3> route{{{0,0,0},{20,0,20},{32,16,40}}};
    constexpr std::array<Point,3> reverse{{{32,16,0},{20,0,20},{0,0,40}}};
    constexpr double radius=6.;
    const double leftWeight=std::pow(5./6.,3.);
    const auto left=position(route,19.,radius);
    near(left.x,19.-.4*leftWeight,1.e-10,"steering before a bend");
    near(left.y,.8*leftWeight,1.e-10,"steering across a bend");
    near((position(route,20.,radius)-Axis{19.6,.8,0.}).length(),0.,1.e-10,"steering at a bend");
    const auto tangent=[&](double arc){
        return (position(route,arc+1.e-4,radius)-position(route,arc-1.e-4,radius))*5000.;
    };
    near((tangent(20.)-Axis{.8,.4,0.}).length(),0.,1.e-7,"continuous bend heading");
    near((tangent(14.)-Axis{1.,0.,0.}).length(),0.,1.e-7,"enter bend without a heading jump");
    near((tangent(26.)-Axis{.6,.8,0.}).length(),0.,1.e-7,"leave bend without a heading jump");
    near((position(route,28.,radius)-Axis{24.8,6.4,0.}).length(),0.,1.e-10,"untouched straight");
    near((position(route,20.,0.)-Axis{20.,0.,0.}).length(),0.,1.e-10,"zero steering radius");
    for(int i=0;i<=160;++i){
        double arc=i*.25;
        near((position(route,arc,radius)-position(reverse,40.-arc,radius)).length(),
             0.,1.e-10,"same steering path in reverse order");
    }

    constexpr std::array<Point,4> shortRoute{{{0,0,0},{3,0,3},{3,4,7},{0,4,10}}};
    near((position(shortRoute,0.,9.)-Axis{}).length(),0.,1.e-10,"fixed first endpoint");
    near((position(shortRoute,10.,9.)-Axis{0.,4.,0.}).length(),0.,1.e-10,"fixed last endpoint");
    const auto overlap=position(shortRoute,5.,9.);
    near(overlap.x,3.-1./27.,1.e-10,"overlapping bend kernels");
    near(overlap.y,2.,1.e-10,"balanced overlapping bends");
}

struct Run {double arc,fraction,speed;int next;};

template<size_t N>
Run run(const std::array<Point,N>& path,const std::array<float,N>& clock,
        double seconds,double radius,double pace){
    const auto knot=std::lower_bound(clock.begin()+1,clock.end()-1,seconds);
    const int i=int(knot-clock.begin());
    double u=(seconds-clock[i-1])/(clock[i]-clock[i-1]);
    Run result{path[i-1].arc+u*(path[i].arc-path[i-1].arc),u,0.,i};
    runningTime(path.data(),clock.data(),result.next,int(N)-1,seconds,radius,pace,
                result.arc,result.fraction,result.speed);
    return result;
}

void checkTimetable(){
    constexpr std::array<Point,3> accelerating{{{0,0,0},{20,0,20},{60,0,60}}};
    constexpr std::array<Point,3> slowing{{{0,0,0},{40,0,40},{60,0,60}}};
    constexpr std::array<float,3> times{0.f,4.f,8.f};
    for(double radius:{.65,.98,1.61}){
        const auto sample=[&](double t){return run(accelerating,times,t,radius,.84);};
        const auto mid=sample(4.);
        near(mid.arc,20.+5.*radius/6.,1.e-10,"distance at speed change");
        near(mid.speed,7.5*.84,1.e-10,"speed at speed change");
        check(mid.next==2,"accelerating across a distance knot");
        near(mid.fraction,(mid.arc-20.)/40.,1.e-10,"updated fraction past accelerating knot");
        const auto before=run(slowing,times,4.01,radius,1.17);
        check(before.next==1,"slowing across a distance knot");
        near(before.fraction,before.arc/40.,1.e-10,"updated fraction before decelerating knot");
        near(sample(0.).arc,0.,1.e-10,"scheduled departure distance");
        near(sample(8.).arc,60.,1.e-10,"scheduled arrival distance");
        near(sample(1.).speed,5.*.84,1.e-10,"unchanged departure speed");
        near(sample(7.).speed,10.*.84,1.e-10,"unchanged arrival speed");

        double previousArc=sample(0.).arc;
        for(int i=1;i<800;++i){
            double t=i*.01;
            auto state=sample(t);
            check(state.arc>previousArc,"monotone timetable distance");
            double derivative=(sample(t+1.e-4).arc-sample(t-1.e-4).arc)/2.e-4;
            near(state.speed,derivative*.84,1.e-6,"reported speed matches distance derivative");
            const auto reverse=run(slowing,times,8.-t,radius,.84);
            near(state.arc+reverse.arc,60.,1.e-10,"reversed timetable distance");
            near(state.speed,reverse.speed,1.e-10,"reversed timetable speed");
            previousArc=state.arc;
        }
    }
    constexpr std::array<Point,3> shortRoute{{{0,0,0},{1,0,1},{23,0,23}}};
    constexpr std::array<float,3> shortTimes{0.f,.25f,3.f};
    near(run(shortRoute,shortTimes,0.,9.,1.).arc,0.,1.e-10,"fixed short departure");
    near(run(shortRoute,shortTimes,.25,9.,1.).arc,1.+1./6.,1.e-10,"taper by the short stop");
    near(run(shortRoute,shortTimes,3.,9.,1.).arc,23.,1.e-10,"fixed short arrival");
}

std::vector<uint8_t> streetSurvey(int kind){
    std::array<xcstreets::Segment,60> segments{};
    for(size_t i=0;i<segments.size();++i){
        auto& segment=segments[i];
        segment.ax=int16_t(320*i);
        segment.bx=int16_t(320*(i+1));
        segment.ay=segment.by=300*32;
        segment.half=kind==16?1900:2850;
        segment.kind=uint8_t(kind);
    }
    const uint32_t header[]={uint32_t(segments.size()),0};
    std::vector<uint8_t> bytes(sizeof(header)+sizeof(segments));
    std::memcpy(bytes.data(),header,sizeof(header));
    std::memcpy(bytes.data()+sizeof(header),segments.data(),sizeof(segments));
    return bytes;
}

double terrain(double x,double y){
    const double rise=std::max(0.,1.-std::abs(x-300.)/5.);
    const double ditch=.93*std::max(0.,1.-std::abs(y-305.)/4.);
    return 20.+.015*x+rise-ditch;
}

struct PageDeck {
    const reach::Page& page;
    double height(const Land& land,double x,double y)const{
        return fieldroll::floorAt(page,x,y,land);
    }
};

void checkFormation(int kind){
    const bool rail=kind==16;
    constexpr uint32_t road=255u|(104u<<8);
    auto page=std::make_unique<reach::Page>();
    page->x=-30000;
    page->y=-12000;
    page->map.assign(reach::texels,road);
    for(int j=0;j<=60;++j)for(int i=0;i<=60;++i)
        page->z[j*61+i]=float(20.+.15*i);
    auto native=std::make_shared<reach::Native>();
    for(int j=0;j<reach::Native::side;++j)for(int i=0;i<reach::Native::side;++i)
        native->grid[j*reach::Native::side+i]=uint16_t(std::lround((terrain(i,j)+100.)*40.));
    page->native=native;
    const auto setMask=[&](int i,int j,uint32_t mask){
        page->map[page->cell(page->x+i,page->y+j)]=mask;
    };
    setMask(300,295,255u|(104u<<8)|(2u<<29));
    setMask(305,305,255u|(210u<<8));
    auto streets=streetSurvey(kind);
    reach::Entry entry;
    entry.tier=3;
    entry.streets={streets.data(),uint32_t(streets.size())};
    page->formWays(entry);
    check(bool(page->formation),"construct formation on regional survey");
    near(page->bedHeight(300,295),page->surveyHeight(300,295),1.e-6,"protect water bank");
    near(page->bedHeight(305,305),page->surveyHeight(305,305),1.e-6,"protect runway surface");
    near(page->bedHeight(300,350),page->surveyHeight(300,350),1.e-6,"local formation support");
    for(int i=0;i<=240;++i){
        const float distance=i*2.5f;
        near(page->bedHeight(distance,0),page->surveyHeight(distance,0),1.e-6,"keep south seam");
        near(page->bedHeight(distance,600),page->surveyHeight(distance,600),1.e-6,"keep north seam");
        near(page->bedHeight(0,distance),page->surveyHeight(0,distance),1.e-6,"keep west seam");
        near(page->bedHeight(600,distance),page->surveyHeight(600,distance),1.e-6,"keep east seam");
    }
    const float peak=page->surveyHeight(300,300);
    check(peak-page->bedHeight(300,300)>.3f,rail?"smooth rail crest":"smooth road crest");
    check(page->bedHeight(320,305)-page->surveyHeight(320,305)>.2f,
          rail?"recover rail formation beside ditch":"recover road formation beside ditch");
    near(page->bedHeight(480,300)-page->bedHeight(420,300),.9,.035,
         "preserve long grade");

    const PageDeck deck{*page};
    const Land land;
    const double x=page->x+300.,y=page->y+300.;
    const double z=deck.height(land,x,y);
    near(z,page->bedHeight(300,300),1.e-6,"contact follows formation mesh");
    check(peak-z>.3,"formed terrain used at contact");
    const double axle=rail?3.84:1.35,width=rail?.714:.84;
    const auto mount=[&](double direction){
        return groundfleet::mount(land,deck,{x,y,z},{direction,0.,0.},axle,width,75.,1.,0.,rail);
    };
    const auto forward=mount(1.),backward=mount(-1.);
    near((forward.p-backward.p).length(),0.,1.e-9,"same ride height facing back");
    near((forward.f+backward.f).length(),0.,1.e-9,"same pitch facing back");
    near((forward.l+backward.l).length(),0.,1.e-9,"same crossfall facing back");

    auto saved=page->formation;
    page->formWays(entry);
    check(*page->formation==*saved,"byte-exact formation rebuild");
    entry.tier=0;
    page->formWays(entry);
    check(!page->formation,"clear formation for a coarse entry");
    near(page->bedHeight(300,300),peak,1.e-6,"restore unchanged survey without formation");
}
} // namespace

int main(){
    checkSteering();
    checkTimetable();
    checkFormation(2);
    checkFormation(16);
    std::puts("Route steering, timetable, road and railway formation tests passed.");
}
