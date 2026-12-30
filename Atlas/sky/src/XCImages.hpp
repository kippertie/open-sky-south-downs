#pragma once
#include <future>
#include <chrono>
#include <zlib.h>
#include <cstring>

// The two textures of a given block always travel together. Paged separately
// from the 600m geometry so distant features don't change when an object LOD
// changes. A camera can see at least 18 km in every direction before wrap.
namespace xc {
struct Photos {
    struct Pair { int i=-1,j=-1; Image late,early; };
    std::string folder;
    Image horizon;
    std::shared_ptr<const Grid> survey;
    std::array<uint8_t,gb::columns*gb::rows> atlas{};
    bool mapped(int i,int j)const{
        if(i>=0&&j>=0&&i<columns&&j<rows&&grid[j][i]>=0)return true;
        int u=i+(west-gb::west)/step,v=j+(south-gb::south)/step;
        return u>=0&&u<gb::columns&&v>=0&&v<gb::rows&&atlas[u+gb::columns*v];
    }
    std::array<std::shared_ptr<Pair>,16> slots{};
    std::future<std::shared_ptr<Pair>> pending;
    static int slot(int i,int j){return (i&3)+4*(j&3);}
    static std::string exposurePath(const std::string& folder,int x,int y){
        return folder+"/../Surface/"+std::to_string(x)+"_"+std::to_string(y)+".fell";
    }
    static bool exposureAvailable(const std::string& folder,int x,int y){
#ifdef OPEN_SKY_ATLAS_PREVIEW
        return true;
#else
        struct stat st{};
        return !::stat(exposurePath(folder,x,y).c_str(),&st)&&S_ISREG(st.st_mode)&&st.st_size>24&&st.st_size<3200000;
#endif
    }
    static bool relief(const std::string& folder,int x,int y,Pair& p){
        std::ifstream f(exposurePath(folder,x,y),std::ios::binary);
#ifdef OPEN_SKY_ATLAS_PREVIEW
        if(!f)return true;
#endif
        struct Head{char signature[8];int32_t x,y;uint32_t size,sum;} head;
        static_assert(sizeof(Head)==24);
        if(!f.read((char*)&head,sizeof head)||std::memcmp(head.signature,"OSFELL01",8)||
           head.x!=x||head.y!=y||head.size<1||head.size>=3200000)return false;
        constexpr size_t points=1208*1208;
        std::vector<uint8_t> data(head.size),planes(2*points);
        uLongf bytes=planes.size();
        if(!f.read((char*)data.data(),head.size)||f.peek()!=std::char_traits<char>::eof()||
           uncompress(planes.data(),&bytes,data.data(),head.size)!=Z_OK||bytes!=planes.size()||
           crc32(0,planes.data(),unsigned(bytes))!=head.sum)return false;
        // No extra graphics memory. Only the full seasonal pairs have
        // spare alpha. The fallback maps keep their water code unchanged.
        for(size_t u=0;u<points;++u){
            p.late.pixels[u]=(p.late.pixels[u]&0xffffffu)|(uint32_t(planes[u*2])<<24);
            p.early.pixels[u]=(p.early.pixels[u]&0xffffffu)|(uint32_t(planes[u*2+1])<<24);
        }
        return true;
    }
    static std::shared_ptr<Pair> read(const std::string& path,int i,int j,std::shared_ptr<const Grid> survey){
        auto p=std::make_shared<Pair>();
        auto stem=path+"/"+std::to_string(west+502000+i*step)+"_"+std::to_string(south+108000+j*step);
        p->i=i;p->j=j;
        bool extra=gb::atlas(west+i*step+1,south+j*step+1)>=0;
        if(extra)stem=path+"/../Atlas"+stem.substr(path.size());
        if(!extra&&!(i>=0&&j>=0&&i<columns&&j<rows&&grid[j][i]>=0)){
            Image src;
            if(!src.load(path+"/../Britain"+stem.substr(path.size())+".jpg")||src.w!=604||src.h!=604)return {};
            for(Image* a:{&p->late,&p->early}){a->w=a->h=1208;a->pixels.resize(1208*1208);}
            // Interpolate centre to centre. The same four-texel skirt on both
            // surveys keeps anisotropic samples continuous across tile edges.
            for(int y=0;y<1208;++y)for(int x=0;x<1208;++x){
                int u=x/2,v=y/2,du=std::clamp(u+2*(x&1)-1,0,603),dv=std::clamp(v+2*(y&1)-1,0,603);
                auto a=src.pixels[v*604+u],b=src.pixels[v*604+du],c=src.pixels[dv*604+u],d=src.pixels[dv*604+du];
                auto value=[&](int k)->unsigned{return (9*((a>>k)&255)+3*((b>>k)&255)+3*((c>>k)&255)+((d>>k)&255)+8)/16;};
                unsigned r=value(0),g=value(8),blue=value(16);
                // Reserve alpha for physical water on these tiles. The old
                // survey keeps its own detailed shore and land-use masks.
                uint32_t cls=survey->nationalCover(west+i*step+(x-4)*10+5,south+(j+1)*step-(y-4)*10-5);
                uint32_t alpha=(cls==0?255u:cls==6?212u:0u)<<24;
                p->late.pixels[y*1208+x]=alpha|r|(g<<8)|(blue<<16);
                if(g>blue+11&&r>blue+7){r=(r*93+50)/100;g=std::min(255u,(g*104+50)/100);blue=(blue*96+50)/100;}
                p->early.pixels[y*1208+x]=alpha|r|(g<<8)|(blue<<16);
            }
            return p;
        }
        for(auto a:{&p->late,&p->early}){
            if(!a->load(stem+(a==&p->late?".jpg":".may.jpg"))||a->w!=1208||a->h!=1208){
                std::fprintf(stderr,"Open Sky XC: invalid colour tile %s\n",stem.c_str());
                return {};
            }
        }
        if(!relief(path,west+502000+i*step,south+108000+j*step,*p)){
            std::fprintf(stderr,"Open Sky Atlas: invalid relief mask %s\n",stem.c_str());
            return {};
        }
        return p;
    }
    bool load(const std::string& root,std::shared_ptr<const Grid> terrain){
        survey=terrain;if(!survey)return false;
        folder=root+"/XC";
        for(auto b:tiles){
            if(!exposureAvailable(folder,b.e,b.n))return false;
            auto stem=folder+"/"+std::to_string(b.e)+"_"+std::to_string(b.n);
            for(auto ext:{".jpg",".may.jpg"}){
                struct stat st{};
                if(::stat((stem+ext).c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<1024)return false;
            }
        }
        std::string dir=root+"/Britain/";
        std::ifstream f(dir+"Index.bin",std::ios::binary);
        if(!f.read(reinterpret_cast<char*>(atlas.data()),atlas.size())||f.peek()!=std::char_traits<char>::eof())return false;
        for(int j=0;j<gb::rows;j++)for(int i=0;i<gb::columns;i++){
            const auto status=atlas[i+gb::columns*j];
            if(status>1)return false;
            if(!status)continue;
            bool extra=gb::available(gb::atlasIndex[j][i]);
            if(extra&&!exposureAvailable(folder,64000+i*step,-4200+j*step))return false;
            auto name=(extra?root+"/Atlas/":dir)+std::to_string(64000+i*step)+"_"+std::to_string(-4200+j*step);
            for(auto ext:{".jpg",".may.jpg"}){
                struct stat st{};
                if(::stat((name+ext).c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<1024)return false;
                if(!extra)break;
            }
        }
        Image water;
        if(!horizon.load(dir+"Far.jpg")||horizon.w!=6480||horizon.h!=10200||
           !water.load(dir+"Water.png")||water.w!=horizon.w||water.h!=horizon.h)return false;
        for(size_t k=0;k<horizon.pixels.size();k++)
            horizon.pixels[k]=(horizon.pixels[k]&0xffffffu)|(water.pixels[k]<<24);
        return true;
    }
    const Pair* find(int i,int j)const{
        auto p=slots[slot(i,j)].get();
        return p&&p->i==i&&p->j==j?p:nullptr;
    }
    void update(float x,float y,bool synchronous){
        if(folder.empty())return;
        if(pending.valid()){
            if(!synchronous&&pending.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
            auto p=pending.get();if(p)slots[slot(p->i,p->j)]=p;
        }
        float a=(x-west)/step,b=(y-south)/step;
        int u=int(std::floor(a+.5f)),v=int(std::floor(b+.5f)),ii=0,jj=0;
        float best=1000.f;
        for(int j=v-2;j<v+2;++j)for(int i=u-2;i<u+2;++i){
            if(!mapped(i,j)||find(i,j))continue;
            if(synchronous){
                slots[slot(i,j)]=read(folder,i,j,survey);continue;
            }
            float dx=i+.5f-a,dy=j+.5f-b,score=dx*dx+dy*dy;
            if(score<best){best=score;ii=i;jj=j;}
        }
        if(best<1000.f)pending=std::async(std::launch::async,read,folder,ii,jj,survey);
    }
    const Image& at(float x,float y,float& u,float& v,bool spring=false)const{
        int i=int(std::floor((x-west)/step)),j=int(std::floor((y-south)/step));
        if(auto p=find(i,j)){
            u=(4.f+.1f*(x-(west+i*step)))/1208.f;
            v=(4.f+.1f*(south+(j+1)*step-y))/1208.f;
            return spring?p->early:p->late;
        }
        u=(x-gb::west)/(gb::east-gb::west);
        v=(gb::north-y)/(gb::north-gb::south);
        return horizon;
    }
};
}
