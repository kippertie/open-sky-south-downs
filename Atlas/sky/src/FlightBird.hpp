// Included in activity::birds. Each species has one set of proportions,
// whether the bird is in the hand, outside a cockpit or crossing a valley.
// Right across the back is +X, flight is +Y, the crown is +Z.
struct FlightBird {
    Shape s;
    Species role;
    Morph m;
    Appearance a;
    Gesture g;
    int tier;
    BirdPlan b;
    Form family;
    bool goose,water,heron,raptor,diver,folded,webbed,auk,passerine,shortTail,corvid;
    double yaw,lift;
    V skull,side,fore,up;
    static constexpr V right{1.,0.,0.},forward{0.,1.,0.},vertical{0.,0.,1.};
    static constexpr Paint iris{102,64,31},black{21,24,27},pupil{16,18,21};
    static double sat(double x){return std::clamp(x,0.,1.);}
    static double mix(double x,double y,double f){return x+(y-x)*f;}
    static V between(V x,V y,double f){return x+(y-x)*f;}
    struct Point {V p,n;Paint c;};
    void put(const Point& x){s.v(x.p,s.basis.rotate(x.n).unit(),x.c);}
    void tri(const Point& a,const Point& b,const Point& c){put(a);put(b);put(c);}
    void patch(const Point& a,const Point& b,const Point& c,const Point& d){
        tri(a,b,c);tri(a,c,d);
    }
    static const std::array<std::array<V,16>,17>& directions(){
        static const auto table=[]{
            std::array<std::array<V,16>,17> p{};
            for(int i=3;i<=16;i++)for(int j=0;j<i;j++)p[i][j]={std::cos(turn*j/i),0.,std::sin(turn*j/i)};
            return p;
        }();
        return table;
    }
    FlightBird(Shape shape,Species kind,Appearance plumage,Gesture pose,int detail):
        s(shape),role(kind),m(plumageOf(kind,plumage)),a(plumage),g(pose),tier(detail),
        b(birdPlans[kind]),family(form(role)){
        s.enamel=true;
        goose=role==Pinkfoot||role==Brent||role==Greylag;
        water=goose||role==Mallard;
        heron=role==Heron||role==Egret;
        raptor=family==Form::Striker;
        diver=family==Form::Diver;
        folded=g.fold>.995;
        auk=role==Puffin||role==Guillemot;
        webbed=water||diver||role==Gull||role==Gannet||role==Kittiwake||role==Tern;
        passerine=role==Starling||role==Goldfinch||role==Martin||role==Swallow||role==Swift;
        shortTail=auk||role==Kingfisher;
        corvid=b.plan==WingPlan::Carrion;
        if(a.young){
            b.half*=.965;
            b.reach*=role==Puffin?.817:.95;
            b.aft*=role==Swallow?.84:.956;
        }
        if(role==Puffin&&a.nonBreeding)b.reach*=.83;
        if(role==Pheasant&&(a.female||a.young)){b.aft*=.684;b.eye*=.93;}
        if(role==Grouse&&a.female)b.aft*=.92;
        if(role==Curlew)b.reach*=a.female?1.061:.924;
        b.half*=1.+.039*a.tone;
        b.skull*=1.+.018*a.tone;
        b.fan*=1.+.33*sat(std::abs(g.bank)*1.36+.33*g.effort);
        // A banking bird keeps its head closer to level and looks into
        // the turn. Perched birds look around with a much fuller arc.
        yaw=g.look*(folded?1.754:.56)+.106*g.bank;
        double lean=folded?-.72*g.pitch:-.268*g.pitch;
        side={std::cos(yaw),-std::sin(yaw),0.};
        fore={std::sin(yaw)*std::cos(lean),std::cos(yaw)*std::cos(lean),std::sin(lean)};
        up=side.cross(fore).unit();
        double nod=g.effort*std::sin(g.phase-.5)*.004;
        double rise=heron?.052:raptor?.012:diver?.024:passerine?.013:family==Form::Game?.044:.018;
        double upright=heron?(role==Heron?.331:.347):water||role==Cormorant?.184:
                         family==Form::Game?.161:role==Puffin?.099:role==Guillemot?.148:corvid?.089:role==Kingfisher?.072:.088;
        double stand=folded?1.:.238*g.legs;
        double reach=heron?.993:auk?.759:corvid?.72:.778;
        lift=mix(rise,upright,stand)+nod;
        double length=b.eye*mix(1.,reach,stand);
        double bend=b.eye*(goose?.57:.376);
        skull={bend*std::sin(yaw),length+bend*(std::cos(yaw)-1.),lift};
    }
    // Each ring has a transverse axis, a normal to the back, and a
    // longitudinal station used to locate plumage. Fewer rings sample
    // the same underlying curves in smaller versions.
    struct Section {V p,w,h;double q;};
    template<class Colour>
    void loft(Section* rows,int count,int n,Colour colour){
        const bool speckle=tier==3&&n==14&&(
            role==Starling||role==Peregrine||role==Kestrel||role==Kite||role==Osprey||
            role==Curlew||role==Grouse||role==Pheasant||role==Buzzard||
            (role==Mallard&&(a.female||a.young))||(role==HenHarrier&&(a.female||a.young)));
        int marks=0;
        Point rings[2][16];
        auto& circle=directions()[n];
        for(int i=0;i<count;i++){
            auto& p=rows[i];
            auto& last=rows[std::max(i-1,0)];auto& next=rows[std::min(i+1,count-1)];
            auto cur=rings[i&1],prev=rings[1-(i&1)];
            bool start=i==0,finish=i==count-1;
            for(int j=0;j<n;j++){
                auto sc=circle[j];
                V off=p.w*sc.x+p.h*sc.z;
                V along=next.p-last.p+(next.w-last.w)*sc.x+(next.h-last.h)*sc.z;
                V turn=p.h*sc.x-p.w*sc.z;
                V norm=along.cross(turn);
                if(norm.dot(norm)<1.e-19)norm=(next.p-last.p)*(start?-1.:1.);
                if((start||finish)&&off.dot(off)<.000001)norm=(next.p-last.p)*(start?-1.:1.);
                cur[j]={p.p+off,norm.unit(),colour(p.q,sc.z,sc.x,off)};
            }
            if(i)for(int j=0,k=n-1;j<n;k=j++){
                if(speckle&&marks<21&&rows[i].q>.193&&rows[i].q<.974){
                    double z=(circle[j].z+circle[k].z)*.5;
                    uint32_t key=uint32_t(i*221+j*8659+4113*a.pattern);
                    if(z<(role==Starling||role==Grouse||role==Pheasant?.956:.266)&&
                       unit(key)<(role==Osprey?.141:.346)){
                        dapple(prev[k],cur[k],cur[j],prev[j],key);
                        ++marks;
                        continue;
                    }
                }
                patch(prev[k],cur[k],cur[j],prev[j]);
            }
        }
    }

    #include "BirdContour.hpp"
    #include "BirdExtremities.hpp"
    #include "BirdWing.hpp"

    void draw(){
        body();
        if(tier>=2)features();
        bill();
        feet();
        tail();
        for(double d:{-1.,1.}){
            if(folded)mantle(d);
            else wing(d);
        }
    }
};

