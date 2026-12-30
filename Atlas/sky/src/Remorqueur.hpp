#pragma once
// Included in airside after the shared mesh primitives. Coordinates are
// right, forward and up in metres. The cable-eye datum is shared with
// TowState. Cross sections follow the DR 400/180 R three-view (section
// 1.02) and the unfaired yellow Lasham tug seen from behind the wing.
namespace dr400 {
constexpr Paint jaune{235,194,52},carbon{26,27,30},gasket{42,43,43},tyreWall{48,48,50};
constexpr double breakAt=2.74,tip=4.36,track=towing::wheelTrack,base=towing::wheelBase;
constexpr double front=7.10-towing::tugArm;
constexpr double axis=.048,prop=front-.335,mainY=towing::mainWheelY;
constexpr double floor=-towHeight,top=2.23-towHeight;
constexpr V mainWheel{track*.5,mainY,floor+towing::mainTyre},noseWheel{0.,mainY+base,floor+.167};

struct Node {V p,n;};
inline void panel(Shape a,Node a0,Node a1,Node a2,Node a3,Paint c){
    if((a1.p-a0.p).cross(a3.p-a0.p).dot(a0.n+a1.n+a2.n+a3.n)<0.)
        std::swap(a1,a3);
    const bool window=c.x<0.&&a.glazing;
    if(window&&(a.at(a0.p)-a.viewer).dot(a.basis.rotate(a0.n+a1.n+a2.n+a3.n))>=0.)return;
    auto emit=[&](Node r){
        if(window)a.lightVertex(r.p,r.n,{.154f,.225f,.26f},5.5f);
        else a.v(r.p,a.basis.rotate(r.n).unit(),c);
    };
    emit(a0);emit(a1);emit(a2);emit(a0);emit(a2);emit(a3);
}
// The cabin is flat-sided below the runners. Each hoop rakes aft to
// its own roof station. The windshield falls forward to the cowling.
struct Station { double y,rake,w,sill,roof,keel; };
constexpr Station body[]={
    {-4.404, .00,.052,-.038, .064,-.299},
    {-4.212, .00,.079,-.039, .099,-.318},
    {-3.674, .00,.137,-.043, .153,-.346},
    {-3.171, .00,.191,-.046, .191,-.387},
    {-2.888, .00,.226,-.046, .225,-.411},
    {-2.352, .00,.310,-.045, .318,-.478},
    {-1.861,-.04,.392,-.044, .425,-.537},
    {-1.463,-.16,.474,-.037, .511,-.571},
    { -.899,-.122,.535,-.019, .605,-.592},
    { -.130,-.098,.553, .009, .677,-.592},
    {  .134,-.076,.552, .016, .688,-.584},
    {  .365,-.036,.549, .023, .659,-.575},
    {  .609,-.005,.541, .032, .584,-.563},
    {  .823, .013,.531, .043, .463,-.544},
    { 1.026, .00,.523, .052, .340,-.527},
    { 1.236, .00,.514, .055, .327,-.501},
    { 1.678, .00,.480, .055, .285,-.451},
    { 1.904, .00,.446, .051, .246,-.374},
    { 2.015, .00,.396, .049, .201,-.253},
    { 2.062, .00,.308, .048, .168,-.155},
    { 2.079, .00,.139, .048, .143,-.061}
};
constexpr int stations=int(sizeof(body)/sizeof(body[0]));
inline V hull(int j,double side,double u){
    auto b=body[j];
    if(u<0.){
        double v=-u; // vertical side, softened lower chine, broad flat belly
        double w=v<=.74?1.-.052*v:v<=.90?.96152-1.36*(v-.74):.74392*(1.-v)*10.;
        double z=v<=.74?v:v<=.90?.74+1.30*(v-.74):.948+.52*(v-.90);
        if(j>=15){w=.15*w+.85*std::cos(v*pi*.5);z=.15*z+.85*std::sin(v*pi*.5);}
        return {side*b.w*w,b.y,b.sill+(b.keel-b.sill)*z};
    }
    double cs=std::cos(u*pi*.5),sn=std::sin(u*pi*.5);
    // Slightly squared shoulders below a continuous curved roof. Match
    // the taper where the rear glazing meets the fabric turtle deck.
    double corner=j>14?.46:.205;
    return {side*b.w*cs*(1.+corner*sn*sn),b.y+b.rake*sn,
            b.sill+(b.roof-b.sill)*sn*(1.+.105*cs*cs)};
}
inline Node rib(int j,double side,double u){
    int l=std::max(j-1,0),h=std::min(j+1,stations-1);
    V p=hull(j,side,u),slope=(hull(h,side,u)-p).unit()+(p-hull(l,side,u)).unit();
    V across=hull(j,side,std::min(u+.026,1.))-hull(j,side,std::max(u-.026,-1.));
    auto n=slope.cross(across).unit()*side;
    if(std::abs(u)>.999)n=V{0.,n.y,n.z}.unit();
    return {p,n};
}
// Slanted, chamfered block letters on the actual side faces of the
// tapered rear fuselage. Stroke geometry avoids a per-aircraft texture.
template<class Draw> inline void registration(Draw draw){
    auto letter=[&](int i,std::initializer_list<int> vertices){
        double x=i*1.06;
        auto p=[&](int v){return V{x+double(v/10)*.091+double(v%10)*.024,double(v%10)/9.,0.};};
        auto k=vertices.begin();
        V a=p(*k++);
        for(;k!=vertices.end();++k){
            auto b=p(*k);
            V q=(b-a).unit(),n={-q.y*.074,q.x*.074,0.};
            draw(a+n-q*.033,a-n-q*.033,b-n+q*.033,b+n+q*.033);a=b;
        }
    };
    letter(0,{87,88,79,19,8,1,10,70,81,84,44});
    letter(1,{14,74});
    letter(2,{0,9,69,88,86,65,5});
    letter(2,{65,84,81,70,0});
    letter(3,{87,88,79,19,8,6,15,75,84,81,70,10,1,2});
    for(int i:{4,5}){letter(i,{0,9,89});letter(i,{5,75});}
}
inline void lettering(Shape a,double side){
    auto place=[&](V t){
        double y=-2.331+(t.x-3.126)*.242*side;
        double z=-.289+.222*t.y;
        int j=2;while(j<7&&body[j+1].y<y)++j;
        auto& p=body[j];auto& q=body[j+1];double k=(y-p.y)/(q.y-p.y);
        double u=(z-(p.sill+(q.sill-p.sill)*k))/((p.sill-p.keel)*(1.-k)+(q.sill-q.keel)*k);
        double w=(1.-k)*hull(j,1.,u).x+k*hull(j+1,1.,u).x;
        return V{side*(w+.0068),y,z};
    };
    registration([&](V b,V c,V d,V e){a.face(place(b),place(c),place(d),place(e),carbon,{side,0.,0.});});
}
inline void fuselage(Shape a,int detail,Paint paint,bool club){
    auto clean=a;
    clean.finish={}; // acrylic, opaque distant panes and cockpit occupants
    constexpr double bottom[]={-1.,-.953,-.900,-.82,-.74,-.45,0.};
    const int hood=detail>1?12:detail?5:3,belly=detail>1?6:detail?3:2;
    auto section=[&](int k){
        if(k>=belly)return (k-belly)/double(hood);
        return bottom[detail>1?k:detail?(k==0?0:k*2):(k?4:0)];
    };
    for(double s:{-1.,1.}){
        Node prev[19],row[19];
        for(int j=0;j<stations;++j){
            if(!detail&&(j==1||j==3||j==5||j==10||j==12||j==13||j==16||j==18||j==19))continue;
            for(int k=0;k<=hood+belly;k++)row[k]=rib(j,s,section(k));
            if(j)for(int k=0;k<hood+belly;k++){
                bool glassPanel=j>=8&&j<=14&&k>=belly;
                auto colour=glassPanel?a.acrylic(tone(glass,.77+.63*section(k))):
                   !club&&j<=18&&k==belly-1?paint:club?paint:cream;
                panel(glassPanel?clean:a,prev[k],row[k],row[k+1],prev[k+1],colour);
            }
            if(detail&&j>=7&&j<=14){
                // The side rails follow the sill. Overlap the seam only
                // on the outside so nothing juts into the pilot's seat.
                if(j>7){
                    V b=hull(j-1,s,0.)+V{s*.006,0.,0.},c=hull(j,s,0.)+V{s*.006,0.,0.};
                    a.face(b-V{0,0,.027},c-V{0,0,.027},c+V{0,0,.023},b+V{0,0,.023},carbon,{s,0,0});
                }
                if(j==7||j==8||j==9||j==14){
                    double r=j==14?.031:j==7?.025:.018;
                    for(int k=belly;k<hood+belly;k++){
                        auto band=[&](Node v,double dir){
                            v.p=v.p+v.n*.005+V{0,dir*r,0};
                            return v;
                        };
                        panel(a,band(row[k],-1),band(row[k],1),band(row[k+1],1),band(row[k+1],-1),carbon);
                    }
                }
                if(j>7&&detail>1){
                    V p=hull(j-1,s,1.),q=hull(j,s,1.);
                    a.face(p,q,q+V{.018*s,0,.001},p+V{.018*s,0,.001},gasket,{0,0,1});
                }
            }
            for(int k=0;k<=hood+belly;k++)prev[k]=row[k];
        }
        for(int j:{0,stations-1})for(int k=0;k<hood+belly;k++){
            double u=section(k),v=section(k+1);
            auto l=hull(j,s,u),r=hull(j,s,v);
            V dir{0.,j?1.:-1.,0.};
            if(k==0)a.tri(l,r,{0.,r.y,r.z},club?paint:cream,dir);
            else if(k==hood+belly-1)a.tri(l,r,{0.,l.y,l.z},club?paint:cream,dir);
            else a.face(l,r,{0.,r.y,r.z},{0.,l.y,l.z},club?paint:cream,dir);
        }
        if(detail&&club)lettering(a,s);
        if(detail>1){
            // The windshield frame ends in a gasket which returns
            // onto the forward edge of the sill.
            for(int end:{7,14}){
                auto b=hull(end,s,0.);
                double v=end==7?-.023:.032;
                a.box(b+V{-.009+std::min(0.,s*.014),std::min(v,-.016),-.034},
                      b+V{ .009+std::max(0.,s*.014),std::max(v, .016), .024},gasket);
            }
            // Hinges, small flush latch, skin joint and cowl fasteners.
            a.beam({s*.555,-.27,-.083},{s*.557,-.14,-.082},.009,.009,steel,7,true);
            a.beam({s*.543,-.354,-.126},{s*.556,-.354,-.126},.042,.042,tone(paint,.69),12,true);
            a.beam({s*.556,-.354,-.126},{s*.56,-.354,-.126},.034,.034,paint,12,true);
            for(int j:{15,16}){
                V b=hull(j,s,0.),c=hull(j+1,s,0.);
                a.beam(b,c,.005,.005,gasket,4);
                a.beam(b,b+V{.006*s,0,0},.012,.011,steel,7,true);
            }
            for(int k=0;k<hood+belly;k++){
                V b=hull(15,s,section(k)),c=hull(15,s,section(k+1));
                a.beam(b,c,.005,.005,gasket,4);
            }
        }
    }
    if(a.glazing){
        // Place the pilot behind the windshield, with the rear bulkhead
        // closing the cabin at the raked baggage bay rather than a void.
        powerCabin(clean,false);
        a.box({-.362,-1.46,-.114},{.362,-.798,.11},rubber);
        for(double s:{-1.,1.}){
            // Trace the curved rear bow all the way to the crown.
            // A rectangular rear shelf can show daylight in the corners.
            for(int k=0;k<hood;k++){
                auto q=[&](double u){return hull(7,s,u)+V{-.007*s,.012,-.007};};
                auto l=q(double(k)/hood),r=q(double(k+1)/hood);
                a.tri(l,r,{0.,-1.442,-.046},rubber,{0,1,0});
            }
            for(int j=8;j<=14;j++){
                V p=hull(j-1,s,0.),q=hull(j,s,0.);
                a.face(p,q,q+V{-.046*s,0,-.012},p+V{-.046*s,0,-.012},gasket,{0,0,1});
            }
            a.face({s*.49,-1.45,-.034},{s*.523,.935,.053},{s*.37,.855,-.214},{s*.366,-1.36,-.205},gasket,{-s,0,0});
        }
    }
    if(detail){
        a.beam({0.,-1.814,.431},{0.,-2.085,.901},.014,.003,cream,5);
        a.beam({0.,-1.67,.473},{0.,-1.67,.513},.034,.032,gasket,7,true);
        a.beam({0.,-1.67,.513},{0.,-1.67,.561},.035,.027,red,8,true);
        // Rear-view mirror above the front bow.
        a.beam({-.234,.306,.607},{-.234,.357,.757},.009,.008,carbon,6);
        a.box({-.302,.342,.74},{-.165,.37,.804},gasket);
        a.box({-.296,.339,.746},{-.171,.342,.798},steel,false);
    }
}
// Jodel wing. The centre section spans 5.48 m. Taper, washout and
// 14-degree dihedral start at the aileron root, not at the main wheels.
// q is distance aft of the nose of a section, in metres.
struct WingRib {
    double x,lead,rear,z,k,thickness;
    explicit WingRib(double X):x(X){
        k=std::max(0.,(x-breakAt)/(tip-breakAt));
        double rounded=std::clamp((x-4.266)/.094,0.,1.);
        lead=.817-.201*k-.139*rounded*rounded;
        rear=-.903+.545*k+.056*rounded*rounded;
        z=-.414+std::max(0.,x-breakAt)*.249328;
        thickness=(lead-rear)*(.134-.022*k)*(1.-.67*rounded*rounded);
    }
    V point(double side,double u,double v,double flap)const{
        double chord=lead-rear,hinge=chord-(k>0.?.40-.103*k:.399);
        double q=u<.77?hinge*u/.77:hinge+(chord-hinge)*(u-.77)/.23;
        double h=z+v*thickness+q*(-.029+.026*k);
        if(flap!=0.&&u>.77){h-=(q-hinge)*std::sin(flap);q=hinge+(q-hinge)*std::cos(flap);}
        return {side*x,lead-q,h};
    }
};
struct SectionPoint {double u,top,under;};
// Rounded nose, cambered upper surface, shallow reflex under the leading
// edge. Sample the hinge explicitly so deployed flaps have no twisted seam.
constexpr SectionPoint section[]={
    {0,0,0},{.006,.174,-.091},{.022,.306,-.169},{.057,.455,-.240},
    {.112,.571,-.295},{.188,.663,-.321},{.286,.703,-.297},{.401,.672,-.251},
    {.549,.57,-.192},{.688,.447,-.123},{.77,.352,-.096},
    {.867,.218,-.064},{.967,.067,-.024},{1.,.015,-.013}
};
inline void wing(Shape a,int detail,Paint paint,bool club,double flap){
    constexpr double xs[]={.335,.67,1.282,2.12,breakAt,3.54,4.167,4.266,4.32,4.35,tip};
    const int nearList[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13};
    const int middleList[]={0,2,4,6,8,10,13},farList[]={0,4,6,10,13};
    auto indices=detail>1?nearList:detail?middleList:farList;
    const int n=detail>1?14:detail?7:5;
    for(double s:{-1.,1.})for(int j=0;j<10;){
        int next=j+1;
        if(detail<2)next=j==1?4:j==4?7:j==7?10:next;
        WingRib l(xs[j]),r(xs[next]);
        bool outer=j>=4;
        double angle=(j>=1&&!outer)?flap:0.;
        Paint coat=club?paint:j>=7?paint:cream;
        Node foil[2][2][14];
        for(int ix:{0,1})for(int top:{0,1})for(int i=0;i<n;i++){
            auto q=section[indices[i]];
            foil[ix][top][i].p=(ix?r:l).point(s,q.u,top?q.top:q.under,angle);
        }
        for(int ix:{0,1})for(int top:{0,1})for(int i=0;i<n;i++){
            auto& node=foil[ix][top][i];
            V axis=foil[1][top][i].p-foil[0][top][i].p;
            auto chord=[&](int m){return foil[ix][top][std::clamp(m,0,n-1)].p;};
            V t=(node.p-chord(i-1)).unit()+(chord(i+1)-node.p).unit();
            if(i==0)t=V{0,0,top?1.:-1.};
            if(indices[i]==10&&angle)t=node.p-chord(i-1);
            node.n=t.cross(axis).unit()*(top?s:-s);
        }
        for(int top:{0,1}){
            auto p=foil[0][top],q=foil[1][top];
            for(int i=0;i<n-1;i++)panel(a,p[i],q[i],q[i+1],p[i+1],
                indices[i]>=10?tone(coat,.964):coat);
        }
        auto last=n-1;
        a.face(foil[0][0][last].p,foil[1][0][last].p,foil[1][1][last].p,foil[0][1][last].p,
               tone(coat,.77),{0,-1,-.24});
        if(detail){
            for(int cap:{0,1})if((cap&&next==10)||(cap&&next==4)||(!cap&&(j==4||j==1))){
                for(int i=0;i<last;i++){
                    if((!cap||next!=10)&&indices[i]<10)continue;
                    if(!i){
                        a.tri(foil[cap][0][0].p,foil[cap][0][1].p,foil[cap][1][1].p,coat,{s,0.,0.});
                        continue;
                    }
                    a.face(foil[cap][0][i].p,foil[cap][0][i+1].p,foil[cap][1][i+1].p,foil[cap][1][i].p,
                           next==10?coat:gasket,{cap?s:-s,0.,0.});
                }
            }
            if(j>0){
                for(double v:{.352,-.096}){
                    V e{0.,0.,v>0?.001:-.001};
                    a.beam(l.point(s,.77,v,angle)+e,r.point(s,.77,v,angle)+e,.006,.006,gasket,4);
                }
            }
            if(j==4||j==1){
                V b=l.point(s,.77,.348,angle);
                a.beam(b,l.point(s,1.,.018,angle),.007,.005,carbon,4);
                if(j==4)a.beam(b,l.point(s,1.,.018,flap),.006,.006,gasket,4);
            }
        }
        j=next;
    }
    if(detail)for(double s:{-1.,1.}){
        V tipLight{4.353*s,.26,-.005};
        a.beam(tipLight,tipLight+V{.024*s,0,.006},.048,.034,s<0?red:Paint{31,127,91},7,true);
        // Non-slip wing walks and a narrow root fairing over each gear leg.
        for(int i=5;i<10;i++){
            auto p=[&](double x,int ii){
                auto q=section[ii];
                return WingRib(x).point(s,q.u,q.top,0.)+V{0,0,.005};
            };
            a.face(p(.526,i),p(.788,i),p(.788,i+1),p(.526,i+1),tyreWall,{0,0,1});
        }
        V b=WingRib(1.283).point(s,.401,.674,0.);
        a.beam(b,b+V{0,0,.006},.057,.055,tone(paint,.85),10,true);
        if(detail>1){
            for(double x:{.86,1.824,2.536,3.01,3.96}){
                WingRib rib(x);
                V p=rib.point(s,.77,-.091,flap);
                a.beam(p+V{0,.07,0},p+V{0.,-.04,-.047},.017,.009,steel,6,true);
            }
            V b{s*2.25,.811,-.409};
            if(s<0){
                a.beam(b-V{.14,0,0},b+V{.14,0,0},.033,.033,ink,8,true);
                for(double dx:{-.064,.064}){
                    auto c=b+V{dx,0,0};
                    a.beam(c,c+V{0,.043,0},.055,.052,steel,10,true);
                    a.beam(c+V{0,.043,0},c+V{0,.046,0},.042,.039,cream,10,true);
                }
            }
        }
    }
}
// A low, wide all-moving tailplane. Pivot the complete airfoil, with
// a small anti-servo tab extending behind the centre of each half.
inline void tailplane(Shape a,int detail,Paint paint,bool club,double elevator){
    double angle=std::clamp(elevator,-.29,.29);
    auto at=[&](double x,double u,double z){
        double k=std::clamp((std::abs(x)-1.483)/.135,0.,1.);
        double arm=.27-u*.849-.057*k*(1.-2.*u);
        return V{x,-3.574+arm*std::cos(angle)-z*std::sin(angle),
                 .051+arm*std::sin(angle)+z*std::cos(angle)};
    };
    for(double s:{-1.,1.}){
        double spans[]={.046,.98,1.483,1.601,1.618};
        double chord[]={0.,.081,.305,.703,.937,1.},relief[]={0.,.043,.058,.035,.011,.004};
        for(int j=0;j<4;){
            int next=detail?j+1:j+2;
            auto coat=club||j>=2?paint:cream;
            for(int k=0;k<5;){
                int step=detail?k+1:k?5:2;
                for(double h:{-1.,1.}){
                    auto v=[&](int i,int m){return at(s*spans[i],chord[m],h*relief[m]*(i==4?.14:i==3?.75:1.));};
                    a.face(v(j,k),v(next,k),v(next,step),v(j,step),coat,{0,0,h});
                }
                k=step;
            }
            a.face(at(s*spans[j],1.,.004),at(s*spans[next],1.,.004),
                   at(s*spans[next],1.,-.004),at(s*spans[j],1.,-.004),tone(coat,.72),{0,-1,0});
            j=next;
        }
        if(detail){
            auto p=at(s*.115,1.,0.),q=at(s*.987,1.,0.);
            V tab{0,-.112,.002-.15*angle};
            a.face(p,q,q+tab,p+tab,club?paint:cream,{0,0,1});
            a.beam(p,q,.009,.008,gasket,5,true);
            a.beam(at(s*.725,.847,-.02),q+tab*.72,.008,.009,steel,5,true);
            for(double x:{.113,.984})
                a.beam(at(s*x,1.,.004),at(s*x,1.,.004)+tab,.008,.007,gasket,4);
        }
    }
}
inline void fin(Shape a,int detail,Paint paint,bool club,double rudder){
    struct Row {double z,front,hinge,back,w;};
    constexpr Row rows[]={
        {-.219,-3.941,-4.008,-4.399,.054},{.094,-3.147,-4.045,-4.451,.087},
        {.17,-3.21,-4.06,-4.463,.084},{.229,-3.344,-4.072,-4.475,.079},
        {.32,-3.446,-4.086,-4.493,.076},{.976,-3.998,-4.208,-4.624,.044},
        {1.057,-4.069,-4.222,-4.64,.041},{top,-4.132,-4.228,-4.636,.030}
    };
    auto finPaint=club?paint:cream;
    auto p=[&](int i,int j,double s){
        auto r=rows[i];
        if(j<=3){
            constexpr double k[]={0.,.128,.418,1.},w[]={0.,.73,1.,.68};
            return V{s*r.w*w[j],r.front+(r.hinge+.006-r.front)*k[j],r.z};
        }
        double h=j==4?.008:r.hinge-r.back;
        return V{s*(j==4?.62*r.w:.009)+h*std::sin(rudder),r.hinge-h*std::cos(rudder),r.z};
    };
    for(int i=0;i<7;i++){
        int next=i+1;
        for(double s:{-1.,1.}){
            for(int j=0;j<5;j++){
                int k=j+1;
                Paint c=j==3&&detail?carbon:!club&&i>=5?paint:finPaint;
                a.face(p(i,j,s),p(i,k,s),p(next,k,s),p(next,j,s),c,{s,0.,0.});
                if(i==6||!i){
                    int r=i==6?7:0;
                    auto l=std::max(j,1);
                    if(j>0&&s>0)a.face(p(r,l,-1),p(r,l,1),p(r,k,1),p(r,k,-1),c,{0.,0.,i?1.:-1.});
                    if(!j&&s>0)a.tri(p(r,0,1),p(r,1,1),p(r,1,-1),c,{0.,0.,i?1.:-1.});
                }
            }
            if(detail)a.beam(p(i,3,s),p(next,3,s),.006,.006,gasket,4);
        }
        a.face(p(i,5,-1),p(i,5,1),p(next,5,1),p(next,5,-1),finPaint,{0.,-1.,0.});
    }
    if(!detail)return;
    for(double side:{-1.,1.}){
        for(int j:{1,4,6}){
            auto b=p(j,3,side);
            a.beam(b-V{0.,0.,.022},b+V{0.,-.005,.021},.009,.009,steel,6,true);
            if(detail>1)for(double v:{-.011,.014}){
                a.beam(b+V{0.,.016,v},b+V{.008*side,.016,v},.004,.004,steel,6,true);
            }
        }
        // Trailing seam and inset rudder inspection panel. Both follow
        // the moving rudder, including their highlights.
        auto point=[&](double f,double h){
            V lo=p(4,4,side)*(1.-f)+p(4,5,side)*f;
            V hi=p(5,4,side)*(1.-f)+p(5,5,side)*f;
            return lo*(1.-h)+hi*h+V{.003*side,0.,0.};
        };
        a.beam(point(.938,0.),point(.938,1.),.0028,.0028,tone(finPaint,.79),4);
        if(detail>1){
            V q=point(.41,.166);
            a.beam(q,q+V{side*.004,0,0},.041,.041,tone(finPaint,.76),12,true);
            a.beam(q+V{side*.004,0,0},q+V{side*.006,0,0},.037,.037,finPaint,12,true);
            for(double f:{.18,.43,.74})
                a.beam(point(f,.021),point(f,.977),.0021,.0018,tone(finPaint,.929),4);
        }
    }
    // Tow hook, clevis, and the curved lower tail guard. Draw through
    // the exact cable origin even when the tug banks away on release.
    a.beam({0.,-3.931,-.225},{0.,-4.436,-.224},.062,.032,gasket,7,true);
    for(double s:{-1.,1.}){
        V leg{s*.024,-4.408,-.229};
        a.beam(leg,aftEye+V{s*.018,0.,0.},.022,.013,steel,6,true);
        a.beam(leg,{s*.02,-4.286,-.274},.018,.023,steel);
    }
    a.beam(aftEye-V{.034,0,0},aftEye+V{.034,0,0},.019,.019,ink,8,true);
    a.beam({0,-4.059,-.055},{.01,-4.117,-.413},.026,.018,steel,6);
    a.beam({0,-4.117,-.413},{0,-4.337,-.362},.018,.014,ink,5);
}
inline void undercarriage(Shape a,int detail,Paint paint){
    // Exposed tyres on the gliding-club aircraft. Keep the fairings
    // on the struts separate from the oleos and small scissor links.
    for(int i:{-1,0,1}){
        double s=double(i);
        V w=i?V{s*mainWheel.x,mainY,mainWheel.z}:noseWheel;
        double sign=i?s:1.,r=i?towing::mainTyre:.167;
        a.wheel(w,r,i?.072:.057,detail>1?16:detail?8:5);
        V ankle=w+V{-sign*(i?.089:.072),0.,0.};
        V head={w.x,w.y+(i?.076:.082),i?-.442:-.367};
        V joint=ankle+(head-ankle)*.405;
        a.beam(head,joint,i?.066:.055,i?.056:.047,detail?gasket:steel,detail?8:4,true);
        a.beam(joint,ankle,.034,.028,steel,detail?7:4,true);
        if(detail){
            a.beam(ankle,w,.035,.033,steel,8,true);
            V knee=ankle+V{0.,-.107,.131};
            a.beam(ankle+V{0,0,.023},knee,.013,.009,ink,5,true);
            a.beam(knee,joint,.009,.014,ink,5,true);
            a.beam(head,head+(ankle-head)*.145,.091,.07,paint,9,true);
            for(double j:{-1.,1.}){
                V edge=w+V{(i?.068:.054)*j,0,0};
                a.beam(edge,edge+V{.014*j,0,0},r*.348,r*.266,gasket,9,true);
                a.beam(edge+V{.014*j,0,0},edge+V{.022*j,0,0},r*.162,r*.142,steel,7,true);
            }
            if(!i){
                a.beam(joint,w+V{.071,0.,.12},.039,.026,steel,7);
                a.beam(w+V{.071,0.,.12},w+V{.071,0.,0.},.024,.023,steel,7);
            }
        }
    }
}
inline void nose(Shape a,int detail,Paint paint,double angle,bool running,double rpm){
    using S=Shape::Section;
    const S spinner[]={{2.074,axis,.161,.161},{prop,axis,.17,.17},
        {2.217,axis,.156,.156},{2.34,axis,.115,.115},{2.43,axis,.061,.061},{front,axis,0.,0.}};
    for(int i=0;i<5;i++){
        a.loft(spinner[i],spinner[i+1],detail>1?18:detail?10:6,
               [&](double,double){return i==0?gasket:paint;},i?spinner+i-1:nullptr,i==4?nullptr:spinner+i+2);
    }
    if(detail){
        for(double s:{-1.,1.}){
            // Paired cooling air entries, shadowed lip and lower scoop.
            // A shallow curved scoop follows the fall-off towards
            // the cheek. The black opening is recessed behind the lip.
            auto rim=[&](double t,double amount,double offset){
                double c=std::cos(t),u=std::sin(t);
                double v=c*(1.+.31*u*u),w=u*(1.+.29*c*c);
                double x=.271+.097*amount*v;
                double y=2.105-.255*(x-.177)-.97*(x-.26)*(x-.26);
                double z=.062+.066*amount*w-.011*v;
                return V{s*x,y+offset,z};
            };
            int n=detail>1?16:8;
            for(int i=0;i<n;i++){
                double l=2*pi*i/n,r=2*pi*(i+1)/n;
                a.face(rim(l,1.14,-.024),rim(r,1.14,-.024),rim(r,1.,.008),rim(l,1.,.008),
                       paint,{.35*s,1.,0.});
                a.face(rim(l,1.,.008),rim(r,1.,.008),rim(r,.89,-.003),rim(l,.89,-.003),
                       gasket,{.35*s,1.,0.});
                a.tri(rim(l,.89,-.003),rim(r,.89,-.003),{s*.271,2.078,.062},carbon,{.35*s,1.,0.});
            }
            a.beam({s*.187,1.615,-.313},{s*.189,1.569,-.533},.035,.032,steel,8,true);
            a.beam({s*.189,1.569,-.533},{s*.191,1.534,-.553},.029,.029,carbon,8,true);
        }
        a.beam({0.,1.774,-.269},{0.,1.982,-.251},.136,.114,paint,10,true);
        a.beam({0.,1.98,-.251},{0.,1.988,-.251},.092,.093,carbon,10,true);
    }
    a.finish={}; // rotating blades and the optical propeller disk
    if(running&&a.glazing)rotation(a,{0.,prop,axis},.897,4,angle,rpm);
    else if(detail)for(int k=0;k<4;k++){
        double th=angle+k*pi*.5;
        auto at=[&](double l,double x){return V{cos(th)*l-sin(th)*x,prop-.025*x,axis+sin(th)*l+cos(th)*x};};
        double r=running?.019:.053;
        a.face(at(.145,-r*.5),at(.145,r*.6),at(.40,r),at(.40,-r),gasket,{0,1,0});
        a.face(at(.40,-r),at(.40,r),at(.83,r*.52),at(.83,-r*.61),carbon,{0,1,0});
        a.face(at(.83,-r*.61),at(.83,r*.52),at(.897,r*.46),at(.897,-r*.47),cream,{0,1,0});
    }
}
} // namespace dr400
inline void robin(Shape a,int detail,Paint colour,double angle,double flap=.25,double elevator=0.,
                  bool running=false,double rudder=0.,bool club=false,double rpm=0.){
    auto paint=club?dr400::jaune:colour;
    if(club)a.finish={wear::Tug};
    dr400::fuselage(a,detail,paint,club);
    dr400::wing(a,detail,paint,club,flap);
    dr400::tailplane(a,detail,paint,club,elevator);
    dr400::fin(a,detail,paint,club,rudder);
    dr400::undercarriage(a,detail,club?paint:cream);
    dr400::nose(a,detail,paint,angle,running,rpm);
}
