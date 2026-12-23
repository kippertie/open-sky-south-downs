#pragma once
#include "SeedBank.hpp"
namespace treelab {
// The packed colour atlas and the detailed pages were measured in the
// same tree-local frames. Give them one continuous depth surface per view.
// A ratio of filtered coverage-weighted depth to filtered coverage avoids
// bringing the empty background into the crown. Extend into gaps between
// leaves, but never use that extrapolation to invent colour or opacity.
struct DepthGuide {
    static constexpr int side=32, width=4*side;
    static_assert(pageMip==2&&crownSize>>pageMip==2*side&&directions==21);
    Texture planes;
    bool prepare(Renderer& gpu){
        planes=gpu.texture(width,width,MTLPixelFormatR8Unorm,1,directions*(formCount/16),false,MTLStorageModeShared);
        return planes!=nil;
    }
    static void plane(const uint8_t* rgba,const uint8_t* depth,uint8_t* out){
        constexpr int n=side;
        using Pair=simd_float2;
        Pair rows[n][n],temp[n][n];
        for(int y=0;y<n;y++)for(int x=0;x<n;x++){
            int k=(2*y)*(n*2)+2*x;
            Pair p={};
            for(int i:{k,k+1,k+2*n,k+2*n+1})
                p+=Pair{float(depth[i]),float(rgba[4*i+3])};
            rows[y][x]=p;
        }
        // Separable binomial filter in tree space. The guide describes
        // groups of neighbouring leaves. Crisp silhouettes come from the
        // original 256 or 64 pixel page at the corrected coordinates.
        auto filter=[&](auto& input,auto& output){
          for(int y=0;y<n;y++)for(int x=0;x<n;x++){
            auto at=[&](int dx){return input[y][std::clamp(x+dx,0,n-1)];};
            output[x][y]=at(-3)+at(3)+6.f*(at(-2)+at(2))+15.f*(at(-1)+at(1))+20.f*at(0);
          }
        };
        filter(rows,temp);filter(temp,rows);
        for(int y=0;y<n;y++)for(int x=0;x<n;x++){
            Pair p=rows[y][x];
            float z=(p.x+256.f)/(p.y+512.f);
            out[y*n+x]=uint8_t(std::clamp(z*255.f+.5f,0.f,255.f));
        }
    }
    void add(int k,const uint8_t* data){
        constexpr int pixels=4*side*side;
        auto region=MTLRegionMake2D((k%4)*side,((k/4)%4)*side,side,side);
        uint8_t bytes[side*side];
        for(int j=0;j<directions;j++){
            plane(data+4*j*pixels,data+(4*directions+j)*pixels,bytes);
            [planes replaceRegion:region mipmapLevel:0 slice:k/16*directions+j
                     withBytes:bytes bytesPerRow:side bytesPerImage:side*side];
        }
    }
};
}
