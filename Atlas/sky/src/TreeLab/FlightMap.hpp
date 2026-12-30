#pragma once
#include "CanopyCache.hpp"
#include "DepthGuide.hpp"
namespace treelab {
// Crown mips 2..6 fit sixteen recipes per 256-pixel sheet. All sheets
// share one draw, independent of the number of different visible trees.
struct FlightMap {
    Catalogue bank;
    DepthGuide guide;
    Texture colour,relief;
    Buffer regions,fullRegion,coverageMap;
    double startup=0;
    std::array<uint32_t,formCount> extent{};
    // Union of all azimuths at both elevations. Store texel edges,
    // retaining a bilinear gutter when the quad is trimmed at draw time.
    static uint32_t crop(const uint8_t* rgba){
        int left=64,top=64,right=0,bottom=0;
        for(int j=0;j<20;j++)for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            if(!rgba[4*((j*64+y)*64+x)+3])continue;
            left=min(left,x);right=max(right,x+1);
            top=min(top,y);bottom=max(bottom,y+1);
        }
        return right?uint32_t(left|(top<<8)|(right<<16)|(bottom<<24)):0;
    }
    bool loadAtlas(Renderer& gpu){
        double start=CACurrentMediaTime();
        int sheets=directions*(formCount/16);
        colour=gpu.texture(256,256,color,1,sheets,true,MTLStorageModeShared);
        relief=gpu.texture(256,256,MTLPixelFormatR8Unorm,1,sheets,true,MTLStorageModeShared);
        if(!colour||!relief||!guide.prepare(gpu))return false;
        std::vector<uint32_t> coverage(coverageWords*formCount);
        std::vector<F> packed,whole;
        std::vector<uint8_t> data;
        for(int k=0;k<formCount;k++){
            if(!bank.read(k,&data))return false;
            buildCoverage(data,coverage.data()+coverageWords*k,false);
            guide.add(k,data.data());
            extent[k]=crop(data.data());
            auto box=bank.info[k].box;
            int col=k%4,row=(k/4)%4,slice=k/16*directions;
            packed.push_back(vec(box.c,box.radius));packed.push_back(F{32.f+64*col,32.f+64*row,32,float(slice+1)});
            whole.push_back(vec(box.c,box.radius));whole.push_back(F{128,128,128,0});
            size_t offset=0;
            for(int level=pageMip;level<=lastMip;level++){
                int w=crownSize>>level;
                for(int channels:{4,1})for(int j=0;j<directions;j++){
                    Texture tex=channels==4?colour:relief;
                    [tex replaceRegion:MTLRegionMake2D(col*w,row*w,w,w) mipmapLevel:level-pageMip slice:slice+j
                        withBytes:data.data()+offset bytesPerRow:w*channels bytesPerImage:w*w*channels];
                    offset+=w*w*channels;
                }
            }
        }
        uint largest=0;
        for(const auto& p:bank.info)largest=max(largest,p.parts);
        if(!gpu.prepareDiamonds(largest,sizeof(uint32_t)*coverage.size()))return false;
        coverageMap=gpu.upload(coverage);
        regions=gpu.upload(packed);fullRegion=gpu.upload(whole);
        startup=CACurrentMediaTime()-start;
        return coverageMap&&colour&&relief&&regions&&fullRegion;
    }
};
}
