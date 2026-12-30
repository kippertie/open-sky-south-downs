#pragma once
// Included inside reach. A footpath whose front door and kerb fall in
// different 600 m squares is clipped by each square's own ground mesh.
// Both records describe the identical uncut strip in local coordinates.
struct DoorPath {
    uint32_t page,seed;
    float x,y,u,v,half,length,skew;
};
static_assert(sizeof(DoorPath)==36);
struct Access {
    std::vector<DoorPath> all;
    bool load(const std::string& root){
        all.clear();
        std::ifstream f(root+"/Houses/Access.bin",std::ios::binary);
#ifdef OPEN_SKY_ATLAS_PREVIEW
        if(!f)return true;
#endif
        char sig[8];uint32_t n,pairs;
        if(!f.read(sig,8)||memcmp(sig,"OSWALK01",8)||!f.read((char*)&n,4)||!f.read((char*)&pairs,4)||
           !n||n>3600000||pairs>n||2*pairs!=n)return false;
        all.resize(n);
        if(!f.read((char*)all.data(),n*sizeof(DoorPath))||f.peek()!=std::char_traits<char>::eof())return false;
        uint32_t last=0;
        for(const auto& r:all){
            if(r.page<last||r.page>=columns*rows||!valid(r.page%columns,r.page/columns)||
               !(r.x>=-24&&r.y>=-24&&r.x<=624&&r.y<=624&&
                 r.half>=.31f&&r.half<=.75f&&r.length>=1.f&&r.length<=21.f&&
                 std::abs(r.skew)<1.36f&&std::abs(r.u*r.u+r.v*r.v-1.f)<.001f))return false;
            last=r.page;
        }
        std::fprintf(stderr,"Open Sky Atlas: %u matched front paths across scenery boundaries\n",pairs);
        return true;
    }
    void select(int id,std::vector<DoorPath>& paths)const{
        paths.clear();
        auto p=std::lower_bound(all.begin(),all.end(),uint32_t(id),[](const auto& r,uint32_t k){return r.page<k;});
        for(;p!=all.end()&&p->page==uint32_t(id);++p)paths.push_back(*p);
    }
};
