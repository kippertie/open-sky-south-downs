#pragma once
// Public OSM centrelines, independent of aircraft position and frame rate.
// A 2 km grid indexes the journeys that a camera can actually see.
#include "FieldSurface.hpp"
#include "ClubSites.hpp"
#include "TrafficPlayback.hpp"
#include "DirectedRoads.hpp"
#include "TrailDog.hpp"
#include "LocalJourneys.hpp"
#include "RoadModels.hpp"
#include "RoadContact.hpp"
#include "RailModels.hpp"
namespace county {
struct Surface {
    const reach::Window& map;
    const RoadGrade& deck;int mode=0;Axis course{};
    double surfacing=0.;
    double height(const Land& land,double x,double y)const{
        auto tile=map.find(x,y);
        if(!tile)return deck.height(land,x,y);
        // Match the actual swept deck triangles, including both ramps.
        // A footpath can share the road deck, a rail line cannot.
        double highest=-1000.;
        auto probe=[&](const reach::Page& owner,int k){
            const auto& faces=owner.deck[k];
            for(size_t i=0;i<faces.size();++i){
                const auto& face=faces[i];
                double h;
                if(!RoadGrade::intersect(face,x,y,h))continue;
                // Each pair is ordered p,q,u and p,u,v. For the second
                // triangle the opposite edge v→u follows the roadway.
                // Through traffic crossing underneath stays in the cut.
                const auto& a=(i&1)?face.c:face.a;
                double dx=face.b.x-a.x,dy=face.b.y-a.y;
                if(course.x!=0.||course.y!=0.){
                    double dot=dx*course.x+dy*course.y;
                    if(dot*dot<.50*(dx*dx+dy*dy))continue;
                }
                highest=std::max(highest,h);
            }
        };
        auto nearby=[&](int k){
            probe(*tile,k);
            unsigned mask=map.data->table[tile->id].neighbouringDecks;
            if(tile->bridgeNeighbour)mask|=0x1efu; // all eight possible owners at a tile seam
            while(mask){
                int bit=__builtin_ctz(mask);
                int i=tile->id%reach::columns+bit%3-1,j=tile->id/reach::columns+bit/3-1;
                if(i<0||j<0||i>=reach::columns||j>=reach::rows)continue;
                auto owner=map.cache[map.slot(i,j)].get();
                if(owner&&owner->id==j*reach::columns+i)probe(*owner,k);
                mask&=mask-1u;
            }
        };
        nearby(mode);if(mode==1&&highest< -999.)nearby(0);
        if(highest> -999.){
            // A ramp tapers into the road. A raised shoulder or a crest
            // can win the depth test before the last triangle runs out.
            double terrain=tile->core&&!tile->river?deck.height(land,x,y):fieldroll::floorAt(*tile,x,y,land);
            return std::max(highest,terrain);
        }
        if(tile->core&&!tile->river)return deck.height(land,x,y);
        return fieldroll::floorAt(*tile,x,y,land)+surfacing;
    }
};
struct Network {
    struct Point {float x,y,arc,seconds;unsigned char visibility=255,lane=0;};
    struct Route {
        uint32_t first,number,key;
        int kind;bool one,aligned;
        float speed,minX,minY,maxX,maxY;
        bool regional=false,outer=false,individual=false;
    };
    VehicleRoutes expansion;
    AtlasRoutes national;
    flow::Schedule movement;
    std::vector<Point> shape;
    std::vector<Route> lines;
    static constexpr int W=54,H=31;
    std::array<std::vector<uint32_t>,W*H> bins;
    static int col(double x){return std::clamp(int((42000.+x)*.0005),0,W-1);}
    static int row(double y){return std::clamp(int((16000.+y)*.0005),0,H-1);}
    static float unit(uint32_t id){return float(elements::airways::scramble(id)>>8)*(1.f/16777216.f);}
    static constexpr float spacing[]={0,109,168,292,443,647,1230,1750,4200,2150,1210,1460,1750,0,1690,0,12600};
    struct Count {
        int road=0,trains=0,people=0,horses=0,bikes=0,dogs=0;
        std::array<int,flow::Models> models{};
        int cull=0,island=0,objects=0,unaligned=0,selected=0;
    };
    using Report=void (*)(void*,const Route&,uint32_t,int,int,const flow::Actor&,Axis,Axis,double,double);
    bool load(const std::string& root){
        std::ifstream in(root+"/Journeys.bin",std::ios::binary);
        char sig[8];uint32_t n;
        if(!in.read(sig,8)||!in.read((char*)&n,4)||n>80000||n<1)return false;
        bool adjusted=!memcmp(sig,"SDMOVE02",8);
        if(!adjusted&&memcmp(sig,"SDMOVE01",8))return false;
        shape.clear();lines.clear();for(auto& b:bins)b.clear();
        lines.reserve(n);shape.reserve(adjusted?936000:640000);
        struct Header {unsigned char kind,one;uint16_t count;uint32_t seed;float length;};
        static_assert(sizeof(Header)==12);
        std::vector<float> caps;
        for(uint32_t k=0;k<n;k++){
            Header h;
            if(!in.read((char*)&h,sizeof h)||!VehicleRoutes::validKind(h.kind)||h.one>(adjusted&&h.kind<=8?3:1)||h.count<2||shape.size()+h.count>2400000)return false;
            float speed=VehicleRoutes::pace[h.kind]*(.86f+.25f*unit(h.seed+5));
            Route r{uint32_t(shape.size()),h.count,h.seed,h.kind,bool(h.one&1),bool(h.one&2),speed,68000,45000,-43000,-17000};
            for(int j=0;j<h.count;j++){
                Point p{};
                if(!in.read((char*)&p.x,8)||!RangeGrid::original(p.x,p.y))return false;
                if(r.aligned&&(!in.read((char*)&p.visibility,2)||p.lane>224))return false;
                r.minX=std::min(p.x,r.minX);r.minY=std::min(p.y,r.minY);
                r.maxX=std::max(p.x,r.maxX);r.maxY=std::max(p.y,r.maxY);
                auto& bin=bins[row(p.y)*W+col(p.x)];
                if(bin.empty()||bin.back()!=k)bin.push_back(k);
                shape.push_back(p);
            }
            auto v=shape.data()+r.first;
            if(!VehicleRoutes::schedule(v,h.count,h.kind,speed,caps)||
               !(std::abs(v[h.count-1].arc-h.length)<20.)||h.length<40)return false;
            lines.push_back(r);
        }
        if(in.peek()!=std::char_traits<char>::eof()||!expansion.load(root+"/XC/Journeys.bin")||!national.load(root+"/Activity/Routes.bin"))return false;
        uint32_t rows[]={uint32_t(lines.size()),expansion.header.lines,national.header.lines};
        uint32_t nodes[]={uint32_t(shape.size()),expansion.header.points,national.header.points};
        if(!movement.load(root,rows,nodes))return false;
        if(movement.ready()){
            if(!DirectedRoads::load(*this,root))return false;
            for(int section=0;section<3;section++){
                auto& p=movement.parts[section];
                for(uint32_t j=0;j<rows[section];j++){
                    auto same=[&](const auto& r){
                        return p.lines[j].key==r.key&&p.seconds[r.first]==0&&
                            p.seconds[r.first+r.number-1]==p.lines[j].seconds;
                    };
                    if(!(section==0?same(lines[j]):section==1?same(expansion.routes[j]):same(national.routes[j])))return false;
                }
            }
        }
        return true;
    }
    template<class Visit>
    void visit(Vec3 eye,double t,Visit emit)const{
        actors(eye,t,0,[&](const auto& r,uint32_t key,int j,int count,Axis p,Axis dir,double limit,double fade,bool rider,bool cycle,const flow::Actor&){
            emit(r,key,j,count,p,dir,limit,fade,rider,cycle);
        });
    }
    template<class Visit>
    void actors(Vec3 eye,double t,int ordinal,Visit emit)const{
        if(!std::isfinite(t)||std::abs(t)>1.e10||!std::isfinite(eye.x+eye.y+eye.z))return;
        if(!movement.ready()){
            legacy(eye,t,[&](const auto& r,uint32_t key,int j,int count,Axis p,Axis dir,double limit,double fade,bool rider,bool cycle){
                emit(r,key,j,count,p,dir,limit,fade,rider,cycle,flow::Actor{});
            });return;
        }
        flow::Diary tape(movement,eye,t,ordinal);
        if(RangeGrid::oldGap(eye.x,eye.y)<3100){
            std::vector<uint32_t> keys;
            for(int y=row(eye.y-3100);y<=row(eye.y+3100);y++)
            for(int x=col(eye.x-3100);x<=col(eye.x+3100);x++){
                const auto& bin=bins[y*W+x];
                keys.insert(keys.end(),bin.begin(),bin.end());
            }
            std::sort(keys.begin(),keys.end());
            keys.erase(std::unique(keys.begin(),keys.end()),keys.end());
            for(auto k:keys)tape.route(lines[k],shape.data()+lines[k].first,0,k,emit);
        }
        auto region=[&](auto& file,int section){
            file.nearby(eye.x,eye.y,[&](const auto& v,const auto* b){
                const Route r{v.first,v.number,v.key,v.kind,bool(v.one),false,v.speed,
                              v.minX,v.minY,v.maxX,v.maxY,true,section==2};
                tape.route(r,b,section,uint32_t(&v-file.routes),emit);
            });
        };
        region(expansion,1);
        region(national,2);
    }
    template<class Visit>
    void legacy(Vec3 eye,double t,Visit emit)const{
        // Original and XC use the same renderer, clocks, model mixes and
        // cornering rules. Only their storage and spatial indices differ.
        auto animate=[&](const Route& r,const auto* b){
            bool train=r.kind==16,path=r.kind>8&&!train;
            double limit=train?2260:path?(r.kind==14?660.:490.):1780.;
            if(eye.x<r.minX-limit||eye.x>r.maxX+limit||eye.y<r.minY-limit||eye.y>r.maxY+limit)return;
            auto e=b+r.number;
            float length=e[-1].arc,duration=e[-1].seconds;
            if(!(length>=40.f&&length<500000.f&&duration>0.f&&duration<500000.f))return;
            // Long routes have multiple departures. Short routes have
            // idle intervals. No route length controls the traffic density.
            float interval=spacing[r.kind]/r.speed;
            int count=std::max(1,int(std::round(duration/interval)));
            double period=std::max(interval*count,duration);
            for(int lane=0;lane<((r.one||path||train)?1:2);lane++){
                int dir=lane?-1:1;
                if((train||path)&&r.key%2&&(!r.regional||!r.one))dir=-1;
                for(int slot=0;slot<count;slot++){
                    uint32_t id=r.key+lane*3931u+slot*571u;
                    double at=(t/period)+unit(r.key+2581u*lane)+(.72*slot+.28*(slot+unit(id+133)))/count;
                    at=(at-std::floor(at))*period;
                    if(at>=duration)continue;
                    if(dir<0)at=duration-at;
                    auto hi=std::lower_bound(b+1,e-1,at,[](const auto& p,double v){return p.seconds<v;});
                    auto lo=hi-1;
                    if(!(hi->seconds>lo->seconds&&hi->arc>lo->arc))continue;
                    double progress=(at-lo->seconds)/(hi->seconds-lo->seconds);
                    double centre=lo->arc+(hi->arc-lo->arc)*progress;
                    double visible=(lo->visibility+(int(hi->visibility)-lo->visibility)*progress)/255.;
                    if(visible<.002)continue;
                    auto pick=[&](double s){
                        auto v=hi;
                        s=std::clamp(s,0.,double(length));
                        while(v>b+1&&s<v[-1].arc)--v;
                        while(v+1<e&&s>v->arc)++v;
                        auto& a=v[-1];double u=(s-a.arc)/(v->arc-a.arc);
                        return Axis{a.x+u*(v->x-a.x),a.y+u*(v->y-a.y),0};
                    };
                    auto pos=pick(centre);
                    if(std::abs(pos.x-eye.x)>limit+90||std::abs(pos.y-eye.y)>limit+90)continue;
                    // Different walking parties have unequal spacing, pace
                    // and stride. A train has one continuous movement clock.
                    bool horses=r.kind==14&&unit(id+21)<.51f;
                    bool cycle=r.kind==11||(!horses&&r.kind==14&&unit(id+33)<.36f);
                    int size=train?3+int(id%3):horses?1+int(id%2):path&&!cycle?1+int(id%4):1;
                    double axle=train?7.:path?.52:2.18;
                    bool together=path&&size>=2&&!horses&&r.kind!=12&&unit(id+371)<.49;
                    for(int j=0;j<size;j++){
                        // Pairs on the wide tracks, single file on the
                        // narrow rights of way. Keep order through bends.
                        double gap=horses?3.33+.92*unit(id+113):train?20.1:1.09+.63*unit(id+38);
                        double offset=together?double(j/2)*gap+.25*(j%2):j*gap;
                        if(path&&!horses&&j)offset+=.176*unit(id+121*j);
                        double atArc=centre-dir*offset;
                        if(atArc<0||atArc>length)continue;
                        auto a=pick(atArc-dir*axle),b1=pick(atArc+dir*axle),f=(b1-a).unit();
                        if(f.dot(f)<.95)continue;
                        Axis p=pick(atArc)*.68+(a+b1)*.16;
                        double laneOffset=train?0.:path?.19*std::sin(j*2.71+id%5):r.one?(r.kind<=2?.65:.02):
                            r.kind<=3?1.64:r.kind<=5?1.36:r.kind==8?.27:1.04;
                        if(r.aligned)laneOffset=(lo->lane+(int(hi->lane)-lo->lane)*progress)/64.;
                        if(together)laneOffset=(j%2?-.417:.417)+.089*std::sin(id%87+atArc*.65+j*.93);
                        p=p+Axis{-f.y,f.x,0}*laneOffset;
                        double fade=visible*std::clamp(std::min(atArc,length-atArc)/(path?8.:train?82.:32.),0.,1.);
                        if(fade<=0)continue;
                        if(r.outer){
                            if(gb::atlas(p.x,p.y)<0||xc::contains(p.x,p.y))continue;
                        }else if(r.regional&&(!xc::contains(p.x,p.y)||reach::original(p.x,p.y)))continue;
                        emit(r,id,j,size,p,f,limit,fade,horses,cycle);
                    }
                }
            }
        };
        if(RangeGrid::oldGap(eye.x,eye.y)<2530){
            std::vector<uint32_t> candidates;
            for(int j=row(eye.y-2530);j<=row(eye.y+2530);j++)
            for(int i=col(eye.x-2530);i<=col(eye.x+2530);i++){
                const auto& bin=bins[j*W+i];
                candidates.insert(candidates.end(),bin.begin(),bin.end());
            }
            std::sort(candidates.begin(),candidates.end());
            candidates.erase(std::unique(candidates.begin(),candidates.end()),candidates.end());
            for(auto k:candidates)animate(lines[k],shape.data()+lines[k].first);
        }
        auto regional=[&](auto& file,bool extra){
            file.nearby(eye.x,eye.y,[&](const auto& v,const auto* b){
                const Route r{v.first,v.number,v.key,v.kind,bool(v.one),false,v.speed,
                              v.minX,v.minY,v.maxX,v.maxY,true,extra};
                animate(r,b);
            });
        };
        regional(expansion,false);
        regional(national,true);
    }
    Count draw(Mesh& out,const Land& ground,const reach::Window& map,const RoadTraffic& local,
               Vec3 eye,Vec3 front,double time,soaring::Sun sun,Scene* view=nullptr,bool fine=true,Report accept=nullptr,void* context=nullptr)const{
        Count result;
        const Surface road{map,local.grade},rail{map,local.railDeck,2},trail{map,local.grade,1};
        actors(eye,time,view?view->atmosphere.ordinal:0,[&](const Route& line,uint32_t hash,int j,int count,Axis p,Axis dir,double limit,double fade,bool rider,bool bicycle,const flow::Actor& actor){
            bool train=line.kind==16,path=line.kind>8&&!train;
            auto deck=train?rail:path?trail:road;
            deck.course=dir;
            double dx=p.x-eye.x,dy=p.y-eye.y;
            if(dx*dx+dy*dy>=limit*limit)return;
            const auto* tile=map.find(float(p.x),float(p.y));
            if(!tile){++result.island;return;}
            ++result.selected;
            // XCStreets lays paint and ballast a few centimetres above
            // the triangle skin. Wheels and their contact shadows rest
            // on the same surface. A raised crossing has its own datum.
            if(!tile->core&&!path&&line.regional&&map.data->table[tile->id].tier)
                deck.surfacing=train?.032:.044+.002*std::max(0,9-line.kind);
            auto survey=tile->at(float(p.x),float(p.y));
            if((survey&255)<122&&!(survey>>31)){++result.island;return;}
            // Coarse roof samples bleed into some pavements. Leave a
            // feather at the fringe, never draw through a solid building.
            if(!tile->built.empty()){
                int roof=tile->built[tile->cell(p.x,p.y)].roof;
                bool exact=roof>6&&!path&&!tile->fronts.forms.empty()&&((survey>>8)&255)>=77;
                if(exact){
                    // A five-metre roof convolution can overlap the road.
                    // Only the oriented wall is solid on mapped paving.
                    if(tile->fronts.inWall(-100.f,-100.f,p.x-tile->x,p.y-tile->y,.06f)){
                        ++result.objects;return;
                    }
                }else{
                    if(roof>=20){++result.objects;return;}
                    if(roof>6)fade*=elements::ease((20-roof)/14.f);
                }
            }
            if(airdrome::mown(p.x,p.y)||airdrome::paved(p.x,p.y))return;
            if(line.regional){
                // Match the two-metre transport channel before drawing.
                // Thin trails are area averaged. Rail ballast is 104. A
                // crossing can be overprinted by another route class.
                auto mapped=[&](uint32_t v){
                    unsigned lane=(v>>8)&255;
                    return lane!=210&&lane!=225&&lane>=(path?9u:train?47u:77u);
                };
                if(!mapped(survey)&&!mapped(tile->at(p.x-dir.y*1.8,p.y+dir.x*1.8))&&
                   !mapped(tile->at(p.x+dir.y*1.8,p.y-dir.x*1.8))){++result.unaligned;return;}
            }else if(!tile->core&&!path&&!train&&!line.aligned){
                // Older packs have no measured cross sections. Do not run
                // a car across a later-built estate where the
                // underlying older map has only field or trees.
                auto paved=[](uint32_t v){return ((v>>8)&255)>76;};
                if(!paved(survey)&&!paved(tile->at(p.x-dir.y*1.8,p.y+dir.x*1.8))&&
                   !paved(tile->at(p.x+dir.y*1.8,p.y-dir.x*1.8)))return;
            }
            p.z=deck.height(ground,p.x,p.y);
            double dz=p.z-eye.z;
            double forward=dx*front.x+dy*front.y+dz*front.z;
            if(forward< -18.){++result.cull;return;}
            double zoom=1.;
            if(view){
                auto& camera=view->cam;
                double h=camera.tanH,v=h/std::max(.5,view->rig.aspect);
                // Preserve offscreen casters near the frustum, particularly
                // the long tail of a lorry at low sun angles.
                double margin=(train?26.:path?5.:flow::longBody(actor.model)?23.:12.)+
                              std::min(52.,(path?2.:4.)/std::max(.052,double(sun.z)));
                auto off=[&](Vec3 a,double span){
                    return std::abs(dx*a.x+dy*a.y+dz*a.z)>std::max(0.,forward)*span+margin*(1.+span);
                };
                if(off(camera.right,h)||off(camera.up,v)){++result.cull;return;}
                zoom=std::clamp(h/.84,.24,1.4);
            }
            double range=std::sqrt(dx*dx+dy*dy+dz*dz);
            fade*=elements::ease(float((limit-range)/(.26*limit)));
            if(fade<=.04)return;
            if(accept)accept(context,line,hash,j,count,actor,p,dir,range,fade);
            ++result.models[int(actor.model)];
            int id=int(hash%32767);
            if(train){
                if(actor.model==flow::Legacy){
                    flow::Actor unit=actor;unit.model=flow::EMU;
                    groundfleet::trains::draw(out,ground,deck,p,dir,unit,hash,j,count,time,range,fade,fine,zoom,accept?nullptr:view);
                }else groundfleet::trains::draw(out,ground,deck,p,dir,actor,hash,j,count,time,range,fade,fine,zoom,accept?nullptr:view);
                result.trains++;
            }else if(bicycle){
                groundfleet::riders::draw(out,ground,deck,p,dir,true,hash,range,fade,time,
                    zoom*(fine?1.:1.55),!accept&&view?&eye:nullptr,actor.bank,!accept&&view?&view->nearbyGlass:nullptr);
                result.bikes++;
            }else if(path){
                // Follow the actual ramp and bridleway slope. Keep the
                // rider upright and plant the hooves along the grade.
                double crossGrade=0.;
                if(range<255.){
                    double span=rider?.72:.31;
                    auto a=p+dir*span,b=p-dir*span;
                    Axis right{dir.y,-dir.x,0.};
                    auto c=p+right*.23,d=p-right*.23;
                    crossGrade=std::clamp((deck.height(ground,c.x,c.y)-deck.height(ground,d.x,d.y))/.46,-.33,.33);
                    dir.z=std::clamp((deck.height(ground,a.x,a.y)-deck.height(ground,b.x,b.y))/(2.*span),-.39,.39);
                }
                int costume=rider?int(elements::airways::scramble(hash+0x95e31u*j)%32767):trailfit::partyCostume(hash,j);
                if(rider){
                    // Independent horse, jacket and pace choices. Give a pair
                    // a second mount colour even if the part hashes coincide.
                    int base=int(elements::airways::scramble(hash)%32767);
                    costume=(costume&~3)|((base+j*(1+int(hash%3)))&3);
                }else if(line.outer&&actor.model!=flow::Legacy){
                    if(actor.flags&trailfit::runnerFlag){
                        costume=trailfit::withRole(costume,trailfit::Runner);
                    }else if(actor.model==flow::Hiker){
                        const double u=unit(hash+19317u+j*653u);
                        const auto role=view&&trailfit::winterMonth(view->atmosphere.ordinal)?trailfit::Summit:
                            view&&view->atmosphere.moisture>.00108&&u<.62?trailfit::RainShell:
                            std::abs(dir.z)>.18&&u<.53?trailfit::Poles:u<.18?trailfit::Expedition:trailfit::HillHike;
                        costume=trailfit::withRole(costume,role);
                    }else if(count>=3&&j==count-1&&!(actor.flags&2)&&actor.speed<1.51&&unit(hash+6619u)<.25){
                        costume=trailfit::withRole(costume,trailfit::Junior);
                    }
                }
                double speed=actor.model==flow::Legacy?line.speed:actor.speed;
                double distance=actor.model==flow::Legacy?line.speed*time:actor.progress;
                Life::Support steps;
                Life::Support* shadow=!accept&&view&&range<94.?&steps:nullptr;
                auto apply=[&](Axis at,Axis course,const Surface& path,double vis){
                    if(!shadow)return;
                    groundfleet::Placement loc{at,{course.x,course.y,0},{-course.y,course.x,0},{0,0,1},vis,&eye};
                    groundfleet::RoadContact<Surface> contact{&view->nearbyGlass,ground,path,loc,range};
                    for(int i=0;i<steps.count;i++){
                        const auto& patch=steps.ink[i];
                        contact.spot(patch.y,-patch.x,patch.length,patch.width,patch.shade);
                    }
                    steps.count=0;
                };
                Axis light{sun.x,sun.y,sun.z};
                const bool companion=!j&&!rider&&!(actor.flags&trailfit::runnerFlag)&&unit(hash+1471)<.29f;
                const bool onLead=companion&&unit(hash+53127u)<(actor.model==flow::Hiker?.49:.74);
                Life::Lead lineGrip;
                Life::trail(out,p,dir,distance,costume,rider,range,fade,crossGrade,light,view,speed,shadow,
                            onLead?&lineGrip:nullptr);
                apply(p,dir,deck,fade);
                // One companion for a minority of parties, ahead of the
                // lead walker. Check the same deck and shore as the path,
                // including the northern extension and high bridges.
                if(companion&&range<350.){
                    const auto breed=trailfit::dogBreed(trailfit::seedOf(costume));
                    double lead=(lineGrip.held?.936:1.08)+.47*trailfit::breeds[breed].back+.15*std::sin(.73*time+hash%59);
                    Axis f{dir.x,dir.y,0.},right{dir.y,-dir.x,0.};
                    const double lane=lineGrip.held?.383:(hash&4)?.25:-.25;
                    Axis q=p+f*lead+right*lane,dogHeading=dir;
                    bool clear=true;
                    if(line.outer&&actor.model!=flow::Legacy){
                        // Resolve the lead in route metres, so companions
                        // follow the same bend instead of cutting its corner.
                        const auto* begin=national.nodes+line.first;
                        const auto* end=begin+line.number-1;
                        const double length=end->arc,along=std::clamp(actor.progress,0.,length);
                        auto pick=[&](double arc){
                            arc=std::clamp(arc,0.,length);
                            const auto b=std::lower_bound(begin+1,end,arc,
                                                          [](const auto& a,double u){return a.arc<u;});
                            const auto a=b-1;
                            const double k=(arc-a->arc)/std::max(.001f,b->arc-a->arc);
                            return Axis{a->x+(b->x-a->x)*k,a->y+(b->y-a->y)*k,0.};
                        };
                        const Axis flat{p.x,p.y,0.};
                        const auto score=[&](double arc,double sign){
                            const Axis forward=(pick(arc+sign*.41)-pick(arc-sign*.41)).unit();
                            return (pick(arc)-flat).length()+.27*(1.-forward.dot(f));
                        };
                        const bool reverse=!line.one&&score(length-along,-1.)<score(along,1.);
                        const double sign=reverse?-1.:1.,arc=(reverse?length-along:along)+sign*lead;
                        clear=arc>.30&&arc<length-.30;
                        if(clear){
                            const Axis tangent=(pick(arc+sign*.44)-pick(arc-sign*.44)).unit();
                            const Axis across{tangent.y,-tangent.x,0.};
                            clear=tangent.dot(tangent)>.98;
                            dogHeading={tangent.x,tangent.y,dir.z};
                            q=pick(arc)+across*lane;
                        }
                    }
                    if(auto region=clear?map.find(q.x,q.y):nullptr){
                        auto cell=region->at(q.x,q.y);
                        if(((cell&255)>=122||(cell>>31))&&!airdrome::mown(q.x,q.y)&&!airdrome::paved(q.x,q.y)
                           &&(region->built.empty()||region->built[region->cell(q.x,q.y)].roof<=6)){
                            auto dogDeck=deck;
                            dogDeck.course=dogHeading;
                            q.z=dogDeck.height(ground,q.x,q.y);
                            if(std::abs(q.z-p.z)<.73){
                                double vis=fade*elements::ease(float((350.-range)/65.));
                                const Axis f{dogHeading.x,dogHeading.y,0.},right{dogHeading.y,-dogHeading.x,0.};
                                auto gradeAt=[&](Axis axis){
                                    const auto a=q-axis*.32,b=q+axis*.32;
                                    return std::clamp((dogDeck.height(ground,b.x,b.y)-dogDeck.height(ground,a.x,a.y))/.64,
                                                      -.39,.39);
                                };
                                dogHeading.z=gradeAt(f);
                                Life::companion(out,q,dogHeading,distance+lead,time,costume,vis,gradeAt(right),light,view,shadow,&lineGrip);
                                apply(q,dogHeading,dogDeck,vis);
                                ++result.dogs;
                            }
                        }
                    }
                }
                if(rider)result.horses++;else result.people++;
            }else if(actor.model!=flow::Legacy){
                groundfleet::road::draw(out,ground,deck,p,dir,actor,hash,time,range,fade,fine,zoom,
                                        !accept&&view?&eye:nullptr,!accept&&view?&view->nearbyGlass:nullptr);
                ++result.road;
            }else{
                bool bus=line.kind>=2&&line.kind<=5&&line.maxX-line.minX+line.maxY-line.minY>950&&hash%36==1;
                // Retain identity along the route on the older records too.
                flow::Actor assumed=actor;
                assumed.model=bus?flow::ServiceBus:hash%24==3?flow::Motorcycle:
                        id%12==1?flow::Van:id%4==1?flow::Estate:flow::Hatch;
                assumed.variant=flow::toss(hash+89)>>24;
                assumed.speed=line.speed;
                assumed.progress=assumed.speed*time;
                groundfleet::road::draw(out,ground,deck,p,dir,assumed,hash,time,range,fade,fine,zoom,
                                        !accept&&view?&eye:nullptr,!accept&&view?&view->nearbyGlass:nullptr);
                ++result.road;
            }
        });
        return result;
    }
};
}
