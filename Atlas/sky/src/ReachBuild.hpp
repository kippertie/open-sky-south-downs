#pragma once
#include "FrameMetrics.hpp"
#include "Reach.hpp"
#include "Ridge.hpp"
#include "TreeReturns.hpp"
#include "CrossingMesh.hpp"
#include "Quays.hpp"
#include "XCStructuresMesh.hpp"
#include "XCArchitectureMesh.hpp"
#include "AtlasPlacesMesh.hpp"
#include <zlib.h>
#include "AtlasReliefCodec.hpp"
#include <cstring>
#include "AtlasStreetIndex.hpp"

namespace reach {
constexpr int elevationOffset=3*texels+124*124;
constexpr int planOffset=elevationOffset+2*61*61;
inline bool Region::loadOriginal(const std::string& root){
    constexpr int columns=180,rows=101,west=-42000,south=-16200;
    auto valid=[](int i,int j){return i>=0&&i<180&&j>=0&&j<101&&(j<67||i<48);};
    std::ifstream f(root+"/Reach.bin",std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<16||f.tellg()>512*1024*1024)return false;
    size_t length=size_t(f.tellg());f.seekg(0);
    char name[8];uint32_t a,b;
    if(!f.read(name,8)||memcmp(name,"SDREACH1",8)||!f.read((char*)&a,4)||!f.read((char*)&b,4)||
        a!=columns||b!=oldRows)return false;
    table.clear();table.resize(columns*oldRows);
    size_t start=0;
    for(auto& e:table){
        uint32_t v[3];
        if(!f.read((char*)v,sizeof v)||v[0]>1024*1024||v[1]<planOffset||
           (v[1]-planOffset)%11||v[1]>planOffset+11*20000||v[2]>1)return false;
        e.start=start;e.packed=v[0];e.raw=v[1];e.wet=v[2];start+=v[0];
    }
    if(start+16+12*table.size()!=length)return false;
    bytes.resize(start);if(!f.read((char*)bytes.data(),start))return false;
    std::ifstream g(root+"/Crossings.bin",std::ios::binary);
    if(!g.read(name,8)||memcmp(name,"SDSPANS1",8)||!g.read((char*)&a,4)||a>30000)return false;
    for(uint32_t i=0;i<a;i++){
        Span s;uint16_t count;
        if(!g.read((char*)&s.id,4)||!g.read((char*)&s.type,1)||!g.read((char*)&s.kind,1)||
           !g.read((char*)&count,2)||!g.read((char*)&s.width,4)||count<2||count>512||
           !(s.width>0&&s.width<40)||s.type>13||s.kind>2)return false;
        s.points.resize(count);
        for(auto& v:s.points)if(!g.read((char*)&v.x,8)||!(std::abs(v.x)<68000&&std::abs(v.y)<26000))return false;
        auto p=s.points.front(),q=s.points.back();
        int u=std::clamp(int((p.x+q.x)*.5f-west)/600,0,columns-1);
        int v=std::clamp(int((p.y+q.y)*.5f-south)/600,0,oldRows-1);
        table[v*columns+u].spans.push_back(std::move(s));
    }
    // Optional on older packs. A corrupt index must never direct the
    // tile decoder outside the compressed data.
    std::ifstream fieldsFile(root+"/Swards.bin",std::ios::binary|std::ios::ate);
    offsets.clear();fields.clear();
    if(fieldsFile){
        size_t total=size_t(fieldsFile.tellg());fieldsFile.seekg(0);
        if(total>256u*1024*1024||!fieldsFile.read(name,8)||memcmp(name,"SDTURF01",8))return false;
        offsets.push_back(0);
        for(size_t i=0;i<table.size();++i){
            uint32_t size;
            if(!fieldsFile.read((char*)&size,4)||size>texels*2+512||offsets.back()+size>total)return false;
            offsets.push_back(offsets.back()+size);
        }
        if(8+table.size()*4+offsets.back()!=total)return false;
        fields.resize(offsets.back());
        if(!fieldsFile.read((char*)fields.data(),fields.size()))return false;
    }
    std::ifstream arm(root+"/LashamTiles.bin",std::ios::binary|std::ios::ate);
    if(!arm||arm.tellg()<16||arm.tellg()>192*1024*1024)return false;
    size_t cap=size_t(arm.tellg());arm.seekg(0);
    uint32_t dims[2];
    if(!arm.read(name,8)||memcmp(name,"SDARM002",8)||!arm.read((char*)dims,8)||
       dims[0]!=armColumns||dims[1]!=rows-oldRows)return false;
    if(offsets.empty())offsets.resize(table.size()+1);
    table.resize(columns*rows);
    bytes.reserve(bytes.size()+cap);
    fields.reserve(fields.size()+cap/2);
    for(int j=oldRows;j<rows;++j)for(int i=0;i<columns;++i){
        if(i<armColumns){
            uint32_t v[4];
            if(!arm.read((char*)v,16)||v[0]==0||v[0]>1024*1024||v[1]<planOffset||
               (v[1]-planOffset)%11||v[1]>planOffset+11*20000||v[2]>1||v[3]>texels*3+512)return false;
            auto& e=table[j*columns+i];
            e.start=bytes.size();e.packed=v[0];e.raw=v[1];e.wet=v[2];
            bytes.resize(e.start+e.packed);
            if(!arm.read((char*)bytes.data()+e.start,e.packed))return false;
            if(v[3]){
                fields.resize(offsets.back()+v[3]);
                if(!arm.read((char*)fields.data()+offsets.back(),v[3]))return false;
            }
        }
        offsets.push_back(uint32_t(fields.size()));
    }
    if(arm.peek()!=std::char_traits<char>::eof())return false;
    // Stations in the northern section include deck elevation. The
    // original file remains read-only and uses the older section profiles.
    std::ifstream spans(root+"/LashamSpans.bin",std::ios::binary);
    uint32_t count;
    if(!spans.read(name,8)||memcmp(name,"SDDECK01",8)||!spans.read((char*)&count,4)||count>4000)return false;
    for(uint32_t n=0;n<count;n++){
        Span s;uint16_t size;s.profiled=true;
        if(!spans.read((char*)&s.id,4)||!spans.read((char*)&s.type,1)||!spans.read((char*)&s.kind,1)||
           !spans.read((char*)&size,2)||!spans.read((char*)&s.width,4)||size<2||size>225||
           !(s.width>1&&s.width<19)||(s.type!=0&&s.type!=9)||s.kind>2)return false;
        s.points.resize(size);
        float length=0.f;
        for(int k=0;k<size;++k){
            auto& p=s.points[k];
            if(!spans.read((char*)&p.x,12)||!contains(p.x,p.y)||p.y<24000||!(p.z>0&&p.z<390))return false;
            if(k){
                auto& q=s.points[k-1];float d=std::hypot(p.x-q.x,p.y-q.y);
                if(d<.1f||d>8.f||std::abs(p.z-q.z)>.25f*d+.03f)return false;
                length+=d;
            }
        }
        if(length>470.f)return false;
        auto p=s.points.front(),q=s.points.back();
        int u=int((p.x+q.x)*.5f-west)/600;
        int v=int((p.y+q.y)*.5f-south)/600;
        if(!valid(u,v))return false;
        table[v*columns+u].spans.push_back(std::move(s));
    }
    if(spans.peek()!=std::char_traits<char>::eof())return false;
    // Store the owner page once. A vehicle travelling across a page
    // boundary must still see that same deck, right through the ramps.
    for(int k=0;k<int(table.size());k++)for(const auto& s:table[k].spans){
        int i=k%columns,j=k/columns;
        for(const auto& p:s.points){
            for(int v=std::max(j-1,int(p.y-south-47.f)/600);v<=std::min(j+1,int(p.y-south+47.f)/600);v++)
            for(int u=std::max(i-1,int(p.x-west-47.f)/600);u<=std::min(i+1,int(p.x-west+47.f)/600);u++){
                if(valid(u,v)&&!(i==u&&j==v))table[v*columns+u].neighbouringDecks|=1<<((i-u+1)+3*(j-v+1));
            }
        }
    }
    a+=count;
    fprintf(stderr,"Reach: %d pages, %u mapped crossing ways\n",columns*oldRows+armColumns*(rows-oldRows),a);
    return g.peek()==std::char_traits<char>::eof();
}
#include "XCReach.hpp"
#include "XCPageHeight.hpp"
#include "AtlasFormation.hpp"
inline void activity(Page&,const Entry&);
// A two-metre survey overlaps its neighbour by eight cells. An inferred
// culvert must be supported by observations available to BOTH pages.
// Restrict each axis separately so a drain running across the other axis
// still works at the outermost row, including a four-page corner.
inline bool coveredDrain(const uint8_t* shore,const uint8_t* way,int column,int row){
    constexpr int span=size/2,shared=side-span;
    const int cell=row*side+column;
    auto across=[&](int i,int stride){
        int left=i,right=side-i-1;
        if(i<shared)right=shared-1-i;
        else if(i>=span)left=i-span;
        auto dry=[&](int p){return shore[p]>128&&way[p]>=77;};
        return left>0&&right>0&&
            (dry(cell-stride)||(left>=2&&dry(cell-2*stride)))&&
            (dry(cell+stride)||(right>=2&&dry(cell+2*stride)));
    };
    return across(column,1)||across(row,side);
}
inline bool Page::load(const Region& region,int i){
    paint=&region.paint;
    if(i<0||size_t(i)>=region.table.size()||!region.table[i].packed)return false;
    const auto& e=region.table[i];uLongf raw=e.raw;
    source.resize(e.raw);
    if(uncompress(source.data(),&raw,e.block,e.packed)!=Z_OK||raw!=e.raw)return false;
    id=i;x=west+(i%columns)*600;y=south+(i/columns)*600;
    core=x>=0&&y>=0&&x<24000&&y<9000;
    adjoining.fill({});
    if(e.tier&&!core)for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
        int u=i%columns+dx,v=i/columns+dy;
        if((!dx&&!dy)||u<0||v<0||u>=columns||v>=rows)continue;
        unsigned at=unsigned(v*columns+u);
        if(at>=region.table.size())continue;
        const auto& peer=region.table[at];
        if(peer.tier&&peer.packed)adjoining[4+dx+3*dy]=peer.streets;
    }
    auto p=source.data()+elevationOffset;
    for(int j=0;j<=60;j++){
        int v=0;
        for(int k=0;k<=60;k++){
            int16_t dh;memcpy(&dh,p,2);p+=2;v+=dh;
            if(v>14500||v< -4000)return false;
            z[j*61+k]=v*.1f;
        }
    }
    if(!loadRidge(region)||!houses(e))return false;
    pitches=region.pitches.find(id);
    region.access.select(id,paths);
    paving=region.pavements.select(id);
    paving.prepare();
    // Aircraft, glider trailers and hangar returns are replaced by the
    // measured airfield models below. Keep mapped woods around the sites.
    if(airdrome::tile(x,y)){
        auto c=source.data()+3*texels;
        for(int v=0;v<124;v++)for(int u=0;u<124;u++){
            auto& q=c[124*v+u];
            if(q&&q<64&&airdrome::keepClear(x+u*5-7.5f,y+v*5-7.5f))q=0;
        }
    }
    // Near-vertical rock faces return spurious tree heights. Suppress
    // these before interpolating the cover map, generating vegetation or
    // instantiating contacts. The cliff itself keeps its measured height.
    if(y< -9900&&x>=47400&&x<54000){
        auto c=source.data()+3*texels;
        for(int j=0;j<124;j++)for(int i=0;i<124;i++){
            auto& k=c[j*124+i];
            if(!k||k>=64)continue;
            float a=x+5*i-7.5f,b=y+5*j-7.5f;
            if(!elements::chalkToe(a,b))continue;
            int u=std::clamp(i/2-1,1,58),v=std::clamp(j/2-1,1,58);
            auto sample=z+v*61+u;
            if(std::max({sample[-61],sample[0],sample[61],sample[122]})
               -std::min({sample[-61],sample[0],sample[61],sample[122]})>8.f
               ||elements::coastOffset(a,b)<35.f)k=0;
        }
    }
    pasture.assign(texels,0);cultivation.clear();
    if(e.turf){
        auto n=e.turfBytes;
        if(n){
            thread_local std::vector<unsigned char> plane(3*texels);
            bool detailed=e.extended||(x>=-41400&&x< -27000&&y>=28200&&y<42600);
            uLongf length=(detailed?3:2)*texels,expected=length;
            if(uncompress(plane.data(),&length,e.turf,n)!=Z_OK||length!=expected)return false;
            for(int j=0;j<texels;j++)pasture[j]=plane[j]|(plane[j+texels]<<8);
            if(detailed)cultivation.assign(plane.begin()+2*texels,plane.end());
        }
    }
    map.resize(texels);
    auto r=source.data(),route=r+texels,kind=route+texels,c=kind+texels;
#ifndef OPEN_SKY_GENERATE_DONORS
    inlets.clear();
    if(region.landmarks){
        auto place=region.landmarks->find(x,y);
        if(place.contains(xc::places::SeaCut)){
            for(unsigned k=0;k<place.span->count;k++){
                auto& q=place.form[k];if(!(q.flags&xc::places::SeaCut))continue;
                inlets.push_back({q.x,q.y,q.c,q.s,q.l,q.w});
            }
            for(int j=0;j<side;j++)for(int k=0;k<side;k++){
                if(inlet(x+2*k-7,y+2*j-7)<.94f)continue;
                int i=j*side+k;
                // Distance to the actual piers sets the foam, leaving the
                // overwash free to pass through the intervening opening.
                float edge=23.f;
                for(unsigned at=0;at<place.span->count;++at){
                    auto& box=place.form[at];
                    if(!(box.flags&xc::places::Solid)||box.low>1.f)continue;
                    float a=x+2*k-7-box.x,b=y+2*j-7-box.y;
                    float u=std::max(0.f,std::abs(a*box.c+b*box.s)-box.l);
                    float v=std::max(0.f,std::abs(b*box.c-a*box.s)-box.w);
                    edge=std::min(edge,std::sqrt(u*u+v*v));
                }
                r[i]=uint8_t(123.5f-4.f*edge);kind[i]=2;
            }
        }
        if(place.contains(xc::places::Deck)){
            // A suspended deck does not paint a second carriageway over
            // the river or vertically up the gorge wall. Retain the bank
            // distance and any crossing routes at the lower elevation.
            for(int j=0;j<side;j++)for(int k=0;k<side;k++){
                int v=j*side+k;
                if(kind[v]!=4)continue;
                if(place.covers(x+2*k-7,y+2*j-7,xc::places::Deck,2.5f)){
                    kind[v]=0;route[v]=0;
                }
            }
        }
    }
#endif
    // A housing estate, garden, public square or churchyard can be
    // newer than the broad fields raster. A mapped residential area on
    // its own is insufficient to erase a genuine nearby field.
    if(!groundUse.empty()){
        // A newer house may occupy ground which was still being farmed
        // at the time of the broad crop survey. Restrict that correction
        // to built neighbourhoods. The land mask already subtracts all
        // explicitly mapped farmland, orchards, woods and sports pitches.
        std::array<uint8_t,64*64> homes{};
        if(dwelling)for(size_t i=planOffset;i+11<=source.size();i+=11){
            if(source[i+10]!=0&&source[i+10]!=7)continue;
            uint16_t p[5];std::memcpy(p,source.data()+i,10);
            int a=p[0]/1000+1,b=p[1]/1000+1;
            int width=3+std::min(3,int(p[3])/1900);
            for(int j=std::max(0,b-width);j<=std::min(63,b+width);++j)
                for(int u=std::max(0,a-width);u<=std::min(63,a+width);++u)
                    homes[64*j+u]=1;
        }
        for(int i=0;i<texels;++i){
            int cover=groundUse[i];
            if(!cover||cover>10||r[i]<144||(kind[i]>0&&kind[i]<8))continue;
            if(cover==1&&!homes[64*((i/side+1)/5)+((i%side+1)/5)]){
                if(!dwelling||!((pasture[i]&255)||kind[i]>=8))continue;
                int ix=i%side,iy=i/side;
                if(ix>=18&&ix<290&&iy>=18&&iy<290)continue;
                // A neighbouring house in the shared survey apron.
                int a=(2*ix)/5,b=(2*iy)/5;bool nearby=false;
                for(int j=std::max(0,b-4);j<=std::min(123,b+4)&&!nearby;++j)
                    for(int u=std::max(0,a-4);u<=std::min(123,a+4);++u)
                        if(c[124*j+u]&128){nearby=true;break;}
                if(!nearby)continue;
            }
            pasture[i]=0;
            if(!cultivation.empty())cultivation[i]=0;
            kind[i]=0;
        }
    }
    // The Stonehenge returns belong to the modelled sarsens. Do this in
    // the decoded page before either renderer or the contact pass sees it.
    constexpr int hengeX=412246-502000,hengeY=142194-108000;
    if(std::abs(x+300-hengeX)<890&&std::abs(y+300-hengeY)<650){
        for(int j=0;j<124;++j)for(int i=0;i<124;++i){
            auto& h=c[124*j+i];
            float dx=x+5*i-7.5f-hengeX,dy=y+5*j-7.5f-hengeY;
            if(h<64&&dx*dx+dy*dy<400.f)h=0;
        }
        // Grass enclosure and former A344 returned to grass, simplified
        // from ways 227357993 and 377355515 (© OpenStreetMap contributors,
        // ODbL). Each scan line crosses two edges. Retain paths and hedges,
        // remove inferred crop rows and hay rolls. The inner ring has short turf.
        constexpr int edge[][2]={{-439,-329},{379,-140},{452,-130},{577,-128},
            {461,-100},{73,61},{-59,108},{-236,154},{-396,-126},
            {-444,-324},{-439,-329}};
        for(int j=0;j<side;++j){
            int dy=y+2*j-7-hengeY;
            if(dy< -329||dy>=154)continue;
            int left=600,right=-600;
            for(size_t k=1;k<std::size(edge);++k){
                auto p=edge[k-1],q=edge[k];
                if((p[1]>dy)==(q[1]>dy))continue;
                int u=p[0]+(q[0]-p[0])*(dy-p[1])/(q[1]-p[1]);
                left=std::min(left,u);right=std::max(right,u);
            }
            for(int i=0;i<side;++i){
                int dx=x+2*i-7-hengeX,n=side*j+i,cover=(pasture[n]>>5)&7;
                if(dx<left||dx>right||cover<3||cover>5)continue;
                pasture[n]=(pasture[n]&0xff00)|(dx*dx+dy*dy<62*62?32:64);
                if(!cultivation.empty())cultivation[n]=128;
                if(kind[n]>=8)kind[n]=0;
            }
        }
    }
    // Reach.bin retains 5 m survey classes before interpolation. Only
    // bit 7 is a structure. Bit 6 on its own is a parked-car heading.
    // The independent 2 m paving survey gives the actual car park extent.
    const bool hasBuilt=!groundUse.empty()||source.size()>planOffset||
        std::any_of(c,c+124*124,[](uint8_t a){return (a&128)!=0;})||
        std::find(route,route+texels,138)!=route+texels;
    built.resize(hasBuilt?texels:0);
    auto dryPlot=[&](int v){
        // kind includes both water/deck codes and parcel orientations.
        // Swards provides a second, independent set of field boundaries.
        return r[v]>=144&&kind[v]==0&&(pasture[v]&255)==0;
    };
    for(int j=0;j<side;j++)for(int k=0;k<side;k++){
        int v=j*side+k;
        int ix=k*2,iy=j*2;auto cp=c+(iy/5)*124+ix/5;
        float u=.2f*(ix%5)+.1f,b=.2f*(iy%5)+.1f;
        auto obstacle=[](int c){return (c&64)?2:(c&63);};
        float bottom=(1-u)*obstacle(cp[0])+u*obstacle(cp[1]),top=(1-u)*obstacle(cp[124])+u*obstacle(cp[125]);
        uint32_t h=uint32_t((bottom+(top-bottom)*b)*4.f+.5f);
        if(native&&k>=4&&k<304&&j>=4&&j<304&&!(cp[0]&128)&&!(cp[1]&128)&&
           !(cp[124]&128)&&!(cp[125]&128)){
            int q=native->blocker(2*(k-4),2*(j-4));
            if(q>=0&&r[v]>=136&&route[v]<75)h=unsigned(q);
        }
        if((kind[v]&3)==1&&r[v]<128)river=true;
        // R is signed shoreline distance, G a transport class, B the height
        // of a blocker. A carries water type and deck contact, or on
        // dry ground only, one of 31 directions for cultivated parcels.
        uint32_t material=kind[v]<8?kind[v]*32:kind[v]/8;
        map[v]=uint32_t(r[v])|(uint32_t(route[v])<<8)|(h<<16)|(material<<24);
        // A narrow surveyed drain crossing continuous paving may be in
        // a pipe. Resolve only the covered cells. Without this the water
        // mask can hide an entire bus for a few frames on a dry road.
        if(!core&&e.tier&&kind[v]==3&&r[v]>=104&&r[v]<=128&&route[v]>=77&&
           coveredDrain(r,route,k,j)){
            map[v]=151u|(uint32_t(route[v])<<8)|(h<<16);
        }
        if(hasBuilt){
            auto roof=[](int a){return (a&128)?(a&63):0;};
            float lo=(1-u)*roof(cp[0])+u*roof(cp[1]),hi=(1-u)*roof(cp[124])+u*roof(cp[125]);
            auto height=uint8_t((lo+(hi-lo)*b)*4.f+.5f);
            bool parking=route[v]==138&&height==0&&dryPlot(v);
            uint8_t site=parking?1:128;
            if(!route[v]&&dryPlot(v)){
                // Reserve strength above 128 for garden cover. Values
                // between 1 and 128 distinguish civic paving and gravel
                // from the original mapped car parks.
                switch(plotKind(v)){
                    case 1:site=166;break;
                    case 2:site=237;break;
                    case 3:site=253;break;
                    case 4:site=23;break;
                    case 5:site=51;break;
                    case 6:site=8;break;
                    case 7:site=231;break;
                    case 8:site=64;break;
                    case 9:site=47;break;
                    case 10:site=26;break;
                }
            }
            built[v]={height,site};
        }
    }
    fronts.clear();
    // Resolve the wall plate inside each coarse 5 m blocker, using the
    // cover channel for a 2 m contact footprint. Keep the source gutters.
    for(size_t i=planOffset;i+11<=source.size();i+=11){
        uint16_t v[5];memcpy(v,source.data()+i,10);
        if(v[0]>60000||v[1]>60000||v[3]>21000||v[4]>9900)continue;
        float u=v[0]*.01f,b=v[1]*.01f,angle=int16_t(v[2])*.0001f;
        float cs=std::cos(angle),sn=std::sin(angle),l=v[3]*.005f,w=v[4]*.005f;
        float hx=std::abs(cs)*l+std::abs(sn)*w,hy=std::abs(sn)*l+std::abs(cs)*w;
        int low=std::max(4,int((b-hy)*.5f)+3),high=std::min(303,int((b+hy)*.5f)+5);
        int left=std::max(4,int((u-hx)*.5f)+3),right=std::min(303,int((u+hx)*.5f)+5);
        int height=(source[i+10]==4?76:l*w<15?29:49);
        if(dwelling){
            auto t=dwelling+20*((i-planOffset)/11);
            if(t[12])height=std::clamp(int(.8f*t[12]+.42f*t[13]),8,248);
            fronts.add(u,b,cs,sn,l,w,hx,hy);
        }
        for(int j=low;j<=high;j++)for(int k=left;k<=right;k++){
            auto& q=map[j*side+k];
            auto& cell=built[j*side+k];
            // The source paving sometimes overlaps an oriented footprint.
            // The original blocker pass deliberately skips hard surfaces,
            // so clip mapped parking here without changing that pass.
            if(cell.surface==1){
                float dx=2*k-7-u,dy=2*j-7-b;
                if(std::abs(cs*dx+sn*dy)<l+1.26f&&std::abs(cs*dy-sn*dx)<w+1.26f)
                    cell.surface=128;
            }
            if((q&255)<134||((q>>8)&255)>80)continue;
            float dx=2*k-7-u,dy=2*j-7-b;
            float inset=std::min(l-std::abs(cs*dx+sn*dy),w-std::abs(cs*dy-sn*dx));
            int value=int(height*elements::ease((inset+1.26f)*.51f));
            if(int((q>>16)&255)<value)q=(q&0xff00ffffu)|(uint32_t(value)<<16);
            // Keep the refined roof even where the original, taller
            // vegetation return won the maximum in the combined map.
            if(value>cell.roof)cell={uint8_t(value),128};
        }
        // The near house mesh and garden planting use the same domestic
        // plan types. Distance is to the oriented footprint, not its centre.
        // Overlaps use max so that plan record order cannot affect a lawn.
        int use=source[i+10];
        if((use!=0&&use!=7)||l<(dwelling?1.73f:3.1f)||w<2.f)continue;
        float reach=std::clamp(2.5f*w,9.f,16.f);
        int y0=std::max(0,int((b-hy-reach)*.5f)+3),y1=std::min(side-1,int((b+hy+reach)*.5f)+5);
        int x0=std::max(0,int((u-hx-reach)*.5f)+3),x1=std::min(side-1,int((u+hx+reach)*.5f)+5);
        for(int j=y0;j<=y1;j++)for(int k=x0;k<=x1;k++){
            int n=j*side+k;
            auto& cell=built[n];
            if(cell.surface<128||route[n]||!dryPlot(n)||(cell.roof&&!dwelling))continue;
            float dx=2*k-7-u,dy=2*j-7-b;
            float a=std::max(0.f,std::abs(cs*dx+sn*dy)-l);
            float bside=std::max(0.f,std::abs(cs*dy-sn*dx)-w);
            float d2=a*a+bside*bside;
            if(d2<=0.f||d2>=reach*reach)continue;
            float influence=elements::ease(1.f-d2/(reach*reach));
            if(dwelling){
                // Give each fitted frontage its own garden colour, using
                // its perpendicular, bounded strip and its actual width.
                // Narrow plots do not bleed across the next frontage.
                float separation=std::abs(cs*dx+sn*dy);
                float inside=elements::ease(std::clamp((l+.84f-separation)*.63f,0.f,1.f));
                uint32_t key=uint32_t(x+int(u))*1726777u+uint32_t(y+int(b))*3712141u;
                key^=key>>16;key*=30268479u;key^=key>>13;
                float scale=.66f+.34f*float(key&255u)/255.f;
                float depth=std::min(17.f,reach+.27f*l);
                float run=elements::ease(1.f-bside/depth);
                influence=std::max(influence*(.49f+.25f*inside),inside*scale*(.43f+.57f*run));
                influence*=.77f+.23f*scale;
            }
            cell.surface=std::max(cell.surface,uint8_t(128.5f+127.f*influence));
        }
    }
    // Service yards are shared by all the units under one long roof.
    // Keep pavement continuous between the thresholds. Mark it before
    // grass and shrubs are placed, and leave the mapped ground alone.
    if(dwelling&&!core){
        auto apron=[&](const uint8_t* t,bool grouped){
            if(t[19]!=15&&!grouped)return;
            uint16_t p[5];std::memcpy(p,t,10);
            float u=.01f*p[0],v=.01f*p[1],l=.005f*p[3],w=.005f*p[4];
            if(l<6.1f||w<2.52f||l*w<27.f)return;
            float d=grouped?6.75f:3.42f;
            float a=.0001f*int16_t(p[2]),c=std::cos(a),s=std::sin(a);
            float hx=std::abs(c)*l+std::abs(s)*w+d+1.f;
            float hy=std::abs(c)*w+std::abs(s)*l+d+1.f;
            int left=std::max(4,int((u-hx)*.5f)+3),right=std::min(303,int((u+hx)*.5f)+5);
            int low=std::max(4,int((v-hy)*.5f)+3),high=std::min(303,int((v+hy)*.5f)+5);
            for(int j=low;j<=high;j++)for(int i=left;i<=right;i++){
                int k=j*side+i;
                if(plotKind(k)||route[k]||!dryPlot(k)||built[k].roof||built[k].surface!=128)continue;
                if(((map[k]>>16)&255)>22)continue;
                float dx=2*i-7-u,dy=2*j-7-v;
                float ax=std::max(0.f,std::abs(dx*c+dy*s)-l);
                float ay=std::max(0.f,std::abs(dy*c-dx*s)-w);
                float dist=std::sqrt(ax*ax+ay*ay);
                if(dist>d||dist<.05f)continue;
                float blend=elements::ease(std::min(1.f,(d-dist)*.43f));
                built[k].surface=uint8_t(28+std::round((1.f-blend)*8.f));
            }
        };
        auto note=notes;
        size_t cursor=0;
        for(size_t i=0;i<e.homes.size/20;i++){
            bool grouped=false;
            if(cursor<surveyed){
                auto q=ridge::Survey::get(note);
                if(q.slot==i){
                    grouped=q.units()!=0;
                    note+=ridge::Survey::bytes;++cursor;
                }
            }
            apron(dwelling+i*20,grouped);
        }
    }
    work.clear();grazing.clear();walk.clear();
    if(e.tier&&!core)activity(*this,e);
    formWays(e);
    return true;
}
// Reconstruct 10 m relief around the eye. Pages with tidal water resolve
// every 5 m. Midpoints on shared outer edges follow one 10 m profile.
inline void surface(Page& t,const Land& land,const Mesh* ground=nullptr,
                    const std::vector<Window::Base>* pieces=nullptr,const uint32_t* remap=nullptr){
    auto& m=t.relief.mesh;
    float d=t.relief.step>0?t.relief.step:t.pitch();t.relief.step=d;
    int N=int(600/d);
    std::vector<Vertex> grid((N+1)*(N+1));
    auto node=[&](int i,int j)->Vertex&{return grid[j*(N+1)+i];};
    for(int j=0;j<=N;j++)for(int i=0;i<=N;i++){
        float x=t.x+i*d,y=t.y+j*d;
        node(i,j).p={x,y,t.nodeHeight(x,y,land)};
    }
    for(int j=0;j<=N;j++)for(int i=0;i<=N;i++){
        auto& v=node(i,j);
        float ex=node(std::max(i-1,0),j).p.z-node(std::min(i+1,N),j).p.z;
        float ny=node(i,std::max(j-1,0)).p.z-node(i,std::min(j+1,N)).p.z;
        float h=2.f*d,scale=1.f/std::sqrt(ex*ex+ny*ny+h*h);
        v.n={ex*scale,ny*scale,h*scale};
        float x=v.p.x,y=v.p.y;
        float cloud=sin(x*.00236f+y*.0011f)+.53f*sin(y*.0043f-x*.0018f)+.32f*sin(y*.006f+x*.005f);
        float k=1.085f+.65f*(.7874f*v.n.x-.4843f*v.n.y+.3817f*(v.n.z-1.f))-.215f*ridge::sat((cloud-.4f)*1.6f);
        v.c={k*1.055f,k,k*.917f+.045f};v.kind=0;
    }
    // Rasterise the actual distant triangles onto the detailed grid once.
    // This follows even the irregular 300 m fans and their 60 m edges.
    // Store displacement, two slope components and light in a 32 bit word.
    std::vector<uint32_t> target;
    if(ground&&pieces&&!pieces->empty()){
        target.assign(grid.size(),0);
        auto point=[&](int k)->const Vertex&{return (*ground)[remap?remap[k]:k];};
        for(auto base:*pieces)for(int i=base.first;i<base.first+base.count;i+=3){
            auto& a=point(i);auto& b=point(i+1);auto& c=point(i+2);
            float bx=b.p.x-a.p.x,by=b.p.y-a.p.y,cx=c.p.x-a.p.x,cy=c.p.y-a.p.y;
            float det=bx*cy-by*cx;if(std::abs(det)<1.e-4f)continue;
            int l=std::max(0,int((std::min({a.p.x,b.p.x,c.p.x})-t.x)/d));
            int r=std::min(N,int((std::max({a.p.x,b.p.x,c.p.x})-t.x)/d));
            int low=std::max(0,int((std::min({a.p.y,b.p.y,c.p.y})-t.y)/d));
            int high=std::min(N,int((std::max({a.p.y,b.p.y,c.p.y})-t.y)/d));
            for(int y=low;y<=high;++y)for(int x=l;x<=r;++x){
                auto& p=node(x,y).p;
                float dx=p.x-a.p.x,dy=p.y-a.p.y;
                float u=(dx*cy-dy*cx)/det,v=(dy*bx-dx*by)/det,w=1-u-v;
                if(std::min({u,v,w})<-.0001f)continue;
                auto code=[](float f,int n){return unsigned(std::clamp(f+.5f,0.f,float(n)));};
                auto normal=[&](float A,float B,float C){return code((1.f+w*A+u*B+v*C)*31.5f,63);};
                target[y*(N+1)+x]=code(4096.f+32.f*(w*a.p.z+u*b.p.z+v*c.p.z-p.z),8191)|
                    (normal(a.n.x,b.n.x,c.n.x)<<13)|(normal(a.n.y,b.n.y,c.n.y)<<19)|
                    (code(63.5f*(w*a.c.y+u*b.c.y+v*c.c.y),127)<<25);
            }
        }
    }
    if(target.empty()&&gb::atlas(t.x+300,t.y+300)>=0){
        // Match the exact 60 m GB triangle, including the diagonal. All
        // edges shared with coarser patches collapse to its profile.
        struct Post {float h,nx,ny;};
        Post grid60[11][11];
        float q[13][13];
        for(int i=-1;i<=11;++i)for(int j=-1;j<=11;++j)
            q[j+1][i+1]=float(land.height(t.x+i*60,t.y+j*60));
        for(int j=0;j<=10;++j)for(int i=0;i<=10;++i){
            float a=(q[j+1][i]-q[j+1][i+2])/120.f,b=(q[j][i+1]-q[j+2][i+1])/120.f;
            float scale=1.f/std::sqrt(1.f+a*a+b*b);
            grid60[j][i]={q[j+1][i+1],a*scale,b*scale};
        }
        target.resize(grid.size());
        for(int j=0;j<=N;++j)for(int i=0;i<=N;++i){
            int l=std::min(9,int(i*d/60)),k=std::min(9,int(j*d/60));
            float u=(i*d-l*60)/60.f,v=(j*d-k*60)/60.f;
            auto sample=[&](float Post::* field){
                float a=grid60[k][l].*field,b=grid60[k][l+1].*field;
                float c=grid60[k+1][l].*field,d1=grid60[k+1][l+1].*field;
                return u+v<=1?a+(b-a)*u+(c-a)*v:d1+(c-d1)*(1-u)+(b-d1)*(1-v);
            };
            auto code=[](float a,float n){return unsigned(std::clamp(a+.5f,0.f,n));};
            target[j*(N+1)+i]=code(4096+32*(sample(&Post::h)-node(i,j).p.z),8191)|
                (code((1+sample(&Post::nx))*31.5f,63)<<13)|(code((1+sample(&Post::ny))*31.5f,63)<<19)|
                (code(1.02f*63.5f,127)<<25);
        }
    }
    m.reserve(6*N*(N+4));
    for(int j=0;j<N;j++)for(int i=0;i<N;i++){
        auto a=node(i,j),b=node(i+1,j),c=node(i,j+1),q=node(i+1,j+1);
        m.insert(m.end(),{a,b,c,c,b,q});
    }
    // A return face hides the transition to the 60 m distant mesh.
    auto lip=[&](Vertex a,Vertex b){
        Vertex c=a,d=b;c.p.z-=60;d.p.z-=60;
        m.insert(m.end(),{a,b,c,c,b,d});
    };
    for(int i=0;i<N;i++){
        lip(node(i,0),node(i+1,0));lip(node(i,N),node(i+1,N));
        lip(node(0,i),node(0,i+1));lip(node(N,i),node(N,i+1));
    }
    if(!target.empty()){
        auto& out=t.relief.morph;out.reserve(m.size());
        for(const auto& v:m)out.push_back(target[int((v.p.y-t.y)/d)*(N+1)+int((v.p.x-t.x)/d)]);
    }
}
#include "Orchards.hpp"
#include "ReachRoads.hpp"
template<class Emit> inline void forHouses(const Page& t,const Land& land,Emit emit){
    auto index=xc::architecture::registry(land);
    auto atlas=xc::places::cell(land,t.x,t.y);
    auto masks=index?index->replacements(t.x,t.y):xc::architecture::Masks{};
    uint16_t cursor=0;
    auto next=t.surveyed?ridge::Survey::get(t.notes):ridge::Survey{};
    for(size_t i=planOffset;i+11<=t.source.size();i+=11){
        uint16_t v[5];memcpy(v,t.source.data()+i,10);
        float x=t.x+v[0]*.01f,y=t.y+v[1]*.01f,a=int16_t(v[2])*.0001f;
        if(v[0]>60000||v[1]>60000||v[3]>21000||v[4]<100||v[4]>9900)continue;
        ridge::House h{{x,y},{std::cos(a),std::sin(a)},v[3]*.01f,v[4]*.01f,t.source[i+10],0};
        if(t.dwelling){
            auto slot=(i-planOffset)/11;
            auto r=t.dwelling+20*slot;
            while(cursor<t.surveyed&&next.slot<=slot){
                if(next.slot==slot)h.survey=next;
                if(++cursor<t.surveyed)next=ridge::Survey::get(t.notes+cursor*ridge::Survey::bytes);
            }
            h.fit=r[11];h.plate=r[12];h.crown=r[13];h.facing=r[14];h.covering=r[15];
            h.style=((r[16]&7)<<3)|((r[16]>>3)&7);h.family=uint16_t(r[17])+(uint16_t(r[18])<<8);h.fabric=r[19];h.runs=r[16]>>6;
        }
        if((t.at(x,y)&255)<120||quays::replace(x,y)||airdrome::customBuilding(x,y)||masks.contains(x,y)||atlas.covers(x,y,xc::places::Roof,.7f))continue;
        int hint=int(t.at(x,y)>>16)&255;
        h.applyAccommodation();
        if(!h.plate&&!(h.style&7)&&(h.use==0||h.use==3||h.use==7)&&hint>71)h.style|=std::min(5,int(hint/22));
        emit(h);
    }
}
} // namespace reach
#include "XCFootways.hpp"
#include "AtlasPathRoots.hpp"
#include "XCGardens.hpp"
#include "XCWild.hpp"
#include "AtlasHedges.hpp"
#include "XCStreets.hpp"
#include "XCMeadows.hpp"
#include "Tennyson.hpp"
namespace reach {
#include "XCActivity.hpp"
// The front index uses local rectangles. Ignore the owner while checking
// obstructions, including wall returns and the gaps between separate homes.
struct WallRoom {
    const Page& t;
    const xcfootways::OpenTreads& treads;
    const xc::places::Cell& atlas;
    bool airfieldPage;
    ridge::XY owner;
    bool operator()(ridge::XY p,float r)const{
        float x=p.x-t.x,y=p.y-t.y;
        if(x<r||x>600.f-r||y<r||y>600.f-r)return false;
        if(t.fronts.inWall(owner.x-t.x,owner.y-t.y,x,y,r+.159f)||t.pitches.occupied(p.x,p.y,r+.19f))return false;
        if(airfieldPage&&(airdrome::keepClear(p.x,p.y)||airdrome::onStand(p.x,p.y)))return false;
        if(treads.blocked(p.x,p.y,r+.19f,true))return false;
        if((t.at(p.x,p.y)&255)<132)return false;
        return !atlas.covers(p.x,p.y,xc::places::Vegetation,r);
    }
};
inline void landscape(Page& t,const Land& land,const Entry& entry,bool detail,bool paintStructures=true){
    auto& layer=detail?t.facade:t.life;
    Mesh nearFeet;
    auto& dst=layer.mesh;
    pilotveg::Capture vegetation(layer.woody,dst);
    auto height=[&](ridge::XY p){return t.height(p.x,p.y,land);};
    Mesh extra;
    auto atlas=xc::places::cell(land,t.x,t.y);
    const bool airfieldPage=airdrome::tile(t.x,t.y);
    auto cells=t.source.data()+3*texels;
    auto cell=[&](float x,float y){return cells[(2+int((y-t.y)/5))*124+2+int((x-t.x)/5)];};
    // Detail is allowed only on ground clear of buildings, hard surfaces,
    // roads, decks, woodland returns, and the mapped edge of water.
    auto freePlot=[&](float x,float y){
        if(x<t.x+.8f||y<t.y+.8f||x>t.x+599.2f||y>t.y+599.2f||cell(x,y))return false;
        if(airfieldPage&&airdrome::keepClear(x,y))return false;
        auto a=t.at(x,y);
        return (a&255)>143&&((a>>8)&255)<18&&!(a>>31)&&((a>>24)&31)==0;
    };
    // A broad vegetation return can straddle a newly fitted wall.
    // Reject its root against the same rectangles used to choose doors,
    // including the offsets of the smaller neighbouring returns.
    const xcfootways::OpenTreads treads(t,entry);
    auto planted=[&](float x,float y,float r,bool understorey){
        if(treads.blocked(x,y,r,understorey))return false;
        if(!t.fronts.foliage(x-t.x,y-t.y,r))return false;
        if(!understorey)return true;
        if(!t.built.empty()){
            auto f=t.built[t.cell(x,y)];
            if(f.roof||f.surface==1||(f.surface>=28&&f.surface<=36))return false;
        }
        return !atlas.covers(x,y,xc::places::Vegetation,r);
    };
    forHouses(t,land,[&](ridge::House h){
        if(entry.tier||h.fit)xcgardens::orient(h,t,entry);
        auto roof=ridge::Roof(h);
        auto floorAt=[&](ridge::XY p){return xcgardens::groundAt(t,land,p);};
        auto room=WallRoom{t,treads,atlas,airfieldPage,h.p};
        roof.draw(h,dst,detail,height,floorAt,room,&nearFeet);
        if(!entry.tier&&detail&&!t.core&&(h.use==0||h.use==7)&&h.l>6.2f&&h.w>4.f){
            // Offset mixed hedges along garden divisions. Break them by the
            // real street and parcel masks, keep the orientation of the row.
            auto roll=[&](unsigned k){return ridge::grain(roof.key+k);};
            float dir=roll(351)<.5f?1.f:-1.f;
            auto along=h.u.left()*dir;
            if(roll(350)<.69f){
                auto start=h.p+along*(h.w*.5f+.95f)+h.u*((h.l*.5f-.46f)*(roll(352)<.5f?1.f:-1.f));
                float hedge=.88f+roll(353)*.97f;
                int n=4+int(roll(354)*7);
                for(int j=0;j<n;j++){
                    auto p=start+along*(1.31f*j)+h.u*((roll(357+j)-.5f)*.47f);
                    if(!freePlot(p.x,p.y)||!planted(p.x,p.y,.98f,true))continue;
                    auto high=(j==n-1&&roll(372)<.33f)?3.2f+3.4f*roll(373):hedge+.36f*roll(375+j);
                    grove::plant(dst,extra,roof.key+193*j,{p.x,p.y,height(p)-.27f},high,1.34f,false,.94f,.14f);
                }
            }
        }
    });
    quays::Location bank{dst,t,land,detail};bank.draw();
    // Marked parking is sparse and tied to the long axis of each mapped lot.
    int fineParking=entry.tier>=3?14:entry.tier==2?9:4;
    if(detail&&!t.core){
        auto c=t.source.data()+3*texels;
        for(int j=2;j<122;++j)for(int i=2;i<122;i++){
            int code=c[j*124+i];if((code&192)!=64)continue;
            float x=t.x+(i-2)*5+2.5f,y=t.y+(j-2)*5+2.5f;
            uint32_t id=uint32_t(int32_t(x+42000))*7399u+uint32_t(int32_t(y+16200))*24593u;
            if(ridge::grain(id+6)>.42f||airdrome::onStand(x,y)||airdrome::furnishedParking(x,y))continue;
            float a=(code&63)*.049087385f;
            ridge::XY p{x,y},n{-sinf(a),cosf(a)};
            float z=t.height(x,y,land);
            if(std::abs(height(p+n*2.f)-height(p-n*2.f))>.6f)continue;
            auto f=n*(ridge::grain(id+9)>.5f?1.f:-1.f);
            int model=ridge::grain(id+7)<.24f?1:0;
            if(t.pitches.occupied(x,y,2.48f))continue;
            roadVehicle(dst,{x,y,z},{f.x,f.y,0},model,int(ridge::grain(id+1)*8.f),228.,1.,
                [&](double x,double y){return double(xcgardens::groundAt(t,land,{float(x),float(y)}));},fineParking-->0);
        }
    }
    if(!detail)for(auto& d:t.deck)d.clear();
    if(!detail)xc::places::surfaces(atlas,t.deck);
    for(const auto& bridge:entry.spans)if(!xc::places::replaces(land,bridge))crossing::build(bridge,dst,land,t,detail,nullptr,
        bridge.kind<3&&!detail?&t.deck[bridge.kind]:nullptr);
    Mesh unused;
    uint32_t seed=(uint32_t(t.id)+1)*3266489917u;
    auto noise=[&](){seed=seed*1664525u+1013904223u;return float(seed>>8)/16777216.f;};
    std::vector<grove::Site> leaders,secondary;
    if(!t.core||t.river){
        // A tall return anchors a crown only when it is clear of the
        // footprint, carriageway and channel masks. Jitter stays in its cell.
        auto c=t.source.data()+3*texels;
        dst.reserve(dst.size()+12000);
        for(int j=0;j<120;j+=2)for(int i=0;i<120;i+=2){
            int index=(j+2)*124+i+2,best=0,di=0;
            for(int l:{0,1,124,125}){
                int k=c[index+l];if(k>=64)continue;
                if(k>best){best=k;di=l;}
            }
            if(best<3||(t.core&&best<9))continue;
            float dx=.3f+noise()*4.4f,dy=.3f+noise()*4.4f;
            if(t.native){
                if(best<10)t.native->lowCrown(i+di%124,j+di/124,dx,dy);
                else t.native->crown(i+di%124,j+di/124,dx,dy);
            }
            float x=t.x+(i+di%124)*5.f+dx;
            float y=t.y+(j+di/124)*5.f+dy;
            if(airfieldPage&&airdrome::keepClear(x,y))continue;
            if(atlas.covers(x,y,xc::places::Vegetation,1.8f))continue;
            auto px=t.at(x,y);if((px&255)<137||((px>>8)&255)>80||(px>>31))continue;
            if(t.core&&(px&255)>230&&noise()>.23f)continue;
            float h=std::min(28.f,best*.5f)*(.91f+.16f*noise());
            if(!planted(x,y,h<4.36f?1.37f:.72f,h<4.36f))continue;
            float z=t.height(x,y,land),w=std::clamp(13.f/(h+.1f),1.24f,1.92f);
            float group=.45f*std::sin(x*.025f+y*.05f)+.44f*std::cos(y*.064f-x*.014f);
            float r=std::min(5.f,.32f*h);
            float sx=(t.height(x+r,y,land)-t.height(x-r,y,land))/(2*r);
            float sy=(t.height(x,y+r,land)-t.height(x,y-r,land))/(2*r);
            float wet=elements::ease((227.f-float(px&255))/83.f);
            if(!detail){
                grove::plant(dst,unused,seed,{x,y,z-.56f},h+.56f,w,false,1.02f,group,sx,sy,false,wet);
                continue;
            }
            if(!t.core)leaders.push_back({x,y,h+.56f,seed});
            // The broad layer uses the tallest return in this 10 m square.
            // Recover smaller neighbouring growth at close range. A private
            // hash keeps the original leaders identical across both passes.
            unsigned hash=seed*709607u+107u;
            for(int off:{0,1,124,125}){
                int k=c[index+off];
                if(off==di||k>=64||k<3)continue;
                unsigned key=hash+off*3569u;
                float permit=ridge::grain(key);
                bool omitted=permit>(k<12?.79f:k<best*.67f?.58f:.105f);
                if(omitted&&(t.core||k<5))continue;
                float a=1.f+ridge::grain(key+1)*3.f,b=1.f+ridge::grain(key+2)*3.f;
                if(t.native&&k<10)t.native->lowCrown(i+off%124,j+off/124,a,b);
                a+=t.x+(i+off%124)*5.f;b+=t.y+(j+off/124)*5.f;
                auto q=t.at(a,b);
                if((q&255)<140||((q>>8)&255)>24||(q>>31)||std::hypot(a-x,b-y)<3.f)continue;
                if(!planted(a,b,omitted&&k>12?.86f:1.48f,true))continue;
                if(omitted){
                    // The detail pass already keeps some low returns as
                    // shrubs. Only restore unused samples, at survey height.
                    if((q&255)<144||((q>>8)&255))continue;
                    if(!t.built.empty()&&t.built[t.cell(a,b)].roof)continue;
                    float top=std::min(28.f,k*.5f)*(.94f+.10f*ridge::grain(key+4));
                    secondary.push_back({a,b,top,key});
                    continue;
                }
                float shrub=std::min(k*.46f,2.7f+3.9f*ridge::grain(key+3));
                float radius=std::min(2.3f,.45f*shrub);
                float tx=(t.height(a+radius,b,land)-t.height(a-radius,b,land))/(2*radius);
                float ty=(t.height(a,b+radius,land)-t.height(a,b-radius,land))/(2*radius);
                grove::plant(dst,unused,key,{a,b,t.height(a,b,land)-.25f},shrub+.27f,1.49f,
                             false,.89f+.084f*group,group,tx,ty,false,wet);
            }
            // Inclined boughs cast a broken silhouette between the two
            // vertical planes. The main 3 projections persist across the cut.
            if(h>6.5f&&ridge::grain(hash+5)<.51f){
                Mesh near;extra.clear();
                grove::plant(near,extra,seed,{x,y,z-.56f},h+.56f,w,true,1.02f,group,sx,sy,false,wet);
                if(near.size()>=60)dst.insert(dst.end(),near.end()-30,near.end());
            }
        }
    }
    if(detail)harvest::rows(t,land,dst);
    // Broken bands of low grasses on soft margins. No reeds in the
    // channels, across a deck, or in the middle of a hard quay.
    if(detail&&entry.wet){
        for(int j=4;j<304;j+=2)for(int i=4;i<304;i+=2){
            auto q=t.map[j*side+i];int a=q&255;
            if(a<131||a>163||((q>>29)&3)>1||(q>>31)||((q>>8)&255)>0||((q>>16)&255)>14)continue;
            float x=t.x+(i-4)*2-.7f+noise()*3.2f,y=t.y+(j-4)*2-.7f+noise()*3.2f;
            if((x>39600&&x<40400&&y>1950&&y<2690)||noise()>.56f+.31f*std::sin(.107f*x-.127f*y))continue;
            if(elements::chalkToe(x,y))continue;
            float h=.34f+noise()*.84f;
            auto id=seed;float width=2.5f+1.64f*noise();
            if(!planted(x,y,1.28f,true))continue;
            grove::plant(dst,unused,id,{x,y,t.height(x,y,land)-.16f},h,width,false,1.04f,.1f,0,0,true);
        }
    }
    if(!secondary.empty()){
        // The two page layers can be built in either order. The first
        // pass's leaders were replayed above, without reading a live mesh.
        pilotveg::returns::Spacing room(t.x,t.y,600,600,layer.woody);
        for(auto& p:leaders)room.occupy(p.x,p.y,p.h);
        // Reserve the adjoining survey cells across each seam too. Use
        // the resident gutter, independent of neighbouring page residency.
        auto border=[&](int i,int j){
            int k=cells[(j+2)*124+i+2];
            if(k>=3&&k<64)room.occupy(t.x+5*i+2.5f,t.y+5*j+2.5f,k*.5f);
        };
        for(int i=-1;i<=120;i++){
            border(i,-1);border(i,120);
            if(i>=0&&i<120){border(-1,i);border(120,i);}
        }
        std::sort(secondary.begin(),secondary.end(),[](auto& a,auto& b){
            return a.h==b.h?a.key<b.key:a.h>b.h;
        });
        for(auto& p:secondary)if(room.clear(p)&&!atlas.covers(p.x,p.y,xc::places::Vegetation,1.3f)&&(!airfieldPage||!airdrome::keepClear(p.x,p.y)))
            room.plant(layer.woody,p,t.height(p.x,p.y,land));
    }
    if(entry.tier&&!t.core){
        xcgardens::draw(t,land,entry,detail,dst);
        if(detail)xcstreets::margins(t,land,entry,dst);
        if(!detail)xcwild::hedges::growth(t,land,entry,dst,planted);
        xcwild::draw(t,land,entry,detail,dst,leaders);
        if(paintStructures){
            xcmeadows::draw(t,land,entry,detail,dst);
            xcfootways::draw(t,land,entry,detail,dst);
            xcstreets::draw(t,land,entry,detail,dst);
        }
    }else if(detail&&!t.core)roadDetail::add(t,land,dst);
    if(!detail&&paintStructures&&entry.extended)xc::structures::draw(dst,land,t.x,t.y);
    if(paintStructures)xc::places::draw(dst,atlas,detail?2:1);
    if(paintStructures&&entry.extended)xc::architecture::page(dst,land,t.x,t.y,detail);
    if(paintStructures)tennyson::draw(dst,t,land,detail);
    if(!nearFeet.empty()){
        layer.feet=uint32_t(nearFeet.size());
        dst.insert(dst.end(),nearFeet.begin(),nearFeet.end());
    }
    // Both the background worker and the immediate page path end here.
    pilotveg::Capture::exposure(layer.woody);
}
inline void Window::update(const Land& land,Vec3 eye,Vec3 front,Vec3 right,Vec3 up,float th,float tv,const Mesh* ground,float buildingScale){
    if(!data)return;
    int u=int(std::floor((eye.x-west)/600.f)),v=int(std::floor((eye.y-south)/600.f));
    if(u!=lastX||v!=lastY||pending){
        // At a normal cell crossing, decompress and upload the new,
        // invisible fringe over several frames. A seek or flight reset
        // always resolves everything within drawing and shadow range now.
        int spare=2;
        pending=false;
        for(int j=v-5;j<=v+5;j++)for(int i=u-5;i<=u+5;i++){
            auto& ptr=cache[slot((i%ring+ring)%ring,(j%ring+ring)%ring)];
            if(!valid(i,j)){ptr.reset();continue;}
            if(ptr&&ptr->id==j*columns+i)continue;
            float dx=std::max(0.f,std::abs(west+i*600+300-eye.x)-300.f);
            float dy=std::max(0.f,std::abs(south+j*600+300-eye.y)-300.f);
            if(dx*dx+dy*dy>2999.f*2999.f&&spare--<=0){ptr.reset();pending=true;continue;}
            // No wait, even after a teleport or reversal. Only consume
            // a completely decoded page with the exact requested ID.
            int id=j*columns+i;
            std::shared_ptr<Page> q;
            for(auto& ready:incoming)if(ready&&ready->id==id){q=std::move(ready);break;}
#ifdef DOWNS_FRAME_METRICS
            if(q&&flighttest::current.sample)++flighttest::current.sample->prefetched;
#endif
            if(!q){
                q=std::make_shared<Page>();
                if(!q->load(*data,id)){faults++;ptr.reset();continue;}
            }
            ptr=std::move(q);
#ifdef DOWNS_FRAME_METRICS
            if(auto* r=flighttest::current.sample)++r->pages;
#endif
        }
        lastX=u;lastY=v;
    }
    nextSlot=-1;
    float nearest=1.f;
    for(auto& cell:cache)if(cell){
        auto& t=*cell;auto& e=data->table[t.id];
        float x=t.x+300-eye.x,y=t.y+300-eye.y,z=t.z[30*61+30]-eye.z;
        auto proj=[&](Vec3 dir){return dir.x*x+dir.y*y+dir.z*z;};
        float ahead=proj(front);
        float altitude=-z;
        float radius=e.spans.empty()?513.f:826.f;
        if(t.z[30*61+30]>360||t.river)radius=std::max(radius,648.f);
        auto* structures=e.extended?xc::structures::page(land,t.x,t.y):nullptr;
        auto place=xc::places::cell(land,t.x,t.y);
        t.bridgeNeighbour=place.contains(xc::places::Deck);
        if(place.span)radius=std::max(radius,745.f);
        if(structures)radius=std::max(radius,structures->radius);
        bool visible=ahead> -radius&&std::abs(proj(right))<ahead*th+radius*std::sqrt(1+th*th)
                         &&std::abs(proj(up))<ahead*tv+radius*std::sqrt(1+tv*tv);
        // Fraction of a small look-ahead margin outside the four sides.
        // Reuse the exact visibility test above to decide what to draw.
        float outside=std::max({-ahead-radius,
            std::abs(proj(right))-ahead*th-radius*std::sqrt(1+th*th),
            std::abs(proj(up))-ahead*tv-radius*std::sqrt(1+tv*tv)});
        float angle=std::max(0.f,outside)/(.16f*std::max(200.f,ahead+radius));
        // Distance to the nearest part of this page, with a margin for
        // overhanging crowns, long roof planes and bridges owned at midpoint.
        float dx=std::max(0.f,std::abs(x)-300.f),dy=std::max(0.f,std::abs(y)-300.f);
        float overhang=!e.spans.empty()?259.f:e.raw>planOffset?116.f:32.f;
        if(place.span)overhang=std::max(overhang,229.f);
        if(structures)overhang=std::max(overhang,structures->overhang);
        float reach=std::sqrt(dx*dx+dy*dy)-overhang;
        auto show=[&](Layer& layer,bool eligible,float limit,auto create){
            layer.draw=eligible&&visible&&reach<limit&&
                (&layer==&t.relief||altitude<limit+360.f);
            if(layer.draw&&!layer.serial){create();layer.serial=++seq;}
            if(layer.serial&&reach>limit+230.f)layer=Layer{};
            if(!layer.serial&&eligible&&(&layer!=&t.relief)&&altitude<limit+360.f){
                float rank=std::max(angle,(reach-limit)/44.f);
                if(rank<nearest){
                    nextSlot=int(&cell-cache.data());nextPart=(&layer==&t.life?1:2);
                    nearest=rank;
                }
            }
        };
        // The existing detailed strip keeps its own roads, turf and trees.
        float meshPitch=t.pitch();
        if(t.native){
            float r=t.relief.step==2.5f?885.f:770.f;
            if(dx*dx+dy*dy+altitude*altitude>r*r)meshPitch=5.f;
            if(t.relief.serial&&t.relief.step!=meshPitch)t.relief=Layer{};
        }
        show(t.relief,!t.core||t.river,2710.f,[&]{
            t.relief.step=meshPitch;
            surface(t,land,ground,foundations.empty()?nullptr:&foundations[t.id],
                    foundationIndices.empty()?nullptr:foundationIndices.data());
        });
        show(t.life,!t.core||t.river||e.raw>planOffset||!e.spans.empty()||structures||place.span,2740.f,[&]{landscape(t,land,e,false);});
        show(t.facade,place.span||e.wet||e.raw>planOffset||!t.core||!e.spans.empty(),715.f*buildingScale,[&]{landscape(t,land,e,true);});
    }
}
}
