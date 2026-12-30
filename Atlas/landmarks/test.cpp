// Run against the finished XC directory, or use --partial during a bake.
#include "Scene.hpp"
#include "Landscape.hpp"
#include "Ridge.hpp"
#include "ReachBuild.hpp"
#include "FieldMap.hpp"
#include "XCLandmarks.hpp"
#include <iostream>
#include <chrono>
#include <set>
#include <stdexcept>

using namespace airdrome::landmarks;
using airside::V;
static void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}

struct Window {
    std::shared_ptr<reach::Region> region=std::make_shared<reach::Region>();
    std::vector<uint8_t> synthetic;
    std::set<int> needed;
    void need(double x,double y) {
        int k=xc::index(x,y);
        check(k>=0&&inXC(x,y),"geometry outside expansion");
        needed.insert(k);
    }
    void dummy(){
        // Periodic synthetic slopes across page boundaries when a target
        // block is still being built. Exercise 5 m triangles too.
        std::vector<uint8_t> plane(reach::planOffset);
        std::fill(plane.begin(),plane.begin()+reach::texels,220);
        plane[0]=0;plane[2*reach::texels]=1;
        uint8_t* p=plane.data()+reach::elevationOffset;
        for(int j=0;j<=60;++j){
            int last=0;
            for(int i=0;i<=60;++i){
                int q=1200+int(28.*std::sin(i*1.0472)*std::cos(.62832*j));
                int16_t delta=int16_t(q-last);last=q;std::memcpy(p,&delta,2);p+=2;
            }
        }
        uLongf n=compressBound(plane.size());synthetic.resize(n);
        check(compress2(synthetic.data(),&n,plane.data(),plane.size(),1)==Z_OK,"deflate");
        synthetic.resize(n);
    }
    void load(std::string path,bool partial){
        region->table.resize(size_t(reach::columns)*reach::rows);
        auto mark=[&](double x,double y,double radius){
            for(int a:{-1,1})for(int b:{-1,1})need(x+radius*a,y+radius*b);
        };
        for(auto& m:marks)mark(m.e-502000,m.n-108000,95.);
        for(auto& t:stonehenge)mark(t.e*.01-502000,t.n*.01-108000,5.);
        for(auto& t:avebury)mark(t.e*.01-502000,t.n*.01-108000,5.);
        if(partial)dummy();
        int actual=0;
        for(int index:needed){
            auto b=xc::tiles[index];
            auto name=path+"/"+std::to_string(b.e)+"_"+std::to_string(b.n)+".pages";
            auto& file=region->extensions[index];
            bool present=std::ifstream(name,std::ios::binary).good();
            check(present||partial,"missing production pages");
            if(present)check(file.load(name,6428,256u<<20),"page bundle");
            auto d=file.data();
            auto word=[&](size_t at){
                uint32_t v;check(at+4<=file.size(),"bad record");std::memcpy(&v,d+at,4);return v;
            };
            size_t offset=6428;
            if(present){
                check(!std::memcmp(d,"OSXC0002",8)&&!std::memcmp(d+6416,"SDDECK01",8),"header");
                check(int(word(8))==b.e&&int(word(12))==b.n,"origin");
                for(uint32_t n=word(6424);n;--n){
                    check(offset+12<=file.size(),"crossing");
                    uint16_t count;std::memcpy(&count,d+offset+6,2);offset+=12+12*count;
                }
                ++actual;
            }
            for(int k=0;k<400;++k){
                int i=(b.e-502000-reach::west)/600+k%20;
                int j=(b.n-108000-reach::south)/600+k/20;
                check(reach::valid(i,j),"unexpected page");
                auto& t=region->table[i+j*reach::columns];t.extended=true;
                if(!present){
                    t.raw=reach::planOffset;t.packed=synthetic.size();t.block=synthetic.data();continue;
                }
                size_t at=16+16*k;
                t.packed=word(at);t.raw=word(at+4);t.wet=word(at+8);t.turfBytes=word(at+12);
                check(offset+t.packed+t.turfBytes<=file.size(),"invalid page directory");
                t.block=d+offset;offset+=t.packed;
                if(t.turfBytes){t.turf=d+offset;offset+=t.turfBytes;}
            }
            if(present)check(offset==file.size(),"trailing bytes");
        }
        std::cout<<actual<<" of "<<needed.size()<<" production terrain blocks\n";
    }
};

static int run(const std::string& path,bool partial){
    Window terrain;terrain.load(path,partial);
    auto scene=std::make_unique<Scene>();
    auto survey=std::make_unique<strike::Survey>();
    auto details=std::make_unique<airdrome::Detail>();
    survey->region=terrain.region;
    scene->land.nx=scene->land.ny=2;scene->land.z.assign(4,-150.f);
    airdrome::Build b{*scene,*survey,*details};
    auto start=std::chrono::steady_clock::now();
    install(b);
    auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    const auto& vertices=scene->world;
    check(scene->patches.size()==std::size(marks)+3,"missing patches");
    double minHeight=100,maxHeight=-100,area=0,declared=0;
    size_t triangles=0;
    for(size_t i=0;i<scene->patches.size();++i){
        bool ink=i<std::size(marks);
        const auto& patch=scene->patches[i];
        check(patch.range.count>0&&patch.range.count%3==0&&patch.clubCaster==(i>std::size(marks)),"draw range");
        for(int j=0;j<patch.range.count;j+=3){
            V p[3];
            for(int k=0;k<3;++k){
                auto& v=vertices.at(patch.range.first+j+k);p[k]=airside::xyz(v.p);
                check(std::isfinite(v.n.x+v.n.y+v.n.z+v.c.x+v.c.y+v.c.z+v.p.z),"nonfinite vertex");
                if(v.kind==1.5f)check(v.n.z==ridge::Render,"mineral atlas tile");
                else check(std::abs(airside::xyz(v.n).length()-1.)<.002,"normal");
                check(inXC(v.p.x,v.p.y)&&v.p.z>0.f&&v.p.z<500.f,"unexpected position");
                check((p[k]-airside::xyz(patch.centre)).length()<=patch.radius,"bad culling bound");
            }
            if(!ink)continue;
            auto cross=(p[1]-p[0]).cross(p[2]-p[0]);
            check(cross.z>0,"degenerate chalk triangle");
            area+=.5*cross.z;
            ++triangles;
            for(auto q:{p[0],p[1],p[2],(p[0]+p[1]+p[2])*(1./3)}){
                double h=q.z-b.ground(q.x,q.y);
                minHeight=std::min(h,minHeight);maxHeight=std::max(h,maxHeight);
            }
        }
        if(ink){
            auto m=marks[i];
            for(int j=0;j<m.count;++j){
                V q[3];
                for(int k=0;k<3;++k){
                    int n=2*(m.point+indices[3*(m.first+j)+k]);
                    check(n+1<int(std::size(xy)),"bad figure index");
                    q[k]={xy[n]*.01,xy[n+1]*.01,0};
                }
                declared+=.5*std::abs((q[1]-q[0]).cross(q[2]-q[0]).z);
            }
        }
    }
    size_t count=0,lintels=0,stakes=0;
    for(auto& g:survey->outfields)for(auto& wall:g.walls){
        ++count;
        if(wall.width<.05f)++stakes;
        check(wall.cause==Contact::Obstacle&&wall.base<wall.eave,"bad solid");
        check(wall.length>0&&wall.width>0&&inXC(wall.x,wall.y),"bad footprint");
        strike::Probe down{{wall.x,wall.y,wall.eave+2.},{wall.x,wall.y,wall.base-1.},0.,0};
        check(down.hit(wall),"missed contact");
        down.b.z=wall.eave+.15;check(!down.hit(wall),"phantom above stone");
        double ground=b.ground(wall.x,wall.y);
        if(wall.base>ground+.1){
            ++lintels;
            check(wall.base>ground+2.4,"floating base");
            down.a.z=wall.base-.15;down.b.z=ground;
            check(!down.hit(wall),"sealed lintel gap");
        }else check(wall.eave>ground+.1,"buried stone");
    }
    std::cout<<"Patches "<<scene->patches.size()<<", triangles "<<vertices.size()/3
             <<" of which "<<triangles<<" draped, "<<ms<<" ms including page decode\n"
             <<std::size(marks)-2<<" figures plus paths, projected area "<<area<<" m2 of "<<declared
             <<" m2, terrain clearance "<<minHeight<<" .. "<<maxHeight<<" m\n"
             <<count-stakes<<" stones including "<<lintels<<" lintels, "<<stakes<<" path posts, "
             <<survey->outfields.size()<<" physical cells\n";
    check(minHeight>.09&&maxHeight<.12,"undraped surface");
    check(std::abs(area-declared)<declared*.0015,"area loss");
    check(lintels==9&&stakes>120&&count-stakes==std::size(stonehenge)+std::size(avebury),"missing solids");
    // The 5 m first-return peaks of lintels must not be treated as trees.
    // Check the decoded crop and blocker channels used by both renderers.
    for(int dy=-72;dy<=72;dy+=2)for(int dx=-72;dx<=72;dx+=2){
        int d=dx*dx+dy*dy;
        if(d>72*72)continue;
        double x=412246-502000+dx,y=142194-108000+dy;
        auto tile=survey->tile(survey->col(x),survey->row(y));
        check(tile!=nullptr,"central terrain unavailable");
        auto& page=tile->page;int i=page.cell(x,y);
        auto use=(page.pasture[i]>>5)&7;
        check(use<3,"farm activity in henge");
        if(d<16*16)check(((page.map[i]>>16)&255)==0,"stone also represented as tree");
    }
    return 0;
}
int main(int argc,char** argv){
    try{
        check(argc==2||(argc==3&&std::string(argv[2])=="--partial"),"usage: landmark-test XC [--partial]");
        return run(argv[1],argc==3);
    }catch(const std::exception& e){
        std::cerr<<e.what()<<"\n";return 1;
    }
}
