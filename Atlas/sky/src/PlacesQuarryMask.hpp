#pragma once
#include "PlacesGeometry.hpp"
#include <cstring>
#include <fstream>
#include <zlib.h>

namespace activity::places {
// Sparse, independently compressed 600 metre pages. RGBA bytes are
// coverage, rock family, exposed face and vehicle-worn mineral surface.
// Rows run south to north and each texel is at a 5 metre cell centre.
class QuarryMask {
    static constexpr int tile=600,step=5,edge=tile/step,tiles=8;
    static constexpr uint32_t tileBytes=edge*edge*4;
    struct Entry {int32_t x,y;uint32_t offset,length;};
    static_assert(sizeof(Entry)==16);
    std::vector<Entry> table;
    std::vector<uint8_t> content;
    auto start(int x,int y)const{
        return std::lower_bound(table.begin(),table.end(),std::pair<int,int>{y,x},
            [](const Entry& a,const auto& b){return std::pair<int,int>{a.y,a.x}<b;});
    }
public:
    bool load(const std::string& root){
        std::ifstream f(root+"/Activity/PlacesGround.bin",std::ios::binary|std::ios::ate);
        if(!f)return false;
        auto size=f.tellg();
        f.seekg(0);
        char sig[8];
        uint32_t n,side,bytes;
        if(!f.read(sig,8)||std::memcmp(sig,"OSQMASK1",8)||
           !f.read(reinterpret_cast<char*>(&n),4)||!f.read(reinterpret_cast<char*>(&side),4)||
           !f.read(reinterpret_cast<char*>(&bytes),4)||side!=edge||!n||n>18000||
           bytes==0||bytes>140000000||
           size!=std::streamoff(20+uint64_t(n)*sizeof(Entry)+bytes))return false;
        std::vector<Entry> pages(n);
        std::vector<uint8_t> pixels(bytes);
        if(!f.read(reinterpret_cast<char*>(pages.data()),pages.size()*sizeof(Entry))||
           !f.read(reinterpret_cast<char*>(pixels.data()),pixels.size()))return false;
        uint32_t first=0;
        std::pair<int,int> last{-4000,-4000};
        for(auto& e:pages){
            const std::pair<int,int> key{e.y,e.x};
            if(key<=last||e.x< -1000||e.x>400||e.y< -200||e.y>1560||e.offset!=first||
               !e.length||e.length>tileBytes+128u||uint64_t(e.offset)+e.length>bytes)return false;
            first+=e.length;
            last=key;
        }
        if(first!=bytes)return false;
        table.swap(pages);content.swap(pixels);
        return true;
    }

    // Pass the previous output image and bounds to avoid rewriting the
    // 4.8 km window until its 600 metre footing changes. A false result
    // means there are no installed quarry surfaces in this window.
    bool window(double x,double y,Image& out,Vec3& bounds)const{
        if(table.empty()||!std::isfinite(x+y)||gb::outside(x,y)>4000.){
            bounds.z=0.f;return false;
        }
        const int i=int(std::floor(x/tile))-tiles/2,j=int(std::floor(y/tile))-tiles/2;
        if(bounds.x==i*tile&&bounds.y==j*tile&&bounds.z==tiles*tile&&
           out.w==tiles*edge&&out.h==tiles*edge&&!out.pixels.empty())return true;
        std::array<const Entry*,tiles*tiles> selection{};
        int present=0;
        for(int v=0;v<tiles;++v){
            auto p=start(i,j+v);
            for(;p!=table.end()&&p->y==j+v&&p->x<i+tiles;++p)
                selection[present++]=&*p;
        }
        if(!present){
            bounds={float(i*tile),float(j*tile),0.f};
            return false;
        }
        const int stride=tiles*edge;
        out.w=stride;out.h=stride;
        out.pixels.assign(size_t(stride)*stride,0u);
        std::array<uint8_t,tileBytes> page{};
        bool valid=false;
        for(int n=0;n<present;++n){
            const Entry& f=*selection[n];
            uLongf bytes=tileBytes;
            if(uncompress(page.data(),&bytes,content.data()+f.offset,f.length)!=Z_OK||bytes!=tileBytes)
                continue;
            valid=true;
            const size_t at=size_t(f.y-j)*edge*stride+(f.x-i)*edge;
            for(int row=0;row<edge;++row)
                std::memcpy(out.pixels.data()+at+row*stride,page.data()+row*edge*4,edge*4);
        }
        ++out.revision;
        bounds={float(i*tile),float(j*tile),valid?float(tiles*tile):0.f};
        return valid;
    }
};
} // namespace activity::places
