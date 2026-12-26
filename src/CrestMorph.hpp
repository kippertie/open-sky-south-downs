#pragma once
#include "StaticMesh.hpp"
#include <array>
#include <cmath>

// Per-cell contraction. Every surviving triangle is exactly the image of
// a fine triangle, even beside a protected path or the edge of a patch.
// Opposite cells contract their common edge in the same direction.
namespace crest {
struct GridPoint {int i,j;};
inline GridPoint collapse(int i,int j,int n,unsigned edges){
    if((j==0&&(edges&1))||(i==n&&(edges&2))||
       (j==n&&(edges&4))||(i==0&&(edges&8)))return {i,j};
    if(!edges||!i||!j||i==n||j==n)return {2*i>=n?n:0,2*j>=n?n:0};
    return {n/2,n/2};
}

// Static terrain uses only green for lighting and the bottom 16 bits for nz.
// The render-only displacement never enters physics, plant placement or the DEM.
inline uint32_t packTarget(const Vertex& a,const Vertex& b){
    int dx=int((b.p.x-a.p.x)*.4f),dy=int((b.p.y-a.p.y)*.4f);
    if(!dx&&!dy)return 0;
    auto t=StaticVertex::encode(b);
    float light=t.g/127.5f-.65f*(.7874f*(2*t.u/65535.f-1.f)-
        .4843f*(2*t.v/65535.f-1.f)+.3817f*(t.normal/65535.f-1.f));
    unsigned tone=unsigned(std::clamp(light*127.5f+.5f,0.f,255.f));
    unsigned rise=unsigned(std::clamp(std::round((b.p.z-a.p.z)*512.f)+32768.f,1.f,65535.f));
    return (rise<<16)|(tone<<8)|unsigned((dy+8)*16+dx+8);
}
struct Targets {
    int side=0;
    std::vector<uint32_t> codes;
    explicit Targets(int n):side(n+1),codes(side*side){}
    uint32_t& at(int i,int j){return codes[i*side+j];}
    uint32_t code(size_t offset)const{
        constexpr int u[]={0,1,0,0,1,1},v[]={0,0,1,1,0,1};
        size_t cell=offset/6,k=offset%6;
        return codes[(cell/(side-1)+u[k])*side+cell%(side-1)+v[k]];
    }
};
template<class Grid> void build(Grid& grid,int x,int y,int n,unsigned edges,
                                int left,int bottom,Targets& targets,Mesh& far){
    std::array<std::array<GridPoint,7>,7> points;
    for(int i=0;i<=n;++i)for(int j=0;j<=n;++j){
        auto q=collapse(i,j,n,edges);
        points[i][j]=q;
        targets.at(x-left+i,y-bottom+j)=packTarget(grid[x+i][y+j],grid[x+q.i][y+q.j]);
    }
    auto tri=[&](GridPoint a,GridPoint b,GridPoint c){
        if((b.i-a.i)*(c.j-a.j)==(b.j-a.j)*(c.i-a.i))return;
        for(auto q:{a,b,c})far.push_back(grid[x+q.i][y+q.j]);
    };
    for(int i=0;i<n;++i)for(int j=0;j<n;++j){
        auto a=points[i][j],b=points[i+1][j],c=points[i][j+1],q=points[i+1][j+1];
        tri(a,b,c);tri(c,b,q);
    }
}
}
