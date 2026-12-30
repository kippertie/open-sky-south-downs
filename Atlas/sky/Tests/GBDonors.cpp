// Generate the compact static thermal-source survey used outside XC.
// Build using -DOPEN_SKY_GENERATE_DONORS to read the two original GB grids
// before a Donors.bin exists. See GBWeather.cpp for runtime checks.
#ifndef OPEN_SKY_GENERATE_DONORS
#error Compile this survey with -DOPEN_SKY_GENERATE_DONORS
#endif
#include "Core.hpp"
#include "Convection.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <vector>
using namespace soaring::convection;
int main(int argc,char** argv){
    if(argc!=3)return 2;
    Land land;
    if(!land.load(std::string(argv[1])+"/Downs.bin"))return 3;
    std::vector<xc::Donor> table;
    auto metres=[](float v){return int16_t(std::lround(v*10.));};
    auto normal=[](float v){return int16_t(std::lround(v*32767.));};
    auto fixed=[](double v,double scale){return uint16_t(std::clamp(std::lround(v*scale),0L,65535L));};
    for(int j=int(std::floor(gb::south/pitch));j*pitch<gb::north;++j){
        for(int i=int(std::floor(gb::west/pitch));i*pitch<gb::east;++i){
            if(OuterFields::coupled(i,j))continue;
            uint32_t id=scramble(17u+uint32_t(i)*0xfa01d37du+uint32_t(j)*0x3eb0232bu);
            double x=pitch*(i+.05+.90*variate(id,1));
            double y=pitch*(j+.05+.90*variate(id,2));
            if(!land.within(x,y))continue;
            auto cover=land.airCover(x,y);
            if(!cover||cover[1]>150)continue;
            Exposure s{};
            s.locate(land,x,y,id);
            if(s.marine)continue;
            xc::Donor d{int16_t(i),int16_t(j),metres(s.h),normal(s.nx),normal(s.ny),normal(s.nz),
                        fixed(s.absorptance,64),fixed(s.latentFraction,65535),
                        fixed(s.conduction,65535),fixed(s.easeRelease,16000),{}};
            for(unsigned k=0;k<8;++k)d.horizon[k]=fixed(s.horizon[k],16000);
            table.push_back(d);
        }
    }
    uint32_t count=uint32_t(table.size()),stride=sizeof(xc::Donor);
    std::ofstream file(argv[2],std::ios::binary);
    if(!file||!count)return 4;
    file.write("OSGBMET1",8);
    file.write(reinterpret_cast<const char*>(&count),4);
    file.write(reinterpret_cast<const char*>(&stride),4);
    file.write(reinterpret_cast<const char*>(table.data()),table.size()*stride);
    file.close();
    std::printf("%d outer thermal sources, %zu bytes\n",int(count),size_t(16)+count*stride);
    return !file.good();
}
