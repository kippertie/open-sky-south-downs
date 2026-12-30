#pragma once
// Inside xc. These are independent, surveyed models with two additional
// ranges for small detail. Static meshes are limited to prominent sites.
// Masks also cover adjacent pages touched by the same piece of masonry.
namespace places {
enum Usage : unsigned { Roof=1, Vegetation=2, Solid=4, Vertical=8, Deck=16, SeaCut=32, Parish=64 };
struct Form {
    float x,y,c,s,l,w,low,high;
    uint32_t flags;
    bool covers(float X,float Y,unsigned role,float grow=0)const{
        if(!(flags&role))return false;
        float u=X-x,v=Y-y;
        return std::abs(u*c+v*s)<=l+grow&&std::abs(v*c-u*s)<=w+grow;
    }
};
struct Point {
    int16_t x,y;
    uint16_t z;
    int16_t u,v;
    uint8_t red,green,blue,tile;
};
struct Span {
    uint32_t id,first,fixed,local,close,begin,count;
};
static_assert(sizeof(Form)==36&&sizeof(Point)==14&&sizeof(Span)==28);
constexpr int columns=1080,rows=1700;
struct Cell {
    const Form* form=nullptr;
    const Point* p=nullptr;
    const Span* span=nullptr;
    static int id(double x,double y){
        int u=int(std::floor((x+438000.)/600.)),v=int(std::floor((y+112200.)/600.));
        return u>=0&&u<columns&&v>=0&&v<rows?u+v*columns:-1;
    }
    bool contains(unsigned role)const{
        if(!span)return false;
        for(unsigned k=0;k<span->count;++k)if(form[k].flags&role)return true;
        return false;
    }
    bool aligned(float x,float y,float u,float v,float edge)const{
        if(!span)return false;
        for(unsigned k=0;k<span->count;++k){
            auto& r=form[k];
            float a=r.c*u+r.s*v;
            if(a*a>.61f*(u*u+v*v)&&r.covers(x,y,Deck,edge))return true;
        }
        return false;
    }
    bool covers(float x,float y,unsigned flags=Roof,float edge=0)const{
        if(!span)return false;
        for(unsigned k=0;k<span->count;++k)
            if(form[k].covers(x,y,flags,edge))return true;
        return false;
    }
};
class Atlas {
    Mapping data;
    const Span* table=nullptr;
    const Form* form=nullptr;
    const Point* points=nullptr;
    uint32_t count=0;
    Cell page(const Span& e)const{return {form+e.begin,points+e.first,&e};}
public:
    bool load(const std::string& path){
#ifdef OPEN_SKY_ATLAS_PREVIEW
        if(::access(path.c_str(),F_OK)!=0)return true;
#endif
        if(!data.load(path,24,24ull<<30))return false;
        auto s=data.data();
        if(std::memcmp(s,"OSPLCE01",8))return false;
        uint32_t a[4];std::memcpy(a,s+8,16);
        count=a[0];
        if(count>columns*rows||a[3]!=sizeof(Point)||data.size()!=24+sizeof(Span)*count+
           sizeof(Form)*a[1]+sizeof(Point)*a[2])return false;
        table=reinterpret_cast<const Span*>(s+24);
        form=reinterpret_cast<const Form*>(table+count);
        points=reinterpret_cast<const Point*>(form+a[1]);
        size_t n=0,m=0,base=0;
        for(size_t k=0;k<count;k++){
            const Span& e=table[k];
            if(e.id>=columns*rows||(k&&table[k-1].id>=e.id)||n!=e.first||m!=e.begin||
               e.fixed%3||e.local%3||e.close%3||e.count>100000)return false;
            m+=e.count;n+=size_t(e.fixed)+e.local+e.close;base+=e.fixed;
        }
        if(n!=a[2]||m!=a[1]||base>25000000)return false;
        for(size_t k=0;k<m;++k){
            auto& r=form[k];
            if(!(r.flags<=127&&r.l>0&&r.l<600&&r.w>0&&r.w<600&&r.low<r.high&&
                 r.low> -400&&r.high<2200&&std::abs(r.c*r.c+r.s*r.s-1)<.001&&
                 std::abs(r.x)<600000&&std::abs(r.y)<1200000))return false;
        }
        std::fprintf(stderr,"Open Sky Atlas: %zu model triangles, %zu persistent, %zu contacts and masks\n",n/3,base/3,m);
        return true;
    }
    Cell find(double x,double y)const{
        int k=Cell::id(x,y);if(!count||k<0)return {};
        auto p=std::lower_bound(table,table+count,unsigned(k),[](const Span& a,unsigned b){return a.id<b;});
        return p<table+count&&int(p->id)==k?page(*p):Cell{};
    }
    template<class Fn> void landmarks(Fn draw)const{
        for(size_t k=0;k<count;k++)if(table[k].fixed)draw(page(table[k]));
    }
};
}
