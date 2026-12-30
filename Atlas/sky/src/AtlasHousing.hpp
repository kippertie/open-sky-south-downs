#pragma once
// Inside reach. Keep one authoritative plan for shadows, gardens,
// collisions and both drawing distances. Never mix the old and new plans
// according to how far the aircraft happens to be from a given cell.
inline bool Region::loadHomes(const std::string& root){
    auto dir=root+"/Houses/";
    std::ifstream f(dir+"Index.bin",std::ios::binary);
#ifdef OPEN_SKY_ATLAS_PREVIEW
    if(!f)return true;
#endif
    char magic[8];uint32_t count,total;
    if(!f.read(magic,8)||std::memcmp(magic,"OSROOF01",8)||
       !f.read((char*)&count,4)||!f.read((char*)&total,4)||
       count>1968||total>60000000)return false;
#ifndef OPEN_SKY_ATLAS_PREVIEW
    if(count!=1968)return false;
#endif
    size_t got=0,seen=0;
    using Survey=ridge::Survey;
    for(uint32_t k=0;k<count;++k){
        int32_t x,y;
        if(!f.read((char*)&x,4)||!f.read((char*)&y,4)||x<64000||x>700000||
           y< -4200||y>1015800||(x-64000)%12000||(y+4200)%12000)return false;
        auto p=std::make_unique<xc::Mapping>();
        constexpr size_t hdr=16+400*4;
        auto object=dir+std::to_string(x)+"_"+std::to_string(y)+".roof";
        if(!p->load(object,hdr,hdr+400*20*20000))return false;
        auto data=p->data();
        auto word=[&](size_t pos){uint32_t v;std::memcpy(&v,data+pos,4);return v;};
        if(std::memcmp(data,"OSHOME01",8)||int32_t(word(8))!=x||int32_t(word(12))!=y)return false;
        auto paint=std::make_unique<xc::Mapping>();
        auto tint=object.substr(0,object.size()-5)+".tint";
        const uint8_t *src=nullptr,*mark=nullptr;
#ifdef OPEN_SKY_ATLAS_PREVIEW
        if(std::ifstream(tint,std::ios::binary).good())
#endif
        {
            if(!paint->load(tint,Survey::header,Survey::header+Survey::bytes*((p->size()-hdr)/20)))return false;
            src=paint->data();
            if(!Survey::check(src,paint->size(),x,y,(p->size()-hdr)/20))return false;
            mark=src+Survey::header;
        }
        auto beds=std::make_unique<xc::Mapping>();
        auto green=object.substr(0,object.size()-5)+".beds";
        const uint8_t *grass=nullptr;
        size_t surfaceAt=hdr;
#ifdef OPEN_SKY_ATLAS_PREVIEW
        if(std::ifstream(green,std::ios::binary).good())
#endif
        {
            if(!beds->load(green,hdr,hdr+400*(texels+256)))return false;
            grass=beds->data();
            if(std::memcmp(grass,"OSBED001",8)||std::memcmp(grass+8,data+8,8))return false;
        }
        size_t off=hdr;
        for(int n=0;n<400;++n){
            size_t bytes=word(16+n*4);
            if(bytes>20*20000||bytes%20||bytes>p->size()-off)return false;
            uint32_t plane=0;
            if(grass){
                std::memcpy(&plane,grass+16+4*n,4);
                if(plane>texels+256||plane>beds->size()-surfaceAt)return false;
            }
            uint16_t countNotes=src?Survey::group(src,n):0;
            if(countNotes&&!Survey::valid(mark,countNotes,bytes/20))return false;
            int i=(x-502000-west)/600+n%20,j=(y-108000-south)/600+n/20;
            if(valid(i,j)){
                auto& e=table[j*columns+i];
                if(!e.block||e.homes.data)return false;
                e.homes={data+off,uint32_t(bytes)};
                if(countNotes){e.surveyed=countNotes;e.notes=mark;}
                if(plane)e.beds={grass+surfaceAt,plane};
            }else{
#ifndef OPEN_SKY_ATLAS_PREVIEW
                return false;
#endif
            }
            got+=bytes/20;off+=bytes;surfaceAt+=plane;
            if(mark){mark+=countNotes*Survey::bytes;seen+=countNotes;}
        }
        if(off!=p->size())return false;
        homes.push_back(std::move(p));
        if(src)homes.push_back(std::move(paint));
        if(grass){
            if(surfaceAt!=beds->size())return false;
            homes.push_back(std::move(beds));
        }
    }
    if(got!=total||f.peek()!=std::char_traits<char>::eof())return false;
    std::fprintf(stderr,"Open Sky Atlas: %zu fitted roof plans over %u blocks, %zu with mapped finishes\n",got,count,seen);
    return true;
}
inline bool Page::houses(const Entry& e){
    plots=core?nullptr:e.plots;
    dwelling=core?nullptr:e.homes.data;
    notes=dwelling?e.notes:nullptr;
    surveyed=dwelling?e.surveyed:0;
    groundUse.clear();
    if(e.beds.data&&!core){
        groundUse.resize(texels);
        uLongf n=texels;
        if(uncompress(groundUse.data(),&n,e.beds.data,e.beds.size)!=Z_OK||n!=texels)return false;
    }
    if(!dwelling)return true;
    size_t count=e.homes.size/20;
    source.resize(planOffset+11*count);
    for(size_t i=0;i<count;i++){
        auto rec=dwelling+i*20;
        uint16_t v[5];std::memcpy(v,rec,10);
        if(v[0]>=60000||v[1]>=60000||std::abs(int(int16_t(v[2])))>31416||
           v[3]<170||v[3]>20900||v[4]<170||v[4]>9800||rec[10]>8||
           !(rec[11]&1)||rec[14]>6||rec[15]>6||(rec[16]&7)>6||rec[19]>18)return false;
        if((rec[16]&7)==6&&((rec[10]!=0&&rec[10]!=7)||(rec[11]&10)!=10||!rec[13]))return false;
        // A working building can carry up to three measured adjacent
        // ridges in the two high bits. A level deck has one surface.
        if(int runs=rec[16]>>6;runs){
            if(!(rec[11]&8)||(rec[10]!=1&&rec[10]!=2&&rec[10]!=8&&rec[19]!=15))return false;
            if(runs>1&&!rec[13])return false;
        }
        std::memcpy(source.data()+planOffset+11*i,rec,11);
    }
    return true;
}

inline bool Region::loadPlots(const std::string& root){
    auto file=root+"/Houses/Plots.bin";
#ifdef OPEN_SKY_ATLAS_PREVIEW
    if(!std::ifstream(file,std::ios::binary))return true;
#endif
    if(!grounds.load(file,24,192u<<20))return false;
    auto data=grounds.data();
    auto word=[&](size_t n){uint32_t a;std::memcpy(&a,data+n,4);return a;};
    uint32_t n=word(8),count=word(12);
    size_t start=24+20ull*n;
    if(std::memcmp(data,"OSLOT002",8)||n>table.size()||word(20)||
       start+8ull*count!=grounds.size()||
       word(16)!=crc32(0,data+24,uInt(grounds.size()-24)))return false;
    plotPages.resize(n);
    uint32_t previous=0;
    size_t offset=0;
    for(uint32_t i=0;i<n;++i){
        size_t pos=24+i*20;
        uint32_t id=word(pos);
        if(id>=table.size()||(i&&id<=previous))return false;
        previous=id;
        auto& page=plotPages[i];
        auto lo=word(pos+4),hi=word(pos+8);
        page.drives=lo&65535;page.doors=lo>>16;
        page.gates=hi&65535;page.trees=hi>>16;
        auto a=word(pos+12),b=word(pos+16);
        page.stones=a&65535;page.walls=a>>16;
        page.kiosks=b&65535;page.boxes=b>>16;
        if(!page.total()||page.total()>16384||offset+page.total()>count)return false;
        page.data=data+start+8*offset;
        int k=0;
        int kind=0;
        for(int length:{page.drives,page.doors,page.gates,page.trees,page.stones,page.walls,page.kiosks,page.boxes}){
            uint16_t last=0;
            for(int j=0;j<length;++j,++k){
                auto p=page[k];
                if(p.x>=6600||p.y>=6600||p.x<last||p.angle>=18000||
                   (k<page.drives&&(p.length<3||p.length>80||(p.surface&63)<15||(p.surface&63)>60)))return false;
                if((kind==4&&(p.length<41||p.length>163))||
                   (kind==5&&(p.length<4||p.length>54))||
                   (kind==6&&(p.length!=2&&p.length!=6&&p.length!=8))||
                   (kind==7&&(p.length<1||p.length>2)))return false;
                last=p.x;
            }
            ++kind;
        }
        offset+=page.total();
        auto& e=table[id];
#ifndef OPEN_SKY_ATLAS_PREVIEW
        if(!e.block)return false;
#endif
        if(e.block)e.plots=&page;
    }
    std::fprintf(stderr,"Open Sky Atlas: %zu garden and village records including shared edges across %u cells\n",offset,n);
    return offset==count;
}
