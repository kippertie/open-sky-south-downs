// Indexed transfer, camera turns, clipped houses at a boundary, zoom, steep
// terrain, layers with a different reach and triangles crossing a frustum.
#include "StreetVisibility.hpp"
#include <cmath>
#include <cassert>
#include <cstdio>
using namespace sceneryPages;
static unsigned state=958570;
static float rnd(){state=state*1664525+1013904223;return float(state>>8)*(1.f/16777216.f);}
int main(){
    size_t submitted=0,accepted=0,tests=0;
    for(int k=0;k<6;k++){
        float X=k%2?-437400:102600,Y=k%3?786600:19200;
        int tier=k%2+1;
        std::vector<StaticVertex> mesh;
        for(int j=0;j<15360;++j){
            float x=X+rnd()*630.f-15,y=Y+rnd()*630.f-15,z=38.f+rnd()*51.f;
            float span=j%443?5.f:149.f;
            for(int i=0;i<3;i++){
                StaticVertex p{};p.kind=uint8_t((tier==2&&j%5==2?9:tier)*16+4);
                p.position={x+span*(rnd()-.5f),y+span*(rnd()-.5f),z+22.f*rnd()};
                p.normal=j;mesh.push_back(p);
            }
        }
        std::vector<uint32_t> index(mesh.size());
        size_t kept=compact(mesh.data(),mesh.size(),index.data());
        auto groups=group(mesh.data(),index.data(),index.size(),tier,X,Y);
        std::vector<int> visits(index.size()/3);
        for(auto& g:groups)for(size_t j=g.first;j<g.first+g.count;j+=3){
            for(int i=0;i<3;i++){
                assert(index[j+i]<kept);
                assert(mesh[index[j+i]].normal==mesh[index[j]].normal);
                assert((mesh[index[j+i]].kind>>4)==g.band);
            }
            ++visits[mesh[index[j]].normal];
        }
        for(auto n:visits)assert(n==1);
        for(int j=0;j<488;j++){
            float r=rnd()*6.28f,a=rnd()*1.84f-1.59f,b=rnd()*.88f-.44f;
            float th=.19f+1.01f*rnd(),tv=th*(.42f+rnd()*.53f);
            float range=.64f+.36f*rnd(),lens=1.f+.86f*rnd();
            Vec3 p{X+rnd()*2460-930,Y+rnd()*2460-930,68.f+rnd()*853.f};
            float c=cosf(r),s=sinf(r),u=cosf(a),v=sinf(a),l=cosf(b),h=sinf(b);
            Vec3 front{s*u,c*u,v},right{c*l-s*v*h,-s*l-c*v*h,u*h},up{-s*v*l-c*h,-c*v*l+s*h,u*l};
            Sight sight(p,front,right,up,th,tv,range,lens);
            std::vector<uint8_t> seen(index.size()/3);
            sight.each(groups,index.size(),[&](size_t begin,size_t count){
                assert(!(count%3)&&!(begin%3)&&begin+count<=index.size());
                submitted+=count/3;
                for(size_t i=begin;i<begin+count;i+=3)assert(++seen[i/3]==1);
            });
            for(size_t i=0;i<index.size();i+=3){
                ++tests;
                bool far=true,behind=true,L=true,R=true,D=true,U=true;
                for(int q=0;q<3;q++){
                    auto& point=mesh[index[i+q]];
                    auto rel=point.position;
                    rel.x-=p.x;rel.y-=p.y;rel.z-=p.z;
                    auto dot=[&](Vec3 o){return o.x*rel.x+o.y*rel.y+o.z*rel.z;};
                    float along=dot(front),side=dot(right),above=dot(up);
                    behind&=along<0;L&=side< -th*along;R&=side>th*along;
                    D&=above< -tv*along;U&=above>tv*along;
                    int band=point.kind>>4;
                    float scale=band==2?1.f/(lens*lens):1.f;
                    far&=elements::arrival(band,dot(rel)*scale,range)<=0;
                }
                if(!far&&!behind&&!L&&!R&&!D&&!U){++accepted;assert(seen[i/3]);}
            }
        }
    }
    std::printf("Triangle / camera pairs %zu, submitted %zu, potentially visible %zu. No missing visible triangles.\n",
                tests,submitted,accepted);
}
