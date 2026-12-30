// A survey line crosses a route once. The production scheduler decides
// presence, model, lane and fade at each scheduled crossing.
#include "Scene.hpp"
#include "ReachBuild.hpp"
#include "CountyTraffic.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>

namespace {
using county::Network;
using county::flow::Actor;
using county::flow::Diary;
using county::flow::Line;
using county::flow::Mix;
constexpr int roadModels=county::flow::Diesel;
constexpr unsigned bins=24;

void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}

struct Site {int id;double x,y;};
struct Gate {int site,part;uint32_t index;double arc;int scan;};
struct Case {int site,ordinal;std::string reason;};
struct Measurement {
    unsigned active=0,visible=0,slots=0,probed=0;
    double weight=0.,nominal=0.,samplingVariance=0.;
    std::array<unsigned,roadModels> model{};
    void add(const Actor& actor,double fade,unsigned expansion){
        require(actor.model>0&&actor.model<roadModels,"non-road model at road gate");
        active+=expansion;weight+=fade*expansion;
        if(fade>=.50){
            visible+=expansion;model[actor.model]+=expansion;
            samplingVariance+=expansion*(expansion-1.);
        }
    }
};

template<class Visit>
void geometry(const Network& network,int part,uint32_t index,Visit visit){
    if(part==0){
        const auto& r=network.lines.at(index);
        visit(r,network.shape.data()+r.first);
    }else{
        auto convert=[&](const auto& table){
            require(index<table.header.lines,"gate route outside loaded section");
            const auto& v=table.routes[index];
            Network::Route r{v.first,v.number,v.key,v.kind,bool(v.one),false,v.speed,
                             v.minX,v.minY,v.maxX,v.maxY,true,part==2};
            visit(r,table.nodes+r.first);
        };
        if(part==1)convert(network.expansion);
        else convert(network.national);
    }
}

template<class Point>
Axis atArc(const Point* points,int n,double arc){
    auto end=points+n;
    auto b=std::lower_bound(points+1,end,arc,[](const auto& p,double v){return p.arc<v;});
    if(b==end)b=end-1;
    auto a=b-1;
    double blend=std::clamp((arc-a->arc)/(b->arc-a->arc),0.,1.);
    return {a->x+(b->x-a->x)*blend,a->y+(b->y-a->y)*blend,0.};
}
template<class Point>
double routeTime(const Point* points,int n,const float* seconds,double arc){
    auto end=points+n;
    auto b=std::lower_bound(points+1,end,arc,[](const auto& p,double v){return p.arc<v;});
    if(b==end)b=end-1;
    auto a=b-1;
    double f=std::clamp((arc-a->arc)/(b->arc-a->arc),0.,1.);
    int j=int(b-points);
    return seconds[j-1]+double(seconds[j]-seconds[j-1])*f;
}

void inspect(const Network& n,const std::string& input,const std::string& output){
    std::ifstream is(input);
    std::ofstream out(output);
    out<<"site\tpart\tindex\tkey\tkind\tone\tflags\tarc\tlength\tdistance\tx\ty\tdx\tdy\tstraight\tleftEdge\tlocalGate\tprevGate\tnextGate\tpeak\tlanes\tlaneA\tlaneB\tweight\towner\n";
    out<<std::fixed<<std::setprecision(7);
    Site site{};
    constexpr double search=72.;
    while(is>>site.id>>site.x>>site.y){
        Axis p{site.x-502000.,site.y-108000.,0.};
        auto route=[&](const auto& r,const auto* b,int part,uint32_t index){
            if(r.kind>8||p.x<r.minX-search||p.x>r.maxX+search||p.y<r.minY-search||p.y>r.maxY+search)return;
            const auto& section=n.movement.parts[part];
            const auto& l=section.lines[index];
            double best=search*search,where=0.;
            for(int j=1;j<int(r.number);++j){
                const Axis a{b[j-1].x,b[j-1].y,0.},v{b[j].x-a.x,b[j].y-a.y,0.};
                const double sq=v.dot(v);
                if(sq<.01)continue;
                double f=std::clamp((p-a).dot(v)/sq,0.,1.);
                Axis gap=p-(a+v*f);
                double dist=gap.dot(gap);
                if(dist<best){best=dist;where=b[j-1].arc+(b[j].arc-b[j-1].arc)*f;}
            }
            if(best>=search*search)return;
            Axis centre=atArc(b,r.number,where);
            Axis before=atArc(b,r.number,where-20.);
            Axis after=atArc(b,r.number,where+20.);
            Axis in=(centre-before).unit(),outward=(after-centre).unit(),dir=(after-before).unit();
            Mix mix(section.signals+l.first,l,where);
            auto sample=uint32_t(std::clamp(int(std::floor(where*l.number/l.metres)),0,int(l.number)-1));
            int owner=RangeGrid::original(centre.x,centre.y)?0:xc::contains(centre.x,centre.y)?1:gb::atlas(centre.x,centre.y)>=0?2:3;
            out<<site.id<<'\t'<<part<<'\t'<<index<<'\t'<<r.key<<'\t'<<r.kind<<'\t'<<r.one<<'\t'<<l.flags
               <<'\t'<<where<<'\t'<<l.metres<<'\t'<<std::sqrt(best)
               <<'\t'<<centre.x+502000.<<'\t'<<centre.y+108000.<<'\t'<<dir.x<<'\t'<<dir.y<<'\t'<<in.dot(outward)
               <<'\t'<<std::min(where,double(l.metres)-where)<<'\t'<<l.first+sample
               <<'\t'<<l.first+(sample?sample-1:0)<<'\t'<<l.first+std::min<int>(sample+1,l.number-1)
               <<'\t'<<l.peak<<'\t'<<int(l.lanes)<<'\t'<<int(mix.a.lanes)<<'\t'<<int(mix.b.lanes)
               <<'\t'<<mix.weight()<<'\t'<<owner<<'\n';
        };
        if(RangeGrid::oldGap(p.x,p.y)<195.){
            std::vector<uint32_t> keys;
            for(int y=n.row(p.y-230);y<=n.row(p.y+230);++y)
            for(int x=n.col(p.x-230);x<=n.col(p.x+230);++x){
                const auto& bin=n.bins[y*n.W+x];keys.insert(keys.end(),bin.begin(),bin.end());
            }
            std::sort(keys.begin(),keys.end());keys.erase(std::unique(keys.begin(),keys.end()),keys.end());
            for(auto i:keys)route(n.lines[i],n.shape.data()+n.lines[i].first,0,i);
        }
        auto subsector=[&](const auto& file,int part){
            file.nearby(p.x,p.y,[&](const auto& v,const auto* b){
                const Network::Route r{v.first,v.number,v.key,v.kind,bool(v.one),false,v.speed,
                                       v.minX,v.minY,v.maxX,v.maxY,true,part==2};
                route(r,b,part,uint32_t(&v-file.routes));
            });
        };
        subsector(n.expansion,1);
        subsector(n.national,2);
    }
    require(is.eof(),"bad point input");
}

using Hours=std::array<Measurement,bins>;

template<class R,class Point>
void count(const Network& net,const R& r,const Point* b,const Gate& g,const Case& c,std::ostream& output,
           size_t& sceneChecks,size_t& scans,std::array<unsigned,3>& frameChecks,bool exact){
    using namespace county::flow;
    const auto& section=net.movement.parts[g.part];
    const auto& line=section.lines[g.index];
    const auto* signals=section.signals+line.first;
    const auto* secs=section.seconds+r.first;
    if(!line.peak)return;
    require(g.arc>0.&&g.arc<line.metres,"bad passage gate");
    auto pos=atArc(b,r.number,g.arc);
    auto tangent=(atArc(b,r.number,g.arc+9.)-atArc(b,r.number,g.arc-9.)).unit();
    Vec3 eye{float(pos.x),float(pos.y),80.f};
    const double timeAtGate=routeTime(b,r.number,secs,g.arc);
    const int directions=r.one?1:2;
    const double midnight=-(12.+(c.ordinal>=88&&c.ordinal<298?1.:0.))*3600.;
    const Mix mix(signals,line,g.arc);
    const double cap=net.movement.pattern.peak[line.group];
    const double predicted=line.peak*mix.weight()/cap*24.;
    for(int d=0;d<directions;++d){
        Hours tally{};
        bool networkVerified=false;
        const double target=d?line.metres-g.arc:g.arc;
        const double reach=d?line.seconds-timeAtGate:timeAtGate;
        for(int lane=0;lane<line.lanes;++lane){
            const double laneRate=line.peak*laneFraction(line.lanes,lane);
            const double stride=3600./laneRate;
            const uint32_t seed=toss(r.key+uint32_t(88339*d+17863*lane));
            const double start=uniform(seed+251)*stride;
            const double pace=line.lanes>1?.897+.135*lane/(line.lanes-1):1.;
            const double open=lane==0?1.:(mix.a.lanes>lane?1.:0.)*(1.-blend(mix.u))+(mix.b.lanes>lane?1.:0.)*blend(mix.u);

            for(unsigned hour=0;hour<bins;++hour){
                // The baked curve is piecewise linear with knots on the
                // half hour. Quarter-hour midpoints integrate an hour.
                for(double offset:{900.,2700.}){
                    double now=midnight+hour*3600.+offset;
                    Clock clock(net.movement.pattern,now,c.ordinal);
                    tally[hour].nominal+=.5*laneRate*clock.fraction[line.group]*mix.weight()*open;
                }
            }
            auto floor=[&](double t){return int64_t(std::floor((t-start-reach/pace)/stride));};
            for(int64_t slot=floor(midnight)-1;slot<=floor(midnight+86400.)+1;++slot){
                const uint32_t serial=toss(seed+uint32_t(slot)*0x9e3779b9u);
                // The slot family exposes times to probe. Use the real
                // Visit callback for presence, opacity and class.
                const double jitter=county::flow::roadJitter(r.kind,stride);
                const double departure=start+(double(slot)+(2.*uniform(serial+191)-1.)*jitter)*stride;
                const double instant=departure+reach/pace;
                const double local=(instant-midnight)/3600.;
                if(local<0.||local>=24.)continue;
                const int hour=int(local);
                auto& h=tally[hour];
                ++h.slots;
                const bool fullHour=g.scan&&c.reason=="profile"&&c.ordinal==197&&(hour==8||hour==12||hour==17);
                unsigned expansion=exact||fullHour?1:laneRate>=1400.?16:laneRate>=650.?8:laneRate>=250.?4:laneRate>=110.?2:1;
                // Keep low-volume and validation windows exact. For
                // dense lanes an independent hash samples the slot list
                // with probability 1/expansion. Record the weights and
                // sampling variance alongside the direct callback result.
                if(expansion>1&&toss(serial+0x391a08c3u)%expansion)continue;
                ++h.probed;
                unsigned matches=0;
                Diary direct(net.movement,eye,instant,c.ordinal);
                double expectedFade=0.;
                Model model=Legacy;
                auto atGate=[&](const auto&,uint32_t id,int j,int,const Axis&,const Axis& dir,double,double fade,bool,bool,const Actor& a){
                    if(j||id!=serial||a.lane!=lane||std::abs(a.progress-target)>.065||dir.dot(tangent)*(d?-1.:1.)<.46)return;
                    h.add(a,fade,expansion);
                    expectedFade=fade;model=a.model;
                    ++matches;
                };
                direct.route(r,b,g.part,g.index,atGate);
                require(matches<=1,"same vehicle passed the same gate more than once");
                if(matches&&!networkVerified&&hour==12&&lane==0){
                    unsigned found=0;
                    net.actors(eye,instant,c.ordinal,[&](const auto& same,uint32_t id,int j,int,Axis p,Axis dir,double,double fade,bool,bool,const Actor& a){
                        if(same.key!=r.key||j||id!=serial||a.lane!=lane||std::abs(a.progress-target)>.065||
                           dir.dot(tangent)*(d?-1.:1.)<.46)return;
                        require(std::abs(fade-expectedFade)<1.e-8&&a.model==model&&std::isfinite(p.x+p.y),"network and direct gate disagree");
                        ++found;
                    });
                    require(found==1,"live network dispatch missed a detected vehicle");
                    ++sceneChecks;
                    networkVerified=true;
                }
            }
        }
        if(g.scan&&c.reason=="profile"&&c.ordinal==197){
            // Independent real-frame survey. No event timing or spacing
            // formulas enter this check. Observe an ID on both sides.
            for(int h:{8,12,17}){
                std::unordered_map<uint32_t,std::pair<double,double>> previous;
                unsigned through=0;
                double begin=midnight+h*3600.;
                for(double t=begin;t<=begin+3600.;t+=1.){
                    std::unordered_map<uint32_t,std::pair<double,double>> observed;
                    auto follow=[&](const auto&,uint32_t id,int j,int,Axis,Axis dir,double,double fade,bool,bool,const Actor& a){
                        if(j||std::abs(a.progress-target)>137.||dir.dot(tangent)*(d?-1.:1.)<.46)return;
                        observed.emplace(id,std::make_pair(a.progress,fade));
                        auto old=previous.find(id);
                        if(old!=previous.end()&&old->second.first<target&&a.progress>=target){
                            double f=(target-old->second.first)/(a.progress-old->second.first);
                            double interpolated=old->second.second+f*(fade-old->second.second);
                            through+=interpolated>=.5;
                        }
                    };
                    Diary direct(net.movement,eye,t,c.ordinal);
                    direct.route(r,b,g.part,g.index,follow);
                    previous.swap(observed);
                }
                ++scans;
                frameChecks[0]+=tally[h].visible;frameChecks[1]+=through;
                frameChecks[2]+=unsigned(std::abs(int(tally[h].visible)-int(through)));
                require(std::abs(int(tally[h].visible)-int(through))<=std::max(4.,tally[h].visible*.012),
                        "event probes and independent fixed-time detector disagree");
            }
        }
        for(unsigned hour=0;hour<bins;++hour){
            const auto& h=tally[hour];
            output<<g.site<<','<<c.ordinal<<','<<c.reason<<','<<g.part<<','<<g.index<<','<<d<<','<<hour
                  <<','<<h.slots<<','<<h.probed<<','<<h.active<<','<<h.visible<<','<<h.weight<<','<<h.nominal<<','<<predicted
                  <<','<<h.samplingVariance;
            for(int i=1;i<roadModels;++i)output<<','<<h.model[i];
            output<<'\n';
        }
    }
}

void survey(const Network& n,const std::string& gates,const std::string& cases,const std::string& output,bool exact){
    std::ifstream points(gates);
    std::map<int,std::vector<Gate>> lookup;
    Gate g{};
    while(points>>g.site>>g.part>>g.index>>g.arc>>g.scan)lookup[g.site].push_back(g);
    require(points.eof()&&!lookup.empty(),"could not read reviewed gates");
    std::ifstream visits(cases);
    std::ofstream out(output);
    out<<std::fixed<<std::setprecision(5);
    out<<"site,ordinal,purpose,part,route,reverse,hour,slots,probed,emitted,visible,fadeSum,bakedExpected,unclippedDailyDirection,samplingVariance";
    for(int i=1;i<roadModels;++i)out<<','<<county::flow::label[i];
    out<<'\n';
    size_t network=0,scans=0;
    std::array<unsigned,3> windows{};
    Case c{};
    while(visits>>c.site>>c.ordinal>>c.reason){
        for(const auto& gate:lookup.at(c.site)){
            geometry(n,gate.part,gate.index,[&](const auto& line,const auto* b){
                count(n,line,b,gate,c,out,network,scans,windows,exact);
            });
        }
    }
    require(visits.eof()&&network>20&&scans>15,"too few cross-checks");
    std::cout<<lookup.size()<<" sites, "<<network<<" live spatial dispatch checks, "<<scans<<" fixed-step windows. "
             <<windows[0]<<'/'<<windows[1]<<" passage counts with total absolute hourly difference "<<windows[2]<<".\n";
}
} // namespace

int main(int argc,char** argv){
    try{
        require(argc>=5,"passages ROOT geometry INPUT OUTPUT, or passages ROOT survey GATES CASES OUTPUT");
        auto begin=std::chrono::steady_clock::now();
        auto n=std::make_unique<Network>();
        require(n->load(argv[1])&&n->movement.ready(),"could not load the complete existing timetable");
        if(std::string(argv[2])=="geometry"&&argc==5)inspect(*n,argv[3],argv[4]);
        else if(std::string(argv[2])=="survey"&&(argc==6||(argc==7&&std::string(argv[6])=="--exact")))
            survey(*n,argv[3],argv[4],argv[5],argc==7);
        else require(false,"unrecognised mode");
        std::cout<<std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count()<<" seconds including load\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
