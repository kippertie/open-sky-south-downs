#pragma once
#include <cstdint>
#include <cstring>
#include <type_traits>

// Only physical characteristics are retained. Indices are local to the
// 600 m dwelling page and never external object identifiers.
namespace ridge {
struct Survey {
    uint16_t slot=0;
    uint8_t flags=0,evidence=0,wall[3]{},roof[3]{};
    int8_t a=0,b=0; // decimetres in the plan's current axes
    uint8_t l=0,w=0,angle=0,street=0;
    // Coarse service-bay mask stored only for working buildings.
    // Never coexists with a shopfront or a dwelling's solar array.
    uint16_t units()const{return flags==64?uint16_t(l)|(uint16_t(w)<<8):0;}
    void reverseUnits(){
        uint16_t q=units();
        if(!q)return;
        uint16_t dst=0;
        for(int i=0;i<16;i++,q>>=1)dst=(dst<<1)|(q&1);
        l=uint8_t(dst);w=uint8_t(dst>>8);
    }
    // A lodge has its own mutually exclusive record. Two bits describe
    // a clear entrance side. A four-bit mask prevents doors in shared walls.
    int accommodation()const{return flags==128?int(angle):0;}
    int openSide()const{return flags==128?int(l>>4):0;}
    bool obstructed(int side)const{return flags==128&&(l&(1<<side));}
    void reverseLodge(){
        if(flags==128)l=uint8_t(((openSide()^2)<<4)|((l&3)<<2)|((l&12)>>2));
    }
    bool colour()const{return flags&1;}
    bool tile()const{return flags&2;}
    bool solar()const{return flags&4;}
    bool outline()const{return flags&8;}
    bool buildingOnly()const{return flags&16;}
    enum Kind { Home,Shop,Pub,Hotel,Cafe,Restaurant,Bar,Takeaway,Bakery,Convenience,
                Grocer,Butcher,PostOffice,Pharmacy,Bank,Salon,Service,Market,Kiosk };
    int trade()const{return street&31;}
    int entrance()const{return street>>5;}
    float location()const{return (int(evidence>>4)-8)*.0625f;}
    static constexpr size_t header=824;
    static constexpr size_t bytes=16;
    static Survey get(const uint8_t* p){
        Survey s;std::memcpy(&s,p,bytes);return s;
    }
    static bool valid(const uint8_t* p,size_t n,size_t limit){
        int last=-1;
        for(size_t i=0;i<n;i++,p+=bytes){
            auto s=get(p);
            if(s.slot>=limit||s.slot<=last||!s.flags||(s.flags>64&&s.flags!=128)||
               (s.flags==128&&(!s.angle||s.angle>4||s.l>=64||s.w||s.evidence||s.a||s.b||s.street||
                 s.wall[0]||s.wall[1]||s.wall[2]||s.roof[0]||s.roof[1]||s.roof[2]))||
               (s.flags==64&&(!(s.units()&(s.units()-1))||s.evidence||s.a||s.b||s.angle||s.street))||
               (bool(s.flags&32)!=(s.trade()!=0))||s.trade()>Kiosk||s.entrance()>4||
               (!s.trade()&&s.entrance())||bool(s.entrance())!=bool(s.evidence>>4)||
               s.angle>=180||s.a==-128||s.b==-128||
               ((s.flags&24)&&!s.solar())||(s.outline()&&s.buildingOnly())||
               (s.flags!=64&&s.outline()!=bool(s.l&&s.w)))return false;
            last=s.slot;
        }
        return true;
    }
    static bool check(const uint8_t* p,size_t n,int x,int y,size_t count){
        if(n<header||(std::memcmp(p,"OSDYE004",8)&&std::memcmp(p,"OSDYE003",8)&&std::memcmp(p,"OSDYE002",8)&&std::memcmp(p,"OSDYE001",8)))return false;
        int32_t v[3];std::memcpy(v,p+8,12);
        if(x!=v[0]||y!=v[1]||v[2]<0||size_t(v[2])!=count)return false;
        size_t got=0;
        for(int j=0;j<400;++j)got+=group(p,j);
        return got<=count&&n==header+got*bytes;
    }
    static uint16_t group(const uint8_t* p,int page){
        uint16_t n;std::memcpy(&n,p+24+2*page,2);return n;
    }
};
static_assert(sizeof(Survey)==Survey::bytes&&std::is_trivially_copyable<Survey>::value);
}

