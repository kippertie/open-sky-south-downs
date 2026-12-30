struct Models {
    Mesh frames[Count][4];
    Mesh people[Count][4][Pair::builds];
    // Extreme points at the bottom of the circular section. At a roll
    // angle the shoulder of a tyre can touch the road before the crown.
    std::vector<V> edge[Count][4][2];
    Models(){
        for(int i=0;i<Count;i++)for(int level=0;level<4;level++){
            Pair build(i,level);
            build.bicycleOrMotor();build.parts.shrink_to_fit();
            for(const auto& v:build.parts){
                if(v.p.z>.082||std::abs(std::abs(v.p.x)-build.ax)>.0001)continue;
                auto& patch=edge[i][level][v.p.x>0];
                V q{v.p.x,v.p.y,v.p.z};
                bool distinct=true;
                for(const auto& sample:patch)if((q-sample).dot(q-sample)<1.e-12)distinct=false;
                if(distinct)patch.push_back(q);
            }
            frames[i][level]=std::move(build.parts);
            for(int variant=0;variant<Pair::builds;variant++){
                Pair subject(i,level,variant);
                subject.fixedRider();subject.parts.shrink_to_fit();
                people[i][level][variant]=std::move(subject.parts);
            }
        }
    }
};
inline const Models& models(){static const Models cache;return cache;}
inline double cadence(unsigned id,int type){
    return (type==RoadCycle?82.:type==ElectricCycle?59.:69.)+int(toss(id+3)%17)-8.;
}
inline void render(Mesh& out,int type,unsigned id,int level,double angle,Placement placement){
    auto finish=colours(type,id);
    const auto& cached=models();
    const int profile=Pair::profile(id);
    placement.add(out,cached.frames[type][level],finish);
    placement.add(out,cached.people[type][level][profile],finish);
    if(type>=pedalFirst){
        Pair crank(type,level,profile);
        crank.legs(angle);
        placement.add(out,crank.parts,finish);
    }
}
inline Placement roll(Placement p,double angle){
    if(std::abs(angle)<.00001)return p;
    double s=std::sin(angle),c=std::cos(angle);
    V left=p.l*c-p.u*s,up=p.u*c+p.l*s;
    p.l=left;p.u=up;
    return p;
}
struct Support {
    double z=0.,left=0.;
};
inline Support contact(int type,int level,int front,double tilt){
    const double s=std::sin(tilt),c=std::cos(tilt);
    Support found{1.,0.};
    for(auto v:models().edge[type][level][front]){
        double height=v.z*c-v.y*s;
        if(height<found.z-1.e-6)found={height,v.y*c+v.z*s};
        else if(std::abs(height-found.z)<1.e-6)found.left=(found.left+v.y*c+v.z*s)*.5;
    }
    return found;
}
inline int grade(double d){return d<24.?3:d<69.?2:d<174.?1:0;}
template<class Deck>
inline void draw(Mesh& dst,const Land& land,const Deck& deck,V p,V dir,bool pedal,uint32_t id,
        double range,double fade,double time,double zoom=1.,const Vec3* viewer=nullptr,double bank=0.,Mesh* prints=nullptr){
    const int type=choose(pedal,id),level=grade(range*zoom);
    const auto& spec=catalogue[type];
    // The contact line follows the road gradient. A two-wheeler banks
    // about that line, independent of the crossfall of the road.
    auto base=mount(land,deck,p,dir,spec.base*.5,.068,range,fade);
    V horizontal{-base.f.y,base.f.x,0};
    if(range<145.){
        double tilt=bank+std::asin(std::clamp(base.l.z,-.275,.275));
        auto a=contact(type,level,0,tilt),b=contact(type,level,1,tilt);
        base.p.z-=.014+.5*(a.z+b.z);
        base.f.z+=(a.z-b.z)/spec.base;
        base.f=base.f.unit();
        base.viewer=viewer;
        RoadContact<Deck> shadow{prints,land,deck,base,range};
        if(shadow){
            shadow.spot(-.5*spec.base,a.left,pedal?.196:.286,pedal?.09:.168,pedal?.487:.558);
            shadow.spot( .5*spec.base,b.left,pedal?.196:.277,pedal?.09:.147,pedal?.487:.551);
            if(!pedal)shadow.spot(0.,0.,.615,.347,.165);
        }
    }
    base.l=horizontal.unit();base.u=base.f.cross(base.l).unit();
    base.viewer=viewer;
    double phase=pedal?2.*M_PI*std::remainder(time*cadence(id,type)/60.+(id%197)/197.,1.):0.;
    render(dst,type,id,level,phase,roll(base,bank));
}
inline bool inspect(Mesh& dst,int type,uint32_t id,int level,double cycle,double bank){
    if(type<0||type>=Count||level<0||level>3||!std::isfinite(cycle+bank))return false;
    Placement frame{{},{1,0,0},{0,1,0},{0,0,1}};
    render(dst,type,id,level,cycle*M_PI*2.,roll(frame,bank));
    return true;
}
