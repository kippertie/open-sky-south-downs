#include "Aircraft.hpp"
#include "GrobShell.hpp"
#include "FlightPortrait.hpp"
#include "Shadow.hpp"
#include "Airframe.hpp"
#include "JMMould.hpp"
#include "FlowColour.hpp"
#include "WingReadout.hpp"
#include "PilotHead.hpp"
#include "CockpitAsset.hpp"
#include <cstring>

namespace {
using std::sin;
using std::cos;
using A=Axis;
constexpr double pi=3.141592653589793;
constexpr A white{1.,.997,.98}, gel{.991,.994,.998}, gold{1.,.57,.12};
constexpr A midnight{.076,.14,.213}, seam{.437,.487,.52}, soot{.035,.05,.063};
constexpr A glass{.22,.319,.375}, steel{.57,.6,.62};
Vec3 rgb(A p){return {float(p.x),float(p.y),float(p.z)};}
A product(A a,A b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
double sq(double a){return a*a;}

// Construction axes for the lofts below are forward, starboard and UP.
// Shade in the same basis, then emit eye-relative positions. The renderer
// handles the transparent canopy after all opaque geometry.
struct Builder {
    Mesh& m;
    const Flight& f;
    A eye,sun;
    int diagnostics;
    bool clearCoat=false;
    Builder(Mesh& mesh,const Flight& flight,A e,int mode,soaring::Sun direct={}):m(mesh),f(flight),
          eye{e.x-f.cgShift,e.y,-e.z},diagnostics(mode){
        A light{direct.x,direct.y,direct.z};
        if(direct.z<0.)light={};
        sun={light.dot(f.forward),light.dot(f.right),light.dot(f.up)};
    }
    A world(A p) const {return f.forward*p.x+f.right*p.y+f.up*p.z;}
    Vertex point(A pos,A n,A paint=white,bool pane=false) const {
        A p=pos-eye;
        auto nw=world(n);
        if(pane)return {rgb(world(p)),rgb(nw),rgb(glass),5};
        // The live Metal paint pass has its own normal and sun. Export
        // and software paths still consume the baked colour below.
        if(clearCoat)return {rgb(world(p)),rgb(nw),rgb(paint),2.015625f};
        if(diagnostics==-1)return {rgb(world(p)),rgb(nw),rgb(paint),2};
        // Warm direct sunlight plus cool sky and green ground reflection.
        double s=std::max(0.,n.dot(sun)), h=nw.z;
        A lit={.579+.117*h+.385*s,.621+.103*h+.353*s,.666+.131*h+.297*s};
        A view=p.unit()*-1;
        double v=std::clamp(n.dot(view),0.,1.);
        double reflectedHeight=2*v*h-world(view).z;
        double sky=std::clamp(3*reflectedHeight+.50,0.,1.);
        lit=lit+A{.033,.042,.016}*(1-sky)+A{.042,.057,.074}*sky;
        double reflection=s>0&&v>0?std::max(0.,2*s*v-view.dot(sun)):0;
        double glint=sq(sq(sq(sq(sq(reflection)))));
        double edge=sq(sq(1-v));
        A colour=product(lit,paint)+A{1.,.96,.85}*(.32*glint)+A{.068,.09,.11}*edge;
        // Smoothly compress the brightest gelcoat highlights. Preserve
        // curvature on the sunward side even in an 8-bit display buffer.
        auto shoulder=[](double c){
            return c<=.911?c:1.-.089*.089/(c-.822);
        };
        colour={shoulder(colour.x),shoulder(colour.y),shoulder(colour.z)};
        return {rgb(world(p)),rgb(nw),rgb(colour),2};
    }
    void tri(const Vertex&a,const Vertex&b,const Vertex&c) {
        // Our forward/right/up drawing frame becomes left-handed on the
        // way into the world. Resolve winding after that mapping, including
        // reflected port-side parts and articulated surfaces.
        auto axis=[](Vec3 v){return A{v.x,v.y,v.z};};
        A face=(axis(b.p)-axis(a.p)).cross(axis(c.p)-axis(a.p));
        bool swap=face.dot(axis(a.n)+axis(b.n)+axis(c.n))<0;
        m.push_back(a);m.push_back(swap?c:b);m.push_back(swap?b:c);
    }
    void quad(const Vertex&a,const Vertex&b,const Vertex&c,const Vertex&d) {
        tri(a,b,c);tri(a,c,d);
    }
    void paintedQuad(Vertex a,Vertex b,Vertex c,Vertex d,A tint) {
        auto coat=[&](Vertex& v){
            v.c.x*=float(tint.x);v.c.y*=float(tint.y);v.c.z*=float(tint.z);
        };
        coat(a);coat(b);coat(c);coat(d);
        quad(a,b,c,d);
    }
    void panel(A a,A b,A c,A d,A n,A paint) {
        quad(point(a,n,paint),point(b,n,paint),point(c,n,paint),point(d,n,paint));
    }
    // Round seams, rims and struts continue into the adjacent pieces.
    void tube(A a,A b,double r,A paint,int count=6) {
        A dir=(b-a).unit();
        A u=dir.cross(std::abs(dir.z)<.90 ? A{0,0,1}:A{1,0,0}).unit();
        A v=dir.cross(u);
        Vertex pa{},pb{};
        for(int i=0;i<=count;++i){
            double t=2*pi*i/count;
            A n=u*cos(t)+v*sin(t);
            Vertex va=point(a+n*r,n,paint),vb=point(b+n*r,n,paint);
            if(i)quad(pa,pb,vb,va);
            pa=va;pb=vb;
        }
    }
    // Ellipsoids used for the small fittings and the seated pilot.
    void oval(A origin,A radius,A paint,int count=10,int rings=6,double lean=0) {
        constexpr int maxSides=24;
        count=std::clamp(count,3,maxSides);
        Vertex last[maxSides+1]{};
        double x[maxSides+1],y[maxSides+1];
        for(int i=0;i<=count;++i) {
            double u=i*2*pi/count;
            x[i]=cos(u);y[i]=sin(u);
        }
        for(int j=0;j<=rings;++j) {
            double v=pi*(double(j)/rings-.5), cv=cos(v),sv=sin(v);
            Vertex prev{},old{};
            for(int i=0;i<=count;++i){
                A p{cv*x[i],cv*y[i],sv};
                A d=product(p,radius);d.x+=d.z*lean;
                A n{p.x/radius.x,p.y/radius.y,p.z/radius.z-lean*p.x/radius.x};
                Vertex cur=point(origin+d,n.unit(),paint);
                if(i&&j){
                    if(j>1)tri(old,last[i],cur);
                    if(j<rings)tri(old,cur,prev);
                }
                prev=cur;old=last[i];last[i]=cur;
            }
        }
    }

    A colourAt(double y,int side) const {
        constexpr double step=ship::halfSpan/FlowHistory::stations;
        auto k=2*std::min(FlowHistory::stations-1,int(y/step))+(side>0);
        const auto& s=f.strips[k];
        double value=0;
        switch(diagnostics){
            case 1:value=f.flow.separation[k];break;
            case 2:value=s.lift/(step*WingReadout::full);break;
            case 3:value=(s.alpha/ship::rad+4.)/24.;break;
            case 4:value=(british::knots(s.wind)+6.)/12.;break;
            case 5:value=s.drag/16.;break;
        }
        auto c=flowColour(value);
        return {c.x,c.y,c.z};
    }
};

// Local section axes. The control hinge is fitted independently at each rib.
struct Section {
    A centre,fore,up;
    double chord,depth,camber,hinge;
    bool mainWing=false;
    A offset(double x,double side) const {
        if(mainWing)return {(.25-x)*chord,0,lak17::ordinate(x,side,depth,camber)*chord};
        double p=std::sqrt(x);
        double t=.5*depth*(p*(1-x)*(2.166+x*(2.36+x*(-4.31+1.12*x)))+.010*x);
        double z=4*x*(1-x)*camber*(1.023+x*(.155-.58*x));
        return {(.25-x)*chord,0,(z+side*t)*chord};
    }
    A at(double x,double side,double angle=0) const {
        auto p=offset(x,side);
        if(x>hinge&&angle!=0){
            auto a=offset(hinge,0);
            p=p-a;
            // Flexible seals bridge the first millimetres of the cove.
            A rotated{p.x*cos(angle)-p.z*sin(angle),0,p.x*sin(angle)+p.z*cos(angle)};
            p=a+p+(rotated-p)*std::min(1.,(x-hinge)/.024);
        }
        return centre+fore*p.x+up*p.z;
    }
    A normal(A along,double face)const {
        return (up*(-along.dot(fore))+fore*along.dot(up)).unit()*face;
    }
};
Section wing(double y,int side,const Flight& f) {
    // The dynamic tip value already contains the transient mode. Apply
    // the same spatial bending and torsion as the aerodynamic stations.
    const Structure& mode=f.structure;
    double flex=(side>0?f.flexRight:f.flexLeft)-mode.mode;
    auto height=[&](double y){
        return lak17::height(y)+flex*ship::flexShape(y)+mode.mode*Structure::shape(ship::eta(y));
    };
    auto rib=lak17::plan(y);
    double h=height(y),x=lak17::quarter(y),d=rib.chord;
    double a=lak17::incidence(y)+.15*mode.twist*Structure::shape(ship::eta(y));
    // Fit to the two views in JM's July 2025 winglet study. Distances
    // in metres. The root sits 145 mm inboard of the outermost point.
    // The return turns through a tight radius before the long near-upright
    // run. Measure the sweep at the LE, *not* at the quarter chord.
    double arc=std::atan((height(y)-height(y-.01))*100),t=0.;
    if(y>lak17::returnStart){
        struct Tip {double x,rise,le,width;};
        static constexpr Tip form[]={
            {8.855,.000,.000,.226},{8.875,.002,.016,.213},
            {8.900,.011,.044,.182},{8.925,.029,.075,.154},
            {8.945,.058,.104,.128},{8.954,.082,.115,.119},
            {8.962,.139,.129,.111},{8.978,.290,.164,.092},
            {8.990,.400,.190,.079},{8.995,.446,.201,.074},
            {8.997,.464,.210,.068},{8.999,.482,.224,.056},
            {9.000,.490,.251,.025}
        };
        constexpr int n=sizeof(form)/sizeof(form[0]);
        int j=1;while(j<n-1&&form[j].x<y)++j;
        auto prev=form[std::max(j-2,0)],lo=form[j-1],hi=form[j],next=form[std::min(j+1,n-1)];
        auto eval=[&](double u,double Tip::*m){
            return shell18::blend(prev,lo,hi,next,(u-lo.x)/(hi.x-lo.x),m);
        };
        double rise=eval(y,&Tip::rise);
        double slope=(eval(y+.00001,&Tip::rise)-eval(y-.00001,&Tip::rise))*50000.;
        t=std::min(1.,rise/.14);
        arc=std::atan(std::tan(arc)+slope);
        h+=rise; d=eval(y,&Tip::width);
        x=rib.leading-.25*d-eval(y,&Tip::le);
    }
    A spanUp{0,-side*sin(arc),cos(arc)};
    return {{x,side*y,h},A{cos(a),0,0}+spanUp*sin(a),spanUp*cos(a)-A{sin(a),0,0},
            d,rib.thickness-.021*t,1.-.38*t,rib.hinge/rib.chord,true};
}
Section tail(double y,int side) {
    // Use the 18 m general arrangement for width. The larger drawing
    // gives the shape of the leading corner and straight hinge. The
    // last 112 mm is a fixed tip outside the moving elevator (Fig 2.2.4).
    double u=y/lak17::tailHalf;
    double t=std::clamp((y-1.108)/.112,0.,1.);
    double leading=-3.702-.101*std::min(y/1.108,1.)
                    -.193*(1.-std::sqrt(std::max(0.,1.-t*t)));
    double trailing=-4.148+.039*u;
    double d=leading-trailing;
    double inner=std::min(y,1.108), lip=-3.702-.101*(inner/1.108);
    double hinge=(lip+4.035)/(lip+4.148-.039*inner/lak17::tailHalf);
    return {{leading-d*.25,y*side,lak17::tailZ+.004*t*t},
            {1,0,0},{0,0,1},d,.148-.028*u,0,hinge};
}
Section fin(double h) {
    // Fin fillet and rudder post measured in Fig. 2.2.2_01. The trailing
    // edge is plumb and the hinge slopes aft towards the tailplane.
    double z=h-lak17::axis;
    double t=std::clamp((z-.171)/.929,0.,1.);
    // Concave tangent between the boom and the swept fin. A linear
    // extension of the fin would leave a ledge above the tail wheel.
    double r=std::clamp((z-.075)/.096,0.,1.);
    double fillet=.139*(1.-std::sqrt(std::max(0.,1.-(1.-r)*(1.-r))))+.026*r*(1.-r);
    double leading=ship::mix(-3.369,-3.677,t)+fillet;
    double trailing=ship::nose-6.555;
    double hinge=-3.998-.086*std::max(0.,z);
    double c=leading-trailing;
    return {{leading-.25*c,0,h},{1,0,0},{0,1,0},c,
            (.123-.015*t)*(c-fillet)/c,0,(leading-hinge)/c};
}
enum class Foil {Main,Stabiliser,Fin};
constexpr int joint=21,sectionCount=29;
using Fractions=std::array<double,sectionCount>;
Fractions sampleSection(double h,double slot=.468){
    // Adapt sample density to the hinge. No crossed triangles when the
    // aileron tapers to a few centimetres wide near the winglet.
    double a=slot-.038,b=slot+.038;
    return {0,.0017,.0065,.016,.032,.055,.086,.122,.167,.22,.273,.332,
            ship::mix(.332,a,.50),a-.005,a,b,b+.005,ship::mix(b+.005,h-.030,.33),
            ship::mix(b+.005,h-.030,.67),h-.030,h-.003,h,h+.003,
            ship::mix(h,1.,.14),ship::mix(h,1.,.31),ship::mix(h,1.,.5),
            ship::mix(h,1.,.72),ship::mix(h,1.,.91),1.};
}
// Loft fixed and rotating parts with the same sectional sampling. Sealed end
// faces keep the differential motion visible in the spanwise joints.
template<size_t N>
void loft(Builder& b,const double (&stations)[N],Foil foil,int side,double deflection,bool moving) {
    bool main=foil==Foil::Main,vertical=foil==Foil::Fin;

    Vertex skins[2][sectionCount]{};
    A trailing[2]{};
    for(size_t j=0;j<N;++j){
        double y=stations[j];
        Section row=main?wing(y,side,b.f):(vertical?fin(y):tail(y,side));
        double slot=main?std::clamp(.369/row.chord,.431,.565):.468;
        const auto u=sampleSection(row.hinge,slot);
        double mid=j?.5*(y+stations[j-1]):y;
        A tint=white;
        bool diag=main&&b.diagnostics>0&&b.diagnostics<=5&&mid<ship::aileronEnd;
        if(main){
            if((mid>.318&&mid<.324)||(mid>5.497&&mid<5.503))tint=steel*1.23;
            if(diag)tint=b.colourAt(mid,side);
        }
        A edge[2]{};
        for(int s=0;s<2;++s) {
            A pts[sectionCount];
            double face=s?-1.:1.;
            for(int k=0;k<sectionCount;++k){
                pts[k]=row.at(u[k],face,deflection);
                if(vertical&&j==0){
                    // Lower rudder tapers *up* to the trailing edge.
                    const double q=std::clamp((u[k]-.62)/.38,0.,1.);
                    pts[k].z-=.053*std::min(u[k]/.62,1.)*(1.-q);
                }
                if(vertical&&j==N-1)pts[k].z+=.036*std::clamp((u[k]-.56)*4.,0.,1.);
            }
            edge[s]=pts[sectionCount-1];
            Vertex prev{},old{};
            for(int k=0;k<sectionCount;++k){
                A n=k?row.normal(pts[std::min(k+1,sectionCount-1)]-pts[k-1],face):row.fore;
                double ao=1;
                if(main){
                    double root=std::clamp((.74-y)*2.35,0.,1.);
                    ao-=(s?.21:.145)*root*root;
                } else if(vertical){
                    ao-=.115*sq(std::clamp((y-1.086)/.276,0.,1.));
                    // Project the sunward tailplane onto the fin. The
                    // opposite face only receives ambient occlusion.
                    if(y<lak17::tailZ&&!b.clearCoat&&b.diagnostics!=-1&&b.sun.z>.05&&n.dot(b.sun)>0){
                        auto hit=pts[k]+b.sun*((lak17::tailZ-pts[k].z)/b.sun.z);
                        double span=std::abs(hit.y);
                        if(span<lak17::tailHalf){
                            auto plane=tail(span,1);
                            double d=plane.centre.x-hit.x,c=plane.chord;
                            double edge=std::min({d+.25*c,.75*c-d,lak17::tailHalf-span});
                            ao-=.35*std::clamp(.5+edge*6.2,0.,1.)*std::min(1.,3.*n.dot(b.sun));
                        }
                    }
                } else ao-=.11*sq(std::max(0.,1-y/.21));
                Vertex cur=b.point(pts[k],n,white*ao);
                if(j&&k){
                    A shade=tint;
                    if(moving&&(k==joint||k==joint+1))shade=k==joint?seam:steel;
                    if(moving&&(j==1||j==N-1)&&k>joint)shade=tint*.90;
                    if(vertical&&(k==joint||k==joint+1))shade=A{.796,.692,.557};
                    if(main&&s==0&&mid>lak17::brake0&&mid<lak17::brake1){
                        if(k==14||k==16)shade=seam;
                        if(k==15)shade=b.f.surfaces.brake>.002 ? soot:tint*.965;
                    }
                    b.paintedQuad(old,skins[s][k],cur,prev,shade);
                }
                prev=cur;old=skins[s][k];skins[s][k]=cur;
            }
        }
        // Close the finite trailing edge. At the leading edge the two
        // skins already coincide, so the first end cap is one triangle.
        if(j){
            A normal=row.fore*(-cos(deflection))-row.up*sin(deflection);
            b.panel(trailing[0],trailing[1],edge[1],edge[0],normal,vertical?gel:tint*.90);
        }
        trailing[0]=edge[0];trailing[1]=edge[1];
        if(j==0||j==N-1){
            bool end=j==N-1&&((!main&&!vertical&&y==lak17::tailHalf)||y==ship::halfSpan);
            A shade=end?gel:(moving&&!vertical?steel:white);
            A normal=vertical?A{0,0,1}:row.up.cross(row.fore)*side;
            if(j==0)normal=normal*-1;
            const bool movingJoin=(moving&&!vertical&&!end)||(!main&&!vertical&&j==0&&y>0);
            for(int k=movingJoin?joint:0;k<sectionCount-1;++k){
                auto cap=[&](int s,int i){
                    auto v=skins[s][i];
                    v.n=rgb(b.world(normal));
                    v.c=rgb(product(cockpit::point(v.c),shade));
                    return v;
                };
                if(k)b.quad(cap(0,k),cap(1,k),cap(1,k+1),cap(0,k+1));
                else b.tri(cap(0,k),cap(1,k+1),cap(0,k+1));
            }
        }
    }
}

// Two staggered blades emerge from the slot, retaining their own depths as
// the parallelogram opens. Only the cap follows the entire travel. Each
// pedestal has an inclined lift arm and a short link driving the lower blade.
void spoiler(Builder& b,int side) {
    double travel=std::clamp(b.f.surfaces.brake,0.,1.);
    if(travel<=.002)return;
    const double rise=.176*travel;
    constexpr int n=13;
    constexpr A signal{.926,.161,.074};
    auto r=wing(lak17::brake0,side,b.f);
    for(int i=1;i<=n;++i){
        double y=ship::mix(lak17::brake0,lak17::brake1,double(i)/n);
        auto s=wing(y,side,b.f);
        auto band=[&](double x,double lo,double hi,A paint){
            if(hi<=0)return;
            auto a=r.at(.369/r.chord+x-.468,1),c=s.at(.369/s.chord+x-.468,1);
            lo=std::max(.0,lo);
            b.panel(a+r.up*lo,c+s.up*lo,c+s.up*hi,a+r.up*hi,r.fore,paint);
        };
        for(int j=0;j<2;++j){
            double h=(j?1.:.52)*rise-.007;
            double x=j?.457:.481;
            band(x,h-.073,h-.068,midnight);
            band(x,h-.068,h-.009,signal*(j?1.:.82));
            band(x,h-.009,h-.005,signal*.67);
            band(x,h-.005,h,steel*.65);
        }
        auto a=r.at(.369/r.chord-.038,1)+r.up*rise,c=s.at(.369/s.chord-.038,1)+s.up*rise;
        auto d=s.at(.369/s.chord+.038,1)+s.up*rise,e=r.at(.369/r.chord+.038,1)+r.up*rise;
        b.panel(a,c,d,e,r.up,white);
        auto z=r.up*std::min(rise,.0085);
        b.panel(a-z,c-z,c,a,r.fore,steel);
        b.panel(e,d,d-z,e-z,r.fore*-1,seam);
        if(i==1)b.panel(e-z,a-z,a,e,{0,-double(side),0},seam);
        if(i==n)b.panel(c-z,d-z,d,c,{0,double(side),0},seam);
        r=s;
    }
    if(rise<.013)return;
    for(int j:{-1,1}){
        double y=2.20+j*.512;
        double offset=std::sqrt(.207*.207-sq(rise-.008));
        auto bottom=wing(y,side,b.f),top=wing(y-j*offset,side,b.f);
        A a=bottom.at(.369/bottom.chord-.026,1),c=top.at(.369/top.chord-.026,1)+top.up*(rise-.008),p=(a+c)*.5;
        A d=bottom.at(.369/bottom.chord+.024,1);
        b.tube(a,c,.007,midnight,6);
        b.tube(d,p,.005,steel,6);
        for(auto q:{a+bottom.up*.005,p,c}){
            b.oval(q,{.009,.012,.012},steel,7,4);
            b.oval(q+bottom.fore*.009,{.002,.0055,.0055},midnight,6,3);
        }
    }
}

void rootFairing(Builder&,int,bool);
void wings(Builder& b,bool pilot){
    constexpr double root[]={.165,.24,.318,.324,lak17::flap0};
    constexpr double socket[]={.318,.324,lak17::flap0};
    constexpr double flap[]={lak17::flap0,.386,.5625,1.125,1.2,lak17::brake0,1.6875,2.25,2.8125,
                             lak17::brake1,3.375,3.796,lak17::split};
    constexpr double outer[]={lak17::split,3.808,3.9375,4.50,4.60,5.0625,5.497,lak17::join,
                      5.503,5.625,6.1875,6.50,6.75,7.3125,7.875,8.,8.18,8.4375,8.66,8.80,8.846,lak17::outer};
    constexpr double tip[]={lak17::outer,lak17::returnStart,8.875,8.90,8.925,8.937,8.945,
                            8.954,8.962,8.970,8.978,8.990,8.995,8.997,8.999,ship::halfSpan};
    for(int side:{-1,1}){
        if(pilot)loft(b,socket,Foil::Main,side,0,false);
        else loft(b,root,Foil::Main,side,0,false);
        loft(b,flap,Foil::Main,side,b.f.surfaces.flap,true);
        loft(b,outer,Foil::Main,side,side>0?b.f.surfaces.right:b.f.surfaces.left,true);
        loft(b,tip,Foil::Main,side,0,false);
        rootFairing(b,side,pilot);
        spoiler(b,side);
        // The small wheel and gelcoat shoe sit below the outboard joint.
        auto tipRoot=wing(8.80,side,b.f);
        A shoe=tipRoot.at(.51,-1)-tipRoot.up*.006;
        b.oval(shoe,{.069,.019,.018},white*.925,12,6);
        b.oval(shoe-tipRoot.up*.01,{.023,.009,.023},soot,10,6);
        b.oval(shoe-tipRoot.up*.01,{.011,.010,.011},steel,8,4);
    }
}
void empennage(Builder& b){
    constexpr double span[]={.0,.035,.29,.64,.93,1.06,1.105,1.108};
    constexpr double ends[]={1.108,1.123,1.145,1.16,1.178,1.189,1.20,1.210,1.216,1.219,lak17::tailHalf};
    constexpr double upright[]={.251,.274,.301,.325,.327,.33,.337,.351,.369,.39,.41,.421,.53,.69,.80,.90,1.,
                                 1.08,1.18,1.25,1.30,1.328,1.345,1.353,1.368};
    loft(b,upright,Foil::Fin,1,-b.f.surfaces.rudder,true);
    for(int side:{-1,1}){
        loft(b,span,Foil::Stabiliser,side,b.f.surfaces.elevator,true);
        loft(b,ends,Foil::Stabiliser,side,0,false);
    }
}

// The cockpit joins a long, gently waisted tail cone. Outside the blown
// canopy the crown and belly radii vary independently. The front deck soon
// regains a round section after the slant cut at the bottom of the screen.
struct Ring {
    double x,w,rail,top,keel;
    A at(double t,int side) const {
        double c=cos(t),h=(c>=0?top-rail:rail-keel);
        return {x,side*w*sin(t),rail+h*c};
    }
    A normal(double t,int side,A along) const {
        double c=cos(t),h=(c>=0?top-rail:rail-keel);
        A tangent{0,side*w*c,-h*sin(t)};
        return along.cross(tangent).unit()*side;
    }
};
constexpr Ring cap(int i,double bottom) {
    auto a=shell18::canopy[i];
    return {PilotHead::eye.x+a.x,a.halfWidth,
            a.rim-PilotHead::eye.z,a.crown-PilotHead::eye.z,bottom};
}
// Crown and keel from AMM 2.2.2_01. Breadths follow the plan view.
// Round boom on the 250 mm datum, independent radii through the pod.
// The FES spinner is an owner-photo fit to the last three body sections.
constexpr Ring hull[]={
    {-4.243,.004,.256,.266,.246}, {-4.229,.018,.255,.270,.240},
    {-4.187,.034,.258,.284,.235}, {-4.105,.047,.256,.294,.218},
    {-3.976,.051,.249,.303,.195}, {-3.807,.055,.248,.306,.190},
    {-3.550,.060,.247,.311,.183}, {-3.250,.066,.246,.318,.174},
    {-2.850,.078,.249,.336,.162}, {-2.460,.091,.249,.348,.150},
    {-2.090,.105,.249,.359,.139}, {-1.760,.115,.249,.368,.130},
    {-1.470,.126,.249,.377,.121}, {-1.180,.137,.247,.387,.106},
    {-.930,.152,.242,.407,.077},  {-.690,.177,.233,.434,.031},
    {-.460,.207,.225,.468,-.022}, {-.240,.239,.225,.506,-.081},
    {-.079,.260,.228,.530,-.121}, {.070,.277,.229,.546,-.154},
    cap(0,-.176),cap(1,-.211),cap(2,-.246),cap(3,-.258),cap(4,-.260),
    cap(5,-.258),cap(6,-.248),cap(7,-.230),cap(8,-.200),cap(9,-.173),
    cap(10,-.156),
    {2.123,.117,-.026,.109,-.135},{2.160,.106,-.029,.084,-.123},
    {2.180,.095,lak17::inlet,.071,-.113}, {2.195,.089,lak17::inlet,.060,-.108},
    {2.210,.082,lak17::inlet,.051,-.103}, {2.230,.071,lak17::inlet,.039,-.096},
    {2.248,.058,lak17::inlet,.027,-.086}, {2.261,.045,lak17::inlet,.014,-.074},
    {2.268,.032,lak17::inlet,.002,-.062},{ship::nose,.022,lak17::inlet,-.008,-.052}
};
constexpr int nHull=sizeof(hull)/sizeof(*hull),aftGlass=20,frontGlass=29;
Ring ring(double x){
    if(x<=hull[0].x)return hull[0];
    int i=1;
    while(i<nHull && hull[i].x<x)++i;
    if(i==nHull)return hull[nHull-1];
    auto a=hull[i-1],b=hull[i];
    auto fit=[&](double Ring::*m){
        return shell18::blend(hull[std::max(i-2,0)],a,b,hull[std::min(i+1,nHull-1)],
                              (x-a.x)/(b.x-a.x),m);
    };
    Ring q{x,fit(&Ring::w),fit(&Ring::rail),fit(&Ring::top),fit(&Ring::keel)};
    if(x>=hull[aftGlass].x&&x<=hull[frontGlass].x){
        auto g=shell18::at(x-PilotHead::eye.x);
        q.w=g.halfWidth;q.rail=g.rim-PilotHead::eye.z;q.top=g.crown-PilotHead::eye.z;
    }
    return q;
}
// Project a point vertically down the side of the pod, matching either of
// the two ellipse radii used in the mould. This also locates the lettering.
A flank(double x,double z,int side,double distance=0){
    auto r=ring(x);
    double height=z>r.rail?r.top-r.rail:r.rail-r.keel;
    return {x,side*(distance+r.w*std::sqrt(std::max(0.,1-sq((z-r.rail)/height)))),z};
}
void rootFairing(Builder& b,int side,bool pilot){
    // A sequence of quarter rounds, each one normal to its chordwise
    // tangent, grows out of the loft and terminates on the loaded skin.
    auto u=sampleSection(wing(.324,side,b.f).hinge,.504);
    for(double face:{1.,-1.}){
        Vertex last[6]{};
        for(int k=0;k<sectionCount;++k){
            double x=u[k],rear=std::clamp((x-.57)/.19,0.,1.);
            double reach=ship::mix(.355,.338,rear);
            auto sec=wing(reach,side,b.f);
            A p=sec.at(x,face);
            auto along=sec.at(std::min(1.,x+.001),face)-sec.at(std::max(0.,x-.001),face);
            auto n=k?sec.normal(along,face):sec.fore;
            double z=std::max(0.,1.-std::max(0.,x-.83)/.17);
            double r=ship::mix(.034,.020,rear)*z;
            Vertex prev{},old{};
            for(int i=0;i<=5;++i){
                double t=pi*.5*i/5;
                A raised=p+n*(r*(1-sin(t))-.00035);
                raised.x-=.117*sq(std::max(0.,(x-.62)/.38))*(1-sin(t));
                A root=flank(raised.x,raised.z,side,pilot?.012:-.0025);
                A pos=raised+(root-raised)*cos(t);
                // Clip the inboard lip behind the pilot-view cockpit liner.
                if(pilot)pos.y=side*std::max(.258,side*pos.y);
                A normal=(A{-.102,double(side),-.125}*cos(t)+n*sin(t)).unit();
                auto v=b.point(pos,normal,white*(.79+.045*sin(t)));
                if(i&&k)b.quad(old,last[i],v,prev);
                old=last[i];last[i]=v;prev=v;
            }
        }
    }
}

struct Sample {
    Ring a,lo,hi;
    Sample(double x):a(ring(x)),lo(ring(x-.001)),hi(ring(x+.001)) {}
    A normal(double t,int s)const{return a.normal(t,s,hi.at(t,s)-lo.at(t,s));}
};
Vertex bodyPoint(Builder& b,A p,A normal,A colour=white) {
    double shade=1;
    if(p.x>-.83&&p.x<.45&&std::abs(p.y)>.09){
        double d=std::abs(p.z-.300);
        double span=std::clamp((.44-std::abs(p.x+.064))/.087,0.,1.);
        shade-=span*.19*std::clamp((.155-d)/.09,0.,1.);
    }
    if(p.x<-3.31&&p.z>.279)
        shade-=.12*std::clamp((.091-std::abs(p.y))/.062,0.,1.);
    return b.point(p,normal,colour*shade);
}

// Two narrow curved doors follow the original belly mould. Their actual
// opening is cut in the skin, including in intermediate positions.
constexpr double bayRear=-.107,bayFront=.437,doorEdge=pi-.405;
constexpr int doorRows=4;
constexpr int upperCount=24, lowerCount=14;
// Cache the rails and hooped stations independently of the moving aircraft.
// The interior rig supplies the actual transparent pane. Its twenty-four
// stations per quadrant coincide with the swept boundaries here.
constexpr int backCount=2*aftGlass,frontCount=2*(nHull-frontGlass-2);
constexpr int backRows=6,frontRows=8,endAft=backCount+backRows+2;
constexpr int upperLength=endAft+frontRows+frontCount+4;
struct OuterMould {
    struct Point {A p,n,coat;};
    Point samples[upperCount+1][upperLength]{};
    OuterMould(){
        for(int k=0;k<=upperCount;++k){
            double t=pi*.5*k/upperCount;
            double aft=PilotHead::eye.x+shell18::rearCut(t);
            double nose=PilotHead::eye.x+shell18::frontCut(t);
            int i=0;
            auto step=[&](double x,A coat){
                Sample r(x);
                samples[k][i++]={r.a.at(t,1),r.normal(t,1),coat};
            };
            for(int j=0;j<=backCount;++j){
                int l=j/2;
                step(j&1?.5*(hull[l].x+hull[l+1].x):hull[l].x,white);
            }
            for(int j=1;j<=backRows;++j)step(ship::mix(hull[aftGlass].x,aft-.010,double(j)/backRows),white);
            step(aft-.006,seam);step(aft,midnight);
            step(nose,midnight);step(nose+.006,seam);step(nose+.010,white);
            for(int j=1;j<=frontRows;++j)step(ship::mix(nose+.010,hull[frontGlass+1].x,double(j)/frontRows),white);
            for(int j=1;j<=frontCount;++j){
                int l=frontGlass+1+j/2;
                step(j&1?.5*(hull[l].x+hull[l+1].x):hull[l].x,white);
            }
        }
    }
};
const OuterMould& mould(){static const OuterMould result;return result;}
constexpr double hookRear=lak17::hookX-.051,hookFront=lak17::hookX+.044;
#include "TowFittings.hpp"
void lowerShell(Builder& b,int side){
    Vertex last[lowerCount+doorRows+1]{};
    // Share upper stations to avoid T-junctions at the two slant cuts.
    // Extra stations establish the two edges of the wheel bay.
    static const auto samples=[]{
        std::vector<Sample> out;
        auto emit=[&](double x){
            for(double edge:{bayRear,bayFront,hookRear,hookFront})
                if(!out.empty()&&out.back().a.x<edge&&x>edge)out.emplace_back(edge);
            out.emplace_back(x);
        };
        const auto& row=mould().samples[upperCount];
        for(int i=0;i<=endAft;++i)emit(row[i].p.x);
        for(int i=1;i<18;++i)emit(ship::mix(row[endAft].p.x,row[endAft+1].p.x,i/18.));
        for(int i=endAft+1;i<upperLength;++i)emit(row[i].p.x);
        return out;
    }();
    for(size_t j=0;j<samples.size();++j){
        const auto& a=samples[j];
        double x=a.a.x;
        bool opening=x>bayRear&&x<=bayFront;
        Vertex prev{},old{};
        for(int k=0;k<=lowerCount+doorRows;++k){
            double t=k<=lowerCount?ship::mix(pi*.5,doorEdge,double(k)/lowerCount):
                                    ship::mix(doorEdge,pi,double(k-lowerCount)/doorRows);
            auto v=bodyPoint(b,a.a.at(t,side),a.normal(t,side));
            bool cut=x>hookRear&&x<=hookFront&&k==lowerCount+doorRows;
            if(j&&k&&!cut&&!(opening&&k>lowerCount))b.quad(old,last[k],v,prev);
            old=last[k];prev=v;last[k]=v;
        }
    }
}
void upperShell(Builder& b,int side) {
    const auto& shape=mould();
    Vertex previous[upperLength]{};
    for(int k=0;k<=upperCount;++k){
        Vertex prev{},old{};
        for(int i=0;i<upperLength;++i){
            auto q=shape.samples[k][i];
            q.p.y*=side;q.n.y*=side;
            auto v=bodyPoint(b,q.p,q.n,q.coat);
            if(k&&i&&i!=endAft+1)b.quad(old,previous[i],v,prev);
            old=previous[i];previous[i]=v;prev=v;
        }
    }
}
void fuselage(Builder& b) {
    for(int s:{-1,1}){
        upperShell(b,s);
        lowerShell(b,s);
        auto edge=[&](double t,double d){return ring(PilotHead::eye.x+d).at(t,s);};
        auto hoop=[&](double t,bool front){return edge(t,front?shell18::frontCut(t):shell18::rearCut(t));};
        for(bool front:{false,true}){
            A p=hoop(0,front);
            for(int k=1;k<=upperCount;++k) {
                auto q=hoop(k*pi*.5/upperCount,front);
                b.tube(p,q,.003,midnight,5);
                auto joint=[&](double t){
                    // Roll the painted flange into the lowered joint along
                    // the canopy sill, tangent at the ends of both sweeps.
                    double w=std::clamp((t-pi*.34)/(.16*pi),0.,1.);
                    double a=.5*pi*w*w*(3-2*w);
                    double d=front?shell18::frontCut(t)+.024*cos(a):shell18::rearCut(t)-.024*cos(a);
                    A v=edge(t,d);
                    if(w>0)return flank(v.x,v.z-.039*sin(a),s,.0012);
                    return v+A{0,.001*s*sin(t),.001*cos(t)};
                };
                A c=joint((k-1)*pi*.5/upperCount),d=joint(k*pi*.5/upperCount);
                b.tube(c,d,.00125,A{.639,.636,.623},4);
                A inset{front?.013:-.013,-.007*s,-.016};
                b.panel(p,q,q+inset,p+inset,A{front?-1.:1.,-.1*s,.07}.unit(),soot);
                if(!front)b.panel(p+inset,q+inset,{q.x+inset.x,q.y+inset.y,.154},
                                            {p.x+inset.x,p.y+inset.y,.154},{1,0,0},midnight*.58);
                else b.panel(p+inset,q+inset,{q.x-.14,q.y*.88,.031},{p.x-.14,p.y*.88,.031},
                             A{-.8,-.4*s,.3}.unit(),soot);
                p=q;
            }
        }
        double a=shell18::rearCut(pi*.5),c=shell18::frontCut(pi*.5);
        A p=edge(pi*.5,a);
        auto joint=[&](A p){
            auto u=flank(p.x,p.z-.039,s,.0012);
            return u;
        };
        for(int i=1;i<=18;++i){
            A q=edge(pi*.5,ship::mix(a,c,i/18.));
            b.tube(joint(p),joint(q),.00135,A{.639,.636,.623},4);
            b.tube(p,q,.0055,midnight,5);
            A down{0,s*.016,.045};
            b.panel(p,q,q-down,p-down,{0,0,1},soot);
            p=q;
        }
    }
    b.oval({-3.956,0,1.389},{.077,.019,.014},white,14,7,-.26);
    b.oval({-4.242,0,.255},{.003,.007,.012},white,6,4);
}

#include "AircraftMarkings.hpp"

// A view through the canopy should reveal the same controls and cockpit
// as the pilot sees. Retain the relevant parts of the cockpit rig above
// the footwell and turn atlas-backed surfaces into plain materials. Their
// low-contrast colours preserve relief when a gauge is only a pixel wide.
struct Cabin {
    std::vector<cockpit::Part> parts;
    Cabin() {
        for(const auto& src:cockpit::asset().parts){
            if(std::string(src.name)=="Canopy hoop")continue;
            bool gauge=std::string(src.name)=="Flight instruments and controls";
            bool inside=src.joint!=cockpit::dvHardware&&src.joint!=cockpit::scoopLeaf&&std::string(src.name)!="Ventilation hatch"&&std::string(src.name)!="Yaw string tape";
            bool lower=std::string(src.name)=="Cockpit shell and seat"||std::string(src.name).find("thigh")!=std::string::npos;
            auto &dst=parts.emplace_back(cockpit::Part{src.name,src.joint,src.pivot,{}});
            for(size_t j=0;j<src.mesh.size();j+=3){
                auto v=src.mesh.data()+j;
                bool pane=cockpit::isGlass(src.joint);
                if(!pane&&!lower&&std::max({v[0].p.z,v[1].p.z,v[2].p.z})<-.418)continue;
                A a=cockpit::point(v[0].p),e=cockpit::point(v[1].p),c=cockpit::point(v[2].p);
                auto face=(e-a).cross(c-a);
                if(face.dot(face)<1e-21)continue;
                face=face.unit();
                if(face.dot(A{0,.29,-.11}-a)<0)face=face*-1;
                for(int k=0;k<3;++k){
                    auto pt=v[k];
                    if(inside&&!pane){
                        // The interior tub has a generous flange behind the
                        // visible sill. Trim the concealed side of that flange
                        // inside the elliptical exterior without altering view
                        // controls or the external tuft and window.
                        auto shell=ring(PilotHead::eye.x+pt.p.y);
                        double z=std::clamp(pt.p.z-PilotHead::eye.z,shell.keel+.010,shell.top-.007);
                        pt.p.z=float(z+PilotHead::eye.z);
                        float w=float(std::max(.0,flank(shell.x,z,1,-.008).y));
                        pt.p.x=std::clamp(pt.p.x,-w,w);
                    }
                    auto n=cockpit::point(pt.n);
                    if(pt.kind==3){
                        if(gauge){
                            auto uv=pt.n;
                            pt.c=rgb(uv.y<.56f&&uv.x<.30f?A{.19,.29,.29}:soot);
                        }
                        if(src.joint==cockpit::stick)pt.c=rgb(A{.196,.21,.238});
                        n=face;
                    }
                    if(n.dot(n)<.2)n=face;
                    pt.n=rgb(n.unit());
                    pt.kind=pane?5:2;
                    dst.mesh.push_back(pt);
                }
                // The shallower keel can project two hidden tub vertices
                // to the same point. Discard collapsed facets at asset build.
                auto first=dst.mesh.size()-3;
                auto vertex=[&](int i){return cockpit::point(dst.mesh[first+i].p);};
                auto cross=(vertex(1)-vertex(0)).cross(vertex(2)-vertex(0));
                if(cross.dot(cross)<1.e-21)dst.mesh.resize(first);
            }
        }
    }
};
A bodyPoint(A point){
    return {PilotHead::eye.x+point.y,point.x,point.z-PilotHead::eye.z};
}
cockpit::Linkage linkages(const Flight& f){
    auto d=f.surfaces;
    cockpit::Linkage c;
    c.stick=std::clamp((d.left-d.right)/(35*ship::rad),-1.,1.);
    c.pull=std::clamp(-d.elevator/((d.elevator<0?17.5:15.)*ship::rad),-1.,1.);
    c.brake=d.brake;c.gear=d.gear;
    c.flap=d.flap/ship::flapAngle(1);
    c.rudder=d.rudder/ship::rudder(1.);
    c.pilotPose(f.pilot);
    c.instruments(f);
    return c;
}
void cabin(Builder& b,bool pane,bool fixed=false,cockpit::HandRanges* hands=nullptr){
    static const Cabin room;
    auto c=linkages(b.f);
    cockpit::pilot::Contact support(c,b.f.pilot,1);
    auto emit=[&](const cockpit::Part& p,cockpit::HandRanges* spans=nullptr){
        bool skin=cockpit::isDenim(p.joint);
        auto legs=skin?cockpit::legPose(cockpit::legSide(p.joint),c.rudder,c.kneeShift(cockpit::legSide(p.joint))):cockpit::LegPose{};
        auto t=cockpit::pose(p,c);
        auto surface=[&](const Vertex& v){
            auto z=cockpit::point(v.p);
            auto a=bodyPoint(skin?support.press(legs.cloth(z)):t.pointAt(z));
            auto n=t.vector(cockpit::point(v.n)).unit();
            A nw=b.world({n.y,n.x,n.z});
            auto col=cockpit::point(v.c);
            if(pane)col=glass;
            else if(b.diagnostics!=-1){
                double sun=std::max(.0,A{n.y,n.x,n.z}.dot(b.sun));
                col=col*(.81+.08*n.z+.22*sun);
            }
            return Vertex{rgb(b.world(a-b.eye)),rgb(nw),rgb(col),pane?5.f:2.f};
        };
        // The forward/starboard swap and the world transform cancel
        // each other's handedness. Both render passes are double sided.
        // Keep the original mirrored Manus indices for these two spans.
        size_t i=0,base=b.m.size();
        auto triangles=[&](size_t end){
            for(;i<end;i+=3)
                b.tri(surface(p.mesh[i]),surface(p.mesh[i+1]),surface(p.mesh[i+2]));
        };
        if(spans)for(unsigned n=0;n<spans->used;n++){
            auto& hand=spans->spans[n];
            triangles(hand.first);
            for(size_t end=hand.first+hand.count;i<end;++i)b.m.push_back(surface(p.mesh[i]));
            hand.first+=base;
        }
        triangles(p.mesh.size());
    };
    for(auto& p:room.parts)
        if(cockpit::isGlass(p.joint)==pane&&(p.joint==cockpit::fixed)==fixed)emit(p);
    if(!pane&&!fixed){
        thread_local cockpit::Part tuft{"Yaw string",cockpit::fixed,{},{}};
        tuft.mesh.clear();
        cockpit::yarn(tuft,b.f);
        emit(tuft);
        emit(cockpit::occupant(c,b.f.pilot,nullptr,cockpit::pilot::standaloneScratch(),hands),hands);
    }
}

// Radial cuts through tyre shoulder, hub lip and recessed brake drum. Each
// pair is (lateral distance from centre plane, rolling radius), in multiples
// of the wheel radius. Angular phase is shared by both sides of the tyre.
void wheel(Builder& b,A centre,double radius,int sides,bool main) {
    constexpr A rubber{.067,.074,.083},tread{.11,.125,.128}, alloy{.776,.78,.752};
    struct Cut {double y,r;A paint;};
    constexpr Cut cuts[]{
        {0,1,tread},{.054,1,tread},{.067,.980,soot},{.083,.999,tread},
        {.135,.988,tread},{.154,.966,soot},{.168,.977,tread},{.210,.953,tread},
        {.266,.887,rubber},{.298,.793,rubber},{.303,.733,rubber},
        {.282,.637,rubber},{.249,.560,rubber},{.240,.514,rubber},
        {.263,.507,alloy},{.276,.472,steel},{.257,.436,alloy},
        {.152,.414,steel},{.144,.357,midnight},{.187,.322,steel},
        {.210,.231,steel},{.249,.220,alloy},{.255,.135,midnight},{.251,0,soot}
    };
    constexpr int K=sizeof(cuts)/sizeof(*cuts);
    for(int side:{-1,1}){
        Vertex last[K]{};
        for(int i=0;i<=sides;++i){
            double t=2*pi*i/sides;
            A radial{cos(t),0,sin(t)},across{0,double(side),0};
            Vertex prev{},old{};
            for(int k=0;k<K;++k){
                if(!main&&(k<7&&k>0))continue;
                auto p=cuts[k];
                auto a=cuts[std::max(0,k-1)],c=cuts[std::min(K-1,k+1)];
                auto n=(radial*(c.y-a.y)+across*(a.r-c.r)).unit();
                A paint=p.paint;
                if(main&&k>=14&&k<=20)paint=A{.690,.166,.115}*(k<17?1.:.77);
                auto v=b.point(centre+(radial*p.r+across*p.y)*radius,n,paint);
                if(i&&k){
                    b.tri(old,last[k],prev);
                    if(k<K-1)b.tri(last[k],v,prev);
                }
                old=last[k];last[k]=v;prev=v;
            }
        }
        if(main)for(int i=0;i<6;++i){
            double a=2*pi*i/6;
            A p=centre+A{cos(a)*.289,side*.203,sin(a)*.289}*radius;
            b.oval(p,{.005,.004,.005},midnight,6,3);
        }
    }
}
void doors(Builder& b,double travel) {
    const double angle=1.497*std::min(1.,travel/.34);
    constexpr int nx=8;
    A hingeA=ring(bayRear).at(doorEdge,1),hingeB=ring(bayFront).at(doorEdge,1);
    for(int s:{-1,1}){
        A start=hingeA,end=hingeB;
        start.y*=s;end.y*=s;
        auto axis=(end-start).unit();
        auto rotate=[&](A p){
            return p*cos(angle)+axis.cross(p)*(s*sin(angle))+axis*(p.dot(axis)*(1-cos(angle)));
        };
        A last[doorRows+1]{},inside[doorRows+1]{};
        Vertex skin[doorRows+1]{};
        A whitewash{.925,.934,.922};
        for(int i=0;i<=nx;++i){
            Sample r(ship::mix(bayRear,bayFront,double(i)/nx));
            A before{},in{},back{};
            Vertex old{},prev{};
            for(int j=0;j<=doorRows;++j){
                double t=ship::mix(doorEdge,pi-.004,double(j)/doorRows);
                auto n=rotate(r.normal(t,s));
                auto p=start+rotate(r.a.at(t,s)-start);
                auto u=p-n*.0055;
                auto v=b.point(p,n,whitewash);
                if(j&&i) {
                    b.quad(old,skin[j],v,prev);
                    b.panel(back,inside[j],u,in,n*-1,steel*.62);
                }
                if(i&&(j==doorRows||!j)){
                    b.panel(last[j],p,u,inside[j],rotate({0,j?-double(s):double(s),0}),soot);
                    b.tube(last[j],p,.0019,seam,4);
                }
                if(j&&(!i||i==nx)){
                    b.panel(before,p,u,in,{i?1.:-1.,0,0},steel*.5);
                    b.tube(before,p,.0021,seam,4);
                }
                old=skin[j];prev=v;skin[j]=v;before=p;last[j]=p;
                back=inside[j];in=u;inside[j]=u;
            }
        }
        if(travel<=0)continue;
        for(double t:{.15,.72}){
            double x=ship::mix(bayRear,bayFront,t);
            auto pivot=ring(x).at(doorEdge,s);
            b.tube(pivot,pivot+A{.075,0,0},.006,steel,7);
            b.tube(pivot,pivot+rotate({0,-.063*s,-.014}),.0045,steel,5);
        }
        // The bay has side rails and a recessed roof.
        A in{0,0,.006},a=start+in,c=end+in;
        A d{bayRear,s*.098,.058},e{bayFront,s*.098,.058};
        b.panel(a,c,e,d,{0,-double(s),0},midnight*.62);
        b.panel(a,d,{d.x,0,d.z},{a.x,0,a.z-.036},{1,0,0},soot);
        b.panel(c,e,{e.x,0,e.z},{c.x,0,c.z-.036},{-1,0,0},soot);
        b.panel(d,e,{e.x,0,e.z},{d.x,0,d.z},{0,0,-1},soot);
    }
}
void tailWheel(Builder& b){
    wheel(b,{-3.762,0,.165},.080,20,false);
    for(int s:{-1,1}){
        b.oval({-3.762,.023*s,.192},{.088,.018,.050},white,13,6,.37);
        b.oval({-3.762,.031*s,.166},{.056,.012,.043},white,12,5,.37);
        b.oval({-3.762,.035*s,.165},{.010,.005,.010},steel,8,4);
    }
}
void landingGear(Builder& b){
    double g=std::clamp(b.f.surfaces.gear,0.,1.);
    doors(b,g);
    if(g<=0)return;
    // A quarter turn on a fixed trunnion carries the tyre into the bay.
    // The doors lead the wheel out and wait until it clears on retraction.
    constexpr A pivot{ship::gearPivotX-lak17::dx,0,ship::gearPivotZ-lak17::dz};
    A axle{ship::gearAxleX(g)-lak17::dx,0,ship::gearAxleZ(g)-lak17::dz};
    wheel(b,axle,.18,36,true);
    b.tube(axle-A{0,.080,0},axle+A{0,.080,0},.014,midnight,10);
    for(int s:{-1,1}){
        A off{0,.068*s,0},toe=axle+off,head=pivot+off;
        A arm=head-toe,across{0,.010*s,0},web=arm.cross({0,1,0}).unit()*.023;
        A p=toe+arm*.20,q=toe+arm*.83;
        b.tube(head,toe,.0115,steel,8);
        b.tube(head,p,.013,midnight,8);
        b.panel(p-web+across,q-web+across,q+web+across,p+web+across,{0,double(s),0},steel);
        b.panel(p+web-across,q+web-across,q-web-across,p-web-across,{0,-double(s),0},seam);
        for(int k:{-1,1}){
            A r=p+web*k,t=q+web*k;
            b.panel(r-across,t-across,t+across,r+across,web.unit()*k,steel*.86);
            b.tube(r,toe,.008,steel,6);
        }
        b.oval(toe,{.022,.013,.022},steel,10,6);
        b.oval(toe+across,{.010,.005,.010},midnight,6,4);
        A link=toe+arm*.42-A{0,0,.006};
        b.tube(link,{.014,.077*s,.01},.008,steel,7);
        b.oval(link+across,{.009,.005,.009},midnight,6,4);
    }
}

#include "AircraftFES.hpp"
#include "GrobAirframe.hpp"
void detail(Builder& b){
    foldedFES(b,true);
    for(int side:{-1,1})livery18::badges(b,side);
    for(int s:{-1,1}){
        auto port=flank(1.61,.019,s,.0006);
        b.oval(port,{.007,.004,.007},steel,8,4);
        b.oval(port+A{0,.003*s,0},{.002,.002,.002},soot,6,3);
    }
    tailWheel(b);
    // Rolled intake lip, recessed throat and dark plenum. Each ring is
    // joined to the last fuselage station, including the two half-seams.
    constexpr double radii[]={.022,.019,.017,.016,.016};
    constexpr double depth[]={0.,-.001,.0015,.006,.025};
    const A coat[]={white,white,seam,soot,midnight*.36};
    for(int k=0;k<48;++k){
        auto lip=[&](int i,double t){
            A axis{1,0,0},out{0,sin(t),cos(t)};
            A n=(axis*std::max(0.,1.-i*.25)+out*(.59-.56*i)).unit();
            return b.point(A{ship::nose-depth[i],0,lak17::inlet}+out*radii[i],n,coat[i]);
        };
        double t=pi*k/24,v=pi*(k+1)/24;
        for(int i=1;i<=4;++i)b.quad(lip(i-1,t),lip(i-1,v),lip(i,v),lip(i,t));
    }
    b.oval({ship::nose-.025,0,lak17::inlet},{.002,.017,.017},soot*.6,16,6);
    coupling::surround(b);
    boomProbe(b);
}

#include "AircraftPilot.hpp"

// Cache manufactured parts once in local axes. Many adjoining triangles
// share a vertex and material. Transform and shade those vertices once per
// frame, then expand into the renderer's non-indexed stream. Rig joints,
// rolling gear and flexible surfaces remain live. No distance-based swaps.
struct FixedParts {
    Mesh local;
    std::vector<uint32_t> indices;
    size_t shellEnd=0,paintEnd=0;
    size_t neckStart=0,neckEnd=0,headStart=0,headEnd=0,faceLocal=0;
    FixedParts(){
        Flight pose;pose.hdg=0;pose.setAxes();
        Mesh source;
        Builder flat(source,pose,{},-1);
        fuselage(flat);
        size_t shellLimit=source.size();
        detail(flat);
        crew18::seated(flat,neckStart,neckEnd);
        headStart=source.size();
        crew18::head(flat);
        headEnd=source.size();
        size_t paintedLimit=source.size();
        cabin(flat,false,true);
        // Retain hard edges even where positions coincide. Hash all packed
        // fields, including the normal and paint, then compare the full key.
        static_assert(sizeof(Vertex)==10*sizeof(uint32_t));
        size_t cap=1;
        while(cap<source.size())cap*=2;
        std::vector<uint32_t> slots(cap);
        indices.reserve(source.size());
        local.reserve(source.size()/3);
        for(size_t i=0;i<source.size();++i){
            if(i==shellLimit)shellEnd=local.size();
            if(i==paintedLimit)paintEnd=local.size();
            if(i==headStart)faceLocal=local.size();
            auto v=source[i];
            std::swap(v.p.x,v.p.y);
            std::swap(v.n.x,v.n.y);
            uint32_t words[10];std::memcpy(words,&v,sizeof(v));
            uint32_t h=2166136261u;
            for(uint32_t word:words)h=(h^word)*16777619u;
            uint32_t k=(h^(h>>16))&(cap-1);
            while(slots[k]&&std::memcmp(&local[slots[k]-1],&v,sizeof(v)))k=(k+1)&(cap-1);
            if(!slots[k]){
                local.push_back(v);
                slots[k]=uint32_t(local.size());
            }
            indices.push_back(slots[k]-1);
        }
    }
    void draw(Builder& b,Mesh& shaded,const FlightPortrait* head,cockpit::HandRanges* layout) const{
        shaded.resize(local.size());
        for(size_t i=0;i<local.size();++i){
            // No retained triangles depend on the standard head's vertices.
            if(head&&i==faceLocal)i=paintEnd;
            if(i>=local.size())break;
            auto& v=local[i];
            A p=cockpit::point(v.p),n=cockpit::point(v.n),paint=cockpit::point(v.c);
            if(i<paintEnd){
                if(i<shellEnd&&!b.clearCoat&&b.diagnostics!=-1&&p.x>-.83&&p.x<.45&&std::abs(p.y)>.09&&
                   b.sun.z>.06&&p.z<.296){
                    auto hit=p+b.sun*((.303-p.z)/b.sun.z);
                    double across=std::clamp((.48-std::abs(hit.x+.07))/.224,0.,1.);
                    double out=std::clamp((std::abs(hit.y)-.19)/.11,0.,1.);
                    paint=paint*(1.-.39*across*out*std::clamp(3.*n.dot(b.sun),0.,1.));
                }
                shaded[i]=b.point(p,n,paint);
            }else {
                if(b.diagnostics!=-1)paint=paint*(.81+.08*n.z+.22*std::max(0.,n.dot(b.sun)));
                shaded[i]={rgb(b.world(p-b.eye)),rgb(b.world(n)),rgb(paint),2};
            }
        }
        auto emit=[&](size_t first,size_t last){
            for(size_t i=first;i<last;++i)b.m.push_back(shaded[indices[i]]);
        };
        // Preserve exact transformed vertices and original triangle order in
        // both eye and light passes. Keep the software/export stream expanded.
        bool compact=layout&&layout->indexExterior;
        if(compact){
            layout->exterior={b.m.size(),shaded.size(),bool(head)};
            b.m.insert(b.m.end(),shaded.begin(),shaded.end());
            if(!head)return;
        }else{
            if(!head){emit(0,indices.size());return;}
            emit(0,neckStart);emit(neckEnd,headStart);emit(headEnd,indices.size());
        }

        // Aim into the coming turn and occasionally scan across the
        // horizon. The neck carries the movement, the collar stays seated.
        // Always derived from the flight clock, independent of frame rate.
        const auto& f=b.f;
        double t=f.time;
        double turn=.57*sin(f.bank)+.24*std::clamp(f.rollRate,-1.,1.);
        double yaw=std::clamp(turn+.092*sin(.79*t)+.039*sin(1.64*t+.7),-.59,.59);
        double pitch=std::clamp(.016*sin(1.84*t)-.13*f.pitch-.18*std::pow(.5+.5*sin(1.06*t-2.1),10.),-.214,.062);
        double counter=-.127*sin(f.bank);
        double cy=cos(yaw),sy=sin(yaw),cp=cos(pitch),sp=sin(pitch),cr=cos(counter),sr=sin(counter);
        A x{cy*cp,sy*cp,sp},lateral{-sy,cy,0},up{-sp*cy,-sp*sy,cp};
        A y=lateral*cr+up*sr,z=up*cr-lateral*sr;
        constexpr A pivot{.555,0.,.359};
        auto rotate=[&](A a){return x*a.x+y*a.y+z*a.z;};
        shaded.resize(head->mesh.size());
        for(size_t i=0;i<head->mesh.size();++i){
            const auto& v=head->mesh[i];
            A p=cockpit::point(v.p),n=cockpit::point(v.n);
            double a=std::clamp((p.z-.286)/.061,0.,1.);
            a=a*a*(3.-2.*a);
            p=p+(rotate(p-pivot)+pivot-p)*a;
            n=n+(rotate(n)-n)*a;
            shaded[i]={rgb(b.world(p-b.eye)),rgb(b.world(n)),v.uv,2.0625f};
        }
        if(compact){
            b.m.insert(b.m.end(),shaded.begin(),shaded.end());
            layout->exterior.count+=shaded.size();
        }else for(auto i:head->order)b.m.push_back(shaded[i]);
    }
};
const FixedParts& fixedParts(){
    static const FixedParts parts;
    return parts;
}
 } // namespace

std::vector<uint32_t> exteriorOrder(const FlightPortrait* head){
    auto& cache=fixedParts();
    auto& src=cache.indices;
    if(!head)return src;
    std::vector<uint32_t> order;
    order.reserve(src.size()+head->order.size());
    auto emit=[&](size_t a,size_t b){order.insert(order.end(),src.begin()+a,src.begin()+b);};
    emit(0,cache.neckStart);emit(cache.neckEnd,cache.headStart);emit(cache.headEnd,src.size());
    for(auto k:head->order)order.push_back(uint32_t(cache.local.size()+k));
    return order;
}

void grobGlass(Mesh& m,const Flight& f,Axis head,soaring::Sun sun){
    Axis eye{grob::eyeX+head.y+f.cgShift,grob::eyeY+head.x,-grob::eyeZ-head.z};
    Builder b(m,f,eye,0,sun);
    touringModel::canopy(b,true);
}
void cockpitRotor(Mesh& m,const Flight& f,Axis eye,soaring::Sun sun){
    Builder b(m,f,eye,0,sun);
    b.eye.x-=lak17::dx; b.eye.z-=lak17::dz;
    if(!sweeping(f.motor))return;
    // Composite the disc behind the canopy. The outer acrylic writes
    // depth itself, so appending it after the glass would hide it fully.
    auto end=m.size(),start=end;
    while(start>=3&&m[start-1].kind>=4.f)start-=3;
    disk(b,true);
    std::rotate(m.begin()+start,m.begin()+end,m.end());
}

void drawAircraft(Mesh& m,const Flight& f,Axis eyeBody,bool wingsOnly,int diagnostics,soaring::Sun sun) {
    thread_local Mesh scratch;
    drawAircraft(m,f,eyeBody,wingsOnly,diagnostics,sun,scratch);
}

void drawAircraft(Mesh& m,const Flight& f,Axis eyeBody,bool wingsOnly,int diagnostics,soaring::Sun sun,Mesh& scratch,cockpit::HandRanges* hands,const FlightPortrait* portrait,bool clearCoat) {
    Builder b(m,f,eyeBody,diagnostics,sun);
    b.clearCoat=clearCoat&&diagnostics==0;
    if(f.isGrob()){touringModel::draw(b,wingsOnly,portrait,scratch);return;}
    // One rigid transform for the fixed cache and every articulated part.
    b.eye.x-=lak17::dx; b.eye.z-=lak17::dz;
    size_t required=m.size()+3*(wingsOnly?14000:122000);
    if(m.capacity()<required)m.reserve(required);
    wings(b,wingsOnly);
    if(wingsOnly)return;
    empennage(b);
    fixedParts().draw(b,scratch,portrait&&portrait->available()&&diagnostics==0?portrait:nullptr,hands);
    blades(b);
    coupling::covers(b);
    landingGear(b);
    if(b.diagnostics<=0)livery18::registration(b);
    cabin(b,false,false,hands);
    // The shared hands are part of the articulated cabin.
    cabin(b,true);
    disk(b,false);
}

// Light-space caster independent of pilot visibility and the external
// camera cutaway. Reuse the actual flex, tip returns, control hinges and
// hull stations. The shadow map resolves about 2 cm, so omit paint, tiny
// fittings, interior parts and the extra ribs needed for smooth shading.
void ShipShadow::shapeOf(const Flight& f){
    shell.clear();shell.reserve(8400);
    if(f.isGrob()){touringModel::silhouette(shell,f);return;}
    auto vertex=[&](A p){
        return rgb(f.forward*(p.x+lak17::dx+f.cgShift)+f.right*p.y+f.up*(p.z+lak17::dz));
    };
    auto panel=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 d){
        shell.insert(shell.end(),{a,b,c,a,c,d});
    };
    auto foil=[&](auto& stations,auto section,double angle){
        Vec3 last[2][7]={};
        bool joined=false;
        for(double y:stations){
            Section r=section(y);
            const double u[]={0.,.06,.22,.40,.62,r.hinge,1.};
            for(int j=0;j<2;++j){
                Vec3 before{},prev{};
                for(int k=0;k<7;k++){
                    auto v=vertex(r.at(u[k],j?-1:1,angle));
                    if(k&&joined)panel(before,last[j][k],v,prev);
                    before=last[j][k];last[j][k]=v;prev=v;
                }
            }
            joined=true;
        }
    };
    constexpr double inner[]={0.,.38,1.2,2.2,3.2,lak17::split};
    constexpr double outer[]={lak17::split,4.6,5.5,6.5,7.25,8.,8.45,8.7,lak17::outer};
    constexpr double tip[]={lak17::outer,8.855,8.875,8.900,8.925,8.945,8.962,8.978,8.99,8.997,9.};
    constexpr double horizontal[]={0.,.40,.82,1.108};
    constexpr double ends[]={1.108,1.155,1.19,1.212,lak17::tailHalf};
    constexpr double vertical[]={.251,.303,.35,.42,.83,1.286,1.37};
    for(int side:{-1,1}){
        auto main=[&](double y){return wing(y,side,f);};
        auto aft=[&](double y){return tail(y,side);};
        foil(inner,main,f.surfaces.flap);
        foil(outer,main,side<0?f.surfaces.left:f.surfaces.right);
        foil(tip,main,0);
        foil(horizontal,aft,f.surfaces.elevator);
        foil(ends,aft,0);
        if(f.surfaces.brake>.002){
            Section a=main(lak17::brake0),b=main(lak17::brake1);
            auto x=a.at(.369/a.chord,1),y=b.at(.369/b.chord,1);
            double h=.176*f.surfaces.brake;
            panel(vertex(x),vertex(y),vertex(y+b.up*h),vertex(x+a.up*h));
        }
    }
    foil(vertical,fin,-f.surfaces.rudder);
    Vec3 last[16];
    for(int i=0;i<nHull;++i){
        Vec3 row[16];
        for(int k=0;k<16;k++)
            row[k]=vertex(hull[i].at(k*(pi/8.),1));
        for(int k=0;k<16;++k){
            int j=(k+1)%16;
            if(i)panel(last[k],last[j],row[j],row[k]);
        }
        std::copy(row,row+16,last);
    }
    auto tyre=[&](A axle,double r){
        A across{0,.285*r,0};
        A a=axle+A{r,0,0};
        for(int i=1;i<=16;++i){
            A b=axle+A{r*std::cos(i*pi/8.),0,r*std::sin(i*pi/8.)};
            panel(vertex(a-across),vertex(b-across),vertex(b+across),vertex(a+across));
            for(int side:{-1,1}){
                A c=axle+across*side;
                shell.insert(shell.end(),{vertex(c),vertex(b+across*side),vertex(a+across*side)});
            }
            a=b;
        }
    };
    tyre({-3.762,0,.165},.08);
    double g=std::clamp(f.surfaces.gear,0.,1.);
    if(g>0.)tyre({ship::gearAxleX(g)-lak17::dx,0,ship::gearAxleZ(g)-lak17::dz},.18);
}
