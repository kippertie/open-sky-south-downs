#pragma once
// Included in reach. One directory owns the street, footway and ecology
// streams of a 600 m page. Empty over the original hand-finished ridge.
inline bool Region::loadEnvirons(const std::string& root){
    auto dir=root+"/Environs/";
    std::ifstream f(dir+"Index.bin",std::ios::binary);
#ifdef OPEN_SKY_ATLAS_PREVIEW
    if(!f)return true;
#endif
    char magic[8];uint32_t count,expected;
    if(!f.read(magic,8)||std::memcmp(magic,"OSNEAR01",8)||
       !f.read((char*)&count,4)||!f.read((char*)&expected,4)||count>1968||expected>400*count)return false;
#ifndef OPEN_SKY_ATLAS_PREVIEW
    if(count!=1968||expected!=786600)return false;
#endif
    size_t pages=0;
    std::array<bool,54*85> visited{};
    for(uint32_t n=0;n<count;++n){
        int32_t x,y;
        if(!f.read((char*)&x,4)||!f.read((char*)&y,4)||x<64000||x>700000||
           y<-4200||y>1003800||(x-64000)%12000||(y+4200)%12000)return false;
        auto& taken=visited[(x-64000)/12000+(y+4200)/12000*54];
        if(taken)return false;
        taken=true;
        auto file=std::make_unique<xc::Mapping>();
        constexpr size_t hdr=16+400*16;
        if(!file->load(dir+std::to_string(x)+"_"+std::to_string(y)+".site",hdr,256u<<20))return false;
        auto data=file->data();
        auto word=[&](size_t pos){uint32_t v;std::memcpy(&v,data+pos,4);return v;};
        if(std::memcmp(data,"OSNEAR01",8)||int32_t(word(8))!=x||int32_t(word(12))!=y)return false;
        size_t pos=hdr;
        for(int k=0;k<400;++k){
            int i=(x-502000-west)/600+k%20,j=(y-108000-south)/600+k/20;
            int a=x+k%20*600,b=y+k/20*600;
            bool ridge=a>=502000&&a<526000&&b>=108000&&b<117000;
            size_t at=16+16*k;
            uint32_t tier=word(at),road=word(at+4),feet=word(at+8),wild=word(at+12);
            if(!tier){
                if(!ridge||road||feet||wild)return false;
                continue;
            }
            if(ridge||tier>3||road>512u*1024||feet>14u*1024||feet%14||
               wild<4||wild>400u*1024||size_t(road)+feet+wild>file->size()-pos)return false;
            if(valid(i,j)){
                auto& e=table[j*columns+i];
                if(!e.block)return false;
                e.tier=uint8_t(tier);
                e.streets={road?data+pos:nullptr,road};
                e.footways={feet?data+pos+road:nullptr,feet};
                e.wild={data+pos+road+feet,wild};
            }else{
#ifndef OPEN_SKY_ATLAS_PREVIEW
                return false;
#endif
            }
            ++pages;pos+=road+feet+wild;
        }
        if(pos!=file->size())return false;
        environs.push_back(std::move(file));
    }
    if(pages!=expected||f.peek()!=std::char_traits<char>::eof())return false;
    std::fprintf(stderr,"Open Sky Atlas: %zu street and rural surveys over %u blocks\n",pages,count);
    return true;
}
