#pragma once
// Public OSM centrelines, independent of aircraft position and frame rate.
// A 2 km grid indexes the journeys that a camera can actually see.
#include "FieldSurface.hpp"
#include "ClubSites.hpp"
namespace county {
struct Surface {
    const reach::Window& map;
    const RoadGrade& deck;int mode=0;Axis course{};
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
            while(mask){
                int bit=__builtin_ctz(mask);
                int i=tile->id%reach::columns+bit%3-1,j=tile->id/reach::columns+bit/3-1;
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
        return fieldroll::floorAt(*tile,x,y,land);
    }
};
struct Network {
    struct Point {float x,y,arc,seconds;unsigned char visibility=255,lane=0;};
    struct Route {
        uint32_t first,number,key;
        int kind;bool one,aligned;
        float speed,minX,minY,maxX,maxY;
    };
    std::vector<Point> shape;
    std::vector<Route> lines;
    static constexpr int W=54,H=31;
    std::array<std::vector<uint32_t>,W*H> bins;
    static int col(double x){return std::clamp(int((42000.+x)*.0005),0,W-1);}
    static int row(double y){return std::clamp(int((16000.+y)*.0005),0,H-1);}
    static float unit(uint32_t id){return float(elements::airways::scramble(id)>>8)*(1.f/16777216.f);}
    static constexpr float pace[]={0,29.8,24.5,18.5,15.8,14.3,12.,9.,6.,1.31,1.18,5.2,1.25,0,1.77,0,32.};
    static constexpr float spacing[]={0,109,168,292,443,647,1230,1750,4200,2150,1210,1460,1750,0,1690,0,12600};
    struct Count {int road=0,trains=0,people=0,horses=0,bikes=0,dogs=0;};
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
        for(uint32_t k=0;k<n;k++){
            Header h;
            if(!in.read((char*)&h,sizeof h)||h.kind>16||h.one>(adjusted&&h.kind<=8?3:1)||!pace[h.kind]||h.count<2||shape.size()+h.count>2400000)return false;
            float speed=pace[h.kind]*(.86f+.25f*unit(h.seed+5));
            Route r{uint32_t(shape.size()),h.count,h.seed,h.kind,bool(h.one&1),bool(h.one&2),speed,68000,45000,-43000,-17000};
            std::vector<float> caps(h.count,speed);
            for(int j=0;j<h.count;j++){
                Point p{};
                if(!in.read((char*)&p.x,8)||!RangeGrid::inside(p.x,p.y))return false;
                if(r.aligned&&(!in.read((char*)&p.visibility,2)||p.lane>224))return false;
                if(j){
                    auto& q=shape.back();
                    float delta=std::hypot(p.x-q.x,p.y-q.y);
                    if(!(delta>.1f&&delta<190.f))return false;
                    p.arc=q.arc+delta;
                    if(j>1&&h.kind<=8){
                        auto& a=shape[shape.size()-2];
                        float len=q.arc-a.arc;
                        float bend=std::hypot((q.x-a.x)/len-(p.x-q.x)/delta,(q.y-a.y)/len-(p.y-q.y)/delta);
                        caps[j-1]=std::clamp(std::sqrt(1.28f*(len+delta)/std::max(.01f,bend)),3.65f,speed);
                    }
                }
                r.minX=std::min(p.x,r.minX);r.minY=std::min(p.y,r.minY);
                r.maxX=std::max(p.x,r.maxX);r.maxY=std::max(p.y,r.maxY);
                auto& bin=bins[row(p.y)*W+col(p.x)];
                if(bin.empty()||bin.back()!=k)bin.push_back(k);
                shape.push_back(p);
            }
            auto v=shape.data()+r.first;
            if(!(std::abs(v[h.count-1].arc-h.length)<20.)||h.length<40)return false;
            // Limit acceleration on both sides of a bend. The same time
            // map is used backwards on the opposite carriageway.
            for(int j=h.count-2;j>=0;j--){
                float lim=caps[j+1];
                caps[j]=std::min(caps[j],std::sqrt(lim*lim+3.5f*(v[j+1].arc-v[j].arc)));
            }
            for(int j=1;j<h.count;j++){
                float ds=v[j].arc-v[j-1].arc,lim=caps[j-1];
                caps[j]=std::min(caps[j],std::sqrt(lim*lim+3.5f*ds));
                v[j].seconds=v[j-1].seconds+2*ds/(caps[j]+lim);
            }
            lines.push_back(r);
        }
        return in.peek()==std::char_traits<char>::eof();
    }
    template<class Visit>
    void visit(Vec3 eye,double t,Visit emit)const{
        std::vector<uint32_t> candidates;
        for(int j=row(eye.y-2530);j<=row(eye.y+2530);j++)
        for(int i=col(eye.x-2530);i<=col(eye.x+2530);i++){
            const auto& b=bins[j*W+i];
            candidates.insert(candidates.end(),b.begin(),b.end());
        }
        std::sort(candidates.begin(),candidates.end());
        candidates.erase(std::unique(candidates.begin(),candidates.end()),candidates.end());
        for(auto k:candidates){
            auto& r=lines[k];
            bool train=r.kind==16,path=r.kind>8&&!train;
            double limit=train?2260:path?(r.kind==14?660.:490.):1780.;
            if(eye.x<r.minX-limit||eye.x>r.maxX+limit||eye.y<r.minY-limit||eye.y>r.maxY+limit)continue;
            auto b=shape.data()+r.first,e=b+r.number;
            float length=e[-1].arc,duration=e[-1].seconds;
            // Long routes have multiple departures. Short routes have
            // idle intervals. No route length controls the traffic density.
            float interval=spacing[r.kind]/r.speed;
            int count=std::max(1,int(std::round(duration/interval)));
            double period=std::max(interval*count,duration);
            for(int lane=0;lane<((r.one||path||train)?1:2);lane++){
                int dir=lane?-1:1;
                if((train||path)&&r.key%2)dir=-1;
                for(int slot=0;slot<count;slot++){
                    uint32_t id=r.key+lane*3931u+slot*571u;
                    double at=(t/period)+unit(r.key+2581u*lane)+(.72*slot+.28*(slot+unit(id+133)))/count;
                    at=(at-std::floor(at))*period;
                    if(at>=duration)continue;
                    if(dir<0)at=duration-at;
                    auto hi=std::lower_bound(b+1,e-1,at,[](const Point& p,double v){return p.seconds<v;});
                    auto lo=hi-1;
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
                        emit(r,id,j,size,p,f,limit,fade,horses,cycle);
                    }
                }
            }
        }
    }
    Count draw(Mesh& out,const Land& ground,const reach::Window& map,const RoadTraffic& local,
               Vec3 eye,Vec3 front,double time,soaring::Sun sun,const Scene* view=nullptr,bool fine=true)const{
        Count result;
        const Surface road{map,local.grade},rail{map,local.railDeck,2},trail{map,local.grade,1};
        visit(eye,time,[&](const Route& line,uint32_t hash,int j,int count,Axis p,Axis dir,double limit,double fade,bool rider,bool bicycle){
            bool train=line.kind==16,path=line.kind>8&&!train;
            auto deck=train?rail:path?trail:road;
            deck.course=dir;
            double dx=p.x-eye.x,dy=p.y-eye.y;
            if(dx*dx+dy*dy>=limit*limit)return;
            const auto* tile=map.find(float(p.x),float(p.y));
            if(!tile)return;
            auto survey=tile->at(float(p.x),float(p.y));
            if((survey&255)<122&&!(survey>>31))return;
            // Coarse roof samples bleed into some pavements. Leave a
            // feather at the fringe, never draw through a solid building.
            if(!tile->built.empty()){
                int roof=tile->built[tile->cell(p.x,p.y)].roof;
                if(roof>=20)return;
                if(roof>6)fade*=elements::ease((20-roof)/14.f);
            }
            if(airdrome::mown(p.x,p.y)||airdrome::paved(p.x,p.y))return;
            if(!tile->core&&!path&&!train&&!line.aligned){
                // Older packs have no measured cross sections. Do not run
                // a car across a later-built estate where the
                // underlying older map has only field or trees.
                auto paved=[](uint32_t v){return ((v>>8)&255)>76;};
                if(!paved(survey)&&!paved(tile->at(p.x-dir.y*1.8,p.y+dir.x*1.8))&&
                   !paved(tile->at(p.x+dir.y*1.8,p.y-dir.x*1.8)))return;
            }
            p.z=deck.height(ground,p.x,p.y);
            double dz=p.z-eye.z;
            if(dx*front.x+dy*front.y+dz*front.z< -14.)return;
            double range=std::sqrt(dx*dx+dy*dy+dz*dz);
            fade*=elements::ease(float((limit-range)/(.26*limit)));
            if(fade<=.04)return;
            int id=int(hash%32767);
            if(train){
                auto coach=travel::grounded(out,ground,deck,p,dir,7.,range,fade,1.32);
                coach.carriage(true,id+j,!j,j==count-1,fine);result.trains++;
            }else if(bicycle){
                auto bike=travel::grounded(out,ground,deck,p,dir,.53,range,fade,.21);
                bike.rider(true,id,time+(id%137));result.bikes++;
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
                int costume=int(elements::airways::scramble(hash+0x95e31u*j)%32767);
                if(rider){
                    // Independent horse, jacket and pace choices. Give a pair
                    // a second mount colour even if the part hashes coincide.
                    int base=int(elements::airways::scramble(hash)%32767);
                    costume=(costume&~3)|((base+j*(1+int(hash%3)))&3);
                }
                double distance=line.speed*time;
                double progress=rider?3.14*distance+costume%13+j*2.176:distance;
                Axis light{sun.x,sun.y,sun.z};
                Life::trail(out,p,dir,progress,costume,rider,range,fade,crossGrade,light,view,line.speed);
                // One companion for a minority of parties, ahead of the
                // lead walker. Check the same deck and shore as the path,
                // including the northern extension and high bridges.
                if(!j&&!rider&&range<350.&&unit(hash+1471)<.29f){
                    double lead=1.18+.16*std::sin(.73*time+hash%59);
                    Axis f{dir.x,dir.y,0.},right{dir.y,-dir.x,0.};
                    Axis q=p+f*lead+right*((hash&4)?.26:-.26);
                    if(auto region=map.find(q.x,q.y)){
                        auto cell=region->at(q.x,q.y);
                        if(((cell&255)>=122||(cell>>31))&&!airdrome::mown(q.x,q.y)&&!airdrome::paved(q.x,q.y)
                           &&(region->built.empty()||region->built[region->cell(q.x,q.y)].roof<=6)){
                            q.z=deck.height(ground,q.x,q.y);
                            if(std::abs(q.z-p.z)<.73){
                                double vis=fade*elements::ease(float((350.-range)/65.));
                                Life::companion(out,q,dir,distance+lead,time,costume,vis,crossGrade,light,view);
                                ++result.dogs;
                            }
                        }
                    }
                }
                if(rider)result.horses++;else result.people++;
            }else{
                bool bus=line.kind>=2&&line.kind<=5&&line.maxX-line.minX+line.maxY-line.minY>950&&hash%36==1;
                if(bus||hash%24==3)
                    travel::onRoad(out,ground,deck,p,dir,bus?RoadTraffic::Bus:RoadTraffic::Motorbike,id,range,fade,time);
                else roadVehicle(out,p,dir,id%12==1?2:id%4==1?1:0,id%8,range,fade,
                                 [&](double u,double v){return deck.height(ground,u,v);},fine);
                ++result.road;
            }
        });
        return result;
    }
};
}
