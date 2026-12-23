#pragma once
// Near road traffic. Form the three body shells once in metres. The only
// per-frame work is to orient them on their four tyre contacts, tint the
// bodywork and copy into the same batch as the other road actors.
namespace coachwork {
constexpr float rubber=1.04296875f,paint=1.05078125f,glass=1.0546875f,light=1.046875f,steel=1.0390625f;
inline Mesh shell(int model){
    const bool van=model==2,wagon=model==1;
    const double L=van?2.61:wagon?2.32:2.09,W=van?1.:.89,H=van?2.28:wagon?1.59:1.47;
    Mesh m;
    m.reserve(1536);
    const Vec3 body{-1.f,0,0},black{.075f,.083f,.088f},tread{.113f,.112f,.114f};
    const Vec3 pane{.114f,.153f,.19f},screen{.195f,.235f,.265f},chrome{.587f,.60f,.606f};
    auto put=[&](Axis a,Axis b,Axis c,Vec3 dye,float tag){
        Axis n=(b-a).cross(c-a);
        if(n.dot(n)<1.e-12)return;
        n=n.unit();
        const Vec3 normal{float(n.x),float(n.y),float(n.z)};
        for(Axis p:{a,b,c})m.push_back({{float(p.x),float(p.y),float(p.z)},normal,dye,tag});
    };
    auto face=[&](Axis a,Axis b,Axis c,Axis d,Vec3 dye,float tag){
        put(a,b,c,dye,tag);put(a,c,d,dye,tag);
    };
    // Perimeter with eased corners, bonnet crown, undercut sills and
    // the slight inward taper of the rear wings. Positive X is forward.
    using Ring=std::array<Axis,12>;
    auto ring=[&](double tail,double nose,double w,double z,double roll,double tuck){
        double a=L*tail,b=L*nose,r=w*W;
        Ring q{};
        q[0]={a+tuck,-r*.919,z-roll*.60};
        q[1]={a+.225*L,-r,z-roll};
        q[2]={b-.242*L,-r,z-roll};
        q[3]={b-tuck,-r*.892,z-roll*.72};
        q[4]={b-.045,-r*.717,z-roll*.32};
        q[5]={b,0.,z};
        for(int i=0;i<5;i++)q[10-i]={q[i].x,-q[i].y,q[i].z};
        q[11]={a,0.,z};
        return q;
    };
    auto band=[&](const Ring& a,const Ring& b,Vec3 c,float tag){
        for(int i=0;i<12;i++){
            int j=(i+1)%12;face(a[i],a[j],b[j],b[i],c,tag);
        }
    };
    const double sill=van?1.08:wagon?.962:.893;
    auto foot=ring(-.96,.946,.911,.21,.017,.185);
    auto lower=ring(-.996,.99,.971,.391,.027,.135);
    auto rub=ring(-1.,1.,1.,.634,.013,.143);
    auto waist=ring(-.981,.947,.971,sill,.057,.156);
    auto trim=ring(-.965,van?.705:.584,.944,sill+.051,.052,.17);
    // Sloped bonnet with folded outer wings, separate from the glazing.
    band(foot,lower,van?black:Vec3{-.58f,0,0},van?rubber:paint);
    band(lower,rub,body,paint);band(rub,waist,body,paint);band(waist,trim,body,paint);
    double back=van?-.911:wagon?-.812:-.616,front=van?.409:wagon?.199:.146;
    auto roof=ring(back,front,van?.877:.789,H-.067,.043,.104);
    auto cap=ring(back+.042,front-.052,van?.785:.653,H,.024,.117);
    for(int i=0;i<12;i++){
        int j=(i+1)%12;
        bool wind=i>=3&&i<=6;
        bool pillar=i==0||i==9;
        bool solid=van&&!wind;
        face(trim[i],trim[j],roof[j],roof[i],solid||pillar?body:wind?screen:pane,
                solid||pillar?paint:glass);
        // Recessed front-screen surround and matching A pillars.
        if(i==3||i==6||i==10||i==11){
            auto margin=[&](const Ring& q){return q[i]*.84+q[j]*.16;};
            if(!van||wind){
                Axis a=i==3||i==11?trim[i]:trim[j],b=i==3||i==11?roof[i]:roof[j];
                Axis c=i==3||i==11?margin(trim):trim[i]*.16+trim[j]*.84;
                Axis d=i==3||i==11?margin(roof):roof[i]*.16+roof[j]*.84;
                Axis lift{wind?.008:-.008,0.,.008};
                face(a+lift,c+lift,d+lift,b+lift,body,paint);
            }
        }
        put(cap[i],cap[j],Axis{-.14*L,0.,H+.011},body,paint);
    }
    band(roof,cap,body,paint);
    // Flushed lamp clusters, radiator and UK front / rear plate colours.
    for(double e:{-1.,1.}){
        auto plate=[&](double y0,double y1,double a,double b,Vec3 dye,float tag,double inset=0.){
            double x=(1.003-inset)*L*e;
            face({x,y0*e,a},{x,y1*e,a},{x,y1*e,b},{x,y0*e,b},dye,tag);
        };
        if(e>0.)plate(-.437,.437,.366,.672,black,rubber,.006);
        plate(-.256,.256,.417,.524,e>0.?Vec3{.858f,.857f,.814f}:Vec3{.918f,.646f,.106f},paint);
        for(double side:{-1.,1.}){
            double z=e>0.?.592:sill-.237;
            double x=(e>0.?1.:.999)*L*e,y=.787*side*W;
            double h=e>0.?.148:van?.484:.181;
            face({x,side*.396,z},{x-.086*e,y,z+.023},{x-.134*e,y,z+.028+h},{x-.04*e,side*.396,z+h},
                    e>0.?Vec3{.832f,.843f,.814f}:Vec3{.714f,.076f,.053f},light);
        }
    }
    for(double s:{-1.,1.}){
        auto sideAt=[&](double f,double u){
            int a=s<0.?1:9,b=s<0.?2:8;
            Axis low=trim[a]*(1-f)+trim[b]*f,high=roof[a]*(1-f)+roof[b]*f;
            return low*(1-u)+high*u+Axis{0.,.009*s,0.};
        };
        if(van){
            face(sideAt(.696,.031),sideAt(.994,.031),sideAt(.994,.888),sideAt(.696,.888),pane,glass);
            face(sideAt(.042,.152),sideAt(.58,.152),sideAt(.58,.844),sideAt(.042,.844),{-.944f,0,0},paint);
        }else{
            face(sideAt(.498,-.002),sideAt(.553,-.002),sideAt(.553,1.),sideAt(.498,1.),black,rubber);
            if(wagon)face(sideAt(.139,0),sideAt(.17,0),sideAt(.17,1),sideAt(.139,1),body,paint);
        }
        double mx=L*(van?.496:.341),my=s*W,mz=sill+.059;
        Axis a{mx-.067,my*.91,mz},b{mx-.037,my*1.171,mz+.023};
        Axis c=b+Axis{.036,0,.109},d=a+Axis{.032,0,.09};
        face(a,b,c,d,black,rubber);face(d,c,c+Axis{.077,0.,-.056},a+Axis{.111,0.,.041},body,paint);
        for(double x:{-.626*L,.626*L}){
            double r=van?.352:.326;
            auto wheel=[&](double q,int k,double y){
                double t=k*3.141592653589793/6.;
                return Axis{x+q*std::cos(t),s*y,r+q*std::sin(t)};
            };
            // Shadowed liner, tyre, hub and a narrow rolled arch.
            for(int k=0;k<12;k++){
                int i=s>0.?k+1:k,j=s>0.?k:k+1;
                double w=W+.012;
                Axis a=wheel(r,i,w),b=wheel(r,j,w);
                if(k<6){
                    Axis u=wheel(r+.052,i,W+.006),v=wheel(r+.052,j,W+.006);
                    face(a,b,v,u,black,rubber);
                }else face(a,b,wheel(r,j,w-.198),wheel(r,i,w-.198),tread,rubber);
                Axis c=wheel(r*.604,j,w+.002),d=wheel(r*.604,i,w+.002);
                face(a,b,c,d,tread,rubber);put(d,c,wheel(0,0,w-.038),chrome,steel);
            }
        }
    }
    return m;
}
inline void place(Mesh& out,Axis origin,Axis x,Axis y,Axis z,int model,Vec3 tone){
    static const Mesh type[]={shell(0),shell(1),shell(2)};
    const Mesh& src=type[model];
    const auto begin=out.size();
    out.resize(begin+src.size());
    auto trans=[&](Vec3 v){return x*v.x+y*v.y+z*v.z;};
    for(size_t i=0;i<src.size();++i){
        auto& v=src[i];
        Axis p=origin+trans(v.p),n=trans(v.n);
        Vec3 tint=v.c.x<0?ridge::scaled(tone,v.c.x*(-1.f/255.f)):v.c;
        out[begin+i]={{float(p.x),float(p.y),float(p.z)},{float(n.x),float(n.y),float(n.z)},tint,v.kind};
    }
}
}
