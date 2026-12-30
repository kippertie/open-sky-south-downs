#pragma once
// Inside reach. The close-range streams share 600 m ownership with the
// compressed survey. Only the directory is inspected at start-up.
inline bool Region::loadDetail(const std::string& root){
    std::string path=root+"/XC/Detail/";
    auto& tiers=local[0];
    constexpr unsigned oldWidth=(xc::east-xc::west)/600,oldHeight=(xc::north-xc::south)/600;
    constexpr size_t area=oldWidth*oldHeight;
    auto moved=[](size_t k){
        return (k/oldWidth+(xc::south-south)/600)*columns+(k%oldWidth)+(xc::west-west)/600;
    };
    if(!tiers.load(path+"Priority.bin",area))return false;
    size_t count=0;
    for(size_t j=0;j<area;j++){
        size_t i=moved(j);
        auto k=tiers.data()[j];
        if(!k)continue;
        int x=west+int(i%columns)*600,y=south+int(i/columns)*600;
        if(k>3||!table[i].block||(x>=0&&y>=0&&x<24000&&y<9000))return false;
        table[i].tier=k;++count;
    }
    auto link=[&](int slot,const char* filename,LocalBytes Entry::* field,bool complete=false){
        auto& m=local[slot];if(!m.load(path+filename,16,1ULL<<31))return false;
        const auto* data=m.data();
        auto u=[&](size_t n){uint32_t v;std::memcpy(&v,data+n,4);return v;};
        size_t n=u(12);
        if(std::memcmp(data,"OSXCLD01",8)||u(8)!=area||!n||n>count||
           (complete&&n!=count)||16+n*8>m.size())return false;
        size_t pos=16+n*8;
        for(size_t i=0;i<n;i++){
            uint32_t id=u(16+8*i),len=u(20+8*i);
            if(id>=area||!table[moved(id)].tier||!len||len>(4u<<20)||len>m.size()-pos||
               (i&&id<=u(8+8*i)))return false;
            table[moved(id)].*field={data+pos,len};pos+=len;
        }
        return pos==m.size();
    };
    if(count!=49371||!link(1,"Streets.bin",&Entry::streets)||
       !link(2,"Footways.bin",&Entry::footways)||!link(3,"Wild.bin",&Entry::wild,true))return false;
    std::fprintf(stderr,"Lasham XC: %zu detailed pages along frequent flights\n",count);
    return true;
}
