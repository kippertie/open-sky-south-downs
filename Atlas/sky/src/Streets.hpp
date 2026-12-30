#pragma once
// Included inside ridge after traceStrip. All metre coordinates come from
// Ridge.bin and its companion profile. No separate simulation of traffic.
namespace streets {
struct Stretch {
    size_t i; float run; int kind; bool start,stop;
};
struct Border {
    size_t i; int side,type; float lo,hi;
};
struct Drive {
    size_t id; XY start,axis; float depth,half,left,right; int walk;
};
struct Corner {XY a,b,centre,l,r;};
struct Cell {
    std::vector<Corner> returns;
    std::vector<Stretch> roads;
    std::vector<Border> edges;
    std::vector<Drive> drives;
};
struct Data {
    std::vector<Cell> cells=std::vector<Cell>(cols*rows);
    std::vector<size_t> wayOf;
    bool load(const std::string& root,const Map& map){
        std::ifstream f(root+"/Streets.txt");
        std::string magic;
        size_t ways,houses,n,m,d,bends;
        if(!(f>>magic>>ways>>houses>>n>>m>>d>>bends)||magic!="G5"||ways!=map.ways.size()
           ||houses!=map.streetCentres.size()||n>map.points.size()||m>n*12||d>houses||bends>m)return false;
        wayOf.assign(map.points.size(),ways);
        std::vector<float> runs(ways);
        for(size_t k=0;k<n+m;k++){
            char tag; size_t w,j;
            if(!(f>>tag>>w>>j)||w>=ways)return false;
            const auto& way=map.ways[w];
            if(j>=way.end-way.first-1||way.kind<Lane||way.kind>Dual)return false;
            size_t i=way.first+j;
            auto a=map.points[i],b=map.points[i+1];
            float len=(b-a).length();
            if(len<.1f)return false;
            Cell& c=cells[cellOf((a+b)*.5f)];
            if(k<n){
                int paint;bool start,stop;
                if(tag!='S'||!(f>>paint>>start>>stop)||paint<0||paint>4||wayOf[i]!=ways)return false;
                wayOf[i]=w;
                c.roads.push_back({i,runs[w],paint,start,stop});
                runs[w]+=len;
            }else{
                int sign,type;float lo,hi;
                if(tag!='B'||!(f>>sign>>type>>lo>>hi)||wayOf[i]!=w||(sign!=1&&sign!=-1)
                   ||type<0||type>4||!(lo>=0&&hi>lo&&hi<len+.012f))return false;
                c.edges.push_back({i,sign,type,lo,std::min(hi,len)});
            }
        }
        for(size_t j=0;j<d;j++){
            char tag;Drive q;
            if(!(f>>tag>>q.id>>q.start.x>>q.start.y>>q.axis.x>>q.axis.y>>q.depth>>q.half>>q.left>>q.right>>q.walk)
              ||tag!='D'||q.id>=houses||q.walk<0||q.walk>4||!(q.depth>2.8f&&q.depth<=18.f&&q.half>.8f&&q.half<1.6f&&
              q.left>=q.half&&q.right>=q.half&&q.left<=5.5f&&q.right<=5.5f&&std::abs(q.axis.length()-1)<.001f&&
              (map.streetCentres[q.id]-q.start).length()<30.f))return false;
            auto p=map.streetCentres[q.id];
            if(!airdrome::customBuilding(p.x,p.y))cells[cellOf(q.start)].drives.push_back(q);
        }
        for(size_t j=0;j<bends;j++){
            char tag;Corner q;
            if(!(f>>tag>>q.a.x>>q.a.y>>q.b.x>>q.b.y>>q.centre.x>>q.centre.y>>q.l.x>>q.l.y>>q.r.x>>q.r.y)
                ||tag!='C'||!(q.centre.x>=-10&&q.centre.y>=-10&&q.centre.x<24010&&q.centre.y<9010&&
                  (q.a-q.centre).length()<4&&(q.b-q.centre).length()<4&&std::abs(q.l.length()-1)<.001f&&
                  std::abs(q.r.length()-1)<.001f))return false;
            cells[cellOf(q.centre)].returns.push_back(q);
        }
        f>>std::ws;
        return f.eof();
    }
};
inline bool landuse(Scene& s,const std::string &root){
    std::ifstream file(root+"/Neighbourhoods.txt");
    int w,h,l,r,y,kind;
    std::string magic;
    if(!(file>>magic>>w>>h)||magic!="G5"||w!=s.ground.w||h!=s.ground.h)return false;
    static constexpr Vec3 palette[]={{},{104,117,71},{121,119,112},{154,139,111},{106,104,102}};
    s.plots.clear();
    s.surfaces.assign(s.ground.pixels.size(),0);
    int count=0,prev=0;
    while(file>>y){
        if(!(file>>l>>r>>kind)||l<0||l>=r||r>w||y<0||y>=h||kind<1||kind>4||y*w+l<prev)return false;
        prev=y*w+r;
        for(int x=l;x<r;x++){
            auto i=y*w+x;
            s.surfaces[i]=kind==1?2:kind==3?4:3;
            float weather=.043f*std::sin(.143f*x+.099f*y)+.028f*std::cos(.28f*x-.147f*y);
            Vec3 c=scaled(palette[kind],.962f+weather+.076f*grain(i));
            paint(s.ground.pixels[i],c,kind==1?.81f:.86f);
            int plot=((y*2+1)/5)*4800+(x*2+1)/5;
            s.cultivation.pixels[plot]&=0xff00ffffu;
            ++count;
        }
    }
    std::fprintf(stderr,"G5 settlement pixels %d at two metres\n",count);
    return file.eof()&&count>0;
}
#include "RoadProfile.hpp"
#include "Roadside.hpp"
#include "StreetDetails.hpp"
#include "Washington.hpp"
struct Bush {XY p;float height,width;uint32_t seed;bool planted;};

// Low retaining walls and a pale concrete arris on paved streets. The small
// cross section follows the actual slope, even where the pavement curves.
inline void lip(Scene& s,XY a,XY b,XY normal,float height,float depth,Vec3 wall,Vec3 cap){
    int n=std::max(1,int(std::ceil((b-a).length()/3.15f)));
    auto ring=[&](int k){
        XY p=a+(b-a)*(float(k)/n),q=p+normal*depth;
        float floor=landZ(s.land,p),z=floor+height;
        if(height<.2f){
            XY near=p-normal*.06f;
            z=std::max(z,float(s.traffic.grade.height(s.land,near.x,near.y))+height);
        }
        return std::array<Vec3,4>{{{p.x,p.y,floor-.05f},{p.x,p.y,z},{q.x,q.y,z},{q.x,q.y,floor-.05f}}};
    };
    auto l=ring(0);
    for(int k=1;k<=n;k++){
        auto r=ring(k);
        if(height<.2f){
            // Use the actual ground run for the kerb joints. Reset the
            // phase at driveway cuts, never inside one continuous strip.
            float v=(b-a).length()/(9.f*n);
            auto emit=[&](Vec3 p,float u,float t,Vec3 c){
                s.world.push_back({p,{u,t,6.f},scaled(c,1.f/255.f),1.75f});
            };
            auto band=[&](int j,float u,Vec3 bottom,Vec3 top){
                emit(l[j],u,(k-1)*v,bottom);emit(r[j],u,k*v,bottom);emit(r[j+1],u+1,k*v,top);
                emit(l[j],u,(k-1)*v,bottom);emit(r[j+1],u+1,k*v,top);emit(l[j+1],u+1,(k-1)*v,top);
            };
            band(0,10.f,scaled(wall,.44f),wall);
            band(1,8.f,cap,scaled(cap,.78f));
        }else{
            quad(s.world,l[0],r[0],r[1],l[1],wall,.49f);
            quad(s.world,l[1],r[1],r[2],l[2],cap);
            quad(s.world,r[3],l[3],l[2],r[2],wall,.7f);
        }
        l=r;
    }
}

inline double addDeck(Scene& s,const Map& map,const Data& data,const Cell& c,const Grading& profile,const GroundLight& sun){
    double km=0;
    // Deck above the cut turf and dropped entrances. Miter the strips
    // and continue the painted dash phase through successive sections.
    for(auto section:c.roads){
        size_t i=section.i;
        const Way& w=map.ways[data.wayOf[i]];
        if((w.flags&2)&&s.district.data){
            auto p=map.points[i];
            int col=int(std::floor((p.x-reach::west)/600.f)),row=int(std::floor((p.y-reach::south)/600.f));
            bool swept=false;
            if(reach::valid(col,row)){
                const auto& spans=s.district.data->table[row*reach::columns+col].spans;
                for(auto& span:spans)if(span.kind==0)for(auto& v:span.points)
                    if(std::hypot(p.x-v.x,p.y-v.y)<8.f)swept=true;
            }
            if(swept)continue;
        }
        XY a=map.points[i],b=map.points[i+1];
        float length=(b-a).length(),width=.50f*w.width;
        XY f=(b-a)*(1.f/length);
        XY u=side(map,w,i),v=side(map,w,i+1);
        float start=std::fmod(section.run,9.f);
        float age=grain(uint32_t(w.first)*131+33);
        float tone=(section.kind==4?.54f:w.kind==Lane?.392f:w.kind==Road?.387f:.358f)+.073f*age;
        float bias=.035f+.0026f*(w.kind-Lane)+.002f*grain(uint32_t(w.first));
        profile.split(i,0,length,[&](const Grading::Section& part){
            XY l=part.from==0?a:a+f*part.from,r=part.to==length?b:a+f*part.to;
            XY normalL=part.from==0?u:f.left(),normalR=part.to==length?v:f.left();
            XY pts[]={l-normalL*width,r-normalR*width,r+normalR*width,l+normalL*width};
            Vec3 face[3];
            int count=0;
            bool raised=false;
            traceStrip(s,pts,0,0,23700,8700,[&](XY p,float z,float,float){
                float dist=f.dot(p-a),across=f.left().dot(p-a),lateral=across/width;
                float station=part.station(dist,across,normalL.dot(f),normalR.dot(f));
                float paint=section.start?sat((dist-width*.62f)*.42f):1.f;
                if(section.stop)paint*=sat((length-dist-width*.62f)*.42f);
                float deck=part.elevation(z,station);
                // The green component is the marking mask, never colour.
                float light=.25f+.75f*sun.at(p);
                Vec3 c{tone*light,paint,(tone-(.011f+.018f*age))*light};
                s.world.push_back({{p.x,p.y,deck+bias},{lateral,(start+dist)/9.f,float(section.kind)},c,1.75f});
                face[count++]={p.x,p.y,deck};
                raised|=deck>z+.001f;
                if(count==3){
                    if(raised)s.traffic.grade.add(face[0],face[1],face[2]);
                    count=0;raised=false;
                }
            });
        });
        km+=length*.001;
    }
    return km;
}

inline bool build(Scene& s,const Map& map,const std::string& root,const Image& canopy,landscape::Shadows& shadows,const std::vector<uint8_t>& blocked,const GroundLight& sun){
    Data data;
    Roadside roadside;
    if(!data.load(root,map)||!roadside.load(root))return false;
    s.traffic.grade.reset();
    Grading profile(s.land,map,data);
    Details details(map,data);
    Grid grid(s.ground.w,s.ground.h);
    Mesh spare;
    size_t parked=0,kerbs=0,plants=0,drives=0,walls=0;
    double km=0;
    for(size_t cell=0;cell<data.cells.size();cell++){
        const auto& c=data.cells[cell];
        std::vector<Bush> bushes;
        int first=int(s.world.size());
        km+=addDeck(s,map,data,c,profile,sun);
        for(const auto& edge:c.edges){
            size_t i=edge.i;
            const auto &w=map.ways[data.wayOf[i]];
            if((w.flags&2)&&s.district.data)continue;
            XY a=map.points[i],b=map.points[i+1];
            float length=(b-a).length(),r=w.width*.5f;
            XY f=(b-a)*(1.f/length),n=f.left()*float(edge.side);
            bool path=edge.type==1||edge.type==2;
            float spread=path?(edge.type==1?1.49f:2.54f):w.kind>=Main?2.38f:edge.type==4?1.04f:1.52f;
            auto end=[&](float distance,float extra){
                XY norm=n;
                if(distance<.01f)norm=side(map,w,i)*float(edge.side);
                else if(distance>length-.01f)norm=side(map,w,i+1)*float(edge.side);
                return a+f*distance+norm*(r+extra);
            };
            uint32_t seed=uint32_t(i)*1099u+(edge.side>0?22u:71u)+uint32_t(53*edge.lo);
            float scale=.9f+.18f*grain(uint32_t(w.first)+23);
            Vec3 colour=scaled(path?Vec3{.545f,.524f,.483f}:Vec3{.455f,.491f,.295f},scale);
            float layer=path?(edge.type==1?6.f:7.f):5.f;
            float base=.014f+.003f*grain(uint32_t(w.first));
            profile.split(i,edge.lo,edge.hi,[&](const Grading::Section& part){
                // Share the station divisions with the deck. Return the
                // down-slope verge to the exact mesh along its outer edge.
                auto fillWidth=[&](float along){
                    XY p=end(along,0);
                    float ground=float(RoadGrade::ground(s.land,p.x,p.y));
                    float rise=part.elevation(ground,along)-ground;
                    float room=w.kind==Dual?.68f:path?2.65f:10.f;
                    return std::clamp((rise-.30f)*1.48f,0.f,room);
                };
                float l=spread+fillWidth(part.from),h=spread+fillWidth(part.to);
                auto band=[&](float inside,float left,float right,bool walk){
                    XY pa=end(part.from,inside),pb=end(part.to,inside),pc=end(part.to,right),pd=end(part.from,left);
                    float start=(end(part.from,1)-end(part.from,0)).dot(f);
                    float stop=(end(part.to,1)-end(part.to,0)).dot(f);
                    XY pts[]={pa,pb,pc,pd};
                    if(edge.side<0){std::swap(pts[0],pts[1]);std::swap(pts[2],pts[3]);}
                    traceStrip(s,pts,0,0,23700,8700,[&](XY p,float z,float,float){
                        float lateral=n.dot(p-a),dist=f.dot(p-a);
                        float station=part.station(dist,lateral,start,stop);
                        float sec=sat((station-part.from)/(part.to-part.from));
                        float width=l+(h-l)*sec;
                        float deck=part.elevation(z,station,sat(1.f-(lateral-r)/width));
                        float day=sun.at(p);
                        // The green channel of a verge carries the local exposure
                        // so the feathered edge can meet the surrounding grass.
                        float across=(lateral-r)/(walk?spread:width);
                        Vec3 c=walk?scaled(colour,.25f+.75f*day):Vec3{.443f*scale,day,.269f*scale};
                        s.world.push_back({{p.x,p.y,deck+base},{across,dist/9.f,walk?layer:5.f},c,1.75f});
                    });
                };
                if(path){
                    band(-.055f,spread,spread,true);
                    if(std::max(l,h)>spread+.04f)band(spread,l,h,false);
                }else band(-.055f,l,h,false);
            });
            if(path){
                auto front=end(edge.lo,.02f),back=end(edge.hi,.02f);
                if(edge.side<0)std::swap(front,back);
                lip(s,front,back,n,.112f,.145f,{107,102,96},{173,166,153});
                ++kerbs;
            }else if(edge.hi-edge.lo>3.f){
                // Add a ragged understorey beside measured tree cover.
                // A low open verge stays open in arable and grazing areas.
                for(float d=edge.lo+1.65f+4.f*grain(seed);d<edge.hi-1;d+=4.8f+6.4f*grain(seed++)){
                    XY p=a+f*d+n*(r+spread+.4f+1.12f*grain(seed+21));
                    int x=std::clamp(int(p.x*.2f),1,4798),y=std::clamp(int(p.y*.2f),1,1798);
                    int k=(1799-y)*4800+x;
                    unsigned cover=0;for(int v:{-4800,0,4800})for(int h=-1;h<=1;h++)
                        cover=std::max(cover,canopy.pixels[k+v+h]&255u);
                    if(cover<24||(canopy.pixels[k]&255u)>106)continue;
                    int number=1+int(3.5f*grain(seed+43));
                    if(cover>42&&grain(seed+49)<.48f){
                        XY t=p+n*(.65f+2.25f*grain(seed+58));
                        int at=(1799-std::clamp(int(t.y*.2f),0,1799))*4800+std::clamp(int(t.x*.2f),0,4799);
                        float h=std::min(15.f,(canopy.pixels[at]&255)*.125f);
                        if(h>4.1f&&!blocked[at]){
                            bushes.push_back({t,h,1.18f,seed+137,false});s.cover.addTree(s.land,t.x,t.y,h);
                        }
                    }
                    for(int j=0;j<number;j++){
                        unsigned m=seed+54*j;
                        float amount=grain(m+2);
                        bushes.push_back({p+f*((j-.5f)*1.26f)+n*(grain(m+91)-.27f),
                                          1.13f+amount*2.22f,1.62f,m,false});
                    }
                }
            }
        }
        for(const auto& q:c.returns){
            // The outer kerb follows a quadratic. Fill the small lens
            // between the old square corner and the new road boundary.
            XY last=q.a,off=q.l,inside=q.centre;
            for(int j=1;j<=5;j++){
                float t=.2f*j,u=1-t;
                XY next=q.a*(u*u)+q.centre*(2*t*u)+q.b*(t*t);
                XY normal=q.l*u+q.r*t;normal=normal*(1.f/normal.length());
                XY left=last,right=next,n1=off,n2=normal;
                if((right-left).left().dot(n1)<0){std::swap(left,right);std::swap(n1,n2);}
                lip(s,left,right,n1,.112f,.145f,{107,102,96},{173,166,153});
                XY p[]={left,right,right+n2*1.49f,left+n1*1.49f};
                XY a[]={inside,right,left,inside};
                XY n=(right-left).left();
                n=n*(1.f/std::max(.01f,n.length()));
                traceStrip(s,p,0,0,23700,8700,[&](XY v,float z,float,float){
                    s.world.push_back({{v.x,v.y,z+.019f},{n.dot(v-left)/1.49f,t*.55f,6.f},{.522f,.505f,.474f},1.75f});
                });
                traceStrip(s,a,0,0,23700,8700,[&](XY v,float z,float,float){
                    s.world.push_back({{v.x,v.y,z+.031f},{.68f,t*.55f,0.f},{.419f,0,.401f},1.75f});
                });
                off=normal;last=next;
            }
        }
        for(const auto& q:c.drives){
            uint32_t seed=uint32_t(q.id)*1733+73;
            XY f=q.axis,n=f.left();
            auto at=[&](float d,float l){return q.start+f*d+n*l;};
            float depth=q.depth,half=q.half;
            float pavement=q.walk==1?1.46f:q.walk==2?2.53f:.10f;
            float start=std::min(pavement,depth*.58f);
            XY centre=at((depth+start)*.5f,0);
            if(depth>start)s.plots.push_back({centre.x,centre.y,f.x,f.y,depth-start,2*half,3.f,grain(seed+19)});
            Vec3 grass=scaled({.401f,.455f,.24f},.86f+.29f*grain(seed+5));
            Vec3 brick=grain(seed+34)<.32f?Vec3{.532f,.388f,.32f}:grain(seed+35)<.45f?
                       Vec3{.426f,.418f,.405f}:Vec3{.638f,.585f,.501f};
            auto strip=[&](float lo,float hi,float d0,float d1,float flare,float layer,Vec3 col,float bias){
                XY pts[]={at(d0,lo-flare),at(d1,lo),at(d1,hi),at(d0,hi+flare)};
                traceStrip(s,pts,0,0,23700,8700,[&](XY p,float z,float,float){
                    float t=n.dot(p-q.start),run=f.dot(p-q.start);
                    float l=(2.f*t-lo-hi)/(hi-lo+2*flare*sat((d1-run)/(d1-d0)));
                    if(run<2.8f){
                        XY edge=at(-.18f,t);
                        float fill=float(s.traffic.grade.height(s.land,edge.x,edge.y))-landZ(s.land,edge);
                        z+=fill*sat(1-run/2.8f);
                    }
                    s.world.push_back({{p.x,p.y,z+bias},{l,run/9.f,layer},scaled(col,sun.at(p)),1.75f});
                });
            };
            for(float sign:{-1.f,1.f}){
                float limit=sign<0?q.left:q.right;
                if(limit<half+.55f)continue;
                float lo=sign<0?-limit:half,hi=sign<0?-half:limit;
                strip(lo,hi,start,depth+.1f,0,8,grass,.007f+.002f*grain(seed));
                // Discontinuous short walls and low garden planting, kept
                // clear of the entrance and of the footway itself.
                uint32_t key=seed+(sign<0?5:59);
                float gap=limit-half;
                if(gap>1.55f&&grain(key)<.26f&&depth>start+2.f){
                    float s0=start+.47f;
                    bool flint=grain(key+11)<.45f;
                    lip(s,at(s0,hi-.24f),at(s0,lo+.24f),f,.43f+.32f*grain(key+1),.215f,
                        flint?Vec3{137,132,119}:Vec3{128,100,85},flint?Vec3{164,154,137}:Vec3{153,124,111});
                    ++walls;
                }
                // Plant to the edge of the actual entrance. Leave a gap
                // at the kerb, and keep the centre of the drive passable.
                if(gap>1.76f&&depth>start+3.2f&&grain(key+88)<.45f){
                    float h=.82f+.68f*grain(key+90),offset=sign*(limit-.72f);
                    for(float d=start+1.13f;d<depth-.52f;d+=1.12f){
                        uint32_t k=key+unsigned(d*903);
                        bushes.push_back({at(d,offset+(grain(k+1)-.5f)*.23f),h+.25f*grain(k),1.28f,k,false});
                    }
                }
                if(gap>2.24f&&depth>start+5.5f&&grain(key+198)<.49f){
                    XY p=at(start+2.3f,sign*(limit-.78f));
                    float high=3.7f+3.65f*grain(key+41);
                    bushes.push_back({p,high,1.09f,key+439,true});s.cover.addTree(s.land,p.x,p.y,high);
                }
                if(gap>1.f&&depth>start+1.5f){
                    for(int j=0;j<(gap>2.25f&&depth>6?3:1);j++){
                        auto k=key+355u*j;
                        float distance=start+.74f+grain(k+11)*(depth-start-1.42f);
                        float t=half+gap*(.38f+.42f*grain(k+13));
                        bushes.push_back({at(distance,t*sign),.55f+.99f*grain(k+16),1.22f,k,true});
                    }
                }
            }
            strip(-half,half,-.11f,depth+.18f,.37f,9,scaled(brick,.9f+.20f*grain(seed+2)),.024f+.003f*grain(seed+45));
            grid.stroke(q.start,at(depth,0),half+.7f,[&](int i,float dist){
                paint(s.ground.pixels[i],scaled(brick,255.f),.71f*sat(half+.68f-dist));
            });
            // Leave a clear footway and space in front of the garage.
            // Cars are transient set dressing, restricted to long, level
            // approaches with a four-corner clearance check.
            if(depth-start>5.35f && half>1.28f && grain(seed+9)<.405f){
                XY pos=at(start+2.6f+.39f*(depth-start-5.35f),.22f*(grain(seed+7)-.5f));
                float z=landZ(s.land,pos),dz=0;
                for(float x:{-2.31f,2.31f})for(float y:{-1.f,1.f})
                    dz=std::max(dz,std::abs(landZ(s.land,pos+f*x+n*y)-z));
                if(dz<.31f){
                    XY dir=f*(grain(seed+11)<.48f?-1.f:1.f);
                    RoadTraffic::body(s.world,s.land,{pos.x,pos.y,z},{dir.x,dir.y,0},
                            grain(seed+16)<.27f?1:0,int(grain(seed+17)*8),216.,1.);
                    ++parked;
                }
            }
            ++drives;
        }
        roadside.draw(s,int(cell));
        finish(s,int(cell),first,650.f,245.f);
        first=int(s.world.size());
        details.draw(s,map,data,c,sun);
        finish(s,int(cell),first,375.f,225.f);
        first=int(s.world.size());
        for(auto shrub:bushes){
            auto p=shrub.p;
            size_t mark=s.world.size();
            grove::plant(s.world,spare,shrub.seed,{p.x,p.y,landZ(s.land,p)-.12f},
                         shrub.height+.12f,shrub.width,false,1.f,.16f);
            if(shrub.planted&&shrub.height<3.f&&grain(shrub.seed+31)<.19f){
                Vec3 t=grain(shrub.seed+32)<.29f?Vec3{1.25f,.68f,.85f}:Vec3{1.43f,1.31f,.83f};
                for(size_t i=mark;i<s.world.size();++i){
                    auto& c=s.world[i].c;c={c.x*t.x,c.y*t.y,c.z*t.z};
                }
            }
            shadows.plant(p.x,p.y,shrub.height*.82f,.8f,s.land,shrub.seed);++plants;
        }
        finish(s,int(cell),first,540.f,240.f);
    }
    washington(s,map,sun);
    details.report();
    std::fprintf(stderr,"G6 streets %.1f km, %zu kerb sections, %zu approaches, %zu wall sections, %zu plants, %zu parked\n",km,kerbs,drives,walls,plants,parked);
    return true;
}
} // namespace streets
