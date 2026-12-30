#pragma once
#include "RidgeColour.hpp"
#include "CrewParts.hpp"
#include "WaterFleetCatalog.hpp"
#include "WaterLoft.hpp"
#include "CarBody.hpp"
#include "WaterSail.hpp"

namespace activity::water {
inline double cycle(double x,double period){
    double t=std::fmod(x,period);
    return t<0.?t+period:t;
}
inline float grain(uint32_t key){return ridge::grain(key);}

inline Vec3 blend(Vec3 a,Vec3 b,float t){
    return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
}
constexpr Vec3 ivory{225,225,212},white{237,235,222},navy{32,48,59},teak{151,108,72},
               black{34,39,40},rubber{31,36,36},steel{174,181,179},glass{51,75,86},
               gold{215,171,87},copper{179,64,46},orange{223,120,45};
constexpr Vec3 livery[]={
    {113,46,50},{42,79,70},{32,68,101},{169,139,68},{104,68,126},{39,102,115},{69,87,48},
    {144,70,54},{66,79,113},{54,90,90},{174,87,51},{61,79,54}
};
constexpr Vec3 lifejackets[]={{214,105,54},{160,57,52},{194,148,61},{43,99,146}};
constexpr Vec3 trousers[]={{57,63,66},{51,67,81},{83,78,69},{40,52,69}};
constexpr Vec3 faces[]={{179,122,93},{133,87,63},{207,155,120},{100,69,51}};
constexpr Vec3 sails[]={{231,227,206},{230,235,228},{232,180,80},{227,214,188},
                        {193,74,62},{212,223,229},{208,229,228},{231,227,205}};

// The x-axis points to the bow, y to port. The hull, its hardware and crew
// share the same pitch and heel. Wakes stay on the surveyed water plane.
struct Vessel {
    Mesh& mesh;
    Axis position,forward,port,up;
    double length,beam,range,time,crosswind,luff,daylight;
    uint32_t key;
    bool fine;
    Vec3 colour;
    double farDetail;
    bool crew=true;

    Vec3 vertex(Axis local)const{
        Axis p=position+forward*local.x+port*local.y+up*local.z;
        return {float(p.x),float(p.y),float(p.z)};
    }
    // Angular cutoffs are in metres at a normal 80 degree field of view.
    // A skiff keeps its people as long as it has moving oars, even with
    // traffic detail turned down. Never change the size of the hull.
    bool near(double metres)const{return range<metres*farDetail;}
    bool close(double metres)const{return fine&&near(metres);}
    Axis normal(Axis local)const{
        Axis n=forward*local.x+port*local.y+up*local.z;
        double d=n.dot(n);
        return d>1.e-23?n*(1./std::sqrt(d)):up.unit();
    }
    Vertex point(Axis p,Axis n,Vec3 col,float finish=1.f,float shade=1.f)const{
        float l=finish==1.f?.83f+.147f*float(n.z):1.f;
        return {vertex(p),{float(n.x),float(n.y),float(n.z)},ridge::scaled(col,(l*shade)/255.f),finish};
    }
    void patch(Vertex a,Vertex b,Vertex c,Vertex d){
        mesh.push_back(a);mesh.push_back(b);mesh.push_back(c);
        mesh.push_back(a);mesh.push_back(c);mesh.push_back(d);
    }
    void tri(Axis a,Axis b,Axis c,Vec3 col){
        Axis n=normal((b-a).cross(c-a));
        mesh.push_back(point(a,n,col));mesh.push_back(point(b,n,col));mesh.push_back(point(c,n,col));
    }
    void material(Axis a,Axis b,Axis c,Axis d,Vec3 col,float finish){
        Axis n=normal((c-a).cross(d-b));
        patch(point(a,n,col,finish),point(b,n,col,finish),point(c,n,col,finish),point(d,n,col,finish));
    }
    void quad(Axis a,Axis b,Axis c,Axis d,Vec3 col){
        material(a,b,c,d,col,1.f);
    }
    void taper(Axis a,Axis b,double ra,double rb,Vec3 col,int sides=6,float finish=1.f){
        Axis delta=b-a;
        double len=delta.length();
        if(len<1.e-5||ra<.0001||rb<.0001)return;
        double r=std::max(ra,rb);
        if(!near(6000.*std::max(r,len)))return;
        Axis f=delta*(1./len);
        Axis u=f.cross(std::abs(f.z)>.78?Axis{0,1,0}:Axis{0,0,1}).unit();
        Axis v=f.cross(u);
        if(!near(r*2200.)||!fine){
            // The thinnest stays and lifelines cover a fraction of a pixel.
            // A pair of strips avoids opaque, faceted tubes in the distance.
            if(!near(r*14200.)&&len<.85)return;
            quad(a-u*ra,a+u*ra,b+u*rb,b-u*rb,col);
            if(near(r*6400.)||len>1.4)quad(a-v*ra,a+v*ra,b+v*rb,b-v*rb,col);
            return;
        }
        if(!near(r*4000.))sides=std::min(sides,4);
        auto edge=[&](Axis dir){
            Axis n=normal(dir+f*((ra-rb)/len));
            return std::array<Vertex,2>{{point(a+dir*ra,n,col,finish),point(b+dir*rb,n,col,finish)}};
        };
        auto first=edge(u),prev=first;
        for(int i=1;i<=sides;++i){
            double t=i*2.*M_PI/sides;
            auto q=i==sides?first:edge(u*std::cos(t)+v*std::sin(t));
            patch(prev[0],q[0],q[1],prev[1]);
            prev=q;
        }
    }
    void spar(Axis a,Axis b,double radius,Vec3 col,int sides=4){
        taper(a,b,radius,radius,col,sides);
    }
    void box(double a,double b,double half,double bottom,double top,Vec3 wall,Vec3 lid,
             double offset=0.,double inset=0.){
        double edge=std::max(.008,half-inset);
        double trim=std::min(inset,(b-a)*.32);
        Axis p[]={{a,offset-half,bottom},{b,offset-half,bottom},{b,offset+half,bottom},{a,offset+half,bottom}};
        Axis q[]={{a+trim,offset-edge,top},{b-trim,offset-edge,top},{b-trim,offset+edge,top},{a+trim,offset+edge,top}};
        for(int i=0;i<4;++i){int j=(i+1)%4;quad(p[i],p[j],q[j],q[i],wall);}
        quad(q[0],q[1],q[2],q[3],lid);
    }
    void side(double a,double b,double y,double lo,double hi,Vec3 col){
        Axis p{a,y,lo},q{b,y,lo},r{b,y,hi},s{a,y,hi};
        if(y>0.)quad(p,s,r,q,col);else quad(p,q,r,s,col);
    }
    void pane(double a,double b,double y,double lo,double hi){
        double d=std::copysign(.011,y);
        side(a-.024,b+.024,y,lo-.024,hi+.024,steel);
        side(a,b,y+d,lo,hi,glass);
        if(range<farDetail*255.){
            side(a+.027,b-.027,y+1.6*d,hi-.066,hi-.025,blend(glass,steel,.37f));
            side(a+.042,a+.072,y+1.9*d,lo+.036,hi-.039,blend(glass,steel,.25f));
        }
    }
    void orb(Axis centre,Axis radius,Vec3 col,int sides=6){
        if(!close(116.)){
            int steps=near(530.)?std::min(sides,5):3;
            Axis prev=centre+Axis{radius.x,0,0};
            for(int j=1;j<=steps;++j){
                double a=j*2.*M_PI/steps;
                Axis next=centre+Axis{radius.x*std::cos(a),radius.y*std::sin(a),0};
                tri(prev,next,centre+Axis{0,0,radius.z},col);
                tri(next,prev,centre-Axis{0,0,radius.z},col);
                prev=next;
            }
            return;
        }
        // Two latitude rings and shared pole normals remove the pointed,
        // diamond-shaped elbows, caps and rubbing fenders in close views.
        auto pair=[&](int i){
            double a=i*2.*M_PI/sides;
            auto at=[&](double z){
                Axis arc{std::cos(a)*.8660254,std::sin(a)*.8660254,z};
                Axis p=centre+Axis{radius.x*arc.x,radius.y*arc.y,radius.z*arc.z};
                Axis n=normal({arc.x*radius.y*radius.z,arc.y*radius.x*radius.z,arc.z*radius.x*radius.y});
                return point(p,n,col);
            };
            return std::array<Vertex,2>{{at(-.50),at(.50)}};
        };
        Vertex top=point(centre+Axis{0,0,radius.z},up.unit(),col);
        Vertex base=point(centre-Axis{0,0,radius.z},up.unit()*-1.,col);
        auto first=pair(0),prev=first;
        for(int i=1;i<=sides;++i){
            auto next=i==sides?first:pair(i);
            patch(prev[0],next[0],next[1],prev[1]);
            mesh.push_back(prev[1]);mesh.push_back(next[1]);mesh.push_back(top);
            mesh.push_back(next[0]);mesh.push_back(prev[0]);mesh.push_back(base);
            prev=next;
        }
    }

    using Section=craft::Station;
    template<size_t N>
    void hull(const Section (&sections)[N],double deck,double stripeHeight,Vec3 paint,Vec3 band,Vec3 tops,
              bool open=false,bool varnish=false){
        craft::shell(*this,sections,{length,beam,0,deck,.41,paint,band,tops,teak,.84,open,varnish,stripeHeight});
        if(open&&near(610.))box(-.40*length,.254*length,.31*beam,.115,.199,teak,blend(teak,ivory,.38f),0.,.015);
    }

    void helm(Axis feet,bool seated,double lean,unsigned salt);

    void rail(double a,double b,double y,double deck,double rise){
        if(range>farDetail*760.)return;
        double radius=length>20.?.027:.0155;
        for(double mix:{0.,.33,.66,1.}){
            double x=a+(b-a)*mix;
            spar({x,y,deck},{x,y,deck+rise},radius,steel);
        }
        spar({a,y,deck+rise},{b,y,deck+rise},radius,steel);
        if(fine&&range<farDetail*245.)
            spar({a,y,deck+rise*.56},{b,y,deck+rise*.56},radius*.56,steel);
    }
    void hoop(Axis centre,double r,Vec3 col){
        Axis previous=centre+Axis{r,0,0};
        for(int i=1;i<=10;++i){
            double a=i*2.*M_PI/10.;
            Axis p=centre+Axis{r*std::cos(a),0,r*std::sin(a)};
            spar(previous,p,.034,i%5==1?white:col);
            previous=p;
        }
    }
    void aftRail(double deck,double rise){
        double x=-.412*length,y=.397*beam;
        rail(-.395*length,-.18*length,-y,deck,rise);
        rail(-.395*length,-.18*length,y,deck,rise);
        if(range<farDetail*480.){
            spar({x,-y,deck},{x,-y,deck+rise},.02,steel);
            spar({x,y,deck},{x,y,deck+rise},.02,steel);
            spar({x,-y,deck+rise},{x,y,deck+rise},.02,steel);
        }
    }

    // Deck fittings use real-world sizes in metres. The remaining clear
    // deck, the sit of the helmsman and the reach of the controls matter
    // more than a grid of repeated objects on the roof.
    void hatch(double x,double y,double z,double fore,double half,Vec3 trim=steel){
        if(!close(432.))return;
        box(x-fore,x+fore,half,z-.089,z+.038,trim,blend(trim,ivory,.51f),y,.025);
        Axis u{x-fore+.051,y-half+.042,z+.044},p{x+fore-.051,y+half-.042,z+.044};
        material(u,{p.x,u.y,p.z},p,{u.x,p.y,p.z},glass,1.0546875f);
        if(close(152.)){
            spar({x-fore+.082,y-.061,z+.067},{x-fore+.082,y+.061,z+.067},.019,rubber,5);
            spar({x+fore-.033,y-half*.72,z+.061},{x+fore-.033,y+half*.72,z+.061},.013,steel);
        }
    }
    void boards(double x0,double x1,double half,double z,Vec3 paint,double centre=0.){
        if(!close(154.)||x1<=x0+.04||half<.107)return;
        int count=std::clamp(int(half/.093),2,10);
        for(int j=-count+1;j<count;++j){
            double y=centre+j*half/count;
            quad({x0,y-.005,z},{x1,y-.005,z},{x1,y+.005,z},{x0,y+.005,z},paint);
        }
    }
    void coil(Axis where,double radius,Vec3 cord){
        if(!close(172.))return;
        Axis prev=where+Axis{radius,0,0};
        for(int j=1;j<=28;++j){
            double t=j*M_PI/5.,r=radius*(1.-j*.019);
            Axis p=where+Axis{r*std::cos(t),r*.78*std::sin(t),.001*j};
            spar(prev,p,.014,cord,4);
            prev=p;
        }
        spar(prev,where+Axis{-.238,.21,0.},.012,cord);
    }
    void vent(double x,double y,double z,double r){
        if(!close(344.))return;
        spar({x,y,z-.058},{x,y,z+.086},r*.59,black,7);
        orb({x,y,z+.086},{r,r,.038},blend(steel,ivory,.52f),8);
    }
    void traveller(double a,double b,double y,double z,double radius,Vec3 paint){
        if(!close(368.))return;
        Axis first{a,y,z},last{b,y,z};
        spar(first,last,radius,paint,6);
        int posts=std::clamp(int((b-a)/1.7)+1,1,6);
        for(int i=0;i<=posts;++i){
            Axis start=first+(last-first)*(double(i)/posts);
            spar(start,start-Axis{0,0,.113},radius*.85,paint,5);
        }
    }
    void transomLadder(double x,double y,double z){
        if(!close(374.))return;
        for(double side:{-1.,1.}){
            double aside=y+.172*side;
            spar({x+.171,aside,z+.002},{x-.04,aside,z+.127},.015,steel,6);
            spar({x-.04,aside,z+.127},{x-.053,aside,z-.687},.016,steel,6);
        }
        for(int j=0;j<3;++j)
            spar({x-.049,y-.17,z-.17-j*.249},{x-.049,y+.17,z-.17-j*.249},.023,steel,6);
    }

    void narrowboat(){
        const Section body[]={{-.5,.24,0},{-.46,.41,0},{-.37,.492,0},{.20,.495,0},
            {.35,.468,.017},{.433,.336,.043},{.48,.16,.078},{.5,.019,.10}};
        const double deck=.506,wall=.422*beam;
        hull(body,deck,.107,blend(colour,black,.33f),copper,blend(colour,teak,.30f));
        double a=-.307*length,b=.342*length,top=1.75;
        // Tumblehome above the gunwale. The roof, paint, sign panel and
        // windows all follow that side, including mixed porthole layouts.
        Vec3 enamel=blend(colour,navy,.119f);
        Vec3 roof=(key&512u)?blend(ivory,colour,.133f):blend(colour,ivory,.33f);
        double inward=.093,high=top-.074;
        box(a,b,wall,deck-.006,high,enamel,enamel,0.,inward);
        box(a+.017,b-.024,wall-inward+.037,high-.027,top-.021,blend(enamel,black,.23f),roof,0.,.014);
        int strips=close(284.)?8:2;
        auto crest=[&](double x,double s){
            return Axis{x,s*(wall-inward+.025),top+.069-.091*s*s};
        };
        for(int j=0;j<strips;++j){
            double i=-1.+2.*j/strips,k=-1.+2.*(j+1)/strips;
            auto p=crest(a+.031,i),q=crest(b-.038,i),r=crest(b-.038,k),u=crest(a+.031,k);
            material(p,q,r,u,roof,1.05078125f);
            tri(p,u,{a+.03,0,top-.036},roof);
            tri(q,r,{b-.038,0,top-.036},roof);
        }
        for(double s:{-1.,1.}){
            auto y=[&](double z){return s*(wall-inward*(z-deck+.006)/(high-deck+.006));};
            auto mark=[&](double l,double r,double z,double h,double d,Vec3 col,float finish=1.05078125f){
                Axis p{l,y(z)+s*d,z},q{r,p.y,z},u{l,y(h)+s*d,h},v{r,u.y,h};
                if(s>0.)material(p,u,v,q,col,finish);else material(p,q,v,u,col,finish);
            };
            mark(a+.11,b-.101,.655,.697,.009,blend(gold,white,.25f));
            mark(a+.123,b-.123,1.568,1.601,.011,blend(gold,white,.34f));
            if(near(839.)){
                int windows=length<14.6?4:5;
                bool holes=key&32u;
                for(int j=0;j<windows;++j){
                    double x=a+(b-a)*(.23+.668*j/(windows-1));
                    if((holes&&j%2)||((key&256u)&&j==0)){
                        if(close(362.))portlight({x,y(1.187)+s*.015,1.187},.188,s,gold);
                        else mark(x-.16,x+.16,1.04,1.33,.021,glass);
                    }else{
                        double wide=(j%2==0&&key&2u)?.442:.358;
                        mark(x-wide,x+wide,.953,1.429,.017,blend(steel,ivory,.33f));
                        mark(x-wide+.033,x+wide-.033,.988,1.394,.026,glass,1.0546875f);
                        if(close(238.)){
                            mark(x-wide+.013,x+wide-.013,1.281,1.303,.033,steel);
                            mark(x-.01,x+.01,.981,1.285,.034,steel);
                            mark(x-wide-.013,x+wide+.013,.94,.968,.043,navy);
                        }
                    }
                }
                Vec3 edge=blend(gold,ivory,.17f);
                mark(a+.221,a+1.475,.892,1.453,.015,edge);
                mark(a+.246,a+1.451,.922,1.426,.022,blend(colour,copper,.337f));
                traveller(a+.129,b-.219,s*(wall-.197),top+.111,.024,blend(colour,white,.56f));
                if(close(334.)){
                    for(int k=-2;k<=2;++k){
                        double x=a+.852+k*.168;
                        Axis l{x-.058,y(1.175)+s*.039,1.175},r{x+.058,l.y,l.z};
                        quad(l,{x,l.y-s*.007,1.275},r,{x,l.y+s*.007,1.075},k%2?edge:ivory);
                    }
                    spar({a+.179,s*(wall-.19),top+.107},{b-.204,s*(wall-.19),top+.107},
                         .019,blend(enamel,ivory,.267f));
                }
            }
            if(close(247.)){
                for(double x:{a+.32,-a-.11}){
                    spar({x,s*.432*beam,.525},{x-.045,s*.498*beam,.331},.014,black);
                    orb({x-.041,s*.488*beam,.311},{.077,.055,.163},rubber,8);
                }
                for(double x:{-.486*length,.438*length})cleat(x,s*.129*beam,deck+.039,.098);
            }
        }
        if(close(322.)){
            double d=b-a;
            for(double x:{.221,.464,.628,.837})vent(a+x*d,.244,top+.079,.095);
            hatch(a+1.18,0,top+.149,.33,.253,steel);
            if(key&64u){
                for(double k:{.393,.528}){
                    double x=a+k*d;
                    box(x-.548,x+.548,.463,top+.043,top+.117,steel,navy,0,.018);
                    for(int j=0;j<5;++j){
                        double u=x-.374+j*.187;
                        quad({u,-.427,top+.122},{u+.009,-.427,top+.122},{u+.009,.427,top+.122},{u,.427,top+.122},steel);
                    }
                }
            }else{
                coil({a+d*.603,-.014,top+.082},.227,blend(ivory,teak,.26f));
                spar({a+.306*d,.463,top+.056},{a+.76*d,.478,top+.066},.028,teak,5);
            }
        }
        // The forewell and afterdeck use timber or dark nonslip paint.
        // A few boats have the familiar cratch board and canvas shelter.
        double well=.34*beam;
        box(b+.027,.433*length,well,deck+.032,deck+.058,black,blend(teak,ivory,.12f),0.,.078);
        box(-.454*length,a-.018,.314*beam,deck+.017,deck+.036,black,blend(teak,colour,.28f),0.,.051);
        if(fine&&range<farDetail*400.){
            double x=.413*length,y=.302*beam;
            for(double sign:{-1.,1.})
                spar({b+.042,sign*y,deck+.075},{x,sign*y,deck+.123},.031,teak);
            if(key&256u){
                double top=deck+.759;
                Vec3 cloth=blend(colour,navy,.66f);
                for(double k:{-1.,1.}){
                    Axis root{b+.047,k*y,deck+.122},end{x,k*y,deck+.166};
                    Axis crest{b+.061,0.,top+.054},cap{x,0.,top};
                    quad(root,end,cap,crest,cloth);
                    spar(end,cap,.027,teak);
                }
            }else{
                for(double k:{-1.,1.})cleat(x,k*.19*beam,deck+.117,.078);
            }
            for(double k:{-1.,1.}){
                for(double end:{-1.,1.}){
                    double x0=end<0.?a-.019:b+.019,y0=k*.132*beam;
                    double x1=x0-end*.073,m=.13*beam;
                    quad({x0,y0-m,deck+.065},{x0,y0+m,deck+.065},{x1,y0+m,high},{x1,y0-m,high},blend(teak,enamel,.34f));
                    quad({x0-end*.02,y0-m+.05,.966},{x0-end*.02,y0+m-.05,.966},
                         {x1+end*.031,y0+m-.05,1.428},{x1+end*.031,y0-m+.05,1.428},glass);
                    if(end<0.){
                        spar({x0-.015,k*.551,deck+.22},{x1-.021,k*.551,1.465},.017,gold);
                        orb({x0+.034,k*.079,1.013},{.031,.029,.032},gold);
                    }
                }
            }
        }
        double chimney=b-.78;
        spar({chimney,-.17,top-.03},{chimney,-.17,top+.40},.088,black,6);
        if(fine&&range<farDetail*350.){
            spar({chimney,-.17,top+.39},{chimney,-.17,top+.42},.134,steel,8);
            boards(-.438*length,a-.126,.245*beam,deck+.038,black);
            coil({.389*length,.123,deck+.079},.193,blend(teak,ivory,.56f));
            box(-.457*length,-.424*length,.26,deck,deck+.115,teak,teak,0.,.015);
            Axis post{-.468*length,0.,deck+.876},tip{-.349*length,.17+.11*std::sin(.73*time+key%9),deck+.984};
            spar({-.477*length,0.,deck-.11},post,.034,steel);
            spar(post,tip,.028,gold,6);
            spar(tip-Axis{.21,0,.018},tip+Axis{.057,0,.005},.035,teak,7);
            double bow=.412*length;
            spar({bow,0,.58},{bow,0,.71},.052,steel);
            orb({.493*length,0.,.18},{.13,.115,.19},rubber,8);
        }
        helm({-.349*length-.441,.355,deck+.035},false,.024,0);
    }

    using Outline=std::array<Axis,8>;

    Outline outline(double a,double b,double width,double level,double chamfer)const{
        double cut=std::min({chamfer,.45*(b-a),.64*width});
        return {{{a,-width+cut,level},{a+cut,-width,level},{b-cut,-width,level},{b,-width+cut,level},
                 {b,width-cut,level},{b-cut,width,level},{a+cut,width,level},{a,width-cut,level}}};
    }
    void seam(const Outline& a,const Outline& b,Vec3 col,bool varnish){
        for(int i=0;i<8;++i){
            int j=(i+1)&7;
            if(varnish)material(a[i],a[j],b[j],b[i],col,1.05078125f);
            else quad(a[i],a[j],b[j],b[i],col);
        }
    }
    void crown(const Outline& edge,Vec3 col,double camber){
        Axis centre=(edge[0]+edge[4])*.5;
        centre.z+=camber;
        for(int i=0;i<8;++i)tri(edge[i],edge[(i+1)&7],centre,col);
    }
    void cabin(double a,double b,double width,double base,double belt,double roof,double rake,Vec3 paint,int divisions){
        if(b-a<.65||width<.31||roof<belt+.22)return;
        bool bold=length>24.,wide=width>2.35,bridge=rake<0.;
        bool full=close(bold?439.:202.);
        bool framed=close(bold?1295.:486.);
        bool trim=close(bold?890.:315.);
        double cut=std::min(width*.49,std::max(.19,(b-a)*.108));
        double thick=std::min(.128,.214*(roof-belt));
        double deck=base-std::min(.146,(belt-base)*.204);
        double forwardLip=std::clamp((roof-belt)*.12,.052,.183);
        double sillX=bridge?b+rake:b-.055;
        double faceX=bridge?b:b-rake;
        double span=width*(bridge?.95:wide?.93:.898);
        auto foot=outline(a,b,width,deck,cut);
        auto sill=outline(a+.038,sillX,.952*width,belt,cut*.841);
        auto top=outline(a+.086,faceX,span,roof-thick,cut*.875);
        auto drip=outline(a-.063,faceX+forwardLip,span+forwardLip*.79,roof-thick*.64,cut*.944);
        auto cap=outline(a-.019,faceX+forwardLip*.86,span+forwardLip*.62,roof,cut*.994);
        if(!trim){
            seam(foot,sill,paint,true);
            seam(top,cap,paint,true);
        }else{
            // Recessed lower belt, overhanging brow and a dark reveal.
            Outline knuckle=foot;
            for(int i=0;i<8;++i)knuckle[i]=foot[i]+(sill[i]-foot[i])*.77;
            seam(foot,knuckle,blend(paint,steel,.071f),true);
            Outline edge=knuckle;
            for(int i=0;i<8;++i)edge[i]=foot[i]+(sill[i]-foot[i])*.842;
            seam(knuckle,edge,blend(paint,navy,.284f),true);
            seam(edge,sill,paint,true);
            seam(top,drip,blend(paint,navy,.397f),false);
            seam(drip,cap,paint,true);
        }
        crown(cap,blend(paint,ivory,.336f),std::min(.094,width*.042));
        Vec3 tint=blend(navy,glass,.613f),rubberTrim=blend(rubber,paint,.126f);
        for(int i=0;i<8;++i){
            int j=(i+1)&7;
            double lengthSide=(sill[j]-sill[i]).length();
            int panes=i==1||i==5?divisions:(i==3||i==7)&&width>1.02?(wide?5:3):1;
            if(lengthSide<.17||((i&1)==0&&width<.7)){
                material(sill[i],sill[j],top[j],top[i],paint,1.05078125f);
                continue;
            }
            if(!framed){
                material(sill[i],sill[j],top[j],top[i],tint,1.0546875f);
                continue;
            }
            auto glazing=[&](double u,double v){
                Axis p=sill[i]+(sill[j]-sill[i])*u,q=top[i]+(top[j]-top[i])*u;
                return p+(q-p)*v;
            };
            Axis out=(sill[j]-sill[i]).cross(top[i]-sill[i]).unit();
            for(int k=0;k<panes;++k){
                double u=double(k)/panes,v=double(k+1)/panes;
                double margin=std::min(.139/panes,(bold?.084:.046)/lengthSide);
                double lintel=std::clamp((bold?.098:.069)/(roof-belt),.076,.164);
                Axis lo=glazing(u+margin,lintel),hi=glazing(v-margin,lintel);
                Axis right=glazing(v-margin,1.-lintel),left=glazing(u+margin,1.-lintel);
                if(full&&lengthSide/panes>.32){
                    double g=std::min(.056/panes,(bold?.034:.022)/lengthSide);
                    Axis p=glazing(u+margin+g,lintel+.036)-out*.018;
                    Axis q=glazing(v-margin-g,lintel+.036)-out*.018;
                    Axis r=glazing(v-margin-g,.964-lintel)-out*.018;
                    Axis t=glazing(u+margin+g,.964-lintel)-out*.018;
                    quad(lo,hi,q,p,rubberTrim);
                    quad(hi,right,r,q,rubberTrim);
                    quad(right,left,t,r,rubberTrim);
                    quad(left,lo,p,t,rubberTrim);
                    lo=p;hi=q;right=r;left=t;
                }
                auto paneCol=blend(tint,steel,.069f*grain(key+uint32_t(i*61+k*373)));
                material(lo,hi,right,left,paneCol,1.0546875f);
                Axis l=glazing(u+margin,lintel),r=glazing(v-margin,lintel);
                Axis lt=glazing(u+margin,1.-lintel),rt=glazing(v-margin,1.-lintel);
                material(glazing(u,0.),l,lt,glazing(u,1.),paint,1.05078125f);
                material(r,glazing(v,0.),glazing(v,1.),rt,paint,1.05078125f);
                quad(glazing(u,0.),glazing(v,0.),r,l,paint);
                quad(lt,rt,glazing(v,1.),glazing(u,1.),paint);
                if(full&&i==3){
                    Axis pivot=glazing(.476*u+.524*v,.092)+out*.022;
                    Axis sweep=glazing(.37*u+.63*v,.38)+out*.018;
                    spar(pivot,sweep,.011,rubber);
                    spar(glazing(.414*u+.586*v,.237)+out*.02,glazing(.292*u+.708*v,.81)+out*.02,.012,black);
                }
            }
            if(full&&(i==1||i==5)&&belt-base>.45&&lengthSide>1.9){
                double extra=i==1?-1.:1.;
                for(int k=0;k<(wide?5:2);++k){
                    double t=wide?.14+.18*k:.23+.54*k;
                    Axis p=foot[i]+(foot[j]-foot[i])*t,q=sill[i]+(sill[j]-sill[i])*t;
                    Axis centre=p+(q-p)*.415+Axis{0,.018*extra,0};
                    portlight(centre,std::min(.118,.153*(belt-base)),extra,steel);
                }
            }
        }
    }
    void portlight(Axis centre,double r,double side,Vec3 trim){
        if(!close(362.))return;
        auto pt=[&](double angle,double scale,double offset){
            return centre+Axis{std::cos(angle)*r*scale,offset*side,std::sin(angle)*r*scale};
        };
        for(int i=0;i<10;++i){
            double a=i*M_PI*.2,b=(i+1)*M_PI*.2;
            Axis p=pt(a,.755,.023),q=pt(b,.755,.023);
            quad(pt(a,1,.006),pt(b,1,.006),q,p,trim);
            tri(centre+Axis{0,.022*side,0},p,q,navy);
        }
    }
    template<size_t N>
    void guard(const Axis (&line)[N],double height,double thickness,Vec3 paint){
        if(!fine||range>farDetail*850.)return;
        Axis u{0,0,height};
        for(size_t i=0;i<N;++i){
            spar(line[i],line[i]+u,thickness*.78,paint);
            if(i){
                spar(line[i-1]+u,line[i]+u,thickness,paint);
                if(range<farDetail*355.)
                    spar(line[i-1]+u*.49,line[i]+u*.49,thickness*.57,paint);
            }
        }
    }
    void navigationLight(Axis p,double size,Vec3 colour){
        if(!fine||range>farDetail*740.)return;
        spar(p-Axis{0,0,size*.47},p+Axis{0,0,size*.34},size*.69,black,5);
        size_t first=mesh.size();
        orb(p+Axis{0,0,size*.56},{size*.59,size*.59,size*.66},colour,6);
        double dark=std::clamp((.15-daylight)*9.,0.,1.);
        if(dark>.04){
            Vec3 glow=ridge::scaled(colour,float(.65+.51*dark)/255.f);
            for(size_t i=first;i<mesh.size();++i){mesh[i].c=glow;mesh[i].kind=1.06640625f;}
        }
    }

    void cleat(double x,double y,double z,double size){
        if(!fine||range>farDetail*345.)return;
        Axis a{x-size,y,z+.055},b{x+size,y,z+.055};
        spar(a,b,.020+size*.09,steel);
        spar(a+Axis{size*.38,0,-.085},a+Axis{size*.38,0,0},.023+size*.10,steel);
        spar(b-Axis{size*.38,0,.085},b-Axis{size*.38,0,0},.023+size*.10,steel);
    }

    void motor(bool coastal){
        const Section body[]={{-.5,.313,.018},{-.466,.426,.018},{-.377,.478,0.},{-.20,.497,0.},
            {.055,.489,.005},{.212,.445,.045},{.344,.339,.12},{.423,.243,.22},
            {.479,.103,.304},{.5,.012,.358}};
        double deck=coastal?.91:.664;
        double a=length*(coastal?-.173:-.203),b=length*(coastal?.243:.238),w=(coastal?.367:.398)*beam;
        double roof=deck+(coastal?1.91:1.56);
        Vec3 hullTone=coastal?blend(colour,navy,.16f):(key&32u)?ivory:blend(ivory,colour,.15f);
        hull(body,deck,coastal?.195:.141,hullTone,coastal?black:colour,blend(ivory,teak,.27f),false,true);
        cabin(a,b,w,deck+.010,deck+(coastal?.955:.757),roof,beam*(coastal?.148:.171),
              coastal?ivory:blend(ivory,white,.58f),3);
        Axis nose[]={{.232*length,-.352*beam,deck+.059},{.333*length,-.292*beam,deck+.138},
                     {.421*length,-.181*beam,deck+.234},{.462*length,0,deck+.312},
                     {.421*length,.181*beam,deck+.234},{.333*length,.292*beam,deck+.138},
                     {.232*length,.352*beam,deck+.059}};
        guard(nose,coastal?.512:.415,coastal?.023:.017,steel);
        double x=length*.312;
        box(x-.038*length,x+.037*length,.146*beam,deck+.13,deck+.206,
            blend(ivory,steel,.37f),coastal?blend(teak,ivory,.36f):glass,0.,.077);
        if(coastal){
            // The high wheelhouse leaves an open working deck with net
            // lockers, a bright rescue ring and a short wire aerial mast.
            double stern=-.439*length,y=.378*beam;
            Axis rails[]={{a,y,deck},{stern,y,deck},{stern,.11,deck}};
            guard(rails,.66,.031,steel);
            Axis rail2[]={{a,-y,deck},{stern,-y,deck},{stern,-.11,deck}};
            guard(rail2,.66,.031,steel);
            double mast=a+.16;
            spar({mast,0,roof},{mast-.094,0,roof+1.23},.044,steel);
            spar({mast-.094,-.41,roof+.82},{mast-.094,.41,roof+.82},.027,white);
            box(stern,-.262*length,.183*beam,deck,deck+.36,teak,navy,.13*beam,.062);
            if(fine&&range<farDetail*450.){
                spar({b-.34,.29,roof},{b-.29,.29,roof+1.35},.011,black);
                box(-.295*length,-.177*length,.087*beam,deck+.02,deck+.326,
                    colour,blend(colour,white,.22f),-.223*beam,.049);
                hoop({a-.17,w+.034,deck+1.03},.22,orange);
                box(a+.12,a+.52,.21,roof+.04,roof+.134,steel,ivory,-.17,.036);
            }
        }else{
            double rear=-.443*length,start=-.379*length,cockpit=.344*beam;
            box(rear,a+.047,cockpit,deck-.022,deck+.034,blend(teak,ivory,.32f),teak,0.,.056);
            box(rear,rear+.098*length,cockpit,deck+.057,deck+.31,ivory,
                (key&8u)?blend(colour,navy,.44f):blend(teak,ivory,.56f),0.,.056);
            for(double side:{-1.,1.}){
                Axis railLine[]={{a+.03,side*cockpit,deck+.03},{start,side*cockpit,deck+.03},
                                 {rear,side*.27*beam,deck+.045}};
                guard(railLine,.467,.016,steel);
                cleat(.322*length,side*.183*beam,deck+.21,.086);
                cleat(-.413*length,side*.328*beam,deck+.07,.082);
            }
            if((key&8u)&&fine&&range<farDetail*490.){
                // Cloth canopy with two arched supports and an open aft
                // cockpit. The wrap stops short of the engine cover.
                double head=deck+.97,half=.335*beam;
                for(double side:{-1.,1.}){
                    spar({start,side*half,deck+.10},{start+.13,side*half,head-.114},.019,steel);
                    spar({a+.032,side*half,deck+.18},{a+.044,side*half,head+.025},.019,steel);
                    quad({start+.13,side*half,head-.114},{a+.044,side*half,head+.025},
                         {a+.033,0,head+.155},{start+.136,0,head+.015},blend(colour,navy,.37f));
                }
                spar({start+.13,-half,head-.114},{start+.136,0,head+.015},.017,steel);
                spar({start+.136,0,head+.015},{start+.13,half,head-.114},.017,steel);
            }
            if(range<farDetail*735.){
                double motorX=-.483*length;
                box(motorX-.217,motorX+.195,.189,.064,deck+.27,black,rubber,0.,.048);
                box(motorX-.235,motorX+.187,.238,deck+.246,deck+.466,navy,blend(navy,steel,.26f),0.,.074);
                box(motorX-.16,motorX+.111,.13,-.27,.27,rubber,black,0.,.081);
            }
        }
        cleat(.441*length,0,deck+.313,.11);
        double lite=b-.108*length;
        if(close(493.)){
            for(double s:{-1.,1.}){
                double y=s*w*.956;
                traveller(a+.196,b-.22*beam,y*.789,roof+.104,.021,steel);
                box(lite-.124,lite+.086,.167,deck+.636,deck+.684,steel,navy,.896*y,.015);
                navigationLight({lite,y,deck+.705},.069,s<0.?Vec3{75,186,127}:Vec3{233,54,47});
            }
            hatch((a+b)*.5-.218,0,roof+.101,.315,.245);
            vent(b-.881,.342,roof+.064,.095);
            vent(b-.881,-.342,roof+.064,.095);
            transomLadder(-length*.50,-.165*beam,deck+.05);
            coil({-.337*length,-.076*beam,deck+.073},.196,blend(ivory,teak,.29f));
            if(!coastal)boards(-.341*length,a-.05,.295*beam,deck+.037,blend(teak,navy,.4f));
        }
        if(coastal)navigationLight({a+.04,0,roof+1.21},.073,white);
        helm({(coastal?-.304:-.377)*length+.227,.206*beam,deck+(coastal?.083:.028)},true,-.013,1);
        if((key&1u)&&coastal)helm({-.359*length,-.183*beam,deck+.02},false,.055,2);
    }

    void cloth(Axis tack,Axis head,Axis clew,double belly,Vec3 colour,craft::Cut cut=craft::Cut::Headsail){
        craft::canvasShape(*this,tack,head,head,clew,belly,colour,cut);
    }

    void sailing(bool dinghy){
        const Section body[]={{-.5,.295,.021},{-.421,.42,.012},{-.25,.493,0.},
            {.075,.486,0.},{.29,.366,.093},{.413,.213,.151},{.48,.091,.197},{.5,.007,.228}};
        double deck=dinghy?.406:.759;
        hull(body,deck,.101,dinghy?blend(ivory,colour,.37f):ivory,colour,
             dinghy?blend(teak,ivory,.32f):ivory,dinghy);
        if(!dinghy){
            double w=.293*beam;
            double begin=-.151*length,end=.235*length;
            auto c0=outline(begin-.06,end+.127,w+.05,deck-.012,w*.63);
            auto c1=outline(begin+.012,end-.075,w-.041,deck+.126,w*.64);
            auto c2=outline(begin+.066,end-.284,w-.161,deck+.327,w*.58);
            auto cap=outline(begin+.103,end-.325,w-.192,deck+.401,w*.55);
            seam(c0,c1,blend(steel,ivory,.76f),true);
            seam(c1,c2,glass,true);
            seam(c2,cap,ivory,true);
            crown(cap,blend(white,steel,.158f),.075);
            // Cockpit benches flank a darker recessed footwell. Timber
            // and anti-slip working surfaces show distinctly from above.
            double back=-.423*length,lip=deck+.209;
            box(back,begin,.318*beam,deck-.035,deck+.029,ivory,blend(teak,navy,.23f),0.,.079);
            if(near(715.)){
                for(double s:{-1.,1.}){
                    double y=s*beam;
                    box(back+.09,begin-.087,.073*beam,deck+.001,lip,ivory,teak,y*.231,.052);
                    box(back+.131,begin-.089,.022*beam,lip-.029,lip+.171,ivory,white,y*.303,.023);
                    boards(back+.155,begin-.158,.073*beam-.046,lip+.004,blend(teak,black,.39f),.231*y);
                    side(-.318*length,.177*length,s*.496*beam,deck-.164,deck-.123,blend(colour,navy,.34f));
                    rail(.222*length,.369*length,s*.326*beam,deck+.093,.53);
                    if(close(264.)){
                        auto i=s<0?1:5;
                        for(double q:{.25,.55,.806}){
                            auto p=c1[i]+(c1[i+1]-c1[i])*q,t=c2[i]+(c2[i+1]-c2[i])*q;
                            spar(p,t,.035,ivory,5);
                        }
                        traveller(begin+.221,end-.627,y*.199,deck+.475,.022,teak);
                        cleat(.406*length,y*.122,deck+.216,.068);
                        cleat(back,y*.183,deck+.046,.071);
                        spar({-.207*length,.223*y,lip},{-.207*length,.223*y,lip+.092},.058,steel,6);
                    }
                }
                aftRail(deck,.59);
                transomLadder(-.50*length,.09,deck);
                hatch(.277*length,0,deck+.172,.208,.245);
                hatch(-.029*length,0,deck+.496,.252,.211);
                vent(.137*length,.095*beam,deck+.447,.089);
                coil({back+.325,-.205*beam,lip+.015},.184,ivory);
                spar({-.326*length,0,deck},{-.306*length,0,deck+.71},.041,steel,6);
                spar({-.306*length,0,deck+.71},{-.265*length,.264,deck+.54},.024,teak,6);
            }
        }else if(close(339.)){
            for(double x:{-.284*length,-.031*length}){
                box(x-.084,x+.084,.397*beam,.33,.413,teak,blend(teak,ivory,.44f),0.,.018);
                for(double s:{-1.,1.})
                    spar({x,.342*beam*s,.351},{x+.022,.284*beam*s,.194},.018,teak,5);
            }
            box(-.144*length,.102*length,.059,.185,.423,blend(white,teak,.55f),teak,0,.023);
            boards(-.322*length,.191*length,.292*beam,.203,blend(teak,navy,.329f));
            spar({-.489*length,0.,.385},{-.515*length,0.,-.23},.048,teak);
            spar({-.487*length,0.,.384},{-.284*length,.026,.516},.024,teak);
            spar({-.284*length,.026,.516},{-.212*length,.174,.693},.013,navy);
            coil({.116*length,-.172*beam,.222},.135,ivory);
        }
        double x=.077*length,mast=length*(dinghy?1.27:1.154)+deck+.42;
        double boom=deck+(dinghy?.81:1.62), rake=dinghy?.175:.265;
        double swing=std::clamp(crosswind*.055,-.70,.70)+(.038+.14*luff)*std::sin(1.31*time+double(key&31u));
        double radius=dinghy?.025:.054;
        Axis base{x,0,deck+.018},top{x-rake,0,mast};
        Axis tack{x,-.01,boom},clew{x-.49*length*std::cos(swing),.49*length*std::sin(swing),boom+.11};
        spar(base,top,radius,steel,dinghy?4:6);
        spar(tack,clew,radius*.91,steel);
        Vec3 main=sails[(key>>7)&7u];
        if(!dinghy)main=blend(main,white,.89f);
        double camber=length*(.035*std::tanh(crosswind*.38)*(1.-.74*luff)+(.0035+.002*luff)*std::sin(1.73*time));
        cloth(tack,{x-rake,0.,mast-.135},clew,camber,main,craft::Cut::Main);
        bool jib=!dinghy||(key&4u)!=0;
        Axis bow{.462*length,0.,deck+.175};
        if(jib)cloth(bow,{x-rake*.73,0.,mast*(dinghy?.81:.91)},
                     {.026*length,.067*std::tanh(crosswind)+clew.y*.793,deck+(dinghy?.673:.895)},camber*.54,blend(main,white,.61f));
        if(fine&&range<farDetail*510.){
            spar(bow,{x-rake*.8,0.,mast-.32},.009,steel);
            for(double k:{-1.,1.}){
                Axis spread{x-rake*.47,k*.276*beam,boom+(mast-boom)*.44};
                if(!dinghy)spar({spread.x,0.,spread.z},spread,.025,steel);
                spar({x-.068,k*.437*beam,deck},spread,.011,steel);
                spar(spread,{top.x,0.,top.z-.32},.009,steel);
            }
            spar(clew,{-.289*length,clew.y*.44,deck+.08},.012,white);
        }
        helm({-.284*length+.227,(dinghy?.265:.232)*beam,dinghy?.129:deck-.074},true,-.14*std::tanh(crosswind*.5),3);
        if(!dinghy&&(key&32u))helm({-.259*length+.227,-.231*beam,deck-.074},true,.10,4);
    }

    void exhaust(double x,double y,double z,double width,double rise,Vec3 paint){
        // Recessed twin outlets in the raked casing sit above the passenger
        // lounge and clear its sight line. The cap has its own overhang.
        auto a=outline(x-width*.84,x+width*.76,width*.52,z,width*.24);
        auto b=outline(x-width*.93,x+width*.51,width*.43,z+rise,width*.26);
        for(auto* ring:{&a,&b})for(auto& p:*ring)p.y+=y;
        seam(a,b,paint,true);
        crown(b,black,.024);
        for(double side:{-.21,.21}){
            Axis foot{x-width*.27,y+side*width,z+rise-.06};
            spar(foot,foot+Axis{-.049,0,.196},width*.091,black,8);
        }
    }
    void raft(double x,double y,double deck,double width){
        Axis a{x-width*.64,y,deck+.34*width},b{x+width*.64,y,deck+.34*width};
        spar(a,b,.213*width,ivory,8);
        orb(a,{.135*width,.202*width,.205*width},white,8);
        orb(b,{.135*width,.202*width,.205*width},white,8);
        for(double shift:{-.34,.34}){
            double p=x+width*shift;
            spar({p,y-.229*width,deck+.31*width},{p,y+.229*width,deck+.31*width},.037,steel);
            spar({p,y-.21*width,deck+.30*width},{p,y-.29*width,deck+.026},.032,steel);
            spar({p,y+.21*width,deck+.30*width},{p,y+.29*width,deck+.026},.032,steel);
        }
    }
    void tender(double x,double y,double deck,double scale){
        Outline belly=outline(x-1.83*scale,x+1.98*scale,.683*scale,deck+.17,.37*scale);
        Outline top=outline(x-1.96*scale,x+2.04*scale,.722*scale,deck+.46,.38*scale);
        for(auto* ring:{&belly,&top})for(auto& p:*ring)p.y+=y;
        seam(belly,top,orange,true);
        crown(top,blend(ivory,copper,.38f),-.095);
        box(x-.46*scale,x+.48*scale,.47*scale,deck+.36,deck+.63,copper,orange,y,.058);
        double rack=x-1.71*scale;
        spar({rack,y-.68*scale,deck},{rack,y-.69*scale,deck+scale},.049,steel);
        spar({rack,y-.69*scale,deck+scale},{rack+.55*scale,y,deck+.88*scale},.038,steel);
        spar({rack+.55*scale,y,deck+.88*scale},{rack+.53*scale,y,deck+.45*scale},.012,black);
    }
    void deckCar(double x,double y,double z,unsigned mark){
        // Use the same body sections and tyre contacts as parked road
        // traffic. Most sightings are through an opening in the hull.
        using namespace groundfleet::cars;
        static constexpr int which[]={0,2,3,4,7,8,15};
        struct Parked {
            Mesh model[std::size(which)][2];
            Parked(){
                for(int i=0;i<int(std::size(which));++i)for(int j=0;j<2;++j){
                    Car form(menu[which[i]],j);
                    form.build();
                    model[i][j]=std::move(form.parts);
                }
            }
        };
        static const Parked stock;
        uint32_t id=key+mark*576899u;
        int idx=(id>>6)%std::size(which);
        const auto& def=menu[which[idx]];
        auto colour=finish(def,id,0.);
        colour.parked=true;
        double direction=(key&4096u)?-1.:1.;
        Axis origin=position+forward*x+port*y+up*z;
        groundfleet::Placement seat{origin,forward.unit()*direction,port.unit()*direction,up.unit()};
        seat.add(mesh,stock.model[idx][near(223.)?1:0],colour,forward.length());
    }
    void roroDeck(double deck,double upper,double a,double b,double width,Vec3 stripe){
        double z=deck+.031;
        // Keep the tunnel through the main vehicle deck open at both ends.
        // The slatted bow visor and the ramps remain within the hull.
        auto floor=outline(a,b,width,z,width*.12), ceiling=outline(a+.07,b-.08,width*.967,upper-.14,width*.14);
        for(int i:{0,1,2,4,5,6}){
            int j=(i+1)&7;
            material(floor[i],floor[j],ceiling[j],ceiling[i],ivory,1.05078125f);
        }
        auto level=outline(a-.224,b+.224,width*1.029,upper,width*.117);
        seam(ceiling,level,steel,true);
        crown(level,blend(ivory,steel,.35f),.002);
        if(close(996.)){
            for(double end:{-1.,1.}){
                double x=end<0.?a-.148:b+.152,half=width*.896;
                double high=length>53.?1.115:.91;
                spar({x,-half,upper+high},{x,half,upper+high},.041,steel);
                spar({x,-half,upper+high*.54},{x,half,upper+high*.54},.028,steel);
                for(int j=-5;j<=5;++j){
                    double y=half*j/5.;
                    spar({x,y,upper-.01},{x,y,upper+high},.032,steel);
                }
                for(double sign:{-1.,1.}){
                    Axis returnRail[]={{x,sign*half,upper},{x-end*width*.121,sign*width,upper},
                        {x-end*(b-a)*.122,sign*width,upper}};
                    guard(returnRail,high,.031,steel);
                }
                for(int j=-2;j<=2;++j){
                    double w=std::min(.79,width*.136);
                    double y=width*j*.297,mid=x-end*1.883;
                    if(length>53.){
                        box(mid-.279,mid+.279,w,upper+.013,upper+.371,steel,teak,y,.064);
                        box(mid-end*.227-.055,mid-end*.227+.055,w,upper+.301,upper+.802,ivory,steel,y,.025);
                    }
                }
            }
        }
        // Dark return at the back of each visible bank of vehicles.
        for(double end:{-1.,1.}){
            double x=end*(.38*length-5.484);
            quad({x,-width*.94,z},{x,width*.94,z},{x,width*.94,upper-.133},{x,-width*.94,upper-.133},navy);
        }
        double beamEdge=width+.009;
        for(double side:{-1.,1.}){
            double y=side*beamEdge;
            sideStripe(a+width*.12,b-width*.12,y,deck+.666,deck+.972,stripe);
            if(range<farDetail*1380.){
                for(int i=0;i<11;++i){
                    double d=(i+.77)*(b-a)/12.,x=a+d;
                    double r=(b-a)*.019;
                    sideStripe(x-r,x+r,y,deck+1.392,upper-.476,blend(glass,navy,.54f));
                    if(close(453.))spar({x,y,deck+1.359},{x,y,upper-.431},.059,ivory);
                }
            }
        }
        double w=beam*.235;
        for(double end:{-1.,1.}){
            double x=length*.442*end,tip=length*.469*end,base=length*.363*end;
            quad({base,-w,z+.022},{tip,-.77*w,z+.141},{tip,.77*w,z+.141},{base,w,z+.022},steel);
            // Short upright safety barrier, twin ramp towers and braces.
            double limit=beam*.283,platform=upper-.221;
            for(double side:{-1.,1.}){
                double y=side*limit;
                box(x-.364,x+.364,.287,z+.022,platform,ivory,stripe,y,.163);
                double reach=x-.018*length*end;
                spar({reach,y,z+.035},{x,y,platform-.15},.092,steel,5);
                spar({x,y,platform-.188},{tip,y*.755,z+.19},.047,rubber);
                if(close(812.)){
                    box(x-.194,x+.194,.145,platform,platform+.29,navy,rubber,y,.061);
                    spar({x,y,platform},{x,y,platform+.612},.031,steel,6);
                    orb({x,y,platform+.611},{.092,.085,.096},orange,6);
                }
            }
            Axis left{tip,-.773*w,z+.14},right{tip,.773*w,z+.14};
            Axis bend{end*.236,0,.886};
            quad(left,right,right+bend,left+bend,stripe);
            spar(left+bend,right+bend,.069,ivory,5);
            quad({x,-.84*w,z+.17},{tip,-.77*w,z+.15},{tip,.77*w,z+.15},{x,.84*w,z+.17},blend(gold,steel,.22f));
            if(fine&&range<farDetail*650.){
                for(double y:{-w*.66,0.,w*.66}){
                    double x0=base,x1=x;
                    for(int i=0;i<4;++i){
                        double q=.16+.20*i,p=.296+.20*i;
                        quad({x0+(x1-x0)*q,y-.043,z+.056},{x0+(x1-x0)*p,y-.043,z+.056},
                             {x0+(x1-x0)*p,y+.043,z+.056},{x0+(x1-x0)*q,y+.043,z+.056},ivory);
                    }
                }
                Axis outer[]={{base,-w,z},{x,-.85*w,z+.14}};
                Axis inner[]={{base,w,z},{x,.85*w,z+.14}};
                guard(outer,.953,.031,steel);
                guard(inner,.953,.031,steel);
            }
        }
        // Visible cars sit on the same level as the ramp. The lower
        // enclosed rows are represented by their exposed ends only.
        if(close(604.)){
            double limit=length*.380-2.57;
            for(double end:{-1.,1.}){
                deckCar(end*limit,-1.24,z+.008,end>0.?0:1);
                deckCar(end*(limit-.191),1.24,z+.008,end>0.?2:3);
            }
        }
    }
    void sideStripe(double a,double b,double offset,double low,double high,Vec3 paint){
        double y=offset+std::copysign(.014,offset);
        Axis p{a,y,low},q{b,y,low},r{b,y,high},s{a,y,high};
        if(y>0.)material(p,s,r,q,paint,1.05078125f);
        else material(p,q,r,s,paint,1.05078125f);
    }
    void ferry(){
        const bool roro=length>53.;
        const bool carDeck=length>35.;
        const double deck=roro?3.03+.010*length:carDeck?1.87:1.012;
        const double sheer=roro?1.07:carDeck?.50:.37;
        const Section body[]={{-.50,.285,.195*sheer},{-.474,.377,.115*sheer},{-.424,.473,.035*sheer},
            {-.26,.496,0.},{-.077,.499,0.},{.12,.497,0.},{.29,.468,.075*sheer},
            {.383,.379,.204*sheer},{.453,.249,.491*sheer},{.489,.122,.78*sheer},{.5,.023,sheer}};
        const Section through[]={{-.50,.303,.146},{-.478,.417,.058},{-.415,.479,.0},
            {-.346,.49,.0},{-.215,.498,.0},{.183,.498,.0},{.366,.489,.0},{.413,.473,.0},
            {.471,.414,.066},{.5,.319,.156}};
        bool solent=length>=79.&&length<=88.&&beam>=16.4&&beam<=17.8;
        Vec3 paint=solent?Vec3{171,54,44}:blend(colour,navy,.26f);
        if(carDeck){
            hull(through,deck,roro?.48:.23,paint,blend(paint,navy,.647f),blend(steel,navy,.32f),false,true);
            for(int i=1;i<int(std::size(through));++i)for(double side:{1.,-1.}){
                auto a=through[i-1],b=through[i];
                Axis q{a.x*length,side*a.wide*beam,deck+a.sheer};
                Axis t{b.x*length,side*b.wide*beam,deck+b.sheer};
                if(near(2207.)){
                    spar(q,t,roro?.114:.064,ivory,5);
                    q.y*=.995;t.y*=.995;q.z-=.24;t.z-=.24;
                    spar(q,t,roro?.097:.059,navy,5);
                }
                if(close(962.)&&(i==2||i==8)){
                    double edge=q.x+(t.x-q.x)*.4;
                    double z=deck+.057;
                    box(edge-1.,edge+1.,.266,z-.118,z+.391,paint,ivory,side*beam*.381,.095);
                    cleat(edge,side*beam*.377,z+.417,.319);
                }
            }
        }else hull(body,deck,.38,paint,blend(paint,copper,.68f),blend(ivory,steel,.26f),false,true);
        if(range<farDetail*2150.&&!carDeck){
            // A modest boot line and rubbing guard trace the parallel
            // midbody below the passenger decks.
            for(double s:{-1.,1.}){
                sideStripe(-.23*length,.105*length,s*(.475*beam),deck-.31,deck-.148,navy);
                sideStripe(-.226*length,.112*length,s*(.449*beam),roro?.89:.42,
                          roro?1.018:.485,ivory);
            }
        }
        double upper=deck+(roro?3.36:carDeck?2.54:0.);
        double deckwidth=beam*.417;
        if(carDeck)roroDeck(deck,upper,-.38*length,.382*length,deckwidth,paint);
        double width=beam*(roro?.367:.382);
        double a=length*(roro?-.29:-.338),b=length*(roro?.245:.273);
        double roof=upper+(roro?2.69:2.44);
        cabin(a,b,width,upper+.036,upper+(roro?1.27:1.06),roof,
              (roro?.211:.131)*beam,ivory,roro?12:8);
        // The outdoor side galleries and the bow deck leave visible
        // depth between the rails, housing and the hull.
        for(double sign:{-1.,1.}){
            double y=sign*beam*.411;
            Axis gallery[]={{-.349*length,sign*.372*beam,upper},{-.30*length,y,upper},
                {-.16*length,y,upper},{0,y,upper},{.15*length,y,upper},{.292*length,sign*.372*beam,upper}};
            guard(gallery,roro?1.05:.731,roro?.032:.022,steel);
            Axis bow[]={{.314*length,sign*.413*beam,deck+.08},{.402*length,sign*.322*beam,deck+.19},
                        {.461*length,sign*.194*beam,deck+.43},{.485*length,sign*.072*beam,deck+.653*sheer}};
            guard(bow,roro?1.05:.741,roro?.037:.024,steel);
        }
        double bridge=roof+(roro?2.53:carDeck?1.72:1.10);
        double bridgeA=(roro?.044:.031)*length,bridgeB=(roro?.242:.278)*length;
        cabin(bridgeA,bridgeB,beam*(roro?.342:.303),roof+.026,bridge-.929,bridge,
              -beam*.038,white,roro?6:4);
        if(roro){
            cabin(-.119*length,.046*length,.277*beam,roof+.027,roof+.836,roof+1.756,
                  .041*beam,ivory,5);
            if(near(1497.)){
                auto railbase=outline(-.278*length,.232*length,.368*beam,roof-.178,.053*beam);
                auto gangway=outline(-.281*length,.233*length,.364*beam,roof+.035,.053*beam);
                seam(railbase,gangway,steel,true);
                crown(gangway,blend(ivory,steel,.325f),.14);
                for(double k:{-1.,1.}){
                    rail(-.124*length,.229*length,k*.35*beam,roof+.098,.893);
                    rail(-.27*length,-.125*length,k*.341*beam,roof+.028,.836);
                    box(.092*length,.214*length,beam*.031,bridge-1.238,bridge-.987,ivory,steel,k*.331*beam,.085);
                    box(.097*length,.213*length,beam*.023,bridge-.989,bridge-.332,ivory,navy,k*.351*beam,.036);
                    for(int i=0;i<6;++i){
                        double x=length*(.008+i*.033);
                        box(x-.67,x+.67,.266,upper+.007,upper+.346,ivory,teak,k*.377*beam,.065);
                    }
                }
            }
        }
        double stack=-.19*length;
        if(roro){
            exhaust(stack,0,roof,beam*.189,3.156,paint);
            if(close(1017.)){
                rail(-.114*length,.043*length,-.24*beam,roof+1.803,.753);
                rail(-.114*length,.043*length,.24*beam,roof+1.803,.753);
            }
            if((key&16u)&&near(2750.))
                exhaust(stack-.091*length,-.037*beam,roof,beam*.126,1.77,paint);
        }else{
            exhaust(stack,.023*beam,roof,beam*.136,carDeck?1.43:.71,paint);
        }
        double head=.136*length,mast=roro?4.01:carDeck?2.97:1.71;
        double footRadius=roro?.142:carDeck?.102:.061;
        spar({head,0,bridge},{head-.607*footRadius,0,bridge+mast},footRadius,ivory,6);
        spar({head,-.181*beam,bridge+mast*.68},{head,.181*beam,bridge+mast*.68},.043,white,6);
        if(fine&&range<farDetail*1050.){
            double yaw=cycle(1.90*time+key%19,2.*M_PI),rad=roro?1.145:.55;
            Axis hub{head,0,bridge+mast*.824},blade{rad*std::cos(yaw),rad*std::sin(yaw),0};
            spar(hub-blade,hub+blade,roro?.096:.051,ivory,6);
            orb({head+.986,0,bridge+.23},{.32,.32,.25},white,10);
            spar({bridgeB-.33,.18*beam,bridge-.026},{bridgeB-.31,.18*beam,bridge+(roro?2.16:.94)},.017,steel);
            spar({bridgeB-.33,-.18*beam,bridge-.026},{bridgeB-.35,-.18*beam,bridge+(roro?2.03:.94)},.017,steel);
            if(range<farDetail*705.){
                for(double sign:{-1.,1.}){
                    double y=sign*beam*.354;
                    hoop({a-.39,y,upper+1.26},roro?.31:.24,orange);
                    for(int i=0;i<(roro?4:2);++i)
                        raft(length*(-.259+.043*i),y,roof+.014,roro?1.17:.68);
                    if(roro){
                        double tx=length*(-.05+(sign>0?.027:.0));
                        tender(tx,y*.93,roof-.06,.79);
                        box(tx+.86,tx+1.71,.42,roof-.03,roof+.27,steel,ivory,y*.59,.09);
                    }
                    cleat(-.454*length,sign*.268*beam,deck+.130,roro?.273:.105);
                    cleat(.426*length,sign*.209*beam,deck+.322,roro?.273:.105);
                }
                for(int i=0;i<4;++i){
                    double x=a+(i+.6)*length*.081;
                    box(x-.39,x+.38,.33,roof-.017,roof+(roro?.24:.143),ivory,steel,0.,.065);
                }
                if(!carDeck)box(.349*length,.398*length,.121*beam,deck+.092,deck+.34,navy,steel,0.,.086);
            }
        }
        if(near(746.)){
            double lightZ=bridge-.872,lightX=bridgeB-.039*length;
            for(double side:{-1.,1.}){
                box(lightX-.167,lightX+.204,beam*.039,lightZ-.137,lightZ,steel,ivory,side*.293*beam,.023);
                navigationLight({lightX,.324*beam*side,lightZ+.06},roro?.133:.093,side<0?Vec3{75,186,127}:Vec3{233,54,47});
            }
        }
        navigationLight({head-.607*footRadius,0,bridge+mast},roro?.111:.079,white);
        helm({-.315*length,-.298*beam,upper+.044},false,.05,5);
        helm({-.353*length,.251*beam,upper+.044},false,-.043,6);
        if(roro){
            helm({.263*length,-.277*beam,upper+.04},false,.026,7);
            helm({.288*length,.277*beam,upper+.04},false,.094,8);
        }
    }
};

} // namespace activity::water
