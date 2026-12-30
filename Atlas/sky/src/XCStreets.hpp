#pragma once
// Local road and railway ribbons, accompanied by mapped point features.
// Centre lines © OpenStreetMap contributors, ODbL. The surface profile,
// kerbs and road paint are inferred from the route class and adjacent uses.
#include "AtlasStreetJoins.hpp"
namespace xcstreets {
using ridge::XY;
using ridge::grain;
#include "AtlasSidewalks.hpp"
struct Ground{
    const reach::Page& t;const Land& land;bool air;
    Vec3 pos(XY p,float lift)const{return {p.x,p.y,xcgardens::groundAt(t,land,p)+lift};}
    bool clear(XY p)const{
        auto v=t.at(p.x,p.y);
        return (v&255)>128&&!(v>>31)&&(!air||(!airdrome::keepClear(p.x,p.y)&&!airdrome::onStand(p.x,p.y)));
    }
    int route(XY p)const{return (t.at(p.x,p.y)>>8)&255;}
    bool town(XY p)const{
        if(t.built.empty())return false;
        auto c=t.built[t.cell(p.x,p.y)];
        return c.roof>6||c.surface>128||c.surface==1;
    }
    // Clip the road bed to each triangle of the survey in page-local
    // coordinates. This retains the exact grade over a crest or stream bank.
    void surface(Mesh& dst,XY a,XY b,XY l,XY r,float w,float phase,float type,float tone,int flags,float bias)const{
        const XY base{float(t.x),float(t.y)};a=a-base;b=b-base;
        XY f=(b-a)*(1.f/(b-a).length()),v=f.left();
        XY q[]={a-l*w,b-r*w,b+r*w,a+l*w};
        float step=t.pitch();
        float lo=a.x,hi=a.x,bot=a.y,top=a.y;
        for(auto p:q){lo=std::min(p.x,lo);hi=std::max(p.x,hi);bot=std::min(p.y,bot);top=std::max(p.y,top);}
        float len=(b-a).length();
        // The adjacent survey may have a different pitch. Fit each half
        // to its own terrain, even when the centre line belongs next door.
        const int last=int(600/step)-1;
        for(int j=std::max(0,int(std::floor(bot/step)));j<=std::min(last,int(std::floor(top/step)));j++)
        for(int i=std::max(0,int(std::floor(lo/step)));i<=std::min(last,int(std::floor(hi/step)));i++){
            XY o{float(i*step),float(j*step)};
            auto z=[&](float dx,float dy){return xcgardens::nodeHeight(t,land,o.x+t.x+dx,o.y+t.y+dy);};
            float zx=z(step,0),zy=z(0,step);
            for(int h=0;h<2;h++){
                XY u[2][9]={{q[0],q[1],q[2],q[3]}};
                int count=4,side=0;
                auto clip=[&](XY n,float off){
                    if(count<3)return;
                    XY last=u[side][count-1];float e=n.dot(last-o)-off;
                    int m=0;
                    for(int k=0;k<count;++k){
                        XY p=u[side][k];float d=n.dot(p-o)-off;
                        if((d>=0)!=(e>=0))u[1-side][m++]=last+(p-last)*(e/(e-d));
                        if(d>=0)u[1-side][m++]=p;
                        last=p;e=d;
                    }
                    side=1-side;count=m;
                };
                float s=h?-1.f:1.f;
                clip({s,0},h?-step:0);clip({0,s},h?-step:0);clip({-s,-s},-s*step);
                if(count<3)continue;
                float za=h?z(step,step):z(0,0);
                auto vertex=[&](XY p){
                    float x=(p.x-o.x)/step,y=(p.y-o.y)/step;
                    float level=h?(x+y-1)*za+(1-y)*zx+(1-x)*zy:(1-x-y)*za+x*zx+y*zy;
                    float across=v.dot(p-a),run=f.dot(p-a);
                    float paint=1.f;
                    if(flags&2)paint=std::clamp((run-.7f*w)*.52f,0.f,1.f);
                    if(flags&4)paint*=std::clamp((len-run-.7f*w)*.52f,0.f,1.f);
                    return Vertex{{base.x+p.x,base.y+p.y,level+bias},{across/w,(phase+run)/9.f,type},
                                  {tone,(type==12.f||type>32.f)?tone*.94f:paint,tone-.021f},1.75f};
                };
                auto p=u[side];
                Vertex A=vertex(p[0]),B=vertex(p[1]);
                for(int k=2;k<count;k++){
                    auto C=vertex(p[k]);
                    if((p[k-1]-p[0]).left().dot(p[k]-p[0])>.0009f){
                        dst.push_back(A);dst.push_back(B);dst.push_back(C);
                    }
                    B=C;
                }
            }
        }
    }
    // Clip paint, kerbstones and verges to the same page as the road.
    // Interpolate offsets above ground, then query this survey at each
    // new corner. An off-page vertex would otherwise use the broad DEM.
    struct Corner {XY p;float lift,u,v;};
    void trim(Mesh& dst,Corner a,Corner b,Corner c,Corner d,float mat,Vec3 tint,bool reverse=false)const{
        auto corner=[&](Corner k){return Vertex{pos(k.p,k.lift),{k.u,k.v,mat},tint,1.75f};};
        float x=t.x,y=t.y;
        float lo=std::min({a.p.x,b.p.x,c.p.x,d.p.x}),hi=std::max({a.p.x,b.p.x,c.p.x,d.p.x});
        float bot=std::min({a.p.y,b.p.y,c.p.y,d.p.y}),top=std::max({a.p.y,b.p.y,c.p.y,d.p.y});
        if(lo>=x+600||bot>=y+600||hi<x||top<y)return;
        if(lo>=x&&bot>=y&&hi<=x+600&&top<=y+600){
            Vertex A=corner(a),B=corner(b),C=corner(c),D=corner(d);
            if(!reverse)dst.insert(dst.end(),{A,B,C,A,C,D});
            else dst.insert(dst.end(),{A,C,B,A,D,C});
            return;
        }
        Corner buffer[2][12]={{a,b,c,d}};
        int n=4,side=0;
        auto clip=[&](bool vertical,float edge,float sign){
            if(n<3)return;
            auto dist=[&](Corner k){return ((vertical?k.p.x:k.p.y)-edge)*sign;};
            auto prev=buffer[side][n-1];float v=dist(prev);
            int m=0;
            for(int i=0;i<n;++i){
                auto next=buffer[side][i];float u=dist(next);
                if((v<0)!=(u<0)){
                    float f=v/(v-u);
                    Corner q{prev.p+(next.p-prev.p)*f,prev.lift+(next.lift-prev.lift)*f,
                              prev.u+(next.u-prev.u)*f,prev.v+(next.v-prev.v)*f};
                    (vertical?q.p.x:q.p.y)=edge;
                    buffer[1-side][m++]=q;
                }
                if(u>=0)buffer[1-side][m++]=next;
                prev=next;v=u;
            }
            side=1-side;n=m;
        };
        if(lo<x)clip(true,x,1);
        if(hi>x+600)clip(true,x+600,-1);
        if(bot<y)clip(false,y,1);
        if(top>y+600)clip(false,y+600,-1);
        if(n<3)return;
        auto src=buffer[side];
        Vertex A=corner(src[0]),B=corner(src[1]);
        for(int i=2;i<n;i++){
            Vertex C=corner(src[i]);
            if(reverse)dst.insert(dst.end(),{A,C,B});
            else dst.insert(dst.end(),{A,B,C});
            B=C;
        }
    }
    void mark(Mesh& dst,XY mid,XY f,float l,float w,Vec3 colour={.84f,.83f,.755f})const{
        XY v=f.left()*w;XY a=mid-f*l,b=mid+f*l;
        auto pt=[](XY p){return Corner{p,.099f,12,0};};
        trim(dst,pt(a-v),pt(b-v),pt(b+v),pt(a+v),6,colour);
    }
    void segment(Mesh& dst,const Segment& s,const MappedWalks* walks=nullptr)const{
        XY a{t.x+s.ax/32.f,t.y+s.ay/32.f},b{t.x+s.bx/32.f,t.y+s.by/32.f};
        float len=(b-a).length(),w=s.half*.001f;
        if(len<.045f||len>18.1f||w<1.f||w>7.5f)return;
        // Skip segments retained solely to resolve a shared mitre.
        if(std::min(a.x,b.x)>t.x+620||std::max(a.x,b.x)<t.x-20||
           std::min(a.y,b.y)>t.y+620||std::max(a.y,b.y)<t.y-20)return;
        XY mid=(a+b)*.5f;
        if(!clear(mid))return;
        XY f=(b-a)*(1.f/len),v=f.left(),l{s.lx*.0001f,s.ly*.0001f},r{s.rx*.0001f,s.ry*.0001f};
        if(l.dot(v)<.56f||l.dot(v)>1.2f||std::abs(l.dot(f))*w>.55f*len)l=v;
        if(r.dot(v)<.56f||r.dot(v)>1.2f||std::abs(r.dot(f))*w>.55f*len)r=v;
        int k=s.kind,routeAt=route(mid);
        bool rail=k==16;
        if(routeAt==225||(rail&&routeAt>=155))return;
        float phase=s.phase*.002f;
        bool fast=k<=2,dual=k==1||((s.flags&1)&&fast);
        float mat=rail?12.f:dual?(w>5.45f?13.f:2.f):k>=17?1.f:
                  (s.flags&1)?0.f:k<=3?2.f:k<=5&&w>2.63f?3.f:0.f;
        if(t.paint&&rail){
            // The gauge controls the position of the running rails. The
            // smaller trackbed also restores grass close to miniature lines.
            int gauge=t.paint->lanes(t.x,t.y,0,s.key);
            if(gauge){mat=32.f+gauge;w=gauge<=3?1.f:1.36f;}
        }
        if(t.paint&&(k==1||(s.flags&1))&&k<=3){
            int n=t.paint->lanes(t.x,t.y,k,s.key);
            if(n){
                // Keep the verge in place. Expand only where the former
                // generic motorway width cannot contain the marked lanes.
                w=std::max(w,n==4?6.42f:n==3?4.93f:n==2?3.22f:0.f);
                mat=n==4?32.f:n==3?13.f:n==2?2.f:1.f;
            }
        }
        float tone=(rail?.385f:fast?.34f:k==8?.43f:.37f)+.065f*grain(133u*s.key+57);
        float bias=rail?.032f:.044f+.002f*std::max(0,9-k)+.001f*grain(s.key+171);
        surface(dst,a,b,l,r,w,phase,mat,tone,rail?0:s.flags,bias);
        if(rail||k==8||k>=17)return;
        // Side-road give way markings at resolved three-way junctions.
        for(int dir:{1,-1})if(s.flags&(dir==1?8:16)){
            XY p=dir==1?a:b;
            XY d=f*float(dir);
            for(float j:{4.72f,5.09f})for(int i=0;i<4;i++)
                mark(dst,p+d*j-d.left()*(w*(.13f+.229f*i)),d,.073f,.075f*w);
            if(len>=10.f&&w>=2.3f){
                // UK left-hand approach. Keep the tip on the minor arm.
                XY c=p+d*6.48f-d.left()*(w*.5f);
                mark(dst,c,d,.08f,w*.285f);
                for(float side:{-1.f,1.f}){
                    auto from=c+d.left()*(w*.285f*side);
                    auto edge=c+d*2.84f-from;
                    mark(dst,from+edge*.5f,edge*(1.f/edge.length()),edge.length()*.5f,.071f);
                }
                mark(dst,p+d*6.44f,d,1.42f,.057f);
            }
        }
        int n=std::max(1,int(std::ceil(len/4.8f)));
        for(float side:{-1.f,1.f}){
            auto look=[&](float dr){return mid+v*((w+dr)*side);};
            bool urban=!fast&&(k==7||town(look(4))||town(look(10))||town(look(16)));
            float sw=urban?(k==7?1.48f:1.73f):fast?2.23f:1.32f;
            float shade=.041f*grain(73*s.key+23);
            for(int j=0;j<n;j++){
                float u=float(j)/n,z=float(j+1)/n;
                if((s.flags&2)&&u*len<2.7f)u=2.7f/len;
                if((s.flags&4)&&(1-z)*len<2.7f)z=1.f-2.7f/len;
                if((z-u)*len<.5f)continue;
                XY p=a+(b-a)*u,q=a+(b-a)*z;
                XY g=(l+(r-l)*u)*side,h=(l+(r-l)*z)*side;
                XY probe=(p+q+(g+h)*(w+1.23f))*.5f;
                int kind=route(probe);
                if(kind>=150||kind==104||!clear(probe))continue;
                if(!t.built.empty()&&t.built[t.cell(probe.x,probe.y)].roof>26)continue;
                auto strip=[&](float i0,float i1,float tip,float end,float U,float V,float tile,Vec3 c){
                    float d0=(phase+len*u)/9.f,d1=(phase+len*z)/9.f;
                    trim(dst,{p+g*(w+i0),tip,U,d0},{q+h*(w+i0),tip,U,d1},
                             {q+h*(w+i1),end,V,d1},{p+g*(w+i1),end,V,d0},tile,c,side<0);
                };
                if(urban){
                    auto mapped=walks?walks->edge((p+q+(g+h)*w)*.5f,f,v*side):MappedWalks::Edge{};
                    bool dropped=kind>=45||mapped.dropped;
                    // A cast-iron gully cover every 36 m along a raised
                    // kerb. Preserve the whole-way phase across page joins.
                    float where=side>0?11.42f:28.23f;
                    float offset=std::fmod(36.f+where-phase,36.f);
                    if(!dropped&&offset>len*u+.36f&&offset<len*z-.36f){
                        auto mouth=a+f*offset+v*((w-.24f)*side);
                        mark(dst,mouth,f,.29f,.177f,{.198f,.189f,.166f});
                    }
                    float rise=dropped?.083f:.161f;
                    strip(-.025f,.002f,.012f,rise,10,11,6,{.31f,.304f,.273f});
                    strip(.002f,.172f,rise,rise,8,9,6,{.63f,.619f,.57f});
                    strip(.172f,mapped.detached?.254f:sw,rise-.007f,mapped.detached?.029f:.078f,0,1,6,{.494f+shade,.481f+shade,.454f+shade});
                }else strip(-.065f,sw,.036f,.033f,0,1,15,{.454f+shade,.484f+shade,.296f+shade});
            }
        }
    }
    // Street furniture inferred only at raised residential footways.
    // One station per long stretch, avoiding entrances, trees and crosses.
    template<class Box> void cabinets(Index idx,const reach::Entry& e,Mesh* dst,Box box)const{
        int budget=12+e.tier*9;
        for(unsigned i=0;i<idx.count&&budget;i++){
            Segment s;std::memcpy(&s,idx.bytes+i*sizeof(Segment),sizeof(s));
            if(s.kind<4||s.kind>7||s.flags&6||s.half<1650||s.half>5400)continue;
            unsigned seed=fieldwork::hash(uint32_t(t.id)*1327u+s.key*937u+uint32_t(s.phase));
            if(grain(seed)>.175f)continue;
            XY a{t.x+s.ax/32.f,t.y+s.ay/32.f},b{t.x+s.bx/32.f,t.y+s.by/32.f};
            float length=(b-a).length();
            if(length<8.4f||length>18.1f)continue;
            XY d=(b-a)*((grain(seed+1)<.5f?-1.f:1.f)/length),v=d.left();
            XY mid=(a+b)*.5f;
            bool cabinet=grain(seed+2)<.44f;
            XY centre=mid+v*(s.half*.001f+(cabinet?1.14f:.398f));
            if(centre.x<t.x+2||centre.y<t.y+2||centre.x>t.x+598||centre.y>t.y+598)continue;
            if(!town(centre+v*8)&&!town(centre+v*14))continue;
            auto free=[&](XY p){
                auto k=t.cell(p.x,p.y);
                return clear(p)&&route(p)<24&&((t.map[k]>>16)&255)<5&&!(t.pasture[k]&255)&&
                       (t.built.empty()||!t.built[k].roof);
            };
            if(!free(centre+v*.51f)||!free(centre+v*.68f+d*1.21f)||!free(centre+v*.68f-d*1.21f)||
                xcfootways::near(t,e,centre,1.4f))continue;
            float z=pos(centre,0).z;
            if(std::abs(pos(centre+d,0).z-pos(centre-d,0).z)>.27f)continue;
            float l=cabinet?.54f:.083f,w=cabinet?.192f:.083f,h=cabinet?1.16f:.938f;
            box(centre.x,centre.y,d.x,d.y,l,w,z-.087f,z+h);
            --budget;if(!dst)continue;
            auto corner=[&](float x,float y,float up){
                XY p=centre+d*x+v*y;return Vec3{p.x,p.y,z+up};
            };
            auto solid=[&](float low,float top,Vec3 c){
                auto a=corner(-l,-w,low),b=corner(l,-w,low),x=corner(l,w,low),y=corner(-l,w,low);
                auto A=corner(-l,-w,top),B=corner(l,-w,top),X=corner(l,w,top),Y=corner(-l,w,top);
                ridge::quad(*dst,a,b,B,A,c,.81f);ridge::quad(*dst,b,x,X,B,c,.81f);
                ridge::quad(*dst,x,y,Y,X,c,.81f);ridge::quad(*dst,y,a,A,Y,c,.81f);
                ridge::quad(*dst,A,B,X,Y,c);
            };
            if(cabinet){
                solid(-.087f,h,{73,86,68});
                ridge::quad(*dst,corner(-.016f,-.21f,.19f),corner(.016f,-.21f,.19f),
                        corner(.016f,-.21f,1.11f),corner(-.016f,-.21f,1.11f),{41,51,46});
            }else{
                solid(-.087f,h,{57,62,58});l=w=.096f;solid(.685f,.795f,{222,209,169});
            }
        }
    }
    // Use the same origins and post heights for scenery and physical contact.
    template<class Box> void furniture(Index idx,Mesh* dst,Box box)const{
        for(unsigned j=0;j<idx.nodes;j++){
            Point s;std::memcpy(&s,idx.bytes+idx.count*sizeof(Segment)+j*sizeof(s),sizeof(s));
            XY p{t.x+s.x/32.f,t.y+s.y/32.f},f{s.fx/16000.f,s.fy/16000.f},v=f.left();
            int k=s.kind;float w=s.half/24.f,side=s.offset<0?-1.f:1.f;
            if(k<1||k>12||w<1||w>8||std::abs(f.dot(f)-1.f)>.05f||!clear(p))continue;
            if(dst){
                if(k==4)for(int i=-int(w-.4f);i<=int(w-.4f);i++)
                    mark(*dst,p+v*float(i),f,1.36f,.25f);
                if(k==5)for(int i=-7;i<=7;i++){
                    float a=i*.15f;mark(*dst,p+v*a,f,std::sqrt(1.32f-a*a),.079f);
                }
                if(k==12)for(float sign:{1.f,-1.f})for(int i=0;i<6;i++)
                    mark(*dst,p+v*(sign*w*.48f)+f*(sign*(.64f-i*.196f)),f,.105f,.73f-i*.11f);
            }
            if(k==5||k==12)continue;
            bool pair=k==3||k==4||k==10;
            for(int i=0;i<(pair?2:1);i++){
                float dir=i?-side:side;XY u=v*dir,d=f*dir;
                bool mapped=k==1||k==2||k==8||k==9||k==10;
                float shift=mapped?std::max(0.f,w+.42f-std::abs(.01f*s.offset)):w+.48f;
                XY centre=p+u*(k==11?0.f:shift);
                if(k==10&&i)centre=p-u*(w+.55f+std::abs(.01f*s.offset));
                if(k==3)centre=centre+f*(1.8f*dir);
                if(!clear(centre)||(!t.built.empty()&&t.built[t.cell(centre.x,centre.y)].roof>23))continue;
                int paving=route(centre);
                if(k!=11&&(paving==225||paving==104||paving>=206))continue;
                float z=pos(centre,0).z;
                float h=k==1?6.4f:k==9?1.34f:k==3?3.43f:k==11?.94f:2.59f;
                float span=k==9?.245f:k==11?.17f:.078f;
                box(centre.x,centre.y,d.x,d.y,span,span,z-.1f,z+h);
                if(!dst)continue;
                Mesh& mesh=*dst;
                auto prism=[&](float x,float y,float l,float w,float bottom,float top,Vec3 colour){
                    Vec3 points[8];
                    for(int h=0;h<8;h++){
                        XY a=centre+d*(x+((h+1)&2?l:-l))+u*(y+(h&2?w:-w));
                        points[h]={a.x,a.y,z+(h&4?top:bottom)};
                    }
                    for(int b=0;b<4;b++){
                        int e=(b+1)&3;
                        ridge::quad(mesh,points[b],points[e],points[e+4],points[b+4],colour,.78f);
                    }
                    ridge::quad(mesh,points[4],points[5],points[6],points[7],colour);
                };
                Vec3 steel{137,143,141},white{221,219,198},dark{46,49,45},red{192,39,32},yellow{224,173,29};
                if(k==9){
                    prism(0,0,.24f,.22f,-.04f,.36f,dark);
                    prism(0,0,.24f,.22f,.36f,1.27f,red);
                    prism(0,0,.27f,.25f,1.27f,1.34f,red);
                    prism(0,-.225f,.145f,.02f,1,1.077f,dark);
                    prism(0,-.225f,.089f,.02f,.68f,.918f,white);
                }else if(k==11){
                    prism(0,0,.31f,.24f,-.06f,.28f,white);
                    prism(0,0,.154f,.17f,.27f,.88f,yellow);
                    prism(0,0,.15f,.16f,.58f,.92f,{40,74,143});
                }else{
                    prism(0,0,.057f,.057f,-.08f,h,k==4||k==3?dark:steel);
                    if(k==1){
                        prism(0,-.54f,.063f,.59f,h-.1f,h,steel);
                        prism(0,-1.09f,.152f,.36f,h-.166f,h+.036f,white);
                    }else if(k==2){
                        prism(0,.249f,.046f,.318f,h-.385f,h+.04f,white);
                        prism(0,.249f,.051f,.31f,h-.394f,h-.291f,red);
                        prism(0,.114f,.056f,.15f,1.17f,1.58f,white);
                    }else if(k==3||k==10){
                        prism(0,0,.142f,.212f,h-.96f,h+.06f,dark);
                        for(int a=0;a<3;a++)prism(.142f,0,.038f,.089f,h-.235f-.285f*a,h-.066f-.285f*a,a==0?red:dark);
                    }else if(k==4){
                        for(int a=0;a<4;a++)prism(0,0,.064f,.064f,.58f*a,.58f*a+.29f,white);
                        prism(0,0,.127f,.127f,h-.13f,h+.13f,yellow);
                    }else if(k==8)prism(0,0,.29f,.22f,h-.26f,h+.28f,yellow);
                    else{
                        prism(0,0,.041f,.283f,h-.5f,h+.054f,red);
                        if(k==6)prism(0,0,.049f,.211f,h-.425f,h-.023f,white);
                        else prism(0,0,.049f,.19f,h-.261f,h-.19f,white);
                    }
                }
            }
        }
    }
};
// Low bramble and grasses on unpaved verges. Sample the same root
// positions on the physics pass. Gardens own the built-up frontages.
inline void margins(reach::Page& t,const Land& land,const reach::Entry& e,Mesh& dst){
    if(!e.streets.data)return;
    Index idx(e);Ground ground{t,land,airdrome::tile(t.x,t.y)};
    int left=59+23*e.tier;
    Mesh unused;
    for(unsigned i=0;i<idx.count&&left>0;i++){
        Segment s;std::memcpy(&s,idx.bytes+i*sizeof(Segment),sizeof(Segment));
        if(s.kind>6||s.half<1250||s.half>7400)continue;
        XY a{t.x+s.ax/32.f,t.y+s.ay/32.f},b{t.x+s.bx/32.f,t.y+s.by/32.f};
        float len=(b-a).length();
        if(len<3.7f||len>18.1f)continue;
        XY f=(b-a)*(1.f/len);
        for(int j=0;j<2;j++){
            XY v=f.left()*(j?-1.f:1.f);
            unsigned seed=fieldwork::hash(s.key*9513u+unsigned(t.id)*383u+i*859u+j*1771u);
            float width=.001f*s.half;
            if(grain(seed)>.71f||ground.town((a+b)*.5f+v*(width+9)))continue;
            bool grass=grain(seed+1)<.64f;
            float offset=width+(grass?1.28f:2.18f)+grain(seed+17)*.56f;
            for(float d=1.2f+grain(seed+23)*4.7f;d<len-1.22f&&left>0;d+=1.f+grain(seed+51)*1.22f){
                seed+=3727;
                auto p=a+f*d+v*(offset+.38f*grain(seed+3));
                if(p.x<t.x+1||p.y<t.y+1||p.x>t.x+599||p.y>t.y+599)continue;
                auto at=t.cell(p.x,p.y);
                if(!ground.clear(p)||ground.route(p)>8||((t.map[at]>>16)&255)>5||
                    (t.pasture[at]>>8)>2||ground.town(p)||xcfootways::near(t,e,p,1.1f))continue;
                if(ground.route(p+v*.89f)>43||ground.route(p-v*.59f)>100)continue;
                float h=grass?.32f+.42f*grain(seed+5):.73f+.65f*grain(seed+6);
                grove::plant(dst,unused,seed,ground.pos(p,-.146f),h+.15f,1.42f,false,
                             .86f+.13f*grain(seed+11),.2f,0,0,grass);
                --left;
            }
        }
    }
}
inline void draw(reach::Page& t,const Land& land,const reach::Entry& e,bool detail,Mesh& dst){
    if(!detail)return;
    MappedWalks walks(t,land);walks.draw(dst);
    Index idx(e);Ground surface{t,land,airdrome::tile(t.x,t.y)};
    const StreetJoints joints(idx,&t);
    for(const auto& s:joints.roads)surface.segment(dst,s,&walks);
    surface.furniture(idx,&dst,[](auto...){});
    surface.cabinets(idx,e,&dst,[](auto...){});
}
template<class Emit> inline void contacts(reach::Page& t,const Land& land,const reach::Entry& e,Emit emit){
    Ground ground{t,land,airdrome::tile(t.x,t.y)};
    ground.furniture(Index(e),nullptr,emit);ground.cabinets(Index(e),e,nullptr,emit);
}
} // namespace xcstreets
