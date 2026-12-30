#pragma once
// Inside reach. Keep unchanging mapped directories. No full-resolution
// payload is inflated on initialisation or by a remote weather query.
inline bool Region::loadRidges(const std::string& root){
    auto dir=root+"/Ridges/";
    std::ifstream f(dir+"Index.bin",std::ios::binary);
#if defined(OPEN_SKY_ATLAS_PREVIEW)
    if(!f)return true;
#endif
    char magic[8];uint32_t count,pages;
    if(!f.read(magic,8)||std::memcmp(magic,"OSHILL01",8)||
       !f.read((char*)&count,4)||!f.read((char*)&pages,4)||count>1968||pages>count*400)return false;
    uint32_t got=0;
    for(unsigned k=0;k<count;++k){
        int32_t x,y;
        if(!f.read((char*)&x,4)||!f.read((char*)&y,4)||
           x<64000||x>700000||y< -4200||y>1015800||
           (x-64000)%12000||(y+4200)%12000)return false;
        auto file=std::make_unique<xc::Mapping>();
        constexpr size_t hdr=16+400*4;
        auto object=dir+std::to_string(x)+"_"+std::to_string(y)+".fine";
        if(!file->load(object,hdr,hdr+400*(sizeof(Native)+2048)))return false;
        const auto* p=file->data();
        auto word=[&](size_t pos){uint32_t v;std::memcpy(&v,p+pos,4);return v;};
        if((std::memcmp(p,"OSNATV01",8)&&std::memcmp(p,"OSNATV02",8))||
           int32_t(word(8))!=x||int32_t(word(12))!=y)return false;
        size_t off=hdr;
        for(int n=0;n<400;n++){
            uint32_t bytes=word(16+n*4);
            if(!bytes)continue;
            int i=(x-502000-west)/600+n%20,j=(y-108000-south)/600+n/20;
            if(bytes>sizeof(Native)+2048||bytes>file->size()-off)return false;
            if(valid(i,j)){
                auto& e=table[j*columns+i];
                if(!e.block||e.native.data)return false;
                e.native={p+off,bytes};
            }else{
#ifndef OPEN_SKY_ATLAS_PREVIEW
                return false;
#endif
            }
            off+=bytes;++got;
        }
        if(off!=file->size())return false;
        ridges.push_back(std::move(file));
    }
    if(got!=pages||f.peek()!=std::char_traits<char>::eof())return false;
    std::fprintf(stderr,"Open Sky Atlas: %u native relief pages in %u blocks\n",got,count);
    return true;
}
inline bool Page::loadRidge(const Region& region){
    const auto& record=region.table[id].native;
    if(!record.data||core)return true;
    auto q=std::make_shared<Native>();
    static_assert(sizeof(Native)==reliefcodec::original);
    if(!reliefcodec::decode(q.get(),sizeof(Native),record.data,record.size))return false;
    for(int j=0;j<Native::side;++j){
        auto row=q->grid+j*Native::side;
        for(int i=1;i<Native::side;++i)row[i]+=row[i-1];
        for(int i=0;i<Native::side;++i)if(row[i]>63000)return false;
    }
    int i=id%columns,j=id/columns;
    auto known=[&](int a,int b){return valid(a,b)&&region.table[b*columns+a].native.data;};
    links=known(i-1,j)|(known(i+1,j)<<1)|(known(i,j-1)<<2)|(known(i,j+1)<<3);
    links|=(known(i-1,j-1)<<4)|(known(i+1,j-1)<<5)|(known(i-1,j+1)<<6)|(known(i+1,j+1)<<7);
    q->refine(source.data()+3*texels);
    native=std::move(q);
    return true;
}
