#pragma once
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <vector>
#include <zlib.h>

// Optional, keyed by 12 km cell, local road class and short way key.
// Immutable with the rest of the survey. Only read at page construction.
namespace carriageway {
class Guide{
    std::vector<uint64_t> entries;
public:
    bool load(const std::string& root){
        entries.clear();
        std::ifstream fd(root+"/Activity/Carriageways.bin",std::ios::binary|std::ios::ate);
        if(!fd)return errno==ENOENT;
        const auto bytes=fd.tellg();fd.seekg(0);
        struct Head{char magic[8];uint32_t count,hash;} h;
        static_assert(sizeof(h)==16);
        if(!fd.read((char*)&h,sizeof h)||memcmp(h.magic,"OSLANE01",8)||!h.count||h.count>500000||
           bytes!=std::streamoff(sizeof(h)+8ull*h.count))return false;
        std::vector<uint64_t> data(h.count);
        if(!fd.read((char*)data.data(),8*h.count)||crc32(0,(const Bytef*)data.data(),8*h.count)!=h.hash)return false;
        uint64_t last=0;
        for(auto x:data){
            // Class zero carries the gauge of a narrow railway, classes
            // one to three carry counts of parallel road lanes.
            if((x>>3)<=last||(x>>21)>=4590||!(x&7)||(((x>>19)&3)&&(x&7)>4))return false;
            last=x>>3;
        }
        data.swap(entries);
        return true;
    }
    int lanes(int x,int y,int kind,uint16_t key)const{
        if(entries.empty()||kind<0||kind>3||x< -438000||y< -112200)return 0;
        int i=(x+438000)/12000,j=(y+112200)/12000;
        if(i>=54||j>=85)return 0;
        uint64_t tag=(uint64_t(i+54*j)<<18)|(uint64_t(kind)<<16)|key;
        auto p=std::lower_bound(entries.begin(),entries.end(),tag<<3);
        return p!=entries.end()&&(*p>>3)==tag?int(*p&7):0;
    }
};
}
