#pragma once
// Shared layout for the surveyed road ribbons and the shop forecourts.
namespace xcstreets {
struct Segment {
    int16_t ax,ay,bx,by,lx,ly,rx,ry,phase,half;
    uint8_t kind,flags;uint16_t key;
};
struct Point {int16_t x,y,fx,fy;uint8_t kind,half;int16_t offset;};
static_assert(sizeof(Segment)==24&&sizeof(Point)==12);
struct Index {
    const uint8_t* bytes=nullptr;
    uint32_t count=0,nodes=0;
    explicit Index(const reach::Entry& e):Index(e.streets){}
    explicit Index(reach::LocalBytes slice){
        auto p=slice.data;
        if(!p||slice.size<8)return;
        uint32_t n,k;std::memcpy(&n,p,4);std::memcpy(&k,p+4,4);
        if(n>16384||k>8192||slice.size!=8+n*sizeof(Segment)+k*sizeof(Point))return;
        bytes=p+8;count=n;nodes=k;
    }
};
// A 2 m survey square stores the mean of four 1 m samples. Codes
// 13, 26 and 39 are fractional cover by a path (52). Once the exact
// street edge has been traced, accept these at its pavement, including
// the footprint of a diagonal sample. This never extends a drive.
inline bool footwayAtKerb(int code,float remaining,float cosine,int kind){
    if(kind<3||kind>7||cosine<.54f)return false;
    float offset=remaining*cosine;
    // A corner of a 2 m square can be 1.5 m along each axis
    // from a covered 1 m sample. Two covered samples reduce that
    // maximum to the diagonal of a 1.5 by 0.5 m rectangle.
    if(code==91||code==90)return offset<=2.122f&&remaining<=3.5f;
    if(code!=13&&code!=26&&code!=39&&code!=52)return false;
    float reach=code==13?2.122f:code==52?.708f:1.582f;
    return offset<=(kind==7?1.48f:1.73f)+reach&&remaining<=4.18f;
}
} // namespace xcstreets
