#pragma once
#include "Renderer.hpp"
#include <compression.h>
#include <string>
#include <unistd.h>
namespace treelab {
constexpr int highForms=256,lowForms=64,formCount=highForms+lowForms;
constexpr int pageMip=2,lastMip=6;
constexpr uint32_t bankVersion=0x544c2003;
inline Recipe crossRecipe(int k){
    if(k<treeTypes)return woodland(k);
    if(k>=highForms&&k<highForms+16)return woodland(treeTypes+k-highForms);
    Recipe r=preset((k%4)+(k>=highForms?4:0));
    Random rng{hash(uint32_t(k)+0x221dbu)};
    r.seed=400000+k;
    r.height*=rng(.64f,1.14f);
    r.spread*=rng(.77f,1.3f);
    r.angle=rng(.63f,1.54f);r.girth=rng(.52f,1.46f);r.taper=rng(.71f,1.85f);
    r.twist=rng(.19f,1.22f);r.spawn=rng(.64f,1.f);
    r.leafSize=rng(.82f,1.43f);r.density=rng(.74f,1.23f);r.ramification=rng(.55f,.96f);
    r.autumn=rng(.055f,r.habit==3?.69f:.36f);
    return r;
}
inline std::string bankPath(){
    NSString* dir=[NSBundle.mainBundle.resourcePath
        stringByAppendingPathComponent:@"Catalogue"];
    return dir.fileSystemRepresentation;
}
struct Profile {
    uint32_t version=bankVersion,id=0,parts=0;
    Recipe recipe;
    Bounds box;
    F integral;
    float maxError,maxRadius,projectedArea,twigThreshold,crownError,isolation,thinWidth;
    float correction[Template::fits],error[cells];
    void capture(const Template& t,int k){
        id=k;recipe=crossRecipe(k);parts=uint(t.organs.size());
        box=t.tree[0].box;integral=t.integral;
        maxError=t.maxError;maxRadius=t.maxRadius;projectedArea=t.projectedArea;
        twigThreshold=t.twigThreshold;crownError=t.crownError;isolation=t.isolation;thinWidth=t.thinWidth;
        std::copy_n(t.correction,Template::fits,correction);
        for(int i=0;i<cells;i++)error[i]=t.tree[i].tile.w;
    }
    bool restore(Template& t)const{
        if(parts!=t.organs.size()||simd_length_squared(t.tree[0].box.c-box.c)>1e-9f||
           fabsf(t.tree[0].box.radius-box.radius)>1e-5f)return false;
        t.integral=integral;t.maxError=maxError;t.maxRadius=maxRadius;t.projectedArea=projectedArea;
        t.twigThreshold=twigThreshold;t.crownError=crownError;t.isolation=isolation;t.thinWidth=thinWidth;
        std::copy_n(correction,Template::fits,t.correction);
        for(int i=0;i<cells;i++)t.tree[i].tile.w=error[i];
        return true;
    }
};
inline size_t textureBytes(int first,int end){
    size_t bytes=0;
    for(int level=first;level<end;level++)bytes+=directions*5*(crownSize>>level)*(crownSize>>level);
    return bytes;
}
// One 16 x 16 bitset per base mip. Each bit represents one of the
// measured headings. A zero must rule out BOTH trilinear levels.
// Derive support from decoded alpha, independent of relief or lighting.
// Follow the bitsets with four byte-sized insets per mip and direction.
// They bound the filtered silhouette at both trilinear levels. Matching
// layout in TreeLab.metal, held in the existing coverage allocation.
constexpr int gridWords=16*16*(lastMip+1);
constexpr int coverageWords=gridWords+directions*(lastMip+1);
inline void buildCoverage(const std::vector<uint8_t>& data,uint32_t* out,bool full){
    static_assert(directions==21 && headingCount==10 && crownSize==256 && pageMip==2 && lastMip==6);
    std::fill_n(out,gridWords,0u);
    auto* bounds=out+gridWords;
    std::fill_n(bounds,coverageWords-gridWords,~0u);
    size_t tail=0,top=textureBytes(pageMip,lastMip+1);
    for(int level=full?0:pageMip;level<=lastMip;level++){
        const int w=crownSize>>level;
        auto& offset=level<pageMip?top:tail;
        uint32_t grid[256]={},rows[256]={},cols[256]={};
        // The support of texel x in texel coordinates is [x-.5,x+1.5].
        // Pad by another 1/16 texel for filtering precision. Include the
        // edge bins when a coarser level clamps its finer neighbour inward.
        auto lo=[w](int x){return x<=1?0:((2*x-1)*8-1)/w;};
        auto hi=[w](int x){return x>=w-2?15:((2*x+3)*8+1)/w;};
        for(int y=0;y<w;y++)for(int x=0;x<w;x++){
            uint32_t hits=0;
            for(int a=0;a<directions;a++){
                if(data[offset+4*((a*w+y)*w+x)+3])hits|=1u<<a;
            }
            if(!hits)continue;
            rows[y]|=hits;cols[x]|=hits;
            for(int j=lo(y);j<=hi(y);j++)for(int i=lo(x);i<=hi(x);i++)
                grid[j*16+i]|=hits;
        }
        for(int n=0;n<256;n++){
            out[level*256+n]|=grid[n];
            if(level)out[(level-1)*256+n]|=grid[n];
        }
        // The first two texels can receive a clamped lookup on either
        // edge. Otherwise leave a bilinear half-texel and a 1/16 guard,
        // rounding down in units of 1/256th of the source width.
        auto inset=[w](int i){return i<=1?0u:uint32_t((16*i-9)*16/w);};
        for(int a=0;a<directions;++a){
            uint32_t bit=1u<<a;
            int x=0,y=0,r=0,b=0;
            while(x<w&&!(cols[x]&bit))++x;
            if(x==w)continue;
            while(!(cols[w-1-r]&bit))++r;
            while(!(rows[y]&bit))++y;
            while(!(rows[w-1-b]&bit))++b;
            auto merge=[&](uint32_t& packed){
                auto byte=[&](int i,int shift){
                    return std::min(inset(i),(packed>>shift)&255u)<<shift;
                };
                packed=byte(x,0)|byte(y,8)|byte(r,16)|byte(b,24);
            };
            merge(bounds[level*directions+a]);
            if(level)merge(bounds[(level-1)*directions+a]);
        }
        offset+=5*w*w*directions;
    }
}
// Store the small mip tail separately. Starting a flight never needs to
// inflate the large levels, and no geometry is written to disk.
struct Catalogue {
    std::string dir=bankPath();
    std::array<Profile,formCount> info{};
    std::string path(int k)const{return dir+"/form-"+std::to_string(k)+".bin";}
    bool read(int k,std::vector<uint8_t>* bytes=nullptr,bool full=false){
        FILE* file=fopen(path(k).c_str(),"rb");if(!file)return false;
        Profile temp{};auto& p=full?temp:info[k];uint32_t length=0;
        auto recipe=crossRecipe(k);
        static_assert(sizeof(Recipe)==2*sizeof(int)+16*sizeof(float),"Update recipe cache schema");
        bool ok=fread(&p,sizeof(p),1,file)==1&&p.version==bankVersion&&p.id==uint(k)&&
            !memcmp(&p.recipe,&recipe,sizeof recipe)&&fread(&length,4,1,file)==1&&length>0&&length<12000000;
        size_t tail=textureBytes(pageMip,lastMip+1),top=textureBytes(0,pageMip);
        if(ok&&bytes){
            bytes->resize(tail+(full?top:0));
            ok=fread(bytes->data(),1,tail,file)==tail;
            if(ok&&full){
                std::vector<uint8_t> packed(length);
                ok=fread(packed.data(),1,length,file)==length&&
                    compression_decode_buffer(bytes->data()+tail,top,packed.data(),length,nullptr,COMPRESSION_LZ4)==top;
            }
        }
        if(ok)ok=!fseek(file,0,SEEK_END)&&size_t(ftell(file))==sizeof(p)+4+tail+length;
        fclose(file);return ok;
    }
    bool ready(){
        for(int i=0;i<formCount;i++)if(!read(i))return false;
        return true;
    }
};
}
