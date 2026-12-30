// Exhaustive page ownership, contacts, geometry and animation audit.
// Usage: XCDetail resources report.csv [stride [offset]]
#include "ReachBuild.hpp"
#include "PathMotion.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <algorithm>
int main(int argc,char** argv){
    if(argc<3)return 2;
    std::string path=argv[1];Land land;
    assert(land.load(path+"/Downs.bin")&&land.region);
    reach::Region region;assert(region.load(path));
    FILE* out=std::fopen(argv[2],"w");assert(out);
    std::fprintf(out,"id,tier,e,n,segments,junctions,kerbs,lamps_signs,street_tri,trail_tri,trail_boxes,herd,hx,hy,tractor,tx,ty,walk,wx,wy\n");
    int stride=argc>3?std::max(1,atoi(argv[3])):1,offset=argc>4?atoi(argv[4]):0;
    int seen=0,tested=0;std::vector<int> loads;
    Mesh m;
    for(auto& e:region.table){
        if(!e.tier)continue;
        if(seen++%stride!=offset)continue;
        int id=int(&e-region.table.data());
        reach::Page p;assert(p.load(region,id)&&!p.core);++tested;
        int junctions=0,kerbs=0,props=0,trails=0;
        xcstreets::Index idx(e);
        if(e.streets.size)assert(idx.bytes);
        for(unsigned i=0;i<idx.count;i++){
            xcstreets::Segment seg;std::memcpy(&seg,idx.bytes+sizeof(seg)*i,sizeof(seg));
            junctions+=bool(seg.flags&24);
        }
        auto check=[&](float x,float y,float ux,float uy,float l,float w,float lo,float hi){
            assert(std::isfinite(lo)&&std::isfinite(hi)&&hi>=lo&&l>0&&w>0&&
                std::abs(ux*ux+uy*uy-1)<.01&&std::abs(x-p.x-300)<336&&std::abs(y-p.y-300)<336);
            ++props;
        };
        xcfootways::contacts(p,land,e,check);trails=props;props=0;
        xcstreets::contacts(p,land,e,check);
        m.clear();
        xcstreets::draw(p,land,e,true,m);
        int road=m.size()/3;
        for(size_t k=0;k<m.size();k+=3)kerbs+=m[k].kind==1.75f&&m[k].n.z==6&&m[k].n.x==8;
        xcfootways::draw(p,land,e,true,m);
        assert(m.size()%3==0);
        for(auto& v:m){
            assert(std::isfinite(v.p.z)&&std::isfinite(v.c.x+v.c.y+v.c.z)&&v.p.z> -600&&v.p.z<1700);
            assert(std::abs(v.p.x-p.x-300)<336&&std::abs(v.p.y-p.y-300)<336);
        }
        loads.push_back(road);
        int hx=0,hy=0,tx=0,ty=0,wx=0,wy=0;
        for(auto h:p.grazing){
            assert(fieldroll::classify(p,h.x,h.y)==FieldSurface::Grass);
            hx=h.x+502000;hy=h.y+108000;
        }
        for(auto& row:p.work){
            auto a=row.at(row.phase*row.circuit()+32.*row.speed);
            tx=a.origin.x+502000;ty=a.origin.y+108000;
            for(double s=0;s<row.circuit();s+=1.){
                auto q=row.at(s);
                for(double width:{-2.5,0.,2.5}){
                    auto v=q.origin+Axis{q.forward.y,-q.forward.x,0}*width;
                    auto code=fieldroll::classify(p,v.x,v.y);
                    assert(code==FieldSurface::Ploughed||code==FieldSurface::LowCrop);
                }
            }
        }
        if(!p.walk.empty()){
            auto a=pathmotion::onTrail(p.walk,fieldwork::fraction(p.id+9)*p.walk.back().z*2+
                            32.*(1.26+.18*std::sin(p.id*2.65)));
            wx=a.point.x+502000;wy=a.point.y+108000;
            assert(p.walk.size()>1&&p.walk.back().z>69);
        }
        std::fprintf(out,"%d,%u,%d,%d,%u,%d,%d,%d,%d,%d,%d,%zu,%d,%d,%zu,%d,%d,%d,%d,%d\n",
            id,e.tier,p.x+502000,p.y+108000,idx.count,junctions,kerbs/2,props,road,
            int(m.size()/3)-road,trails,p.grazing.size(),hx,hy,p.work.size(),tx,ty,int(!p.walk.empty()),wx,wy);
        if(tested%1000==0)std::fflush(out);
    }
    assert(seen==49371&&!loads.empty());
    std::sort(loads.begin(),loads.end());
    std::fprintf(stderr,"Checked %d pages, road mesh triangles p50/p95/max %d/%d/%d\n",tested,
            loads[tested/2],loads[95*tested/100],loads.back());
    std::fclose(out);
}
