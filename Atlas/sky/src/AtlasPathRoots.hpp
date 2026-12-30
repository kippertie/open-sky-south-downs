#pragma once
// A low crown can straddle a path even when the ground sample for its
// centre looks green. The rural path strips are available as vectors.
// Housing estates also have mapped footways represented only by the
// metre survey averaged into the two-metre street mask.
namespace xcfootways {
struct OpenTreads {
    const reach::Page& t;
    const reach::Entry& entry;
    static constexpr int pitch=60;
    std::array<uint8_t,pitch*pitch> lanes{};
    bool vectors=false;
    explicit OpenTreads(const reach::Page& page,const reach::Entry& e):t(page),entry(e){
        if(!readable(t,e))return;
        for(unsigned j=0;j<e.footways.size;j+=sizeof(Record)){
            Record r;std::memcpy(&r,e.footways.data+j,sizeof(r));
            if(r.kind<Foot)continue;
            int x0=std::max(0,int(std::min(r.x,r.u))/1000-1),x1=std::min(pitch-1,int(std::max(r.x,r.u))/1000+1);
            int y0=std::max(0,int(std::min(r.y,r.v))/1000-1),y1=std::min(pitch-1,int(std::max(r.y,r.v))/1000+1);
            vectors=true;
            if(x1>=x0)for(int y=y0;y<=y1;++y)std::fill_n(lanes.data()+y*pitch+x0,x1-x0+1,uint8_t(1));
        }
    }
    bool blocked(float x,float y,float r,bool low)const{
        if(t.pitches.occupied(x,y,std::min(1.75f,r)))return true;
        if(t.core||!entry.tier)return false;
        float a=x-t.x,b=y-t.y;
        if(a<0||a>=600||b<0||b>=600)return false;
        if(vectors&&lanes[int(a*.1f)+pitch*int(b*.1f)]&&
           pathNear(t,entry,{x,y},low?std::min(.88f,.66f*r):.11f))return true;
        if(t.paving.near(a,b,low?std::min(.96f,.75f*r):.18f))return true;
        if(!low)return false;
        int i=t.cell(x,y);
        if(!t.plotKind(i)&&(t.built.empty()||t.built[i].surface<=128))return false;
        const auto* lane=t.source.data()+reach::texels+i;
        if(*lane==52||*lane==39||*lane==74||*lane==64)return true;
        float c=std::min(1.04f,.79f*r);
        float u=a-2.f*std::floor(a*.5f),v=b-2.f*std::floor(b*.5f);
        // Four axial neighbours are sufficient for the wide part of a
        // footway. Do not remove a hedge for a fractional corner pixel.
        return (u<c&&lane[-1]==52)||(u>2.f-c&&lane[1]==52)||
               (v<c&&lane[-reach::side]==52)||(v>2.f-c&&lane[reach::side]==52);
    }
};
} // namespace xcfootways
