#pragma once
// Included inside reach. © OpenStreetMap contributors, ODbL 1.0.
// Only roadside footways omitted from the rural layer are held here.
struct WalkLink {
    int16_t ax,ay,bx,by;  // 2 cm relative to the page, including its apron
    uint8_t half,flags;   // cm, use + finish + crossing treatment
    int8_t start,end;     // signed half-angle tangents in hundredths
    uint16_t seed,run;    // common finish and distance along the mapped way
    int use()const{return flags&3;}
    int surface()const{return (flags>>2)&3;}
    bool zebra()const{return use()==2&&(flags&16);}
};
static_assert(sizeof(WalkLink)==16);
struct WalkRange {
    const uint8_t* records=nullptr;
    unsigned n=0;
    WalkLink operator[](unsigned i)const{
        WalkLink r;std::memcpy(&r,records+i*sizeof(r),sizeof(r));return r;
    }
    // Index only a three-metre verge on either side. A shrub may be
    // rooted off the path while its lower branches cover the whole tread.
    struct Link{uint32_t next,id;};
    std::vector<uint32_t> bins;
    std::vector<Link> links;
    static int bin(int x){return std::clamp(x/1000,0,29);}
    void prepare(){
        if(!n)return;
        bins.resize(900,0);
        links.reserve(n*3);
        for(unsigned i=0;i<n;++i){
            auto r=(*this)[i];
            int left=bin(std::min(r.ax,r.bx)-170),right=bin(std::max(r.ax,r.bx)+170);
            int low=bin(std::min(r.ay,r.by)-170),high=bin(std::max(r.ay,r.by)+170);
            for(int y=low;y<=high;y++)for(int x=left;x<=right;x++){
                auto& head=bins[y*30+x];links.push_back({head,i});head=uint32_t(links.size());
            }
        }
    }
    bool near(float x,float y,float radius)const{
        if(bins.empty()||x<0||x>=600||y<0||y>=600)return false;
        x*=50.f;y*=50.f;
        for(unsigned k=bins[bin(int(y))*30+bin(int(x))];k;k=links[k-1].next){
            auto p=(*this)[links[k-1].id];
            float u=p.bx-p.ax,v=p.by-p.ay,a=x-p.ax,b=y-p.ay;
            float t=std::clamp((u*a+v*b)/std::max(1.f,u*u+v*v),0.f,1.f);
            float dx=a-t*u,dy=b-t*v,w=p.half*.5f+radius*50.f;
            if(dx*dx+dy*dy<w*w)return true;
        }
        return false;
    }
};
struct Pavements {
    xc::Mapping map;
    static constexpr uint32_t count=columns*rows+1;
    uint32_t offset(uint32_t i)const{
        uint32_t n;std::memcpy(&n,map.data()+16+4*i,4);return n;
    }
    bool load(const std::string& root){
        const auto path=root+"/Houses/Pavements.bin";
#ifdef OPEN_SKY_ATLAS_PREVIEW
        if(access(path.c_str(),F_OK))return true;
#endif
        constexpr size_t first=16+4*count;
        if(!map.load(path,first,first+sizeof(WalkLink)*12000000ull))return false;
        if(std::memcmp(map.data(),"OSPAVE01",8))return false;
        uint32_t n,m;std::memcpy(&n,map.data()+8,4);std::memcpy(&m,map.data()+12,4);
        if(!n||m!=count||map.size()!=first+sizeof(WalkLink)*size_t(n)||offset(0)||offset(count-1)!=n)return false;
        for(uint32_t i=1;i<count;++i)if(offset(i)-offset(i-1)>8192||offset(i)>n)return false;
        std::fprintf(stderr,"Open Sky Atlas: %u mapped pavement and crossing records\n",n);
        return true;
    }
    WalkRange select(unsigned id)const{
        if(!map.data()||id>=count-1)return {};
        uint32_t k=offset(id);
        WalkRange range;
        range.records=map.data()+16+4*count+k*sizeof(WalkLink);range.n=offset(id+1)-k;
        return range;
    }
};
