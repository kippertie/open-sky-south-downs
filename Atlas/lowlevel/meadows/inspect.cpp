#include <ReachBuild.hpp>
#include <XCMeadows.hpp>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
using Clock=std::chrono::steady_clock;
using namespace xcmeadows;
int main(int argc,char** argv){
    // Spring, late summer, dormant ground and rain must all pass through
    // the same seasonal material as the CPU and Metal views.
    for(int tag=32;tag<192;++tag){
        bool tilled=tag>=96&&tag<160;
        auto surface=[&](float rim,float rate,int which){
            auto c=elements::street(rim,2.f*tag+rate,tilled?20.f:21.f,.056f,.021f,
                                    .53f,.5f,.5f,.5f,.454f,.51f,.247f,
                                    which==0,which==1,which==2,which==3);
            assert(std::isfinite(c.r+c.g+c.b+c.opacity)&&c.opacity>=0&&c.opacity<=1.f);
            return c;
        };
        for(int phase=0;phase<4;phase++){
            for(float r=0;r<10;r+=.25f){
                auto c=surface(r,1.f,phase);
                if(r>=(tilled?8.74f:5.55f))assert(c.opacity==0);
                assert(surface(r,0.f,phase).opacity==0);
            }
        }
        auto early=surface(2.5f,.86f,0),late=surface(2.5f,.86f,1);
        assert(early.g-early.r>late.g-late.r);
    }
    assert(argc==5&&std::atoi(argv[4])>0);
    reach::Region region;assert(region.load(argv[1]));
    Land land;assert(land.load(std::string(argv[1])+"/Downs.bin"));
    FILE* f=fopen(argv[2],"r");assert(f);char buf[256];assert(fgets(buf,256,f));
    FILE* out=fopen(argv[3],"w");assert(out);
    std::fprintf(out,"id,e,n,tier,peak,local,arable,turf,groups,sprays,heads,clods,triangles,us,visible,water,road,airfield,building,path,other,banks,bank_triangles,damp,paths,slopes,fringe,umbels,metres,raised,drains,rushes,drainLength,drain_triangles,paddock,meadow,cereal,stubble,hay,sheltered,blooms,ears,scatter,plant_faces,plant_hits,low\n");
    reach::Page p;
    int pages=0;
    Mesh m,replay;
    while(fgets(buf,256,f)){
        int id,t,a,b,c,d;
        assert(sscanf(buf,"%d,%d,%d,%d,%d,%d",&id,&a,&b,&t,&c,&d)==6);
        if(id%std::atoi(argv[4]))continue;
        // Production constructs a fresh Page. Retain our test buffers but
        // start the per-page river flag on the 10 m inland terrain grid.
        p.river=false;
        assert(p.load(region,id));auto& entry=region.table.at(id);
        assert(entry.tier==t&&p.x+502000==a&&p.y+108000==b&&!p.core);
        ++pages;m.clear();
        auto start=Clock::now();
        Border edge(p,land,entry,m);edge.run();
        auto us=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        auto count=edge.count;
        assert(m.size()%3==0&&m.size()<=edge.cap+150);
        int plantHits=0,plantFaces=0;
        int occupied=0,wet=0,road=0,airfield=0,built=0,trail=0,other=0;
        for(size_t i=0;i<m.size();i+=3){
            const auto& v=m[i];
            for(size_t j=i;j<i+3;++j){
                auto w=m[j];auto pos=w.p;
                assert(std::isfinite(pos.x+pos.y+pos.z+w.n.x+w.n.y+w.n.z+w.c.x+w.c.y+w.c.z+w.kind));
                assert(pos.x>=p.x&&pos.x<=p.x+600&&pos.y>=p.y&&pos.y<=p.y+600);
                if(v.kind==1.75f&&v.n.z<21.5f){
                    assert(w.n.x>=0&&w.n.x<=31&&w.n.y>=64&&w.n.y<=383&&(w.n.z==20.f||w.n.z==21.f));
                    int tag=int((w.n.y+.32f)*.5f);
                    assert(w.n.y-2*tag>=0&&w.n.y-2*tag<=1.f);
                    assert(tag==int((v.n.y+.32f)*.5f));
                    assert(std::abs(pos.z-xcgardens::groundAt(p,land,{pos.x,pos.y})-.024f)<.001f);
                }else if(v.kind==1.75f&&v.n.z>24.5f){
                    assert(w.n.z==25&&std::abs(w.n.x)<=1&&w.n.y>0&&w.n.y<=1);
                    float dz=pos.z-xcgardens::groundAt(p,land,{pos.x,pos.y});
                    assert(dz>.028f&&dz<.03f);
                }else if(v.kind==1.75f){
                    assert(w.n.x>=-1&&w.n.x<=1&&w.n.y>=0&&w.n.y<=1&&w.n.z>=22.f&&w.n.z<=24.f);
                    float dz=pos.z-xcgardens::groundAt(p,land,{pos.x,pos.y});
                    assert(dz>=-.046f&&dz<.268f);
                }else if(crown(w.kind))assert(!pilotveg::replaced(w.kind));
            }
            auto tl=m[i].p,tr=m[i+1].p,br=m[i+2].p;
            XY mid{float((double(tl.x)+tr.x+br.x)/3.),float((double(tl.y)+tr.y+br.y)/3.)};
            int k=p.cell(mid.x,mid.y);
            if(v.kind==1.75f&&v.n.z>21.5f){
                float rim=(v.n.x+m[i+1].n.x+m[i+2].n.x)/3.f;
                float rate=(v.n.y+m[i+1].n.y+m[i+2].n.y)/3.f;
                auto coat=elements::street(rim,rate,v.n.z,.1f,.03f,.5f,.5f,.5f,.5f,v.c.x,v.c.y,v.c.z);
                assert(std::isfinite(coat.r+coat.g+coat.b)&&coat.opacity>=0&&coat.opacity<=1);
            }
            if(v.kind==1.75f&&v.n.z<21.5f){
                assert((tr.x-tl.x)*(br.y-tl.y)-(tr.y-tl.y)*(br.x-tl.x)==25.f);
                float z=(tl.z+tr.z+br.z)/3.f;
                assert(std::abs(z-xcgardens::groundAt(p,land,mid)-.024f)<.016f);
                float rim=(v.n.x+m[i+1].n.x+m[i+2].n.x)/3.f;
                float rate=(v.n.y+m[i+1].n.y+m[i+2].n.y)/3.f;
                auto coat=elements::street(rim,rate,v.n.z,.1f,.03f,.5f,.5f,.5f,.5f,v.c.x,v.c.y,v.c.z);
                assert(std::isfinite(coat.r+coat.g+coat.b)&&coat.opacity>=0&&coat.opacity<=1);
                ++occupied;
                auto q=p.map[k];
                if((q&255)<145)++wet;
                if(q&0xff00)++road;
                if(!p.built.empty()&&p.built[k].roof)++built;
                int tag=p.pasture[k]&255;
                if(tag<32||tag>191||tag!=int((v.n.y+.32f)*.5f))++other;
                if(xcfootways::pathNear(p,entry,mid))++trail;
            }else if(v.kind==1.75f&&v.n.z==25.f){
                ++occupied;
                auto q=p.map[k];
                if(q&0xff00)++road;
                if(!p.built.empty()&&p.built[k].roof)++built;
                if(xcfootways::pathNear(p,entry,mid))++trail;
                bool drain=false;
                for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
                    int index=k+y*reach::side+x;
                    if(p.source[2*reach::texels+index]==3&&(p.map[index]&65535u)==108u)drain=true;
                }
                assert(drain);
                float dz=(tl.z+tr.z+br.z)/3.f-xcgardens::groundAt(p,land,mid);
                assert(dz>-.085f&&dz<.133f);
                assert((tr.x-tl.x)*(br.y-tl.y)-(tr.y-tl.y)*(br.x-tl.x)>.104f);
            }else if(v.kind==1.75f){
                ++occupied;
                assert((tr.x-tl.x)*(br.y-tl.y)-(tr.y-tl.y)*(br.x-tl.x)>0.f);
                auto q=p.map[k];
                if((q&255)<145)++wet;
                if(q&0xff00)++road;
                if(!p.built.empty()&&p.built[k].roof)++built;
                int tag=p.pasture[k]&255;
                if(tag<32||tag>191)++other;
                if(xcfootways::pathNear(p,entry,mid))++trail;
            }else{
                assert(v.kind==1.f||v.kind==elements::stalkTag()||crown(v.kind));
                ++plantFaces;
                if(xcfootways::pathNear(p,entry,mid,.45f))++plantHits;
            }
            if(!edge.fieldClear(mid))++airfield;
        }
        if(id%89==0||pages<50){
            replay.clear();draw(p,land,entry,false,replay);assert(replay.empty());
            entry.tier=0;draw(p,land,entry,true,replay);assert(replay.empty());
            entry.tier=t;draw(p,land,entry,true,replay);
            assert(m.size()==replay.size()&&(m.empty()||!memcmp(m.data(),replay.data(),m.size()*sizeof(Vertex))));
        }
        std::fprintf(out,"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%zu,%.2f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.2f,%d,%d,%d,%.2f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
            id,a,b,t,c,d,count.arable,count.turf,count.groups,count.sprays,count.heads,count.clods,m.size()/3,us,
            occupied,wet,road,airfield,built,trail,other,count.banks,count.bankTriangles,count.damp,count.paths,count.slopes,count.fringe,count.umbels,count.metres,count.raised,count.drains,count.rushes,count.drainLength,count.drainTriangles,
            count.classes[0],count.classes[1],count.classes[2],count.classes[3],count.classes[4],
            count.sheltered,count.blooms,count.ears,count.scatter,plantFaces,plantHits,count.low);
    }
    fclose(f);fclose(out);std::fprintf(stderr,"Verified %d pages\n",pages);
}
