#pragma once
// Reusable instancing for road and rail. Every form is built once, with
// local X forward, Y left and Z up. The stock/orientation is shared by
// its near, middle and distant forms, including the moving specular glass.
#include "TrafficFlow.hpp"
#include "Airways.hpp"
#include <array>
#include <vector>
#include <cmath>

namespace groundfleet {
using P=Vec3;using V=Axis;
constexpr float blacktop=1.04296875f,paint=1.05078125f,glass=1.0546875f,lens=1.046875f,steel=1.0390625f;
constexpr P coal{25,29,32},tyre{31,34,36},rubber{41,46,47},glazing{34,52,64},screen{48,69,82},rail{147,153,155};
constexpr P tin{181,187,189},pale{229,230,221},chalk{239,239,230},gold{235,169,41},amber{245,135,29};
constexpr P red{176,42,23},cherry{207,33,22},lumen{255,241,195},plate{238,195,51},bump{62,65,66};
constexpr P jacket{211,229,46},navy{31,59,119},kelly{29,120,68};
constexpr P body{-1,0,0},band{-2,0,0},pane{-3,0,0},beacon0{-4,0,0},beacon1{-5,0,0};
struct Finish{
    P coat,accent,detail;
    double pulse=0.;
    bool parked=false;
    P resolve(P p)const{
        if(p.x>=0)return p;
        P c;
        if(p.x==-1)c=coat;
        else if(p.x==-2)c=accent;
        else if(p.x==-3)c=detail;
        else{ // A single smooth alternating pair, no screen-space bloom
            float f=float(.5+.5*(p.x==-4?pulse:-pulse));
            f=f*f*f;
            c=P{16+148*f,77+165*f,169+111*f};
        }
        float k=(1.f+p.y)*(1.f/255.f);
        return {c.x*k,c.y*k,c.z*k};
    }
};
inline P tint(P c,double x){
    float k=x;
    return c.x<0?P{c.x,(1.f+c.y)*k-1.f,0}:P{c.x*k,c.y*k,c.z*k};
}
struct Form{
    Mesh parts;
    int lod;
    explicit Form(int level):lod(level){parts.reserve((1<<(level*2))*156);}
    void polygon(V a,V b,V c,V d,P col,float mat=paint,bool triangle=false){
        V n=(b-a).cross(c-a);
        if(n.dot(n)<1.e-14)n=(c-a).cross(d-a);
        if(n.dot(n)<1.e-14)return;
        n=n.unit();
        const P normal{float(n.x),float(n.y),float(n.z)};
        if(col.x>=0)col={col.x/255.f,col.y/255.f,col.z/255.f};
        auto add=[&](V v){parts.push_back({{float(v.x),float(v.y),float(v.z)},normal,col,mat});};
        add(a);add(b);add(c);
        if(!triangle){add(a);add(c);add(d);}
    }
    void tri(V a,V b,V c,P col,float mat=paint){polygon(a,b,c,c,col,mat,true);}
    void upper(double x0,double x1,double y0,double y1,double z,P col,float mat=paint){
        polygon({x0,y0,z},{x1,y0,z},{x1,y1,z},{x0,y1,z},col,mat);
    }
    void end(double x,double y0,double y1,double z0,double z1,P col,float mat=paint){
        polygon({x,y0,z0},{x,y1,z0},{x,y1,z1},{x,y0,z1},col,mat);
    }
    void side(double y,double x0,double x1,double z0,double z1,P col,float mat=paint){
        polygon({x1,y,z0},{x0,y,z0},{x0,y,z1},{x1,y,z1},col,mat);
    }
    void box(V mid,V half,P c,float mat=paint,bool bottom=false){
        V a=mid-half,b=mid+half;
        upper(a.x,b.x,a.y,b.y,b.z,c,mat);
        side(a.y,b.x,a.x,a.z,b.z,c,mat);side(b.y,a.x,b.x,a.z,b.z,c,mat);
        end(a.x,b.y,a.y,a.z,b.z,c,mat);end(b.x,a.y,b.y,a.z,b.z,c,mat);
        if(bottom)upper(b.x,a.x,a.y,b.y,a.z,c,mat);
    }
    void rod(V a,V z,double radius,P c,float mat=steel,int sides=4,bool caps=false){
        auto x=(z-a).unit(),y=x.cross(std::abs(x.z)>.9?V{1,0,0}:V{0,0,1}).unit()*radius,b=x.cross(y);
        V p=y;
        for(int j=1;j<=sides;j++){
            double q=2*M_PI*j/sides;
            V u=y*std::cos(q)+b*std::sin(q);
            polygon(a+p,a+u,z+u,z+p,c,mat);
            if(caps){tri(a,a+u,a+p,c,mat);tri(z,z+p,z+u,c,mat);}
            p=u;
        }
    }
    struct Rib { double aft,bow,w,z,round; };
    using Ring=std::array<V,8>;
    Ring ring(Rib p){
        double r=p.round;
        return {{{p.aft+r,-p.w,p.z},{p.bow-r,-p.w,p.z},{p.bow,-p.w+r,p.z},{p.bow,p.w-r,p.z},
                 {p.bow-r,p.w,p.z},{p.aft+r,p.w,p.z},{p.aft,p.w-r,p.z},{p.aft,-p.w+r,p.z}}};
    }
    void skin(Rib low,Rib high,P c,float mat=paint,bool roof=false){
        auto a=ring(low),b=ring(high);
        for(int i=0;i<8;i++)polygon(a[i],a[(i+1)%8],b[(i+1)%8],b[i],c,mat);
        if(roof)cap(high,c,mat);
    }
    void cap(Rib q,P c,float mat=paint){
        auto v=ring(q);
        polygon(v[0],v[1],v[4],v[5],c,mat);
        polygon(v[1],v[2],v[3],v[4],c,mat);
        polygon(v[5],v[6],v[7],v[0],c,mat);
    }
    // Exposed tyre sidewalls, rubber treads, recessed steel rims,
    // darker wheel houses, centre hubs and marker detail on close passes.
    void wheels(double x,double width,double r,bool twin=false){
        if(lod==0)return;
        if(lod==1){
            box({x,0,r*.88},{r*.89,width,r*.84},tyre,blacktop);return;
        }
        int n=lod>=3?14:8;
        double depth=(twin?.81:.52)*r;
        for(double s:{-1.,1.}){
            double face=width+.022;
            auto point=[&](int j,double ratio,double y){
                double t=2.*M_PI*j/n;
                return V{x+r*ratio*std::cos(t),s*y,r+r*ratio*std::sin(t)};
            };
            for(int i=0;i<n;i++){
                auto a=point(i,1.,face),b=point(i+1,1.,face);
                auto c=point(i,.586,face+.009),d=point(i+1,.586,face+.009);
                polygon(a,b,d,c,tyre,blacktop);
                if(i>=n/2||lod>=3)polygon(a,point(i,1.,face-depth),point(i+1,1.,face-depth),b,rubber,blacktop);
                if(i<n/2)polygon(a,b,point(i+1,1.132,face-.018),point(i,1.132,face-.018),coal,blacktop);
                tri(c,d,{x,face*s,r},tin,steel);
                if(lod>=3&&!(i&1))tri(point(i,.428,face+.023),point(i+1,.46,face+.023),point(i,.288,face+.025),bump,steel);
            }
            if(lod>=3)rod({x,s*face,r},{x,s*(face+.061),r},.241*r,rail,steel,8,true);
        }
    }
    void lights(double nose,double tail,double width,double height){
        if(lod<1)return;
        for(int k:{-1,1}){
            double p=k*width;
            end(nose+.017,p-.165,p+.165,height-.081,height+.063,lumen,lens);
            end(tail-.018,p-.127,p+.127,height-.092,height+.09,cherry,lens);
            if(lod>1){
                end(nose+.022,p+k*.113,p+k*.183,height-.081,height+.063,amber,lens);
                end(tail-.024,p-.127,p+.127,height+.09,height+.145,amber,lens);
            }
        }
        if(lod>1){end(nose+.016,-.258,.258,height-.05,height+.061,pale);end(tail-.02,-.254,.254,height-.05,height+.066,plate);}
    }
    void mirrors(double x,double w,double height,double size=.21){
        if(lod<2)return;
        for(double s:{-1.,1.}){
            rod({x,s*(w-.042),height+.211},{x+.10,s*(w+.242),height+.236},.033,coal,blacktop);
            box({x+.105,s*(w+.23),height},{.06,.111,size},coal,blacktop,true);
            if(lod==3)end(x+.039,s*(w+.14),s*(w+.32),height-.78*size,height+.86*size,tin,steel);
        }
    }
};
struct Placement {
    V p,f,l,u;
    double opacity=1.;
    const Vec3* viewer=nullptr;
    V point(V q)const {return p+f*q.x+l*q.y+u*q.z;}
    void add(Mesh& out,const Mesh& src,const Finish& paint,double dimension=1.)const{
        // Actor geometry is authored in local space so even the one-time
        // far-north conversion to float cannot corrupt its shading normals.
        if(opacity<=0.)return;
        const unsigned coverage=unsigned(std::clamp(opacity*255.+.5,1.,255.));
        size_t begin=out.size();out.resize(begin+src.size());
        auto convert=[](V a){return P{float(a.x),float(a.y),float(a.z)};};
        auto transform=[&](P q){return f*q.x+l*q.y+u*q.z;};
        const V origin=viewer?p-V{viewer->x,viewer->y,viewer->z}:p;
        for(size_t i=0;i<src.size();i++){
            const Vertex& v=src[i];
            V q=transform(v.p)*dimension+origin;
            float tag=coverage<255u?elements::fadeActor(v.kind,viewer!=nullptr,coverage):
                      viewer?elements::localActorTag(v.kind):v.kind;
            auto shade=paint.resolve(v.c);
            if(paint.parked&&elements::carGlass(v.kind))shade.z+=.5f;
            out[begin+i]={convert(q),convert(transform(v.n)),shade,tag};
        }
    }
};
template<class Deck>
inline Placement mount(const Land& land,const Deck& deck,V p,V f,double axle,double width,double range,double fade,double offset=0.,bool rail=false){
    // Fit at the actual wheels. A full-size bogie and a bus axle read
    // a finite run of rail or road. This short symmetric footprint gives
    // a consistent suspension response when entering a bend backwards,
    // skipping a frame, seeking the replay, or changing cameras.
    V l{-f.y,f.x,0.};
    auto weight=[&](double end,double length){
        double t=std::clamp((end-range)/length,0.,1.);
        return t*t*(3.-2.*t);
    };
    double pitch=rail||axle>3.?1.:weight(868.,179.);
    if(pitch>0.){
        double bank=weight(rail||axle>3.?640.:398.,102.);
        double smooth=width<.19?0.:rail?weight(987.,235.):weight(axle>2.?403.:171.,82.);
        double spread=rail?std::clamp(.35*axle,1.02,2.86):std::clamp(.44*axle,.46,1.58);
        auto height=[&](V q){return deck.height(land,q.x,q.y);};
        auto contact=[&](V q){
            double z=height(q);
            if(smooth>0.){
                double a=height(q+f*spread),b=height(q-f*spread);
                double half=std::clamp((a-z)+(b-z),-.30,.30);
                z+=.25*smooth*half;
            }
            return z;
        };
        double slope=0.;
        auto support=[&](V q){
            if(bank<=0.)return contact(q);
            double left=contact(q+l*width),right=contact(q-l*width);
            slope+=left-right;
            double mean=(left+right)*.5;
            return bank>=1.?mean:bank*mean+(1.-bank)*contact(q);
        };
        double front=support(p+f*(offset+axle)),rear=support(p+f*(offset-axle));
        double limit=rail?(width<.5?.047:.083):.133;
        l.z=bank*std::clamp(slope/(4.*width),-limit,limit);
        f.z=pitch*std::clamp((front-rear)/(2.*axle),-.32,.32);
        // The mid-axle line can be well ahead of the centre of a cab.
        // Keep the floor clear of a sharp crest between its two axles.
        double resting=std::max(p.z-.09,.5*(front+rear)-f.z*offset);
        p.z+=pitch*(resting-p.z);
    }
    p.z+=.012;
    f=f.unit();auto up=f.cross(l).unit();l=up.cross(f).unit();
    return {p,f,l,up,fade};
}
} // namespace groundfleet
