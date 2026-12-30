#pragma once
// Included inside ridge::streets. Only mark a side road when the two
// arms opposite it really are a continuous, higher priority carriageway.
struct Details {
    struct Arm {XY point,f;float half,length;size_t i;int kind;};
    std::vector<std::vector<Arm>> mouths=std::vector<std::vector<Arm>>(cols*rows);
    int markings=0,drains=0,cabinets=0,bollards=0;
    Details(const Map& map,const Data& data){
        std::vector<Arm> arms;
        for(auto& c:data.cells)for(auto& r:c.roads){
            auto& w=map.ways[data.wayOf[r.i]];
            if((w.flags&2)||r.kind==4||w.kind==Dual||w.width<4.1f)continue;
            auto a=map.points[r.i],b=map.points[r.i+1];
            float len=(b-a).length();
            if(len<1.f)continue;
            if(r.start)arms.push_back({a,(b-a)*(1.f/len),w.width*.5f,len,r.i,w.kind});
            if(r.stop)arms.push_back({b,(a-b)*(1.f/len),w.width*.5f,len,r.i,w.kind});
        }
        std::sort(arms.begin(),arms.end(),[](const Arm& a,const Arm& b){
            return a.point.x==b.point.x?a.point.y<b.point.y:a.point.x<b.point.x;
        });
        for(size_t i=0;i<arms.size();){
            size_t j=i+1;
            while(j<arms.size()&&arms[i].point.x==arms[j].point.x&&arms[i].point.y==arms[j].point.y)++j;
            if(j-i==3)for(int n=0;n<3;n++){
                auto approach=arms[i+n];
                auto a=arms[i+(n+1)%3],b=arms[i+(n+2)%3];
                if(approach.kind>Road||a.kind<approach.kind||b.kind<approach.kind||
                   a.f.dot(b.f)>-.87f||std::abs(a.f.dot(approach.f))>.46f||
                   std::abs(b.f.dot(approach.f))>.46f)continue;
                float setback=std::max(a.half,b.half)+.85f;
                if(approach.length<setback+6.1f)continue;
                approach.point=approach.point+approach.f*setback;
                mouths[cellOf(approach.point)].push_back(approach);
            }
            i=j;
        }
    }
    void draw(Scene& s,const Map& map,const Data& data,const Cell& c,const GroundLight& sun){
        auto ground=[&](XY p){return float(s.traffic.grade.height(s.land,p.x,p.y));};
        // Each stripe is a short strip along the real road grade. Leave
        // gaps in the double transverse line. In Britain the arriving
        // lane lies to the right of an axis pointing away from the junction.
        auto mark=[&](XY a,XY b,float width,Vec3 col){
            XY n=(b-a).left()*(.5f*width/(b-a).length());
            XY pts[]={a-n,b-n,b+n,a+n};
            traceStrip(s,pts,0,0,23700,8700,[&](XY p,float,float,float){
                Vec3 lit=scaled(col,.29f+.71f*sun.at(p));
                s.world.push_back({{p.x,p.y,ground(p)+.066f},{12.f,0.f,6.f},lit,1.75f});
            });
        };
        for(auto a:mouths[&c-data.cells.data()]){
            XY n=a.f.left()*-1.f;
            auto pos=[&](float x,float y){return a.point+a.f*x+n*y;};
            Vec3 chalk=scaled({.86f,.84f,.765f},.88f+.12f*grain(a.i));
            float half=a.half,step=half/3;
            for(float x:{.0f,.39f})for(int k=0;k<3;k++)
                mark(pos(x,(k+.09f)*step),pos(x,(k+.71f)*step),.18f,chalk);
            for(int k=0;k<2;k++)
                mark(pos(0,-(k+.09f)*half*.5f),pos(0,-(k+.77f)*half*.5f),.109f,chalk);
            auto left=pos(1.64f,.2f*half),right=pos(1.64f,.8f*half),tip=pos(4.83f,.5f*half);
            mark(left,right,.18f,chalk);mark(left,tip,.152f,chalk);mark(right,tip,.152f,chalk);
            if(a.kind==Lane)mark(pos(.32f,0),pos(3.41f,0),.123f,chalk);
            ++markings;
        }
        for(auto& edge:c.edges){
            if(edge.type!=1&&edge.type!=2)continue;
            auto& w=map.ways[data.wayOf[edge.i]];
            if(w.flags&2)continue;
            auto a=map.points[edge.i],v=map.points[edge.i+1]-a;
            float len=v.length();
            XY t=v*(1.f/len),normal=t.left()*float(edge.side);
            float room=edge.hi-edge.lo;
            if(room<4)continue;
            uint32_t seed=uint32_t(edge.i)*5321u+uint32_t(edge.lo*43)+(edge.side>0?89u:7u);
            // Dark iron gully covers. The grate runs perpendicular to the
            // kerb and is missing across dropped driveways and road mouths.
            for(float d=edge.lo+1.4f+grain(seed)*29.f;d<edge.hi-1.3f;d+=31.8f){
                XY p=a+t*d+normal*(w.width*.5f-.235f);
                mark(p-t*.275f,p+t*.275f,.35f,{.183f,.181f,.158f});
                ++drains;
            }
            if(room<7.5f||grain(seed+1)>.25f)continue;
            float d=edge.lo+2.4f+grain(seed+2)*(room-4.8f);
            bool cabinet=room>10.f&&grain(seed+3)>.55f;
            XY f=t*float(edge.side);
            XY p=a+t*d+normal*(.5f*w.width+(cabinet?(edge.type==1?1.24f:.72f):.395f));
            if(p.x<1||p.x>23999||p.y<1||p.y>8999)continue;
            float z=std::max(landZ(s.land,p),ground(a+t*d+normal*(.5f*w.width-.12f)));
            auto at=[&](float x,float y,float h){auto q=p+f*x+normal*y;return Vec3{q.x,q.y,z+h};};
            auto box=[&](float l,float w,float h,float top,Vec3 colour){
                auto a=at(-l,-w,h),b=at(l,-w,h),c=at(l,w,h),d=at(-l,w,h);
                auto e=at(-l,-w,top),g=at(l,-w,top),j=at(l,w,top),k=at(-l,w,top);
                quad(s.world,a,b,g,e,colour,.74f);quad(s.world,b,c,j,g,colour,.74f);
                quad(s.world,c,d,k,j,colour,.74f);quad(s.world,d,a,e,k,colour,.74f);
                quad(s.world,e,g,j,k,scaled(colour,1.18f));
            };
            if(cabinet){
                box(.55f,.188f,-.26f,1.13f,{68,83,66});
                quad(s.world,at(-.018f,-.19f,.1f),at(.018f,-.19f,.1f),
                   at(.018f,-.19f,1.09f),at(-.018f,-.19f,1.09f),{37,48,45});
                ++cabinets;
            }else{
                box(.091f,.091f,-.2f,.875f,{53,58,59});
                box(.099f,.099f,.68f,.775f,{199,187,157});
                ++bollards;
            }
        }
    }
    void report()const{
        std::fprintf(stderr,"Street details: %d give-way mouths, %d drains, %d cabinets, %d bollards\n",markings,drains,cabinets,bollards);
    }
};
