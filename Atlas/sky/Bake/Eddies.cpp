#include "Form.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
using namespace artist;
namespace {
// The high-frequency billows are stored separately. A shared seamless 3D
// pattern, sampled at different scales, adds much more effective resolution
// to exposed material than storing every whole volume at that resolution.
constexpr int n=detailSize,mask=n-1,N=n*n*n;
static_assert(n>=64&&(n&mask)==0);
struct Volume {
    std::vector<float> data;
    Volume(float v=0.f):data(N,v){}
    float& at(int x,int y,int z){return data[(x&mask)+n*((y&mask)+n*(z&mask))];}
    float sample(F3 p){
        F3 b{floorf(p.x),floorf(p.y),floorf(p.z)},f=p-b;
        int x=b.x,y=b.y,z=b.z;
        auto row=[&](int j,int k){return mix(at(x,j,k),at(x+1,j,k),f.x);};
        return mix(mix(row(y,z),row(y+1,z),f.y),mix(row(y,z+1),row(y+1,z+1),f.y),f.z);
    }
    void normalize(float sigma) {
        double sum=0,sum2=0;
        for(auto x:data){sum+=x;sum2+=double(x)*x;}
        float centre=sum/N;
        float scale=sigma/sqrtf(sum2/N-sq(centre));
        for(auto& v:data)v=(v-centre)*scale;
    }
    void octave(int count,float strength,Rng& r) {
        Volume level(-1.f);
        const float step=float(n)/count;
        for(int z=0;z<count;++z)for(int y=0;y<count;++y)for(int x=0;x<count;++x){
            F3 p=step*(F3{float(x),float(y),float(z)}+.5f+r.point()*.51f);
            F3 axis=(1.f+.25f*r.point())*step;
            float radius=r(.40f,.82f);
            auto i=simd_make_int3(int(p.x),int(p.y),int(p.z));
            int k=int(step*1.39f)+1;
            for(int dz=i.z-k;dz<=i.z+k;++dz){
                float Z=sq((dz-p.z)/axis.z);
                if(Z>1.73f)continue;
                for(int dy=i.y-k;dy<=i.y+k;++dy){
                    float yz=Z+sq((dy-p.y)/axis.y);
                    if(yz>1.73f)continue;
                    for(int dx=i.x-k;dx<=i.x+k;++dx){
                        float d=sqrtf(yz+sq((dx-p.x)/axis.x));
                        auto& w=level.at(dx,dy,dz);
                        w=merge(w,radius-d,.092f);
                    }
                }
            }
        }
        level.normalize(strength);
        for(int i=0;i<N;++i)data[i]+=level.data[i];
    }
};
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    Volume billow,shape;
    Rng r{1247132u};
    billow.octave(6,.70f,r);billow.octave(13,.41f,r);
    billow.octave(26,.26f,r);billow.octave(51,.15f,r);
    Lattice noise(4821331);
    for(int k=0;k<n;++k)for(int j=0;j<n;++j)for(int i=0;i<n;++i) {
        F3 pos{float(i),float(j),float(k)};
        // Every translation by n voxels closes each octave exactly.
        auto w=noise(pos*(64.f/n));
        auto broad=noise((pos+w.xyz*1.7f)*(64.f/n));
        auto valley=billow.sample(pos.yzx+F3{23.f,15.f,59.f});
        auto ridge=billow.sample(pos.zxy+F3{71.f,119.f,83.f});
        F3 offsets=F3{ridge,valley,billow.at(i,j,k)}*1.71f+broad.xyz*.94f+w.yzw*.55f;
        shape.at(i,j,k)=billow.sample(pos+offsets)+.13f*w.x+.12f*broad.w;
    }
    shape.normalize(.199f);
    std::vector<Ink> ink(N);
    auto channel=[](float value){return uint8_t(.5f+255.f*cut(.5f+value));};
    for(int k=0;k<n;++k)for(int j=0;j<n;++j)for(int i=0;i<n;++i) {
        auto gradient=[&](int a){
            return F3{shape.at(i-a,j,k)-shape.at(i+a,j,k),
                      shape.at(i,j-a,k)-shape.at(i,j+a,k),
                      shape.at(i,j,k-a)-shape.at(i,j,k+a)};
        };
        // Differences point out of each puff, at two radii. The directional
        // term is stored in the same lookup, downweighted in level areas.
        F3 g=gradient(1)+.55f*gradient(3);
        F3 u=g*(.54f/sqrtf(.091f+simd_dot(g,g)));
        ink[i+n*(j+k*n)]={channel(shape.at(i,j,k)),channel(u.x),channel(u.y),channel(u.z)};
    }
    std::ofstream file(argv[1],std::ios::binary);
    file.write(reinterpret_cast<const char*>(ink.data()),sizeof(Ink)*N);
    file.close();return file?0:1;
}
