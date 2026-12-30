#pragma once
#include "HerdAnimals.hpp"
#include "Scene.hpp"
#include "FieldSurface.hpp"
#include <cstring>
#include <zlib.h>

namespace grazing {
inline V axis(Vec3 p){return {p.x,p.y,p.z};}
struct Stats {
    uint32_t pages=0,considered=0,blocked=0,drawn=0,triangles=0;
    uint32_t families[Families]{},levels[6]{},young=0;
};
struct Farm {
    xc::Mapping data;
    const Head* group=nullptr;
    const uint32_t* first=nullptr;
    uint32_t count=0;
    bool open(const std::string& path){
        constexpr size_t pages=reach::columns*reach::rows;
        constexpr size_t start=sizeof(Header)+(pages+1)*sizeof(uint32_t);
        if(!data.load(path,start,start+60000000ull*sizeof(Head)))return false;
        Header h;std::memcpy(&h,data.data(),sizeof h);
        if(std::memcmp(h.magic,"OSFARM01",8)||h.columns!=reach::columns||h.rows!=reach::rows||
             data.size()!=start+sizeof(Head)*size_t(h.count)||!h.count)return false;
        auto bytes=data.data()+sizeof(Header);
        if(crc32(0,bytes,uInt(data.size()-sizeof(Header)))!=h.crc)return false;
        first=reinterpret_cast<const uint32_t*>(bytes);
        if(first[0]!=0||first[pages]!=h.count)return false;
        for(size_t i=0;i<pages;i++)if(first[i]>first[i+1]||first[i+1]-first[i]>10000)return false;
        group=reinterpret_cast<const Head*>(data.data()+start);
        count=h.count;
        return true;
    }
    static uint32_t identity(int page,const Head& item){
        return scramble(unsigned(page)*0x79151aafu+item.x+(uint32_t(item.y)<<16));
    }
    static bool home(const Scene& scene,V p,const std::vector<C>& herds){
        if(scene.cultivation.w!=4800||scene.cultivation.h!=1800)return false;
        int cell=std::clamp(1799-int(.2*p.y),0,1799)*4800+std::clamp(int(.2*p.x),0,4799);
        auto plot=scene.cultivation.pixels[cell];
        if((plot>>24)>4||((plot>>8)&255)>101)return false;
        if(scene.land.cover(p.x,p.y,0)>.27)return false;
        for(auto item:herds){
            double dx=p.x-item.x,dy=p.y-item.y;
            if(dx*dx+dy*dy<38.*38.)return false;
        }
        return true;
    }
    // Match the exact triangle used by the terrain renderer, including a
    // high-resolution tile that borders a coarser one. The normal is used
    // even on a steep bank so legs sit on the correct side of a crest.
    static bool contact(const Land& land,const reach::Page& tile,V& p,V& normal){
        double d=tile.relief.step>0?tile.relief.step:tile.pitch();
        int n=int(600/d);
        double i=(p.x-tile.x)/d,j=(p.y-tile.y)/d;
        if(i<0.||j<0.||i>n||j>n)return false;
        int u=std::min(int(i),n-1),v=std::min(int(j),n-1);
        double a=i-u,b=j-v;
        auto z=[&](int x,int y){return double(tile.nodeHeight(tile.x+x*d,tile.y+y*d,land));};
        double x=z(u+1,v),y=z(u,v+1);
        if(a+b<=1.){
            double h=z(u,v);
            normal={(h-x)/d,(h-y)/d,1.};
            p.z=(1.-a-b)*h+a*x+b*y;
        }else{
            double h=z(u+1,v+1);
            normal={(y-h)/d,(x-h)/d,1.};
            p.z=(a+b-1.)*h+(1.-b)*x+(1.-a)*y;
        }
        return std::isfinite(p.z);
    }
    static bool clear(const Scene& s,const reach::Page& tile,V p,const std::vector<C>& local){
        int i=tile.cell(float(p.x),float(p.y));
        auto map=tile.map[i];
        if((map&255)<150||(map>>31)||((map>>8)&255)||((map>>16)&255)>4||tile.plotKind(i)||
           (!tile.built.empty()&&(tile.built[i].surface!=128||tile.built[i].roof))||
           (!tile.pasture.empty()&&((tile.pasture[i]>>5)&7)>2))return false;
        return !tile.core||home(s,p,local);
    }
    Stats draw(Scene& scene,Mesh& out,double elapsed,const std::vector<C>& local)const{
        Stats result;
        auto& w=scene.atmosphere;
        const auto& cam=scene.cam;
        double time=w.epoch+elapsed;
        V eye=axis(cam.eye),front=axis(cam.front),up=axis(cam.up),right=axis(cam.right);
        if(!group||!std::isfinite(eye.x+eye.y+eye.z+time)||std::abs(time)>1.e10)return result;
        auto start=out.size();
        Date season(time,w.ordinal,cam.sun.z);
        double h=std::max(.035,double(cam.tanH)),v=h/std::max(.38,scene.rig.aspect);
        double zoom=std::clamp(h/.84,.2,1.21)*(scene.detailedTraffic?1.:1.425);
        double shadow=std::min(29.,2./std::max(.064,double(cam.sun.z)));
        double maximum=scene.detailedTraffic?2270.:1600.;
        for(auto& holder:scene.district.cache){
            auto* tile=holder.get();
            if(!tile||tile->id<0||tile->id>=reach::rows*reach::columns)continue;
            uint32_t lo=first[tile->id],hi=first[tile->id+1];
            if(lo==hi)continue;
            V centre{tile->x+300.,tile->y+300.,tile->z[30*61+30]};
            V midpoint=centre-eye;
            double ahead=midpoint.dot(front);
            if(std::abs(midpoint.x)>maximum+300.||std::abs(midpoint.y)>maximum+300.)continue;
            // Include exceptionally steep far slopes in the coarse test.
            double margin=544.+shadow;
            if(ahead< -margin||std::abs(midpoint.dot(right))>std::max(ahead,0.)*h+margin*(1.+h)||
               std::abs(midpoint.dot(up))>std::max(0.,ahead)*v+margin*(1.+v))continue;
            ++result.pages;
            for(uint32_t i=lo;i<hi;i++){
                const auto& a=group[i];
                if(a.x>=60000||a.y>=60000)continue;
                const auto species=family(a.coat);
                const bool small=species==Sheep||species==Caprine;
                double limit=std::min(maximum,(small?1370.:species==Deer?1540.:1890.)/std::max(zoom,.64));
                V anchor{tile->x+a.x*.01,tile->y+a.y*.01,0.};
                double dx=anchor.x-eye.x,dy=anchor.y-eye.y;
                double xy=dx*dx+dy*dy;
                if(xy>limit*limit)continue;
                double visibility=smooth((season.turnout[species]*256.-a.draft)*.637);
                visibility*=juvenilePresence(a,season.year);
                if(visibility<.078)continue;
                // A horizontal half-space test avoids fine elevation work
                // on distant herds behind a level camera.
                const double projection=dx*front.x+dy*front.y;
                const double bound=projection+std::abs(front.z)*std::sqrt(std::max(0.,limit*limit-xy));
                if(bound< -shadow-5.||std::abs(dx*right.x+dy*right.y)>
                    h*std::max(0.,bound)+std::abs(right.z)*limit+(shadow+5.)*(1.+h))continue;
                ++result.considered;
                if(!contact(scene.land,*tile,anchor,midpoint))continue;
                double dz=anchor.z-eye.z;
                double along=projection+dz*front.z;
                double margin=shadow+(small?2.:4.4);
                double facing=std::max(0.,along);
                if(along< -margin||std::abs(dx*right.x+dy*right.y+dz*right.z)>h*facing+margin*(1.+h)||
                        std::abs(dx*up.x+dy*up.y+dz*up.z)>v*facing+margin*(1.+v))continue;
                double d=std::sqrt(xy+dz*dz);
                if(d>limit)continue;
                double opacity=visibility*smooth((limit-d)/(.247*limit));
                if(opacity<.09)continue;
                uint32_t id=identity(tile->id,a);
                double distance=d*zoom*(small?1.676:1.)*(.947+.097*uniform(id+144));
                int level=distance<37.?4:distance<92.?3:distance<192.?2:distance<482.?1:distance<934.?0:-1;
                Life animal(a,id,season,opacity,anchor.x,anchor.y,distance);
                V normal;
                if(!clear(scene,*tile,animal.feet,local)||!contact(scene.land,*tile,animal.feet,normal)){
                    ++result.blocked;continue;
                }
                double grade=normal.x*normal.x+normal.y*normal.y;
                double tolerance=small?.618:species==Milk?.238:.36;
                if(grade>tolerance*tolerance){++result.blocked;continue;}
                V forward=animal.along;
                forward.z=-normal.dot(forward);
                forward=forward.unit();
                V left=normal.cross(forward).unit();
                animal.feet.z-=.012*animal.size;
                drawAnimal(out,animal,{animal.feet-eye,forward,left,normal.unit(),elements::closeFleeceTag()},level);
                ++result.drawn;++result.families[species];++result.levels[level+1];
                result.young+=animal.juvenile;
            }
        }
        result.triangles=uint32_t((out.size()-start)/3);
        return result;
    }
};
} // namespace grazing
