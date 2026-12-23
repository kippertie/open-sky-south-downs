#pragma once
#include "FrameMetrics.hpp"
#include "Reach.hpp"
#include "Ridge.hpp"
#include "TreeReturns.hpp"
#include "CrossingMesh.hpp"
#include "Quays.hpp"
#include <zlib.h>
#include <cstring>

namespace reach {
constexpr int elevationOffset=3*texels+124*124;
constexpr int planOffset=elevationOffset+2*61*61;
inline bool Region::load(const std::string& root){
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
inline bool Page::load(const Region& region,int i){
    if(i<0||size_t(i)>=region.table.size()||!region.table[i].packed)return false;
    const auto& e=region.table[i];uLongf raw=e.raw;
    source.resize(e.raw);
    if(uncompress(source.data(),&raw,region.bytes.data()+e.start,e.packed)!=Z_OK||raw!=e.raw)return false;
    id=i;x=west+(i%columns)*600;y=south+(i/columns)*600;
    core=x>=0&&y>=0&&x<24000&&y<9000;
    auto p=source.data()+elevationOffset;
    for(int j=0;j<=60;j++){
        int v=0;
        for(int k=0;k<=60;k++){
            int16_t dh;memcpy(&dh,p,2);p+=2;v+=dh;
            if(v>5000||v< -500)return false;
            z[j*61+k]=v*.1f;
        }
    }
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
    if(!region.offsets.empty()){
        auto start=region.offsets[i],n=region.offsets[i+1]-start;
        if(n){
            thread_local std::vector<unsigned char> plane(3*texels);
            bool detailed=x>=-41400&&x< -27000&&y>=28200&&y<42600;
            uLongf length=(detailed?3:2)*texels,expected=length;
            if(uncompress(plane.data(),&length,region.fields.data()+start,n)!=Z_OK||length!=expected)return false;
            for(int j=0;j<texels;j++)pasture[j]=plane[j]|(plane[j+texels]<<8);
            if(detailed)cultivation.assign(plane.begin()+2*texels,plane.end());
        }
    }
    map.resize(texels);
    auto r=source.data(),route=r+texels,kind=route+texels,c=kind+texels;
    // Reach.bin retains 5 m survey classes before interpolation. Only
    // bit 7 is a structure. Bit 6 on its own is a parked-car heading.
    // The independent 2 m paving survey gives the actual car park extent.
    const bool hasBuilt=source.size()>planOffset||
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
        if((kind[v]&3)==1&&r[v]<128)river=true;
        // R is signed shoreline distance, G a transport class, B the height
        // of a blocker. A carries water type and deck contact, or on
        // dry ground only, one of 31 directions for cultivated parcels.
        uint32_t material=kind[v]<8?kind[v]*32:kind[v]/8;
        map[v]=uint32_t(r[v])|(uint32_t(route[v])<<8)|(h<<16)|(material<<24);
        if(hasBuilt){
            auto roof=[](int a){return (a&128)?(a&63):0;};
            float lo=(1-u)*roof(cp[0])+u*roof(cp[1]),hi=(1-u)*roof(cp[124])+u*roof(cp[125]);
            auto height=uint8_t((lo+(hi-lo)*b)*4.f+.5f);
            bool parking=route[v]==138&&height==0&&dryPlot(v);
            built[v]={height,uint8_t(parking?1:128)};
        }
    }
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
        if((use!=0&&use!=7)||l<3.1f||w<2.f)continue;
        float reach=std::clamp(2.5f*w,9.f,16.f);
        int y0=std::max(0,int((b-hy-reach)*.5f)+3),y1=std::min(side-1,int((b+hy+reach)*.5f)+5);
        int x0=std::max(0,int((u-hx-reach)*.5f)+3),x1=std::min(side-1,int((u+hx+reach)*.5f)+5);
        for(int j=y0;j<=y1;j++)for(int k=x0;k<=x1;k++){
            int n=j*side+k;
            auto& cell=built[n];
            if(cell.roof||route[n]||!dryPlot(n))continue;
            float dx=2*k-7-u,dy=2*j-7-b;
            float a=std::max(0.f,std::abs(cs*dx+sn*dy)-l);
            float bside=std::max(0.f,std::abs(cs*dy-sn*dx)-w);
            float d2=a*a+bside*bside;
            if(d2<=0.f||d2>=reach*reach)continue;
            float influence=elements::ease(1.f-d2/(reach*reach));
            cell.surface=std::max(cell.surface,uint8_t(128.5f+127.f*influence));
        }
    }
    return true;
}
inline float Page::height(float a,float b,const Land& land)const{
    if(a<x||a>x+600||b<y||b>y+600)return float(land.height(a,b));
    float ix=.1f*(a-x),iy=.1f*(b-y);
    int u=std::min(59,int(ix)),v=std::min(59,int(iy));
    auto p=z+61*v+u;ix-=u;iy-=v;
    float h=(1.f-iy)*(p[0]+ix*(p[1]-p[0]))+iy*(p[61]+ix*(p[62]-p[61]));
    auto px=at(a,b);
    float shore=(float(px&255)-128.f)*.25f;
    // The original mesh hands off to the new relief over 40 m. Both use
    // the interior edge of the legacy triangulation at the exact boundary.
    float edge=std::max({-a,a-24000.f,-b,b-9000.f});
    if(edge<=40.f){
        float old=float(RoadGrade::ground(land,a,b));
        float mix=std::max(elements::ease(edge*.025f),(((px>>29)&3)==1?1.f:0.f)*elements::ease((14.f-shore)*.1f));
        h=old+mix*(h-old);
    }
    if(((px>>29)&3)==1&&shore<1.f)h=.76f;
    return h;
}
// Reconstruct 10 m relief around the eye. Pages with tidal water resolve
// every 5 m. Midpoints on shared outer edges follow one 10 m profile.
inline void surface(Page& t,const Land& land,const Mesh* ground=nullptr,
                    const std::vector<Window::Base>* pieces=nullptr,const uint32_t* remap=nullptr){
    auto& m=t.relief.mesh;
    int d=t.river?5:10,N=600/d;
    std::vector<Vertex> grid((N+1)*(N+1));
    auto node=[&](int i,int j)->Vertex&{return grid[j*(N+1)+i];};
    for(int j=0;j<=N;j++)for(int i=0;i<=N;i++){
        float x=t.x+i*d,y=t.y+j*d;
        node(i,j).p={x,y,t.height(x,y,land)};
    }
    if(d==5)for(int n=1;n<N;n+=2)for(int i:{0,N}){
        node(i,n).p.z=(node(i,n-1).p.z+node(i,n+1).p.z)*.5f;
        node(n,i).p.z=(node(n-1,i).p.z+node(n+1,i).p.z)*.5f;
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
        for(const auto& v:m)out.push_back(target[int(v.p.y-t.y)/d*(N+1)+int(v.p.x-t.x)/d]);
    }
}
#include "Orchards.hpp"
#include "ReachRoads.hpp"
template<class Emit> inline void forHouses(const Page& t,Emit emit){
    for(size_t i=planOffset;i+11<=t.source.size();i+=11){
        uint16_t v[5];memcpy(v,t.source.data()+i,10);
        float x=t.x+v[0]*.01f,y=t.y+v[1]*.01f,a=int16_t(v[2])*.0001f;
        if(v[0]>60000||v[1]>60000||v[3]>21000||v[4]<100||v[4]>9900)continue;
        ridge::House h{{x,y},{std::cos(a),std::sin(a)},v[3]*.01f,v[4]*.01f,t.source[i+10],0};
        if((t.at(x,y)&255)<120||quays::replace(x,y)||airdrome::customBuilding(x,y))continue;
        int hint=int(t.at(x,y)>>16)&255;
        if((h.use==0||h.use==3||h.use==7)&&hint>71)h.style=std::min(5,int(hint/22));
        emit(h);
    }
}
inline void landscape(Page& t,const Land& land,const Entry& entry,bool detail){
    auto& layer=detail?t.facade:t.life;
    auto& dst=layer.mesh;
    pilotveg::Capture vegetation(layer.woody,dst);
    auto height=[&](ridge::XY p){return t.height(p.x,p.y,land);};
    Mesh extra;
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
    forHouses(t,[&](const ridge::House& h){
        auto roof=ridge::Roof(h);
        roof.draw(h,dst,detail,height);
        if(detail&&!t.core&&(h.use==0||h.use==7)&&h.l>6.2f&&h.w>4.f){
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
                    if(!freePlot(p.x,p.y))continue;
                    auto high=(j==n-1&&roll(372)<.33f)?3.2f+3.4f*roll(373):hedge+.36f*roll(375+j);
                    grove::plant(dst,extra,roof.key+193*j,{p.x,p.y,height(p)-.27f},high,1.34f,false,.94f,.14f);
                }
            }
        }
    });
    quays::Location bank{dst,t,land,detail};bank.draw();
    // Marked parking is sparse and tied to the long axis of each mapped lot.
    if(detail&&!t.core){
        auto c=t.source.data()+3*texels;
        for(int j=2;j<122;++j)for(int i=2;i<122;i++){
            int code=c[j*124+i];if((code&192)!=64)continue;
            float x=t.x+(i-2)*5+2.5f,y=t.y+(j-2)*5+2.5f;
            uint32_t id=uint32_t(x+42000)*7399u+uint32_t(y+16200)*24593u;
            if(ridge::grain(id+6)>.42f||airdrome::onStand(x,y))continue;
            float a=(code&63)*.049087385f;
            ridge::XY p{x,y},n{-sinf(a),cosf(a)};
            float z=t.height(x,y,land);
            if(std::abs(height(p+n*2.f)-height(p-n*2.f))>.6f)continue;
            auto f=n*(ridge::grain(id+9)>.5f?1.f:-1.f);
            int model=ridge::grain(id+7)<.24f?1:0;
            roadVehicle(dst,{x,y,z},{f.x,f.y,0},model,int(ridge::grain(id+1)*8.f),228.,1.,
                [&](double x,double y){return double(t.height(float(x),float(y),land));});
        }
    }
    if(!detail)for(auto& d:t.deck)d.clear();
    for(const auto& bridge:entry.spans)crossing::build(bridge,dst,land,t,detail,nullptr,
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
            float x=t.x+(i+di%124)*5.f+.3f+noise()*4.4f;
            float y=t.y+(j+di/124)*5.f+.3f+noise()*4.4f;
            if(airfieldPage&&airdrome::keepClear(x,y))continue;
            auto px=t.at(x,y);if((px&255)<137||((px>>8)&255)>80||(px>>31))continue;
            if(t.core&&(px&255)>230&&noise()>.23f)continue;
            float h=std::min(28.f,best*.5f)*(.91f+.16f*noise());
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
                float a=t.x+(i+off%124)*5.f+1.f+ridge::grain(key+1)*3.f;
                float b=t.y+(j+off/124)*5.f+1.f+ridge::grain(key+2)*3.f;
                auto q=t.at(a,b);
                if((q&255)<140||((q>>8)&255)>24||(q>>31)||std::hypot(a-x,b-y)<3.f)continue;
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
        for(auto& p:secondary)if(room.clear(p)&&(!airfieldPage||!airdrome::keepClear(p.x,p.y)))
            room.plant(layer.woody,p,t.height(p.x,p.y,land));
    }
    if(detail&&!t.core)roadDetail::add(t,land,dst);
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
        float radius=e.spans.empty()?513.f:826.f;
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
        float reach=std::sqrt(dx*dx+dy*dy)-(!e.spans.empty()?259.f:e.raw>planOffset?116.f:32.f);
        auto show=[&](Layer& layer,bool eligible,float limit,auto create){
            layer.draw=eligible&&visible&&reach<limit&&
                (&layer==&t.relief||eye.z<limit+360.f);
            if(layer.draw&&!layer.serial){create();layer.serial=++seq;}
            if(layer.serial&&reach>limit+230.f)layer=Layer{};
            if(!layer.serial&&eligible&&(&layer!=&t.relief)&&eye.z<limit+360.f){
                float rank=std::max(angle,(reach-limit)/44.f);
                if(rank<nearest){
                    nextSlot=int(&cell-cache.data());nextPart=(&layer==&t.life?1:2);
                    nearest=rank;
                }
            }
        };
        // The existing detailed strip keeps its own roads, turf and trees.
        show(t.relief,!t.core||t.river,2710.f,[&]{
            surface(t,land,ground,foundations.empty()?nullptr:&foundations[t.id],
                    foundationIndices.empty()?nullptr:foundationIndices.data());
        });
        show(t.life,!t.core||t.river||e.raw>planOffset||!e.spans.empty(),2740.f,[&]{landscape(t,land,e,false);});
        show(t.facade,e.wet||e.raw>planOffset||!t.core||!e.spans.empty(),715.f*buildingScale,[&]{landscape(t,land,e,true);});
    }
}
}
