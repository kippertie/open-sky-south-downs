#pragma once
#include "AirModels.hpp"
#include <array>

// Civil aircraft in statistical traffic. Axes are right, nose and up.
// All sizes below are in metres. No external models, airline markings,
// live aircraft identities or registrations are used.
namespace airside::commercial {

enum Family { Regional, LongRegional, Single, Stretched, Twin, SweptTwin, Families };
struct Plan {
    double length,span,width,depth,height,datum; // datum is the body centre above the runway
    double nose,cabinAft;                       // blending lengths ahead of and behind the cabin
    double engine,intake,engineZ,radius;        // engine centreline, station, height and outer radius
    double track,main,noseLeg;                  // gear track and stations aft of the nose
    double tailWidth,tailStation;
    double wingRoot,tipHeight;
};
// Overall dimensions constrain the outlines. Stations and taper are
// fitted approximations. Body stretches retain the same cross-section,
// windscreen, airfoil, seat pitch and engine size.
inline constexpr Plan plans[]={
    {27.166,27.05,2.865,2.82,7.65,2.148, 3.74,7.71,4.05,4.311,1.029,.618, 4.10,12.94,2.17,7.31,1.038,1.229,1.56},
    {32.830,28.42,2.690,2.77,8.36,2.183, 4.48,8.00,4.88,4.380,.936,.641, 9.76,15.84,3.36,9.06,1.779,1.267,1.36},
    {37.570,35.80,3.950,4.12,11.76,3.598,5.74,9.07,5.75,6.132,-1.648,1.259,7.59,17.79,5.07,12.45,2.06,-1.032,2.85},
    {44.510,35.80,3.950,4.12,11.76,3.598,5.74,9.07,5.75,6.072,-1.648,1.259,7.59,22.05,5.07,12.45,2.06,-1.032,2.85},
    {63.660,64.00,5.640,5.62,16.79,5.24,8.03,14.93,9.37,10.77,-2.563,1.909,10.68,32.05,6.67,19.4,3.49,-1.511,3.94},
    {66.800,64.75,5.960,6.02,17.05,5.401,8.81,15.86,10.21,10.96,-2.625,1.961,10.60,33.61,6.78,19.07,3.65,-1.626,4.36}
};
inline constexpr bool prop(Family f){return f<=LongRegional;}
inline constexpr bool wide(Family f){return f>=Twin;}
inline constexpr double propRadius(Family f){return f==Regional?1.965:2.055;}
inline constexpr Family choose(bool turbo,bool heavy,uint32_t serial){
    if(turbo)return serial%5<3?Regional:LongRegional;
    if(heavy)return serial%5<2?Twin:SweptTwin;
    return serial%10<7?Single:Stretched;
}
constexpr Paint pearl{225,230,232},mist{191,199,204},aluminium{161,171,174},white{234,235,230};
constexpr Paint shadow{62,72,79},inlet{34,43,49},chrome{181,192,197},seal{42,52,60},pane{50,71,87};
constexpr Paint edge{161,165,163},graphite{65,68,71},crewGlass{37,56,73},visor{31,42,51};
inline Paint mix(Paint a,Paint b,double t){return {float(a.x+(b.x-a.x)*t),float(a.y+(b.y-a.y)*t),float(a.z+(b.z-a.z)*t)};}
inline double smooth(double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);}
struct Setting {
    Family kind;
    double gear,flap,age;
    uint32_t key;
};
inline Setting setting(Family kind,bool approach,bool departing,double toRunway,double fromRunway,double t,uint32_t seed){
    double gear=0.,flap=0.;
    if(approach){
        gear=smooth((11640.-toRunway)/809.);
        flap=.39*smooth((18400.-toRunway)/3200.)+.61*smooth((9060.-toRunway)/2411.);
    }else if(departing){
        gear=smooth((1130.-fromRunway)/727.);
        flap=.43*smooth((5880.-fromRunway)/3220.);
    }
    return {kind,gear,flap,t,seed};
}

struct Geometry {
    using S=Shape::Section;
    Shape a;
    Setting f;
    Plan d;
    int level;
    bool turboprop,large,colourBelly,mask;
    double front,tail,r,h,cabinFront,cabinBack,roof;
    Paint accent,belly,paint,aux;
    std::array<S,16> stations{};
    Geometry(Shape shape,Setting cfg,int detail,Paint shade):a(shape),f(cfg),d(plans[cfg.kind]),level(detail),
        turboprop(prop(f.kind)),large(wide(f.kind)),colourBelly((cfg.key>>13)%5==1),mask(f.kind==SweptTwin),
        front(d.length*.5),tail(-front),r(d.width*.5),h(d.depth*.5),
        cabinFront(front-d.nose),cabinBack(tail+d.cabinAft),roof(d.height-d.datum),
        accent(shade),belly(colourBelly?mix(shade,ink,.211):mist),
        paint((cfg.key&256)?pearl:white),aux(mix(shade,pearl,.41)){}
    // A section is located by distance back from the radome, not by
    // percentage of the body. The windshield can keep its slope on a
    // stretched aircraft. The lifted tail cone leaves rotation clearance.
    void prepare(){
        double b=turboprop?.387:large?.298:.285;
        double u=f.kind==LongRegional?.103:mask?.027:0.;
        auto aft=[&](double t,double k,double w,double height){return S{tail+d.cabinAft*t,k*h,w*r,height*h};};
        auto fore=[&](double t,double k,double w,double height){return S{front-d.nose*t,k*h,w*r,height*h};};
        stations={aft(0.,.674,.0,.0),aft(.027,.679,.116,.104),aft(.176,.642,.248,.221),
                  aft(.351,.503,.474,.436),aft(.58,.235,.823,.748),aft(.788,.057,.954,.932),
                  S{cabinBack,0,r,h},S{cabinFront,0,r,h},
                  fore(.795,-.009,.991,.989),fore(.621,-.037,.962,.946),
                  fore(.475,-.144,.898,.804),fore(.339,-.237,.803,.647),
                  fore(.221,-b+.017,.719-u*.44,.549-u*.381),
                  fore(.103,-b-.022,.536-u*.62,.419-u*.58),
                  fore(.032,-b-.041,.311-u*.39,.248-u*.35),fore(0.,-b-.053,0.,0.)};
        if(f.kind==LongRegional)stations[11].z-=.091;
    }
    S section(double y)const{
        int i=0;
        while(i<14&&stations[i+1].y<y)i++;
        auto p=stations[i],q=stations[i+1];
        double k=std::clamp((y-p.y)/(q.y-p.y),0.,1.);
        return {y,p.z+k*(q.z-p.z),p.rx+k*(q.rx-p.rx),p.rz+k*(q.rz-p.rz)};
    }
    V surface(double side,double y,double z,double clearance)const{
        S q=section(y);
        double v=std::clamp((z-q.z)/std::max(.0001,q.rz),-.999,.999);
        return V{side*(clearance+q.rx*std::sqrt(1.-v*v)),y,z};
    }
    // Rounded-corner glazing in the cabin, mostly within the parallel
    // part of the body. Three curved strips also follow the lower door.
    void panel(double side,double y,double z,double hw,double hh,double radius,double clear,Paint c){
        auto point=[&](double p,double q){return surface(side,y+p,z+q,clear);};
        auto strip=[&](double z1,double z2,double x1,double x2){
            a.face(point(-x1,z1),point(x1,z1),point(x2,z2),point(-x2,z2),c,{side,0.,0.});
        };
        if(!radius||level<2){strip(-hh,hh,hw,hw);return;}
        strip(-hh,-hh+radius,hw-radius,hw);
        if(hh>.477){
            for(int i=0;i<5;i++){
                double step=(hh-radius)*.4;
                strip(-hh+radius+i*step,-hh+radius+(i+1)*step,hw,hw);
            }
        }else strip(-hh+radius,hh-radius,hw,hw);
        strip(hh-radius,hh,hw,hw-radius);
    }
    // Wrap each half of the windshield from the centre post into the
    // side. Intermediate rows follow the actual elliptical stations.
    void flightDeck(double side){
        auto q=[&](double t,double ratio,double offset){
            double y=front-d.nose*t;
            S s=section(y);
            return V{side*(s.rx+offset)*std::sin(ratio),y,s.z+(s.rz+offset)*std::cos(ratio)};
        };
        auto panel=[&](double x,double y,double a0,double a1,double b0,double b1,Paint tone,double offset){
            int n=level==2?(y-x>.911?17:5):y-x>.911?9:3;
            int rows=level==2?(y-x>.911?6:3):2;
            auto at=[&](double k,double t){
                double fore=a0+(b0-a0)*k;
                double back=a1+(b1-a1)*k;
                return q(fore+(back-fore)*t,x+(y-x)*k,offset);
            };
            for(int i=0;i<n;++i)for(int j=0;j<rows;++j){
                double a0=double(i)/n,b0=double(i+1)/n,x0=double(j)/rows,x1=double(j+1)/rows;
                a.face(at(a0,x0),at(b0,x0),at(b0,x1),at(a0,x1),tone,{side,.55,1.});
            }
        };
        double rise=turboprop?.022:0.;
        if(mask)panel(.0,1.366,.318,.521,.441,.707,visor,.026);
        // Six distinct panes. The bottom edge moves aft on the side
        // windows to meet the upright front door post.
        panel(.021,.591,.342+rise,.478+rise,.362+rise,.527+rise,crewGlass,.051);
        panel(.615,.986,.371+rise,.538+rise,.408+rise,.579+rise,pane,.053);
        panel(1.014,1.251,.418+rise,.594+rise,.493+rise,.679+rise,crewGlass,.056);
    }
    void cabin(double side){
        double sill=large?.419:turboprop?.207:.248;
        double forward=cabinFront+(turboprop?.296:.524);
        double rear=cabinBack-(turboprop?.468:.688);
        std::array<double,4> doors={forward,rear,0.,0.};
        int exits=2;
        if(large||f.kind==Stretched){
            doors[2]=cabinFront-(large?9.7:7.08);
            doors[3]=cabinBack+(large?9.37:6.534);exits=4;
        }else if(f.kind==Single){
            doors[2]=2.348;doors[3]=1.411;exits=4;
        }else if(f.kind==Regional&&side<0.){
            doors[0]-=1.367;
        }
        bool close=level==2;
        for(int i=0;i<exits;i++){
            double y=doors[i];
            bool hatch=i>=2&&f.kind==Single;
            double width=hatch?.303:large?.493:turboprop?.346:.411;
            double base=hatch?sill-.31:turboprop?-.649:large?-.912:-.894;
            double top=hatch?sill+.58:large?1.241:turboprop?.983:1.047;
            double z=(base+top)*.5,hh=(top-base)*.5;
            if(!close){panel(side,y,sill,width,.214,0.,.013,mist);continue;}
            panel(side,y,z,width,hh,.122,.024,aluminium);
            panel(side,y,z,width-.034,hh-.036,.09,.037,paint);
            panel(side,y,sill+.072,.091,.097,.036,.05,seal);
            if(!hatch){
                panel(side,y+.049,sill-.342,.087,.016,0.,.055,shadow);
                panel(side,y,base+.081,width-.064,.022,0.,.062,chrome);
            }
        }
        double pitch=large?.828:turboprop?.766:.786;
        int count=int((forward-rear-.312)/pitch);
        for(int i=0;i<count;i++){
            double y=forward-.893-i*pitch;
            bool skip=false;
            for(int k=0;k<exits;++k)
                if(std::abs(doors[k]-y)<(large?.737:.664))skip=true;
            if(skip)continue;
            double dh=large?.211:turboprop?.174:.178;
            double dw=large?.149:turboprop?.13:.123;
            panel(side,y,sill,dw,dh,close?.083:0.,.019,ink);
            if(close&&i%4)panel(side,y,sill+.011,dw*.906,dh*.771,.071,.026,pane);
        }
        if(!close)return;
        // A narrow belt line sits below the windows and leaves the
        // leading edges of the pressure doors visible.
        if((f.key&7)==3||turboprop)
            panel(side,(cabinFront+cabinBack)*.5,sill-.34,(cabinFront-cabinBack)*.5,.047,0.,.045,accent);
        if(side>0.&&!turboprop)for(double y:{cabinFront-2.659,cabinBack+1.923}){
            double z=large?-1.516:-1.227;
            panel(side,y,z,large?1.231:.734,large?.581:.401,.12,.033,aluminium);
            panel(side,y,z,large?1.207:.717,large?.555:.374,.107,.046,colourBelly?belly:mist);
        }
    }
    void fuselage(){
        int n=level==2?24:level==1?12:8;
        int previous=0;
        for(int k=1;k<16;k++){
            if(level==0&&(k==1||k==3||k==5||k==8||k==10||k==12||k==14))continue;
            a.loft(stations[previous],stations[k],n,[&](double z,double x){
                if(level==0&&k==11&&z>.174&&z<.927)return crewGlass;
                if(k<=3&&((f.key>>10)&1)&&z>-.391)return accent;
                return z<-.517?belly:paint;
            },previous?&stations[previous-1]:nullptr,k==15?nullptr:&stations[k+1]);
            previous=k;
        }
        if(!level)return;
        for(double s:{-1.,1.}){
            flightDeck(s);cabin(s);
            if(level==2&&turboprop){
                V p=surface(s,cabinBack-1.341,.091,.034);
                a.beam(p,p+V{.048*s,0.,0.},.08,.056,chrome,6,true);
            }
        }
        if(level==2){
            for(double y:{cabinFront-2.44,cabinBack+1.78}){
                a.tri({0.,y,h-.025},{0.,y-.116,h+.221},{0.,y-.419,h-.051},aluminium,{1,0,0});
            }
            if(!turboprop){
                V p{0.,-1.738,h-.047};
                a.beam(p+V{0,-.626,0},p+V{0,.537,0},.247,.288,paint,8,true);
                a.beam(p+V{0,.537,0},p+V{0,.892,0},.288,.051,paint,8);
            }
        }
    }
    struct Rib {double x,y,z,chord,depth;};
    Rib wingAt(int i)const{
        // Measured in the wing's own frame, so lengthening a passenger
        // cabin moves the whole wing box, including its undercarriage.
        double x=d.span*.5,z=d.wingRoot,back=front-d.main;
        if(turboprop){
            bool dash=f.kind==LongRegional;
            double y=dash?2.993:2.397;
            Rib part[]={
                {.0,y,z,dash?3.362:3.113,.46},
                {d.engine,y-.088,z+.027,dash?3.142:2.987,.422},
                {x*.59,y-.181,z+.04,2.376,.309},
                {x*.882,y-.411,z+.084,1.574,.199},
                {x*.981,y-.492,z+.114,1.246,.147},
                {x,y-.597,z+.112,.93,.093}
            };
            return part[i];
        }
        if(!large){
            double y=back+6.313;
            Rib part[]={
                {0.,y,z,8.138,1.028},
                {d.engine,y-3.133,z+.397,4.761,.609},
                {x*.681,y-6.773,z+1.003,2.831,.309},
                {x*.953,y-9.691,z+1.548,1.589,.139},
                {x*.972,y-9.986,z+1.809,1.371,.093},
                {x,y-11.363,z+d.tipHeight+.682,.579,.035}
            };
            return part[i];
        }
        double y=back+10.157;
        Rib part[]={
            {.0,y,z,15.459,1.93},
            {d.engine,y-5.897,z+.62,9.489,1.126},
            {x*.68,y-13.379,z+1.592,5.371,.587},
            {x*.882,y-17.571,z+2.526,3.406,.347},
            {x*.969,y-19.916,z+(mask?3.479:3.188),2.472,.204},
            {x,y-(mask?22.182:21.694),z+d.tipHeight+.992,1.207,.098}
        };
        return part[i];
    }
    V wingTip(double side)const{
        auto q=wingAt(turboprop?5:4);
        return {q.x*side,q.y-.091*q.chord,q.z};
    }
    void wing(double side){
        auto at=[&](Rib b,double x,double dz){
            // The flap hinge is on the rear spar. Translate and rotate
            // just the inboard trailing edge, keeping the aileron clean.
            double k=std::clamp((d.span*.418-b.x)/(.078*d.span),0.,1.);
            double a0=k*f.flap*(turboprop?.529:.582);
            double aft=std::max(0.,x-.728)*b.chord;
            double drop=aft*std::sin(a0);
            return V{b.x*side,b.y-x*b.chord-.072*k*f.flap*aft,
                     b.z+dz*b.depth-drop+.03*b.chord*(.263-x)};
        };
        struct Row {double x,h;};
        const Row detail[]={{.0,0.},{.032,.331},{.216,.649},{.427,.593},{.728,.352},
                            {1.,.013},{.728,-.103},{.35,-.311},{.074,-.241},{.0,0.}};
        const Row middle[]={{0.,0.},{.289,.622},{.728,.293},{1.,.008},{.344,-.311},{0.,0.}};
        const Row far[]={{0.,0.},{.32,.52},{1.,0.},{0.,0.}};
        const Row* rows=level==2?detail:level?middle:far;
        int n=level==2?9:level?5:3;
        int last=0;
        for(int i=1;i<6;++i){
            if(!level&&(i==2||i==4))continue;
            Rib inner=wingAt(last),outer=wingAt(i);
            last=i;
            auto sample=[&](Rib q,int j){return at(q,rows[j].x,rows[j].h);};
            bool winglet=!turboprop&&i==5;
            for(int j=0;j<n;j++){
                bool top=rows[j+1].x>rows[j].x;
                Paint c=winglet?accent:j==0&&level?aluminium:
                    top?(rows[j+1].x>.97?mist:pearl):chrome;
                V outside=top?V{0.,0.,1.}:V{0.,0.,-1.};
                a.face(sample(inner,j),sample(outer,j),sample(outer,j+1),sample(inner,j+1),c,outside);
            }
            if(i==5)for(int j=1;j<n-1;++j)a.tri(sample(outer,0),sample(outer,j),sample(outer,j+1),winglet?accent:edge,{side,0.,0.});
            if(level<2||winglet)continue;
            auto seam=[&](Rib b,double x,double dz){return at(b,x,dz)+V{0,0,.009};};
            a.face(seam(inner,.721,.356),seam(outer,.721,.356),seam(outer,.734,.351),seam(inner,.734,.351),edge,{0,0,1});
            a.face(seam(inner,.049,.368),seam(outer,.049,.368),seam(outer,.054,.381),seam(inner,.054,.381),mist,{0,0,1});
            for(int k=0;k<2;k++){
                double t=k?.633:.863,w=k?.521:.186;
                a.face(seam(outer,t,w),seam(outer,t+.119,w-.11),seam(outer,t+.119,w-.11)-V{side*.043,0,0},
                       seam(outer,t,w)-V{side*.043,0,0},edge,{0,0,1});
            }
        }
        if(!level)return;
        // Slender flap-track canoes extend behind the hinge, underneath.
        for(int i=0;i<(large?4:3);i++){
            double ratio=(i+1.)/(large?5.6:4.41);
            double x=.5*d.span*ratio;
            int j=1;while(j<5&&wingAt(j).x<x)j++;
            Rib b=wingAt(j-1),c=wingAt(j);double k=(x-b.x)/(c.x-b.x);
            auto pt=[&](double f){return at(b,f,-.227)*(1.-k)+at(c,f,-.227)*k;};
            V p=pt(.606),q=pt(.903),end=pt(1.139);
            double t=large?.189:turboprop?.067:.134;
            a.beam(p,q,.62*t,t,mist,5);
            a.beam(q,end,t,.17*t,chrome,5);
        }
        V p=wingTip(side);
        if(turboprop)p.x-=.051*side;
        a.beam(p,p+V{.042*side,0,0},large?.092:.057,.04,side>0?Paint{43,99,79}:red,5,true);
    }
    void fin(){
        double y=tail;
        double span=roof;
        double root=large?13.744:turboprop?6.009:8.662;
        double end=turboprop?.064:large?1.348:.847;
        double back=turboprop?.617:large?1.278:.672;
        double breadth=large?4.003:turboprop?2.253:2.384;
        auto rib=[&](double z,double fore,double aft,double width,Paint c){
            for(double side:{-1.,1.}){
                V f{0,y+fore,z},q{side*width,y+.748*fore+.252*aft,z},b{side*.014,y+aft,z};
                a.tri(f,q,b,c,{0.,0.,1.});
            }
        };
        const double low=h*.484,mid=h*1.043;
        struct RibZ {double z,front,back,width;};
        RibZ row[]={{low,y+root,y+end,.161*r},
                    {mid,y+root*(turboprop?.785:.826),y+end+.094,.144*r},
                    {span-.149,y+back+breadth+.109,y+back-.035,.058*r},
                    {span,y+back+breadth-.056,y+back,.047*r}};
        for(double s:{-1.,1.})for(int i=0;i<3;++i){
            auto point=[&](int k,double t){
                auto b=row[k];
                double x=std::max(.03,std::min(4.*t,(1.-t)/.75))*b.width;
                return V{x*s,b.front+(b.back-b.front)*t,b.z};
            };
            if(!level){
                a.face(point(i,.0),point(i,1.),point(i+1,1.),point(i+1,0.),accent,{s,0,0});
            }else{
                for(double t:{.0,.25,.74}){
                    double u=t==.0?.25:t==.25?.74:1.;
                    Paint colour=i==2?pearl:t==.74?tone(accent,.813):t==.25?accent:mix(accent,pearl,.107);
                    a.face(point(i,t),point(i,u),point(i+1,u),point(i+1,t),colour,{s,0.,0.});
                }
                if(level==2&&i==1){
                    for(double f:{.0,.052}){
                        auto at=[&](double t,double e){
                            V x=point(i,t),z=point(i+1,t);
                            return x*(1.-e)+z*e+V{.013*s,0.,0.};
                        };
                        a.face(at(.25,.33+f),at(.74,.51+f),at(.74,.546+f),at(.25,.366+f),f==0?aux:pearl,{s,0.,0.});
                    }
                }
            }
        }
        rib(span,back+breadth-.056,back,.047*r,pearl);
    }
    void tailplane(double side){
        double z=turboprop?roof-.249:large?h*.537:h*.603;
        double span=d.tailWidth*.5;
        double x=turboprop?2.526:large?6.589:4.287;
        double root=tail+d.tailStation+x;
        double tip=tail+(turboprop?.103:.077);
        double tipChord=turboprop?1.056:large?2.327:1.529;
        double kick=turboprop?.054:large?1.248:.741;
        auto at=[&](int i,double t,double dz){
            double chord=i?tipChord:x;
            return V{i?span*side:0.,(i?tip+tipChord:root)-chord*t,z+i*kick+dz*chord};
        };
        Paint c=turboprop&&((f.key>>7)&1)?accent:pearl;
        a.face(at(0,0,0),at(1,0,0),at(1,.294,.056),at(0,.294,.056),c,{0.,0.,1.});
        a.face(at(0,.294,.056),at(1,.294,.056),at(1,1,0),at(0,1,0),c,{0.,0.,1.});
        a.face(at(0,0,0),at(0,1,0),at(1,1,0),at(1,0,0),mist,{0.,0.,-1.});
        a.tri(at(1,0,0),at(1,.294,.056),at(1,1,0),edge,{side,0.,0.});
        if(level==2)a.beam(at(0,.72,.026),at(1,.72,.026),.018,.009,edge,4);
        if(turboprop&&side>0)a.beam({0.,tail+d.tailStation+.527,z+.027},{0.,tail+d.tailStation+1.914,z+.04},
                         .126,.059,pearl,7,true);
    }
    void pod(double s){
        // Turboprops sit in a wing fairing. Jets hang below the leading
        // edge on a tapered pylon with a separate nozzle and bypass lip.
        double x=s*d.engine,z=d.engineZ,R=d.radius;
        double fan=d.intake;
        auto axis=[&](double station){return V{x,station,z};};
        auto arc=[&](double y,double r0,double v){return axis(y)+V{R*r0*std::cos(v),0.,R*r0*std::sin(v)};};
        int sides=level==2?16:level==1?9:6;
        auto shell=[&](double from,double to,double u,double v,Paint hue){
            auto p=arc(from,u,0.),q=arc(to,v,0.);
            for(int i=1;i<=sides;++i){
                double angle=2.*pi*i/sides;
                V t=arc(from,u,angle),r=arc(to,v,angle);
                auto norm=[&](double angle){
                    V local{(to-from)*std::cos(angle),R*(u-v),(to-from)*std::sin(angle)};
                    return a.basis.rotate(local).unit();
                };
                V A=norm(angle-2.*pi/sides),B=norm(angle);
                a.v(p,A,hue);a.v(q,A,hue);a.v(r,B,hue);
                a.v(p,A,hue);a.v(r,B,hue);a.v(t,B,hue);
                p=t;q=r;
            }
        };
        Paint c=(f.key&16)?accent:pearl;
        if(turboprop){
            bool dash=f.kind==LongRegional;
            double aft=dash?-3.44:-1.872;
            if(level){
                shell(aft,aft+.924,.282,.913,chrome);
                shell(aft+.924,fan-1.03,.913,1.,c);
                shell(fan-1.03,fan-.23,1.,.723,c);
                shell(fan-.23,fan,.723,.464,chrome);
                a.beam(axis(aft-.014),axis(aft+.065),.246,.262,inlet,sides,true);
                // Small oil cooler below the spinner and a rear jet pipe.
                V p=axis(fan)+V{0,-.34,-.296};
                a.beam(p-V{0,1.41,0},p,.318,.223,c,8,true);
                a.beam(p,p+V{0,.024,0},.159,.154,inlet,8,true);
                V e=axis(aft+1.87)+V{.362*s,0,-.167};
                a.beam(e,e+V{.341*s,-1.24,-.186},.177,.154,steel,8,true);
                a.beam(e+V{.341*s,-1.24,-.186},e+V{.35*s,-1.27,-.192},.13,.13,inlet,8,true);
            }else a.beam(axis(aft),axis(fan),.357,.586,c,6,true);
            a.beam(axis(fan-.062),axis(fan+.581),.278,.027,mist,sides,true);
            double radius=propRadius(f.kind);
            if(!level)return;
            // Six blades with a swept tip and a painted end. The core is
            // keyed to the age of this aircraft, independent of frame rate.
            double theta=std::remainder(f.age*(dash?86.417:103.68)+s*.17,2.*pi);
            for(int i=0;i<6;i++){
                double phi=theta+i*pi/3.;
                V radial{std::sin(phi),0,std::cos(phi)};
                V tangent{std::cos(phi),0,-std::sin(phi)};
                auto at=[&](double u,double w){
                    return axis(fan+.117)+radial*(u*radius)+tangent*(w+.263*u*u)+V{0.,w*(.739-.66*u),0.};
                };
                a.face(at(.084,-.036),at(.084,.036),at(.521,.131),at(.521,-.119),ink,{0.,1.,0.});
                a.face(at(.521,-.119),at(.521,.131),at(.927,.061),at(.927,-.102),ink,{0.,1.,0.});
                a.face(at(.927,-.102),at(.927,.061),at(.996,.028),at(.997,-.083),white,{0.,1.,0.});
            }
            return;
        }
        double back=fan-R*2.627,tip=fan-R*3.91;
        auto attach=[&](double t,double y,double u){return V{x+.118*t*R,y,z+u*R};};
        for(double t:{-1.,1.}){
            V A=attach(t,fan-R*1.053,.715),B=attach(t,tip-.218,.186);
            auto wing=wingAt(1);
            V C{x+t*.118*R,wing.y-.69*wing.chord,wing.z-.018};
            V D{x+t*.118*R,wing.y-.103*wing.chord,wing.z+.028};
            a.face(A,B,C,D,chrome,{t,0,0});
            if(t>0){
                a.face(A,D,D-V{.236*R,0,0},attach(-t,A.y,.715),pearl,{0.,1.,0.});
                a.face(B,C,C-V{.236*R,0,0},attach(-t,B.y,.186),shadow,{0.,-1.,0.});
            }
        }
        if(!level){
            a.beam(axis(tip),axis(back+.3),R*.408,R*.731,shadow,6,true);
            a.beam(axis(back),axis(fan),R*.768,R,c,6,true);
            a.beam(axis(fan),axis(fan+.051),R*.863,R*.851,inlet,6,true);
            return;
        }
        shell(back,fan-1.697*R,.811,.949,c);
        shell(fan-1.697*R,fan-.241*R,.949,1.,c);
        shell(fan-.241*R,fan-.046*R,1.,.982,chrome);
        shell(fan-.046*R,fan,.982,.928,white);
        shell(fan,fan-.069*R,.928,.898,chrome);
        shell(fan-.069*R,fan-.417*R,.898,.86,shadow);
        a.beam(axis(fan-.464*R),axis(fan-.436*R),.869*R,.869*R,inlet,sides,true);
        if(level==2)for(int i=0;i<16;i++){
            auto at=[&](double v,double angle){return arc(fan-.413*R,v,pi/8.*(i+angle));};
            a.face(at(.223,.0),at(.818,1.127),at(.819,1.439),at(.199,.415),graphite,{0,1,0});
        }
        a.beam(axis(fan-.437*R),axis(fan-.117*R),R*.247,R*.071,steel,sides,true);
        shell(back,back+.257*R,.796,.623,graphite);
        a.beam(axis(back-.029),axis(back+.059),R*.763,R*.752,inlet,sides,true);
        shell(tip+.433*R,back+.103*R,.461,.679,steel);
        shell(tip+.34*R,tip+.433*R,.428,.461,chrome);
        a.beam(axis(tip+.356*R),axis(tip+.297*R),R*.43,R*.412,inlet,sides,true);
        a.beam(axis(tip+.356*R),axis(tip-.136*R),R*.253,R*.067,shadow,sides,true);
    }
    void chassis(){
        double main=front-d.main,bow=front-d.noseLeg;
        bool dash=f.kind==LongRegional;
        double root=turboprop?(dash?.793:-.902):large?-1.86:-1.278;
        double half=d.track*.5;
        if(f.kind==Regional){
            // Short main legs retract into the fuselage cheeks.
            for(double s:{1.,-1.}){
                V p{1.433*s,main,-.874};
                a.beam(p-V{0,3.,0},p-V{0,.846,0},.169,.689,mist,level?9:5,true);
                a.beam(p-V{0,.846,0},p+V{0,.502,0},.689,.676,mist,level?9:5);
                a.beam(p+V{0,.502,0},p+V{0,2.442,0},.676,.084,mist,level?9:5,true);
            }
        }
        if(!turboprop&&level){
            // Fairing over the centre wing box.
            V root{0.,main,-.624*h};
            double w=r*.982,l=large?8.26:4.211;
            for(double s:{1.,-1.}){
                V p=root+V{w*s,.34*l,-.08*h},q=root+V{s*w,-.69*l,.019};
                V f=root+V{0,.494*l,-.526*h},b=root+V{0,-.639*l,-.514*h};
                a.face(p,q,b,f,mist,{s,0.,-1.});
                a.tri(p,f,root+V{0,1.331*l,-.192*h},paint,{s,1.,-1.});
                a.tri(q,b,root+V{0,-1.64*l,-.212*h},mist,{s,-1.,-1.});
            }
        }
        if(f.gear<.01)return;
        auto axle=[&](V p,double radius,double halfGauge,double tyreWidth,double offset){
            V t{halfGauge,0,0};p.y+=offset;
            if(level)a.beam(p-t,p+t,.218*radius,.218*radius,shadow,5,true);
            int n=level==2?12:8;
            if(!level){a.beam(p-t,p+t,radius,radius,rubber,6,true);return;}
            for(double s:{1.,-1.})a.wheel(p+t*s,radius,tyreWidth,n);
        };
        // The wheel centres share a single runway datum. The folding
        // direction is inboard for wing mounts and aft on the long pod.
        for(double s:{-1.,1.}){
            double wheel=large?.639:turboprop?.353:.575;
            double travel=d.datum+root-wheel;
            double theta=(1.-f.gear)*pi*.487;
            V p{half*s,main,root},q=p+V{dash?0.:-s*travel*std::sin(theta),dash?-travel*std::sin(theta):0.,-travel*std::cos(theta)};
            a.beam(p,q,large?.177:.111,large?.131:.086,chrome,level?8:4);
            if(large){
                a.beam(q-V{0,.96,0},q+V{0,.96,0},.147,.147,shadow,6);
                axle(q,wheel,.483,.211,-.797);
                axle(q,wheel,.483,.211,.797);
            }else axle(q,wheel,turboprop?.221:.333,turboprop?.082:.147,0.);
            if(level){
                V upper=p+(q-p)*.604;
                V anchor=p+V{dash?.371*s:-s*(turboprop?.672:1.149),.867,0};
                a.beam(anchor,upper,.081,.062,edge,6);
                a.beam(upper,q,.051,.057,shadow,6);
                a.beam(p,upper,.156,.133,light,8);
                V side{.128*s,0.,0.};
                auto v=[&](double k,double y){return p+(q-p)*k+side+V{0.,y,0.};};
                a.face(v(.02,-.356),v(.67,-.278),v(.64,.342),v(.04,.423),mist,{s,0.,0.});
            }
        }
        double radius=large?.473:turboprop?.249:.394;
        V p{0,bow,-h*.765};
        double theta=(1.-f.gear)*pi*.471,travel=d.datum+p.z-radius;
        V hub=p+V{0.,travel*std::sin(theta),-travel*std::cos(theta)};
        a.beam(p,hub,.122,.08,light,level?8:4);
        axle(hub,radius,turboprop?.147:large?.286:.213,turboprop?.069:.112,0.);
        if(level){
            a.beam(p-V{0,.934,.0},p+(hub-p)*.635,.063,.047,shadow,6);
            for(double s:{-1.,1.}){
                V base{.271*s,bow,-h+.063};
                a.face(base,base+V{0.,.611,0.},base+V{.097*s,.58,-.53},base+V{.097*s,0,-.48},pearl,{s,0,0});
            }
        }
    }
    void draw(){
        prepare();fuselage();
        for(double s:{-1.,1.}){wing(s);pod(s);tailplane(s);}
        fin();chassis();
    }
};
} // namespace airside::commercial
