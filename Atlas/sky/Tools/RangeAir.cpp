// Bake once from the same local surveys used for the scenery.
// clang++ -std=c++17 -O3 -fblocks -Isrc Tools/RangeAir.cpp -lz -o /tmp/RangeAir
// /tmp/RangeAir Data
#include "Scene.hpp"
#include "Ridge.hpp"
#include "RangeMesh.hpp"
#include "ReachBuild.hpp"
#include <cstdio>
#include <fstream>
#include <array>

int main(int argc,char** argv){
    if(argc!=2){std::fprintf(stderr,"Expected path to Data\n");return 2;}
    std::string folder=argv[1];
    reach::Region region;
    if(!region.load(folder)||region.offsets.empty())return 3;
    std::ifstream dtm(folder+"/Range.bin",std::ios::binary);
    RangeGrid heights;
    if(!heights.load(dtm))return 3;
    constexpr int edge=50,nx=(RangeGrid::east-RangeGrid::west)/edge,ny=(RangeGrid::north-RangeGrid::south)/edge;
    static_assert(reach::size==12*edge && reach::west==RangeGrid::west && reach::south+4*edge==RangeGrid::south);
    using Record=std::array<uint8_t,4>;
    std::vector<Record> records(nx*ny);
    int cells=0;
    // Each page carries crop use, first returns and shoreline distance.
    // Aggregate 10 m samples rather than indexing scenery tiles during flight.
    for(int i=0;i<int(region.table.size());++i){
        if(!region.table[i].packed)continue;
        reach::Page page;
        if(!page.load(region,i))return 4;
        for(int y=0;y<600;y+=edge)for(int x=0;x<600;x+=edge){
            int row=(page.y+y-RangeGrid::south)/edge,col=(page.x+x-RangeGrid::west)/edge;
            if(row<0)continue;
            if(row>=ny||col<0||col>=nx)return 5;
            int bins[4]={};
            for(int b=y+5;b<y+edge;b+=10)for(int a=x+5;a<x+edge;a+=10){
                int k=page.cell(page.x+a,page.y+b);
                unsigned p=page.map[k],kind=(page.pasture[k]>>5)&7;
                bool roof=!page.built.empty()&&page.built[k].roof>0;
                bool water=(p&255)<128,tree=!roof&&(((p>>16)&255)>20||kind>=6);
                bool dry=roof||((p>>8)&255)>74||kind==4||kind==5;
                ++bins[water?1:tree?0:dry?2:3];
            }
            auto& q=records[row*nx+col];
            for(int j=0;j<4;j++)q[j]=uint8_t((255*bins[j]+12)/25);
            // Beyond the last surveyed beach some pages are empty ocean
            // with a missing shoreline plane. Avoid heating those blanks.
            if(page.y+y<-3000&&!bins[0]&&!bins[2]){
                bool sea=true;
                for(int b:{5,25,45})for(int a:{5,25,45})
                    sea&=heights.height(page.x+x+a,page.y+y+b)<=0.;
                if(sea)q={0,255,0,0};
            }
            ++cells;
        }
    }
    if(cells!=nx*(40000/edge)+(28800/edge)*(20400/edge))return 6;
    std::ofstream out(folder+"/Air50.bin",std::ios::binary);
    out.write("SDMAP050",8);
    out.write(reinterpret_cast<const char*>(records.data()),records.size()*sizeof(Record));
    out.close();
    std::printf("Range air, %d x %d cells, %zu bytes\n",nx,ny,records.size()*sizeof(Record)+8);
    return out?0:7;
}
