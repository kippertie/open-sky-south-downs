#include <ReachBuild.hpp>
#include <chrono>
#include <cassert>
#include <cstdio>
#include <cmath>
using Clock=std::chrono::steady_clock;
int main(int argc,char**argv){
    assert(argc>=4);
    reach::Region db;assert(db.load(argv[1]));
    Land land;assert(land.load(std::string(argv[1])+"/Downs.bin"));
    FILE* out=fopen(argv[2],"w");assert(out);
    std::fprintf(out,"id,e,n,tier,native,houses,domestic,attached,small,units,drives,paths,cars,lawns,patios,divisions,plants,gates,courts,frontages,walls,triangles,us,waybytes,streetbytes\n");
    int stride=std::max(1,atoi(argv[3])),offset=argc>4?atoi(argv[4]):0;
    reach::Page page;Mesh m;pilotveg::Sites stems;
    int seen=0;
    for(auto& e:db.table){
        if(!e.tier||!e.block)continue;
        if(argc<6&&!e.homes.data)continue;
        if(seen++%stride!=offset)continue;
        auto id=int(&e-db.table.data());
        m.clear();stems.clear();
        assert(page.load(db,id));int n=0,h=0,a=0,b=0;
        auto started=Clock::now();
        reach::forHouses(page,land,[&](ridge::House p){
            n++;if(p.use==0||p.use==7)h++;if(p.row())a++;if(p.use==5)b++;
            auto u=p.u;auto q=p;xcgardens::orient(p,page,e);
            assert(std::abs(std::abs(u.dot(p.u))-1)<.0002f);
            if(p.u.dot(u)<0)assert(p.party(-1)==q.party(1)&&p.party(1)==q.party(-1));
            ridge::Roof shape(p);
            assert(shape.height>0&&shape.height<35&&shape.rise>=0&&shape.rise<18);
            assert(std::isfinite(shape.wall.x+shape.wall.y+shape.wall.z+shape.tile.x+shape.tile.y+shape.tile.z));
        });
        xcgardens::Designer d(page,land,e,m);
        {pilotveg::Capture roots(stems,m);d.run();}
        auto& c=d.count;
        int us=int(std::chrono::duration<double,std::micro>(Clock::now()-started).count());
        assert(c.plants==int(stems.size())&&c.plants<=d.plantLimit&&c.cars<=d.carLimit);
        assert(m.size()%3==0);
        for(auto& v:m)assert(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z+v.c.x+v.c.y+v.c.z));
        for(auto& v:stems)assert(v.first<m.size()&&pilotveg::replaced(m[v.first].kind));
        std::fprintf(out,"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%zu,%d,%u,%u\n",id,page.x+502000,page.y+108000,int(e.tier),page.native?1:0,n,h,a,b,c.units,c.drives,c.paths,c.cars,c.lawn,c.patios,c.divisions,c.plants,c.gates,c.courts,c.frontages,c.walls,m.size()/3,us,e.footways.size,e.streets.size);
    }
    fclose(out);
}
