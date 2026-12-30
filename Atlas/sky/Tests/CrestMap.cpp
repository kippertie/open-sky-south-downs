#include "CrestMorph.hpp"
#include "CrestPaths.hpp"
#include <cstdio>
#include <cassert>
int main(int argc, char** argv) {
    assert(argc==2);
    Land land;
    std::string root=argv[1];
    crest::Paths paths;
    assert(land.load(root+"/Downs.bin") && paths.load(root));
    int cells=0;
    double maxDiff=0.;
    int total=0,coarse=0,locked=0;
    std::vector<std::array<Vertex,61>> grid(61);
    for(int x=10200;x<12600;x+=150)for(int y=3300;y<4800;y+=150){
        int m=land.meshStep(x,y)<3?6:3;
        float step=15.f/m;
        int size=10*m;
        crest::Targets targets(size);
        Mesh far;
        for(int i=0;i<=size;i++)for(int j=0;j<=size;j++){
            float xx=x+i*step,yy=y+j*step;
            grid[i][j].p={xx,yy,float(land.meshVertex(xx,yy))};
        }
        auto keep=[&](int i,int j){return paths.keep(int(x+i*step),int(y+j*step));};
        for(int i=0;i<size;i+=m)for(int j=0;j<size;j+=m){
            total+=2*m*m;
            if(keep(i,j)){locked+=2*m*m;coarse+=2*m*m;continue;}
            cells++;
            unsigned edges=(j==0||keep(i,j-m))+2*(i+m==size||keep(i+m,j))+4*(j+m==size||keep(i,j+m))+8*(i==0||keep(i-m,j));
            crest::build(grid,i,j,m,edges,0,0,targets,far);
        }
        coarse+=far.size()/3;
        for(int i=0;i<=size;i++)for(int j=0;j<=size;j++){
            uint32_t code=targets.at(i,j);
            if(!i||!j||i==size||j==size)assert(code==0);
            if(!code) continue;
            auto a=grid[i][j].p;
            int u=i+(int(code&15)-8)*2.5f/step;
            int v=j+(int(code>>4&15)-8)*2.5f/step;
            auto b=grid[u][v].p;
            double dz=(int(code>>16)-32768)/512.;
            maxDiff=std::max(maxDiff,std::abs(a.z+dz-b.z));
        }
    }
    printf("%d cells, %d fine, %d far triangles (%d protected), %.10f m maximum height error\n",cells,total,coarse,locked,maxDiff);
    assert(maxDiff<.001);
}
