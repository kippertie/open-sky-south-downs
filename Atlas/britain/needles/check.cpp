// Standalone sanity check using the same resource directory as XCDepartures.
#include "GBNeedles.hpp"
#include <cstdio>
int main(int argc,char** argv){
    Land land;
    if(argc!=2||!land.load(std::string(argv[1])+"/Downs.bin"))return 2;
    Mesh m;
    for(int y:{-24600,-23400,-22200})for(int x:{-74400,-73200,-72000}){
        auto before=m.size();
        gb::needles(m,land,x,y);
        if((before<m.size())!=(x==-73200&&y==-23400))return 3;
    }
    if(m.size()%3||m.size()/3>5000)return 4;
    float z[5]={};
    for(auto v:m){
        float e=v.p.x+502000.f,n=v.p.y+108000.f;
        float norm=v.n.x*v.n.x+v.n.y*v.n.y+v.n.z*v.n.z;
        if(!(std::abs(norm-1)<.001f&&v.kind==1.f&&e>428800&&e<430000&&
             n>84600&&n<85800&&v.p.z>=-4&&v.p.z<100))return 5;
        int part=e<428960?0:e<429055?1:e<429200?2:e<429310?3:4;
        z[part]=std::max(z[part],v.p.z);
        if(e>429170&&e<429238&&v.p.z>0)return 6;
    }
    if(std::abs(z[0]-31.f)>.1f||z[4]<60.f)return 7;
    for(int k=1;k<=3;++k)if(z[k]<25||z[k]>34)return 8;
    printf("%zu triangles. Peak elevations (m) %.2f %.2f %.2f %.2f %.2f\n",m.size()/3,z[0],z[1],z[2],z[3],z[4]);
}
