// Build a spatial index of field-sized flocks/herds. Inputs are aggregate
// assumptions about an area, never actual farm locations or observations.
// Each 6 km cell has an independent random stream. A work-stealing batch of
// threads changes neither placement nor the order of the finished file.
#include "HerdFormat.hpp"
#include <array>
#include <vector>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <fstream>
#include <algorithm>
#include <filesystem>
#include <sstream>
#include <cstdint>
#include <iostream>
#include <thread>
#include <mutex>
#include <chrono>
#include <atomic>
#include <stdexcept>
#include <sys/mman.h>
#include <unistd.h>
#include <fcntl.h>
#include <zlib.h>
using namespace grazing;
namespace fs=std::filesystem;
namespace {
constexpr int W=1080,H=1700,D=1000,K=D*D;
constexpr double circle=6.283185307179586;
using Byte=uint8_t;
struct Source{
    int e,n,sheep,cattle,beef,dairy;
    double area,suitable;
    int page0()const{return (e-64000)/600+(n+4200)/600*W;}
    std::string tile()const{return std::to_string(e)+"_"+std::to_string(n);}
};
struct Seed{
    uint32_t s;
    uint32_t next(){
        uint32_t n=(s+=0x9e3779b9u);
        n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);
    }
    double u(){return (next()>>8)*(.000000059604644775390625);}
    bool pass(double p){return u()<p;}
    int index(int n){return int((uint64_t(next())*n)>>32);}
    double normal(){return (u()+u()+u()+u()-2.)*1.73205080756888;}
    double spread(){return u()*2.-1.;}
    int varied(double base,double scale,int lo,int hi){
        return std::clamp(int(std::round(base*std::exp(scale*normal()))),lo,hi);
    }
};
struct Mapping{
    const Byte* raw;size_t bytes;
    Mapping(fs::path src,size_t len):bytes(len){
        if(fs::file_size(src)!=len)throw std::runtime_error("Wrong size "+src.string());
        int fd=open(src.c_str(),O_RDONLY);
        raw=static_cast<const Byte*>(mmap(nullptr,len,PROT_READ,MAP_PRIVATE,fd,0));
        if(raw==MAP_FAILED)throw std::runtime_error("Cannot read "+src.string());
        close(fd);
    }
    ~Mapping(){munmap((void*)raw,bytes);}
};
struct Land{
    Mapping heights,cover,core;
    explicit Land(fs::path root,fs::path home):heights(root/"Ground.bin",560000000),cover(root/"Cover.bin",875000000),
          core(home/"Core.bin",8640000){}
    bool downs(int x,int y)const{
        x-=502000;y-=108000;
        if(x<0||y<0||x>=24000||y>=9000)return true;
        return core.raw[(y/5)*4800+x/5]!=0;
    }
    int elevation(int x,int y)const{
        if(x<0||x>=700000||y<0||y>=1000000)return 2000;
        return ((const int16_t*)heights.raw)[(y/50)*14000+x/50]/10;
    }
    int coverClass(int x,int y)const{
        if(x<0||x>=700000||y<0||y>=1000000)return 0;
        return ((cover.raw[(y/20)*17500+x/40]>>(4*((x/20)&1)))&7);
    }
    bool fringe(int x,int y)const{
        int wood=0;
        for(int d:{40,80,120}){
            for(int s:{-1,1}){
                wood+=coverClass(x+d*s,y)==2;
                wood+=coverClass(x,y+d*s)==2;
                wood+=coverClass(x+d*s,y+d*s)==2;
                wood+=coverClass(x-d*s,y+d*s)==2;
            }
            if(wood>=2)return true;
        }
        return false;
    }
    bool grass(int x,int y)const{
        if(x<0||x>=700000||y<0||y>=1000000)return false;
        int q=cover.raw[(y/20)*17500+x/40];
        return ((q>>(4*((x/20)&1)))&7)==1;
    }
};
template<class T>void read(const fs::path& file,std::vector<T>& data){
    std::ifstream in(file,std::ios::binary|std::ios::ate);
    auto size=in.tellg();
    std::vector<Byte> compressed(size);
    in.seekg(0);
    uLongf bytes=data.size()*sizeof(T);
    if(!in.read((char*)compressed.data(),size)||uncompress((Byte*)data.data(),&bytes,compressed.data(),size)!=Z_OK||
            bytes!=data.size()*sizeof(T))throw std::runtime_error("Cannot read "+file.string());
}
struct Totals{
    int planned[Families]{},placed[Families]{},groups[Families]{},small[Families]{};
    int habitat[9]{},grade[8]{};
    int ready=0,rough=0,raw=0,eligible=0;
    int total=0,pages=0;
    int64_t sumE=0,sumN=0;
    int extent[3]{};
    std::string list;
};
struct Result{
    Totals data;
    std::vector<Head> pages[100];
};
struct Offered{
    int x,y,zone;
    Byte coat;
};
enum Zone {Rough,Meadow,Green,Paddock,Moor,Zones};
struct Block{
    std::vector<uint16_t> field,stamp;
    std::vector<Byte> habitat,allow,free,occupied;
    std::vector<int> anchor[Zones];
    std::vector<int> found;
    std::vector<Offered> heads;
    std::vector<int> index;
    // Counts in 100 m squares are a crowding backstop. Scatter within
    // each group remains continuous across these artificial grid lines.
    uint8_t ha[3][3600]{};
    bool goatRange=false;
    int iteration=0;
    Source source{};
    const Land& land;
    Seed rng{};
    Block(const Land& t):field(K),stamp(K),habitat(K/4),allow(K),free(K),occupied(K),index(K),land(t){
        found.reserve(3400);heads.reserve(20000);
    }
    int X(int p)const{return source.e+(p%D)*6+3;}
    int Y(int p)const{return source.n+(p/D)*6+3;}
    int slope(int p)const{return field[p]>>13;}
    int grass(int p)const{return habitat[(p/D/2)*500+(p%D)/2];}
    int height(int p)const{return land.elevation(X(p),Y(p));}
    bool region(int p,int x,int y,int dx,int dy)const{
        return std::abs(X(p)-x)<dx&&std::abs(Y(p)-y)<dy;
    }
    bool wild(int p)const{
        // Habitat checks are still required inside each range.
        return region(p,424000,105000,13500,11500)||region(p,262000,76600,15600,13500)||
               region(p,283000,145500,17800,11300)||region(p,242300,144300,12500,10800);
    }
    bool feral(int p)const{
        // Illustrative grazing within broad landscapes, never observations.
        return region(p,276500,383800,1280,1380)||region(p,346900,154200,2080,906)||
               region(p,270550,149690,1210,690)||region(p,246700,573500,10800,10800)||
               region(p,267300,362200,9500,10600);
    }
    int deerKind(int p){
        int x=X(p),y=Y(p);
        double v=rng.u();
        if(y>565000&&(grass(p)==3||height(p)>247))
            return v<.138&&land.fringe(x,y)?Sika:RedDeer;
        if(region(p,283600,143900,19800,11700)&&v<.713)return RedDeer;
        if(region(p,395000,92100,11750,7550)&&v<.717)return Sika;
        if(region(p,618000,299400,47900,34800)&&v<.264)return WaterDeer;
        if(y>528000)return v<.742?Roe:v<.841?Sika:RedDeer;
        if(y<=414000&&x>360000&&v<.186)return Muntjac;
        if((region(p,428000,106000,21300,16400)||region(p,493000,136000,28500,29000))&&v<.734)return Fallow;
        return v<.763?Roe:Fallow;
    }
    double cost(int p)const{
        // A conservatively estimated local carrying capacity is applied
        // after attempting turnout. Never fill adjoining cropland.
        int h=grass(p);
        return (h==3?.16:h==2?.65:1.)*(slope(p)>=4?.5:1.);
    }
    void select(Totals& r){
        for(auto& a:anchor)a.clear();
        std::memset(ha,0,sizeof(ha));
        int goatCells=0;
        goatRange=false;
        heads.clear();
        std::fill(allow.begin(),allow.end(),Byte(0));
        std::fill(free.begin(),free.end(),Byte(0));
        std::fill(occupied.begin(),occupied.end(),Byte(0));
        std::fill(index.begin(),index.end(),-1);
        for(int v=1;v<999;v++)for(int u=1;u<999;u++){
            const int p=v*D+u;
            const uint16_t f=field[p];
            if(!f)continue;
            int h=grass(p);
            if(h<1||h>6)continue;
            int grade=f>>13;
            if(grade>5||((f&224)&&((f>>8)&31)<4))continue;
            int x=source.e+6*u+3,y=source.n+6*v+3;
            if(!land.grass(x,y)||!land.downs(x,y))continue;
            int z=land.elevation(x,y);
            if(z>736||z< -5)continue;
            // The old core is drawn from its own classification. It
            // has a second veto on crop plots, paths and canopy in flight.
            // Keep the four long-standing South Downs flocks undisturbed.
            if(x>=512470&&x<=514325&&y>=111680&&y<=112780)continue;
            int rights=0;
            if(h==5){
                if(grade<=2&&z<480)rights=1<<Pony;
            }else{
                if(grade<=(h==3?4:5))rights|=1<<Sheep;
                if(grade<=3&&h!=3&&z<=420)rights|=1<<Beef;
                if((h==1||h==4||h==6)&&grade<=2&&z<300)rights|=1<<Milk;
                if((h==1||h==2||h==4||h==6)&&grade<=2&&z<410)rights|=1<<Pony;
                if(z<590&&grade<=4)rights|=1<<Deer;
                if((h==1||h==2||h==3||h==4||h==6)&&grade<=4)rights|=1<<Caprine;
            }
            allow[p]=Byte(rights);r.raw+=int(rights!=0);
        }
        double landUnits=0.,cowUnits=0.,milkUnits=0.;
        for(int v=1;v<999;v++)for(int u=1;u<999;u++){
            int p=v*D+u;
            if(!allow[p])continue;
            // 8 neighbours on this side of the same parcel boundary,
            // so all repeated poses retain a clear, grass-covered buffer.
            int ok=allow[p];
            for(int q:{p-D-1,p-D,p-D+1,p-1,p+1,p+D-1,p+D,p+D+1})
                if((field[q]&255)!=(field[p]&255)){ok=0;break;}else ok&=allow[q];
            if(!ok)continue;
            int h=grass(p);
            bool rough=h==2||h==3;
            int ring=h==5?Paddock:h==3?Moor:h==2?Rough:h==6||h==4?Green:Meadow;
            anchor[ring].push_back(p);
            free[p]=Byte(ok);
            if(ok&(1<<Sheep))landUnits+=cost(p);
            if(ok&(1<<Beef))cowUnits+=cost(p);
            if(ok&(1<<Milk))milkUnits+=cost(p);
            ++r.eligible;r.rough+=rough;
            if((ok&(1<<Caprine))&&feral(p))++goatCells;
        }
        // June controls include housed animals,
        // calves and breeding stock, and holdings with fields elsewhere.
        // These illustrative fractions model an outdoor summer peak.
        double milk=std::min(double(source.cattle),source.dairy*1.22);
        double beeves=std::max(0.,source.cattle-milk);
        r.planned[Sheep]=int(std::round(source.sheep*.918));
        r.planned[Beef]=int(std::round(beeves*.751));
        r.planned[Milk]=int(std::round(milk*.625));
        // Conservative upper bounds on crowded cells (all clear interior
        // land, after 8-way erosion). Empty blocks stay empty.
        r.extent[Sheep]=int(landUnits*.131);
        r.extent[Beef]=int(cowUnits*.05);
        r.extent[Milk]=int(milkUnits*.074);
        // Explicit equestrian pasture and occasional free-ranging ponies.
        int spots=int(anchor[Paddock].size());
        int pony=std::min(64,int(std::round(spots*.013)));
        bool semi=wild(500500)&&r.rough>4500;
        int extras=semi?rng.varied(48,.54,9,142):0;
        double farmland=anchor[Green].size()+anchor[Meadow].size()*.47;
        int other=farmland>1450?std::min(57,int(std::round(farmland*.000114*(.31+rng.u()*1.64)))):0;
        r.planned[Pony]=pony+extras+other;
        // Use an independent stream to keep stocking choices independent
        // of the rarer wildlife tests. Woodland edges are sampled again
        // at each chosen location. Moorland herds can graze out in the open.
        Seed fauna{rng.s^0x78e5bd6bu};
        int edges=0,places=0;
        for(int j=10512;j<989990;j+=1549){
            if(!(free[j]&(1<<Deer)))continue;
            ++places;
            edges+=land.fringe(X(j),Y(j));
        }
        int woodland=edges?std::min(46,fauna.varied(1.+.686*edges,.639,0,43)):0;
        int open=(source.n>557000&&r.rough>26000)?fauna.varied(r.rough*.000087,.59,2,112):0;
        if(places>1)r.planned[Deer]=woodland+open;
        if(goatCells>=26){
            goatRange=true;
            r.planned[Caprine]=fauna.varied(std::min(28.,5.+goatCells*.0017),.42,4,46);
        }else if(farmland>21000&&fauna.pass(.126)){
            r.planned[Caprine]=fauna.varied(9,.756,3,36);
        }
    }
    int pick(int family,int i,bool special){
        int best=-1;
        double maxScore=-1;
        auto total=[&](int z){return int(anchor[z].size());};
        double w[Zones];
        switch(family){
            case Milk:w[Rough]=0.;w[Green]=1.48;w[Meadow]=.74;w[Paddock]=w[Moor]=0.;break;
            case Beef:w[Rough]=.24;w[Green]=1.25;w[Meadow]=.82;w[Paddock]=w[Moor]=0.;break;
            case Pony:w[Rough]=special&&wild(500500)?1.:.22;w[Green]=.55;w[Meadow]=.51;w[Paddock]=1.;w[Moor]=0.;break;
            case Deer:w[Rough]=1.;w[Green]=.638;w[Meadow]=.533;w[Paddock]=0.;w[Moor]=.68;break;
            case Caprine:w[Rough]=goatRange?1.:.138;w[Green]=.749;w[Meadow]=.512;w[Paddock]=0.;w[Moor]=goatRange?.85:0.;break;
            default:w[Rough]=1.23;w[Green]=.773;w[Meadow]=.671;w[Paddock]=0.;w[Moor]=.143;break;
        }
        double limit=0.;
        for(int z=0;z<Zones;z++)limit+=(w[z]*=total(z));
        if(limit<=0.)return -1;
        for(int tryNo=0;tryNo<(family==Deer?57:family==Caprine&&goatRange?127:24);tryNo++){
            double choice=rng.u()*limit;
            int z=0;
            for(;z+1<Zones;z++)if((choice-=w[z])<=0.)break;
            if(family==Pony&&special&&total(Paddock)>0&&tryNo<14)z=Paddock;
            if(!total(z))continue;
            int p=anchor[z][rng.index(total(z))];
            if(!(free[p]&(1<<family))||index[p]>=0)continue;
            // Let low-capacity blocks run out of land. Keep other herds
            // out of a field already occupied by cattle or working horses.
            if(occupied[p]>0&&(i<5||occupied[p]!=family+1))continue;
            if(family==Caprine&&(goatRange!=feral(p)))continue;
            if(family==Deer&&!(source.n>557000&&grass(p)<=3&&grass(p)>=2)&&!land.fringe(X(p),Y(p)))continue;
            int gap=(field[p]>>8)&31;
            double edge=gap>0?std::min(1.,gap/19.):.66;
            double score=(.449+.55*edge)*(1.-.061*slope(p))*(occupied[p]?.112:1.)*(.62+.38*rng.u());
            if(score>maxScore){maxScore=score;best=p;}
            if(tryNo>=4&&best>=0&&maxScore>.31)break;
        }
        return best;
    }
    int style(int m,int p){
        double u=rng.u();
        bool north=source.n>=576000,west=source.e<310000;
        bool hill=height(p)>235||grass(p)==2||grass(p)==3;
        int x=X(p),y=Y(p);
        if(m==Sheep){
            if(x>302000&&x<356000&&y>480000&&y<547000&&u<.653)return GreyHill;
            if(hill){
                if(north&&u<.651)return Blackface;
                if(x<353000&&y>=164000&&y<391000&&u<.732)return WhiteHill;
                return u<.13?GreyHill:u<.55?Blackface:u<.826?WhiteHill:u<.969?Speckle:Heath;
            }
            return u<.31?Downland:u<.56?Mule:u<.784?Speckle:u<.921?WhiteHill:u<.961?DarkFleece:Blackface;
        }
        if(m==Beef){
            if(north&&west&&u<.216)return Highland;
            if(y>534000&&y<628000&&x<334000&&u<.223)return Galloway;
            if((north||hill)&&u<.579)return Angus;
            if(y>188000&&y<313000&&x>306000&&x<400000&&u<.469)return Hereford;
            return u<.273?Angus:u<.498?RedPoll:u<.643?Charolais:u<.815?Hereford:u<.931?Copper:Shorthorn;
        }
        if(m==Milk)return u<.863?Friesian:u<.924?Jersey:u<.969?RedPied:Ayrshire;
        if(m==Pony)return wild(p)?(u<.52?Fell:u<.71?Bay:u<.918?Dun:Grey):Bay+rng.index(8);
        if(m==Deer)return u<.293?Stag:Hind;
        return goatRange?WildGoat:Goat;
    }
    int groupSize(int family,int p){
        switch(family){
            case Sheep:return grass(p)==3?rng.varied(7,.57,3,19):grass(p)==2?
                            rng.varied(18,.684,4,85):rng.varied(51,.693,8,172);
            case Milk:return rng.varied(71,.516,22,171);
            case Beef:return rng.varied(24,.639,5,78);
            case Pony:return rng.varied(wild(p)?5:2.25,.61,1,13);
            case Deer:return source.n>557000&&grass(p)==3?rng.varied(13,.67,3,39):rng.varied(2.3,.64,1,8);
            default:return rng.varied(6,.6,3,15);
        }
    }
    void reach(int p,int family,int target,bool relax){
        // Flood a bounded, connected patch. A short distance across a
        // road, a watercourse or even a clipped hedge is never a shortcut.
        ++iteration;
        if(iteration>=65534){std::fill(stamp.begin(),stamp.end(),0);iteration=1;}
        int flags=1<<family;
        found.clear();found.push_back(p);stamp[p]=iteration;
        int r=std::min(42,int(5+std::sqrt(target)*(family==Sheep?1.84:2.41)));
        if(grass(p)==2||grass(p)==3)r=std::min(41,r+7);
        int x0=p%D,y0=p/D;
        for(unsigned i=0;i<found.size();++i){
            int a=found[i];
            for(int q:{a+D,a-D,a+1,a-1}){
                if(!(free[q]&flags)||stamp[q]==iteration||(field[p]&255)!=(field[q]&255))continue;
                if(occupied[q]&&(!relax||occupied[q]!=family+1))continue;
                int x=q%D-x0,y=q/D-y0;
                if(x*x+y*y>r*r)continue;
                stamp[q]=iteration;
                found.push_back(q);
            }
        }
    }
    // Minimum distances allow a small wandering arc, a moving head and
    // the full adult body even after the year's young have grown.
    static int radius(int coat){
        int c=family(coat);
        return c==Sheep||c==Caprine?103:c==Deer?159:c==Pony?202:197;
    }
    bool drop(int px,int py,int kind,double bearing,Byte draft,Byte mark,Result& r){
        if(px<600||py<600||px>=599400||py>=599400)return false;
        const int p=px/600+(py/600)*D;
        if(stamp[p]!=iteration||index[p]>=0)return false;
        int m=family(kind),plot=px/10000+60*(py/10000);
        if(m<3&&ha[m][plot]>=(m==Sheep?119:m==Milk?60:47))return false;
        int current=radius(kind);
        for(int q:{p-D-1,p-D,p-D+1,p-1,p+1,p+D-1,p+D,p+D+1}){
            int k=index[q];
            if(k<0)continue;
            int dist=radius(heads[k].coat)+current;
            int du=heads[k].x-px,dv=heads[k].y-py;
            if(du*du+dv*dv<dist*dist)return false;
        }
        int cell=px/60000+py/60000*10;
        int dir=int(std::floor(bearing*(256./circle)+.5))&255;
        Byte code=Byte(kind);
        r.pages[cell].push_back({uint16_t(px%60000),uint16_t(py%60000),Byte(dir),code,draft,mark});
        if(m<3)++ha[m][plot];
        index[p]=int(heads.size());
        heads.push_back({px,py,p,code});
        auto& t=r.data;
        t.placed[family(code)]++;t.habitat[grass(p)]++;
        t.small[family(code)]+=int((code&young)!=0);
        t.sumE+=px;t.sumN+=py;++t.total;
        t.grade[slope(p)]++;
        return true;
    }
    int scatter(int p,int m,int wanted,bool relax,Result& r){
        reach(p,m,wanted,relax);
        int viable=int(found.size());
        if(viable<9)return 0;
        int start=int(heads.size());
        int target=std::min(wanted,std::max(1,int(viable*(m==Sheep?.416:m==Pony?.106:.216))));
        if(target<3&&wanted>7&&!relax)return 0;
        int colour=style(m,p);
        int patches=std::min(17,std::max(1,1+target/(m==Sheep?8:10)));
        int centre[18];centre[0]=p;
        for(int i=1;i<patches;i++)centre[i]=found[rng.index(viable)];
        double bearing=circle*rng.u();
        // Flocks on hills often graze across a slope rather than all
        // facing directly up or downhill.
        if(slope(p)>1){
            int x=X(p),y=Y(p);
            int dx=land.elevation(x+40,y)-land.elevation(x-40,y);
            int dy=land.elevation(x,y+40)-land.elevation(x,y-40);
            if(std::abs(dx)+std::abs(dy)>4)bearing=std::atan2(dx,-dy)+(rng.pass(.5)?3.14159265:0.);
        }
        bool rough=grass(p)==2||grass(p)==3||height(p)>265;
        Byte lot=rng.index(256),tag=rng.index(256);
        if(m==Deer){
            int species=deerKind(p);
            tag=uint8_t((tag&31)|(species<<5));
            if(species==Muntjac||species==WaterDeer)target=std::min(2,target);
            else if(species==Roe)target=std::min(5,target);
        }
        bool dye=m==Sheep&&rng.pass(.348);
        double spread=(m==Sheep?8.59:m==Pony?14.6:m==Deer?7.6:13.66)*(.793+.662*rng.u());
        if(rough&&m==Sheep)spread*=1.63;
        int n=0;
        for(int i=0;i<target*9+27&&n<target;i++){
            int x,y;
            if(i<target*4+8){
                int c=i?centre[rng.index(patches)]:p;
                x=(c%D)*600+300+int(std::round(100.*spread*rng.normal()));
                y=(c/D)*600+300+int(std::round(79.*spread*rng.normal()));
            }else{
                int c=found[rng.index(viable)];
                x=c%D*600+rng.index(532)+34;y=c/D*600+rng.index(532)+34;
            }
            double direction=bearing+.641*rng.normal()+(rng.pass(.27)?3.14159265:0.);
            bool mixed=rng.pass(m==Pony?.418:m==Beef?.196:m==Sheep?.085:.053);
            int looks=mixed?style(m,p):colour;
            if(m==Deer&&n&&rng.pass(.89))looks=Hind;
            int coat=looks|(rough?upland:0)|(dye&&rng.pass(.81)?marked:0);
            if(!drop(x,y,coat,direction,lot,tag,r))continue;
            ++n;
            double pairs=m==Sheep?.749:m==Beef?.37:m==Milk?.071:m==Pony?.084:m==Deer?.192:.138;
            if(n>=target||!rng.pass(pairs))continue;
            int youngCount=(m==Sheep&&rng.pass(.247))?2:1;
            for(int j=0;j<youngCount&&n<target;j++){
                for(int k=0;k<9;k++){
                    double t=rng.u()*circle;
                    double radiusM=(((m==Sheep||m==Caprine)?2.29:4.293)+rng.u()*3.01)*(1.+k*.117);
                    int u=x+int(radiusM*100.*std::cos(t)),v=y+int(radiusM*100.*std::sin(t));
                    if(drop(u,v,coat|young,direction+.82*rng.normal(),lot,tag,r)){++n;break;}
                }
            }
        }
        if(n){
            r.data.groups[m]++;
            // Space different flocks apart while allowing a large herd
            // to divide into several small clusters in the same pasture.
            int avoid=int(m==Pony?4.:rough?3.:m==Sheep?4.:6.);
            for(int z=start;z<int(heads.size());z++){
                int c=heads[z].zone;
                int x=c%D,y=c/D;
                for(int j=std::max(0,y-avoid);j<=std::min(999,y+avoid);++j){
                    int a=j*1000+std::max(0,x-avoid),b=j*1000+std::min(999,x+avoid);
                    for(int index=a;index<=b;index++)
                        if(!occupied[index])occupied[index]=Byte(m+1);
                        else if(occupied[index]!=m+1)occupied[index]=255;
                }
            }
        }
        return n;
    }
    void run(const Source& s,const fs::path& root,Result& result){
        source=s;
        rng={0x81d5a6f7u^(unsigned(s.e)*7777u+unsigned(s.n)*3893u)};
        auto& t=result.data;t.ready=1;
        read(root/"fields"/(s.tile()+".mask"),field);
        read(root/"habitat"/(s.tile()+".bin"),habitat);
        select(t);
        int remaining[Families];
        for(int m=0;m<Families;m++)remaining[m]=m>Milk?t.planned[m]:std::min(t.extent[m],t.planned[m]);
        int failed[Families]{};
        int cycle=0;
        // Alternate livestock types so that small fragments of appropriate
        // grass go to their most restricted grazing candidate first.
        for(;;){
            bool more=false;
            for(int m:{Pony,Milk,Beef,Sheep,Deer,Caprine}){
                if(!remaining[m]||failed[m]>=13)continue;
                more=true;
                int p=pick(m,failed[m],m==Pony&&t.placed[m]<int(anchor[Paddock].size()*.013));
                if(p<0){failed[m]++;continue;}
                int count=std::min(remaining[m],groupSize(m,p));
                int n=scatter(p,m,count,failed[m]>=5,result);
                if(n)failed[m]=0;else failed[m]++;
                remaining[m]-=n;
            }
            if(!more)break;
            if(++cycle>25000)throw std::runtime_error("Bad area controls");
        }
        for(auto& v:result.pages)t.pages+=!v.empty();
    }
};
} // namespace


int main(int argc,char** argv){
    if(argc<6){
        fprintf(stderr,"settle BUILD_DIR SCENERY_ROOT CONTROLS_TSV OUTPUT_JUNE_BIN THREADS [northLimit]\n");
        return 1;
    }
    fs::path root=argv[1],resources=argv[2],survey=argv[3],dest=argv[4];
    int workers=std::clamp(std::atoi(argv[5]),1,14);
    int ceiling=argc>6?std::atoi(argv[6]):1500000;
    auto start=std::chrono::steady_clock::now();
    auto elapsed=[&]{return std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();};
    Land land(resources/"Britain",root/"fields");
    std::ifstream file(survey);
    std::string line;
    std::getline(file,line);
    std::vector<Source> src;
    std::array<long long,6> inside{},outside{};
    int clipped=0;
    while(std::getline(file,line)){
        Source s;std::istringstream r(line);
        if(!(r>>s.e>>s.n>>s.sheep>>s.cattle>>s.beef>>s.dairy>>s.area>>s.suitable))
            throw std::runtime_error("Invalid official control");
        if(s.n>ceiling)continue;
        bool here=fs::exists(root/"fields"/(s.tile()+".mask"));
        auto& stats=here?inside:outside;
        stats[0]+=s.sheep;stats[1]+=s.cattle;stats[2]+=s.dairy;
        if(!here){++clipped;continue;}
        if(!fs::exists(root/"habitat"/(s.tile()+".bin")))
            throw std::runtime_error("Habitat not ready "+s.tile());
        if((s.e-64000)%6000||(s.n+4200)%6000||s.e<64000||s.n< -4200||s.e>706000||s.n>1009800)
            throw std::runtime_error("Wrong lattice");
        src.push_back(s);
    }
    if(src.empty())return 2;
    std::vector<Result> rows(src.size());
    std::atomic<unsigned> work{0},done{0};
    auto next=[&](){
        Block block(land);
        for(;;){
            unsigned j=work.fetch_add(1);
            if(j>=src.size())return;
            block.run(src[j],root,rows[j]);
            unsigned n=++done;
            if(n%400==0||n==src.size()){
                printf("%u / %zu in %.2fs\n",n,src.size(),elapsed());std::fflush(stdout);
            }
        }
    };
    std::vector<std::thread> pool;
    for(int i=1;i<workers;i++)pool.emplace_back(next);
    next();for(auto& th:pool)th.join();
    std::vector<std::vector<Head>*> pages(W*H,nullptr);
    auto report=dest;report.replace_extension(".tsv");
    std::ofstream csv(report);
    csv<<"e\tn\tkm2\tevidence\teroded\trough\tpages";
    const char* names[Families]={"sheep","beef","milk","ponies","deer","goats"};
    for(const char* kind:names)csv<<"\t"<<kind<<"Target\t"<<kind<<"\t"<<kind<<"Young\t"<<kind<<"Groups";
    for(int j=1;j<7;j++)csv<<"\thabitat"<<j;
    for(int j=1;j<6;j++)csv<<"\tslope"<<j;
    csv<<"\n";
    Totals world;long long allowed=0,rough=0;
    for(unsigned i=0;i<rows.size();i++){
        auto& v=rows[i];auto& s=src[i];auto& a=v.data;
        if(!a.ready)throw std::runtime_error("Incomplete cell");
        for(int j=0;j<100;j++){
            auto& page=pages.at(s.page0()+j/10*W+j%10);
            if(page)throw std::runtime_error("Duplicate tile");
            page=&v.pages[j];
        }
        csv<<s.e<<"\t"<<s.n<<"\t"<<s.area<<"\t"<<a.raw<<"\t"<<a.eligible<<"\t"<<a.rough<<"\t"<<a.pages;
        allowed+=a.eligible;rough+=a.rough;
        for(int m=0;m<Families;m++){
            csv<<'\t'<<a.planned[m]<<'\t'<<a.placed[m]<<'\t'<<a.small[m]<<'\t'<<a.groups[m];
            world.placed[m]+=a.placed[m];world.planned[m]+=a.planned[m];
            world.small[m]+=a.small[m];world.groups[m]+=a.groups[m];
        }
        for(int j=1;j<7;j++)csv<<'\t'<<a.habitat[j];
        for(int j=1;j<6;j++)csv<<'\t'<<a.grade[j];
        csv<<"\n";world.total+=a.total;world.pages+=a.pages;
    }
    csv.close();if(!csv)throw std::runtime_error("Failed report");
    auto tmp=dest;tmp.replace_extension(".temp");
    std::ofstream out(tmp,std::ios::binary);
    Header head{{'O','S','F','A','R','M','0','1'},W,H,uint32_t(world.total),0u};
    std::vector<uint32_t> partition(W*H+1);
    for(int i=0;i<W*H;i++)partition[i+1]=partition[i]+(pages[i]?pages[i]->size():0);
    if(partition.back()!=head.count)throw std::runtime_error("Page mismatch");
    if(!out.write((char*)&head,sizeof(head)))return 3;
    auto write=[&](const auto& array){
        auto length=sizeof(array[0])*array.size();
        if(!length)return;
        head.crc=uint32_t(crc32(head.crc,(const Byte*)array.data(),uInt(length)));
        out.write((const char*)array.data(),length);
    };
    write(partition);
    for(auto page:pages)if(page)write(*page);
    out.seekp(0);out.write((char*)&head,sizeof(head));out.close();
    if(!out)throw std::runtime_error("Incomplete output");
    fs::rename(tmp,dest);
    printf("In %zu cells, %lld sheep %lld cattle incl %lld dairy. Outside detailed terrain %d cells %lld sheep %lld cattle.\n",
           src.size(),inside[0],inside[1],inside[2],clipped,outside[0],outside[1]);
    printf("Clear interior %.2f km2 incl rough %.2f km2\n",allowed*.000036,rough*.000036);
    for(int m=0;m<Families;m++)
        printf("%s %d of %d outdoor target, %d young, %d groups, %.2f%%\n",names[m],world.placed[m],
               world.planned[m],world.small[m],world.groups[m],world.placed[m]*100./std::max(1,world.planned[m]));
    printf("Total %d placements in %d pages. %.2f MB. CRC %08x. %.1fs\n",world.total,world.pages,
           fs::file_size(dest)*1.e-6,head.crc,elapsed());
}

