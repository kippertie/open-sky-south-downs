#pragma once
// Included inside ridge::Map. Addresses of drive approaches stay keyed to
// the original plans, even if one survey outline now describes a pair.
std::vector<XY> streetCentres;
bool refit(const std::string& root){
    streetCentres.reserve(houses.size());
    for(auto& h:houses)streetCentres.push_back(h.p);
    std::ifstream f(root+"/Houses/Downs.bin",std::ios::binary);
#ifdef OPEN_SKY_ATLAS_PREVIEW
    if(!f)return true;
#endif
    char magic[8];uint32_t count,total;
    if(!f.read(magic,8)||std::string(magic,8)!="OSRIDG02"||
       !f.read(reinterpret_cast<char*>(&count),4)||count!=houses.size()||
       !f.read(reinterpret_cast<char*>(&total),4)||total>50000||total<10000)return false;
    std::vector<House> resolved;resolved.reserve(count+total);
    uint32_t next=0;
    std::ifstream tint(root+"/Houses/Downs.tint",std::ios::binary|std::ios::ate);
    std::vector<uint8_t> details;
    uint16_t cursor=0,entries=0;
    Survey note{};
#ifdef OPEN_SKY_ATLAS_PREVIEW
    if(tint)
#endif
    {
        if(!tint||tint.tellg()<std::streamoff(Survey::header)||
           tint.tellg()>std::streamoff(Survey::header+Survey::bytes*total))return false;
        details.resize(size_t(tint.tellg()));
        auto p=details.data();
        if(!tint.seekg(0).read((char*)p,details.size())||
           !Survey::check(p,details.size(),502000,108000,total))return false;
        entries=Survey::group(p,0);
        if(details.size()!=Survey::header+Survey::bytes*entries||
           !Survey::valid(p+Survey::header,entries,total))return false;
        if(entries)note=Survey::get(p+Survey::header);
    }
    for(uint32_t n=0;n<total;n++){
        uint8_t record[35];uint32_t slot;float data[5];
        if(!f.read(reinterpret_cast<char*>(record),sizeof record))return false;
        std::memcpy(&slot,record,4);std::memcpy(data,record+4,20);
        if(slot>=count||slot+1<next)return false;
        while(next<slot)resolved.push_back(houses[next++]);
        next=slot+1;
        auto p=XY{data[0],data[1]};
        auto q=record+24;
        if(!(p.x>=0&&p.x<24000&&p.y>=0&&p.y<9000&&std::abs(data[2])<3.142f&&
             data[3]>=1.7f&&data[3]<211&&data[4]>=1.7f&&data[4]<=100&&
             (houses[slot].p-p).length()<=124.f)||!(q[0]&1)||q[3]>6||q[4]>6||q[5]>6||q[9]>8)return false;
        if(q[5]==6&&((q[9]!=0&&q[9]!=7)||(q[0]&10)!=10||!q[2]))return false;
        House h{p,{std::cos(data[2]),std::sin(data[2])},data[3],data[4],int(q[9]),(q[5]<<3)|std::min(7,int(q[10]))};
        h.fit=q[0];h.plate=q[1];h.crown=q[2];h.facing=q[3];h.covering=q[4];
        h.family=uint16_t(q[6])+(uint16_t(q[7])<<8);h.fabric=q[8];
        if(cursor<entries&&note.slot==n){
            h.survey=note;
            if(++cursor<entries)note=Survey::get(details.data()+Survey::header+Survey::bytes*cursor);
        }
        h.applyAccommodation();
        resolved.push_back(h);
    }
    if(f.peek()!=std::char_traits<char>::eof())return false;
    while(next<count)resolved.push_back(houses[next++]);
    houses.swap(resolved);return true;
}
