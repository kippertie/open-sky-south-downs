// Survey versus geometry at metre intervals over a named field edge.
// An upright tick is any projected foliage triangle containing a vertex
// in that interval. It is a comparison of mesh support, not map truth.
#include "ReachBuild.hpp"
#include <cassert>
#include <cstdio>
#include <set>
#include <sstream>
#include <chrono>
using Timer=std::chrono::steady_clock;

int main(int argc,char**argv){
    assert(argc>=3);
    Land land;std::string root=argv[1];assert(land.load(root+"/Downs.bin")&&land.region);
    reach::Region db;assert(db.load(root));
    std::ifstream stream(argv[2]);std::string line;
    while(std::getline(stream,line)){
        std::istringstream in(line);float x,y,u,v,r;std::string name;
        if(!(in>>name>>x>>y>>u>>v>>r))continue;
        x-=502000;u-=502000;y-=108000;v-=108000;
        float l=hypotf(x-u,y-v);
        auto a=ridge::XY{x,y},d=ridge::XY{u-x,v-y}*(1.f/l),n=d.left();
        std::set<int> pages;
        int bins=int(l);
        std::vector<std::array<int,7>> depth(bins);
        auto tick=[&](float e,float b,int kind){
            auto q=ridge::XY{e,b}-a;
            int i=int(floorf(q.dot(d)));
            if(i>=0&&i<bins&&std::abs(q.dot(n))<r)depth[i][kind]++;
        };
        double build=0;int verts[2]={},stems[2]={},measured=0;
        for(int j=int(std::min(y,v)-r-reach::south)/600;j<=int(std::max(y,v)+r-reach::south)/600;j++){
            for(int i=int(std::min(x,u)-r-reach::west)/600;i<=int(std::max(x,u)+r-reach::west)/600;i++){
                if(!reach::valid(i,j))continue;
                int id=j*reach::columns+i;auto& e=db.table[id];if(!e.block)continue;
                reach::Page p;assert(p.load(db,id));if(p.core)continue;
                assert(pages.insert(id).second);
                if(p.native){
                    measured++;
                    if(std::getenv("OPEN_SKY_EDGE_TRACE")){
                        xcwild::Survey s;assert(s.load(e));
                        const uint8_t* coarse=p.source.data()+3*reach::texels;
                        auto origin=ridge::XY{float(p.x),float(p.y)};
                        for(int j=0;j<600;j+=5)for(int i=0;i<600;i+=5){
                            auto c=origin+ridge::XY{i+2.5f,j+2.5f}-a;
                            if(std::abs(c.dot(n))>r||c.dot(d)<0||c.dot(d)>l)continue;
                            int index=(j/5+2)*124+i/5+2;
                            xcwild::hedges::Line q;
                            bool fit=xcwild::hedges::fit(p.native->vegetation,i,j,q);
                            if(!fit&&!coarse[index])continue;
                            auto centre=fit?origin+q.mid+q.axis*(.5f*(q.a+q.b)):a+c;
                            auto uv=p.cell(centre.x,centre.y);auto px=p.map[uv];
                            int built=p.built.empty()?128:p.built[uv].surface;
                            int born=int(centre.x-p.x)+600*int(centre.y-p.y);
                            printf("%s %.1f %.1f %d %.1f %d %d %d %d %d %d %d %d %d\n",name.c_str(),c.dot(d),c.dot(n),int(fit),fit?q.b-q.a:0.f,
                              int(p.native->vegetation[born]),coarse[index],s.mask[index],
                              px&255,(px>>8)&255,px>>24,built,int(xcfootways::pathNear(p,e,centre,1.35f)),
                              int(p.fronts.foliage(centre.x-p.x,centre.y-p.y,1.f)));
                        }
                    }
                    for(int b=0;b<600;b++)for(int a=0;a<600;a++){
                        int h=p.native->vegetation[600*b+a];
                        if(h<9)continue;
                        tick(p.x+a+.5f,p.y+b+.5f,0);
                        if(h>=44)tick(p.x+a+.5f,p.y+b+.5f,1);
                    }
                }
                for(int pass:{0,1}){
                    auto &layer=pass?p.facade:p.life;
                    auto t=Timer::now();reach::landscape(p,land,e,pass,false);
                    build+=std::chrono::duration<double,std::milli>(Timer::now()-t).count();
                    verts[pass]+=int(layer.mesh.size());stems[pass]+=int(layer.woody.size());
                    for(auto &q:layer.mesh){
                        assert(std::isfinite(q.p.x+q.p.y+q.p.z+q.n.x+q.n.y+q.n.z+q.kind));
                        if(!crown(q.kind)||pilotveg::replaced(q.kind))continue;
                        if(crownLever(q.kind)<5)continue;
                        tick(q.p.x,q.p.y,pass?5:3);
                        tick(q.p.x,q.p.y,6);
                    }
                    for(auto& q:layer.woody){
                        assert(std::isfinite(q.x+q.y+q.z+q.h+q.width));
                        tick(q.x,q.y,pass?4:2);
                        tick(q.x,q.y,6);
                    }
                }
            }
        }
        int count[7]={},gap=0,longest=0,rawGap=0,covered=0;
        for(auto& q:depth){
            for(int i=0;i<7;i++)count[i]+=q[i]>0;
            if(q[0]&&!q[6])++gap;else gap=0;
            longest=std::max(longest,gap);
            if(q[6]&&!q[0])rawGap++;
            if(q[6]&&q[0])covered++;
        }
        printf("%s %d m, %d/%d pages 1m, %.1fms. Survey %d tall %d. Stem, foliage hits %d %d + %d %d. Supported %d, longest missed %d, extras %d. Tris %d %d, stems %d %d\n",
           name.c_str(),bins,measured,int(pages.size()),build,count[0],count[1],count[2],count[3],count[4],count[5],covered,longest,rawGap,verts[0]/3,verts[1]/3,stems[0],stems[1]);fflush(stdout);
    }
}
