// Compile merged OSM centre lines into indexed, time-parametrised XC routes.
// Map features © OpenStreetMap contributors, ODbL 1.0.
#include "VehicleRoutes.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <zlib.h>
using Store=county::VehicleRoutes;
struct XY {float x,y;};
static_assert(sizeof(XY)==8);
static bool original(double x,double y){
    return x>=-42000&&x<66000&&y>=-16200&&y<44400&&(x< -13200||y<24000);
}
static void check(bool value,const char* msg){
    if(!value)throw std::runtime_error(msg);
}
static float unit(uint32_t x){
    // elements::airways::scramble, as used by county::Network::unit.
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
    return float(x>>8)*(1.f/16777216.f);
}
template<class T>
static void read(std::ifstream& f,std::vector<T>& v){
    f.read(reinterpret_cast<char*>(v.data()),v.size()*sizeof(T));
    check(bool(f),"short input");
}
template<class T>
static void write(std::ofstream& f,const std::vector<T>& v){
    f.write(reinterpret_cast<const char*>(v.data()),v.size()*sizeof(T));
    check(bool(f),"short write");
}
static void pack(const std::string& path,int n,char** files){
    std::vector<Store::Node> nodes;
    std::vector<Store::Record> routes;
    std::vector<float> caps;
    nodes.reserve(9000000);routes.reserve(490000);
    std::map<int,std::pair<unsigned,double>> summary;
    std::set<uint32_t> seeds;
    int tiny=0,duplicates=0;
    for(int t=0;t<n;++t){
        std::ifstream in(files[t],std::ios::binary);
        check(bool(in),"input file missing");
        while(in.peek()!=std::char_traits<char>::eof()){
            uint32_t h[4];
            in.read((char*)h,sizeof h);
            check(in&&Store::validKind(h[0])&&h[1]<=1&&h[2]<=2000000&&h[3]<=20000000,"bad group");
            std::vector<uint32_t> lengths(h[2]);
            std::vector<XY> points(h[3]);
            read(in,lengths);read(in,points);
            size_t idx=0;
            for(auto count:lengths){
                check(count>=2&&count<=65535&&idx+count<=points.size(),"bad line");
                auto begin=points.data()+idx;
                idx+=count;
                uint32_t seed=uint32_t(crc32(0,(const Bytef*)begin,count*sizeof(XY)))^0x57d922efu;
                // Duplicate CRCs receive a new deterministic schedule. OSM
                // way identity, not geometric coincidence, is de-duped in extract.
                while(!seeds.insert(seed).second){seed+=0x9e3779b9u;++duplicates;}
                Store::Record r{};
                r.first=uint32_t(nodes.size());r.kind=uint16_t(h[0]);r.one=uint16_t(h[1]);r.key=seed;
                r.minX=r.maxX=begin->x;r.minY=r.maxY=begin->y;
                r.speed=Store::pace[r.kind]*(.86f+.25f*unit(seed+5));
                for(unsigned j=0;j<count;++j){
                    auto p=begin[j];
                    check(xc::contains(p.x,p.y)&&!original(p.x,p.y),"outside XC survey");
                    if(nodes.size()>r.first){
                        const auto& prev=nodes.back();
                        if(std::hypot(p.x-prev.x,p.y-prev.y)<=.16f)continue;
                    }
                    nodes.push_back({p.x,p.y,0,0});
                    r.minX=std::min(r.minX,p.x);r.maxX=std::max(r.maxX,p.x);
                    r.minY=std::min(r.minY,p.y);r.maxY=std::max(r.maxY,p.y);
                }
                r.number=uint32_t(nodes.size()-r.first);
                if(r.number<2){nodes.resize(r.first);++tiny;continue;}
                check(Store::schedule(nodes.data()+r.first,int(r.number),r.kind,r.speed,caps),"speed profile failed");
                if(nodes.back().arc<40.f){nodes.resize(r.first);++tiny;continue;}
                ++summary[r.kind].first;summary[r.kind].second+=nodes.back().arc*.001;
                routes.push_back(r);
            }
            check(idx==points.size(),"unclaimed points");
        }
    }
    check(!routes.empty(),"no routes");
    // Sort all classes together to keep nearby shapes on adjacent disk pages.
    auto home=[&](const Store::Record& r){
        auto& p=nodes[r.first+r.number/2];return Store::cell(p.x,p.y);
    };
    std::stable_sort(routes.begin(),routes.end(),[&](auto& a,auto& b){return home(a)<home(b);});
    std::vector<std::vector<uint32_t>> bins(Store::cells);
    std::vector<uint32_t> offsets,links,first;
    uint32_t total=0;
    for(uint32_t i=0;i<routes.size();++i){
        auto& r=routes[i];
        first.push_back(r.first);
        for(uint32_t j=0;j<r.number;++j){
            auto p=nodes[r.first+j];
            auto& cell=bins[Store::cell(p.x,p.y)];
            if(cell.empty()||cell.back()!=i)cell.push_back(i);
        }
        r.first=total;total+=r.number;
    }
    for(const auto& b:bins){
        offsets.push_back(uint32_t(links.size()));
        links.insert(links.end(),b.begin(),b.end());
    }
    offsets.push_back(uint32_t(links.size()));
    Store::Header hdr{{'O','S','X','C','M','V','0','1'},xc::west,xc::south,Store::width,Store::height,
                uint32_t(links.size()),uint32_t(routes.size()),uint32_t(nodes.size())};
    std::ofstream output(path+".part",std::ios::binary);
    check(bool(output),"cannot open destination");
    output.write((const char*)&hdr,sizeof hdr);
    write(output,offsets);write(output,links);write(output,routes);
    for(size_t i=0;i<routes.size();++i)
        output.write((const char*)(nodes.data()+first[i]),routes[i].number*sizeof(Store::Node));
    output.close();check(bool(output),"cannot finish output");
    Store verify;
    check(verify.load(path+".part")&&verify.file&&verify.header.lines==routes.size(),"runtime rejected file");
    check(!std::rename((path+".part").c_str(),path.c_str()),"cannot publish output");
    std::cout<<"Routes "<<routes.size()<<", points "<<nodes.size()<<", links "<<links.size()
             <<", bytes "<<verify.file->size()<<", short "<<tiny<<", reassigned seeds "<<duplicates<<"\n";
    for(auto& [k,c]:summary)std::cout<<"class "<<k<<" routes "<<c.first<<" km "<<c.second<<"\n";
}
int main(int argc,char** argv){
    try{
        if(argc<3)throw std::runtime_error("usage: pack output merged/*.raw");
        pack(argv[1],argc-2,argv+2);
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
