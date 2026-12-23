#pragma once
#include <fstream>
// Called once at load. Keep the original three walks if the optional data
// is missing or incomplete. Reject the entire file on any malformed row.
void Life::survey(const std::string& root,const std::vector<uint32_t>& cover,const std::vector<uint32_t>& canopy,
                  const std::vector<uint32_t>& openCover,const Land* land){
    work.clear();
    if(land)work=fieldwork::sites(*land,cover,canopy,openCover);
    paths.clear();grazing.clear();
    std::ifstream in(root+"/GroundLife.txt");
    std::string word;int n,m;
    if(!(in>>word>>n>>m)||word!="SDG1"||n<0||n>128||m<0||m>2048)return;
    std::vector<Path> list(n);
    auto position=[&](Vec3& p){
        return (in>>p.x>>p.y)&&p.x>=0&&p.x<=24000&&p.y>=0&&p.y<=9000;
    };
    for(auto& row:list){
        int k;
        if(!(in>>row.kind>>row.surface>>k)||row.kind<1||row.kind>3||
           row.surface<0||row.surface>4||k<2||k>2048)return;
        for(int i=0;i<k;i++){
            Vec3 v{};
            if(!position(v))return;
            if(i){auto a=row.points.back();v.z=a.z+std::hypot(v.x-a.x,v.y-a.y);}
            row.points.push_back(v);
        }
        if(row.points.back().z<10)return;
    }
    std::vector<Vec3> stock(m);
    for(auto &p:stock)if(!position(p)||!(in>>p.z)||p.z<0||p.z>6.284f)return;
    // A mapped meadow may look cultivated in the synthetic summer atlas.
    // Hide animals in those cells. Terrain and canopy are checked at draw.
    if(cover.size()==4800*1800){
        stock.erase(std::remove_if(stock.begin(),stock.end(),[&](Vec3 v){
            int x=std::clamp(int(v.x/5),1,4798),y=std::clamp(1799-int(v.y/5),1,1798);
            if(openCover.size()==cover.size()&&(openCover[y*4800+x]&0x00ffffffu))return true;
            if(canopy.size()==cover.size()&&(canopy[y*4800+x]&255)>4)return true;
            for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)
                if(((cover[(y+j)*4800+x+i]>>8)&255)>=110)return true;
            return false;
        }),stock.end());
    }
    paths.swap(list);grazing.swap(stock);
}
