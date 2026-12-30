// Compare before/after gardens on the actual installed pitches. Includes
// individual courts, multiple courts at a school and page crossings.
#include "ReachBuild.hpp"
#include <cassert>
#include <cstdio>
using namespace reach;
int main(int argc,char** argv){
    // The whole strip, not just its centre or end points. Check the
    // corners of an ellipse stay usable and a taper at a seam is safe.
    for(bool oval:{false,true})for(int i=0;i<50;++i){
        float a=i*.13f,c=std::cos(a),s=std::sin(a);
        PlayingField f{0,-314525.f,873200.f,c,s,13.f,24.f,oval};
        PlayingFields::Block b{&f,1};
        auto occupied=[&](float x,float y,float w,float r){
            return b.crosses(f.x+x*c+y*s,f.y+y*c-x*s,c,-s,w,r);
        };
        assert(occupied(0,0,1,1));
        assert(occupied(15,0,.82f,32));
        assert(occupied(0,-24.21f,.64f,.85f));
        assert(!occupied(0,-25.92f,.62f,45));
        assert(occupied(12.81f,22.3f,.56f,.43f)!=oval);
        assert(occupied(7,4,45,29));
    }
    if(argc<2)return 2;
    std::string root=argv[1];
    Land land;assert(land.load(root+"/Downs.bin")&&land.region);
    Region region;assert(region.load(root));
    auto& fields=region.pitches;
    assert(!fields.entries.empty());
    int n=0,matched=0,sites=0,across=0;
    size_t total=0,before=0,after=0,places=0,old=0;
    std::vector<::activity::places::Site> records;
    std::vector<::activity::places::Point> points;
    assert(::activity::places::loadSites(root,records,points));
    for(auto& r:records)if(::activity::places::sport(r.kind)){
        ++sites;
        float c=std::cos(r.bearing),s=std::sin(r.bearing);
        assert(fields.occupied(r.x,r.y,0));
        int cell=int((r.x-west)/600)+int((r.y-south)/600)*columns;
        for(int i=-2;i<=2;i++)for(int j=-2;j<=2;j++){
            float dx=.233f*i,dy=.233f*j;
            if(r.kind==::activity::places::Cricket&&dx*dx+dy*dy>.23f)continue;
            float x=r.x+r.width*dx*c+r.length*dy*s,y=r.y+r.length*dy*c-r.width*dx*s;
            if(!reach::contains(x,y))continue;
            assert(fields.occupied(x,y,0));
            across+=cell!=int((x-west)/600)+int((y-south)/600)*columns;
            ++matched;
        }
    }
    int focus=int((-6557.34-west)/600)+int((-8350.88-south)/600)*columns;
    int stride=argc>2?std::max(1,atoi(argv[2])):19;
    std::printf("id,x,y,courts,triangles,previous,fitted,plants,footways,panels,cart,other\n");
    for(auto& ground:fields.entries){
        int id=ground.id;
        if(id!=focus&&id!=122417&&id!=200577&&id!=491027&&id!=722977&&id%stride)continue;
        auto block=fields.find(id);
        if(block.a!=&ground)continue;
        auto& e=region.table[id];
        if(!e.packed||!e.tier)continue;
        Page t;assert(t.load(region,id));
        if(t.core||(t.source.size()<=reach::planOffset&&t.paths.empty()))continue;
        assert(t.pitches.a==block.a);
        ++n;
        if(n%4000==0){
            fprintf(stderr,"At %d pages, %zu to %zu overlap centres, last page %d\n",n,before,after,id);
            fflush(stdout);
        }
        size_t earlier=0;
        for(int k=0;k<2;k++){
            t.pitches=k?block:PlayingFields::Block{};
            Mesh mesh;
            xcgardens::Designer garden(t,land,e,mesh);
            garden.run();
            int count=0,types[5]={};
            for(size_t j=0;j<mesh.size();j+=3){
                const auto& a=mesh[j];
                auto p=a.p,q=mesh[j+1].p,r=mesh[j+2].p;
                float x=p.x+((q.x-p.x)+(r.x-p.x))/3,y=p.y+((q.y-p.y)+(r.y-p.y))/3;
                if(!block.occupied(x,y,-.44f))continue;
                ++count;
                int kind=crown(a.kind)?0:a.kind==1.75f?1:a.kind==1.5f?2:a.kind>1&&a.kind<1.1f?3:4;
                ++types[kind];
            }
            if(!k){earlier=count;before+=count;old+=bool(count);}
            else{
                after+=count;total+=mesh.size()/3;places+=bool(count);
                if(count)fprintf(stderr,"Page %d still has %d interior centres\n",id,count);
                if(earlier||count||id==focus)
                    std::printf("%d,%d,%d,%zu,%zu,%zu,%d,%d,%d,%d,%d,%d\n",id,t.x+502000,t.y+108000,
                        block.count,mesh.size()/3,earlier,count,types[0],types[1],types[2],types[3],types[4]);
                if(id==focus)fprintf(stderr,"Bognor area %zu to %d\n",earlier,count);
            }
        }
    }
    fprintf(stderr,"Checked %d fitted sites, %d interior samples, %d across page seams. %d pages, %zu garden triangles.\n",
        sites,matched,across,n,total);
    fprintf(stderr,"Interior overlaps %zu to %zu, on %zu to %zu pages\n",before,after,old,places);
}
