// Run a targeted field and building material audit around selected positions.
#include "ReachBuild.hpp"
#include <cassert>
#include <cstdio>
#include <set>
#include <sstream>
int main(int argc,char**argv){
    assert(argc>=3);Land land;
    std::string root=argv[1];
    assert(land.load(root+"/Downs.bin")&&land.region);
    reach::Region region;assert(region.load(root));
    std::ifstream stream(argv[2]);std::string line;
    std::puts("view east north residential agriculture parcelClass roads protected roof lawn walls green P trees hard gateFootprint");
    std::set<int> done;
    while(std::getline(stream,line)){
        std::istringstream in(line);float x,y,r,b;std::string name;
        if(!(in>>name>>x>>y>>r>>b))continue;
        x=x-502000+1.8f*r*std::sin(b*.0174532925f);
        y=y-108000+1.8f*r*std::cos(b*.0174532925f);
        int a=int(x-reach::west)/600,c=int(y-reach::south)/600;
        if(!reach::valid(a,c))continue;
        int id=c*reach::columns+a;
        reach::Page p;assert(p.load(region,id));
        if(p.core)continue;
        auto& entry=region.table[id];
        int n[18]={},z=0;
        for(int j=4;j<304;j++)for(int i=4;i<304;i++){
            float dx=p.x+2*i-7-x,dy=p.y+2*j-7-y;
            if(dx*dx+dy*dy>74*74)continue;
            int k=j*reach::side+i;
            ++z;
            n[0]+=p.plotKind(k)==1;n[1]+=bool(p.pasture[k]&255);n[2]+=p.source[k+2*reach::texels]>=8;
            n[3]+=p.source[k+reach::texels]!=0;n[4]+=p.source[k]<146;
            if(!p.built.empty()){
                n[5]+=p.built[k].roof>0;n[6]+=p.built[k].surface>128;
                n[7]+=p.built[k].roof>20;n[8]+=p.built[k].surface>=190;
                n[11]+=p.built[k].surface<128;
            }
            n[9]+=p.plotKind(k)>1;
            int slot=((2*j)/5)*124+2*i/5;
            unsigned H=p.source[3*reach::texels+slot];
            n[10]+=H>3&&H<64;n[12]+=H>=128;
        }
        std::printf("%s %.0f %.0f",name.c_str(),x+502000,y+108000);
        for(int i=0;i<13;i++)std::printf(" %02.f",100.*n[i]/std::max(1,z));
        std::putchar('\n');
    }
}

