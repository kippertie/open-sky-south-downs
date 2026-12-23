#pragma once
#include "Reach.hpp"
#include "CrewParts.hpp"

// The routes are synthetic services on the same surveyed lines as the
// ground imagery. They can be sampled at any replay time, in either direction.
inline void RoadTraffic::schedule(const ridge::Map& map){
    std::vector<bool> scheduled(map.ways.size());
    unscheduledRail.clear();
    int buses=0,motorbikes=0,cycles=0,boats=0,trains=0;
    // Retain the original lane, time and gap for each vehicle. Protect
    // the first 24 recorded sightings. Buses need more turning room.
    std::vector<int> coaches(routes.size());
    for(size_t i=24;i<cars.size();++i){
        auto& v=cars[i];
        auto& route=routes[v.route];
        unsigned key=uint32_t(i)*3733u;
        bool through=v.route==2||v.route==3||v.route==4||v.route==6||
                     std::string(route.name)=="Arterial";
        if(through&&route.nodes.back().metres>1400&&coaches[v.route]<(v.route==2?3:1)
            &&ridge::grain(key)<.185f){
            double gap=route.period();
            for(auto& c:cars)if(&c!=&v&&c.route==v.route){
                double delta=std::abs(c.phase-v.phase);
                gap=std::min(gap,route.period()*std::min(delta,1.-delta));
            }
            if(gap>2.6){v.model=Bus;++coaches[v.route];++buses;continue;}
        }
        if(ridge::grain(key+1)<.047f){v.model=Motorbike;++motorbikes;}
    }
    auto line=[&](int kind,int tag,const std::vector<int>& ids,double speed,double phase){
        Route r{kind==Train?"Arun Valley":kind==Launch?"River":"Bridleway",{}};
        for(int id:ids){
            if(id<0||size_t(id)>=map.ways.size())return;
            auto& w=map.ways[id];
            if(w.kind!=tag)return;
            for(size_t i=w.first;i<w.end;++i){
                Axis p{map.points[i].x,map.points[i].y,0};
                if(r.nodes.empty()){r.left=r.right=p.x;r.top=r.bottom=p.y;}
                double gap=r.nodes.empty()?0.:(p-r.nodes.back().p).length();
                if(i==w.first&&gap>.06)return;
                if(!r.nodes.empty()&&gap<.05)continue;
                double run=r.nodes.empty()?0:r.nodes.back().metres+gap;
                r.nodes.push_back({p,run,run/speed,speed});
                r.left=std::min(r.left,p.x);r.right=std::max(r.right,p.x);
                r.top=std::max(r.top,p.y);r.bottom=std::min(r.bottom,p.y);
            }
        }
        if(r.nodes.size()<2)return;
        double length=r.nodes.back().metres;
        if(kind==Cycle){if(length<540)return;++cycles;}
        if(kind==Train){if(length<1200)return;++trains;for(int id:ids)scheduled[id]=true;}
        if(kind==Launch){if(length<1200)return;++boats;}
        journeys.push_back({std::move(r),kind,phase*length,speed});
    };
    // These two sections each have continuous mapped track. Never invent
    // a link through the missing section or across the survey boundary.
    line(Train,ridge::Rail,{3274,3305,3276,3308,3277,3306,3279,3309,3286,
        3287,3285,3313,3281,3315,3283,3312,3280},21.4,.316);
    line(Train,ridge::Rail,{3295,3319,3293,3297,3294,3321,3296,3320,3262},23.7,.571);
    // The other line is often separately surveyed. Keep it even when
    // no service happens to be operating in that direction. Never infer
    // a parallel line through an unmapped gap.
    for(size_t k=0;k<map.ways.size();++k){
        const auto& w=map.ways[k];
        if(w.kind!=ridge::Rail||scheduled[k])continue;
        Route route{"Railway",{}};
        for(size_t j=w.first;j<w.end;++j){
            Axis v{map.points[j].x,map.points[j].y,0};
            if(route.nodes.empty()){route.left=route.right=v.x;route.bottom=route.top=v.y;}
            double metres=0.;
            if(!route.nodes.empty()){
                auto& last=route.nodes.back();
                double gap=(last.p-v).length();
                if(gap<.06)continue;
                metres=last.metres+gap;
            }
            route.nodes.push_back({v,metres,0.,0.});
            route.left=std::min(route.left,v.x);route.right=std::max(route.right,v.x);
            route.bottom=std::min(route.bottom,v.y);route.top=std::max(route.top,v.y);
        }
        if(route.nodes.size()>1)unscheduledRail.push_back(std::move(route));
    }
    // OSM river centre lines, joining only coincident ends. The narrow
    // tributaries are excluded. Retain the low hull for road bridges.
    line(Launch,ridge::River,{31,30,29,28},2.8,.39);
    line(Launch,ridge::River,{27,26,25,23},2.1,.235);
    line(Launch,ridge::River,{24,22,21},2.4,.57);
    line(Launch,ridge::River,{12,11,10,20,9,8,19,1,18,17,16,15,14,0},2.6,.41);
    line(Launch,ridge::River,{14,0},1.9,.685);
    for(size_t i=0;i<map.ways.size();i++){
        auto& w=map.ways[i];
        if(w.kind!=ridge::Bridle||ridge::grain(uint32_t(i)+1459)>.57f)continue;
        line(Cycle,w.kind,{int(i)},3.3+2.1*ridge::grain(i+1),ridge::grain(i+2));
    }
    fprintf(stderr,"Moving scenery: %d buses, %d motorcycles, %d cycles, %d launches, %d trains\n",
            buses,motorbikes,cycles,boats,trains);
}

namespace travel {
using P=Vec3;
using V=Axis;
constexpr P iron{54,55,58},window{43,65,74},tyre{29,30,33},chrome{169,174,169};
struct Model {
    Mesh& m;
    V p,f,l,u;
    double range;
    P at(V a) const {
        V q=p+f*a.x+l*a.y+u*a.z;
        return {float(q.x),float(q.y),float(q.z)};
    }
    void panel(V a,V b,V c,V d,P colour){
        ridge::quad(m,at(a),at(b),at(c),at(d),colour,.9f);
    }
    void box(V mid,V half,P colour){
        V a=mid-half,b=mid+half;
        V c[4]={a,{b.x,a.y,a.z},{b.x,b.y,a.z},{a.x,b.y,a.z}};
        V z{0,0,2*half.z};
        for(int i=0;i<4;++i){auto r=c[i],s=c[(i+1)%4];panel(r,s,s+z,r+z,colour);}
        panel(c[0]+z,c[1]+z,c[2]+z,c[3]+z,colour);
    }
    void bar(V a,V b,double r,P colour){
        V axis=(b-a).unit(),d=axis.cross(std::abs(axis.z)>.8?V{1,0,0}:V{0,0,1}).unit()*r;
        V e=axis.cross(d);
        V ring[]={d,e,d*-1.,e*-1.,d};
        for(int i=0;i<4;++i)panel(a+ring[i],a+ring[i+1],b+ring[i+1],b+ring[i],colour);
    }
    // Exposed wheels have a hollow rim and a visible fork. Covered
    // axles use a solid sidewall and hub on the vehicle's outer face.
    void wheel(double x,double y,double r,double w,bool cycle=false,bool recessed=false){
        int n=range<125&&!recessed?12:8;
        auto arc=[&](int i,double width,double radius){
            double a=i*6.283185307/n;
            return V{x+radius*std::cos(a),y+width,r-.008+radius*std::sin(a)};
        };
        if(cycle&&range<69.){
            for(int i=0;i<n;i+=2)bar({x,y,r},arc(i,0,r-.021),.0045,chrome);
        }
        for(int i=0;i<n;++i){
            panel(arc(i,w,r),arc(i+1,w,r),arc(i+1,-w,r),arc(i,-w,r),tyre);
            for(double s:{-w,w}){
                if(y*s<0.)continue;
                int a=i+(s>0),b=i+1-(s>0);
                double inner=cycle?r-.044:r*.51;
                panel(arc(a,s,r),arc(b,s,r),arc(b,s,inner),arc(a,s,inner),tyre);
                if(!cycle){
                    ridge::triangle(m,at(arc(a,s,inner)),at(arc(b,s,inner)),at(arc(a,s,0)),chrome);
                    if(!recessed&&range<131.&&i%2==0)box(arc(i,s*1.14,r*.306),{r*.047,.011,r*.047},iron);
                }
            }
        }
    }
    void rider(bool pedal,int id,double time){
        constexpr P jackets[]={{180,94,43},{51,82,110},{180,184,62},{143,48,41}};
        P jacket=pedal?jackets[id%4]:iron;
        double axle=pedal?.54:.74;
        double r=pedal?.344:.315;
        for(double d:{-axle,axle}){
            wheel(d,0,r,pedal?.028:.092,pedal);
            bar({d,0,r},{d>0?.36:-.17,0,.94},pedal?.034:.063,iron);
        }
        if(pedal){
            bar({-.54,0,.35},{0,0,.31},.03,jacket);
            bar({-.17,0,.94},{0,0,.31},.035,jacket);
            bar({.36,0,.94},{0,0,.31},.041,jacket);
            bar({-.17,0,.90},{.36,0,.90},.034,jacket);
        }else{
            box({.02,0,.53},{.39,.203,.24},tyre);
            box({.24,0,.83},{.26,.235,.16},jackets[id%4]);
            box({-.36,0,.79},{.34,.197,.064},tyre);
            box({.53,0,1.005},{.10,.204,.164},window);
            box({.65,0,.97},{.025,.125,.046},{255,231,174});
            box({-.69,0,.80},{.04,.135,.045},{192,43,22});
        }
        bar({.36,-.29,.99},{.36,.29,.99},.032,iron);
        V hip{-.16,0,pedal?1.01:.90},neck{.15,0,1.43};
        bar(hip,neck,.188,jacket);
        if(range<79.&&pedal){
            // Local road models use forward / left / up. Keep the
            // scenery material while sharing the pilot's facial geometry.
            const auto& face=(range<31.?crewparts::fine:crewparts::far)[id%5];
            for(unsigned i=0;i<face.count;i++){
                auto& c=face.corners[face.index[i]];
                V n=(f*c.ny-l*c.nx+u*c.nz).unit();
                auto pos=at({.211+c.y*.0001,-c.x*.0001,1.593+c.z*.0001});
                float z=float(.83+.16*n.z)/255.f;
                m.push_back({pos,{float(n.x),float(n.y),float(n.z)},{c.r*z,c.g*z,c.b*z},1.f});
            }
            bar(neck,{.189,0,1.542},.068,{155,117,89});
            bar({.195,0,1.633},{.191,0,1.683},.125,tyre);
            bar({.192,0,1.67},{.193,0,1.728},.127,jackets[id%4]);
            bar({.193,0,1.728},{.19,0,1.742},.086,chrome);
            for(double d:{-.085,.085})bar({.216,d,1.646},{.244,d*.34,1.49},.007,tyre);
        }else{
            bar(neck,{.193,0,1.63},.101,pedal?P{180,131,97}:tyre);
            bar({.18,0,pedal?1.59:1.467},{.195,0,1.72},pedal?.143:.162,{228,226,210});
            box({.194,0,1.723},{.096,.098,.018},chrome);
        }
        if(!pedal)box({.325,0,1.591},{.032,.117,.058},window);
        for(double sign:{-1.,1.}){
            double a=std::remainder(time,10.)*8.16814;
            V foot{pedal?.16*sign*std::cos(a):-.07,(pedal?.133:.236)*sign,
                   pedal?.344+.16*sign*std::sin(a):.406};
            V sit=hip+V{0,sign*.106,0},line=foot-sit;
            double bend=std::sqrt(std::max(0.,.46*.46-.25*line.dot(line)));
            V knee=(sit+foot)*.5+V{-line.z,0,line.x}.unit()*bend;
            bar(sit,knee,.103,iron);bar(knee,foot,.068,pedal?P{169,116,82}:tyre);
            bar(foot,foot+V{.144,0,0},.057,tyre);
            V elbow{.215,.234*sign,1.157};
            bar(neck+V{-.055,.132*sign,-.062},elbow,.084,jacket);
            bar(elbow,{.36,.247*sign,.986},.054,pedal?P{175,127,94}:iron);
        }
    }
    #include "RailCoach.hpp"
    void carriage(bool train,int colour,bool lead,bool tail,bool fine=true){
        if(train&&fine&&range<820.){electricCoach(lead,tail,colour);return;}
        const P white{211,213,205},band=train?P{42,110,86}:colour%2?P{40,94,139}:P{163,62,44};
        const double a=train?9.8:5.12,b=train?1.378:1.22,h=train?3.68:3.09,base=train?.75:.295;
        const double sill=train?1.69:1.09;
        box({0,0,(h+base)*.5},{a,b,(h-base)*.5},white);
        box({0,0,(base+.165)*.5},{a*.81,b*.8,(base-.165)*.5},iron);
        for(int sign:{-1,1}){
            double x=a*sign,y=(b+.018)*sign;
            panel({x,y,sill},{-x,y,sill},{-x,y,h-.28},{x,y,h-.28},window);
            panel({x,y,base+.06},{-x,y,base+.06},{-x,y,sill-.05},{x,y,sill-.05},band);
            bool cab=sign>0?lead:tail;
            if(cab){
                double f=(a+.022)*sign,w=(b-.088)*sign;
                panel({f,-w,.84},{f,w,.84},{f,w,sill+.11},{f,-w,sill+.11},train?P{225,172,44}:band);
                panel({f,-w,sill},{f,w,sill},{f,w,h-.18},{f,-w,h-.18},window);
                if(range<430)for(int j:{-1,1})box({f,.952*j,.917},{.05,.13,.067},sign>0?P{234,227,182}:P{205,55,37});
            }
            if(range<640){
                int panes=train?12:7;
                double wall=(b+.043)*sign;
                for(int j=1;j<panes;j++){
                    double t=x*(2.*j/panes-1.);
                    panel({t+.052*sign,wall,sill},{t-.052*sign,wall,sill},
                          {t-.052*sign,wall,h-.27},{t+.052*sign,wall,h-.27},iron);
                }
                for(int j:{-1,1}){
                    if(!train&&(j<0||sign<0))continue;
                    double t=train?j*5.7:3.98,d=.63*sign;
                    box({t,wall,(base+h)*.5-.11},{.62,.018,(h-base)*.5-.138},train?band:iron);
                    double q=wall+.045*sign;
                    panel({t+.79*d,q,sill},{t-.79*d,q,sill},{t-.79*d,q,h-.52},{t+.79*d,q,h-.52},window);
                }
            }
            if(train)box({sign*7.03,0,.52},{1.33,1.04,.42},tyre);
            else if(range<375)for(double pos:{-3.18,3.08})wheel(pos,sign*1.155,.494,.089);
        }
        if(!train&&range<206.){
            // Door seams, belt rail, destination box, mirror arms, wipers
            // and unlettered UK plates become visible in a low pass.
            for(int side:{-1,1}){
                double y=(b+.036)*side;
                box({0,y,sill-.12},{a-.095,.025,.04},white);
                box({0,y,h-.235},{a-.052,.022,.049},band);
                box({a*side,0,.436},{.082,b-.075,.082},iron);
                box({(a+.09)*side,0,.637},{.024,.31,.078},side>0?white:P{225,176,42});
                bar({a-.3,y,2.71},{a+.085,1.5*side,2.63},.037,iron);
                box({a+.085,1.5*side,2.45},{.053,.109,.204},iron);
                bar({a+.04,.285*side,sill+.065},{a+.046,.832*side,sill+.36},.014,tyre);
                box({-a*.61,y,base+.89},{.362,.023,.049},chrome);
            }
            box({a+.031,0,h-.37},{.035,1.088,.201},tyre);
            for(int n=0;n<6;n++){
                double x=(n-2.5)*.179,z=.034+.006*((colour+n*3)%6);
                box({a+.078,x,h-.39},{.007,.063,z},{220,153,54});
            }
            box({3.98,b+.099,1.49},{.032,.012,1.069},tyre);
            for(int n=0;n<4;n++)box({-4.23,-b-.038,.51+.093*n},{.41,.023,.023},iron);
        }
        if(train&&!lead)box({a+.2,0,1.946},{.27,1.,1.27},iron);
        for(int i=-1;i<=1;i+=2){
            double pos=i*a*.48;
            box({pos,0,h+.085},{train?1.42:.78,.724,.123},chrome);
            if(range<560)for(int j=-2;j<=2;++j)box({pos+.169*j,0,h+.214},{.041,.492,.013},{108,119,121});
        }
    }
    void launch(int id){
        P hull=id%2?P{46,89,114}:P{141,67,50},deck{205,196,160};
        double x[]={-2.57,-1.35,.95,2.18,2.88},w[]={.77,.983,.958,.642,.055};
        for(int k=1;k<5;k++){
            int i=k-1;
            panel({x[i],-w[i],.38},{x[k],-w[k],.38},{x[k],w[k],.38},{x[i],w[i],.38},deck);
            for(int s:{-1,1}){
                int a=s>0?k:i,b=s>0?i:k;
                panel({x[a],s*w[a]*.73,-.094},{x[b],s*w[b]*.73,-.094},
                      {x[b],s*w[b],.392},{x[a],s*w[a],.392},hull);
            }
        }
        box({.453,0,.603},{1.06,.764,.207},deck);
        box({.34,0,1.036},{.783,.681,.259},window);
        box({.30,0,1.344},{.95,.794,.067},{227,222,202});
        box({-2.677,0,.334},{.212,.247,.356},iron);
        box({-1.564,0,.518},{.162,.759,.127},hull);
        for(int s:{-1,1}){
            auto foam=P{147,166,157};
            int a=s>0?1:-1;
            panel({-2.,.754*s,.021},{-2.,1.06*s,.021},{-8.,2.57*s,.021},{-8.,2.43*s,.021},foam);
            ridge::triangle(m,at({-2.7,-.31*a,.02}),at({-2.7,.31*a,.02}),at({-6.,.11*s,.02}),foam);
        }
    }
};

template<class Deck> inline Model grounded(Mesh& m,const Land& terrain,const Deck& deck,V p,V heading,
                      double axle,double range,double fade,double width){
    V f=heading,l{-heading.y,heading.x,0};
    auto surface=[&](V q){return deck.height(terrain,q.x,q.y);};
    // Average the same four wheel contact patches that the model uses.
    // A bus should lean with the camber at the kerb. The wheels formerly
    // had two independent height offsets, which added up to 64 mm.
    V a=p+f*axle,b=p-f*axle;
    double fl=surface(a+l*width),fr=surface(a-l*width);
    double rl=surface(b+l*width),rr=surface(b-l*width);
    p.z=(fl+fr+rl+rr)*.25+(axle>5.?.041:.009);
    f.z=std::clamp((fl+fr-rl-rr)/(4.*axle),-.4,.4);
    if(width>.5)l.z=std::clamp((fl+rl-fr-rr)/(4.*width),-.22,.22);
    f=f.unit();
    V up=f.cross(l).unit();l=up.cross(f).unit();
    return {m,p,f,l,up*fade,range};
}
template<class Deck> inline void onRoad(Mesh& m,const Land& terrain,const Deck& deck,V p,V heading,
                   int kind,int id,double range,double fade,double time){
    bool bus=kind==RoadTraffic::Bus;
    if(!bus)fade*=std::clamp((590.-range)/120.,0.,1.);
    if(fade<=0.)return;
    auto model=grounded(m,terrain,deck,p,heading,bus?3.18:.74,range,fade,bus?1.18:.255);
    if(bus)model.carriage(false,id,true,true);
    else model.rider(false,id,time);
}

inline void rails(const RoadTraffic::Route& path,Mesh& m,const Land& land,const RoadGrade& deck,V eye,bool fine=true){
    // Use stations measured from the start of each way. Both rails and
    // the wooden sleepers keep their phase as the glider crosses the line.
    const auto firstTrack=m.size();
    auto& nodes=path.nodes;
    for(size_t k=1;k<nodes.size();k++){
        V p=nodes[k-1].p,q=nodes[k].p;
        if(eye.x<std::min(p.x,q.x)-490||eye.x>std::max(p.x,q.x)+490||
           eye.y<std::min(p.y,q.y)-490||eye.y>std::max(p.y,q.y)+490)continue;
        V f=(q-p).unit(),l{-f.y,f.x,0};
        int n=int(std::ceil((q-p).length()/(fine?2.55:4.4)));
        auto at=[&](V a,double z){
            return P{float(a.x),float(a.y),float(deck.height(land,a.x,a.y)+z)};
        };
        for(int j=0;j<n;j++){
            V a=p+(q-p)*(double(j)/n),b=p+(q-p)*(double(j+1)/n);
            V d=a-eye;
            d.z+=land.height(a.x,a.y);
            if(d.dot(d)>480*480)continue;
            if(fine&&d.dot(d)<305.*305.){
                // Shoulder, weathered ballast, chairs and outside conductor
                // rail. Follow each surveyed line, including parallel tracks.
                float value=ridge::grain(uint32_t(std::lround((nodes[k-1].metres+(a-p).length())*.2)));
                float edge=.92f+.107f*value;
                P ash{111.f*edge,103.f*edge,96.f*edge};
                P rust{101.f*edge,84.f*edge,74.f*edge};
                double width=1.795*std::clamp((305.-d.length())*.025,0.,1.);
                ridge::quad(m,at(a-l*width,.063),at(b-l*width,.063),at(b+l*width,.063),at(a+l*width,.063),ash);
                if(d.dot(d)<227.*227.){
                    auto edgeAt=[&](V x,double side){
                        uint32_t id=uint32_t(std::lround((nodes[k-1].metres+(x-p).length())*1.11));
                        double skirt=.165+.29*ridge::grain(id+(side>0.?7001:3907));
                        return at(x+l*((width+skirt)*side),.013);
                    };
                    P bevel{.79f*ash.x,.82f*ash.y,.76f*ash.z};
                    ridge::quad(m,edgeAt(a,-1),edgeAt(b,-1),at(b-l*width,.063),at(a-l*width,.063),bevel);
                    ridge::quad(m,at(a+l*width,.063),at(b+l*width,.063),edgeAt(b,1),edgeAt(a,1),bevel);
                }
                if(d.dot(d)<184.*184.){
                    for(double side:{-1.,1.}){
                        V c=l*(side*1.53);
                        ridge::quad(m,at(a+c-l*.086,.073),at(b+c-l*.086,.073),
                            at(b+c+l*.086,.073),at(a+c+l*.086,.073),rust);
                    }
                    ridge::quad(m,at(a+l*1.028,.185),at(b+l*1.028,.185),at(b+l*1.12,.185),at(a+l*1.12,.185),
                                {113,107,102});
                }
            }
            for(double y:{-.7175,.7175}){
                double width=.061*std::clamp((480.-d.length())/120.,0.,1.);
                ridge::quad(m,at(a+l*(y-width),fine?.148:.109),at(b+l*(y-width),fine?.148:.109),
                    at(b+l*(y+width),fine?.148:.109),at(a+l*(y+width),fine?.148:.109),{157,145,123});
            }
            if(d.dot(d)>148*148)continue;
            double start=nodes[k-1].metres+(a-p).length();
            for(double t=std::ceil(start/.74)*.74-start;t<(b-a).length();t+=.74){
                V x=a+f*t,y=x+f*.193;
                ridge::quad(m,at(x-l*1.17,fine?.096:.056),at(y-l*1.17,fine?.096:.056),at(y+l*1.17,fine?.096:.056),at(x+l*1.17,fine?.096:.056),{84,73,63});
            }
        }
    }
    if(fine)for(size_t i=firstTrack;i<m.size();++i)m[i].kind=elements::trackTag();
}

inline void nearby(const RoadTraffic& traffic,Mesh& m,const Land& terrain,P eye,P forward,
                   double time,const reach::Window* district,bool fine=true){
    V camera{eye.x,eye.y,eye.z},sight{forward.x,forward.y,forward.z};
    if(fine)for(auto& path:traffic.unscheduledRail){
        if(eye.x<path.left-482.||eye.x>path.right+482.||
           eye.y<path.bottom-482.||eye.y>path.top+482.)continue;
        rails(path,m,terrain,traffic.railDeck,camera,true);
    }
    int id=0;
    for(auto& trip:traffic.journeys){
        ++id;
        auto& path=trip.path;
        if(path.distant(eye))continue;
        bool train=trip.kind==RoadTraffic::Train,boat=trip.kind==RoadTraffic::Launch;
        if(train)rails(path,m,terrain,traffic.railDeck,camera,fine);
        double length=path.nodes.back().metres,run=std::fmod(trip.offset+time*trip.speed,length);
        if(run<0.)run+=length;
        int count=train?4:1;
        double limit=train?2480.:boat?1000.:460.;
        for(int j=0;j<count;++j){
            double s=run-j*20.06;
            if(s<0)s+=length;
            double fade=std::clamp(std::min(s,length-s)/(train?64.:boat?25.:12.),0.,1.);
            if(fade<=0)continue;
            double axle=train?7.03:boat?2.3:.54;
            V p=path.at(s);
            p.z=terrain.meshHeight(p.x,p.y);
            V d=p-camera;
            if(d.dot(sight)<-(train?12.:3.)||d.dot(d)>=limit*limit)continue;
            V a=path.at(s-axle),b=path.at(s+axle);
            V heading=(b-a).unit();
            double range=d.length();
            fade*=std::clamp((limit-range)/(.26*limit),0.,1.);
            if(train){
                auto coach=grounded(m,terrain,traffic.railDeck,(a+b)*.5,heading,axle,range,fade,1.31);
                coach.carriage(true,id+j,j==0,j==count-1,fine);
            }else if(boat){
                if(!district)continue;
                const auto* tile=district->find(float(p.x),float(p.y));
                if(!tile||!tile->river||!tile->relief.draw)continue;
                uint32_t water=tile->at(float(p.x),float(p.y));
                if(((water>>29)&3)!=1||(water&255)>118)continue;
                p.z=.76+.018*std::sin(time*2.55+id);
                Model launch{m,p,heading,{-heading.y,heading.x,0},{0,0,fade},range};
                launch.launch(id);
            }else{
                auto bike=grounded(m,terrain,traffic.grade,p,heading,axle,range,fade,.175);
                bike.rider(true,id,time+trip.offset);
            }
        }
    }
}
}
