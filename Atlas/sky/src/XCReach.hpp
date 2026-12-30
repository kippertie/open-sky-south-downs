#pragma once
// Included in namespace reach. The legacy L is decoded by its own reader,
// then remapped without touching its survey, deck or field byte streams.
// A regional file has a 6.4 kB directory and an optional span list before
// the deflate streams. Only the pages in a camera/contact window inflate.
#include "XCLocal.hpp"
#include "AtlasStream.hpp"
#include "AtlasHousing.hpp"
#include "AtlasEnvirons.hpp"
inline bool Region::load(const std::string& root){
    if(!loadOriginal(root)||!paint.load(root))return false;
    pitches.read(root);
    std::vector<Entry> base;
    table.swap(base);table.resize(size_t(columns)*rows);
    for(int j=0;j<101;++j)for(int i=0;i<(j<oldRows?180:armColumns);++i){
        int k=j*180+i,id=(j+(-16200-south)/600)*columns+i+(-42000-west)/600;
        auto& e=table[id];e=std::move(base[k]);
        e.block=bytes.data()+e.start;
        if(!offsets.empty()&&offsets[k+1]>offsets[k]){
            e.turf=fields.data()+offsets[k];e.turfBytes=offsets[k+1]-offsets[k];
        }
    }
    unsigned added=0,bridges=0;
    for(size_t t=0;t<extensions.size();++t){
        const bool extra=t>=xc::tiles.size();
        if(extra&&!gb::available(int(t-xc::tiles.size())))continue;
        const auto b=extra?gb::expansions[t-xc::tiles.size()]:xc::tiles[t];
        auto name=root+(extra?"/Atlas/":"/XC/")+std::to_string(b.e)+"_"+std::to_string(b.n)+".pages";
        auto& file=extensions[t];
        constexpr size_t prefix=16+400*16;
        if(!file.load(name,prefix+12,256u<<20))return false;
        auto d=file.data();
        auto word=[&](size_t at){uint32_t u;std::memcpy(&u,d+at,4);return u;};
        if(std::memcmp(d,"OSXC0002",8)||int(word(8))!=b.e||int(word(12))!=b.n||
           std::memcmp(d+prefix,"SDDECK01",8)||word(prefix+8)>16000)return false;
        size_t offset=prefix+12;
        for(uint32_t n=word(prefix+8);n;n--){
            if(file.size()-offset<12)return false;
            Span s;s.profiled=true;s.id=word(offset);s.type=d[offset+4];s.kind=d[offset+5];
            uint16_t count;std::memcpy(&count,d+offset+6,2);std::memcpy(&s.width,d+offset+8,4);
            offset+=12;
            if((s.type!=0&&s.type!=9)||s.kind>2||!(s.width>1&&s.width<19)||
               count<2||count>225||file.size()-offset<12u*count)return false;
            s.points.resize(count);
            for(auto& p:s.points){
                std::memcpy(&p.x,d+offset,12);offset+=12;
                if(!(p.x>=b.e-502500&&p.x<=b.e-489500&&p.y>=b.n-108500&&
                     p.y<=b.n-95500&&p.z>-100&&p.z<1500))return false;
            }
            auto a=s.points.front(),z=s.points.back();
            int i=int(std::floor(((a.x+z.x)*.5-west)/600));
            int j=int(std::floor(((a.y+z.y)*.5-south)/600));
            if(valid(i,j)){table[j*columns+i].spans.push_back(std::move(s));++bridges;}
        }
        for(int k=0;k<400;++k){
            int i=(b.e-502000-west)/600+k%20,j=(b.n-108000-south)/600+k/20;
            if(!valid(i,j))return false;
            auto& entry=table[j*columns+i];
            auto pos=16+16*k;
            unsigned n=word(pos),raw=word(pos+4),wet=word(pos+8),turf=word(pos+12);
            if(entry.packed){if(n||raw||wet||turf)return false;continue;}
            if(!n||n>1048576||raw<planOffset||(raw-planOffset)%11||raw>planOffset+11*20000||
               wet>1||turf>3*texels+512||file.size()-offset<size_t(n)+turf)return false;
            entry.packed=n;entry.raw=raw;entry.wet=wet;entry.block=d+offset;
            entry.turf=d+offset+n;entry.turfBytes=turf;entry.extended=true;
            offset+=n+turf;++added;
        }
        if(offset!=file.size())return false;
    }
    for(int j=0;j<rows;j++)for(int i=0;i<columns;i++){
        auto& e=table[j*columns+i];
        if(bool(e.block)!=valid(i,j))return false;
        for(const auto& s:e.spans)for(const auto& p:s.points){
            for(int v=std::max(j-1,int(p.y-south-47.f)/600);v<=std::min(j+1,int(p.y-south+47.f)/600);v++)
            for(int u=std::max(i-1,int(p.x-west-47.f)/600);u<=std::min(i+1,int(p.x-west+47.f)/600);u++)
                if(valid(u,v)&&!(i==u&&j==v))table[v*columns+u].neighbouringDecks|=1<<((i-u+1)+3*(j-v+1));
        }
    }
    std::fprintf(stderr,"Lasham XC: %u additional survey pages, %u profiled crossings\n",added,bridges);
#ifdef OPEN_SKY_ATLAS_PREVIEW
    // Development subsets may need the original detail streams.
    if(std::ifstream(root+"/XC/Detail/Priority.bin").good()&&!loadDetail(root))return false;
#endif
    return loadRidges(root)&&loadHomes(root)&&loadPlots(root)&&loadEnvirons(root)&&access.load(root)&&pavements.load(root);
}
