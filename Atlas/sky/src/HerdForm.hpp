#pragma once
#include "HerdMotion.hpp"
namespace grazing {
// Surface construction is in metres around the individual feet. Computing
// derivatives before conversion to world coordinates also works far north,
// where neighbouring float vertices may be several centimetres apart.
struct Frame {
    V centre,f,l,u;
    float fabric=1.03125f;
    V point(V p)const{return centre+f*p.x+l*p.y+u*p.z;}
    V axis(V p)const{return f*p.x+l*p.y+u*p.z;}
};
inline Frame basis(V centre,V dir){
    V f=dir.unit();
    V l=V{0.,0.,1.}.cross(f);
    if(l.dot(l)<.0001)l={0.,1.,0.};else l=l.unit();
    return {centre,f,l,f.cross(l).unit()};
}
struct SkinPoint {
    V p,n;
    double spot=0.,shade=1.;
};
struct JoinSkin {
    // An ellipsoidal estimate of the shoulder or haunch. Blend the
    // muscle's normals to the flank near the coat intersection.
    V c{},r{};
    double shade=.867;
};
struct Station {
    V c;
    double w,h;
    Station(V p,double width,double height):c(p),w(width),h(height){}
};
using Profile=std::initializer_list<Station>;
struct Form {
    Mesh& mesh;
    const Life& a;
    Frame frame;
    int lod;
    double grain,shift;
    static constexpr double turn=6.283185307179586;
    static constexpr float cloth=1.03125f;
    Form(Mesh& out,const Life& actor,Frame fixed,int level):mesh(out),a(actor),frame(fixed),lod(level),
        grain(1.71+1.929*uniform(a.id+163)),shift(turn*uniform(a.id+74)){}
    void vertex(const SkinPoint& point,C colour){
        // 'cloth' receives soft wrap lighting and contact shadows.
        mesh.push_back({f3(frame.point(point.p*a.size)),f3(frame.axis(point.n)),dim(colour,point.shade),frame.fabric});
    }
    void vertex(V p,V n,C c){vertex({p,n},c);}
    void patch(const SkinPoint& a,const SkinPoint& b,const SkinPoint& c,C shade){
        vertex(a,shade);vertex(b,shade);vertex(c,shade);
    }
    void flat(V a,V b,V c,C colour){
        V cross=(b-a).cross(c-a);
        if(cross.dot(cross)<1.e-15)return;
        V n=cross.unit();
        vertex(a,n,colour);vertex(b,n,colour);vertex(c,n,colour);
    }
    void quad(V a,V b,V c,V d,C colour){
        V n=(b-a).cross(c-a).unit();
        vertex(a,n,colour);vertex(b,n,colour);vertex(c,n,colour);
        vertex(c,n,colour);vertex(d,n,colour);vertex(a,n,colour);
    }
    static SkinPoint cut(const SkinPoint& p,const SkinPoint& q){
        double k=p.spot/(p.spot-q.spot);
        return {between(p.p,q.p,k),between(p.n,q.n,k).unit(),0.,lerp(p.shade,q.shade,k)};
    }
    // Split the crossing triangle at a shared coat boundary. Every patch
    // belongs to the surface itself, so it follows neck and chest motion.
    void marking(SkinPoint p,SkinPoint q,SkinPoint r,C base,C light){
        bool z=p.spot>0.,u=q.spot>0.,v=r.spot>0.;
        if(z==u&&z==v){patch(p,q,r,z?light:base);return;}
        if(z==u){std::swap(p,r);std::swap(q,r);}
        else if(z==v){std::swap(p,q);std::swap(q,r);}
        bool pale=p.spot>0.;
        SkinPoint a=cut(p,q),b=cut(r,p);
        // If a coat boundary clips a corner by a few microns, retain the
        // original unbroken face in the dominant colour. This keeps the
        // surface closed even when distant positions round to floats.
        auto tip=(a.p-p.p).cross(b.p-p.p);
        if(tip.dot(tip)<4.e-18){
            patch(p,q,r,pale?base:light);
            return;
        }
        patch(p,a,b,pale?light:base);
        patch(a,q,b,pale?base:light);
        patch(q,r,b,pale?base:light);
    }
    double pattern(V p,double angle)const{
        double x=p.x,y=p.y,h=p.z;
        double t=shift;
        double wave=.084*std::sin(13.*x+3.*angle+t)+.059*std::sin(17.*h-7.*x+6.*y+.6*t);
        if(a.type==Hereford)return std::max({-.918-x,.635-h,.132-std::abs(x-.56)-.55*std::abs(angle-1.57)})+.36*wave;
        if(a.type==Galloway)return .238-std::abs(x+.081+.11*std::sin(3.*h+angle+t))+.37*wave;
        double v=std::cos(x*(6.4+1.51*grain)+t+2.438*y+.415*std::cos(3.11*angle+t))*.547;
        v+=.359*std::cos(4.*x+5.744*angle+.18*t)+.411*std::sin(9.*h-2.56*y+1.91*t);
        v+=.177*std::cos(12.453*x+5.254*h-11.72*y+t);
        v+=.237*std::sin(3.147*t)+1.71*wave;
        return v+.53*sat((.81-h)*3.5)-.109;
    }
    void coat(const SkinPoint& p,const SkinPoint& q,const SkinPoint& r,C base){
        if(a.type==GreyHill&&a.juvenile)base=dim(base,.852);
        if(pied(a.type))marking(p,q,r,base,a.shades.patch);
        else patch(p,q,r,base);
    }
    static const std::array<std::array<V,26>,27>& directions(){
        static const auto table=[]{
            std::array<std::array<V,26>,27> t{};
            for(int n=3;n<=26;++n)for(int j=0;j<n;j++)
                t[n][j]={0.,std::cos(j*turn/n),std::sin(j*turn/n)};
            return t;
        }();
        return table;
    }
    // The distant grazing models still use the close model's joints. A
    // handful of coloured sections can preserve a belt or two-tone face
    // without cutting the tiny polygons where the coat changes colour.
    struct Band {
        V c,side,top;
        C colour;
        C left{},right{};
        bool varied=false;
    };
    void bands(std::initializer_list<Band> rows,int n){
        SkinPoint a[2][8];
        C colors[2][8];
        const auto& table=directions()[n];
        int i=0;
        for(const auto& s:rows){
            SkinPoint *r=a[i&1],*l=a[1-(i&1)];
            C *cur=colors[i&1],*prev=colors[1-(i&1)];
            V y=s.side.unit(),z=s.top.unit();
            for(int j=0;j<n;j++){
                double u=table[j].z,v=table[j].y;
                r[j]={s.c+s.side*u+s.top*v,(y*u+z*v).unit()};
                C shade=s.varied&&std::abs(u)>.11?(u>0.?s.left:s.right):s.colour;
                cur[j]=dim(shade,.926+.086*v);
            }
            if(i)for(int j=0,k=n-1;j<n;k=j++){
                vertex(l[k],prev[k]);vertex(r[k],cur[k]);vertex(l[j],prev[j]);
                vertex(l[j],prev[j]);vertex(r[k],cur[k]);vertex(r[j],cur[j]);
            }
            i++;
        }
    }
    void thinLeg(V start,V end,double w,double bottom,C colour,bool cross){
        V x{w,0.,0.},y{bottom,0.,0.};
        quad(start-x,start+x,end+y,end-y,colour);
        if(cross){
            V a{0.,w*.806,0.},b{0.,bottom*.906,0.};
            quad(start-a,start+a,end+b,end-b,colour);
        }
    }
    // A general elliptical loft with a gradient normal. A world-up vector
    // gives vertical cross sections for the torso. Other forms follow an
    // arbitrary helical or curved axis, with a supplied local transverse.
    void loft(Profile stations,V across,V up,int n,C colour,bool torso=false,bool shaggy=false,JoinSkin join={}){
        auto& circle=directions()[n];
        SkinPoint rings[2][26];
        auto rows=stations.begin();
        int count=int(stations.size());
        V forward=across.cross(up).unit();
        bool split=torso&&pied(a.type);
        double softness=shaggy?.034:torso?.013:0.;
        for(int i=0;i<count;i++){
            auto& src=rows[i];
            auto& before=rows[std::max(0,i-1)];auto& after=rows[std::min(count-1,i+1)];
            auto* ring=rings[i&1];auto* last=rings[1-(i&1)];
            V delta=after.c-before.c;
            double dh=after.h-before.h,dw=after.w-before.w;
            for(int j=0;j<n;j++){
                auto sc=circle[j];
                V offset=across*(sc.y*src.w)+up*(sc.z*src.h);
                V axis=delta+across*(sc.y*dw)+up*(sc.z*dh);
                V theta=across*(-sc.z*src.w)+up*(sc.y*src.h);
                V norm=theta.cross(axis).unit();
                if((i==0||i==count-1)&&src.w<.02)norm=forward*(i==0?-1.:1.);
                V p=src.c+offset;
                double shade=1.;
                if(torso){
                    double noise=uniform(a.id+uint32_t(j*31+i*137+449));
                    double angle=turn*j/n;
                    shade=(.805+.229*sat(sc.z*.65+.581))*(.969+noise*.062);
                    p=p+offset*(softness*(noise-.5)*2.);
                    if(shaggy){
                        p.z-=.026*noise*sat(.52-sc.z);
                        shade*=.945+.107*noise;
                    }
                    if(split)ring[j].spot=pattern(p,angle);
                }
                if(join.r.x>0.){
                    V d=p-join.c;
                    V unit{d.x/join.r.x,d.y/join.r.y,d.z/join.r.z};
                    double w=1.-smooth((unit.dot(unit)-.964)/.624);
                    V surface=V{unit.x/join.r.x,unit.y/join.r.y,unit.z/join.r.z}.unit();
                    V result=between(norm,surface,.91*w);
                    if(result.dot(result)>.0001)norm=result.unit();
                    shade=lerp(.912,join.shade,w);
                }
                ring[j].p=p;ring[j].n=norm;ring[j].shade=shade;
                if(!i)continue;
                int k=j?j-1:n-1;
                if(j){
                    if(torso){coat(last[k],last[j],ring[j],colour);coat(last[k],ring[j],ring[k],colour);}
                    else{patch(last[k],last[j],ring[j],colour);patch(last[k],ring[j],ring[k],colour);}
                }
            }
            if(i){
                if(torso){coat(last[n-1],last[0],ring[0],colour);coat(last[n-1],ring[0],ring[n-1],colour);}
                else{patch(last[n-1],last[0],ring[0],colour);patch(last[n-1],ring[0],ring[n-1],colour);}
            }
        }
    }
    void limb(V a,V b,double r,double s,C c,int n=5){
        Frame f=basis(a,b-a);
        auto& arc=directions()[n];
        SkinPoint start{},end{},initial{},finish{};
        for(int i=0;i<=n;i++){
            SkinPoint p,q;
            if(i==n){p=initial;q=finish;}
            else{
                V v=f.l*arc[i].y+f.u*arc[i].z;
                V normal=(v*(b-a).length()+f.f*(r-s)).unit();
                p={a+v*r,normal};q={b+v*s,normal};
            }
            if(i){patch(start,p,q,c);patch(start,q,end,c);}
            else{initial=p;finish=q;}
            start=p;end=q;
        }
    }
    void pod(V p,V dir,double radius,double width,double depth,C c,int n=6){
        auto axes=basis(p,dir);
        auto d=axes.f*radius;
        if(n>7)loft({{p-d,.001,.001},{p-d*.731,.704*width,.704*depth},{p-d*.326,.949*width,.949*depth},
                  {p+d*.173,width,depth},{p+d*.684,width*.72,depth*.72},{p+d,.001,.001}},
                  axes.l,axes.u,n,c);
        else loft({{p-d,.001,.001},{p-d*.342,.94*width,.94*depth},{p+d*.43,.874*width,.874*depth},
                  {p+d,.001,.001}},axes.l,axes.u,n,c);
    }
    void orb(V p,double r,C c){pod(p,{1.,0.,0.},r,r,r,c,lod>3?7:5);}
};
} // namespace grazing
