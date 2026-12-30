#pragma once
#include "PlacesGeometry.hpp"
#include "PlacesPeople.hpp"
#include <array>
#include <cstdint>

namespace activity::places::equipment {

// The equipment's own construction frame is x-right, y-forward, z-up.
// An exhibit and a working machine use the same full-size parts.
enum Model:uint8_t {
    MiniExcavator, CrawlerExcavator, LongReach, LoadingShovel, WheeledExcavator,
    TrackedDozer, WheelLoader, ArticulatedDumper, RigidHaulTruck, MotorGrader,
    SingleDrum, TandemRoller, CompactForklift, RoughTerrainForklift, Telehandler,
    MobileCrane, CrawlerCrane, CrawlerDrill, MobileCrusher, RadialConveyor,
    ScrapHandler, YardTractor, SkidSteer, TrackedCarrier, Backhoe, machineCount
};
struct ModelInfo {
    const char* id;
    const char* label;
    float width,length,height,reach;
};
inline constexpr ModelInfo models[machineCount]={
    {"mini-excavator","Compact mini excavator",1.54f,4.7f,3.8f,3.6f},
    {"crawler-excavator","Tracked loading excavator",3.17f,8.7f,5.7f,6.4f},
    {"long-reach","Long-reach excavator",3.49f,13.4f,7.8f,10.7f},
    {"loading-shovel","Face-loading shovel",4.67f,11.8f,7.6f,8.9f},
    {"wheeled-excavator","Wheeled excavator",2.65f,7.6f,5.8f,5.9f},
    {"tracked-dozer","Tracked dozer with ripper",4.10f,7.3f,3.9f,4.4f},
    {"wheel-loader","Articulated wheel loader",3.26f,8.7f,5.6f,5.2f},
    {"articulated-dumper","Six-wheel articulated dumper",3.47f,10.1f,6.4f,5.8f},
    {"rigid-haul-truck","Rigid quarry haul truck",4.87f,12.1f,8.9f,6.7f},
    {"motor-grader","Tandem-bogie motor grader",3.36f,9.4f,3.6f,5.4f},
    {"single-drum","Vibratory site compactor",2.49f,5.0f,3.3f,3.1f},
    {"tandem-roller","Tandem asphalt roller",1.97f,4.2f,3.0f,2.5f},
    {"compact-forklift","Counterbalanced warehouse forklift",1.23f,3.8f,3.9f,2.5f},
    {"rough-forklift","Rough-terrain yard forklift",1.95f,4.7f,4.5f,3.1f},
    {"telehandler","Telescopic materials handler",2.57f,7.4f,7.8f,6.5f},
    {"mobile-crane","Four-axle mobile crane",5.77f,11.6f,16.1f,7.5f},
    {"crawler-crane","Lattice-boom crawler crane",5.8f,10.5f,17.8f,8.0f},
    {"crawler-drill","Crawler rock drill",2.65f,5.4f,8.1f,3.7f},
    {"mobile-crusher","Mobile jaw crusher and screen",3.44f,10.7f,5.0f,6.9f},
    {"radial-conveyor","Radial stockpile conveyor",3.85f,14.6f,6.9f,8.2f},
    {"scrap-handler","High-cab wheeled scrap handler",3.36f,9.2f,7.0f,7.0f},
    {"yard-tractor","Terminal yard tractor",2.84f,5.1f,3.48f,3.2f},
    {"skid-steer","Skid-steer loader",1.91f,3.92f,3.55f,2.62f},
    {"tracked-carrier","Tracked site carrier",1.72f,3.26f,2.83f,2.15f},
    {"backhoe","Loader with rear backhoe",2.58f,7.95f,4.8f,5.3f}
};
struct Motion {
    double phase=0.;       // one repeat of an articulated work action
    double travel=0.;      // metres signed across the terrain
    double steering=0.;    // carrier, front axle or steering joint turn
    double load=.6;        // bucket or body fill, 0..1
    double tipping=-1.;    // directed dump lift, or automatic work motion
    bool staffed=false;
};
enum Stock:uint8_t { Mixed, Limestone, Granite, Slate, Sand, Salt, Potash, Scrap, Timber, Pallets };
inline Colour blend(Colour a,Colour b,double u){
    return {float(tween(u,a.x,b.x)),float(tween(u,a.y,b.y)),float(tween(u,a.z,b.z))};
}
inline Colour cargo(Stock p,uint32_t key){
    constexpr Colour paint[]={
        {132,124,106},{174,164,143},{139,132,125},{90,95,108},{174,151,113},
        {219,218,202},{155,122,104},{109,103,90},{138,115,80},{180,169,144}
    };
    return tone(paint[p],.91+.16*unit(key+313u));
}
struct Finish {
    Colour body,guard,stripe,frame,steel,rubber,glass,soot,dust;
    double wear;
};
inline Finish finish(Model model,uint32_t seed,Stock stock){
    // Eight plausible unbranded fleet schemes with independent use
    // marks. The same seed gives the same panels in every view.
    constexpr Colour bodies[]={{198,144,49},{219,161,47},{202,110,47},{171,95,59},
        {188,172,122},{207,194,162},{146,141,82},{102,135,103},{133,144,153},{179,74,49}};
    int id=int((seed^(seed>>9))%std::size(bodies));
    if((model==MiniExcavator||model==Telehandler||model==CompactForklift||model==SkidSteer)&&seed%3u==0)
       id=(seed&1u)?7:9;
    const double old=.12+.71*unit(seed+571u);
    const Colour dust=cargo(stock,seed);
    const Colour body=blend(bodies[id],dust,old*.22);
    const Colour guard=blend(body,{65,69,62},.51);
    const Colour stripe=blend({233,216,176},{212,161,83},old*.72);
    const Colour frame=blend({64,67,61},dust,old*.21);
    const Colour steel=blend({137,143,138},dust,old*.24);
    const Colour rubber=blend({46,49,45},dust,old*.19);
    const Colour glass=blend({62,87,93},{86,106,105},unit(seed+1161u)*.40);
    return {body,guard,stripe,frame,steel,rubber,glass,{64,58,49},dust,old};
}

inline Shape at(Shape& a,V offset,double yaw=0.,double pitch=0.,double bank=0.){
    const Frame local{offset,yaw,pitch,bank};
    Frame world{a.at(offset)};
    world.r=a.basis.rotate(local.r);world.f=a.basis.rotate(local.f);world.u=a.basis.rotate(local.u);
    Shape b{a.m,world,a.sun};
    b.enamel=a.enamel;
    return b;
}
inline void roundBox(Shape& a,V lo,V hi,double bevel,Colour dye,int lod,bool bottom=true){
    const double r=std::clamp(bevel,0.,.47*std::min(hi.x-lo.x,hi.y-lo.y));
    if(!lod||r<.015){a.box(lo,hi,dye,bottom);return;}
    const V ring[]={
       {lo.x+r,lo.y,lo.z},{hi.x-r,lo.y,lo.z},{hi.x,lo.y+r,lo.z},{hi.x,hi.y-r,lo.z},
       {hi.x-r,hi.y,lo.z},{lo.x+r,hi.y,lo.z},{lo.x,hi.y-r,lo.z},{lo.x,lo.y+r,lo.z}
    };
    const V up{0,0,hi.z-lo.z},centre=(lo+hi)*.5;
    const double corner=std::min(r*.5,(hi.z-lo.z)*.22);
    const V c{centre.x,centre.y,hi.z};
    for(int i=0;i<8;++i){
        const auto p=ring[i],q=ring[(i+1)&7];
        const auto u=p+up-vertical*corner,v=q+up-vertical*corner;
        const auto taper=[&](V k){
            const V inward{centre.x-k.x,centre.y-k.y,0.};
            return k+inward.unit()*(corner*.81)+vertical*corner;
        };
        const V endA=taper(u),endB=taper(v);
        a.face(p,q,v,u,dye,(p+q)*.5-c);
        a.face(u,v,endB,endA,tone(dye,1.04),(p+q)*.5-c+vertical);
        a.tri(endA,endB,c,dye,vertical);
        if(bottom)a.tri(q,p,V{centre.x,centre.y,lo.z},tone(dye,.86),vertical*(-1.));
    }
}
inline void plate(Shape& a,V p,V x,V y,Colour c){
    a.face(p-x-y,p+x-y,p+x+y,p-x+y,c,x.cross(y));
}
inline void louvers(Shape& a,V p,V axis,V up,V normal,const Finish& f,int count,double width,double depth){
    // Radiator recess, each stamped slot, then the rubbed lower lip.
    plate(a,p,axis*(.56*width),up*(.56*depth),tone(f.guard,.82));
    for(int j=0;j<count;++j){
        const double t=(j+.5)/count-.5;
        const V q=p+up*(t*depth)+normal*.008;
        plate(a,q,axis*(width*.42),up*(depth*.25/count),tone(f.soot,.75+.13*j/count));
        plate(a,q-up*(depth*.31/count),axis*(width*.42),up*(depth*.049/count),tone(f.steel,.71));
    }
}
inline void plateBolts(Shape& a,V p,V axis,V up,V out,double width,double depth,int lod){
    if(lod!=2)return;
    for(double x:{-1.,1.})for(double y:{-1.,1.}){
        const V c=p+axis*(x*width)+up*(y*depth)-out*.008;
        a.beam(c,c+out*.026,.027,.023,{125,132,126},6,true);
    }
}
inline void wearPanel(Shape& a,V o,V along,V up,V normal,const Finish& f,uint32_t key,int lod,double extent,double h){
    if(lod<2)return;
    for(int k=0;k<9;++k){
        const auto seed=key+uint32_t(k)*2951u;
        const double x=unit(seed+31u)*2.-1.,z=unit(seed+97u)*2.-1.;
        if(z>.26&&unit(seed+12u)>.35)continue;
        const double size=.008+.028*unit(seed+99u)*f.wear;
        const V p=o+along*(extent*.43*x)+up*(h*.42*z)+normal*.010;
        const V u=along*(size*(.6+unit(seed+592u))),v=up*(size*.36);
        plate(a,p,u,v,blend(f.body,f.soot,.16+f.wear*.29));
        if(k%4==1)
            plate(a,p+up*(-.06),u*.29,up*(.052*unit(seed+79u)),blend(f.body,f.dust,.28+.2*f.wear));
    }
}
inline void pin(Shape& a,V p,double radius,double span,const Finish& f,int lod){
    const V side{span*.5,0,0};
    if(!lod){a.beam(p-side,p+side,radius,radius,f.frame,4,true);return;}
    a.beam(p-side,p+side,radius,radius,f.frame,lod>1?10:5,true);
    if(lod){
        for(double sign:{-1.,1.}){
            const V q=p+side*sign;
            a.beam(q,q+V{sign*.026,0,0},radius*.65,radius*.65,f.steel,lod>1?8:4,true);
        }
    }
}
inline void cylinder(Shape& a,V base,V tip,double radius,const Finish& f,int lod){
    const auto shaft=tip-base;
    if(shaft.length()<.20)return;
    const auto axis=shaft.unit();
    const auto caseEnd=base+shaft*.57;
    if(!lod){a.beam(base,tip,radius,radius*.676,f.guard,4);return;}
    const int segments=lod>1?10:6;
    a.beam(base,caseEnd,radius,radius*.97,f.frame,segments,true);
    a.beam(caseEnd-axis*.105,caseEnd+axis*.034,radius*1.09,radius*1.09,f.guard,segments,true);
    a.beam(caseEnd,tip,radius*.47,radius*.47,lod?Colour{166,174,174}:f.steel,segments,true);
    if(lod){
        a.beam(base+axis*.067,base+axis*.141,radius*1.13,radius*1.09,f.steel,segments);
        a.beam(tip-axis*.069,tip,radius*.66,radius*.72,f.steel,segments,true);
    }
}
template<size_t N>
inline void hose(Shape& a,const V (&line)[N],double radius,Colour dye,int lod){
    if(!lod)return;
    for(size_t i=1;i<N;++i)if((line[i]-line[i-1]).length()>.012)
        a.beam(line[i-1],line[i],radius,radius,dye,lod>1?5:4);
}
inline void arm(Shape& a,V from,V to,double root,double end,double thickness,Colour dye,int lod){
    const V y=(to-from).unit();
    const V guess=std::abs(y.x)>.81?V{0.,1.,0.}:V{1.,0.,0.};
    const V x=(guess-y*guess.dot(y)).unit(),z=x.cross(y)*thickness;
    std::array<V,6> start{},finish{};
    constexpr double side[]={-1.,-.69,.69,1.,.67,-.67};
    constexpr double up[]={-.53,-1.,-1.,-.53,1.,1.};
    for(int j=0;j<6;++j){
        start[j]=from+x*(root*side[j])+z*up[j];
        finish[j]=to+x*(end*side[j])+z*(up[j]*.68);
    }
    for(int j=0;j<6;++j){
        const int k=(j+1)%6;
        a.face(start[j],start[k],finish[k],finish[j],tone(dye,j>=3?.99:.88),
               (start[j]+start[k])*.5-from);
    }
    if(lod==2){
        auto p=from+y*.20+x*(root*.92),q=to-y*.11+x*(end*.91);
        a.beam(p+z*.48,q+z*.32,.026,.021,tone(dye,.78),4);
    }
}

inline void beacon(Shape& a,V p,const Motion& m,int lod){
    const double shimmer=.90+.23*std::sin(2.*pi*std::remainder(m.phase*5.,1.));
    if(lod){
        a.beam(p,p+vertical*.042,.085,.084,{61,64,59},8,true);
        a.beam(p+vertical*.038,p+vertical*.154,.081,.066,tone({242,150,43},shimmer),8,true);
        a.beam(p+vertical*.154,p+vertical*.167,.066,.052,{229,161,53},8,true);
    }
}
inline void machineDriver(Shape& a,V seat,uint32_t seed,const Motion& motion,int lod){
    if(!motion.staffed||lod<1)return;
    Kit workwear{{177,141,59},{210,212,189},{77,85,81},{65,67,62},
                 true,true,false,false,CasualLayer,FixedSize,.91f,.99f};
    workwear.trim=seed&1u?Colour{189,171,112}:Colour{164,176,151};
    Shape driver=at(a,seat-vertical*.43);
    personFigure(driver,workwear,{CabDrive,motion.phase},motion.phase*1.17,seed,lod-1,[](V){return 0.;});
}
inline void lamps(Shape& a,V p,V axis,V up,V outward,double width,double height,int lod,bool red=false){
    if(!lod)return;
    plate(a,p,axis*(width*.56),up*(height*.55),{61,64,59});
    plate(a,p+outward*.013,axis*(width*.46),up*(height*.42),
          red?Colour{179,56,44}:Colour{230,224,186});
    if(lod>1)
        plate(a,p+outward*.017+up*(height*.23),axis*(width*.40),up*(height*.082),
              red?Colour{219,95,69}:Colour{243,238,215});
}
#include "PlacesPower.hpp"
#include "PlacesCab.hpp"
#include "PlacesTyres.hpp"

struct BeltPoint {V radial{},tangent{};double y=0.,z=0.;};
inline BeltPoint beltPoint(double u,double half,double radius){
    // Start on the ground-run at the rear contact. The two straight
    // lengths and two sprocket arcs share one continuous distance.
    u=cycle(u,4.*half+2.*pi*radius);
    const double floor=radius+.027;
    if(u<2.*half)
        return {{0,0,-1},{0,1,0},u-half,.027};
    u-=2.*half;
    if(u<pi*radius){
        double p=u/radius;
        const V r{0.,std::sin(p),-std::cos(p)},t{0.,std::cos(p),std::sin(p)};
        return {r,t,half+r.y*radius,floor+r.z*radius};
    }
    u-=pi*radius;
    if(u<2.*half)return {{0,0,1},{0,-1,0},half-u,floor+radius};
    u-=2.*half;
    const double p=u/radius;
    const V r{0.,-std::sin(p),std::cos(p)},t{0.,-std::cos(p),-std::sin(p)};
    return {r,t,-half+r.y*radius,floor+r.z*radius};
}
inline void tracks(Shape& a,double centre,double length,double width,double radius,double travelled,
                   const Finish& f,int lod,int rollers=6){
    const double half=std::max(.41,.5*length-radius),circ=4.*half+2.*pi*radius;
    const int steps=lod>1?42:lod?24:14;
    for(double side:{-1.,1.}){
        const double c=centre*side;
        const V across{width*.5,0,0};
        auto y0=beltPoint(0.,half,radius);
        V last{c,y0.y,y0.z};
        for(int i=1;i<=steps;++i){
            auto stack=beltPoint(circ*i/steps,half,radius);
            V q{c,stack.y,stack.z};
            a.face(last-across,last+across,q+across,q-across,f.frame,stack.radial);
            last=q;
        }
        roundBox(a,{c-width*.32,-half,.28*radius},{c+width*.32,half,radius*1.75},.046,
                 tone(f.frame,.79),lod,false);
        for(double y:{-half,half}){
            const V centreWheel{c,y,radius+.027};
            a.beam(centreWheel-across*.88,centreWheel+across*.88,radius*.921,radius*.921,f.guard,lod?12:8,true);
            if(lod){
                auto face=centreWheel+across*side*.914;
                double r=radius*(y<0.?.68:.542);
                a.beam(face-across*(side*.201),face+across*(side*.056),r,r,tone(f.frame,.633),lod==2?12:7,true);
                if(lod==2){
                    V q=face+across*(side*.06);
                    a.beam(q,q+across*(side*.13),radius*.439,radius*.387,tone(f.steel,.781),10,true);
                    for(int j=0;j<8;++j){
                        double u=travelled/radius+j*pi*.25;
                        V bolt=q+V{0.,.284*radius*std::sin(u),.284*radius*std::cos(u)}+across*(side*.13);
                        a.beam(bolt,bolt+across*(side*.062),.041*radius,.039*radius,f.frame,4,true);
                    }
                }
            }
        }
        if(lod){
            // The side rail sits in front of the lower rollers and covers their tops.
            V left{c+side*width*.25,-half,.467*radius+.031};
            V right=left+V{0.,2.*half,0.};
            V shift{side*width*.211,0.,0.};
            V up=vertical*(.922*radius);
            a.face(left+shift,right+shift,right+shift+up,left+shift+up,tone(f.guard,.819),{side,0,0});
            a.face(left+shift+up,right+shift+up,right+up,left+up,f.guard,vertical);
            a.beam(left+shift+up,right+shift+up,.041,.038,f.frame,4);
            for(int j=0;j<rollers;++j){
                const double y=half*((j+.5)*2./rollers-1.);
                const V q{c,y,.53*radius+.039};
                a.beam(q-across*.94,q+across*.94,radius*.529,radius*.517,tone(f.frame,.601),lod>1?9:4,true);
                V tip=q+across*side;
                if(lod==2)a.beam(tip,tip+V{side*.019,0,0},radius*.193,radius*.193,tone(f.steel,.791),6,true);
            }
        }
        const int shoes=lod>1?std::clamp(int(circ/.25),22,46):lod?std::clamp(int(circ/.45),12,28):0;
        for(int j=0;j<shoes;++j){
            const auto k=beltPoint(circ*j/shoes+travelled,half,radius);
            V p=V{c,k.y,k.z}+k.radial*.011;
            const auto u=across*1.052,v=k.tangent*(circ*.432/shoes);
            // A tangent at a sprocket can extend below the track plane.
            // Let the end of the shoe settle on the straight run.
            p.z=std::max(p.z,std::abs(v.z)+.002);
            const Colour foot=blend(f.frame,f.dust,.16+.24*f.wear+(j%3)*.027);
            a.face(p-u-v,p+u-v,p+u+v,p-u+v,foot,k.radial);
            if(lod==2){
                a.face(p+u*side-v,p+u*side+v,p+u*side+v-k.radial*.045,p+u*side-v-k.radial*.045,
                       tone(foot,.681),{side,0.,0.});
                const V ridge=p+k.radial*.014+k.tangent*.021;
                a.face(ridge-u-v*.22,ridge+u-v*.22,ridge+u+v*.18,ridge-u+v*.18,
                       tone(foot,.83),k.radial);
            }
        }
    }
}
inline void rails(Shape& a,V begin,V end,double height,Colour pipe,int lod){
    if(!lod)return;
    const auto top=vertical*height;
    a.beam(begin+top,end+top,.020,.020,pipe,5);
    if(lod>1)a.beam(begin+top*.56,end+top*.56,.014,.014,pipe,4);
    const int n=std::clamp(int((end-begin).length()/.55)+1,2,10);
    for(int i=0;i<n;++i){
        const auto q=begin+(end-begin)*(double(i)/(n-1.));
        a.beam(q,q+top,.018,.018,pipe,4);
    }
}
inline void loadRubble(Shape& a,V at,double w,double l,double h,const Finish& f,uint32_t seed,int lod){
    const int edge=lod>1?13:lod?8:5;
    auto here=[&](int k,double shrink,double z){
        const double theta=k*2.*pi/edge;
        const double r=.93+.14*unit(seed+uint32_t(k%edge)*591u);
        return at+V{w*std::sin(theta)*r*shrink,l*std::cos(theta)*r*shrink,z};
    };
    V summit=at+V{w*.15,-l*.07,h};
    for(int j=0;j<edge;++j){
        const V p=here(j,1.,0.),q=here(j+1,1.,0.);
        auto ring=[&](int i){return here(i,.641,h*(.572+.116*unit(seed+uint32_t(i%edge)*719u)));};
        const V r=ring(j+1),s=ring(j);
        const auto dye=tone(f.dust,.90+.19*unit(seed+uint32_t(j)*761u));
        a.face(p,q,r,s,dye,vertical);
        a.tri(s,r,summit,tone(dye,.99),vertical);
    }
    if(lod>1)for(int i=0;i<7;++i){
        const auto k=seed+uint32_t(i)*78101u;
        // Sink the base of each piece into the curved fill so it remains
        // attached while the trailer is tipping.
        double dx=(unit(k+88u)-.5)*.919,dy=(unit(k+56u)-.5)*.941;
        const V o=at+V{w*dx,l*dy,h*(.969-.707*std::hypot(dx-.15,dy+.07))};
        const double r=std::min(.211*h,.043+w*.14*unit(k+96u));
        V top=o+V{.077*r,-.158*r,r*.72};
        auto corner=[&](int j){return o+V{r*std::cos(1.57079632679*j),r*std::sin(1.57079632679*j),-.191*h};};
        for(int j=0;j<4;++j)
            a.tri(corner(j),corner(j+1),top,tone(f.dust,.819+.26*unit(k+573u+j)),vertical);
    }
}
} // namespace activity::places::equipment
