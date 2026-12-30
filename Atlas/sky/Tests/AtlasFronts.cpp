// Exercise the exact orientations, doorway coordinates and both mesh layers.
// Detect inferred end entries which lead directly into a neighbouring wall.
#include "ReachBuild.hpp"
#include <cassert>
#include <set>
#include <sstream>
#include <cstdio>
using ridge::House;
using ridge::Roof;
using ridge::XY;

static XY door(const House& h){
    Roof r(h);
    int n=r.facadeBays(h,1);
    float w=h.endAccess()?h.w:h.l,d=h.endAccess()?h.l:h.w;
    XY u=h.endAccess()?h.u.left()*float(h.entryEnd):h.u;
    float x=w*((r.doorBay(h,1,0,n)+.5f)/n-.5f);
    assert(std::abs(x)+.49f<w/2);
    return h.p+u*x-u.left()*(d*.5f);
}
static float distance(XY p,const House& h){
    XY d=p-h.p;
    return std::max(std::abs(d.dot(h.u))-h.l*.5f,std::abs(d.dot(h.u.left()))-h.w*.5f);
}
int main(int argc,char** argv){
    assert(argc>2);
    Land land;
    std::string root=argv[1];
    assert(land.load(root+"/Downs.bin")&&land.region);
    reach::Region region;assert(region.load(root));
    std::set<int> pages;
    unsigned total=0,ends=0,mapped=0,mappedEnds=0,blocked=0,facing=0,corner=0;
    puts("scene,e,n,dx,dy,wx,wy,w,l,kind,shared,direct,mapped,party,doorX,doorY,wall,region,road,levels,tri");
    for(int f=2;f<argc;f++){
        std::ifstream input(argv[f]);
        std::string s;
        while(std::getline(input,s)){
            std::istringstream row(s);
            float x,y;std::string label;
            if(!(row>>label>>x>>y))continue;
            int a=int(x-502000.f-reach::west)/600,b=int(y-108000.f-reach::south)/600;
            for(int i=a-1;i<=a+1;i++)for(int j=b-1;j<=b+1;j++){
                if(!reach::valid(i,j))continue;
                int id=i+j*reach::columns;
                auto& entry=region.table[id];
                if(!entry.packed||!entry.homes.data||!pages.insert(id).second)continue;
                reach::Page p;assert(p.load(region,id));
                if(p.core)continue;
                std::vector<House> homes;
                reach::forHouses(p,land,[&](House h){homes.push_back(h);});
                for(const auto& a:homes){
                    if(!xcgardens::domestic(a)&&a.use!=3)continue;
                    auto h=a;
                    xcgardens::orient(h,p,entry);
                    ++total;
                    mapped+=h.hasEntrance();
                    auto roof=Roof(h);
                    Mesh close;
                    XY point{},u{};
                    float margin=7;
                    if(h.endAccess()){
                        assert(!h.party(h.entryEnd));
                        assert(h.entryEnd==1||h.entryEnd==-1);
                        ++ends;mappedEnds+=h.hasEntrance();
                        point=door(h);
                        u=h.u*float(h.entryEnd);
                        assert(std::abs(distance(point,h))<.091f);
                        auto rev=h;rev.reverse();assert((door(rev)-point).length()<.091f);
                        rev.reverse();assert(rev.entryEnd==h.entryEnd&&rev.doorFraction==h.doorFraction);
                        for(const auto& b:homes){
                            if(&b==&a)continue;
                            auto d=distance(point+u*.63f,b);
                            margin=std::min(d,margin);
                        }
                        blocked+=(margin<.24f);
                        for(int k=0;k<2;k++){
                            close.clear();
                            roof.draw(h,close,k==1,[&](XY u){return p.height(u.x,u.y,land);});
                            assert(close.size()%3==0);
                            if(!k)assert(!close.empty());
                            for(auto& v:close){
                                auto finite=[](Vec3 u){return std::isfinite(u.x)&&std::isfinite(u.y)&&std::isfinite(u.z);};
                                assert(finite(v.p)&&finite(v.n)&&finite(v.c));
                            }
                        }
                        facing+=xcgardens::approach(p,point,u)<17.f;
                        corner+=h.row();
                    }
                    printf("%s,%.2f,%.2f,%.4f,%.4f,%.4f,%.4f,%.2f,%.2f,%d,%d,%d,%d,%d,%.2f,%.2f,%.3f,%d,%.2f,%d,%zu\n",
                           label.c_str(),h.p.x+502000,h.p.y+108000,h.u.x,h.u.y,u.x,u.y,h.w,h.l,h.use,h.row(),
                           h.entryEnd,h.hasEntrance(),h.fit>>6,point.x+502000,point.y+108000,margin,entry.tier,
                           h.endAccess()?xcgardens::approach(p,point,u):0.f,roof.storeys(h),close.size()/3);
                }
            }
        }
    }
    fprintf(stderr,"blocks %zu homes+shops %u end entrances %u along streets %u in rows %u mapped %u mapped ends %u blocked %u\n",
            pages.size(),total,ends,facing,corner,mapped,mappedEnds,blocked);
    assert(total&&ends);
}
