// clang++ -std=c++17 -fblocks -Isrc Tests/CrestMorph.cpp -o build/crest && build/crest
#include "CrestMorph.hpp"
#include "SceneryIndex.hpp"
#include <cassert>
#include <cstdio>
int main(){
    using namespace crest;
    size_t checked=0;
    for(int n:{3,6})for(unsigned mask=0;mask<16;++mask){
        float pitch=15.f/n;
        std::array<std::array<Vertex,7>,7> grid{};
        for(int i=0;i<=n;i++)for(int j=0;j<=n;j++){
            grid[i][j].p={i*pitch,j*pitch,180.f+std::sin(i+2.f*j)};
            grid[i][j].n={0,0,1};grid[i][j].c={1,1,1};
            auto a=collapse(i,j,n,mask);
            if((!i&&(mask&8))||(i==n&&(mask&2))||(!j&&(mask&1))||(j==n&&(mask&4)))
                assert(a.i==i&&a.j==j);
        }
        Targets data(n);
        Mesh coarse;
        build(grid,0,0,n,mask,0,0,data,coarse);
        size_t index=0,survive=0;
        for(int i=0;i<n;++i)for(int j=0;j<n;++j)for(int k:{0,1}){
            Vec3 start[3],finish[3];
            int a[]={0,1,0,0,1,1},b[]={0,0,1,1,0,1};
            for(int l=0;l<3;l++){
                int x=i+a[k*3+l],y=j+b[k*3+l];
                auto q=collapse(x,y,n,mask);
                start[l]=grid[x][y].p;finish[l]=grid[q.i][q.j].p;
                auto code=data.code(index++);
                Vec3 end=start[l];
                if(code){
                    end.x+=(int(code&15)-8)*2.5f;end.y+=(int(code>>4&15)-8)*2.5f;
                    end.z+=(int(code>>16)-32768)/512.f;
                }
                assert(end.x==finish[l].x&&end.y==finish[l].y&&std::abs(end.z-finish[l].z)<.001f);
            }
            for(int step=0;step<=100;step++){
                auto interpolate=[&](int l){
                    auto a=start[l],b=finish[l];float t=step*.01f;
                    return Vec3{a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),0.f};
                };
                auto a=interpolate(0),b=interpolate(1),c=interpolate(2);
                float area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
                assert(area>=0);
                if(step==100&&area>0)for(auto p:finish){
                    auto r=coarse.at(survive++).p;assert(p.x==r.x&&p.y==r.y&&p.z==r.z);
                }
                checked++;
            }
        }
        assert(survive==coarse.size());
    }
    std::printf("Verified %zu triangle states at both grid pitches and all 16 edge combinations.\n",checked);
}
