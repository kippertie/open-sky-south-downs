#pragma once

// Byte-exact storage for the existing native height and canopy records.
// Values in the terrain stream are already horizontal differences. Across
// adjacent rows the difference of those differences is usually 0 or ±1.
// Pack two such values into a byte, with a lossless escape for large
// changes at cliffs, survey edges and the first sample of every row.
#include <compression.h>
#include <cstdint>
#include <cstring>
#include <vector>
#include <zlib.h>

namespace reliefcodec {
constexpr size_t side=601,points=side*side,plants=600*600;
constexpr size_t original=2*points+plants;
constexpr size_t nibbles=(points+1)/2;
constexpr size_t maxIntermediate=nibbles+points*3+plants;
constexpr size_t prefix=12;

inline bool packed(const uint8_t* src,size_t n){
    return n>=prefix&&!std::memcmp(src,"OSR2",4);
}
inline uint32_t read(const uint8_t* p){
    uint32_t v;std::memcpy(&v,p,sizeof v);return v;
}
inline bool expand(uint16_t* grid,uint8_t* leaves,const uint8_t* p,size_t length){
    if(length<nibbles+plants||length>maxIntermediate||(p[nibbles-1]&15u))return false;
    auto extra=p+nibbles;
    const auto end=p+length-plants;
    auto change=[](unsigned v)->uint16_t{
        return uint16_t((v>>1)^(0u-(v&1u)));
    };
    auto value=[&](unsigned v,uint16_t& out){
        if(v==15){
            if(extra==end)return false;
            v=*extra++;
            if(v<15)return false;
            if(v==255){
                if(end-extra<2)return false;
                v=unsigned(extra[0])+(unsigned(extra[1])<<8);extra+=2;
                if(v<255)return false;
            }
        }
        out=change(v);
        return true;
    };
    // The last sample of the first row straddles a nibble boundary.
    // Decode a row of residuals at a time so the sum vectorises.
    for(size_t j=0;j<side;j++){
        size_t row=j*side;
        size_t k=0;
        if(row&1){
            if(!value(p[row/2]&15u,grid[row]))return false;
            ++k;
        }
        for(;k+1<side;k+=2){
            unsigned code=p[(row+k)/2];
            if((code&15u)!=15u&&code<240u){
                grid[row+k]=change(code>>4);grid[row+k+1]=change(code&15u);
            }else if(!value(code>>4,grid[row+k])||!value(code&15u,grid[row+k+1]))return false;
        }
        if(k<side&&!value(p[(row+k)/2]>>4,grid[row+k]))return false;
        if(j)for(size_t i=0;i<side;i++)grid[row+i]+=grid[row+i-side];
    }
    if(extra!=end)return false;
    std::memcpy(leaves,end,plants);
    return true;
}
// The container remains independently seekable and may keep a deflated
// page when that is smaller. There is no new precision or quantisation.
inline bool decode(void* dst,size_t outputSize,const uint8_t* src,size_t n){
    if(!dst||!src||n==0||n>original+2048||outputSize!=original)return false;
    if(!packed(src,n)){
        uLongf size=outputSize;
        return uncompress(static_cast<Bytef*>(dst),&size,src,n)==Z_OK&&size==outputSize;
    }
    const size_t size=read(src+4);
    if(size<nibbles+plants||size>maxIntermediate||
       read(src+8)!=crc32(0,src+prefix,uInt(n-prefix)))return false;
    thread_local std::vector<unsigned char> temp;
    if(temp.size()<size+1)temp.resize(size+1);
    if(compression_decode_buffer(temp.data(),size+1,src+prefix,n-prefix,nullptr,COMPRESSION_LZFSE)!=size)
        return false;
    return expand(static_cast<uint16_t*>(dst),static_cast<uint8_t*>(dst)+2*points,temp.data(),size);
}
} // namespace reliefcodec
