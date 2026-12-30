#pragma once
// Folded blades are cached in spinner coordinates, ready for articulation.
// Each blade folds flat along the rounded shoulder, following its changing
// curvature. Profile, pivot and clearances are reconstructed visually.
void foldedFES(Builder& b,bool seals){
    constexpr A seal{.493,.531,.537};
    for(int s:{-1,1}){
        // A flush, nearly imperceptible recessed spinner joint.
        if(seals)for(int i=0;i<36;i++){
            double a=pi*i/36.,v=pi*(i+1)/36.;
            auto edge=[&](double x,double q){
                Sample skin(x);
                return skin.a.at(q,s)+skin.normal(q,s)*.0013;
            };
            auto n=Sample(2.139).normal((a+v)*.5,s);
            b.panel(edge(2.138,a),edge(2.138,v),edge(2.141,v),edge(2.141,a),n,seal);
        }
        if(seals)continue;
        struct Blade {double x,offset,width,thick;};
        // x in mould axes, z centre, silhouette half width and outward relief.
        // The shallow root transition carries a rounded spinner fairing.
        constexpr Blade blade[]={
            {2.208,-.070,.005,.006},{2.205,-.070,.014,.010},
            {2.196,-.070,.017,.013},{2.175,-.070,.017,.014},
            {2.165,-.072,.020,.013},{2.158,-.074,.026,.011},
            {2.148,-.075,.030,.010},{2.126,-.075,.034,.010},
            {2.085,-.076,.036,.010},{2.021,-.077,.035,.009},
            {1.965,-.077,.034,.008},{1.905,-.078,.032,.007},
            {1.851,-.077,.029,.006},{1.790,-.075,.026,.0055},
            {1.753,-.070,.022,.005},{1.719,-.065,.015,.0045},
            {1.687,-.061,.008,.004},{1.672,-.059,.001,.002}
        };
        constexpr int n=sizeof(blade)/sizeof(*blade);
        constexpr int kSides=12;
        Vertex last[kSides+1]{};
        auto point=[&](int i,double angle){
            auto p=blade[i];
            double c=cos(angle),r=sin(angle);
            double z=p.offset+.070+lak17::inlet+s*p.width*c;
            // Slight twist when folded, with a fine dark relief underneath.
            double d=.0027+(.5+.5*r)*p.thick+.001*c;
            return flank(p.x,z,s,d);
        };
        for(int i=0;i<n;i++){
            Vertex old{},before{};
            for(int k=0;k<=kSides;k++){
                double v=2*pi*k/kSides;
                A a=point(i,v);
                A along=point(std::min(n-1,i+1),v)-point(std::max(0,i-1),v);
                A around=point(i,v+.01)-point(i,v-.01);
                A normal=around.cross(along).unit();
                A paint=white*(k>kSides/2?.705:(i<4?.931:.982));
                auto cur=b.point(a,normal,paint);
                if(i&&k)b.quad(old,last[k],cur,before);
                if(k&&(i==0||i==n-1)){
                    A middle=(point(i,0)+point(i,pi))*.5;
                    auto cap=b.point(middle,A{i==0?1.:-1.,0,0},paint*.8);
                    b.tri(before,cur,cap);
                }
                old=last[k];last[k]=cur;before=cur;
            }
        }
        // Flush cap on each pivot, pale recessed trim and a mounting slot.
        A bearing=flank(2.188,lak17::inlet,s,.0145);
        A axis=A{.40,double(s),0}.unit();
        b.tube(bearing-axis*.002,bearing+axis*.0005,.0086,seal,10);
        b.oval(bearing+axis*.0004,{.0076,.0038,.0076},gel,10,5);
        // Leading edge standoff shadows remain attached to the skin.
        for(int i=1;i<n-1;i++){
            auto start=point(i,pi),end=point(i+1,pi);
            b.tube(start,end,.0011,seal,4);
        }
    }
}

// Draughtsman's axes are x forward, y right, z up. Transform each unique
// point on the moulded resting blade through its hinge and then the spinner.
inline bool sweeping(const fes::State& m){return m.rpm>390.&&m.opening>.22;}
void blades(Builder& b){
    static const auto resting=[](){
        Flight f;f.hdg=0.;f.setAxes();
        Mesh out;Builder flat(out,f,{},-1);
        foldedFES(flat,false);
        for(auto& v:out){std::swap(v.p.x,v.p.y);std::swap(v.n.x,v.n.y);}
        return out;
    }();
    const auto& s=b.f.motor;
    if(sweeping(s))return;
    double angle=s.angle,cp=cos(angle),sp=sin(angle);
    const double unfold=s.opening,turn=unfold*(pi*.5);
    double cu=cos(turn),su=sin(turn);
    constexpr double pivot=2.191, hub=.102;
    auto move=[&](const Vertex& v){
        A p=cockpit::point(v.p),n=cockpit::point(v.n);
        int side=p.y<0?-1:1;
        auto spin=[&](A k){return A{k.x,k.y*cp+k.z*sp,k.z*cp-k.y*sp};};
        if(unfold>.0||angle!=0.){
            double r=std::clamp((pivot-p.x)/.519,0.,1.);
            A centre{pivot,0,lak17::inlet};
            A local=p-centre;
            // A curved shoulder in the parked fit, a twisted chord at
            // deployment. The full diameter is one metre.
            double dz=(p.z-lak17::inlet);
            double chordAxis=unfold*(.78-.48*r);
            double radial=hub+.393*r;
            A flat{.016*(.5-r)+dz*side*sin(chordAxis),side*radial,dz*cos(chordAxis)};
            A start=local;
            start.x=(local.x+(.519*r))*(1.-unfold)+flat.x*unfold-.519*r*cu;
            start.y=side*((1.-su)*(std::abs(local.y))+su*radial);
            start.z=flat.z;
            p=centre+spin(start);
            n=spin({n.x*cu+n.y*side*su,n.y*cu-n.x*side*su,n.z}).unit();
        }
        return b.point(p,n,cockpit::point(v.c));
    };
    for(size_t i=0;i<resting.size();i+=3){
        b.tri(move(resting[i]),move(resting[i+1]),move(resting[i+2]));
    }
}
// Project angular blade occupancy for a centred shutter. The harmonics
// of a pair of blades are even. Integrating them over the shutter and
// tapering them with the triangular window preserves unit mean around
// each ring, including the instant the exposure spans a half revolution.
struct RotorExposure {
    static constexpr int harmonics=10;
    double k[harmonics];
    explicit RotorExposure(double rpm){
        const double halfSweep=pi*std::abs(rpm)/(60.*120.);
        for(int j=1;j<=harmonics;++j){
            double x=2.*j*halfSweep;
            double aperture=x>1.e-8?sin(x)/x:1.;
            k[j-1]=2.*(1.-double(j)/(harmonics+1))*aperture;
        }
    }
    double at(double phase)const{
        double v=cos(2.*phase),sum=1.,u=1.,w=v;
        for(auto weight:k){
            sum+=w*weight;
            double next=2.*w*v-u;u=w;w=next;
        }
        return std::max(0.,sum);
    }
};
void disk(Builder& b,bool cabin){
    const auto& s=b.f.motor;
    if(!sweeping(s))return;
    // While unfolding this is a swept, tapered cone with its root on
    // the spinner. It only becomes a flat disc at full deployment.
    constexpr double pivot=2.191;
    double opening=std::clamp(s.opening,0.,1.);
    const double reach=sin(opening*pi*.5),fold=cos(opening*pi*.5);
    constexpr int rings=9,arcs=64;
    constexpr double u[rings]={0.,.061,.198,.351,.529,.733,.899,.981,1.};
    constexpr double chord[rings]={.034,.052,.068,.066,.061,.052,.04,.019,0.};
    RotorExposure shutter(s.rpm);
    struct Radial {double x,r,cs,sn;};
    Radial section[rings];
    for(int j=0;j<rings;++j){
        double r=u[j],along=.519*r;
        double closed=std::abs(flank(pivot-along,lak17::inlet,1,.007).y);
        double twist=opening*(.78-.48*r);
        section[j]={pivot-along*fold+.016*(.5-r)*opening,
                    (1.-reach)*closed+reach*(.102+.393*r),cos(twist),sin(twist)};
    }
    double tilt=std::atan2(section[0].x-section[rings-1].x,section[rings-1].r-section[0].r);
    const double ct=cos(tilt),st=sin(tilt);
    std::array<Vertex,rings> last{},row{};
    for(int i=0;i<=arcs;i++){
        double a=2.*pi*i/arcs,c=cos(a),h=sin(a);
        A normal{ct,st*c,-st*h},tangent{0.,-h,-c};
        double angular=shutter.at(a-s.angle);
        for(int j=0;j<rings;j++){
            const auto& q=section[j];
            A p{q.x,q.r*c,lak17::inlet-q.r*h};
            A blade=normal*q.cs+tangent*q.sn;
            A ray=(p-b.eye).unit();
            // Foreshortening affects both the swept area and the blade.
            // The edge thickness prevents the backlit white strip from
            // disappearing completely when seen edge on from the wing.
            double n=ray.dot(normal),d=ray.dot(blade);
            double ratio=std::min(2.65,sqrt((d*d+.018)/(n*n+.020)));
            double cover=angular*ratio*chord[j]/(pi*q.r);
            if(cabin&&p.z<.04)cover=0.;
            row[j]={rgb(b.world(p-b.eye)),rgb(b.world(blade)),
                    {float(std::min(.94,cover)),float(u[j]),0.f},5.25f};
            if(i&&j)b.quad(last[j-1],row[j-1],row[j],last[j]);
        }
        last=row;
    }
}
