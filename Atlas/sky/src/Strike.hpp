#pragma once
#include "Core.hpp"
#include "GrobGeometry.hpp"
#include "JMMould.hpp"
#include "Airframe.hpp"
#include "PilotSites.hpp"
#include <limits>

// Physical envelopes deliberately live outside visibility lists. A thin
// obstacle must remain solid when the pilot turns away or the LOD changes.
namespace strike {
struct Tree {
    float x,y,z,h,r;
    bool shrub;
    static Tree from(const pilotveg::Site& s){
        bool bush=s.type>=12||s.h<2.2f;
        float r=std::clamp(s.width*(bush?.40f:.37f),.2f*s.h,(bush?.94f:.46f)*s.h);
        return {s.x,s.y,s.z,s.h,std::min(r,13.f),bush};
    }
};
struct Solid {
    float x,y,ux,uy,length,width,base,eave,rise;
    Contact cause;
};
inline bool overlaps(double a,double b,double step,double lo,double hi){
    return std::max(a,b)+std::max(0.,step)>=lo&&std::min(a,b)+std::min(0.,step)<=hi;
}
// Clip a finite line to a convex volume. Each inequality is expressed at
// both ends, so a segment can strike even when neither endpoint is inside.
struct Clip {
    double lo=0,hi=1;
    bool edge(double a,double b){
        if(a<=0&&b<=0)return true;
        if(a>0&&b>0)return false;
        if(a>0)lo=std::max(lo,a/(a-b));else hi=std::min(hi,a/(a-b));
        return lo<=hi;
    }
    bool slab(double a,double b,double width){return edge(a-width,b-width)&&edge(-a-width,-b-width);}
};
// The centreline of a probe swept through a translation is a quadrilateral.
// Clipping its face retains hits between samples, including at a thin post.
struct SweepFace {
    std::array<Axis,11> corners;
    size_t count=4;
    SweepFace(Axis a,Axis b,Axis travel):corners{a,b,b+travel,a+travel}{}

    template<class Distance> bool plane(Distance distance){
        std::array<Axis,11> clipped;
        size_t next=0;
        Axis a=corners[count-1];
        double da=distance(a);
        for(size_t i=0;i<count;++i){
            Axis b=corners[i];
            double db=distance(b);
            if((da<0.&&db>0.)||(da>0.&&db<0.))clipped[next++]=a+(b-a)*(da/(da-db));
            if(db<=0.)clipped[next++]=b;
            a=b;
            da=db;
        }
        std::copy_n(clipped.begin(),next,corners.begin());
        count=next;
        return count!=0;
    }
    bool reachesTrunk(double radius)const{
        bool positive=false,negative=false;
        double area=0.;
        for(size_t i=0;i<count;++i){
            Axis a=corners[i],b=corners[(i+1)%count];
            a.z=b.z=0.;
            const auto edge=b-a;
            const double t=std::clamp(-a.dot(edge)/std::max(1.e-14,edge.dot(edge)),0.,1.);
            const auto close=a+edge*t;
            if(close.dot(close)<=radius*radius)return true;
            const double side=a.x*b.y-a.y*b.x;
            if(side>0.)positive=true;
            if(side<0.)negative=true;
            area+=side;
        }
        return std::abs(area)>1.e-14&&!(positive&&negative);
    }
};
struct Probe {
    Axis a,b;double radius;int side;
    // Fractions of the position sweep, zero at the current snapshot.
    double from=0.,to=1.;
    Probe atStart(Axis sweep)const{
        const Axis shift=sweep*from;
        return {a+shift,b+shift,radius,side};
    }
    Axis travel(Axis sweep)const{return sweep*(to-from);}

    bool hit(const Solid& s)const{
        auto local=[&](Axis p){
            double x=p.x-s.x,y=p.y-s.y;
            return Axis{x*s.ux+y*s.uy,y*s.ux-x*s.uy,p.z};
        };
        Axis u=local(a),v=local(b);
        Clip c;
        if(!c.slab(u.x,v.x,s.length+radius)||!c.slab(u.y,v.y,s.width+radius)||
           !c.edge(s.base-u.z-radius,s.base-v.z-radius))return false;
        double top=s.eave+s.rise+radius,k=s.rise/std::max(.1f,s.width);
        return c.edge(u.z-top+k*u.y,v.z-top+k*v.y)&&c.edge(u.z-top-k*u.y,v.z-top-k*v.y);
    }
    bool hit(const Tree& s)const{
        double rz=(s.shrub?.52:.375)*s.h;
        Axis centre{s.x,s.y,s.z+s.h-rz};
        auto ellipsoid=[&](Axis p){
            return Axis{(p.x-centre.x)/(s.r+radius),(p.y-centre.y)/(s.r+radius),(p.z-centre.z)/(rz+radius)};
        };
        Axis u=ellipsoid(a),v=ellipsoid(b)-u;
        Axis q=u+v*std::clamp(-u.dot(v)/std::max(v.dot(v),1.e-14),0.,1.);
        if(q.dot(q)<=1.)return true;
        // Leave actual space under the outer canopy. The trunk is a
        // separate cylinder which extends partway through the crown.
        if(s.shrub)return false;
        Clip c;
        if(!c.edge(s.z-a.z-radius,s.z-b.z-radius)||!c.edge(a.z-centre.z,b.z-centre.z))return false;
        double x=a.x-s.x,y=a.y-s.y,dx=b.x-a.x,dy=b.y-a.y;
        double t=std::clamp(-(x*dx+y*dy)/std::max(1.e-14,dx*dx+dy*dy),c.lo,c.hi);
        double r=radius+std::clamp(.015*s.h,.055,.39);
        return (x+t*dx)*(x+t*dx)+(y+t*dy)*(y+t*dy)<=r*r;
    }
    bool moving(const Solid& s,Axis step)const{
        if(step.dot(step)<1.e-16)return hit(s);
        auto local=[&](Axis p){return Axis{p.x*s.ux+p.y*s.uy,p.y*s.ux-p.x*s.uy,p.z};};
        const Axis centre{s.x,s.y,0.};
        const Axis u=local(a-centre),v=local(b-centre),w=local(step);
        const double extent=s.length+radius,breadth=s.width+radius;
        const double bottom=s.base-radius,top=s.eave+s.rise+radius;
        if(!overlaps(u.x,v.x,w.x,-extent,extent)||!overlaps(u.y,v.y,w.y,-breadth,breadth)||
           !overlaps(u.z,v.z,w.z,bottom,top))return false;
        SweepFace face(u,v,w);
        const double slope=s.rise/std::max(.1f,s.width);
        return face.plane([&](Axis p){return p.x-extent;})&&face.plane([&](Axis p){return -p.x-extent;})&&
               face.plane([&](Axis p){return p.y-breadth;})&&face.plane([&](Axis p){return -p.y-breadth;})&&
               face.plane([&](Axis p){return bottom-p.z;})&&face.plane([&](Axis p){return p.z-top+slope*p.y;})&&
               face.plane([&](Axis p){return p.z-top-slope*p.y;});
    }
    bool moving(const Tree& s,Axis step)const{
        if(step.dot(step)<1.e-16)return hit(s);
        const double reach=s.r+radius;
        if(!overlaps(a.x,b.x,step.x,s.x-reach,s.x+reach)||!overlaps(a.y,b.y,step.y,s.y-reach,s.y+reach)||
           !overlaps(a.z,b.z,step.z,s.z-radius,s.z+s.h+radius))return false;
        const double rz=(s.shrub?.52:.375)*s.h;
        const Axis crown{s.x,s.y,s.z+s.h-rz};
        auto scale=[&](Axis p){return Axis{p.x/reach,p.y/reach,p.z/(rz+radius)};};
        const Axis u=scale(a-crown),v=scale(b-a),w=scale(step);
        auto edge=[](Axis p,Axis d){
            const Axis q=p+d*std::clamp(-p.dot(d)/std::max(d.dot(d),1.e-14),0.,1.);
            return q.dot(q)<=1.;
        };
        if(edge(u,v)||edge(u+w,v)||edge(u,w)||edge(u+v,w))return true;
        const double vv=v.dot(v),ww=w.dot(w),vw=v.dot(w),uv=u.dot(v),uw=u.dot(w);
        const double det=vv*ww-vw*vw;
        if(det>1.e-16){
            const double x=(uw*vw-uv*ww)/det,y=(uv*vw-uw*vv)/det;
            const Axis q=u+v*x+w*y;
            if(x>=0.&&x<=1.&&y>=0.&&y<=1.&&q.dot(q)<=1.)return true;
        }
        if(s.shrub)return false;
        const Axis base{s.x,s.y,s.z};
        SweepFace trunk(a-base,b-base,step);
        return trunk.plane([&](Axis p){return -radius-p.z;})&&
               trunk.plane([&](Axis p){return p.z-(crown.z-s.z);})&&
               trunk.reachesTrunk(radius+std::clamp(.015*s.h,.055,.39));
    }
};
struct Envelope {
    // Includes both Grob propeller probes for each blade phase interval.
    std::array<Probe,224> lines;
    size_t count=0;
    Axis origin,sweep;

    static Axis travel(const Flight& f,Axis prior){
        const Axis motion=prior-Axis{f.x,f.y,f.z};
        return motion.dot(motion)<=36.?motion:Axis{};
    }

    template<class Point,class Add> void placeGrob(const Flight& f,Point body,Add probe){
        using namespace grob;
        // Spinner, cowling, the side-by-side tub and the tapered boom.
        probe(body(nose-.075,0.,propellerZ),body(propellerX-.12,0.,propellerZ),.088);
        probe(body(propellerX-.19,0.,-.035),body(1.17,0.,-.01),.327);
        for(int side:{-1,1}){
            probe(body(1.06,side*.22,.010),body(-.64,side*.22,.023),.295);
            probe(body(.79,side*.16,.326),body(-.55,side*.16,.365),.219);
        }
        probe(body(.93,0.,-.18),body(-.68,0.,-.16),.290);
        probe(body(-.68,0.,-.105),body(-2.85,0.,-.035),.185);
        probe(body(-2.83,0.,-.035),body(rearX-.08,0.,.080),.111);

        // Follow the quarter-chord, incidence and elastic shape to the
        // real low-wing tip. Chord samples span the broad root section.
        constexpr double stations[]{0.,1.35,brakeStart,brakeEnd,aileronStart,6.56,aileronEnd,halfSpan};
        constexpr double fractionalChord[]{.018,.160,.320,.500,.670,.830,.980};
        constexpr double thickness[]{.035,.063,.080,.082,.065,.045,.026};
        for(int side:{-1,1}){
            const double flex=side<0?f.flexLeft:f.flexRight;
            std::array<Axis,std::size(fractionalChord)> previous;
            for(size_t i=0;i<std::size(stations);++i){
                const double y=stations[i],c=chord(y),angle=incidence(y);
                const double bend=(flex-f.structure.mode)*flexShape(y)+f.structure.mode*Structure::shape(eta(y));
                for(size_t k=0;k<previous.size();++k){
                    const double offset=(.25-fractionalChord[k])*c;
                    const Axis point=body(quarter(y)+offset*std::cos(angle),side*y,height(y)+bend+offset*std::sin(angle));
                    if(i)probe(previous[k],point,std::max(.028,thickness[k]*.5*(chord(stations[i-1])+c)),side);
                    previous[k]=point;
                }
            }
        }

        for(double fraction:{.06,.29,.55,.81,.96}){
            for(double y:{-.5*tailSpan,.5*tailSpan}){
                probe(body(tailQuarter(0.)+(.25-fraction)*tailChord(0.),0.,tailHeight),
                      body(tailQuarter(y)+(.25-fraction)*tailChord(y),y,tailHeight),.041);
            }
        }
        for(double fraction:{.07,.32,.59,.88}){
            probe(body(finQuarter(finBottom)+(.25-fraction)*finChord(finBottom),0.,finBottom),
                  body(finQuarter(tailHeight)+(.25-fraction)*finChord(tailHeight),0.,tailHeight),.062);
        }

        // The gear is fixed. The spring stroke moves each tyre up separately.
        for(int i=0;i<3;++i){
            const bool tail=i==2;
            const int side=tail?0:(i==0?-1:1);
            const double x=tail?rearX:mainX,y=.5*track*side;
            const double stroke=std::clamp(f.tourer.gear.compression[i],0.,tail?.108:.165);
            const double z=(tail?rearZ:mainZ)+stroke;
            const Axis centre=body(x,y,z);
            const double tread=tail?.034:.071;
            const double core=(tail?rearR:mainR)-tread;
            const double steer=tail?f.tourer.gear.steer:0.;
            const Axis heading=f.forward*std::cos(steer)+f.right*std::sin(steer);
            for(double h:{-1.,-.5,0.,.5,1.}){
                const Axis row=centre+f.up*(core*h);
                const Axis reach=heading*(core*std::sqrt(1.-h*h));
                probe(row-reach,row+reach,tread,side);
            }
            probe(body(x+.08,.46*side,tail?-.13:-.390),centre,tail?.033:.066,side);
        }

        // Sample the blade at the middle of each phase interval. The small
        // arc margin covers its motion only over that interval, at the same
        // time as the translation. Zero angle places the blades horizontally.
        const auto& engine=f.tourer.engine;
        constexpr double tip=.5*diameter,physicsStep=1./240.;
        const double turn=std::clamp(engine.rpm,0.,5000.)*(2.*M_PI/60.)*physicsStep;
        const int steps=std::max(1,int(std::ceil(tip*turn/.063)));
        const double margin=.5*tip*turn/steps;
        const double blade=.033+.007*engine.coarse+.014*engine.feather;
        const Axis shaft=body(propellerX,0.,propellerZ);
        for(int i=0;i<steps;++i){
            const double from=double(i)/steps,to=double(i+1)/steps;
            const double angle=engine.azimuth-.5*(from+to)*turn;
            const Axis axis=f.right*std::cos(angle)+f.up*std::sin(angle);
            const Axis tipLine=axis*(tip-blade),innerLine=axis*.53;
            probe(shaft-tipLine,shaft+tipLine,blade+margin,0,from,to);
            probe(shaft-innerLine,shaft+innerLine,blade+.023+margin,0,from,to);
        }
    }

    void place(const Flight& f,Axis prior){
        count=0;origin={f.x,f.y,f.z};
        auto body=[&](double fore,double span,double height){
            return origin+f.forward*(fore+f.cgShift)+f.right*span+f.up*height;
        };
        sweep=f.isGrob()?travel(f,prior):prior-origin;
        auto probe=[&](Axis a,Axis b,double radius,int side=0,double from=0.,double to=1.){
            lines[count++]={a,b,radius,side,from,to};
        };
        if(f.isGrob()){
            placeGrob(f,body,probe);
            return;
        }
        probe(body(1.97,0,-.04),body(-.48,0,.04),.32);
        probe(body(.68,0,.15),body(.68,0,.40),.20);
        probe(body(-.48,0,.04),body(-4.15,0,.21),.125);
        probe(body(-4.05,0,.18),body(-4.16,0,1.32),.105);
        probe(body(-4.08,-1.28,1.31),body(-4.08,1.28,1.31),.11);
        if(f.surfaces.gear>.01)
            probe(body(ship::gearAxleX(f.surfaces.gear),0,ship::gearAxleZ(f.surfaces.gear)),body(.01,0,-.29),.16);
        for(int side:{-1,1}){
            double flex=side<0?f.flexLeft:f.flexRight;
            Axis leading{},trailing{};
            for(const auto& rib:lak17::ribs){
                double y=rib.y;
                double bend=(flex-f.structure.mode)*ship::flexShape(y)+f.structure.mode*Structure::shape(ship::eta(y));
                Axis front=body(rib.leading+lak17::dx,side*y,lak17::height(y)+lak17::dz+bend);
                Axis rear=front-f.forward*rib.chord;
                if(y>0){
                    probe(leading,front,.064,side);
                    probe(leading*.75+trailing*.25,front*.75+rear*.25,.071,side);
                    probe((leading+trailing)*.5,(front+rear)*.5,.075,side);
                    probe(leading*.25+trailing*.75,front*.25+rear*.75,.069,side);
                    probe(trailing,rear,.045,side);
                }
                leading=front;trailing=rear;
            }
            Axis winglet=body(-.568,side*9.,.927+flex);
            probe(leading,winglet,.08,side);probe(trailing,winglet,.07,side);
            probe(winglet+sweep,winglet,.08,side);
        }
    }
    template<class T> bool hits(Flight& f,const T& target)const{
        const bool touring=f.isGrob();
        for(size_t i=0;i<count;++i){
            const auto& line=lines[i];
            const bool hit=touring?line.atStart(sweep).moving(target,line.travel(sweep)):line.hit(target);
            if(hit){
                f.landing.hitSide=line.side;
                return true;
            }
        }
        return false;
    }
};
// One centre entry per plant. Structures span all the cells they cover.
struct Grid {
    static constexpr int pitch=32;
    int x0,y0,w,h;
    struct Link {int item,next;};
    std::vector<int> heads;
    std::vector<Link> links;
    std::vector<Tree> trees;
    std::vector<Solid> walls;
    Grid(int x,int y,int width,int height):x0(x),y0(y),w((width+31)/32),h((height+31)/32),heads(w*h,-1){}
    template<class Use> void cells(double x,double y,double a,double b,Use use)const{
        int x1=std::clamp(int(std::floor((x-a-x0)/pitch)),0,w-1),x2=std::clamp(int(std::floor((x+a-x0)/pitch)),0,w-1);
        int y1=std::clamp(int(std::floor((y-b-y0)/pitch)),0,h-1),y2=std::clamp(int(std::floor((y+b-y0)/pitch)),0,h-1);
        for(int j=y1;j<=y2;j++)for(int i=x1;i<=x2;i++)use(j*w+i);
    }
    void link(int index,int item){
        links.push_back({item,heads[index]});heads[index]=int(links.size())-1;
    }
    void plant(const pilotveg::Sites& sites){
        trees.reserve(trees.size()+sites.size());links.reserve(links.size()+sites.size());
        for(auto& s:sites)if(s.h>.55f){
            cells(s.x,s.y,0,0,[&](int i){link(i,int(trees.size()));});
            trees.push_back(Tree::from(s));
        }
    }
    void add(Solid s){
        double a=std::abs(s.ux)*s.length+std::abs(s.uy)*s.width;
        double b=std::abs(s.uy)*s.length+std::abs(s.ux)*s.width;
        cells(s.x,s.y,a,b,[&](int i){link(i,-1-int(walls.size()));});walls.push_back(s);
    }
    Contact check(Flight& f,Axis prior,Envelope& craft)const{
        Contact result=Contact::None;
        const Axis half=f.isGrob()?Envelope::travel(f,prior)*.5:Axis{};
        const double x=f.x+half.x,y=f.y+half.y,z=std::min(f.z,f.z+2.*half.z);
        const double dx=std::abs(half.x),dy=std::abs(half.y);
        cells(x,y,23.+dx,23.+dy,[&](int cell){
            for(int i=heads[cell];i>=0&&result==Contact::None;i=links[i].next){
                int id=links[i].item;
                if(id>=0){
                    auto& t=trees[id];
                    if(t.z+t.h+9.4<z||std::abs(x-t.x)>9.4+t.r+dx||std::abs(y-t.y)>9.4+t.r+dy)continue;
                    if(!craft.count)craft.place(f,prior);
                    if(craft.hits(f,t))result=Contact::Tree;
                }else{
                    auto& s=walls[-1-id];
                    if(s.eave+s.rise+9.4<z)continue;
                    if(!craft.count)craft.place(f,prior);
                    if(craft.hits(f,s))result=s.cause;
                }
            }
        });
        return result;
    }
};
}
